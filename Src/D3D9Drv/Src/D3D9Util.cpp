/*=============================================================================
	D3D9Util.h: D3D RHI utility implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/


#include "D3D9DrvPrivate.h"

FString GetD3DErrorString(HRESULT ErrorCode)
{
	FString ErrorCodeText;
#define D3DERR(x) case x: ErrorCodeText = TEXT(#x); break;
	switch(ErrorCode)
	{
		D3DERR(D3D_OK)
		D3DERR(D3DERR_WRONGTEXTUREFORMAT)
		D3DERR(D3DERR_UNSUPPORTEDCOLOROPERATION)
		D3DERR(D3DERR_UNSUPPORTEDCOLORARG)
		D3DERR(D3DERR_UNSUPPORTEDALPHAOPERATION)
		D3DERR(D3DERR_UNSUPPORTEDALPHAARG)
		D3DERR(D3DERR_TOOMANYOPERATIONS)
		D3DERR(D3DERR_CONFLICTINGTEXTUREFILTER)
		D3DERR(D3DERR_UNSUPPORTEDFACTORVALUE)
		D3DERR(D3DERR_CONFLICTINGRENDERSTATE)
		D3DERR(D3DERR_UNSUPPORTEDTEXTUREFILTER)
		D3DERR(D3DERR_CONFLICTINGTEXTUREPALETTE)
		D3DERR(D3DERR_DRIVERINTERNALERROR)
		D3DERR(D3DERR_NOTFOUND)
		D3DERR(D3DERR_MOREDATA)
		D3DERR(D3DERR_DEVICELOST)
		D3DERR(D3DERR_DEVICENOTRESET)
		D3DERR(D3DERR_NOTAVAILABLE)
		D3DERR(D3DERR_OUTOFVIDEOMEMORY)
		D3DERR(D3DERR_INVALIDDEVICE)
		D3DERR(D3DERR_INVALIDCALL)
		D3DERR(D3DERR_DRIVERINVALIDCALL)
		D3DERR(D3DXERR_INVALIDDATA)
		D3DERR(E_OUTOFMEMORY)
		default: ErrorCodeText = FString::Printf(TEXT("%08X"),(INT)ErrorCode);
	}
#undef D3DERR
	return ErrorCodeText;
}

FString GetD3DTextureFormatString(D3DFORMAT TextureFormat)
{
	FString TextureFormatText;
#define D3DFORMATCASE(x) case x: TextureFormatText = TEXT(#x); break;
	switch(TextureFormat)
	{
		D3DFORMATCASE(D3DFMT_A8R8G8B8)
		D3DFORMATCASE(D3DFMT_X8R8G8B8)
		D3DFORMATCASE(D3DFMT_DXT1)
		D3DFORMATCASE(D3DFMT_DXT3)
		D3DFORMATCASE(D3DFMT_DXT5)
		D3DFORMATCASE(D3DFMT_A16B16G16R16F)
		D3DFORMATCASE(D3DFMT_A32B32G32R32F)
		D3DFORMATCASE(D3DFMT_UNKNOWN)
		D3DFORMATCASE(D3DFMT_L8)
		D3DFORMATCASE(D3DFMT_UYVY)
		D3DFORMATCASE(D3DFMT_D24S8)
		D3DFORMATCASE(D3DFMT_D24X8)
		D3DFORMATCASE(D3DFMT_R32F)
		D3DFORMATCASE(D3DFMT_G16R16)
		D3DFORMATCASE(D3DFMT_G16R16F)
		D3DFORMATCASE(D3DFMT_G32R32F)
		D3DFORMATCASE(D3DFMT_A2B10G10R10)
		D3DFORMATCASE(D3DFMT_A16B16G16R16)
		default: TextureFormatText = FString::Printf(TEXT("%08X"),(INT)TextureFormat);
	}
#undef D3DFORMATCASE
	return TextureFormatText;
}

FString GetD3DTextureFlagString(DWORD TextureFlags)
{
	FString TextureFormatText = TEXT("");

	if (TextureFlags & D3DUSAGE_DEPTHSTENCIL)
	{
		TextureFormatText += TEXT("D3DUSAGE_DEPTHSTENCIL ");
	}

	if (TextureFlags & D3DUSAGE_RENDERTARGET)
	{
		TextureFormatText += TEXT("D3DUSAGE_RENDERTARGET ");
	}

	return TextureFormatText;
}

void VerifyD3DResult(HRESULT D3DResult,const ANSICHAR* Code,const ANSICHAR* Filename,UINT Line)
{
	if(FAILED(D3DResult))
	{
		const FString& ErrorString = GetD3DErrorString(D3DResult);
		if(D3DResult == D3DERR_OUTOFVIDEOMEMORY || D3DResult == E_OUTOFMEMORY)
		{
			// Retail 0x110D3560: running out of (video) memory is only logged, never fatal.
			warnf(TEXT("%s failed \n at %s:%u \n with error %s"),ANSI_TO_TCHAR(Code),ANSI_TO_TCHAR(Filename),Line,*ErrorString);
		}
		else
		{
			appErrorf(TEXT("%s failed \n at %s:%u \n with error %s"),ANSI_TO_TCHAR(Code),ANSI_TO_TCHAR(Filename),Line,*ErrorString);
		}
	}
}

void VerifyD3DCreateTextureResult(HRESULT D3DResult,const ANSICHAR* Code,const ANSICHAR* Filename,UINT Line,UINT SizeX,UINT SizeY,BYTE Format,UINT NumMips,DWORD Flags)
{
	if(FAILED(D3DResult))
	{
		const FString& ErrorString = GetD3DErrorString(D3DResult);
		const FString& D3DFormatString = GetD3DTextureFormatString((D3DFORMAT)GPixelFormats[Format].PlatformFormat);
		// Retail 0x110D3880 only logs a failed texture creation (never fatal), whatever the error.
		warnf(
			TEXT("%s failed \n at %s:%u \n with error %s, \n SizeX=%i, SizeY=%i, Format=%s=%s, NumMips=%i, Flags=%s, TexMemoryAvailable=%dMB"),
			ANSI_TO_TCHAR(Code),
			ANSI_TO_TCHAR(Filename),
			Line,
			*ErrorString, 
			SizeX, 
			SizeY, 
			GPixelFormats[Format].Name, 
			*D3DFormatString, NumMips, 
			*GetD3DTextureFlagString(Flags),
			RHIGetAvailableTextureMemory());
	}
}

/**
 * Adds a PIX event using the D3DPerf api
 *
 * @param Color The color to draw the event as
 * @param Text The text displayed with the event
 */
void appBeginDrawEvent(const FColor& Color,const TCHAR* Text)
{
	D3DPERF_BeginEvent(Color.DWColor(),Text);
}

/**
 * Ends the current PIX event
 */
void appEndDrawEvent(void)
{
	D3DPERF_EndEvent();
}

//
// Stat declarations.
//

DECLARE_STATS_GROUP(TEXT("D3D9RHI"),STATGROUP_D3D9RHI);
DECLARE_CYCLE_STAT(TEXT("Present time"),STAT_D3D9PresentTime,STATGROUP_D3D9RHI);
DECLARE_DWORD_COUNTER_STAT(TEXT("DrawPrimitive calls"),STAT_D3D9DrawPrimitiveCalls,STATGROUP_D3D9RHI);
DECLARE_DWORD_COUNTER_STAT(TEXT("Triangles drawn"),STAT_D3D9Triangles,STATGROUP_D3D9RHI);
DECLARE_DWORD_COUNTER_STAT(TEXT("Lines drawn"),STAT_D3D9Lines,STATGROUP_D3D9RHI);

#if PORT3240_TESTHOOKS
/** PORT3240 TEMP diag: one line with the device state that decides what the last draw produced. */
void Port3240D3D9LogState( const TCHAR* Tag )
{
	if( !GDynamicRHI ) return;
	IDirect3DDevice9* Device = ((FD3D9DynamicRHI*)GDynamicRHI)->GetDevice();
	if( !Device ) return;
	DWORD Z=0, ZFunc=0, ZWrite=0, AB=0, Src=0, Dst=0, CW=0, SRGB=0, AT=0, ARef=0, Cull=0, Stencil=0;
	Device->GetRenderState(D3DRS_ZENABLE,&Z); Device->GetRenderState(D3DRS_ZFUNC,&ZFunc); Device->GetRenderState(D3DRS_ZWRITEENABLE,&ZWrite);
	Device->GetRenderState(D3DRS_ALPHABLENDENABLE,&AB); Device->GetRenderState(D3DRS_SRCBLEND,&Src); Device->GetRenderState(D3DRS_DESTBLEND,&Dst);
	Device->GetRenderState(D3DRS_COLORWRITEENABLE,&CW); Device->GetRenderState(D3DRS_SRGBWRITEENABLE,&SRGB);
	Device->GetRenderState(D3DRS_ALPHATESTENABLE,&AT); Device->GetRenderState(D3DRS_ALPHAREF,&ARef); Device->GetRenderState(D3DRS_CULLMODE,&Cull); Device->GetRenderState(D3DRS_STENCILENABLE,&Stencil);
	D3DVIEWPORT9 VP; Device->GetViewport(&VP);
	IDirect3DSurface9* RT = NULL; Device->GetRenderTarget(0,&RT); D3DSURFACE_DESC RD; appMemzero(&RD,sizeof(RD)); if( RT ) { RT->GetDesc(&RD); }
	IDirect3DSurface9* DS = NULL; Device->GetDepthStencilSurface(&DS); D3DSURFACE_DESC DD; appMemzero(&DD,sizeof(DD)); if( DS ) { DS->GetDesc(&DD); }
	FLOAT C[8][4]; Device->GetPixelShaderConstantF(0,&C[0][0],8);
	debugf(TEXT("D3DSTATE %s rt %p %ux%u f%d ds %p %ux%u vp %u,%u %ux%u"), Tag, RT, RD.Width, RD.Height, (INT)RD.Format, DS, DD.Width, DD.Height, VP.X, VP.Y, VP.Width, VP.Height);
	debugf(TEXT("D3DSTATE %s z %u func %u zw %u blend %u %u/%u cw %X srgbw %u at %u/%u cull %u st %u"), Tag, Z, ZFunc, ZWrite, AB, Src, Dst, CW, SRGB, AT, ARef, Cull, Stencil);
	debugf(TEXT("D3DSTATE %s c0 %.3f %.3f %.3f %.3f c1 %.3f %.3f %.3f %.3f c2 %.3f %.3f %.3f %.3f c3 %.3f %.3f %.3f %.3f"), Tag,
		C[0][0],C[0][1],C[0][2],C[0][3],C[1][0],C[1][1],C[1][2],C[1][3],C[2][0],C[2][1],C[2][2],C[2][3],C[3][0],C[3][1],C[3][2],C[3][3]);
	if( RT && RD.Format == D3DFMT_A8R8G8B8 )
	{
		IDirect3DSurface9* Sys = NULL;
		if( SUCCEEDED(Device->CreateOffscreenPlainSurface(RD.Width, RD.Height, RD.Format, D3DPOOL_SYSTEMMEM, &Sys, NULL)) && Sys )
		{
			if( SUCCEEDED(Device->GetRenderTargetData(RT, Sys)) )
			{
				D3DLOCKED_RECT L;
				if( SUCCEEDED(Sys->LockRect(&L, NULL, D3DLOCK_READONLY)) )
				{
					const INT Xs[3] = { 925, 955, 985 }; const INT Ys[3] = { 50, 75, 100 };
					FString Line;
					for( INT yi = 0; yi < 3; yi++ ) for( INT xi = 0; xi < 3; xi++ )
					{
						if( (UINT)Xs[xi] < RD.Width && (UINT)Ys[yi] < RD.Height )
						{
							const DWORD Px = ((const DWORD*)((const BYTE*)L.pBits + Ys[yi] * L.Pitch))[Xs[xi]];
							Line += FString::Printf(TEXT(" %06X"), Px & 0xFFFFFF);
						}
					}
					debugf(TEXT("D3DSTATE %s rtpixels%s"), Tag, *Line);
					Sys->UnlockRect();
				}
			}
			Sys->Release();
		}
	}
	if( RT ) RT->Release();
	if( DS ) DS->Release();
}

/** PORT3240 TEMP diag: the D3D surface behind an RHI surface reference. */
void* Port3240D3D9SurfacePtr( FSurfaceRHIParamRef SurfaceRHI )
{
	if( !SurfaceRHI ) return NULL;
	FD3D9Surface* Surface = (FD3D9Surface*)SurfaceRHI;
	return (IDirect3DSurface9*)Surface->GetReference();
}
#endif // PORT3240_TESTHOOKS
