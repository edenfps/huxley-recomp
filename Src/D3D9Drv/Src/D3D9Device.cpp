/*=============================================================================
	D3D9Device.cpp: D3D device RHI implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/


#include "D3D9DrvPrivate.h"
#include "..\Src\SceneRenderTargets.h"

//
// Globals.
//

IDirect3DDevice9* GLegacyDirect3DDevice9 = NULL;

/**
 * PORT3240: retail's device-lost flag is the global 0x123EDDC0, read by FD3D9DynamicRHI::Tick (0x110CEAC0) and read/set on the
 * rendering thread by FFullScreenMovieBink::Tick (0x10A49AB0). Ours is FD3D9DynamicRHI::bDeviceLost; these give the Bink player access.
 */
UBOOL Port3240_D3D9IsDeviceLost()
{
	return GDynamicRHI && GLegacyDirect3DDevice9 && ((FD3D9DynamicRHI*)GDynamicRHI)->IsDeviceLostFlagSet();
}
void Port3240_D3D9SetDeviceLost()
{
	if( GDynamicRHI && GLegacyDirect3DDevice9 )
	{
		((FD3D9DynamicRHI*)GDynamicRHI)->SetDeviceLostFlag();
	}
}

/**
 * PORT3240: retail 0x123EDDC8 (GDirect3D). Retail's D3D9Drv keeps one global IDirect3D9 which the shader model probe
 * (0x110CFC70), GetSupportedResolution (0x110CFE10) and UpdateD3DDeviceFromViewports (0x110D0130) each create on demand.
 */
static TRefCountPtr<IDirect3D9> GDirect3D;

/** PORT3240: the inlined "create GDirect3D if missing" block of retail 0x110CFC70 / 0x110CFE10 / 0x110D01EB. */
static void D3D9CreateDirect3D()
{
	if( !GDirect3D )
	{
		*GDirect3D.GetInitReference() = Direct3DCreate9(D3D_SDK_VERSION);
		if( !GDirect3D )
		{
			appErrorf(
				NAME_FriendlyError,
				TEXT("Please install DirectX 9.0c or later (see Release Notes for instructions on how to obtain it)")
				);
		}
	}
}

/**
 * Allow for vendor-specific checks for GPU workaround
 */
const DWORD GGPUVendorATI = 0x1002;
const DWORD GGPUVendorNVIDIA = 0x10DE;

/** Retail 0x123D9514: set by -InitShadersOnDemand, read by the shader manager. */
extern UBOOL GInitShadersOnDemand;	// PORT3240: defined with the shader manager (retail 0x123D9514)

/**
 * Retail 0x110CFC70: detects the shader model the device supports and falls back to SP_PCD3D_SM2 when needed.
 * Creates the global D3D interface when it does not exist yet.
 */
static void D3D9DetectShaderModel()
{
	check( IsInGameThread() );
	StopRenderingThread();

	D3D9CreateDirect3D();

	const UINT AdapterIndex = D3DADAPTER_DEFAULT;
	const D3DDEVTYPE DeviceType = D3DDEVTYPE_HAL;

	// Pixel shader 3.0 is required for shader model 3.
	D3DCAPS9 DeviceCaps;
	if( SUCCEEDED(GDirect3D->GetDeviceCaps(AdapterIndex,DeviceType,&DeviceCaps)) && (DeviceCaps.PixelShaderVersion & 0xff00) < 0x0300 )
	{
		GRHIShaderPlatform = SP_PCD3D_SM2;
	}

	// Alpha blending to the floating point render target (A16B16G16R16F if it is a render target format, A32B32G32R32F otherwise) is required as well.
	D3DDISPLAYMODE CurrentDisplayMode;
	VERIFYD3DRESULT(GDirect3D->GetAdapterDisplayMode(AdapterIndex,&CurrentDisplayMode));
	const UBOOL bFP16RenderTarget = SUCCEEDED(
		GDirect3D->CheckDeviceFormat(AdapterIndex,DeviceType,CurrentDisplayMode.Format,D3DUSAGE_RENDERTARGET,D3DRTYPE_TEXTURE,D3DFMT_A16B16G16R16F));
	if( FAILED(
		GDirect3D->CheckDeviceFormat(
			AdapterIndex,
			DeviceType,
			CurrentDisplayMode.Format,
			D3DUSAGE_RENDERTARGET | D3DUSAGE_QUERY_POSTPIXELSHADER_BLENDING,
			D3DRTYPE_TEXTURE,
			bFP16RenderTarget ? D3DFMT_A16B16G16R16F : D3DFMT_A32B32G32R32F
		)))
	{
		GRHIShaderPlatform = SP_PCD3D_SM2;
	}
}

/**
 * Retail 0x110D11D0 (cdecl, one argument): runs the shader model detection once, or again when bForce is set.
 * FEngineLoop::Init calls it as D3D9InitShaderModel(FALSE) before anything else touches the RHI.
 */
void D3D9InitShaderModel(UBOOL bForce)
{
	static UBOOL bInitialized = FALSE;
	if( bForce || !bInitialized )
	{
		if( ParseParam(appCmdLine(),TEXT("InitShadersOnDemand")) )
		{
			GInitShadersOnDemand = TRUE;
		}
		D3D9DetectShaderModel();
		bInitialized = TRUE;
	}
}

/**
 * Called at startup to initialize the D3D9 RHI.
 * @return The D3D9 RHI if supported, otherwise NULL.
 */
FDynamicRHI* D3D9CreateRHI()
{
	return new FD3D9DynamicRHI();
}

FD3D9DynamicRHI::FD3D9DynamicRHI():
	bDeviceLost(FALSE),
	DeviceSizeX(0),
	DeviceSizeY(0),
	DeviceWindow(NULL),
	bIsFullscreenDevice(FALSE),
	bDepthBoundsHackSupported(FALSE),
	FrameSyncEvent(this),
	VertexDeclarationCache(this),
	PendingBegunDrawPrimitiveUP(FALSE),
	PendingNumVertices(0),
	PendingVertexDataStride(0),
	PendingPrimitiveType(0),
	PendingNumPrimitives(0),
	PendingMinVertexIndex(0),
	PendingIndexDataStride(0),
	CurrentRenderTargetFormat(PF_Unknown),
	CreatedAdapterIndex(D3DADAPTER_DEFAULT),
	CreatedDeviceType(D3DDEVTYPE_HAL),
	CreatedDisplayFormat(D3DFMT_UNKNOWN),
	GPUVendorID(0),
	bFloatingPointRenderTargetsSupported(TRUE),
	bCachedVSync(FALSE),
	bCachedAllowFloatingPointRenderTargets(FALSE)
{
	// This should be called once at the start 
	check( IsInGameThread() );

	// Create the D3D object.
	// PORT3240: the member shares retail's single global IDirect3D9 (GDirect3D) instead of creating a second one.
	D3D9CreateDirect3D();
	Direct3D = GDirect3D;

	D3DCAPS9 DeviceCaps;
	UINT AdapterIndex = D3DADAPTER_DEFAULT;
	D3DDEVTYPE DeviceType = DEBUG_SHADERS ? D3DDEVTYPE_REF : D3DDEVTYPE_HAL;
	if(SUCCEEDED(GDirect3D->GetDeviceCaps(AdapterIndex,DeviceType,&DeviceCaps)))
	{
		// Retail raises the shader model 2.0 error when the device is created (UpdateD3DDeviceFromViewports), not here.

		// Flag each of the vertex element types supported based on cap bits
		GVertexElementTypeSupport.SetSupported( VET_PackedNormal, ( DeviceCaps.DeclTypes & D3DDTCAPS_UBYTE4 ) ? TRUE : FALSE );
		GVertexElementTypeSupport.SetSupported( VET_UByte4, ( DeviceCaps.DeclTypes & D3DDTCAPS_UBYTE4 ) ? TRUE : FALSE );
		GVertexElementTypeSupport.SetSupported( VET_UByte4N, ( DeviceCaps.DeclTypes & D3DDTCAPS_UBYTE4N ) ? TRUE : FALSE );
		GVertexElementTypeSupport.SetSupported( VET_Short2N, ( DeviceCaps.DeclTypes & D3DDTCAPS_SHORT2N ) ? TRUE : FALSE );
		GVertexElementTypeSupport.SetSupported( VET_Half2, ( DeviceCaps.DeclTypes & D3DDTCAPS_FLOAT16_2 ) ? TRUE : FALSE );

		// Determine whether ps_3_0 is supported.
		UBOOL bSupportsShaderModel3 = (DeviceCaps.PixelShaderVersion & 0xff00) >= 0x0300;

		// Only overwrite if not supported, since this may have been specified on the command line
		if (!bSupportsShaderModel3)
		{
			GRHIShaderPlatform = SP_PCD3D_SM2;
		}
	}

	// PORT3240: -forceshadermodel2 is handled in FEngineLoop::PreInit like retail (0x10912872); retail's RHI has no cooking SM3 override either.

	// Read the current display mode.
	D3DDISPLAYMODE CurrentDisplayMode;
	VERIFYD3DRESULT(GDirect3D->GetAdapterDisplayMode(AdapterIndex,&CurrentDisplayMode));

	// Retail 0x110D11D0 (called first thing by FEngineLoop::Init and by UpdateD3DDeviceFromViewports): shader model detection.
	D3D9InitShaderModel(FALSE);

	// Set the current material platform based on the shader platform
	GCurrentMaterialPlatform = GetMaterialPlatform(GRHIShaderPlatform);

	// Initialize the platform pixel format map.
	GPixelFormats[ PF_Unknown		].PlatformFormat	= D3DFMT_UNKNOWN;
	GPixelFormats[ PF_A32B32G32R32F	].PlatformFormat	= D3DFMT_A32B32G32R32F;
	GPixelFormats[ PF_A8R8G8B8		].PlatformFormat	= D3DFMT_A8R8G8B8;
	GPixelFormats[ PF_G8			].PlatformFormat	= D3DFMT_L8;
	GPixelFormats[ PF_G16			].PlatformFormat	= D3DFMT_UNKNOWN;	// Not supported for rendering.
	GPixelFormats[ PF_DXT1			].PlatformFormat	= D3DFMT_DXT1;
	GPixelFormats[ PF_DXT3			].PlatformFormat	= D3DFMT_DXT3;
	GPixelFormats[ PF_DXT5			].PlatformFormat	= D3DFMT_DXT5;
	GPixelFormats[ PF_UYVY			].PlatformFormat	= D3DFMT_UYVY;
	GPixelFormats[ PF_DepthStencil	].PlatformFormat	= D3DFMT_D24S8;
	GPixelFormats[ PF_ShadowDepth	].PlatformFormat	= D3DFMT_D24X8;
	GPixelFormats[ PF_FilteredShadowDepth ].PlatformFormat = D3DFMT_D24X8;
	GPixelFormats[ PF_R32F			].PlatformFormat	= D3DFMT_R32F;
	// Retail 0x110D0130 assigns D3DFMT_G16R16 without checking render target support.
	GPixelFormats[ PF_G16R16		].PlatformFormat	= D3DFMT_G16R16;
	GPixelFormats[ PF_G16R16F		].PlatformFormat	= D3DFMT_G16R16F;
	GPixelFormats[ PF_G32R32F		].PlatformFormat	= D3DFMT_G32R32F;
	GPixelFormats[ PF_D24			].PlatformFormat    = (D3DFORMAT)(MAKEFOURCC('D','F','2','4'));

	// Initialize the frame query event.
	FrameSyncEvent.InitResource();
}

FD3D9DynamicRHI::~FD3D9DynamicRHI()
{
	// Cleanup the D3D device's resources.
	CleanupD3DDevice();

	// Delink the frame sync event from the resource list.
	FrameSyncEvent.ReleaseResource();
}

/**
 * Retail 0x110CFA10: sets the floating point pixel formats from the floating point render target settings.
 */
void FD3D9DynamicRHI::UpdateFloatRenderTargetFormats()
{
	if(!bFloatingPointRenderTargetsSupported)
	{
		GSystemSettings.bAllowFloatingPointRenderTargets = FALSE;
	}
	if(!GSystemSettings.bAllowFloatingPointRenderTargets)
	{
		// Without floating point render targets the filtering of the (8 bit) scene buffers is always supported.
		GSupportsFPFiltering = TRUE;
	}

	// Setup the FP RGB pixel formats based on 16-bit FP support.
	GPixelFormats[ PF_FloatRGB	].PlatformFormat	= GSystemSettings.bAllowFloatingPointRenderTargets ? D3DFMT_A16B16G16R16F : D3DFMT_A8R8G8B8;
	GPixelFormats[ PF_FloatRGB	].BlockBytes		= GSystemSettings.bAllowFloatingPointRenderTargets ? 8 : 4;
	GPixelFormats[ PF_FloatRGBA	].PlatformFormat	= GSystemSettings.bAllowFloatingPointRenderTargets ? D3DFMT_A16B16G16R16F : D3DFMT_A8R8G8B8;
	GPixelFormats[ PF_FloatRGBA	].BlockBytes		= GSystemSettings.bAllowFloatingPointRenderTargets ? 8 : 4;
}

/**
 * Initializes the D3D device for the current viewport state.
 * This function must be called from the main game thread.
 * Retail 0x110D0130.
 */
void FD3D9DynamicRHI::UpdateD3DDeviceFromViewports()
{
	check( IsInGameThread() );

	// PORT3240: retail 0x110D01C9 only flushes the rendering commands; the rendering thread is not stopped and restarted.
	FlushRenderingCommands();

	// Retail 0x110D11D0(0): detects the shader model the first time.
	D3D9InitShaderModel(FALSE);

	if(!Viewports.Num())
	{
		// If no viewports are open, clean up the existing device.
		CleanupD3DDevice();
		Direct3DDevice = NULL;
		BackBuffer = NULL;
	}
	else
	{
		// PORT3240: retail 0x110D01EB creates GDirect3D here when it does not exist yet.
		D3D9CreateDirect3D();

		// Find the maximum viewport dimensions and any fullscreen viewports.
		FD3D9Viewport*	NewFullscreenViewport = NULL;
		UINT			MaxViewportSizeX = 0,
						MaxViewportSizeY = 0;

		for(INT ViewportIndex = 0;ViewportIndex < Viewports.Num();ViewportIndex++)
		{
			FD3D9Viewport* D3DViewport = Viewports(ViewportIndex);

			MaxViewportSizeX = Max(MaxViewportSizeX,D3DViewport->GetSizeX());
			MaxViewportSizeY = Max(MaxViewportSizeY,D3DViewport->GetSizeY());

			if(D3DViewport->IsFullscreen())
			{
				check(!NewFullscreenViewport);
				NewFullscreenViewport = D3DViewport;

				// Check that all fullscreen viewports use supported resolutions.
				UINT Width = D3DViewport->GetSizeX();
				UINT Height = D3DViewport->GetSizeY();
				GetSupportedResolution( Width, Height );
				check( Width == D3DViewport->GetSizeX() && Height == D3DViewport->GetSizeY() );
			}
		}

		// Setup the needed device parameters.
		UINT NewDeviceSizeX = MaxViewportSizeX;
		UINT NewDeviceSizeY = MaxViewportSizeY;
		HWND NewDeviceWindow = NewFullscreenViewport ? (HWND)NewFullscreenViewport->GetWindowHandle() : (HWND)Viewports(0)->GetWindowHandle();
		UBOOL NewDeviceFullscreen = NewFullscreenViewport ? TRUE : FALSE;

		// Determine whether Direct3DDevice needs to be recreated.
		UBOOL bRecreateDevice = FALSE;
		const UBOOL bUseVSyncSetting = GSystemSettings.bUseVSync;
		if(Direct3DDevice)
		{
			if(bDeviceLost)
			{
				// Abort if none of our windows has focus
				HWND FocusWindow = ::GetFocus();
				if ( FocusWindow == NULL || ::IsIconic( FocusWindow ) )
				{
					// Abort and try again next time UpdateD3DDeviceFromViewports() is called from RHITick().
					return;
				}
				FocusWindow = ::GetFocus();
				bRecreateDevice = TRUE;
			}

			if(NewDeviceFullscreen != bIsFullscreenDevice)
			{
				bRecreateDevice = TRUE;
			}

			if(NewDeviceFullscreen)
			{
				if(DeviceSizeX != NewDeviceSizeX || DeviceSizeY != NewDeviceSizeY)
				{
					bRecreateDevice = TRUE;
				}
			}
			else
			{
				if(DeviceSizeX < NewDeviceSizeX || DeviceSizeY < NewDeviceSizeY)
				{
					bRecreateDevice = TRUE;
				}
			}

			if(DeviceWindow != NewDeviceWindow)
			{
				bRecreateDevice	= TRUE;
			}

			// The device has to be reset when the vsync setting changed.
			if(bCachedVSync != bUseVSyncSetting)
			{
				bRecreateDevice = TRUE;
			}
		}
		else
		{
			bRecreateDevice = TRUE;
		}

		// ... or when the floating point render target setting changed.
		if(bRecreateDevice || bCachedAllowFloatingPointRenderTargets != GSystemSettings.bAllowFloatingPointRenderTargets)
		{
			// Determine the effective presentation interval: -novsync disables, -vsync enables it when the setting is off.
			UBOOL bVSync = TRUE;
			if(!bUseVSyncSetting || ParseParam(appCmdLine(),TEXT("novsync")))
			{
				bVSync = ParseParam(appCmdLine(),TEXT("vsync"));
			}
			bCachedVSync = bVSync;

			// Setup the present parameters.
			D3DPRESENT_PARAMETERS PresentParameters;
			appMemzero(&PresentParameters,sizeof(PresentParameters));
			PresentParameters.BackBufferCount			= 1;
			PresentParameters.BackBufferFormat			= D3DFMT_A8R8G8B8;
			PresentParameters.BackBufferWidth			= NewDeviceSizeX;
			PresentParameters.BackBufferHeight			= NewDeviceSizeY;
			PresentParameters.SwapEffect				= NewDeviceFullscreen ? D3DSWAPEFFECT_DISCARD : D3DSWAPEFFECT_COPY;
			PresentParameters.Flags						= D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
			PresentParameters.EnableAutoDepthStencil	= FALSE;
			// The retail device is always windowed, a fullscreen viewport only selects the swap effect.
			PresentParameters.Windowed					= TRUE;
			PresentParameters.PresentationInterval		= bVSync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
			PresentParameters.hDeviceWindow				= NewDeviceWindow;

			if(Direct3DDevice)
			{
				UpdateFloatRenderTargetFormats();

				// Release dynamic resources and render targets.
				for(TLinkedList<FRenderResource*>::TIterator ResourceIt(FRenderResource::GetResourceList());ResourceIt;ResourceIt.Next())
				{
					ResourceIt->ReleaseDynamicRHI();
				}

				// Let the full screen movie player release its render resources (retail slot 14).
				if(GFullScreenMovie)
				{
					GFullScreenMovie->ReleaseRenderResources();
				}

				// Release the back-buffer reference to allow resetting the device.
				BackBuffer = NULL;

				// Simple reset the device with the new present parameters.
				// Sleep for a second before trying again if the device couldn't be reset, as the most likely
				// cause is the device not being ready/lost which can e.g. occur if a screen saver with "lock"
				// kicks in.
				while( FAILED(Direct3DDevice->Reset(&PresentParameters) ) )
				{
					appSleep(1.0);
				}

				// Get pointers to the device's back buffer and depth buffer.
				TRefCountPtr<IDirect3DSurface9> D3DBackBuffer;
				VERIFYD3DRESULT_TEXT(Direct3DDevice->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,D3DBackBuffer.GetInitReference()),"GDirect3DDevice->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,BackBuffer.GetInitReference())");
				BackBuffer = new FD3D9Surface(
					(FD3D9Texture2D*)NULL,
					PF_A8R8G8B8,
					NULL,
					D3DBackBuffer
					);

				// Reinitialize dynamic resources and render targets.
				for(TLinkedList<FRenderResource*>::TIterator ResourceIt(FRenderResource::GetResourceList());ResourceIt;ResourceIt.Next())
				{
					ResourceIt->InitDynamicRHI();
				}
			}
			else
			{
				// Get information about the device being used.
				UINT AdapterIndex = D3DADAPTER_DEFAULT;
				D3DDEVTYPE DeviceType = D3DDEVTYPE_HAL;

				D3DCAPS9 DeviceCaps;
				VERIFYD3DRESULT(GDirect3D->GetDeviceCaps(AdapterIndex,DeviceType,&DeviceCaps));
				D3DADAPTER_IDENTIFIER9 AdapterIdentifier;
				VERIFYD3DRESULT(GDirect3D->GetAdapterIdentifier(AdapterIndex,0,&AdapterIdentifier));

				// Query max texture size supported by the device.
				GMaxTextureMipCount = appCeilLogTwo( Min<INT>( DeviceCaps.MaxTextureHeight, DeviceCaps.MaxTextureWidth ) ) + 1;
				GMaxTextureMipCount = Min<INT>( MAX_TEXTURE_MIP_COUNT, GMaxTextureMipCount );

				// Check for ps_2_0 support.
				if((DeviceCaps.PixelShaderVersion & 0xff00) < 0x0200)
				{
					appErrorf(TEXT("Device does not support pixel shaders 2.0 or greater.  PixelShaderVersion=%08x"),DeviceCaps.PixelShaderVersion);
				}

				// Check for hardware vertex instancing support.
				GSupportsVertexInstancing = (DeviceCaps.PixelShaderVersion & 0xff00) >= 0x0300;

				// Check whether vertex elements can share stream offsets.
				GVertexElementsCanShareStreamOffset = (DeviceCaps.DevCaps2 & D3DDEVCAPS2_VERTEXELEMENTSCANSHARESTREAMOFFSET) ? TRUE : FALSE;

				// Check for required format support.
				D3DDISPLAYMODE	CurrentDisplayMode;
				VERIFYD3DRESULT(GDirect3D->GetAdapterDisplayMode(AdapterIndex,&CurrentDisplayMode));

				// Determine the supported floating point render target formats.
				if( FAILED(GDirect3D->CheckDeviceFormat(
					AdapterIndex,
					DeviceType,
					CurrentDisplayMode.Format,
					D3DUSAGE_RENDERTARGET,
					D3DRTYPE_TEXTURE,
					D3DFMT_A16B16G16R16F
							)))
				{
					bFloatingPointRenderTargetsSupported = FALSE;
				}

				// The depth textures are never used by the retail device.
				GSupportsDepthTextures = FALSE;

				// Determine whether hardware shadow mapping is supported.
				GSupportsHardwarePCF = SUCCEEDED(
					GDirect3D->CheckDeviceFormat(
						AdapterIndex,
						DeviceType,
						CurrentDisplayMode.Format,
						D3DUSAGE_DEPTHSTENCIL,
						D3DRTYPE_TEXTURE,
						D3DFMT_D24X8
						)
					);

				if (GRHIShaderPlatform != SP_PCD3D_SM2)
				{
					// Check for D24 support, which indicates that ATI's Fetch4 is also supported
					GSupportsFetch4 = SUCCEEDED(
						GDirect3D->CheckDeviceFormat(
							AdapterIndex,
							DeviceType,
							CurrentDisplayMode.Format,
							D3DUSAGE_DEPTHSTENCIL,
							D3DRTYPE_TEXTURE,
							(D3DFORMAT)(MAKEFOURCC('D','F','2','4'))
							)
						);
				}

				// Determine whether filtering of floating point textures is supported.
				if (FAILED(
					GDirect3D->CheckDeviceFormat(
						AdapterIndex,
						DeviceType,
						CurrentDisplayMode.Format,
						D3DUSAGE_RENDERTARGET | D3DUSAGE_QUERY_FILTER,
						D3DRTYPE_TEXTURE,
						D3DFMT_A16B16G16R16F
					)))
				{
					GSupportsFPFiltering = FALSE;
				}

				// Verify that the device supports the required single component 32-bit floating point render target format.
				if(FAILED(GDirect3D->CheckDeviceFormat(
							AdapterIndex,
							DeviceType,
							CurrentDisplayMode.Format,
							D3DUSAGE_RENDERTARGET,
							D3DRTYPE_TEXTURE,
							D3DFMT_R32F
							)))
					appErrorf(TEXT("Device does not support 1x32 FP render target format."));

				// Query for YUV texture format support.
				if( FAILED(GDirect3D->CheckDeviceFormat( AdapterIndex, DeviceType, CurrentDisplayMode.Format, D3DUSAGE_DYNAMIC, D3DRTYPE_TEXTURE, D3DFMT_UYVY	) ) )
				{
					GPixelFormats[PF_UYVY].Supported = 0;
				}
				else
				{
					// Query for SRGB read support (gamma correction on texture sampling) for YUV texture format. E.g. not supported on Radeon 9800.
					if( SUCCEEDED(GDirect3D->CheckDeviceFormat( AdapterIndex, DeviceType, CurrentDisplayMode.Format, D3DUSAGE_QUERY_SRGBREAD, D3DRTYPE_TEXTURE, D3DFMT_UYVY	) ) )
					{
						GPixelFormats[PF_UYVY].Flags &= ~ PF_REQUIRES_GAMMA_CORRECTION;
					}
					else
					{
						GPixelFormats[PF_UYVY].Flags |= PF_REQUIRES_GAMMA_CORRECTION;
					}
					GPixelFormats[PF_UYVY].Supported = 1;
				}

				UpdateFloatRenderTargetFormats();

				// Try creating a new Direct3D device till it either succeeds or fails with an error code != D3DERR_DEVICELOST.
				UINT AdapterNumber = D3DADAPTER_DEFAULT;
				HRESULT Result;
				while( 1 )
				{
					// Driver management of video memory currently is FAR from being optimal for streaming!
					const DWORD CreationFlags = D3DCREATE_FPU_PRESERVE | D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_DISABLE_DRIVER_MANAGEMENT;

					// Automatically detect nvperfhud device
					AdapterNumber = D3DADAPTER_DEFAULT;
					for( UINT Adapter=0; Adapter < GDirect3D->GetAdapterCount(); Adapter++ )
					{
						D3DADAPTER_IDENTIFIER9 Identifier;
						GDirect3D->GetAdapterIdentifier( Adapter, 0, &Identifier );
						if( appStrstr( *FString(Identifier.Description), TEXT("PerfHUD") ) != NULL )
						{
							AdapterNumber = Adapter;
							DeviceType = D3DDEVTYPE_REF;
							// PORT3240: retail 0x110D0A62-0x110D0AD0: with the PerfHUD adapter selected frame rate smoothing is
							// switched off (UGameEngine +0x470 bit 3 = bSmoothFrameRate). Retail does not null-check the cast.
							UGameEngine* GameEngine = Cast<UGameEngine>(GEngine);
							if( GameEngine )
							{
								GameEngine->bSmoothFrameRate = FALSE;
							}
							break;
						}
					}

					Result = GDirect3D->CreateDevice(
						AdapterNumber,
						DeviceType,
						NewDeviceWindow,
						CreationFlags,
						&PresentParameters,
						Direct3DDevice.GetInitReference()
						);

					if( Result != D3DERR_DEVICELOST )
					{
						break;
					}

					appSleep( 0.5f );
				}

				CreatedAdapterIndex = AdapterNumber;
				CreatedDeviceType = DeviceType;
				CreatedDisplayFormat = CurrentDisplayMode.Format;

				VERIFYD3DRESULT(Result);
#if PORT3240_TESTHOOKS
				{ extern void Port3240_D3DStatsInstall( void* Device ); if( ParseParam(appCmdLine(),TEXT("D3DSTATS")) ) Port3240_D3DStatsInstall( Direct3DDevice ); }	// PORT3240 TEMP
#endif

				// Initialize the platform pixel format map entries that depend on the device.
				// Fall back to D3DFMT_A8R8G8B8 if D3DFMT_A2B10G10R10 is not a supported render target format.
				GPixelFormats[ PF_A2B10G10R10 ].PlatformFormat = SUCCEEDED( GDirect3D->CheckDeviceFormat(
					CreatedAdapterIndex,
					CreatedDeviceType,
					CurrentDisplayMode.Format,
					D3DUSAGE_RENDERTARGET,
					D3DRTYPE_TEXTURE,
					D3DFMT_A2B10G10R10 ) ) ? D3DFMT_A2B10G10R10 : D3DFMT_A8R8G8B8;

				// Fall back to D3DFMT_A8R8G8B8 if floating point render targets are disabled or D3DFMT_A16B16G16R16 is not a supported render target format.
				GPixelFormats[ PF_A16B16G16R16 ].PlatformFormat = ( GSystemSettings.bAllowFloatingPointRenderTargets && SUCCEEDED( GDirect3D->CheckDeviceFormat(
					CreatedAdapterIndex,
					CreatedDeviceType,
					CurrentDisplayMode.Format,
					D3DUSAGE_RENDERTARGET,
					D3DRTYPE_TEXTURE,
					D3DFMT_A16B16G16R16 ) ) ) ? D3DFMT_A16B16G16R16 : D3DFMT_A8R8G8B8;

				// Get pointers to the device's back buffer and depth buffer.
				TRefCountPtr<IDirect3DSurface9> D3DBackBuffer;
				VERIFYD3DRESULT_TEXT(Direct3DDevice->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,D3DBackBuffer.GetInitReference()),"GDirect3DDevice->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,BackBuffer.GetInitReference())");
				BackBuffer = new FD3D9Surface(
					(FD3D9Texture2D*)NULL,
					PF_A8R8G8B8,
					NULL,
					D3DBackBuffer
					);

				// Notify all initialized FRenderResources that there's a valid RHI device to create their RHI resources for now.
				check(!GIsRHIInitialized);
				GIsRHIInitialized = TRUE;
				for(TLinkedList<FRenderResource*>::TIterator ResourceIt(FRenderResource::GetResourceList());ResourceIt;ResourceIt.Next())
				{
					ResourceIt->InitDynamicRHI();
				}
				for(TLinkedList<FRenderResource*>::TIterator ResourceIt(FRenderResource::GetResourceList());ResourceIt;ResourceIt.Next())
				{
					ResourceIt->InitRHI();
				}

				// Store the device/vendor ID
				D3DADAPTER_IDENTIFIER9 GPUAdapterID;
				appMemzero(&GPUAdapterID, sizeof(GPUAdapterID));
				{
					D3DDEVICE_CREATION_PARAMETERS D3DCP;
					UBOOL bGotAdapaterIdentifier = FALSE;
					if (SUCCEEDED(Direct3DDevice->GetCreationParameters(&D3DCP)))
					{
						if(SUCCEEDED(GDirect3D->GetAdapterIdentifier(D3DCP.AdapterOrdinal, 0, &GPUAdapterID)))
						{
							bGotAdapaterIdentifier = TRUE;
						}
					}
					if (!bGotAdapaterIdentifier)
					{
						debugf(NAME_Init, TEXT("GetAdapterIdentifier failed. Cannot determine the GPU type"));
					}
				}
				GPUVendorID = GPUAdapterID.VendorId;

				// Recent ATI drivers analyze a texture's mips on upload to see if it is eligible for filtering
				// optimizations. This disables the check so filtering optimizations take place all the time.
				if (GPUVendorID == GGPUVendorATI)
				{
					Direct3DDevice->SetRenderState(D3DRS_POINTSIZE, 0x7fa02001);
				}
			}

			// Update saved device settings.
			DeviceSizeX = NewDeviceSizeX;
			DeviceSizeY = NewDeviceSizeY;
			DeviceWindow = NewDeviceWindow;
			bIsFullscreenDevice = NewDeviceFullscreen;
			bDeviceLost = FALSE;

			// Set the global variables which are accessed by other subsystems.
			GLegacyDirect3DDevice9 = Direct3DDevice;

			// Tell the windows to redraw when they can.
			for(INT ViewportIndex = 0;ViewportIndex < Viewports.Num();ViewportIndex++)
			{
				FD3D9Viewport* D3DViewport = Viewports(ViewportIndex);
				::PostMessage( (HWND) D3DViewport->GetWindowHandle(), WM_PAINT, 0, 0 );
			}
		}
		bCachedAllowFloatingPointRenderTargets = GSystemSettings.bAllowFloatingPointRenderTargets;
	}
}

void FD3D9DynamicRHI::GetSupportedResolution(UINT& Width,UINT& Height)
{
	// PORT3240: retail 0x110CFE10 creates GDirect3D here when it does not exist yet.
	D3D9CreateDirect3D();

	// Determine the adapter and device type to use.
	UINT AdapterIndex = D3DADAPTER_DEFAULT;
	D3DDEVTYPE DeviceType = DEBUG_SHADERS ? D3DDEVTYPE_REF : D3DDEVTYPE_HAL;

	// Find the screen size that most closely matches the desired resolution.
	D3DDISPLAYMODE BestMode = { 0, 0, 0, D3DFMT_A8R8G8B8 };
	UINT InitializedMode = FALSE;
	UINT NumAdapterModes = GDirect3D->GetAdapterModeCount(AdapterIndex,D3DFMT_X8R8G8B8);
	for(UINT ModeIndex = 0;ModeIndex < NumAdapterModes;ModeIndex++)
	{
		D3DDISPLAYMODE DisplayMode;
		GDirect3D->EnumAdapterModes(AdapterIndex,D3DFMT_X8R8G8B8,ModeIndex,&DisplayMode);

		UBOOL IsEqualOrBetterWidth = Abs((INT)DisplayMode.Width - (INT)Width) <= Abs((INT)BestMode.Width - (INT)Width);
		UBOOL IsEqualOrBetterHeight = Abs((INT)DisplayMode.Height - (INT)Height) <= Abs((INT)BestMode.Height - (INT)Height);
		if(!InitializedMode || (IsEqualOrBetterWidth && IsEqualOrBetterHeight))
		{
			BestMode = DisplayMode;
			InitializedMode = TRUE;
		}
	}
	check(InitializedMode);
	Width = BestMode.Width;
	Height = BestMode.Height;
}

/**
 *	Retrieve available screen resolutions.
 *
 *	@param	ResolutionLists		TArray<TArray<FScreenResolutionRHI>> parameter that will be filled in.
 *	@param	bIgnoreRefreshRate	If TRUE, ignore refresh rates.
 *
 *	@return	UBOOL				TRUE if successfully filled the array
 */
UBOOL FD3D9DynamicRHI::GetAvailableResolutions(TArray<FScreenResolutionArray>& ResolutionLists, UBOOL bIgnoreRefreshRate)
{
	if (!GDirect3D)
	{
		return FALSE;
	}

	INT MinAllowableResolutionX = 0;
	INT MinAllowableResolutionY = 0;
	INT MaxAllowableResolutionX = 10480;
	INT MaxAllowableResolutionY = 10480;
	INT MinAllowableRefreshRate = 0;
	INT MaxAllowableRefreshRate = 10480;

	GConfig->GetInt(TEXT("WinDrv.WindowsClient"), TEXT("MinAllowableResolutionX"), MinAllowableResolutionX, GEngineIni);
	GConfig->GetInt(TEXT("WinDrv.WindowsClient"), TEXT("MinAllowableResolutionY"), MinAllowableResolutionY, GEngineIni);
	GConfig->GetInt(TEXT("WinDrv.WindowsClient"), TEXT("MaxAllowableResolutionX"), MaxAllowableResolutionX, GEngineIni);
	GConfig->GetInt(TEXT("WinDrv.WindowsClient"), TEXT("MaxAllowableResolutionY"), MaxAllowableResolutionY, GEngineIni);
	GConfig->GetInt(TEXT("WinDrv.WindowsClient"), TEXT("MinAllowableRefreshRate"), MinAllowableRefreshRate, GEngineIni);
	GConfig->GetInt(TEXT("WinDrv.WindowsClient"), TEXT("MaxAllowableRefreshRate"), MaxAllowableRefreshRate, GEngineIni);

	if (MaxAllowableResolutionX == 0)
	{
		MaxAllowableResolutionX = 10480;
	}
	if (MaxAllowableResolutionY == 0)
	{
		MaxAllowableResolutionY = 10480;
	}
	if (MaxAllowableRefreshRate == 0)
	{
		MaxAllowableRefreshRate = 10480;
	}

	INT AdapterCount = GDirect3D->GetAdapterCount();
	for (INT AdapterIndex = 0; AdapterIndex < AdapterCount; AdapterIndex++)
	{
		INT TempIndex = ResolutionLists.AddZeroed();
		FScreenResolutionArray& ResolutionArray = ResolutionLists(TempIndex);
		INT ModeCount = GDirect3D->GetAdapterModeCount(AdapterIndex, D3DFMT_X8R8G8B8);
		for (INT ModeIndex = 0; ModeIndex < ModeCount; ModeIndex++)
		{
			D3DDISPLAYMODE DisplayMode;
			HRESULT d3dResult = GDirect3D->EnumAdapterModes(AdapterIndex, D3DFMT_X8R8G8B8, ModeIndex, &DisplayMode);
			if (d3dResult == D3D_OK)
			{
				if (((INT)DisplayMode.Width >= MinAllowableResolutionX) &&
					((INT)DisplayMode.Width <= MaxAllowableResolutionX) &&
					((INT)DisplayMode.Height >= MinAllowableResolutionY) &&
					((INT)DisplayMode.Height <= MaxAllowableResolutionY)
					)
				{
					UBOOL bAddIt = TRUE;
					if (bIgnoreRefreshRate == FALSE)
					{
						if (((INT)DisplayMode.RefreshRate < MinAllowableRefreshRate) ||
							((INT)DisplayMode.RefreshRate > MaxAllowableRefreshRate)
							)
						{
							continue;
						}
					}
					else
					{
						// See if it is in the list already
						for (INT CheckIndex = 0; CheckIndex < ResolutionArray.Num(); CheckIndex++)
						{
							FScreenResolutionRHI& CheckResolution = ResolutionArray(CheckIndex);
							if ((CheckResolution.Width == DisplayMode.Width) &&
								(CheckResolution.Height == DisplayMode.Height))
							{
								// Already in the list...
								bAddIt = FALSE;
								break;
							}
						}
					}

					if (bAddIt)
					{
						// Add the mode to the list
						INT Temp2Index = ResolutionArray.AddZeroed();
						FScreenResolutionRHI& ScreenResolution = ResolutionArray(Temp2Index);

						ScreenResolution.Width = DisplayMode.Width;
						ScreenResolution.Height = DisplayMode.Height;
						ScreenResolution.RefreshRate = DisplayMode.RefreshRate;
					}
				}
			}
		}
	}

	return TRUE;
}

/**
 * Retail 0x110CFB90.
 */
void FD3D9DynamicRHI::CleanupD3DDevice()
{
	check( IsInGameThread() );
	if(GIsRHIInitialized)
	{
		// Ask all initialized FRenderResources to release their RHI resources.
		for(TLinkedList<FRenderResource*>::TIterator ResourceIt(FRenderResource::GetResourceList());ResourceIt;ResourceIt.Next())
		{
			ResourceIt->ReleaseRHI();
		}
		for(TLinkedList<FRenderResource*>::TIterator ResourceIt(FRenderResource::GetResourceList());ResourceIt;ResourceIt.Next())
		{
			ResourceIt->ReleaseDynamicRHI();
		}

		// Reset the RHI initialized flag.
		GIsRHIInitialized = FALSE;

		// Let the full screen movie player release its render resources (retail slot 14).
		if(GFullScreenMovie)
		{
			GFullScreenMovie->ReleaseRenderResources();
		}

		// Release the device and its BackBuffer.
		Direct3DDevice = NULL;
		BackBuffer = NULL;
	}
}
