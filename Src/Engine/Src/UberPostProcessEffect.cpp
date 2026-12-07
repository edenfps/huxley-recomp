/*=============================================================================
UberPostProcessEffect.cpp: combines DOF, bloom and material coloring.

Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "ScenePrivate.h"
#include "SceneFilterRendering.h"
#include "DOFAndBloomEffect.h"

IMPLEMENT_CLASS(UUberPostProcessEffect);

// PORT3240: type registrations of the Webzen post process shaders (ambient occlusion, sun scatter). Included here, not compiled as its own
// object: Engine is a static library and nothing references a stand-alone registration file, so the linker would drop it.
#include "Port3240_PostShaders.inl"

/**
* Called when properties change.
*/
void UUberPostProcessEffect::PostEditChange(UProperty* PropertyThatChanged)
{
	// clamp saturation to 0..1
	SceneDesaturation = Clamp(SceneDesaturation, 0.f, 1.f);

	// UberPostProcessEffect should only ever exists in the SDPG_PostProcess scene
	SceneDPG=SDPG_PostProcess;

	Super::PostEditChange(PropertyThatChanged);
}	

/**
* Called after this instance has been serialized.
*/
void UUberPostProcessEffect::PostLoad()
{
	Super::PostLoad();

	// UberPostProcessEffect should only ever exists in the SDPG_PostProcess scene
	SceneDPG=SDPG_PostProcess;

	// clamp desaturation to 0..1 (fixup for old data)
	SceneDesaturation = Clamp(SceneDesaturation, 0.f, 1.f);
}



/*-----------------------------------------------------------------------------
FMaterialShaderParameters
-----------------------------------------------------------------------------*/

/** Encapsulates the Material parameters. */
class FMaterialShaderParameters
{
public:

	/** Default constructor. */
	FMaterialShaderParameters() {}

	/** Initialization constructor. */
	FMaterialShaderParameters(const FShaderParameterMap& ParameterMap)
	{
		SceneShadowsAndDesaturation.Bind(ParameterMap,TEXT("SceneShadowsAndDesaturation"),TRUE);
		SceneInverseHighLights.Bind(ParameterMap,TEXT("SceneInverseHighLights"),TRUE);
		SceneMidTones.Bind(ParameterMap,TEXT("SceneMidTones"),TRUE);
		SceneScaledLuminanceWeights.Bind(ParameterMap,TEXT("SceneScaledLuminanceWeights"),TRUE);
	}

	/** Set the material shader parameter values. */
	void Set(FShader* PixelShader, FVector4 const& Shadows, FVector4 const& HighLights, FVector4 const& MidTones, FLOAT Desaturation)
	{
		// SceneInverseHighlights

		FVector4 InvHighLights;

		InvHighLights.X = 1.f / HighLights.X;
		InvHighLights.Y = 1.f / HighLights.Y;
		InvHighLights.Z = 1.f / HighLights.Z;
		InvHighLights.W = 0.f; // Unused

		SetPixelShaderValue(
			PixelShader->GetPixelShader(),
			SceneInverseHighLights,
			InvHighLights
			);

		// SceneShadowsAndDesaturation

		FVector4 ShadowsAndDesaturation;

		ShadowsAndDesaturation.X = Shadows.X;
		ShadowsAndDesaturation.Y = Shadows.Y;
		ShadowsAndDesaturation.Z = Shadows.Z;
		ShadowsAndDesaturation.W = (1.f - Desaturation);

		SetPixelShaderValue(
			PixelShader->GetPixelShader(),
			SceneShadowsAndDesaturation,
			ShadowsAndDesaturation
			);

		// MaterialPower

		SetPixelShaderValue(
			PixelShader->GetPixelShader(),
			SceneMidTones,
			MidTones
			);

		// SceneScaledLuminanceWeights

		FVector4 ScaledLuminanceWeights;

		ScaledLuminanceWeights.X = 0.30000001f * Desaturation;
		ScaledLuminanceWeights.Y = 0.58999997f * Desaturation;
		ScaledLuminanceWeights.Z = 0.11000000f * Desaturation;
		ScaledLuminanceWeights.W = 0.f; // Unused

		SetPixelShaderValue(
			PixelShader->GetPixelShader(),
			SceneScaledLuminanceWeights,
			ScaledLuminanceWeights
			);
	}

	/** Serializer. */
	friend FArchive& operator<<(FArchive& Ar,FMaterialShaderParameters& P)
	{
		Ar << P.SceneShadowsAndDesaturation;
		Ar << P.SceneInverseHighLights;
		Ar << P.SceneMidTones;
		Ar << P.SceneScaledLuminanceWeights;
		return Ar;
	}

private:
	FShaderParameter SceneShadowsAndDesaturation;
	FShaderParameter SceneInverseHighLights;
	FShaderParameter SceneMidTones;
	FShaderParameter SceneScaledLuminanceWeights;
};


/*-----------------------------------------------------------------------------
FMGammaShaderParameters
-----------------------------------------------------------------------------*/

/** Encapsulates the gamma correction parameters. */
class FGammaShaderParameters
{
public:

	/** Default constructor. */
	FGammaShaderParameters() {}

	/** Initialization constructor. */
	FGammaShaderParameters(const FShaderParameterMap& ParameterMap)
	{
		GammaColorScaleAndInverse.Bind(ParameterMap,TEXT("GammaColorScaleAndInverse"),TRUE);
		GammaOverlayColor.Bind(ParameterMap,TEXT("GammaOverlayColor"),TRUE);
	}

	/** Set the material shader parameter values. */
	void Set(FShader* PixelShader, FLOAT DisplayGamma, FLinearColor const& ColorScale, FLinearColor const& ColorOverlay)
	{
		// GammaColorScaleAndInverse

		FLOAT InvDisplayGamma = 1.f / DisplayGamma;
		FLOAT OneMinusOverlayBlend = 1.f - ColorOverlay.A;

		FVector4 ColorScaleAndInverse;

		ColorScaleAndInverse.X = ColorScale.R * OneMinusOverlayBlend;
		ColorScaleAndInverse.Y = ColorScale.G * OneMinusOverlayBlend;
		ColorScaleAndInverse.Z = ColorScale.B * OneMinusOverlayBlend;
		ColorScaleAndInverse.W = InvDisplayGamma;

		SetPixelShaderValue(
			PixelShader->GetPixelShader(),
			GammaColorScaleAndInverse,
			ColorScaleAndInverse
			);

		// GammaOverlayColor

		FVector4 OverlayColor;

		// PORT3240: retail 0x10ED3519-0x10ED355E divides by the colour scale first, then multiplies by the overlay alpha
		OverlayColor.X = ColorOverlay.R / ColorScaleAndInverse.X * ColorOverlay.A; // Note that the divide by the ColorScale is just done to work around some weirdness in the HLSL compiler
		OverlayColor.Y = ColorOverlay.G / ColorScaleAndInverse.Y * ColorOverlay.A; // (see UberPostProcessBlendPixelShader.usf)
		OverlayColor.Z = ColorOverlay.B / ColorScaleAndInverse.Z * ColorOverlay.A; 
		OverlayColor.W = 0.f; // Unused

		SetPixelShaderValue(
			PixelShader->GetPixelShader(),
			GammaOverlayColor,
			OverlayColor
			);
	}

	/** Serializer. */
	friend FArchive& operator<<(FArchive& Ar,FGammaShaderParameters& P)
	{
		Ar << P.GammaColorScaleAndInverse;
		Ar << P.GammaOverlayColor;
		return Ar;
	}

private:
	FShaderParameter GammaColorScaleAndInverse;
	FShaderParameter GammaOverlayColor;
};

/*-----------------------------------------------------------------------------
FUberPostProcessBlendPixelShader
-----------------------------------------------------------------------------*/

/** Encapsulates the blend pixel shader. */
class FUberPostProcessBlendPixelShader : public FDOFAndBloomBlendPixelShader
{
	DECLARE_SHADER_TYPE(FUberPostProcessBlendPixelShader,Global);

	static UBOOL ShouldCache(EShaderPlatform Platform)
	{
		return TRUE;
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
	}

	/** Default constructor. */
	FUberPostProcessBlendPixelShader() {}

public:
	FMaterialShaderParameters     MaterialParameters;
	FGammaShaderParameters        GammaParameters;

	/** Initialization constructor. */
	FUberPostProcessBlendPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FDOFAndBloomBlendPixelShader(Initializer)
		,	MaterialParameters(Initializer.ParameterMap)
		,	GammaParameters(Initializer.ParameterMap)
	{
	}

	// FShader interface.
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FDOFAndBloomBlendPixelShader::Serialize(Ar);
		Ar << MaterialParameters << GammaParameters;
		return bShaderHasOutdatedParameters;
	}
};

IMPLEMENT_SHADER_TYPE(,FUberPostProcessBlendPixelShader,TEXT("UberPostProcessBlendPixelShader"),TEXT("Main"),SF_Pixel,VER_UBERPOSTPROCESSBLEND_PS_RECOMPILE_2,0);

/*-----------------------------------------------------------------------------
FSimplePostProcessPixelShader
-----------------------------------------------------------------------------*/

/**
 * PORT3240: Webzen's uber blend without depth of field / bloom (the shader is UberPostProcessBlendPixelShader.usf compiled with NODOF=1):
 * material colorization + gamma correction only. Exe registration 0x11C6F980 (licensee >= 12), compiled constructor 0x10ED2600,
 * Serialize 0x10ED26D0 (scene texture parameters first, then material and gamma parameters).
 * Used by the simple path of FUberPostProcessSceneProxy::Render (exe 0x10ED4100) when HDR rendering is off or neither depth of field nor bloom are allowed.
 */
class FSimplePostProcessPixelShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FSimplePostProcessPixelShader,Global);

	static UBOOL ShouldCache(EShaderPlatform Platform)
	{
		return TRUE;	// exe 0x10ED1FB0
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		OutEnvironment.Definitions.Set(TEXT("NODOF"),TEXT("1"));	// exe 0x10ED5B80
	}

	/** Default constructor. */
	FSimplePostProcessPixelShader() {}

public:
	FMaterialShaderParameters     MaterialParameters;
	FGammaShaderParameters        GammaParameters;
	FSceneTextureShaderParameters SceneTextureParameters;

	/** Initialization constructor. */
	FSimplePostProcessPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
		,	MaterialParameters(Initializer.ParameterMap)
		,	GammaParameters(Initializer.ParameterMap)
	{
		SceneTextureParameters.Bind(Initializer.ParameterMap);
	}

	// FShader interface.
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << SceneTextureParameters << MaterialParameters << GammaParameters;
		return bShaderHasOutdatedParameters;
	}
};

IMPLEMENT_SHADER_TYPE(,FSimplePostProcessPixelShader,TEXT("UberPostProcessBlendPixelShader"),TEXT("Main"),SF_Pixel,460,12);


/*-----------------------------------------------------------------------------
FUberPostProcessSceneProxy
-----------------------------------------------------------------------------*/

extern TGlobalResource<FFilterVertexDeclaration> GFilterVertexDeclaration;

class FUberPostProcessSceneProxy : public FDOFAndBloomPostProcessSceneProxy
{
public:
	/** 
	* Initialization constructor. 
	* @param InEffect - Uber post process effect to mirror in this proxy
	*/
	FUberPostProcessSceneProxy(const UUberPostProcessEffect* InEffect,const FPostProcessSettings* WorldSettings)
		:	FDOFAndBloomPostProcessSceneProxy(InEffect, WorldSettings)
		,	SceneShadows(WorldSettings ? WorldSettings->Scene_Shadows : InEffect->SceneShadows)
		,	SceneHighLights(WorldSettings ? WorldSettings->Scene_HighLights : InEffect->SceneHighLights)
		,	SceneMidTones(WorldSettings ? WorldSettings->Scene_MidTones : InEffect->SceneMidTones)
		,	SceneDesaturation(WorldSettings ? WorldSettings->Scene_Desaturation : InEffect->SceneDesaturation)
	{
		if(WorldSettings && !WorldSettings->bEnableSceneEffect)
		{
			SceneShadows = FVector(0.f, 0.f, 0.f);
			SceneHighLights = FVector(1.f, 1.f, 1.f);
			SceneMidTones = FVector(1.f, 1.f, 1.f);
			SceneDesaturation = 0.f;
		}
	}

	/**
	* Render the post process effect
	* Called by the rendering thread during scene rendering
	* @param InDepthPriorityGroup - scene DPG currently being rendered
	* @param View - current view
	* @param CanvasTransform - same canvas transform used to render the scene
	* @return TRUE if anything was rendered
	*/
	UBOOL Render(UINT InDepthPriorityGroup,FViewInfo& View,const FMatrix& CanvasTransform)
	{
		SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("UberPostProcessing"));

		check(SDPG_PostProcess==InDepthPriorityGroup);
		// PORT3240: retail has no LDR scene color check here (no assertion text in the exe).

		const UINT BufferSizeX = GSceneRenderTargets.GetBufferSizeX();
		const UINT BufferSizeY = GSceneRenderTargets.GetBufferSizeY();
		const UINT FilterBufferSizeX = GSceneRenderTargets.GetFilterBufferSizeX();
		const UINT FilterBufferSizeY = GSceneRenderTargets.GetFilterBufferSizeY();
		const UINT FilterDownsampleFactor = GSceneRenderTargets.GetFilterDownsampleFactor();
		const UINT DownsampledSizeX = View.RenderTargetSizeX / FilterDownsampleFactor;
		const UINT DownsampledSizeY = View.RenderTargetSizeY / FilterDownsampleFactor;

		// PORT3240 (exe 0x10ED4100): the depth of field / bloom gather and blur only run when HDR rendering is on and bloom or depth of field are
		// allowed (HDR dword 0x123DA42C, bloom 0x123DA2E8, depth of field 0x123DA2E0, then also the 0x10ED0A40 / 0x11082980 calls); otherwise
		// the simple path below only does the material colorization and the gamma correction.
		const UBOOL bUseDOFAndBloom = GSystemSettings.bAllowFloatingPointRenderTargets && (GSystemSettings.bAllowBloom || GSystemSettings.bAllowDepthOfField);
		if( bUseDOFAndBloom )
		{
			RenderDOFAndBloomGatherPass( View);

			// Blur the filter buffer.
			GaussianBlurFilterBuffer( DownsampledSizeX,DownsampledSizeY,BlurKernelSize);
		}

		// The combined (uber) post-processing shader does depth of field, bloom, material colorization and gamma correction all in one
		// pass.
		//
		// This means it takes an HDR (64-bit) input and produces a low dynamic range (32-bit) output.  If it is the final post processing
		// shader in the post processing chain then it can render directly into the view's render target.  Otherwise it has to render into
		// a 32-bit render target.
		//
		// Note: Any post-processing shader that follows the uber shader needs to be able to handle an LDR input.  The shader can can check
		//       for this by looking at the bUseLDRSceneColor flag in the FViewInfo structure.  Also the final shader following the uber
		//       shader needs to write into the view's render target (or needs to write the result out to a 64-bit render-target).

		FLOAT DisplayGamma = View.Family->RenderTarget->GetDisplayGamma();

		// if the scene wasn't meant to be resolved to LDR then continue rendering to HDR
		if( !View.Family->bResolveScene )			
		{
			// PORT3240: retail 0x10ED4290 resolves pending scene color changes first (the pass reads and writes the scene color)
			GSceneRenderTargets.ResolveSceneColorIfPending();
			// Using 64-bit (HDR) surface
			GSceneRenderTargets.BeginRenderingSceneColor();
			// disable gamma correction
			DisplayGamma = 1.0f;
		}
		else
		{
			//if this is the final effect then render directly to the view's render target
			//unless an upscale is needed, in which case render to LDR scene color
			// PORT3240: retail 0x10ED42B9 renders the final effect straight to the view's render target, upscale or not (the upscale
			// is done by the draw below)
			if (FinalEffectInGroup)
			{
				RHISetRenderTarget(View.Family->RenderTarget->GetRenderTargetSurface(), FSurfaceRHIRef()); // Render to the final render target
			}
			else
			{
				GSceneRenderTargets.BeginRenderingSceneColorLDR();
			}
		}
		

		// PORT3240: retail 0x10ED42FB-0x10ED4318: the final effect in the group does the screen percentage upscale in its own draw
		const UBOOL bUpscaleInBlend = FinalEffectInGroup && GSystemSettings.NeedsUpscale();

		// Set the blend vertex shader.
		TShaderMapRef<FDOFAndBloomBlendVertexShader> BlendVertexShader(GetGlobalShaderMap());

		if( bUseDOFAndBloom )
		{
			// Set the blend pixel shader.
			TShaderMapRef<FUberPostProcessBlendPixelShader> BlendPixelShader(GetGlobalShaderMap());

			// Set the DOF and bloom parameters
			BlendPixelShader->DOFParameters.Set(
				*BlendPixelShader,
				FocusDistance,
				FocusInnerRadius,
				FalloffExponent,
				MaxNearBlurAmount,
				MaxFarBlurAmount
				);

			// Set the material colorization parameters
			BlendPixelShader->MaterialParameters.Set(
				*BlendPixelShader,
				SceneShadows,
				SceneHighLights,
				SceneMidTones,
				// ensure that desat values out of range get clamped (this can happen in the editor currently)
				Clamp(SceneDesaturation, 0.f, 1.f)
				);

			// Set the gamma correction parameters
			BlendPixelShader->GammaParameters.Set(
				*BlendPixelShader,
				DisplayGamma,
				View.ColorScale,
				View.OverlayColor
				);
			
			// Setup the scene texture
			// PORT3240: retail 0x10ED44A0 samples the scene colour anisotropically when this final effect does the upscale itself
			BlendPixelShader->SceneTextureParameters.Set(&View,*BlendPixelShader,bUpscaleInBlend ? SF_AnisotropicLinear : SF_Nearest);

			// Setup the pre-filtered DOF/Bloom texture
			SetTextureParameter(
				BlendPixelShader->GetPixelShader(),
				BlendPixelShader->BlurredImageParameter,
				TStaticSamplerState<SF_Linear>::GetRHI(),
				GSceneRenderTargets.GetFilterColorSourceTexture()	// PORT3240: retail 0x10ED44B2
				);

			SetGlobalBoundShaderState( UberBlendBoundShaderState, GFilterVertexDeclaration.VertexDeclarationRHI, *BlendVertexShader, *BlendPixelShader, sizeof(FFilterVertex));

		}
		else
		{
			// PORT3240 (exe 0x10ED4100 simple path: pixel shader getter 0x10ED3A50, material parameters 0x10ED3360, gamma parameters 0x10ED34A0, scene
			// textures 0x10FB40E0): no blurred image and no depth of field parameters.
			TShaderMapRef<FSimplePostProcessPixelShader> SimplePixelShader(GetGlobalShaderMap());
#if PORT3240_TESTHOOKS
			{	// TEMP diag (-UIDRAWDIAG): the colorization parameters this pass really uses
				static INT DiagFrame = 0; static UBOOL bDiag = ParseParam(appCmdLine(),TEXT("UIDRAWDIAG"));
				if( bDiag && (DiagFrame++ % 600) == 0 )
				{
					debugf(TEXT("UBERDIAG shadows %.4f %.4f %.4f high %.4f %.4f %.4f mid %.4f %.4f %.4f desat %.4f"),SceneShadows.X,SceneShadows.Y,SceneShadows.Z,SceneHighLights.X,SceneHighLights.Y,SceneHighLights.Z,SceneMidTones.X,SceneMidTones.Y,SceneMidTones.Z,SceneDesaturation);
					debugf(TEXT("UBERDIAG gamma %.3f resolve %d final %d colorscale %.3f %.3f %.3f overlay %.3f %.3f %.3f %.3f"),DisplayGamma,(INT)View.Family->bResolveScene,(INT)FinalEffectInGroup,View.ColorScale.R,View.ColorScale.G,View.ColorScale.B,View.OverlayColor.R,View.OverlayColor.G,View.OverlayColor.B,View.OverlayColor.A);
				}
			}
#endif

			// Set the material colorization parameters
			// PORT3240: retail 0x10ED45E2 / 0x10ED468E passes the desaturation unclamped on this path (only the depth of field path clamps)
			SimplePixelShader->MaterialParameters.Set(
				*SimplePixelShader,
				SceneShadows,
				SceneHighLights,
				SceneMidTones,
				SceneDesaturation
				);

			// Set the gamma correction parameters
			SimplePixelShader->GammaParameters.Set(
				*SimplePixelShader,
				DisplayGamma,
				View.ColorScale,
				View.OverlayColor
				);

			// Setup the scene texture
			// PORT3240: retail 0x10ED46CD, see the depth of field path
			SimplePixelShader->SceneTextureParameters.Set(&View,*SimplePixelShader,bUpscaleInBlend ? SF_AnisotropicLinear : SF_Nearest);

			SetGlobalBoundShaderState( SimpleBlendBoundShaderState, GFilterVertexDeclaration.VertexDeclarationRHI, *BlendVertexShader, *SimplePixelShader, sizeof(FFilterVertex));
		}

		// PORT3240: retail 0x10ED46EB-0x10ED47D1 sets opaque blending, no depth test / write and solid no-cull rasterization before the draw
		// (0x10E535E0 / 0x10EC25D0 / 0x10EC2650), then D3DRS_SRGBWRITEENABLE = FALSE on the device (no matching restore).
		RHISetBlendState(TStaticBlendState<>::GetRHI());
		RHISetDepthState(TStaticDepthState<FALSE,CF_Always>::GetRHI());
		RHISetRasterizerState(TStaticRasterizerState<FM_Solid,CM_None>::GetRHI());
		RHISetSRGBWriteEnable(FALSE);

		if( FinalEffectInGroup
			&& View.Family->bResolveScene 
			&& !GSystemSettings.NeedsUpscale() )
		{
			// We need to adjust the UV coordinate calculation for the scene color texture when rendering directly to
			// the view's render target (to support the editor).

			UINT TargetSizeX = View.Family->RenderTarget->GetSizeX();
			UINT TargetSizeY = View.Family->RenderTarget->GetSizeY();

			FLOAT ScaleX = TargetSizeX / static_cast<float>(BufferSizeX);
			FLOAT ScaleY = TargetSizeY / static_cast<float>(BufferSizeY);

			FLOAT UVScaleX  = +0.5f * ScaleX;
			FLOAT UVScaleY  = -0.5f * ScaleY;

			// we are not going to sample RenderTarget. the pixel size should be taken from the sampled buffer
			FLOAT UVOffsetX = +0.5f * ScaleX + GPixelCenterOffset / static_cast<float>(BufferSizeX);
			FLOAT UVOffsetY = +0.5f * ScaleY + GPixelCenterOffset / static_cast<float>(BufferSizeY);

			// For split-screen and 4:3 views we also need to take into account the viewport correctly; however, the
			// DOFAndBloomBlendVertex shader computes the UV coordinates for the SceneColor texture directly from the
			// screen coordinates that are used to render and since the view-port may not be located at 0,0 we need
			// to adjust for that by modifying the UV offset and scale.

			// we are not going to sample RenderTarget. the pixel size should be taken from the sampled buffer
			UVOffsetX -= (View.X - View.RenderTargetX ) / BufferSizeX;
			UVOffsetY -= (View.Y - View.RenderTargetY ) / BufferSizeY;

			SetVertexShaderValue(
				BlendVertexShader->GetVertexShader(),
				BlendVertexShader->SceneCoordinateScaleBiasParameter,
				FVector4(
					UVScaleX,
					UVScaleY,
					UVOffsetY,
					UVOffsetX
					)
				);

			// Draw a quad mapping the blurred pixels in the filter buffer to the scene color buffer.
			DrawDenormalizedQuad(
				View.X, View.Y, View.SizeX, View.SizeY,
				1,1, DownsampledSizeX,DownsampledSizeY,
				TargetSizeX, TargetSizeY,
				FilterBufferSizeX, FilterBufferSizeY);
		}
		else if( bUpscaleInBlend )
		{
			// PORT3240: retail 0x10ED49A4..0x10ED4C03 - the final effect does the screen percentage upscale itself: the blend is drawn to
			// the unscaled view rectangle of the full render target, scene color UVs scaled by ScreenPercentage, and the render thread
			// flag (GSceneRenderTargets.bPostProcessOnlyFamily, exe 0x123E7728) is set so FinishRenderViewTarget does not upscale a second time.
			INT UnscaledX = 0, UnscaledY = 0;
			UINT UnscaledSizeX = 0, UnscaledSizeY = 0;
			GSystemSettings.UnScaleScreenCoords(UnscaledX, UnscaledY, UnscaledSizeX, UnscaledSizeY,
				View.RenderTargetX, View.RenderTargetY, View.RenderTargetSizeX, View.RenderTargetSizeY);
			const UINT TargetSizeX = View.Family->RenderTarget->GetSizeX();
			const UINT TargetSizeY = View.Family->RenderTarget->GetSizeY();
			SetVertexShaderValue(
				BlendVertexShader->GetVertexShader(),
				BlendVertexShader->SceneCoordinateScaleBiasParameter,
				FVector4(
					// PORT3240: retail 0x10ED4A98 / 0x10ED4AD8 multiply order: size * 0.5 / buffer * ScreenPercentage * 0.01
					(FLOAT)TargetSizeX * 0.5f / (FLOAT)BufferSizeX * GSystemSettings.ScreenPercentage * 0.0099999998f,
					(FLOAT)TargetSizeY * -0.5f / (FLOAT)BufferSizeY * GSystemSettings.ScreenPercentage * 0.0099999998f,
					(0.5f * View.RenderTargetSizeY + View.RenderTargetY + 0.5f) / (FLOAT)BufferSizeY,
					(View.RenderTargetSizeX * 0.5f + View.RenderTargetX + 0.5f) / (FLOAT)BufferSizeX
					)
				);
			RHISetViewport(0, 0, 0.0f, TargetSizeX, TargetSizeY, 1.0f);
			DrawDenormalizedQuad(
				UnscaledX, UnscaledY, UnscaledSizeX, UnscaledSizeY,
				1,1, DownsampledSizeX,DownsampledSizeY,
				TargetSizeX, TargetSizeY,
				FilterBufferSizeX, FilterBufferSizeY);
			GSceneRenderTargets.bPostProcessOnlyFamily = TRUE;

			// retail resolves after either draw path (0x10ED4D28..0x10ED4DA2) with the view's render target rectangle
			FResolveParams ResolveParams;
			ResolveParams.X1 = View.RenderTargetX;
			ResolveParams.Y1 = View.RenderTargetY;
			ResolveParams.X2 = View.RenderTargetX + View.RenderTargetSizeX;
			ResolveParams.Y2 = View.RenderTargetY + View.RenderTargetSizeY;
			// PORT3240: retail 0x10ED4D8D resolves only the LDR scene color, and only when the scene is resolved; an HDR target is left
			// unresolved (its readers sample the render target's own texture while the flag below is set)
			if( View.Family->bResolveScene )
			{
				GSceneRenderTargets.FinishRenderingSceneColorLDR(TRUE,ResolveParams);
			}
			// PORT3240: retail 0x10ED4DA7 sets dword_123E772C = 1: the scene color render target holds changes that are not in its resolve
			// texture (Huxley draws the UI into it afterwards), see FSceneRenderer::FinishRenderViewTarget
			GSceneRenderTargets.SetSceneColorUnresolved();
		}
		else
		{
			SetVertexShaderValue(
				BlendVertexShader->GetVertexShader(),
				BlendVertexShader->SceneCoordinateScaleBiasParameter,
				FVector4(
					+0.5f,
					-0.5f,
					+0.5f + GPixelCenterOffset / BufferSizeY,
					+0.5f + GPixelCenterOffset / BufferSizeX
					)
				);

			// Draw a quad mapping the blurred pixels in the filter buffer to the scene color buffer.
			DrawDenormalizedQuad(
				View.RenderTargetX,View.RenderTargetY, View.RenderTargetSizeX,View.RenderTargetSizeY,
				1,1, DownsampledSizeX,DownsampledSizeY,
				BufferSizeX, BufferSizeY,
				FilterBufferSizeX, FilterBufferSizeY);

			FResolveParams ResolveParams;
			ResolveParams.X1 = View.RenderTargetX;
			ResolveParams.Y1 = View.RenderTargetY;
			ResolveParams.X2 = View.RenderTargetX + View.RenderTargetSizeX;
			ResolveParams.Y2 = View.RenderTargetY + View.RenderTargetSizeY;

			// PORT3240: retail 0x10ED4D8D resolves only the LDR scene color, and only when the scene is resolved. The HDR target is left
			// unresolved: while the flag below is set its readers sample the scene color render target's own texture
			// (FSceneTextureShaderParameters::Set 0x10FB41E8, FinishRenderViewTarget 0x110ABC34).
			if( View.Family->bResolveScene )
			{
				// Resolve the scene color LDR buffer.
				GSceneRenderTargets.FinishRenderingSceneColorLDR(TRUE,ResolveParams);
			}
			// PORT3240: retail 0x10ED4DA7 sets dword_123E772C = 1 (see above)
			GSceneRenderTargets.SetSceneColorUnresolved();
		}

		View.bUseLDRSceneColor = TRUE; // Indicate that from now on the scene color is in an LDR surface.

		return TRUE;
	}

protected:
	/** mirrored material properties (see UberPostProcessEffect.uc) */
	FVector			SceneShadows;
	FVector			SceneHighLights;
	FVector			SceneMidTones;
	FLOAT			SceneDesaturation;
	
	/** bound shader state for the blend pass */
	static FGlobalBoundShaderState UberBlendBoundShaderState;

	/** PORT3240: bound shader state for the simple blend pass */
	static FGlobalBoundShaderState SimpleBlendBoundShaderState;
};

FGlobalBoundShaderState FUberPostProcessSceneProxy::UberBlendBoundShaderState;
FGlobalBoundShaderState FUberPostProcessSceneProxy::SimpleBlendBoundShaderState;

/**
 * Creates a proxy to represent the render info for a post process effect
 * @param WorldSettings - The world's post process settings for the view.
 * @return The proxy object.
 */
/**
 * PORT3240: retail 0x10ED1F50 (UUberPostProcessEffect vtable 0x11E81F04 + 4; 0x10ED67E0 is UMotionBlurEffect's): shown when the colour balance
 * is allowed (settings dword 95, 0x123DA430) or UDOFAndBloomEffect::IsShown (0x10ECF170) says so, and the family shows post processing.
 * With the colour balance allowed the bShowInGame / bShowInEditor flags are not consulted.
 */
UBOOL UUberPostProcessEffect::IsShown(const FSceneView* View) const
{
	return ( GSystemSettings.bAllowColorBalance || Super::IsShown( View ) ) && ( View->Family->ShowFlags & SHOW_PostProcess ) != 0;
}

FPostProcessSceneProxy* UUberPostProcessEffect::CreateSceneProxy(const FPostProcessSettings* WorldSettings)
{
    return new FUberPostProcessSceneProxy(this,WorldSettings);
}

