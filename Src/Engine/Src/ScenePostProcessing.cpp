/*=============================================================================
	ScenePostProcessing.cpp: Scene post processing implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "ScenePrivate.h"
#include "SceneFilterRendering.h"

/** Encapsulates the gamma correction pixel shader. */
class FGammaCorrectionPixelShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FGammaCorrectionPixelShader,Global);

	static UBOOL ShouldCache(EShaderPlatform Platform)
	{
		return TRUE;
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
	}

	/** Default constructor. */
	FGammaCorrectionPixelShader() {}

public:

	FShaderResourceParameter SceneTextureParameter;
	FShaderParameter InverseGammaParameter;
	FShaderParameter ColorScaleParameter;
	FShaderParameter OverlayColorParameter;

	/** Initialization constructor. */
	FGammaCorrectionPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
		SceneTextureParameter.Bind(Initializer.ParameterMap,TEXT("SceneColorTexture"));
		InverseGammaParameter.Bind(Initializer.ParameterMap,TEXT("InverseGamma"));
		ColorScaleParameter.Bind(Initializer.ParameterMap,TEXT("ColorScale"));
		OverlayColorParameter.Bind(Initializer.ParameterMap,TEXT("OverlayColor"));
	}

	// FShader interface.
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FGlobalShader::Serialize(Ar);
		Ar << SceneTextureParameter << InverseGammaParameter << ColorScaleParameter << OverlayColorParameter;
		return bShaderHasOutdatedParameters;
	}
};

IMPLEMENT_SHADER_TYPE(,FGammaCorrectionPixelShader,TEXT("GammaCorrectionPixelShader"),TEXT("Main"),SF_Pixel,VER_SATURATE_COLOR_SHADER_RECOMPILE,0);

/** Encapsulates the gamma correction vertex shader. */
class FGammaCorrectionVertexShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FGammaCorrectionVertexShader,Global);

	static UBOOL ShouldCache(EShaderPlatform Platform)
	{
		return TRUE;
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
	}

	/** Default constructor. */
	FGammaCorrectionVertexShader() {}

public:

	/** Initialization constructor. */
	FGammaCorrectionVertexShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
	}
};

IMPLEMENT_SHADER_TYPE(,FGammaCorrectionVertexShader,TEXT("GammaCorrectionVertexShader"),TEXT("Main"),SF_Vertex,0,0);

extern TGlobalResource<FFilterVertexDeclaration> GFilterVertexDeclaration;

FGlobalBoundShaderState FSceneRenderer::PostProcessBoundShaderState;

/**
* Finish rendering a view, writing the contents to ViewFamily.RenderTarget.
* @param View - The view to process.
*/
void FSceneRenderer::FinishRenderViewTarget(const FViewInfo* View)
{
#if PORT3240_TESTHOOKS
	{
		extern INT GSceneDiag;
		static INT DiagCount = 0;
		if( GSceneDiag > 0 && (DiagCount++ % 120) == 0 )
		{
			debugf(TEXT("SCENEDIAG FinishRenderViewTarget: LDR=%d Upscale=%d resolve=%d RT=%dx%d view=%d,%d %dx%d"), View->bUseLDRSceneColor, GSystemSettings.NeedsUpscale(), View->Family->bResolveScene, ViewFamily.RenderTarget->GetSizeX(), ViewFamily.RenderTarget->GetSizeY(), (INT)View->X,(INT)View->Y,(INT)View->SizeX,(INT)View->SizeY);
			debugf(TEXT("SCENEDIAG   ColorScale=(%f %f %f %f) Overlay=(%f %f %f %f) Background=(%f %f %f %f) gamma=%f"), View->ColorScale.R,View->ColorScale.G,View->ColorScale.B,View->ColorScale.A, View->OverlayColor.R,View->OverlayColor.G,View->OverlayColor.B,View->OverlayColor.A, View->BackgroundColor.R,View->BackgroundColor.G,View->BackgroundColor.B,View->BackgroundColor.A, ViewFamily.RenderTarget->GetDisplayGamma());
		}
	}
#endif
	// If the bUseLDRSceneColor flag is set then that means the final post-processing shader has already renderered to
	// the view's render target and that one of the post-processing shaders has performed the gamma correction,
	// unless the scene needs an upscale in which case LDR scene color needs to be copied to the view's render target.
	// PORT3240: retail FinishRenderViewTarget (0x110AB790) upscales only for view families that have a scene: the render thread flag
	// 0x123E7728 (GSceneRenderTargets.bPostProcessOnlyFamily, +0x18) is 1 while a scene-less family renders (Huxley's closing UI view family, already
	// viewport sized) - ours upscaled that copy too, so with RenderScreenPercentage < 100 the whole frame was zoomed 2x and cropped.
	const UBOOL bNeedsUpscale = GSystemSettings.NeedsUpscale() && !GSceneRenderTargets.bPostProcessOnlyFamily;
	if( View->bUseLDRSceneColor 
		&& !bNeedsUpscale
		// Also skip the final copy to View.RenderTarget if disabled by the view family
		|| !View->Family->bResolveScene )
	{
		return;
	}

	//if the shader complexity viewmode is enabled, use that to render to the view's rendertarget
	if (View->Family->ShowFlags & SHOW_ShaderComplexity)
	{
		RenderShaderComplexity(View);
		return;
	}

	// Set the view family's render target/viewport.
	RHISetRenderTarget(ViewFamily.RenderTarget->GetRenderTargetSurface(),FSurfaceRHIRef());

	// PORT3240 diagnostics: -SCENEDIAG=1 clears the final target to magenta and skips the copy
#if PORT3240_TESTHOOKS
	{
		extern INT GSceneDiag;
		if( GSceneDiag == 1 || GSceneDiag == 5 )
		{
			RHIClear( TRUE, FLinearColor(1,0,1,1), FALSE, 0.0f, FALSE, 0 );
			return;
		}
	}
#endif

	// Deferred the clear until here so the garbage left in the non rendered regions by the post process effects do not show up
	if( ViewFamily.bDeferClear )
	{
		RHIClear(  TRUE, FLinearColor::Black, FALSE, 0.0f, FALSE, 0 );
		ViewFamily.bDeferClear = FALSE;
	}

	// turn off culling and blending
	RHISetRasterizerState(TStaticRasterizerState<FM_Solid,CM_None>::GetRHI());
	RHISetBlendState(TStaticBlendState<>::GetRHI());
		
	// turn off depth reads/writes
	RHISetDepthState(TStaticDepthState<FALSE,CF_Always>::GetRHI());

	TShaderMapRef<FGammaCorrectionVertexShader> VertexShader(GetGlobalShaderMap());
	TShaderMapRef<FGammaCorrectionPixelShader> PixelShader(GetGlobalShaderMap());

	SetGlobalBoundShaderState( PostProcessBoundShaderState, GFilterVertexDeclaration.VertexDeclarationRHI, *VertexShader, *PixelShader, sizeof(FFilterVertex));

	FLOAT InvDisplayGamma = 1.0f / ViewFamily.RenderTarget->GetDisplayGamma();
#if PORT3240_TESTHOOKS
	{
		extern INT GSceneDiag;
		static INT DC = 0;
		if( GSceneDiag > 0 && (DC++ % 240) == 0 )
		{
			debugf(TEXT("SCENEDIAG gammaPS: scene tex bound=%d base=%d n=%d samp=%d | invgamma bound=%d buf=%d base=%d bytes=%d | colorscale bound=%d base=%d bytes=%d | overlay bound=%d base=%d bytes=%d"),
				PixelShader->SceneTextureParameter.IsBound(), PixelShader->SceneTextureParameter.GetBaseIndex(), PixelShader->SceneTextureParameter.GetNumResources(), PixelShader->SceneTextureParameter.GetSamplerIndex(),
				PixelShader->InverseGammaParameter.IsBound(), PixelShader->InverseGammaParameter.GetBufferIndex(), PixelShader->InverseGammaParameter.GetBaseIndex(), PixelShader->InverseGammaParameter.GetNumBytes(),
				PixelShader->ColorScaleParameter.IsBound(), PixelShader->ColorScaleParameter.GetBaseIndex(), PixelShader->ColorScaleParameter.GetNumBytes(),
				PixelShader->OverlayColorParameter.IsBound(), PixelShader->OverlayColorParameter.GetBaseIndex(), PixelShader->OverlayColorParameter.GetNumBytes());
		}
	}
#endif

	if (bNeedsUpscale && View->bUseLDRSceneColor)
	{
		//don't gamma correct if we are copying from LDR scene color, since the PP effect that copied it there will have already gamma corrected
		InvDisplayGamma = 1.0f;
	}

	SetPixelShaderValue(
		PixelShader->GetPixelShader(),
		PixelShader->InverseGammaParameter,
		InvDisplayGamma
		);
	SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->ColorScaleParameter,View->ColorScale);
	SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->OverlayColorParameter,View->OverlayColor);
#if PORT3240_TESTHOOKS
	{
		// PORT3240 diagnostics: 7 = zero colour scale / no overlay (expect black), 8 = overlay solid red, 9 = inverse gamma 1.0
		extern INT GSceneDiag;
		if( GSceneDiag == 7 )
		{
			SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->ColorScaleParameter,FLinearColor(0,0,0,0));
			SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->OverlayColorParameter,FLinearColor(0,0,0,0));
		}
		else if( GSceneDiag == 8 )
		{
			SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->OverlayColorParameter,FLinearColor(1,0,0,1));
		}
		else if( GSceneDiag == 9 )
		{
			SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->InverseGammaParameter,1.0f);
		}
	}
#endif

	if (bNeedsUpscale)
	{
		INT UnscaledViewX = 0;
		INT UnscaledViewY = 0;
		UINT UnscaledViewSizeX = 0;
		UINT UnscaledViewSizeY = 0;

		//convert view constraints to their unscaled versions
		GSystemSettings.UnScaleScreenCoords(
			UnscaledViewX, UnscaledViewY, 
			UnscaledViewSizeX, UnscaledViewSizeY, 
			View->X, View->Y, 
			View->SizeX, View->SizeY);
		
		//this is unnecessary because it changes the position of the denormalized quad that is drawn few lines later and
		//causes that some parts of the UI are rendered incorrectly (b/w field on the top and the bottom of the sceeen)
		//RHISetViewport( UnscaledViewX, UnscaledViewY, 0.0f, UnscaledViewSizeX, UnscaledViewSizeY, 1.0f );
		// PORT3240: retail 0x110ABAEF sets the viewport to the whole view family render target instead
		RHISetViewport( 0, 0, 0.0f, ViewFamily.RenderTarget->GetSizeX(), ViewFamily.RenderTarget->GetSizeY(), 1.0f );

		if (View->bUseLDRSceneColor)
		{
			//a PP effect has already copied to LDR scene color, so read from that
			SetTextureParameter(
				PixelShader->GetPixelShader(),
				PixelShader->SceneTextureParameter,
				//use linear filtering to get a smoother upsample
				TStaticSamplerState<SF_Linear,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI(),
				GSceneRenderTargets.GetSceneColorLDRTexture()
				);
		}
		else
		{
			//in this case we are copying from HDR scene color to the view's render target
			// PORT3240: retail 0x110ABBDA..0x110ABC66: linear filtering when floating point filtering is supported (or the target cannot
			// blend), and the scene color render target's own texture (GSceneRenderTargets +0x94) while the scene color holds unresolved
			// changes (the uber post process leaves it so, 0x10ED4DA7: Huxley draws the UI into it afterwards).
			FSamplerStateRHIRef Filter = TStaticSamplerState<>::GetRHI();
			if( GSupportsFPFiltering || !CanBlendWithFPRenderTarget(GRHIShaderPlatform) )
			{
				Filter = TStaticSamplerState<SF_Linear,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI();
			}
			SetTextureParameter(
				PixelShader->GetPixelShader(),
				PixelShader->SceneTextureParameter,
				Filter,
				GSceneRenderTargets.IsSceneColorUnresolved() ? GSceneRenderTargets.GetSceneColorRenderTargetTexture() : GSceneRenderTargets.GetSceneColorTexture()
				);
		}

		// Draw a quad mapping scene color to the view's render target
		DrawDenormalizedQuad(
			UnscaledViewX,UnscaledViewY,
			UnscaledViewSizeX,UnscaledViewSizeY,
			View->RenderTargetX,View->RenderTargetY,
			View->RenderTargetSizeX,View->RenderTargetSizeY,
			ViewFamily.RenderTarget->GetSizeX(),ViewFamily.RenderTarget->GetSizeY(),
			GSceneRenderTargets.GetBufferSizeX(),GSceneRenderTargets.GetBufferSizeY()
			);
	}
	else
	{
		// PORT3240: retail 0x110ABDD7..0x110ABE93 samples the scene color render target's own texture (GSceneRenderTargets +0x94) while
		// the scene color holds unresolved changes, so what was drawn into it after the last resolve (the UI) reaches the screen.
		SetTextureParameter(
			PixelShader->GetPixelShader(),
			PixelShader->SceneTextureParameter,
			TStaticSamplerState<>::GetRHI(),
			GSceneRenderTargets.IsSceneColorUnresolved() ? GSceneRenderTargets.GetSceneColorRenderTargetTexture() : GSceneRenderTargets.GetSceneColorTexture()
			);

		// Draw a quad mapping scene color to the view's render target
		DrawDenormalizedQuad(
			View->X,View->Y,
			View->SizeX,View->SizeY,
			View->RenderTargetX,View->RenderTargetY,
			View->RenderTargetSizeX,View->RenderTargetSizeY,
			ViewFamily.RenderTarget->GetSizeX(),ViewFamily.RenderTarget->GetSizeY(),
			GSceneRenderTargets.GetBufferSizeX(),GSceneRenderTargets.GetBufferSizeY()
			);
	}
}
