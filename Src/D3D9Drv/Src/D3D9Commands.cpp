/*=============================================================================
	D3D9Commands.cpp: D3D RHI commands implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/


#include "D3D9DrvPrivate.h"

#include "EngineParticleClasses.h"
#include "ChartCreation.h"

// Globals

/**
 *	Used for checking if the device is lost or not.
 *	Retail (0x110D2450/0x110D24F0/0x110D25C0/0x110D26A0) always asks the device (no GParanoidDeviceLostChecking switch).
 */
#define IsDeviceLost()	(Direct3DDevice->TestCooperativeLevel() != D3D_OK)

/** Retail 0x1237079C: TRUE when the last SetStreamSource bound a vertex buffer. DrawPrimitive/DrawIndexedPrimitive are skipped otherwise. */
static UBOOL GD3D9VertexStreamBound = FALSE;

/** Retail 0x123EDDFC: the view whose pixel shader parameters were last set by SetViewParameters (cleared by EndDrawingViewport). */
const FSceneView* GD3D9CachedView = NULL;

// Vertex state.
void FD3D9DynamicRHI::SetStreamSource(UINT StreamIndex,FVertexBufferRHIParamRef VertexBufferRHI,UINT Stride,UBOOL bUseInstanceIndex,UINT NumVerticesPerInstance,UINT NumInstances)
{
	DYNAMIC_CAST_D3DRESOURCE(VertexBuffer,VertexBuffer);

	GD3D9VertexStreamBound = (VertexBuffer != NULL);
	Direct3DDevice->SetStreamSource(StreamIndex,VertexBuffer,0,Stride);

	// Set the vertex stream frequency.
	DWORD Frequency = 1;
	if(bUseInstanceIndex || NumInstances > 1)
	{
		Frequency = bUseInstanceIndex ? 
			(D3DSTREAMSOURCE_INSTANCEDATA | 1) :
			(D3DSTREAMSOURCE_INDEXEDDATA | NumInstances);
	}
	Direct3DDevice->SetStreamSourceFreq(StreamIndex,Frequency);
}

FORCEINLINE DWORD FLOAT_TO_DWORD( FLOAT f ) { return *((DWORD*)&f); }

// Rasterizer state.
void FD3D9DynamicRHI::SetRasterizerState(FRasterizerStateRHIParamRef NewStateRHI)
{
	DYNAMIC_CAST_D3DRESOURCE(RasterizerState,NewState);

	Direct3DDevice->SetRenderState(D3DRS_FILLMODE,NewState->FillMode);
	Direct3DDevice->SetRenderState(D3DRS_CULLMODE,NewState->CullMode);
	// Retail 0x110D1670 sets the state's depth bias unmodified (no global depth bias offset).
	Direct3DDevice->SetRenderState(D3DRS_DEPTHBIAS,FLOAT_TO_DWORD(NewState->DepthBias));
	Direct3DDevice->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS,FLOAT_TO_DWORD(NewState->SlopeScaleDepthBias));
}
void FD3D9DynamicRHI::SetViewport(UINT MinX,UINT MinY,FLOAT MinZ,UINT MaxX,UINT MaxY,FLOAT MaxZ)
{
	D3DVIEWPORT9 Viewport = { MinX, MinY, MaxX - MinX, MaxY - MinY, MinZ, MaxZ };
	//avoid setting a 0 extent viewport, which the debug runtime doesn't like
	if (Viewport.Width > 0 && Viewport.Height > 0)
	{
		Direct3DDevice->SetViewport(&Viewport);
	}
}

void FD3D9DynamicRHI::SetScissorRect(UBOOL bEnable,UINT MinX,UINT MinY,UINT MaxX,UINT MaxY)
{
	// Defined in UnPlayer.cpp. Used here to disable scissors when doing highres screenshots.
	extern UBOOL GIsTiledScreenshot;
	bEnable = GIsTiledScreenshot ? FALSE : bEnable;

	if(bEnable)
	{
		RECT ScissorRect;
		ScissorRect.left = MinX;
		ScissorRect.right = MaxX;
		ScissorRect.top = MinY;
		ScissorRect.bottom = MaxY;
		Direct3DDevice->SetScissorRect(&ScissorRect);
	}
	Direct3DDevice->SetRenderState(D3DRS_SCISSORTESTENABLE,bEnable);
}

/**
 * Set depth bounds test state.  
 * When enabled, incoming fragments are killed if the value already in the depth buffer is outside [ClipSpaceNearPos, ClipSpaceFarPos]
 *
 * @param bEnable - whether to enable or disable the depth bounds test
 * @param ClipSpaceNearPos - near point in clip space
 * @param ClipSpaceFarPos - far point in clip space
 */
void FD3D9DynamicRHI::SetDepthBoundsTest(UBOOL bEnable,FLOAT MinZ,FLOAT MaxZ)
{
}

/**
* Set bound shader state. This will set the vertex decl/shader, and pixel shader
* @param BoundShaderState - state resource
*/
void FD3D9DynamicRHI::SetBoundShaderState(FBoundShaderStateRHIParamRef BoundShaderStateRHI)
{
	DYNAMIC_CAST_D3DRESOURCE(BoundShaderState,BoundShaderState);

	// PORT3240: retail SetBoundShaderState has no VertexDeclaration check
	Direct3DDevice->SetVertexDeclaration(BoundShaderState->VertexDeclaration);
	Direct3DDevice->SetVertexShader(BoundShaderState->VertexShader);
	if ( BoundShaderState->PixelShader )
	{
		Direct3DDevice->SetPixelShader(BoundShaderState->PixelShader);
	}
	else
	{
		// use special null pixel shader when PixelSahder was set to NULL
		FPixelShaderRHIParamRef NullPixelShaderRHI = TShaderMapRef<FNULLPixelShader>(GetGlobalShaderMap())->GetPixelShader();
		DYNAMIC_CAST_D3DRESOURCE(PixelShader,NullPixelShader);
		Direct3DDevice->SetPixelShader(NullPixelShader);
	}
}

// Retail 0x110D1E00 (RHISetSamplerState): one sampler/texture index, and the sRGB read flag is an argument (the bit of the texture reference).
void FD3D9DynamicRHI::SetSamplerState(FPixelShaderRHIParamRef PixelShaderRHI,UINT TextureIndex,FSamplerStateRHIParamRef NewStateRHI,FTextureRHIParamRef NewTextureRHI,UBOOL bSRGB)
{
	DYNAMIC_CAST_D3DRESOURCE(PixelShader,PixelShader);
	DYNAMIC_CAST_D3DRESOURCE(SamplerState,NewState);
	DYNAMIC_CAST_D3DRESOURCE(Texture,NewTexture);

	if(NewTexture)
	{
		Direct3DDevice->SetTexture(TextureIndex,*NewTexture);
	}
	else
	{
		Direct3DDevice->SetTexture(TextureIndex,NULL);
	}
	// Retail 0x110D1E00 sets D3DSAMP_SRGBTEXTURE (11) from the argument, with or without a texture.
	Direct3DDevice->SetSamplerState(TextureIndex,D3DSAMP_SRGBTEXTURE,bSRGB & 1);

	// PORT3240: retail 0x110D1E66 - a NULL sampler state leaves the sampler's filter / address / bias states as they are
	// (the sun scatter's final add passes an FTexture whose sampler state was never set, 0x10ED58AB)
	if( !NewState )
	{
		return;
	}
	Direct3DDevice->SetSamplerState(TextureIndex,D3DSAMP_MAGFILTER,NewState->MagFilter);
	Direct3DDevice->SetSamplerState(TextureIndex,D3DSAMP_MINFILTER,NewState->MinFilter);
	Direct3DDevice->SetSamplerState(TextureIndex,D3DSAMP_MIPFILTER,NewState->MipFilter);
	Direct3DDevice->SetSamplerState(TextureIndex,D3DSAMP_ADDRESSU,NewState->AddressU);
	Direct3DDevice->SetSamplerState(TextureIndex,D3DSAMP_ADDRESSV,NewState->AddressV);
	Direct3DDevice->SetSamplerState(TextureIndex,D3DSAMP_ADDRESSW,NewState->AddressW);
	Direct3DDevice->SetSamplerState(TextureIndex,D3DSAMP_MIPMAPLODBIAS,NewState->MipMapLODBias);
}

void FD3D9DynamicRHI::SetVertexShaderParameter(FVertexShaderRHIParamRef VertexShaderRHI,UINT BufferIndex,UINT BaseIndex,UINT NumBytes,const void* NewValue)
{
	Direct3DDevice->SetVertexShaderConstantF(BaseIndex / NumBytesPerShaderRegister,(FLOAT*)NewValue,(NumBytes + NumBytesPerShaderRegister - 1) / NumBytesPerShaderRegister);
}

void FD3D9DynamicRHI::SetPixelShaderParameter(FPixelShaderRHIParamRef PixelShader,UINT BufferIndex,UINT BaseIndex,UINT NumBytes,const void* NewValue)
{
	Direct3DDevice->SetPixelShaderConstantF(BaseIndex / NumBytesPerShaderRegister,(FLOAT*)NewValue,(NumBytes + NumBytesPerShaderRegister - 1) / NumBytesPerShaderRegister);
}

void FD3D9DynamicRHI::SetPixelShaderParameterB(FPixelShaderRHIParamRef PixelShader,UINT BufferIndex,UINT BaseRegisterIndex,const BOOL NewValue)
{
	Direct3DDevice->SetPixelShaderConstantB(BaseRegisterIndex,&NewValue,1);
}

void FD3D9DynamicRHI::SetVertexShaderParameterB(FVertexShaderRHIParamRef PixelShader,UINT BufferIndex,UINT BaseRegisterIndex,const BOOL NewValue)
{
	Direct3DDevice->SetVertexShaderConstantB(BaseRegisterIndex,&NewValue,1);
}

/**
 * Set engine shader parameters for the view.
 * @param View					The current view
 * @param ViewProjectionMatrix	Matrix that transforms from world space to projection space for the view
 * @param ViewOrigin			World space position of the view's origin
 */
void FD3D9DynamicRHI::SetViewParameters( const FSceneView* View, const FMatrix& ViewProjectionMatrix, const FVector4& ViewOrigin )
{
	Direct3DDevice->SetVertexShaderConstantF( VSR_ViewProjMatrix, (const FLOAT*) &ViewProjectionMatrix, 4 );
	Direct3DDevice->SetVertexShaderConstantF( VSR_ViewOrigin, (const FLOAT*) &ViewOrigin, 1 );
	// Retail 0x110D1800 only sets the pixel shader view constants when the view changed since the last call.
	if( View != GD3D9CachedView )
	{
		Direct3DDevice->SetPixelShaderConstantF( PSR_MinZ_MaxZ_Ratio, (const FLOAT*) &View->InvDeviceZToWorldZTransform, 1 );
		Direct3DDevice->SetPixelShaderConstantF( PSR_ScreenPositionScaleBias, (const FLOAT*) &View->ScreenPositionScaleBias, 1 );
		GD3D9CachedView = View;
	}
}

/**
 * PORT3240: retail 0x110D2280 (called from FSceneTextureShaderParameters::Set 0x10FB40E0 and the material pixel shader path 0x110C3C20).
 * Huxley's Common.usf decodes scene depth on PC as SceneColor.a * MinZ_MaxZRatio[0] ("SceneDepth support for LDR rendering"), so without
 * depth textures every shader that binds MinZ_MaxZRatio gets (1, 0, 0, 0) with floating point scene color, (10000, 0, 0, 0) without.
 * Mainline 3240 left this empty and the global c2 kept InvDeviceZToWorldZTransform, which broke every depth-faded translucent material
 * (the city's distance mist covered everything) and the sun scatter occlusion test.
 */
void FD3D9DynamicRHI::SetViewPixelParameters(const FSceneView* View,FPixelShaderRHIParamRef PixelShader,const class FShaderParameter* SceneDepthCalcParameter,const class FShaderParameter* ScreenPositionScaleBiasParameter)
{
	if( SceneDepthCalcParameter && SceneDepthCalcParameter->IsBound() && !GSupportsDepthTextures )
	{
		const FVector4 MinZ_MaxZRatio( GSystemSettings.bAllowFloatingPointRenderTargets ? 1.0f : 10000.0f, 0.0f, 0.0f, 0.0f );
		SetPixelShaderValue( PixelShader, *SceneDepthCalcParameter, MinZ_MaxZRatio );
	}
}
void FD3D9DynamicRHI::SetRenderTargetBias( FLOAT ColorBias )
{
}
void FD3D9DynamicRHI::SetShaderRegisterAllocation(UINT NumVertexShaderRegisters, UINT NumPixelShaderRegisters)
{
}
void FD3D9DynamicRHI::ReduceTextureCachePenalty( FPixelShaderRHIParamRef PixelShader )
{
}

// Output state.
void FD3D9DynamicRHI::SetDepthState(FDepthStateRHIParamRef NewStateRHI)
{
	DYNAMIC_CAST_D3DRESOURCE(DepthState,NewState);

	Direct3DDevice->SetRenderState(D3DRS_ZENABLE,NewState->bZEnable);
	Direct3DDevice->SetRenderState(D3DRS_ZWRITEENABLE,NewState->bZWriteEnable);
	Direct3DDevice->SetRenderState(D3DRS_ZFUNC,NewState->ZFunc);
}
void FD3D9DynamicRHI::SetStencilState(FStencilStateRHIParamRef NewStateRHI)
{
	DYNAMIC_CAST_D3DRESOURCE(StencilState,NewState);

	Direct3DDevice->SetRenderState(D3DRS_STENCILENABLE,NewState->bStencilEnable);
	Direct3DDevice->SetRenderState(D3DRS_STENCILFUNC,NewState->StencilFunc);
	Direct3DDevice->SetRenderState(D3DRS_STENCILFAIL,NewState->StencilFail);
	Direct3DDevice->SetRenderState(D3DRS_STENCILZFAIL,NewState->StencilZFail);
	Direct3DDevice->SetRenderState(D3DRS_STENCILPASS,NewState->StencilPass);
	Direct3DDevice->SetRenderState(D3DRS_TWOSIDEDSTENCILMODE,NewState->bTwoSidedStencilMode);
	Direct3DDevice->SetRenderState(D3DRS_CCW_STENCILFUNC,NewState->CCWStencilFunc);
	Direct3DDevice->SetRenderState(D3DRS_CCW_STENCILFAIL,NewState->CCWStencilFail);
	Direct3DDevice->SetRenderState(D3DRS_CCW_STENCILZFAIL,NewState->CCWStencilZFail);
	Direct3DDevice->SetRenderState(D3DRS_CCW_STENCILPASS,NewState->CCWStencilPass);
	Direct3DDevice->SetRenderState(D3DRS_STENCILMASK,NewState->StencilReadMask);
	Direct3DDevice->SetRenderState(D3DRS_STENCILWRITEMASK,NewState->StencilWriteMask);
	Direct3DDevice->SetRenderState(D3DRS_STENCILREF,NewState->StencilRef);
}

#if PORT3240_TESTHOOKS
extern volatile LONG GPort3240FrameTrace;
/** PORT3240 TEMP d3dstats: SetBlendState callers (2-frame stacks). */
struct FPort3240CallerKey { void* A; void* B; UBOOL operator==(const FPort3240CallerKey& O) const { return A==O.A && B==O.B; } };
inline DWORD GetTypeHash(const FPort3240CallerKey& K) { return PointerHash(K.A) ^ (PointerHash(K.B)*31); }
extern "C" __declspec(dllimport) USHORT WINAPI RtlCaptureStackBackTrace(ULONG,ULONG,PVOID*,PULONG);
static TMap<FPort3240CallerKey,INT> GPort3240BlendCallers;
static UBOOL GPort3240BlendCallersOn = -1;
#endif
void FD3D9DynamicRHI::SetBlendState(FBlendStateRHIParamRef NewStateRHI)
{
#if PORT3240_TESTHOOKS
	if( GPort3240BlendCallersOn == -1 ) GPort3240BlendCallersOn = ParseParam(appCmdLine(),TEXT("D3DSTATS"));
	if( GPort3240BlendCallersOn ) { void* F[4] = {0}; RtlCaptureStackBackTrace(1, 3, F, NULL); FPort3240CallerKey K = { F[0], F[1] }; INT* C = GPort3240BlendCallers.Find(K); if( C ) (*C)++; else GPort3240BlendCallers.Set(K,1); }
#endif
	DYNAMIC_CAST_D3DRESOURCE(BlendState,NewState);
#if PORT3240_TESTHOOKS
	if( GPort3240FrameTrace == 1 ) { void* F[4] = {0}; RtlCaptureStackBackTrace(1, 3, F, NULL); extern FString Port3240Sym(void*); debugf(TEXT("FRAMETRACE blendset %u %s <- %s"), (UINT)NewState->bAlphaBlendEnable, *Port3240Sym(F[0]), *Port3240Sym(F[1])); }	// PORT3240 TEMP
#endif

	Direct3DDevice->SetRenderState(D3DRS_ALPHABLENDENABLE,NewState->bAlphaBlendEnable);
	Direct3DDevice->SetRenderState(D3DRS_BLENDOP,NewState->ColorBlendOperation);
	Direct3DDevice->SetRenderState(D3DRS_SRCBLEND,NewState->ColorSourceBlendFactor);
	Direct3DDevice->SetRenderState(D3DRS_DESTBLEND,NewState->ColorDestBlendFactor);
	Direct3DDevice->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,NewState->bSeparateAlphaBlendEnable);
	Direct3DDevice->SetRenderState(D3DRS_BLENDOPALPHA,NewState->AlphaBlendOperation);
	Direct3DDevice->SetRenderState(D3DRS_SRCBLENDALPHA,NewState->AlphaSourceBlendFactor);
	Direct3DDevice->SetRenderState(D3DRS_DESTBLENDALPHA,NewState->AlphaDestBlendFactor);
	Direct3DDevice->SetRenderState(D3DRS_ALPHATESTENABLE,NewState->bAlphaTestEnable);
	Direct3DDevice->SetRenderState(D3DRS_ALPHAFUNC,NewState->AlphaFunc);
	Direct3DDevice->SetRenderState(D3DRS_ALPHAREF,NewState->AlphaRef);
	// Retail 0x110D1A10: with a constant blend color source factor (D3DBLEND_BLENDFACTOR) the alpha ref is replicated into D3DRS_BLENDFACTOR.
	if(NewState->ColorSourceBlendFactor == D3DBLEND_BLENDFACTOR)
	{
		const DWORD Ref = NewState->AlphaRef;
		Direct3DDevice->SetRenderState(D3DRS_BLENDFACTOR,Ref | ((Ref | ((Ref | (Ref << 8)) << 8)) << 8));
	}
}

/** PORT3240: lets the retail assertion text IsValidRef(NewDepthStencilTarget) compile for the raw surface pointer */
static FORCEINLINE UBOOL IsValidRef(const FD3D9Surface* Surface) { return Surface != NULL; }

void FD3D9DynamicRHI::SetRenderTarget(FSurfaceRHIParamRef NewRenderTargetRHI, FSurfaceRHIParamRef NewDepthStencilTargetRHI)
{
	DYNAMIC_CAST_D3DRESOURCE(Surface,NewRenderTarget);
	DYNAMIC_CAST_D3DRESOURCE(Surface,NewDepthStencilTarget);

	// Reset all texture references, to ensure a reference to this render target doesn't remain set.
	for(UINT TextureIndex = 0;TextureIndex < 16;TextureIndex++)
	{
		Direct3DDevice->SetTexture(TextureIndex,NULL);
	}

	if(!NewRenderTarget)
	{
		// 1. If we're setting a NULL color buffer, we must also set a NULL depth buffer.
		// 2. If we're setting a NULL color buffer, we're going to use the back buffer instead (D3D shortcoming).
		// PORT3240: retail 0x110D1B50 assertion text (D3DCommands.cpp:259)
		#define GD3DBackBuffer BackBuffer
		check( IsValidRef(GD3DBackBuffer) && !IsValidRef(NewDepthStencilTarget) );
		#undef GD3DBackBuffer
		Direct3DDevice->SetRenderTarget(0,*BackBuffer);
		CurrentRenderTargetFormat = BackBuffer->Format;
	}
	else
	{
		Direct3DDevice->SetRenderTarget(0,*NewRenderTarget);
		CurrentRenderTargetFormat = NewRenderTarget->Format;
	}

	Direct3DDevice->SetDepthStencilSurface((NewDepthStencilTarget ? (IDirect3DSurface9*)*NewDepthStencilTarget : NULL));

	// Detect when the back buffer is being set, and set the correct viewport.
	if( DrawingViewport && (!NewRenderTarget || NewRenderTarget == BackBuffer) )
	{
		D3DVIEWPORT9 D3DViewport = { 0, 0, DrawingViewport->GetSizeX(), DrawingViewport->GetSizeY(), 0.0f, 1.0f };
		Direct3DDevice->SetViewport(&D3DViewport);
	}
}

/** @return EPixelFormat format type of currently active render target from last RHISetRenderTarget call */
EPixelFormat FD3D9DynamicRHI::GetCurrentRenderTargetFormat()
{
	return CurrentRenderTargetFormat;
}

void FD3D9DynamicRHI::SetColorWriteEnable(UBOOL bEnable)
{
	DWORD EnabledStateValue = D3DCOLORWRITEENABLE_ALPHA | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_RED;
	Direct3DDevice->SetRenderState(D3DRS_COLORWRITEENABLE,bEnable ? EnabledStateValue : 0);
}
void FD3D9DynamicRHI::SetColorWriteMask(UINT ColorWriteMask)
{
	DWORD EnabledStateValue;
	EnabledStateValue  = (ColorWriteMask & CW_RED) ? D3DCOLORWRITEENABLE_RED : 0;
	EnabledStateValue |= (ColorWriteMask & CW_GREEN) ? D3DCOLORWRITEENABLE_GREEN : 0;
	EnabledStateValue |= (ColorWriteMask & CW_BLUE) ? D3DCOLORWRITEENABLE_BLUE : 0;
	EnabledStateValue |= (ColorWriteMask & CW_ALPHA) ? D3DCOLORWRITEENABLE_ALPHA : 0;
	Direct3DDevice->SetRenderState( D3DRS_COLORWRITEENABLE, EnabledStateValue );
}

/** PORT3240: retail 0x10ED47D1 - IDirect3DDevice9::SetRenderState(D3DRS_SRGBWRITEENABLE, value) on the device. */
void FD3D9DynamicRHI::SetSRGBWriteEnable(UBOOL bEnable)
{
	Direct3DDevice->SetRenderState( D3DRS_SRGBWRITEENABLE, bEnable ? TRUE : FALSE );
}

// Not supported
void FD3D9DynamicRHI::BeginHiStencilRecord() { }
void FD3D9DynamicRHI::BeginHiStencilPlayback() { }
void FD3D9DynamicRHI::EndHiStencil() { }

// Occlusion queries.
void FD3D9DynamicRHI::BeginOcclusionQuery(FOcclusionQueryRHIParamRef OcclusionQueryRHI)
{
	DYNAMIC_CAST_D3DRESOURCE(OcclusionQuery,OcclusionQuery);
	OcclusionQuery->Issue(D3DISSUE_BEGIN);
}
void FD3D9DynamicRHI::EndOcclusionQuery(FOcclusionQueryRHIParamRef OcclusionQueryRHI)
{
	DYNAMIC_CAST_D3DRESOURCE(OcclusionQuery,OcclusionQuery);
	OcclusionQuery->Issue(D3DISSUE_END);
}

// Primitive drawing.

static D3DPRIMITIVETYPE GetD3DPrimitiveType(UINT PrimitiveType)
{
	switch(PrimitiveType)
	{
	case PT_TriangleList: return D3DPT_TRIANGLELIST;
	case PT_TriangleFan: return D3DPT_TRIANGLEFAN;
	case PT_TriangleStrip: return D3DPT_TRIANGLESTRIP;
	case PT_LineList: return D3DPT_LINELIST;
	default: appErrorf(TEXT("Unknown primitive type: %u"),PrimitiveType);
	};
	return D3DPT_TRIANGLELIST;
}

#if PORT3240_TESTHOOKS
#include "Port3240_D3DCounters.inl"
/** PORT3240 TEMP d3dstats: IDirect3DDevice9 calls by vtable slot (same code as the retail harness). */
void Port3240_D3DStatsInstall( void* Device ) { D3DCounters::Install( Device ); }
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
FString Port3240Sym(void* Addr)
{
	static UBOOL bInit = FALSE; if( !bInit ) { SymSetOptions(SYMOPT_UNDNAME|SYMOPT_DEFERRED_LOADS); SymInitialize(GetCurrentProcess(), NULL, TRUE); bInit = TRUE; }
	BYTE Buf[sizeof(SYMBOL_INFO)+256]; SYMBOL_INFO* Sym = (SYMBOL_INFO*)Buf; appMemzero(Buf,sizeof(Buf)); Sym->SizeOfStruct = sizeof(SYMBOL_INFO); Sym->MaxNameLen = 255;
	DWORD64 Disp = 0; if( SymFromAddr(GetCurrentProcess(), (DWORD64)(PTRINT)Addr, &Disp, Sym) ) return FString(ANSI_TO_TCHAR(Sym->Name));
	return FString::Printf(TEXT("%p"), Addr);
}
void Port3240_D3DStatsReport()
{
	char Buffer[4096]; D3DCounters::Report( Buffer, sizeof(Buffer) ); debugf( TEXT("AUTOTEST: %s"), ANSI_TO_TCHAR(Buffer) );
	// top SetBlendState callers since the last report (render thread may still be adding: copy first)
	TArray<FPort3240CallerKey> Keys; TArray<INT> Vals;
	for( TMap<FPort3240CallerKey,INT>::TIterator It(GPort3240BlendCallers); It; ++It ) { Keys.AddItem(It.Key()); Vals.AddItem(It.Value()); }
	GPort3240BlendCallers.Empty();
	for( INT n = 0; n < 15; n++ ) { INT Best = -1; for( INT i=0;i<Vals.Num();i++ ) if( Vals(i) > 0 && (Best<0 || Vals(i) > Vals(Best)) ) Best = i; if( Best < 0 ) break;
		debugf( TEXT("AUTOTEST: blendcaller %d %s <- %s"), Vals(Best), *Port3240Sym(Keys(Best).A), *Port3240Sym(Keys(Best).B) ); Vals(Best) = 0; }
}
/** PORT3240 TEMP drawstats: DP, DIP, DPUP, DIPUP calls, primitives, frames (summed until the autotest drawstats command reads them). */
volatile LONG GPort3240DrawStats[6] = {0,0,0,0,0,0};
/** PORT3240 TEMP frametrace: 2 = arm at next present, 1 = logging this frame (D3D9Viewport.cpp switches). */
volatile LONG GPort3240FrameTrace = 0;
static INT GPort3240FrameTraceDraws = 0;
void Port3240FrameTraceDraw( IDirect3DDevice9* Device, const TCHAR* Kind, UINT Count )
{
	if( GPort3240FrameTrace != 1 || GPort3240FrameTraceDraws >= 4000 ) return;
	GPort3240FrameTraceDraws++;
	IDirect3DSurface9* RT = NULL; D3DSURFACE_DESC RD; appMemzero(&RD,sizeof(RD));
	if( SUCCEEDED(Device->GetRenderTarget(0,&RT)) && RT ) { RT->GetDesc(&RD); RT->Release(); }
	IDirect3DBaseTexture9* Tex = NULL; D3DSURFACE_DESC TD; appMemzero(&TD,sizeof(TD));
	if( SUCCEEDED(Device->GetTexture(0,&Tex)) && Tex ) { IDirect3DTexture9* T2 = NULL; if( SUCCEEDED(Tex->QueryInterface(IID_IDirect3DTexture9,(void**)&T2)) && T2 ) { T2->GetLevelDesc(0,&TD); T2->Release(); } Tex->Release(); }
	DWORD Blend = 0; Device->GetRenderState(D3DRS_ALPHABLENDENABLE,&Blend);
	IDirect3DPixelShader9* PS = NULL; Device->GetPixelShader(&PS);
	debugf(TEXT("FRAMETRACE %s n%u rt %p %ux%u f%d | tex %ux%u f%d | blend %u ps %p"), Kind, Count, RT, RD.Width, RD.Height, (INT)RD.Format, TD.Width, TD.Height, (INT)TD.Format, Blend, PS);
	if( PS )
	{
		static TMap<void*,INT> Seen;
		if( !Seen.Find(PS) && Seen.Num() < 300 )
		{
			Seen.Set(PS,1);
			UINT Size = 0; PS->GetFunction(NULL,&Size);
			TArray<BYTE> Code; Code.Add(Size);
			if( Size && SUCCEEDED(PS->GetFunction(&Code(0),&Size)) )
			{
				FString Names, Cur;
				for( UINT i=0; i<Size && Names.Len() < 400; i++ )
				{
					const BYTE Ch = Code(i);
					if( Ch >= 32 && Ch < 127 ) Cur += FString::Printf(TEXT("%c"), (TCHAR)Ch);
					else { if( Cur.Len() >= 4 && Cur.InStr(TEXT("Microsoft")) == INDEX_NONE ) { Names += Cur; Names += TEXT(" "); } Cur = TEXT(""); }
				}
				debugf(TEXT("FRAMETRACE   ps %p size %u: %s"), PS, Size, *Names);
			}
		}
		PS->Release();
	}
}
void Port3240FrameTraceBegin() { GPort3240FrameTraceDraws = 0; }
#endif // PORT3240_TESTHOOKS

void FD3D9DynamicRHI::DrawPrimitive(UINT PrimitiveType,UINT BaseVertexIndex,UINT NumPrimitives)
{
#if PORT3240_TESTHOOKS
	GPort3240DrawStats[0]++; GPort3240DrawStats[4] += NumPrimitives; Port3240FrameTraceDraw( Direct3DDevice, TEXT("DP"), NumPrimitives );	// PORT3240 TEMP drawstats
#endif
	// Retail 0x110D2450: nothing is drawn (or counted) unless the last SetStreamSource bound a vertex buffer.
	if( GD3D9VertexStreamBound )
	{
		INC_DWORD_STAT(STAT_D3D9DrawPrimitiveCalls);
		INC_DWORD_STAT_BY(STAT_D3D9Triangles,(DWORD)(PrimitiveType != PT_LineList ? NumPrimitives : 0));
		INC_DWORD_STAT_BY(STAT_D3D9Lines,(DWORD)(PrimitiveType == PT_LineList ? NumPrimitives : 0));
		if ( !IsDeviceLost() )
		{
			Direct3DDevice->DrawPrimitive(
				GetD3DPrimitiveType(PrimitiveType),
				BaseVertexIndex,
				NumPrimitives
				);
		}
	}
}

void FD3D9DynamicRHI::DrawIndexedPrimitive(FIndexBufferRHIParamRef IndexBufferRHI,UINT PrimitiveType,INT BaseVertexIndex,UINT MinIndex,UINT NumVertices,UINT StartIndex,UINT NumPrimitives)
{
#if PORT3240_TESTHOOKS
	GPort3240DrawStats[1]++; GPort3240DrawStats[4] += NumPrimitives; Port3240FrameTraceDraw( Direct3DDevice, TEXT("DIP"), NumPrimitives );	// PORT3240 TEMP drawstats
#endif
	DYNAMIC_CAST_D3DRESOURCE(IndexBuffer,IndexBuffer);

	// Retail 0x110D24F0: nothing is drawn (or counted) without an index buffer or a bound vertex buffer.
	if( IndexBuffer && GD3D9VertexStreamBound )
	{
		INC_DWORD_STAT(STAT_D3D9DrawPrimitiveCalls);
		INC_DWORD_STAT_BY(STAT_D3D9Triangles,(DWORD)(PrimitiveType != PT_LineList ? NumPrimitives : 0));
		INC_DWORD_STAT_BY(STAT_D3D9Lines,(DWORD)(PrimitiveType == PT_LineList ? NumPrimitives : 0));
		if ( !IsDeviceLost() )
		{
			Direct3DDevice->SetIndices(IndexBuffer);
			Direct3DDevice->DrawIndexedPrimitive(
				GetD3DPrimitiveType(PrimitiveType),
				BaseVertexIndex,
				MinIndex,
				NumVertices,
				StartIndex,
				NumPrimitives
				);
		}
	}
}

void FD3D9DynamicRHI::DrawIndexedPrimitive_PreVertexShaderCulling(FIndexBufferRHIParamRef IndexBuffer,UINT PrimitiveType,INT BaseVertexIndex,UINT MinIndex,UINT NumVertices,UINT StartIndex,UINT NumPrimitives,const FMatrix& LocalToWorld)
{
	// On PC, don't use pre-vertex-shader culling.
	DrawIndexedPrimitive(IndexBuffer,PrimitiveType,BaseVertexIndex,MinIndex,NumVertices,StartIndex,NumPrimitives);
}

/**
 * Preallocate memory or get a direct command stream pointer to fill up for immediate rendering . This avoids memcpys below in DrawPrimitiveUP
 * @param PrimitiveType The type (triangles, lineloop, etc) of primitive to draw
 * @param NumPrimitives The number of primitives in the VertexData buffer
 * @param NumVertices The number of vertices to be written
 * @param VertexDataStride Size of each vertex 
 * @param OutVertexData Reference to the allocated vertex memory
 */
void FD3D9DynamicRHI::BeginDrawPrimitiveUP(UINT PrimitiveType, UINT NumPrimitives, UINT NumVertices, UINT VertexDataStride, void*& OutVertexData)
{
	check(!PendingBegunDrawPrimitiveUP);

	if((UINT)PendingDrawPrimitiveUPVertexData.Num() < NumVertices * VertexDataStride)
	{
		PendingDrawPrimitiveUPVertexData.Empty(NumVertices * VertexDataStride);
		PendingDrawPrimitiveUPVertexData.Add(NumVertices * VertexDataStride - PendingDrawPrimitiveUPVertexData.Num());
	}
	OutVertexData = &PendingDrawPrimitiveUPVertexData(0);

	PendingPrimitiveType = PrimitiveType;
	PendingNumPrimitives = NumPrimitives;
	PendingNumVertices = NumVertices;
	PendingVertexDataStride = VertexDataStride;
	PendingBegunDrawPrimitiveUP = TRUE;
}

/**
 * Draw a primitive using the vertex data populated since RHIBeginDrawPrimitiveUP and clean up any memory as needed
 */
void FD3D9DynamicRHI::EndDrawPrimitiveUP()
{
	check(PendingBegunDrawPrimitiveUP);
	PendingBegunDrawPrimitiveUP = FALSE;

	// for now (while RHIDrawPrimitiveUP still exists), just call it because it does the same work we need here
	RHIDrawPrimitiveUP(PendingPrimitiveType, PendingNumPrimitives, &PendingDrawPrimitiveUPVertexData(0), PendingVertexDataStride);
}
/**
 * Draw a primitive using the vertices passed in
 * VertexData is NOT created by BeginDrawPrimitveUP
 * @param PrimitiveType The type (triangles, lineloop, etc) of primitive to draw
 * @param NumPrimitives The number of primitives in the VertexData buffer
 * @param VertexData A reference to memory preallocate in RHIBeginDrawPrimitiveUP
 * @param VertexDataStride The size of one vertex
 */
void FD3D9DynamicRHI::DrawPrimitiveUP(UINT PrimitiveType, UINT NumPrimitives, const void* VertexData,UINT VertexDataStride)
{
#if PORT3240_TESTHOOKS
	GPort3240DrawStats[2]++; GPort3240DrawStats[4] += NumPrimitives; Port3240FrameTraceDraw( Direct3DDevice, TEXT("DPUP"), NumPrimitives );	// PORT3240 TEMP drawstats
#endif
	INC_DWORD_STAT(STAT_D3D9DrawPrimitiveCalls);
	INC_DWORD_STAT_BY(STAT_D3D9Triangles,(DWORD)(PrimitiveType != PT_LineList ? NumPrimitives : 0));
	INC_DWORD_STAT_BY(STAT_D3D9Lines,(DWORD)(PrimitiveType == PT_LineList ? NumPrimitives : 0));
	if ( !IsDeviceLost() )
	{
		// Retail 0x110D25C0/0x110D26A0 reset the frequency of vertex streams 0-3.
		Direct3DDevice->SetStreamSourceFreq(0,1);
		Direct3DDevice->SetStreamSourceFreq(1,1);
		Direct3DDevice->SetStreamSourceFreq(2,1);
		Direct3DDevice->SetStreamSourceFreq(3,1);

		Direct3DDevice->DrawPrimitiveUP(
			GetD3DPrimitiveType(PrimitiveType),
			NumPrimitives,
			VertexData,
			VertexDataStride
			);
	}
}

/**
 * Preallocate memory or get a direct command stream pointer to fill up for immediate rendering . This avoids memcpys below in DrawIndexedPrimitiveUP
 * @param PrimitiveType The type (triangles, lineloop, etc) of primitive to draw
 * @param NumPrimitives The number of primitives in the VertexData buffer
 * @param NumVertices The number of vertices to be written
 * @param VertexDataStride Size of each vertex
 * @param OutVertexData Reference to the allocated vertex memory
 * @param MinVertexIndex The lowest vertex index used by the index buffer
 * @param NumIndices Number of indices to be written
 * @param IndexDataStride Size of each index (either 2 or 4 bytes)
 * @param OutIndexData Reference to the allocated index memory
 */
void FD3D9DynamicRHI::BeginDrawIndexedPrimitiveUP(UINT PrimitiveType, UINT NumPrimitives, UINT NumVertices, UINT VertexDataStride, void*& OutVertexData, UINT MinVertexIndex, UINT NumIndices, UINT IndexDataStride, void*& OutIndexData)
{
	check(!PendingBegunDrawPrimitiveUP);

	if((UINT)PendingDrawPrimitiveUPVertexData.Num() < NumVertices * VertexDataStride)
	{
		PendingDrawPrimitiveUPVertexData.Empty(NumVertices * VertexDataStride);
		PendingDrawPrimitiveUPVertexData.Add(NumVertices * VertexDataStride - PendingDrawPrimitiveUPVertexData.Num());
	}
	OutVertexData = &PendingDrawPrimitiveUPVertexData(0);

	if((UINT)PendingDrawPrimitiveUPIndexData.Num() < NumIndices * IndexDataStride)
	{
		PendingDrawPrimitiveUPIndexData.Empty(NumIndices * IndexDataStride);
		PendingDrawPrimitiveUPIndexData.Add(NumIndices * IndexDataStride - PendingDrawPrimitiveUPIndexData.Num());
	}
	OutIndexData = &PendingDrawPrimitiveUPIndexData(0);

	check((sizeof(WORD) == IndexDataStride) || (sizeof(DWORD) == IndexDataStride));

	PendingPrimitiveType = PrimitiveType;
	PendingNumPrimitives = NumPrimitives;
	PendingMinVertexIndex = MinVertexIndex;
	PendingIndexDataStride = IndexDataStride;

	PendingNumVertices = NumVertices;
	PendingVertexDataStride = VertexDataStride;
	
	PendingBegunDrawPrimitiveUP = TRUE;
}

/**
 * Draw a primitive using the vertex and index data populated since RHIBeginDrawIndexedPrimitiveUP and clean up any memory as needed
 */
void FD3D9DynamicRHI::EndDrawIndexedPrimitiveUP()
{
	check(PendingBegunDrawPrimitiveUP);
	PendingBegunDrawPrimitiveUP = FALSE;

	// for now (while RHIDrawPrimitiveUP still exists), just call it because it does the same work we need here
	RHIDrawIndexedPrimitiveUP(PendingPrimitiveType, PendingMinVertexIndex, PendingNumVertices, PendingNumPrimitives, &PendingDrawPrimitiveUPIndexData(0), PendingIndexDataStride, &PendingDrawPrimitiveUPVertexData(0), PendingVertexDataStride);
}

/**
 * Draw a primitive using the vertices passed in as described the passed in indices. 
 * IndexData and VertexData are NOT created by BeginDrawIndexedPrimitveUP
 * @param PrimitiveType The type (triangles, lineloop, etc) of primitive to draw
 * @param MinVertexIndex The lowest vertex index used by the index buffer
 * @param NumVertices The number of vertices in the vertex buffer
 * @param NumPrimitives THe number of primitives described by the index buffer
 * @param IndexData The memory preallocated in RHIBeginDrawIndexedPrimitiveUP
 * @param IndexDataStride The size of one index
 * @param VertexData The memory preallocate in RHIBeginDrawIndexedPrimitiveUP
 * @param VertexDataStride The size of one vertex
 */
void FD3D9DynamicRHI::DrawIndexedPrimitiveUP(UINT PrimitiveType, UINT MinVertexIndex, UINT NumVertices, UINT NumPrimitives, const void* IndexData, UINT IndexDataStride, const void* VertexData, UINT VertexDataStride)
{
#if PORT3240_TESTHOOKS
	GPort3240DrawStats[3]++; GPort3240DrawStats[4] += NumPrimitives; Port3240FrameTraceDraw( Direct3DDevice, TEXT("DIPUP"), NumPrimitives );	// PORT3240 TEMP drawstats
#endif
	INC_DWORD_STAT(STAT_D3D9DrawPrimitiveCalls);
	INC_DWORD_STAT_BY(STAT_D3D9Triangles,(DWORD)(PrimitiveType != PT_LineList ? NumPrimitives : 0));
	INC_DWORD_STAT_BY(STAT_D3D9Lines,(DWORD)(PrimitiveType == PT_LineList ? NumPrimitives : 0));
	if ( !IsDeviceLost() )
	{
		// Retail 0x110D25C0/0x110D26A0 reset the frequency of vertex streams 0-3.
		Direct3DDevice->SetStreamSourceFreq(0,1);
		Direct3DDevice->SetStreamSourceFreq(1,1);
		Direct3DDevice->SetStreamSourceFreq(2,1);
		Direct3DDevice->SetStreamSourceFreq(3,1);

		Direct3DDevice->DrawIndexedPrimitiveUP(
			GetD3DPrimitiveType(PrimitiveType),
			MinVertexIndex,
			NumVertices,
			NumPrimitives,
			IndexData,
			IndexDataStride == sizeof(WORD) ? D3DFMT_INDEX16 : D3DFMT_INDEX32,
			VertexData,
			VertexDataStride
			);
	}
}

/**
 * Draw a sprite particle emitter.
 *
 * @param Mesh The mesh element containing the data for rendering the sprite particles
 */
void FD3D9DynamicRHI::DrawSpriteParticles(const FMeshElement& Mesh)
{
	check(Mesh.DynamicVertexData);
	FDynamicSpriteEmitterData* SpriteData = (FDynamicSpriteEmitterData*)(Mesh.DynamicVertexData);

	// Sort the particles if required
	INT ParticleCount = SpriteData->ActiveParticleCount;

	// 'clamp' the number of particles actually drawn
	//@todo.SAS. If sorted, we really want to render the front 'N' particles...
	// right now it renders the back ones. (Same for SubUV draws)
	INT StartIndex = 0;
	INT EndIndex = ParticleCount;
	if ((SpriteData->MaxDrawCount >= 0) && (ParticleCount > SpriteData->MaxDrawCount))
	{
		ParticleCount = SpriteData->MaxDrawCount;
	}

	TArray<FParticleOrder>* ParticleOrder = (TArray<FParticleOrder>*)(Mesh.DynamicIndexData);

	// Render the particles are indexed tri-lists
	void* OutVertexData = NULL;
	void* OutIndexData = NULL;

	// Get the memory from the device for copying the particle vertex/index data to
	RHIBeginDrawIndexedPrimitiveUP(PT_TriangleList, 
		ParticleCount * 2, ParticleCount * 4, sizeof(FParticleSpriteVertex), OutVertexData, 
		0, ParticleCount * 6, sizeof(WORD), OutIndexData);

	if (OutVertexData && OutIndexData)
	{
		// Pack the data
		FParticleSpriteVertex* Vertices = (FParticleSpriteVertex*)OutVertexData;
		SpriteData->GetVertexAndIndexData(Vertices, OutIndexData, ParticleOrder);
		// End the draw, which will submit the data for rendering
		RHIEndDrawIndexedPrimitiveUP();
	}
}

/**
 * Draw a sprite subuv particle emitter.
 *
 * @param Mesh The mesh element containing the data for rendering the sprite subuv particles
 */
void FD3D9DynamicRHI::DrawSubUVParticles(const FMeshElement& Mesh)
{
	check(Mesh.DynamicVertexData);
	FDynamicSubUVEmitterData* SubUVData = (FDynamicSubUVEmitterData*)(Mesh.DynamicVertexData);

	// Sort the particles if required
	INT ParticleCount = SubUVData->ActiveParticleCount;

	// 'clamp' the number of particles actually drawn
	//@todo.SAS. If sorted, we really want to render the front 'N' particles...
	// right now it renders the back ones. (Same for SubUV draws)
	INT StartIndex = 0;
	INT EndIndex = ParticleCount;
	if ((SubUVData->MaxDrawCount >= 0) && (ParticleCount > SubUVData->MaxDrawCount))
	{
		ParticleCount = SubUVData->MaxDrawCount;
	}

	TArray<FParticleOrder>* ParticleOrder = (TArray<FParticleOrder>*)(Mesh.DynamicIndexData);

	// Render the particles are indexed tri-lists
	void* OutVertexData = NULL;
	void* OutIndexData = NULL;

	// Get the memory from the device for copying the particle vertex/index data to
	RHIBeginDrawIndexedPrimitiveUP(PT_TriangleList, 
		ParticleCount * 2, ParticleCount * 4, sizeof(FParticleSpriteSubUVVertex), OutVertexData, 
		0, ParticleCount * 6, sizeof(WORD), OutIndexData);

	if (OutVertexData && OutIndexData)
	{
		// Pack the data
		FParticleSpriteSubUVVertex* Vertices = (FParticleSpriteSubUVVertex*)OutVertexData;
		SubUVData->GetVertexAndIndexData(Vertices, OutIndexData, ParticleOrder);
		// End the draw, which will submit the data for rendering
		RHIEndDrawIndexedPrimitiveUP();
	}
}

// Raster operations.
void FD3D9DynamicRHI::Clear(UBOOL bClearColor,const FLinearColor& Color,UBOOL bClearDepth,FLOAT Depth,UBOOL bClearStencil,DWORD Stencil)
{
	// Determine the clear flags.
	DWORD Flags = 0;
	if(bClearColor)
	{
		Flags |= D3DCLEAR_TARGET;
	}
	if(bClearDepth)
	{
		Flags |= D3DCLEAR_ZBUFFER;
	}
	if(bClearStencil)
	{
		Flags |= D3DCLEAR_STENCIL;
	}

	// Clear the render target/depth-stencil surfaces based on the flags.
	FColor QuantizedColor(Color.Quantize());
	Direct3DDevice->Clear(0,NULL,Flags,D3DCOLOR_RGBA(QuantizedColor.R,QuantizedColor.G,QuantizedColor.B,QuantizedColor.A),Depth,Stencil);
}

// Functions to yield and regain rendering control from D3D

void FD3D9DynamicRHI::SuspendRendering()
{
	// Not supported
}

void FD3D9DynamicRHI::ResumeRendering()
{
	// Not supported
}

// Kick the rendering commands that are currently queued up in the GPU command buffer.
void FD3D9DynamicRHI::KickCommandBuffer()
{
	// Not really supported
}

/*
 * Returns the total GPU time taken to render the last frame. Same metric as appCycles().
 */
DWORD FD3D9DynamicRHI::GetGPUFrameCycles()
{
	return GGPUFrameTime;
}

/*
 * Returns an approximation of the available memory that textures can use, which is video + AGP where applicable, rounded to the nearest MB, in MB.
 */
DWORD FD3D9DynamicRHI::GetAvailableTextureMemory()
{
	//apparently GetAvailableTextureMem() returns available bytes (the docs don't say) rounded to the nearest MB.
	return Direct3DDevice->GetAvailableTextureMem() / 1048576;
}

// not used on PC

void FD3D9DynamicRHI::MSAAInitPrepass()
{
}
void FD3D9DynamicRHI::MSAAFixViewport()
{
}
void FD3D9DynamicRHI::MSAABeginRendering()
{
}
void FD3D9DynamicRHI::MSAAEndRendering(FTexture2DRHIParamRef DepthTexture, FTexture2DRHIParamRef ColorTexture)
{
}
void FD3D9DynamicRHI::MSAARestoreDepth(FTexture2DRHIParamRef DepthTexture)
{
}
