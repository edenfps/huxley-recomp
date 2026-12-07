/*=============================================================================
	D3D9RenderTarget.cpp: D3D render target implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/


#include "D3D9DrvPrivate.h"
#include "BatchedElements.h"
#include "ScreenRendering.h"

/** An option to emulate platforms which require resolving surfaces to a texture before sampling. */
#define REQUIRE_D3D_RESOLVE 0


#if PORT3240_TESTHOOKS
/** PORT3240 diagnostics (-SCENEDIAG=n, n>=10): logs the centre pixel of a render target / resolve texture surface. */
static FLOAT DiagHalfToFloat(WORD H)
{
	const INT Sign = (H >> 15) & 1; const INT Exp = (H >> 10) & 31; const INT Man = H & 1023;
	FLOAT V;
	if(Exp == 0) V = (FLOAT)Man * (1.0f/1024.0f) * (1.0f/16384.0f);
	else if(Exp == 31) V = Man ? 1e30f : 3e38f;
	else V = (1.0f + (FLOAT)Man/1024.0f) * (FLOAT)appPow(2.0f,(FLOAT)(Exp-15));
	return Sign ? -V : V;
}
static void DiagLogCenter(IDirect3DDevice9* Device, IDirect3DSurface9* Surface, const TCHAR* Tag)
{
	static INT DiagMode = -1;
	static INT Count = 0;
	if(DiagMode < 0) { DiagMode = 0; Parse(appCmdLine(), TEXT("SCENEDIAG="), DiagMode); }
	static UBOOL bDstDue = FALSE;
	if(DiagMode < 10 || !Surface) return;
	if(Tag[8] == 's') { if((Count++ % 60) != 0) return; bDstDue = TRUE; }
	else { if(!bDstDue) return; bDstDue = FALSE; }
	D3DSURFACE_DESC Desc;
	if(FAILED(Surface->GetDesc(&Desc))) return;
	TRefCountPtr<IDirect3DSurface9> Sys;
	HRESULT hr = Device->CreateOffscreenPlainSurface(Desc.Width,Desc.Height,Desc.Format,D3DPOOL_SYSTEMMEM,Sys.GetInitReference(),NULL);
	if(FAILED(hr)) { debugf(TEXT("SCENEDIAG readback %s: CreateOffscreenPlainSurface failed %08x fmt=%d"),Tag,hr,(INT)Desc.Format); return; }
	hr = Device->GetRenderTargetData(Surface,Sys);
	if(FAILED(hr)) { debugf(TEXT("SCENEDIAG readback %s: GetRenderTargetData failed %08x (fmt=%d %dx%d usage=%x)"),Tag,hr,(INT)Desc.Format,Desc.Width,Desc.Height,Desc.Usage); return; }
	D3DLOCKED_RECT LR;
	if(FAILED(Sys->LockRect(&LR,NULL,D3DLOCK_READONLY))) return;
	const BYTE* Row = (const BYTE*)LR.pBits + LR.Pitch * (Desc.Height/2);
	if(Desc.Format == D3DFMT_A16B16G16R16F)
	{
		const WORD* P = (const WORD*)Row + 4 * (Desc.Width/2);
		debugf(TEXT("SCENEDIAG readback %s: fp16 %dx%d centre RGBA = %f %f %f %f"),Tag,Desc.Width,Desc.Height,DiagHalfToFloat(P[0]),DiagHalfToFloat(P[1]),DiagHalfToFloat(P[2]),DiagHalfToFloat(P[3]));
	}
	else if(Desc.Format == D3DFMT_A8R8G8B8 || Desc.Format == D3DFMT_X8R8G8B8)
	{
		const BYTE* P = Row + 4 * (Desc.Width/2);
		debugf(TEXT("SCENEDIAG readback %s: 8888 %dx%d centre BGRA = %d %d %d %d"),Tag,Desc.Width,Desc.Height,P[0],P[1],P[2],P[3]);
	}
	else
	{
		debugf(TEXT("SCENEDIAG readback %s: format %d %dx%d"),Tag,(INT)Desc.Format,Desc.Width,Desc.Height);
	}
	Sys->UnlockRect();
}
#define DIAG_LOG_CENTER(Device,Surface,Tag) DiagLogCenter(Device,Surface,Tag)
#else
#define DIAG_LOG_CENTER(Device,Surface,Tag)
#endif // PORT3240_TESTHOOKS

/**
* Copies the contents of the given surface to its resolve target texture.
* @param SourceSurface - surface with a resolve texture to copy to
* @param bKeepOriginalSurface - TRUE if the original surface will still be used after this function so must remain valid
* @param ResolveParams - optional resolve params
*/
void FD3D9DynamicRHI::CopyToResolveTarget(FSurfaceRHIParamRef SourceSurfaceRHI, UBOOL bKeepOriginalSurface, const FResolveParams& ResolveParams)
{
	DYNAMIC_CAST_D3DRESOURCE(Surface,SourceSurface);

	if( SourceSurface->Texture2D &&
		(REQUIRE_D3D_RESOLVE || 
		 SourceSurface->Texture2D != SourceSurface->ResolveTargetTexture2D ||
		 SourceSurface->ResolveTargetTextureCube) )
	{
		// surface can't be a part of both 2d/cube textures
		D3D9_CHECK_TEXT(!(SourceSurface->Texture2D && SourceSurface->TextureCube),"!(SourceSurface.Texture2D && SourceSurface.TextureCube)");	// PORT3240: retail 0x110D5A60 texts
		// surface can't have both 2d/cube resolve target textures
		D3D9_CHECK_TEXT(!(SourceSurface->ResolveTargetTexture2D && SourceSurface->ResolveTargetTextureCube),"!(IsValidRef(SourceSurface.ResolveTargetTexture2D) && IsValidRef(SourceSurface.ResolveTargetTextureCube))");

		// Get a handle for the destination surface.
		TRefCountPtr<IDirect3DSurface9> DestinationSurface;
		// resolving to 2d texture
		if( SourceSurface->ResolveTargetTexture2D )
		{
			// get level 0 surface from 2d texture
			VERIFYD3DRESULT_TEXT((*SourceSurface->ResolveTargetTexture2D)->GetSurfaceLevel(0,DestinationSurface.GetInitReference()),"SourceSurface.ResolveTargetTexture2D->GetSurfaceLevel(0,DestinationSurface.GetInitReference())");
		}
		// resolving to cube texture
		else
		{
			// get cube face from cube texture
			VERIFYD3DRESULT_TEXT((*SourceSurface->ResolveTargetTextureCube)->GetCubeMapSurface(
				GetD3DCubeFace(ResolveParams.CubeFace),0,DestinationSurface.GetInitReference()),"SourceSurface.ResolveTargetTextureCube->GetCubeMapSurface( GetD3DCubeFace(ResolveParams.CubeFace),0,DestinationSurface.GetInitReference())");
		}		

		// Construct a temporary FTexture to represent the source surface.
		FTexture TempTexture;
		TempTexture.SamplerStateRHI = TStaticSamplerState<SF_Nearest,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI();
		TempTexture.TextureRHI = SourceSurface->Texture2D;
		// Retail 0x110D5A60: the temporary texture takes the sRGB bit stored in the surface.
		TempTexture.bSRGB = SourceSurface->bSRGB;

		// Determine the destination surface size.
		D3DSURFACE_DESC DestinationDesc;
		VERIFYD3DRESULT(DestinationSurface->GetDesc(&DestinationDesc));

		// Generate the vertices used to copy from the source surface to the destination surface.
		// Retail 0x110D5A60 always resolves the whole surface: the ResolveParams RECT (X1..Y2) is not read, only the texture coordinate rectangle (MinU..MaxV).
		const FLOAT MinX = -1.0f - GPixelCenterOffset / ((FLOAT)DestinationDesc.Width * 0.5f);
		const FLOAT MaxX = +1.0f - GPixelCenterOffset / ((FLOAT)DestinationDesc.Width * 0.5f);
		const FLOAT MinY = +1.0f + GPixelCenterOffset / ((FLOAT)DestinationDesc.Height * 0.5f);
		const FLOAT MaxY = -1.0f + GPixelCenterOffset / ((FLOAT)DestinationDesc.Height * 0.5f);
		const FLOAT MinU = ResolveParams.MinU;
		const FLOAT MinV = ResolveParams.MinV;
		const FLOAT MaxU = ResolveParams.MaxU;
		const FLOAT MaxV = ResolveParams.MaxV;

		DIAG_LOG_CENTER(Direct3DDevice,(IDirect3DSurface9*)*SourceSurface,TEXT("resolve-src"));
		FBatchedElements BatchedElements;
		INT V00 = BatchedElements.AddVertex(FVector4(MinX,MinY,0,1),FVector2D(MinU,MinV),FColor(255,255,255),FHitProxyId());
		INT V10 = BatchedElements.AddVertex(FVector4(MaxX,MinY,0,1),FVector2D(MaxU,MinV),FColor(255,255,255),FHitProxyId());
		INT V01 = BatchedElements.AddVertex(FVector4(MinX,MaxY,0,1),FVector2D(MinU,MaxV),FColor(255,255,255),FHitProxyId());
		INT V11 = BatchedElements.AddVertex(FVector4(MaxX,MaxY,0,1),FVector2D(MaxU,MaxV),FColor(255,255,255),FHitProxyId());

		// Set the destination texture as the render target.
		Direct3DDevice->SetRenderTarget(0,DestinationSurface);
		// Retail 0x110D5A60: the resolve copy is written without sRGB conversion.
		Direct3DDevice->SetRenderState(D3DRS_SRGBWRITEENABLE,FALSE);

		// No alpha blending, no depth tests or writes.
		RHISetBlendState(TStaticBlendState<>::GetRHI());
		RHISetDepthState(TStaticDepthState<FALSE,CF_Always>::GetRHI());

		// Draw a quad using the generated vertices. Retail 0x110D5A60 passes the extra AddTriangle flag as "texture coordinates are the full 0,0,1,1 rectangle".
		const UBOOL bFullUVRect = ResolveParams.MinU == 0.0f && ResolveParams.MinV == 0.0f && ResolveParams.MaxU == 1.0f && ResolveParams.MaxV == 1.0f;
		BatchedElements.AddTriangle(V00,V10,V11,&TempTexture,BLEND_Opaque,bFullUVRect);
		BatchedElements.AddTriangle(V00,V11,V01,&TempTexture,BLEND_Opaque,bFullUVRect);
		BatchedElements.Draw(FMatrix::Identity,DestinationDesc.Width,DestinationDesc.Height,FALSE,1.0f);
		DIAG_LOG_CENTER(Direct3DDevice,DestinationSurface,TEXT("resolve-dst"));
	}
}

void FD3D9DynamicRHI::CopyFromResolveTargetFast(FSurfaceRHIParamRef DestSurface)
{
	// these need to be referenced in order for the FScreenVertexShader/FScreenPixelShader types to not be compiled out on PC
	TShaderMapRef<FScreenVertexShader> ScreenVertexShader(GetGlobalShaderMap());
	TShaderMapRef<FScreenPixelShader> ScreenPixelShader(GetGlobalShaderMap());
}

void FD3D9DynamicRHI::CopyFromResolveTarget(FSurfaceRHIParamRef DestSurface)
{
}

/**
 * PORT3240: the texture the surface renders into. Retail keeps it beside the surface (the scene colour's at GSceneRenderTargets +0x94)
 * and samples it while the scene colour is unresolved (FSceneTextureShaderParameters::Set 0x10FB41E8, FinishRenderViewTarget 0x110ABC34).
 * A dedicated targetable surface renders into its own texture; a surface taken from its resolve target texture renders into that.
 */
FTexture2DRHIRef FD3D9DynamicRHI::GetSurfaceTargetableTexture(FSurfaceRHIParamRef SurfaceRHI)
{
	DYNAMIC_CAST_D3DRESOURCE(Surface,Surface);
	if( !Surface )
	{
		return FTexture2DRHIRef();
	}
	return IsValidRef(Surface->Texture2D) ? FTexture2DRHIRef(Surface->Texture2D.GetReference()) : FTexture2DRHIRef(Surface->ResolveTargetTexture2D.GetReference());
}

/** PORT3240: stores the sRGB bit of the resolve target texture reference in the new surface (retail 0x110D5200 / 0x110D5690 extra argument). */
static FD3D9Surface* SetSurfaceSRGB(UBOOL bSRGB,FD3D9Surface* Surface)
{
	Surface->bSRGB = bSRGB;
	return Surface;
}

/**
* Creates a RHI surface that can be bound as a render target.
* Note that a surface cannot be created which is both resolvable AND readable.
* @param SizeX - The width of the surface to create.
* @param SizeY - The height of the surface to create.
* @param Format - The surface format to create.
* @param ResolveTargetTexture - The 2d texture which the surface will be resolved to.  It must have been allocated with bResolveTargetable=TRUE
* @param Flags - Surface creation flags
* @param UsageStr - Text describing usage for this surface
* @return The surface that was created.
*/
FSurfaceRHIRef FD3D9DynamicRHI::CreateTargetableSurface(
	UINT SizeX,
	UINT SizeY,
	BYTE Format,
	FTexture2DRHIParamRef ResolveTargetTextureRHI,
	UBOOL bSRGB,
	DWORD Flags,
	const TCHAR* UsageStr
	)
{
	DYNAMIC_CAST_D3DRESOURCE(Texture2D,ResolveTargetTexture);

	UBOOL bDepthFormat = (Format == PF_DepthStencil || Format == PF_ShadowDepth|| Format == PF_FilteredShadowDepth || Format == PF_D24);

	if(ResolveTargetTexture)
	{
		checkMsg(!(Flags&TargetSurfCreate_Readable),TEXT("Cannot allocate resolvable surfaces with the readable flag."));

		if((Flags&TargetSurfCreate_Dedicated) || REQUIRE_D3D_RESOLVE)
		{
			// Create a targetable texture.
			TRefCountPtr<IDirect3DTexture9> TargetableTexture;
			VERIFYD3DRESULT_TEXT(Direct3DDevice->CreateTexture(
				SizeX,
				SizeY,
				1,
				bDepthFormat ? D3DUSAGE_DEPTHSTENCIL : D3DUSAGE_RENDERTARGET,
				(D3DFORMAT)GPixelFormats[Format].PlatformFormat,
				D3DPOOL_DEFAULT,
				TargetableTexture.GetInitReference(),
				NULL
				),"GDirect3DDevice->CreateTexture( SizeX, SizeY, 1, bDepthFormat ? D3DUSAGE_DEPTHSTENCIL : D3DUSAGE_RENDERTARGET, (D3DFORMAT)GPixelFormats[Format].PlatformFormat, D3DPOOL_DEFAULT, TargetableTexture.GetInitReference(), NULL )");

			// Retrieve the texture's surface.
			TRefCountPtr<IDirect3DSurface9> TargetableSurface;
			VERIFYD3DRESULT(TargetableTexture->GetSurfaceLevel(0,TargetableSurface.GetInitReference()));

			return SetSurfaceSRGB(bSRGB,new FD3D9Surface(
				ResolveTargetTexture,
				(EPixelFormat)Format,
				new FD3D9Texture2D(FALSE,FALSE,TargetableTexture),
				TargetableSurface
				));
		}
		else
		{
			// Simply return resolve target texture's surface.
			TRefCountPtr<IDirect3DSurface9> TargetableSurface;
			VERIFYD3DRESULT_TEXT((*ResolveTargetTexture)->GetSurfaceLevel(0,TargetableSurface.GetInitReference()),"ResolveTargetTexture->GetSurfaceLevel(0,TargetableSurface.GetInitReference())");

			return SetSurfaceSRGB(bSRGB,new FD3D9Surface(
				ResolveTargetTexture,
				(EPixelFormat)Format,
				ResolveTargetTexture,
				TargetableSurface
				));
		}
	}
	else
	{
		checkMsg((Flags&TargetSurfCreate_Dedicated),TEXT("Cannot allocated non-dedicated unresolvable surfaces."));

		if(bDepthFormat)
		{
			// Create a depth-stencil target surface.
			TRefCountPtr<IDirect3DSurface9> Surface;
			VERIFYD3DRESULT_TEXT(Direct3DDevice->CreateDepthStencilSurface(
				SizeX,
				SizeY,
				(D3DFORMAT)GPixelFormats[Format].PlatformFormat,
				D3DMULTISAMPLE_NONE,
				0,
				TRUE,
				Surface.GetInitReference(),
				NULL
				),"GDirect3DDevice->CreateDepthStencilSurface( SizeX, SizeY, (D3DFORMAT)GPixelFormats[Format].PlatformFormat, D3DMULTISAMPLE_NONE, 0, TRUE, Surface.GetInitReference(), NULL )");
			return SetSurfaceSRGB(bSRGB,new FD3D9Surface(
				(FD3D9Texture2D*)NULL,
				(EPixelFormat)Format,
				NULL,
				Surface
				));
		}
		else
		{
			checkMsg((Flags&TargetSurfCreate_Readable),TEXT("Surface created which isn't readable or resolvable.  Is that intentional?"));

			// Create a render target surface.
			TRefCountPtr<IDirect3DSurface9> Surface;
			VERIFYD3DRESULT_TEXT(Direct3DDevice->CreateRenderTarget(
				SizeX,
				SizeY,
				(D3DFORMAT)GPixelFormats[Format].PlatformFormat,
				D3DMULTISAMPLE_NONE,
				0,
				(Flags&TargetSurfCreate_Readable),
				Surface.GetInitReference(),
				NULL
				),"GDirect3DDevice->CreateRenderTarget( SizeX, SizeY, (D3DFORMAT)GPixelFormats[Format].PlatformFormat, D3DMULTISAMPLE_NONE, 0, (Flags&TargetSurfCreate_Readable), Surface.GetInitReference(), NULL )");
			return SetSurfaceSRGB(bSRGB,new FD3D9Surface(
				(FD3D9Texture2D*)NULL,
				(EPixelFormat)Format,
				NULL,
				Surface
				));
		}
	}
}

/**
* Creates a RHI surface that can be bound as a render target and can resolve w/ a cube texture
* Note that a surface cannot be created which is both resolvable AND readable.
* @param SizeX - The width of the surface to create.
* @param Format - The surface format to create.
* @param ResolveTargetTexture - The cube texture which the surface will be resolved to.  It must have been allocated with bResolveTargetable=TRUE
* @param CubeFace - face from resolve texture to use as surface
* @param Flags - Surface creation flags
* @param UsageStr - Text describing usage for this surface
* @return The surface that was created.
*/
FSurfaceRHIRef FD3D9DynamicRHI::CreateTargetableCubeSurface(
	UINT SizeX,
	BYTE Format,
	FTextureCubeRHIParamRef ResolveTargetTextureRHI,
	UBOOL bSRGB,
	ECubeFace CubeFace,
	DWORD Flags,
	const TCHAR* UsageStr
	)
{
	DYNAMIC_CAST_D3DRESOURCE(TextureCube,ResolveTargetTexture);

	check(Format != PF_DepthStencil);
	if(!ResolveTargetTexture)
	{
		checkMsg(FALSE,TEXT("No resolve target cube texture specified.  Just use RHICreateTargetableSurface instead."));
	}
	else
	{
		checkMsg(!(Flags&TargetSurfCreate_Readable),TEXT("Cannot allocate resolvable surfaces with the readable flag."));

		// create a dedicated texture which contains the target surface
		if((Flags&TargetSurfCreate_Dedicated) || REQUIRE_D3D_RESOLVE)
		{
			// Create a targetable texture.
			TRefCountPtr<IDirect3DTexture9> TargetableTexture;
			VERIFYD3DRESULT_TEXT(Direct3DDevice->CreateTexture(
				SizeX,
				SizeX,
				1,
				(Format == PF_ShadowDepth) ? D3DUSAGE_DEPTHSTENCIL : D3DUSAGE_RENDERTARGET,
				(D3DFORMAT)GPixelFormats[Format].PlatformFormat,
				D3DPOOL_DEFAULT,
				TargetableTexture.GetInitReference(),
				NULL
				),"GDirect3DDevice->CreateTexture( SizeX, SizeX, 1, (Format == PF_ShadowDepth) ? D3DUSAGE_DEPTHSTENCIL : D3DUSAGE_RENDERTARGET, (D3DFORMAT)GPixelFormats[Format].PlatformFormat, D3DPOOL_DEFAULT, TargetableTexture.GetInitReference(), NULL )");

			// Retrieve the texture's surface.
			TRefCountPtr<IDirect3DSurface9> TargetableSurface;
			VERIFYD3DRESULT(TargetableTexture->GetSurfaceLevel(0,TargetableSurface.GetInitReference()));

			// use a dedicated texture for the target and the cube texture for resolves
			return SetSurfaceSRGB(bSRGB,new FD3D9Surface(
				ResolveTargetTexture,
				(EPixelFormat)Format,
				new FD3D9Texture2D(FALSE,FALSE,TargetableTexture),
				TargetableSurface
				));
		}
		// use a surface from the resolve texture
		else
		{
			// Simply return resolve target texture's surface corresponding to the given CubeFace.
			TRefCountPtr<IDirect3DSurface9> TargetableSurface;
			VERIFYD3DRESULT_TEXT((*ResolveTargetTexture)->GetCubeMapSurface(GetD3DCubeFace(CubeFace),0,TargetableSurface.GetInitReference()),"ResolveTargetTexture->GetCubeMapSurface(GetD3DCubeFace(CubeFace),0,TargetableSurface.GetInitReference())");

			// use the same cube texture as the resolve and target textures 
			return SetSurfaceSRGB(bSRGB,new FD3D9Surface(
				ResolveTargetTexture,
				(EPixelFormat)Format,
				ResolveTargetTexture,
				TargetableSurface
				));
		}
	}

	return NULL;
}


/**
* Helper for storing IEEE 32 bit float components
*/
struct FFloatIEEE
{
	union
	{
		struct
		{
			DWORD	Mantissa : 23,
					Exponent : 8,
					Sign : 1;
		} Components;

		FLOAT	Float;
	};
};

/**
* Helper for storing 16 bit float components
*/
struct FD3DFloat16
{
	union
	{
		struct
		{
			WORD	Mantissa : 10,
					Exponent : 5,
					Sign : 1;
		} Components;

		WORD	Encoded;
	};

	/**
	* @return full 32 bit float from the 16 bit value
	*/
	operator FLOAT()
	{
		FFloatIEEE	Result;

		Result.Components.Sign = Components.Sign;
		Result.Components.Exponent = Components.Exponent - 15 + 127; // Stored exponents are biased by half their range.
		Result.Components.Mantissa = Min<DWORD>(appFloor((FLOAT)Components.Mantissa / 1024.0f * 8388608.0f),(1 << 23) - 1);

		return Result.Float;
	}
};

/**
 * Encodes a surface into an image file in memory. Retail 0x110D4840 (called from UGameViewportClient::Draw's screenshot path 0x10B441A8).
 * @param FileFormat 0 = BMP, 1 = PNG, 2 = JPG
 */
void FD3D9DynamicRHI::SaveSurfaceToFileInMemory(FSurfaceRHIParamRef SurfaceRHI,TArray<BYTE>& OutData,INT FileFormat)
{
	DYNAMIC_CAST_D3DRESOURCE(Surface,Surface);

	D3DXIMAGE_FILEFORMAT Format = D3DXIFF_BMP;
	switch(FileFormat)
	{
	case 0: Format = D3DXIFF_BMP; break;
	case 1: Format = D3DXIFF_PNG; break;
	case 2: Format = D3DXIFF_JPG; break;
	default: check(FALSE);
	}

	TRefCountPtr<ID3DXBuffer> Buffer;
	// PORT3240: retail 0x110D4840 passes this assertion text
#if DO_CHECK
	VerifyD3DResult(D3DXSaveSurfaceToFileInMemory(Buffer.GetInitReference(),Format,*Surface,NULL,NULL),"D3DXSaveSurfaceToFileInMemory(&Buffer, Format, Surface, NULL, NULL)",__FILE__,__LINE__);
#else
	D3DXSaveSurfaceToFileInMemory(Buffer.GetInitReference(),Format,*Surface,NULL,NULL);
#endif

	// Retail empties the array (freeing its memory), then adds exactly the size of the encoded file.
	OutData.Empty();
	OutData.Add(Buffer->GetBufferSize());
	appMemcpy(OutData.GetData(),Buffer->GetBufferPointer(),Buffer->GetBufferSize());
}

/**
 * Probes the free video memory by allocating 1024x1024 A8R8G8B8 render target textures (4MB each) until the device refuses one. Retail 0x110D2E00
 * (console command AVAILABLEPHYTEXMEM / AVAILPHYTEXMEM, UEngine::Exec 0x10A8E080).
 * @return the number of bytes that could be allocated
 */
INT FD3D9DynamicRHI::GetAvailablePhysicalTextureMemory()
{
	INT AllocatedBytes = 0;
	TArray<TRefCountPtr<IDirect3DTexture9> > Textures;
	while(TRUE)
	{
		TRefCountPtr<IDirect3DTexture9> Texture;
		// Retail passes usage 1 (D3DUSAGE_RENDERTARGET), pool 0 (D3DPOOL_DEFAULT) and the format of GPixelFormats[PF_A8R8G8B8], and stops on any failure.
		if( FAILED(Direct3DDevice->CreateTexture(1024,1024,1,D3DUSAGE_RENDERTARGET,(D3DFORMAT)GPixelFormats[PF_A8R8G8B8].PlatformFormat,D3DPOOL_DEFAULT,Texture.GetInitReference(),NULL)) )
		{
			break;
		}
		Textures.AddItem(Texture);
		AllocatedBytes += 0x400000;
	}
	// The textures are released when the array goes out of scope.
	return AllocatedBytes;
}

void FD3D9DynamicRHI::ReadSurfaceData(FSurfaceRHIParamRef SurfaceRHI,UINT MinX,UINT MinY,UINT MaxX,UINT MaxY,TArray<BYTE>& OutData,ECubeFace CubeFace)
{
	DYNAMIC_CAST_D3DRESOURCE(Surface,Surface);

	UINT SizeX = MaxX - MinX + 1;
	UINT SizeY = MaxY - MinY + 1;

	// Check the format of the surface.
	D3DSURFACE_DESC SurfaceDesc;
	VERIFYD3DRESULT_TEXT((*Surface)->GetDesc(&SurfaceDesc),"Surface->GetDesc(&SurfaceDesc)");

	check( SurfaceDesc.Format == D3DFMT_A8R8G8B8 || SurfaceDesc.Format == D3DFMT_A16B16G16R16F );

	// Allocate the output buffer.
	OutData.Empty(SizeX * SizeY * sizeof(FColor));

	// Read back the surface data from (MinX,MinY) to (MaxX,MaxY)
	D3DLOCKED_RECT	LockedRect;
	RECT			Rect;
	Rect.left	= MinX;
	Rect.top	= MinY;
	Rect.right	= MaxX + 1;
	Rect.bottom	= MaxY + 1;

	TRefCountPtr<IDirect3DSurface9> DestSurface;

	if( Surface->ResolveTargetTexture2D ||
		Surface->ResolveTargetTextureCube )
	{
		// create a temp 2d texture to copy render target to
		TRefCountPtr<IDirect3DTexture9> Texture2D;
		VERIFYD3DRESULT_TEXT(Direct3DDevice->CreateTexture(
			SizeX,
			SizeY,
			1,
			0,
			SurfaceDesc.Format,
			D3DPOOL_SYSTEMMEM,
			Texture2D.GetInitReference(),
			NULL
			),"GDirect3DDevice->CreateTexture( SizeX, SizeY, 1, 0, SurfaceDesc.Format, D3DPOOL_SYSTEMMEM, Texture2D.GetInitReference(), NULL )");
		// get its surface
		VERIFYD3DRESULT(Texture2D->GetSurfaceLevel(0,DestSurface.GetInitReference()));
		// get the render target surface
		TRefCountPtr<IDirect3DSurface9> SrcSurface;
		if( Surface->ResolveTargetTextureCube )
		{
			VERIFYD3DRESULT_TEXT((*Surface->ResolveTargetTextureCube)->GetCubeMapSurface(GetD3DCubeFace(CubeFace),0,SrcSurface.GetInitReference()),"Surface.ResolveTargetTextureCube->GetCubeMapSurface(GetD3DCubeFace(CubeFace),0,SrcSurface.GetInitReference())");
		}
		else
		{
			VERIFYD3DRESULT_TEXT((*Surface->ResolveTargetTexture2D)->GetSurfaceLevel(0,SrcSurface.GetInitReference()),"Surface.ResolveTargetTexture2D->GetSurfaceLevel(0,SrcSurface.GetInitReference())");
		}		
        // copy render target data to memory
		VERIFYD3DRESULT_TEXT(Direct3DDevice->GetRenderTargetData(SrcSurface,DestSurface.GetReference()),"GDirect3DDevice->GetRenderTargetData(SrcSurface,DestSurface)");
	}

	if (DestSurface.GetReference() == NULL)
	{
		DestSurface = *Surface;
	}
	
	VERIFYD3DRESULT(DestSurface->LockRect(&LockedRect,&Rect,D3DLOCK_READONLY));

	if( SurfaceDesc.Format == D3DFMT_A8R8G8B8 )
	{
		for(UINT Y = MinY;Y <= MaxY;Y++)
		{
			BYTE* SrcPtr = (BYTE*)LockedRect.pBits + (Y - MinY) * LockedRect.Pitch;
			BYTE* DestPtr = (BYTE*)&OutData(OutData.Add(SizeX * sizeof(FColor)));
			appMemcpy(DestPtr,SrcPtr,SizeX * sizeof(FColor));
		}
	}
	else if ( SurfaceDesc.Format == D3DFMT_A16B16G16R16F )
	{
		FPlane	MinValue(0.0f,0.0f,0.0f,0.0f),
				MaxValue(1.0f,1.0f,1.0f,1.0f);

		check(sizeof(FD3DFloat16)==sizeof(WORD));

		for( UINT Y = MinY; Y <= MaxY; Y++ )
		{
			FD3DFloat16*	SrcPtr = (FD3DFloat16*)((BYTE*)LockedRect.pBits + (Y - MinY) * LockedRect.Pitch);

			for( UINT X = MinX; X <= MaxX; X++ )
			{
				MinValue.X = Min<FLOAT>(SrcPtr[0],MinValue.X);
				MinValue.Y = Min<FLOAT>(SrcPtr[1],MinValue.Y);
				MinValue.Z = Min<FLOAT>(SrcPtr[2],MinValue.Z);
				MinValue.W = Min<FLOAT>(SrcPtr[3],MinValue.W);
				MaxValue.X = Max<FLOAT>(SrcPtr[0],MaxValue.X);
				MaxValue.Y = Max<FLOAT>(SrcPtr[1],MaxValue.Y);
				MaxValue.Z = Max<FLOAT>(SrcPtr[2],MaxValue.Z);
				MaxValue.W = Max<FLOAT>(SrcPtr[3],MaxValue.W);
				SrcPtr += 4;
			}
		}

		for( UINT Y = MinY; Y <= MaxY; Y++ )
		{
			FD3DFloat16* SrcPtr = (FD3DFloat16*)((BYTE*)LockedRect.pBits + (Y - MinY) * LockedRect.Pitch);
			FColor* DestPtr = (FColor*)(BYTE*)&OutData(OutData.Add(SizeX * sizeof(FColor)));

			for( UINT X = MinY; X <= MaxX; X++ )
			{
				FColor NormalizedColor(
					FLinearColor(
					SrcPtr[0] / (MaxValue.X - MinValue.X),
					SrcPtr[1] / (MaxValue.Y - MinValue.Y),
					SrcPtr[2] / (MaxValue.Z - MinValue.Z),
					SrcPtr[3] / (MaxValue.W - MinValue.W)
					));
				appMemcpy(DestPtr++,&NormalizedColor,sizeof(FColor));
				SrcPtr += 4;
			}
		}
	}	

	DestSurface->UnlockRect();
}
