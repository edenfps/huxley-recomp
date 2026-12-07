/*=============================================================================
	D3D9VertexBuffer.cpp: D3D viewport RHI implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/


#include "D3D9DrvPrivate.h"

/** Retail 0x123EDDFC (D3D9Commands.cpp): the view whose pixel shader parameters were last set. */
extern const FSceneView* GD3D9CachedView;

//
// Globals.
//

FD3D9Viewport::FD3D9Viewport(FD3D9DynamicRHI* InD3DRHI,void* InWindowHandle,UINT InSizeX,UINT InSizeY,UBOOL bInIsFullscreen):
	D3DRHI(InD3DRHI),
	WindowHandle(InWindowHandle),
	SizeX(InSizeX),
	SizeY(InSizeY),
	bIsFullscreen(bInIsFullscreen)
{
	D3DRHI->Viewports.AddItem(this);
	D3DRHI->UpdateD3DDeviceFromViewports();
}

FD3D9Viewport::~FD3D9Viewport()
{
	D3DRHI->Viewports.RemoveItem(this);
	D3DRHI->UpdateD3DDeviceFromViewports();
}

void FD3D9Viewport::Resize(UINT InSizeX,UINT InSizeY,UBOOL bInIsFullscreen)
{
	SizeX = InSizeX;
	SizeY = InSizeY;
	bIsFullscreen = bInIsFullscreen;
	D3DRHI->UpdateD3DDeviceFromViewports();
}

/*=============================================================================
 *	The following RHI functions must be called from the main thread.
 *=============================================================================*/
FViewportRHIRef FD3D9DynamicRHI::CreateViewport(void* WindowHandle,UINT SizeX,UINT SizeY,UBOOL bIsFullscreen)
{
	check( IsInGameThread() );
	return new FD3D9Viewport(this,WindowHandle,SizeX,SizeY,bIsFullscreen);
}

void FD3D9DynamicRHI::ResizeViewport(FViewportRHIParamRef ViewportRHI,UINT SizeX,UINT SizeY,UBOOL bIsFullscreen)
{
	DYNAMIC_CAST_D3DRESOURCE(Viewport,Viewport);

	check( IsInGameThread() );
	Viewport->Resize(SizeX,SizeY,bIsFullscreen);
}

void FD3D9DynamicRHI::Tick( FLOAT DeltaTime )
{
	check( IsInGameThread() );

	// Check to see if the device has been lost.
	if ( bDeviceLost )
	{
		UpdateD3DDeviceFromViewports();
	}
}

/*=============================================================================
 *	Viewport functions.
 *=============================================================================*/

void FD3D9DynamicRHI::BeginDrawingViewport(FViewportRHIParamRef ViewportRHI)
{
	DYNAMIC_CAST_D3DRESOURCE(Viewport,Viewport);

	SCOPE_CYCLE_COUNTER(STAT_D3D9PresentTime);

	// PORT3240: retail 0x110CF680 assertion text (D3DViewport.cpp:158)
	#define GD3DDrawingViewport DrawingViewport
	check(!GD3DDrawingViewport);
	#undef GD3DDrawingViewport
	DrawingViewport = Viewport;

	// Wait for the device to begin rendering the previous frame before starting a new frame.
	FrameSyncEvent.WaitForCompletion();
	FrameSyncEvent.IssueEvent();

	// Tell D3D we're going to start rendering.
	Direct3DDevice->BeginScene();

	// update any resources that needed a deferred update
	FDeferredUpdateResource::UpdateResources();

	// Set the configured D3D render state.
	for(INT SamplerIndex = 0;SamplerIndex < 16;SamplerIndex++)
	{
		Direct3DDevice->SetSamplerState(SamplerIndex,D3DSAMP_MAXANISOTROPY,Clamp(GSystemSettings.MaxAnisotropy,1,16));
	}

	// Set the render target and viewport.
	SetRenderTarget(BackBuffer, FSurfaceRHIRef());

	// Nvidia hardware: retail 0x110CF680 sets the driver hack render state (D3DRS_ADAPTIVETESS_Y = 'COPM') unconditionally every frame.
	if(GPUVendorID == 0x10DE)
	{
		Direct3DDevice->SetRenderState(D3DRS_ADAPTIVETESS_Y, MAKEFOURCC('C','O','P','M'));
	}
}

void FD3D9DynamicRHI::EndDrawingViewport(FViewportRHIParamRef ViewportRHI,UBOOL bPresent,UBOOL bLockToVsync)
{
	DYNAMIC_CAST_D3DRESOURCE(Viewport,Viewport);

	SCOPE_CYCLE_COUNTER(STAT_D3D9PresentTime);
#if PORT3240_TESTHOOKS
	{ extern volatile LONG GPort3240DrawStats[6]; extern volatile LONG GPort3240FrameTrace; extern void Port3240FrameTraceBegin(); if( bPresent ) { GPort3240DrawStats[5]++; if( GPort3240FrameTrace == 1 ) { debugf(TEXT("FRAMETRACE Present")); GPort3240FrameTrace = 0; } else if( GPort3240FrameTrace == 2 ) { Port3240FrameTraceBegin(); GPort3240FrameTrace = 1; debugf(TEXT("FRAMETRACE BEGIN")); } } }	// PORT3240 TEMP drawstats
#endif

	check(DrawingViewport.GetReference() == Viewport);
	DrawingViewport = NULL;
	// Retail 0x110CF820 forgets the view whose pixel shader parameters were set.
	GD3D9CachedView = NULL;

	// Clear references the device might have to resources.
	Direct3DDevice->SetRenderTarget(0,*BackBuffer);
	Direct3DDevice->SetDepthStencilSurface(NULL);

	for(UINT TextureIndex = 0;TextureIndex < 16;TextureIndex++)
	{
		Direct3DDevice->SetTexture(TextureIndex,NULL);
	}

	Direct3DDevice->SetVertexShader(NULL);

	for(UINT StreamIndex = 0;StreamIndex < 16;StreamIndex++)
	{
		Direct3DDevice->SetStreamSource(StreamIndex,NULL,0,0);
	}

	Direct3DDevice->SetIndices(NULL);
	Direct3DDevice->SetPixelShader(NULL);

	// We don't want xLiveRender here, because it would be on top of our cursor.
	// So xLiveRender is moved to UnUserInterface.cpp, just before cursor rendering.

	// Tell D3D we're done rendering.
	Direct3DDevice->EndScene();

	if(bPresent)
	{
		// Present the back buffer to the viewport window.
		HRESULT Result;
		if(Viewport->IsFullscreen())
		{
			Result = Direct3DDevice->Present(NULL,NULL,NULL,NULL);
		}
		else
		{
			RECT SourceRect;
			SourceRect.left		= SourceRect.top = 0;
			SourceRect.right	= Viewport->GetSizeX();
			SourceRect.bottom	= Viewport->GetSizeY();
			Result				= Direct3DDevice->Present(&SourceRect,NULL,(HWND)Viewport->GetWindowHandle(),NULL);
		}

		// Detect a lost device.
		if(Result == D3DERR_DEVICELOST)
		{
			// This variable is checked periodically by the main thread.
			bDeviceLost = TRUE;
		}
		else
		{
			VERIFYD3DRESULT(Result);
		}
	}
}

FSurfaceRHIRef FD3D9DynamicRHI::GetViewportBackBuffer(FViewportRHIParamRef Viewport)
{
	return BackBuffer.GetReference();
}
