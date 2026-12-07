/*=============================================================================
	Port3240_PostPasses.cpp: the Webzen post process passes of the 3240 exe (HuxleyMMOGame.exe):
	  * sun scatter (FSunScatterPostProcessSceneProxy::Render, exe 0x10ED5020)
	  * ambient occlusion (FAmbientOcclusionPostProcessSceneProxy::Render 0x10ECB0E0 and its passes in AmbientOcclusionRendering.cpp 0x10EBF670..0x10ECB0E0)

	The exe's RHI takes an explicit context and creates state objects; this tree's RHI is the global one, so every state helper (0x10EC25D0 depth, 0x10EC2650
	rasterizer, 0x10E535E0 blend, ...) is mapped to the equivalent TStatic*State.

	Mesh passes (exe AmbientOcclusionRendering.cpp): "MaskNonOccluders" (0x10ECA080 tail) and "DynamicHistoryUpdate" (0x10ECA950 tail) draw the dynamic primitives
	through TDynamicPrimitiveDrawer<FAOMaskDrawingPolicyFactory> (exe vtable 0x11E7D5D4, factory 0x10EC8180, policy vtable 0x11E7D4CC, ctor 0x10EC2400) with
	TAOMeshVertexShader<0> + TAOMaskPixelShader<AO_OcclusionMask / AO_HistoryMask>. The exe's policy has a third mode 2 (TAOMeshVertexShader<1> +
	TAOMaskPixelShader<AO_HistoryUpdate>, 0x10EC8030 / 0x10EBF670 / 0x10EBAE40) but its constructor 0x10EC2400 can only produce modes 0 and 1 and
	TAOMeshVertexShader<1>::ShouldCache (0x10EBB450) is FALSE, so mode 2 is dead code in the exe and is not ported.
	Not ported: the ARBITRARY_PROJECTION shader variant (taken only when the flag dword_123DB9C0 is set, never in the game) and the downsample branch of
	0x10ECA080 guarded by dword_123DDDF8 (no writer anywhere in the exe, always 0).
=============================================================================*/

#include "EnginePrivate.h"
#include "ScenePrivate.h"
#include "SceneFilterRendering.h"
#include "ScreenRendering.h"
#include "Port3240_PostShaders.h"
#include "Port3240_PostPasses.h"

extern TGlobalResource<FFilterVertexDeclaration> GFilterVertexDeclaration;

/*-----------------------------------------------------------------------------
	Sun scatter
-----------------------------------------------------------------------------*/

UBOOL Port3240_RenderSunScatter(FViewInfo& View,const FRotator& SunDirection,const FColor& ScatteringColor,FLOAT Falloff,FLOAT MaxOcclusionDepth)
{
	// exe 0x10ED5020: HDR rendering (GSystemSettings.bAllowFloatingPointRenderTargets, 0x123DA42C) is required and the scene color must not be in the LDR surface.
	if( !GSystemSettings.bAllowFloatingPointRenderTargets || View.bUseLDRSceneColor )
	{
		return FALSE;
	}

	// The sun is one unit away from the eye in the sun direction.
	const FVector SunWorldPosition = FVector(View.ViewOrigin) + SunDirection.Vector();
	// exe 0x10EA68E0 (= FSceneView::Project): xyz / w, w
	const FPlane SunScreen = View.Project(SunWorldPosition);

	// exe: the pass only runs when the projected z is <= 0 (the sun is 1 unit from the eye, i.e. closer than the near plane, so z/w <= 0 means "in front").
	if( SunScreen.Z <= 0.0f )
	{
		const UINT BufferSizeX = GSceneRenderTargets.GetBufferSizeX();
		const UINT BufferSizeY = GSceneRenderTargets.GetBufferSizeY();
		const UINT FilterBufferSizeX = GSceneRenderTargets.GetFilterBufferSizeX();
		const UINT FilterBufferSizeY = GSceneRenderTargets.GetFilterBufferSizeY();
		const UINT DownsampledSizeX = View.RenderTargetSizeX / GSceneRenderTargets.GetFilterDownsampleFactor();
		const UINT DownsampledSizeY = View.RenderTargetSizeY / GSceneRenderTargets.GetFilterDownsampleFactor();
		const FLOAT SunScreenU = (SunScreen.X + 1.0f) * 0.5f;
		const FLOAT SunScreenV = 0.5f - SunScreen.Y * 0.5f;

		// States of the exe's first block (0x10EC25D0 depth: no write / always, 0x10EC2650 rasterizer: solid / no culling, 0x10E535E0 blend: opaque).
		RHISetDepthState(TStaticDepthState<FALSE,CF_Always>::GetRHI());
		RHISetRasterizerState(TStaticRasterizerState<FM_Solid,CM_None>::GetRHI());
		RHISetBlendState(TStaticBlendState<>::GetRHI());

		/*---------------- pass 1: scatter into the active filter buffer ----------------*/
		GSceneRenderTargets.BeginRenderingFilter();	// exe 0x10FB2CB0

		{
			TShaderMapRef<FScreenVertexShader> VertexShader(GetGlobalShaderMap());
			TShaderMapRef<FSunScatterPixelShader> PixelShader(GetGlobalShaderMap());

			// PORT3240: retail 0x10ED5286-0x10ED54A1 sets every parameter first and the bound shader state last
			PixelShader->SceneTextureParameters.Set(&View,*PixelShader);	// exe 0x10FB40E0
			// exe: the color bytes as plain 0..1 floats (no gamma conversion)
			const FLinearColor ScatterColor(ScatteringColor.R * 0.0039215689f,ScatteringColor.G * 0.0039215689f,ScatteringColor.B * 0.0039215689f,ScatteringColor.A * 0.0039215689f);
			SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->ScatterColorParameter,ScatterColor);

			// PORT3240: retail 0x10ED532B-0x10ED53E1 sets a float4: the projected sun position with z = projected z and w = 1, x/y replaced
			const FVector4 ScreenLightPos(
				((FLOAT)View.RenderTargetSizeX * SunScreenU + (FLOAT)View.RenderTargetX) / (FLOAT)BufferSizeX,
				((FLOAT)View.RenderTargetSizeY * SunScreenV + (FLOAT)View.RenderTargetY) / (FLOAT)BufferSizeY,
				SunScreen.Z,
				1.0f);
			SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->ScreenLightPosParameter,ScreenLightPos);
			SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->MaxOcclusionDepthParameter,MaxOcclusionDepth);
			SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->DensityParameter,Falloff);
			// exe: (BufferSizeX / SizeX, BufferSizeY / SizeX, 0) (sic: the second component divides by the view width in the exe too)
			const FLOAT LightDistScaleX = (FLOAT)BufferSizeX / (FLOAT)View.RenderTargetSizeX;
			const FVector LightDistScale(LightDistScaleX,LightDistScaleX * (FLOAT)BufferSizeY / (FLOAT)BufferSizeX,0.0f);
			SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->LightDistScaleParameter,LightDistScale);

			static FGlobalBoundShaderState BoundShaderState;
			SetGlobalBoundShaderState(BoundShaderState,GFilterVertexDeclaration.VertexDeclarationRHI,*VertexShader,*PixelShader,sizeof(FFilterVertex));

			// The quad is 10 texels larger than the downsampled view (the filter reads a border).
			const FLOAT SizeX4 = (FLOAT)DownsampledSizeX;
			const FLOAT SizeY4 = (FLOAT)DownsampledSizeY;
			const FLOAT RatioX = (SizeX4 + 10.0f) / SizeX4;
			const FLOAT RatioY = (SizeY4 + 10.0f) / SizeY4;
			const FLOAT CenterX = (FLOAT)View.RenderTargetSizeX * 0.5f + (FLOAT)View.RenderTargetX;
			const FLOAT CenterY = (FLOAT)View.RenderTargetSizeY * 0.5f + (FLOAT)View.RenderTargetY;
			DrawDenormalizedQuad(
				0.0f,0.0f,
				SizeX4 + 10.0f,SizeY4 + 10.0f,
				((FLOAT)View.RenderTargetX - CenterX) * RatioX + CenterX,
				((FLOAT)View.RenderTargetY - CenterY) * RatioY + CenterY,
				RatioX * (FLOAT)View.RenderTargetSizeX,
				RatioY * (FLOAT)View.RenderTargetSizeY,
				FilterBufferSizeX,FilterBufferSizeY,
				BufferSizeX,BufferSizeY);
		}
		// PORT3240: no resolve - retail's ping-pong source getter 0x10ECBA50 samples the inactive filter surface's own render target texture
		GSceneRenderTargets.SwapFilterBuffers();	// exe 0x10FB11D0

		/*---------------- pass 2: radial filter into the other filter buffer ----------------*/
		GSceneRenderTargets.BeginRenderingFilter();

		{
			TShaderMapRef<FScreenVertexShader> VertexShader(GetGlobalShaderMap());
			TShaderMapRef<FRadialFilterPixelShader> PixelShader(GetGlobalShaderMap());

			// PORT3240: retail 0x10ED5641-0x10ED5728: parameters first, bound shader state last
			// exe 0x10ED4EE0: scene textures and the scatter result (linear / clamp) of pass 1
			PixelShader->SceneTextureParameters.Set(&View,*PixelShader);
			SetTextureParameter(
				PixelShader->GetPixelShader(),
				PixelShader->ScatterTextureParameter,
				TStaticSamplerState<SF_Linear,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI(),
				GSceneRenderTargets.GetFilterColorSourceTexture());

			const FLOAT SizeX4 = (FLOAT)DownsampledSizeX;
			const FLOAT SizeY4 = (FLOAT)DownsampledSizeY;
			// PORT3240: retail 0x10ED566C-0x10ED56A4: the same float4 as pass 1 (z = projected z, w = 1) with new x/y
			const FVector4 ScreenLightPos(
				SunScreenU * (SizeX4 + 10.0f) / (FLOAT)FilterBufferSizeX,
				SunScreenV * (SizeY4 + 10.0f) / (FLOAT)FilterBufferSizeY,
				SunScreen.Z,
				1.0f);
			SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->ScreenLightPosParameter,ScreenLightPos);
			const FVector ScreenSize((FLOAT)FilterBufferSizeX,(FLOAT)FilterBufferSizeY,0.0f);
			SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->ScreenSizeParameter,ScreenSize);
			SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->MaxOcclusionDepthParameter,MaxOcclusionDepth);

			static FGlobalBoundShaderState BoundShaderState;
			SetGlobalBoundShaderState(BoundShaderState,GFilterVertexDeclaration.VertexDeclarationRHI,*VertexShader,*PixelShader,sizeof(FFilterVertex));

			DrawDenormalizedQuad(
				5.0f,5.0f,SizeX4,SizeY4,
				5.0f,5.0f,SizeX4,SizeY4,
				FilterBufferSizeX,FilterBufferSizeY,
				FilterBufferSizeX,FilterBufferSizeY);
		}
		// PORT3240: see pass 1 (no resolve)
		GSceneRenderTargets.SwapFilterBuffers();

		/*---------------- pass 3: add the radial result to the scene color ----------------*/
		GSceneRenderTargets.BeginRenderingSceneColor(FALSE);	// exe 0x10FB12B0 (HDR: View.bUseLDRSceneColor was rejected above)

		{
			TShaderMapRef<FScreenVertexShader> VertexShader(GetGlobalShaderMap());
			TShaderMapRef<FScreenPixelShader> PixelShader(GetGlobalShaderMap());

			// exe 0x10ED3DF0: FScreenPixelShader parameters from a temporary FTexture holding the result (FilterColor ping-pong source)
			// PORT3240: retail 0x10ED5822-0x10ED58AB only sets the texture: the FTexture's sampler state stays NULL (FTexture ctor 0x10C992F0), so
			// RHISetSamplerState 0x110D1E00 leaves that sampler's filter / address states as the previous pass set them
			FTexture FilterResult;
			const FTexture2DRHIRef FilterSourceTexture = GSceneRenderTargets.GetFilterColorSourceTexture();
			FilterResult.TextureRHI = *(const FTextureRHIRef*)&FilterSourceTexture;
			PixelShader->SetParameters(&FilterResult);

			// PORT3240: retail 0x10ED58C8: bound shader state after the parameters
			static FGlobalBoundShaderState BoundShaderState;
			SetGlobalBoundShaderState(BoundShaderState,GFilterVertexDeclaration.VertexDeclarationRHI,*VertexShader,*PixelShader,sizeof(FFilterVertex));

			// exe 0x10ED3F20: additive
			RHISetBlendState(TStaticBlendState<BO_Add,BF_One,BF_One,BO_Add,BF_Zero,BF_One>::GetRHI());

			const FLOAT SizeX4 = (FLOAT)DownsampledSizeX;
			const FLOAT SizeY4 = (FLOAT)DownsampledSizeY;
			DrawDenormalizedQuad(
				(FLOAT)View.RenderTargetX,(FLOAT)View.RenderTargetY,(FLOAT)View.RenderTargetSizeX,(FLOAT)View.RenderTargetSizeY,
				5.0f,5.0f,SizeX4,SizeY4,
				BufferSizeX,BufferSizeY,
				FilterBufferSizeX,FilterBufferSizeY);
		}

		// PORT3240: retail 0x10ED5A6E / 0x10ED5A7D: FinishRenderingSceneColor(bKeepChanges = FALSE, nothing is resolved here) and
		// dword_123E772C = 1. While that flag is set the readers sample the scene color render target's own texture (FSceneTextureShaderParameters::Set
		// 0x10FB41E8, FinishRenderViewTarget 0x110ABC34, both ported), and the passes that need the resolve texture resolve it first
		// (ResolveSceneColorIfPending 0x10FB2680).
		GSceneRenderTargets.FinishRenderingSceneColor(FALSE);
		GSceneRenderTargets.SetSceneColorUnresolved();
	}

	return TRUE;
}

/*-----------------------------------------------------------------------------
	Ambient occlusion
-----------------------------------------------------------------------------*/

/** exe 0x10EC2FA0 */
void FAmbientOcclusionParams::Set(const FAmbientOcclusionViewParams& ViewParams,FShader* Shader,INT Mode)
{
	const FLOAT BufferSizeX = (FLOAT)GSceneRenderTargets.GetAOBufferSizeX();
	const FLOAT BufferSizeY = (FLOAT)GSceneRenderTargets.GetAOBufferSizeY();

	ScreenPositionScaleBias = FVector4(
		(ViewParams.FSizeX / BufferSizeX) * 0.5f,
		(ViewParams.FSizeY / BufferSizeY) * -0.5f,
		((FLOAT)ViewParams.X + ViewParams.FSizeX * 0.5f + 0.5f) / BufferSizeX,
		((FLOAT)ViewParams.Y + ViewParams.FSizeY * 0.5f + 0.5f) / BufferSizeY);
	SetPixelShaderValue(Shader->GetPixelShader(),AOScreenPositionScaleBiasParameter,ScreenPositionScaleBias);

	if( ScreenEdgeLimitsParameter.GetNumBytes() > 0 )
	{
		// the texel centre clamp rectangle
		const FVector4 Limits(
			ScreenPositionScaleBias.X * -1.0f + ScreenPositionScaleBias.Z,
			ScreenPositionScaleBias.Y + ScreenPositionScaleBias.W,
			ScreenPositionScaleBias.X + ScreenPositionScaleBias.Z,
			ScreenPositionScaleBias.Y * -1.0f + ScreenPositionScaleBias.W);
		SetPixelShaderValue(Shader->GetPixelShader(),ScreenEdgeLimitsParameter,Limits);
	}

	if( AmbientOcclusionTextureParameter.IsBound() )
	{
		FSamplerStateRHIRef Sampler = Mode == 1
			? TStaticSamplerState<SF_Linear,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI()
			: TStaticSamplerState<SF_Nearest,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI();
		SetTextureParameter(Shader->GetPixelShader(),AmbientOcclusionTextureParameter,Sampler,GSceneRenderTargets.GetAmbientOcclusionTexture());
	}
	if( AOHistoryTextureParameter.IsBound() )
	{
		SetTextureParameter(
			Shader->GetPixelShader(),
			AOHistoryTextureParameter,
			TStaticSamplerState<SF_Linear,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI(),
			GSceneRenderTargets.GetAOHistoryTexture());
	}
}

/** exe 0x10EBA660 */
static FAmbientOcclusionViewParams GetAOViewParams(const FViewInfo& View)
{
	const UINT Factor = GSceneRenderTargets.GetAOBufferFactor();
	FAmbientOcclusionViewParams Params;
	Params.Factor = Factor;
	// PORT3240: retail 0x10EBA677..0x10EBA69D divides the render target rectangle unsigned (div)
	Params.X = (INT)((UINT)View.RenderTargetX / Factor);
	Params.Y = (INT)((UINT)View.RenderTargetY / Factor);
	Params.SizeX = (INT)((UINT)View.RenderTargetSizeX / Factor);
	Params.SizeY = (INT)((UINT)View.RenderTargetSizeY / Factor);
	Params.FSizeX = (FLOAT)(INT)(View.SizeX / (FLOAT)Factor);
	Params.FSizeY = (FLOAT)(INT)(View.SizeY / (FLOAT)Factor);
	return Params;
}

static FResolveParams GetAOResolveParams(const FAmbientOcclusionViewParams& VP)
{
	return FResolveParams(VP.X,VP.Y,VP.X + VP.SizeX,VP.Y + VP.SizeY);
}

/**
 * The states shared by every AO pass: solid / no culling rasterizer, opaque blend and no depth (exe 0x10EC2650 / 0x10E535E0 / 0x10EC25D0).
 * PORT3240: retail sets them in this order in the occlusion (0x10EC6E80) and filter (0x10EC7204) passes; the downsample (0x10ECA4F6) and history
 * (0x10ECAB07) passes use rasterizer, depth, blend (SetAOPassStatesRasterDepthBlend).
 */
static void SetAOPassStates()
{
	RHISetRasterizerState(TStaticRasterizerState<FM_Solid,CM_None>::GetRHI());
	RHISetBlendState(TStaticBlendState<>::GetRHI());
	RHISetDepthState(TStaticDepthState<FALSE,CF_Always>::GetRHI());
}

static void SetAOPassStatesRasterDepthBlend()
{
	RHISetRasterizerState(TStaticRasterizerState<FM_Solid,CM_None>::GetRHI());
	RHISetDepthState(TStaticDepthState<FALSE,CF_Always>::GetRHI());
	RHISetBlendState(TStaticBlendState<>::GetRHI());
}

static void SetAOViewport(const FAmbientOcclusionViewParams& VP)
{
	RHISetViewport(VP.X,VP.Y,0.0f,VP.X + VP.SizeX,VP.Y + VP.SizeY,1.0f);
}

/** The full screen quad of the occlusion / filter / history passes: the AO rectangle of the view, sampled from the AO buffer. */
static void DrawAOQuad(const FAmbientOcclusionViewParams& VP)
{
	DrawDenormalizedQuad(
		0.0f,0.0f,(FLOAT)VP.SizeX,(FLOAT)VP.SizeY,
		(FLOAT)VP.X,(FLOAT)VP.Y,(FLOAT)VP.SizeX,(FLOAT)VP.SizeY,
		VP.SizeX,VP.SizeY,
		GSceneRenderTargets.GetAOBufferSizeX(),GSceneRenderTargets.GetAOBufferSizeY());
}

/** exe 0x10EBA9D0: ScreenToView = B * Inverse(ProjectionMatrix) * translate(-ViewOrigin) with B mapping depth like an (almost) infinite projection. */
static FMatrix GetAOScreenToView(const FViewInfo& View)
{
	const FMatrix PreTranslation(
		FPlane(1.0f,0.0f,0.0f,0.0f),
		FPlane(0.0f,1.0f,0.0f,0.0f),
		FPlane(0.0f,0.0f,1.0f,0.0f),
		FPlane(-View.ViewOrigin.X,-View.ViewOrigin.Y,-View.ViewOrigin.Z,1.0f));
	const FMatrix DepthRemap(
		FPlane(1.0f,0.0f,0.0f,0.0f),
		FPlane(0.0f,1.0f,0.0f,0.0f),
		FPlane(0.0f,0.0f,0.99900001f,1.0f),	// PORT3240: retail 0x10EBAA52 / 0x11D8607C is 0x3F7FBE77 (0.99899995f rounds to 0x3F7FBE76)
		FPlane(0.0f,0.0f,View.NearClippingDistance * -0.99900001f,0.0f));
	return DepthRemap * View.ProjectionMatrix.Inverse() * PreTranslation;
}

/** exe 0x10EBACA0: ScreenToWorldOffset for the history update. */
static FMatrix GetAOScreenToWorldOffset(const FViewInfo& View)
{
	// exe 0x10EBA2D0: the view matrix without translation
	FMatrix ViewRotation = View.ViewMatrix;
	ViewRotation.M[3][0] = 0.0f;
	ViewRotation.M[3][1] = 0.0f;
	ViewRotation.M[3][2] = 0.0f;
	const FMatrix DepthRemap(
		FPlane(1.0f,0.0f,0.0f,0.0f),
		FPlane(0.0f,1.0f,0.0f,0.0f),
		FPlane(0.0f,0.0f,0.99900001f,1.0f),	// PORT3240: retail 0x10EBACFB / 0x11D8607C is 0x3F7FBE77 (0.99899995f rounds to 0x3F7FBE76)
		FPlane(0.0f,0.0f,View.NearClippingDistance * -0.99900001f,0.0f));
	// PORT3240: retail 0x10EBACD5 multiplies FSceneView::InvProjectionMatrix (+0x250), not InvViewProjectionMatrix (+0x290)
	return DepthRemap * (View.InvProjectionMatrix * ViewRotation.Inverse());
}

/*-----------------------------------------------------------------------------
	AO mask mesh passes (exe 0x10EC2400 policy, 0x10EC8180 factory)
-----------------------------------------------------------------------------*/

/** exe 0x123DDE8C (copied from the pass parameters with a 0x1C byte memcpy): the AO rectangle the mask pixel shaders read through FAmbientOcclusionParams::Set. */
static FAmbientOcclusionViewParams GAOMaskViewParams;

/**
 * exe 0x10EC2400 (vtable 0x11E7D4CC): draws a mesh with the engine default material into the AO / AO history buffer. Mode 0 writes the "no occlusion from here" mask
 * (TAOMaskPixelShader<AO_OcclusionMask>), mode 1 passes this frame's occlusion through into the history (TAOMaskPixelShader<AO_HistoryMask>).
 */
class FAOMaskDrawingPolicy : public FMeshDrawingPolicy
{
public:
	FAOMaskDrawingPolicy(const FVertexFactory* InVertexFactory,const FMaterialRenderProxy* InMaterialRenderProxy,UBOOL bInHistoryMask)
		:	FMeshDrawingPolicy(InVertexFactory,InMaterialRenderProxy)
		,	VertexShader(NULL)
		,	OcclusionMaskPixelShader(NULL)
		,	HistoryMaskPixelShader(NULL)
		,	bHistoryMask(bInHistoryMask)
	{
		// PORT3240: retail 0x10D9AD00 (FMaterial::GetMeshShader) is fatal ("Couldn't find Shader %s for Material Resource %s!") when the default material
		// has no AO mesh vertex shader for this vertex factory.
		VertexShader = InMaterialRenderProxy->GetMaterial()->GetShader<TAOMeshVertexShader<0> >(InVertexFactory->GetType());
		if( bHistoryMask )
		{
			TShaderMapRef<TAOMaskPixelShader<AO_HistoryMask> > PixelShaderRef(GetGlobalShaderMap());	// exe 0x10EC1210
			HistoryMaskPixelShader = *PixelShaderRef;
		}
		else
		{
			TShaderMapRef<TAOMaskPixelShader<AO_OcclusionMask> > PixelShaderRef(GetGlobalShaderMap());	// exe 0x10EC12A0
			OcclusionMaskPixelShader = *PixelShaderRef;
		}
	}

	UBOOL IsValid() const
	{
		return VertexShader != NULL;
	}

	/** exe 0x10EC8030 (mode != 2) */
	void DrawShared(const FSceneView* SceneView,FBoundShaderStateRHIRef ShaderState) const
	{
		RHISetBoundShaderState(ShaderState);
		VertexShader->SetParameters(VertexFactory,MaterialRenderProxy,SceneView);	// exe 0x10EBB610
		// exe 0x10EC5760 / 0x10EC57C0: AOParams.Set(GAOMaskViewParams), HistoryConvergenceRates = (0,0)
		if( bHistoryMask )
		{
			HistoryMaskPixelShader->AOParams.Set(GAOMaskViewParams,HistoryMaskPixelShader,0);
			SetPixelShaderValue(HistoryMaskPixelShader->GetPixelShader(),HistoryMaskPixelShader->HistoryConvergenceRatesParameter,FVector2D(0.0f,0.0f));
		}
		else
		{
			OcclusionMaskPixelShader->AOParams.Set(GAOMaskViewParams,OcclusionMaskPixelShader,0);
			SetPixelShaderValue(OcclusionMaskPixelShader->GetPixelShader(),OcclusionMaskPixelShader->HistoryConvergenceRatesParameter,FVector2D(0.0f,0.0f));
		}
		FMeshDrawingPolicy::DrawShared(SceneView);	// exe 0x10CAB220
	}

	/** exe 0x10EBF670 (mode != 2): 0x10EBB720(Mesh, View, Mesh.LocalToWorld) then FMeshDrawingPolicy::SetMeshRenderState (0x10CAB120) */
	void SetMeshRenderState(const FSceneView* View,const FPrimitiveSceneInfo* PrimitiveSceneInfo,const FMeshElement& Mesh,UBOOL bBackFace,const ElementDataType& ElementData) const
	{
		VertexShader->SetLocalTransforms(View,Mesh.LocalToWorld,Mesh.WorldToLocal);	// PORT3240: retail 0x10EBF71A passes the view (PreviousLocalToWorld + PreViewTranslation)
		FMeshDrawingPolicy::SetMeshRenderState(PrimitiveSceneInfo,Mesh,bBackFace,ElementData);
	}

	/** exe 0x10EBAE40 */
	FBoundShaderStateRHIRef CreateBoundShaderState(DWORD DynamicStride = 0)
	{
		FVertexDeclarationRHIParamRef VertexDeclaration;
		DWORD StreamStrides[MaxVertexElementCount];

		FMeshDrawingPolicy::GetVertexDeclarationInfo(VertexDeclaration,StreamStrides);
		if( DynamicStride )
		{
			StreamStrides[0] = DynamicStride;
		}
		FShader* PixelShader = bHistoryMask ? (FShader*)HistoryMaskPixelShader : (FShader*)OcclusionMaskPixelShader;
		return RHICreateBoundShaderState(VertexDeclaration,StreamStrides,VertexShader->GetVertexShader(),PixelShader->GetPixelShader());
	}

private:
	TAOMeshVertexShader<0>* VertexShader;
	TAOMaskPixelShader<AO_OcclusionMask>* OcclusionMaskPixelShader;
	TAOMaskPixelShader<AO_HistoryMask>* HistoryMaskPixelShader;
	UBOOL bHistoryMask;
};

/**
 * exe 0x10EC8180 (DrawDynamicMesh) and 0x10EC9C00 (IsMaterialIgnored). The drawing context is the exe's INT: 2 = the foreground pass of the history update (never a
 * history mask), anything else lets a primitive that allows ambient occlusion use the history mask.
 */
class FAOMaskDrawingPolicyFactory
{
public:
	enum { bAllowSimpleElements = FALSE };
	struct ContextType
	{
		INT Mode;
		ContextType(INT InMode = 0) : Mode(InMode) {}
	};

	static UBOOL DrawDynamicMesh(
		const FViewInfo* View,
		ContextType DrawingContext,
		const FMeshElement& Mesh,
		UBOOL bBackFace,
		UBOOL bPreFog,
		const FPrimitiveSceneInfo* PrimitiveSceneInfo,
		FHitProxyId HitProxyId
		)
	{
		// exe 0x10EC8180: opaque and masked materials only, no decals
		const FMaterial* Material = Mesh.MaterialRenderProxy->GetMaterial();
		if( (UINT)Material->GetBlendMode() > (UINT)BLEND_Masked || Material->IsDecalMaterial() )
		{
			return FALSE;
		}
		// PORT3240: the exe tests the FPrimitiveSceneInfo flag +40 bit 10 (0x400), the scene info copy of UPrimitiveComponent::bAllowAmbientOcclusion (exe +0x120 bit 1)
		const UBOOL bHistoryMask = PrimitiveSceneInfo->Component->bAllowAmbientOcclusion && DrawingContext.Mode != 2;
		FAOMaskDrawingPolicy DrawingPolicy(Mesh.VertexFactory,GEngine->DefaultMaterial->GetRenderProxy(FALSE),bHistoryMask);
		if( !DrawingPolicy.IsValid() )
		{
			return FALSE;
		}
		DrawingPolicy.DrawShared(View,DrawingPolicy.CreateBoundShaderState(Mesh.GetDynamicVertexStride()));
		DrawingPolicy.SetMeshRenderState(View,PrimitiveSceneInfo,Mesh,bBackFace,FMeshDrawingPolicy::ElementDataType());
		DrawingPolicy.DrawMesh(Mesh);
		return TRUE;
	}

	static UBOOL IsMaterialIgnored(const FMaterialRenderProxy* MaterialRenderProxy)
	{
		// exe 0x10EC9C00 -> 0x10D90540: blend mode >= BLEND_Translucent
		return (UINT)MaterialRenderProxy->GetMaterial()->GetBlendMode() >= (UINT)BLEND_Translucent;
	}
};

/** exe dword_12366690 (0.01f, read only): a dynamic primitive must cover this fraction (squared) of the view distance to take part in the AO mesh passes. */
static const FLOAT GAOMeshMinScreenSizeFactor = 0.0100000007f;

/** The size test shared by both mesh passes (exe 0x10ECA080 / 0x10ECA950): radius^2 > (distance * LODDistanceFactor)^2 * GAOMeshMinScreenSizeFactor. */
static UBOOL IsAOPrimitiveBigEnough(const FViewInfo& View,const FPrimitiveSceneInfo* PrimitiveSceneInfo)
{
	const FLOAT DX = PrimitiveSceneInfo->Bounds.Origin.X - View.ViewOrigin.X;
	const FLOAT DY = PrimitiveSceneInfo->Bounds.Origin.Y - View.ViewOrigin.Y;
	const FLOAT DZ = PrimitiveSceneInfo->Bounds.Origin.Z - View.ViewOrigin.Z;
	const FLOAT DistanceSquared = (DX * DX + DY * DY + DZ * DZ) * View.LODDistanceFactor * View.LODDistanceFactor;
	return PrimitiveSceneInfo->Bounds.SphereRadius * PrimitiveSceneInfo->Bounds.SphereRadius > DistanceSquared * GAOMeshMinScreenSizeFactor;
}

/** exe 0x10ECA080 "MaskNonOccluders": the dynamic primitives that do not allow ambient occlusion write "no occlusion" (R = 1) into the AO buffer. */
static void RenderAOMaskNonOccluders(FViewInfo& View,const FAmbientOcclusionViewParams& VP,UINT DPGIndex)
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("MaskNonOccluders"));

	RHISetColorWriteMask(CW_RED);
	GAOMaskViewParams = VP;
	// PORT3240: retail 0x10ECA6FE..0x10ECA72D does not call RHISetViewParameters here (the port did); the mesh shaders use the view constants left set

	{
		TDynamicPrimitiveDrawer<FAOMaskDrawingPolicyFactory> Drawer(&View,DPGIndex,FAOMaskDrawingPolicyFactory::ContextType(0),TRUE,FALSE);
		for( INT PrimitiveIndex = 0; PrimitiveIndex < View.VisibleDynamicPrimitives.Num(); PrimitiveIndex++ )
		{
			const FPrimitiveSceneInfo* PrimitiveSceneInfo = View.VisibleDynamicPrimitives(PrimitiveIndex);
			const FPrimitiveViewRelevance& Relevance = View.PrimitiveViewRelevanceMap(PrimitiveSceneInfo->Id);
			if( !PrimitiveSceneInfo->Component->bAllowAmbientOcclusion
				&& View.PrimitiveVisibilityMap(PrimitiveSceneInfo->Id)
				&& !PrimitiveSceneInfo->bStaticShadowing
				&& Relevance.bOpaqueRelevance
				&& Relevance.GetDPG(DPGIndex)
				&& IsAOPrimitiveBigEnough(View,PrimitiveSceneInfo) )
			{
				Drawer.SetPrimitive(PrimitiveSceneInfo);
				PrimitiveSceneInfo->Proxy->DrawDynamicElements(&Drawer,&View,DPGIndex,0);
			}
		}
		RHISetColorWriteMask(CW_RED|CW_GREEN|CW_BLUE|CW_ALPHA);
	}
}

/**
 * exe 0x10ECA950 "DynamicHistoryUpdate": moving dynamic primitives must not smear the history. Primitives that allow ambient occlusion and moved since the last frame are
 * drawn with the history mask, primitives that do not allow it (or that have foreground elements) reset the history with the occlusion mask.
 */
static void RenderAODynamicHistoryUpdate(FViewInfo& View,const FAmbientOcclusionViewParams& VP,UINT DPGIndex)
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("DynamicHistoryUpdate"));

	// exe 0x10ECAD60 / 0x10ECB015: nullsub_26(96,32) / (32,96) around the loop (no-op in the PC build)
	GAOMaskViewParams = VP;
	// PORT3240: retail 0x10ECAD81..0x10ECADB1 does not call RHISetViewParameters here (the port did). It also copies the history convergence rates to
	// dword_123DDDF0/F4, which only the drawing policy's dead mode 2 reads.

	TDynamicPrimitiveDrawer<FAOMaskDrawingPolicyFactory> Drawer(&View,DPGIndex,FAOMaskDrawingPolicyFactory::ContextType(DPGIndex),TRUE,FALSE);
	TDynamicPrimitiveDrawer<FAOMaskDrawingPolicyFactory> ForegroundDrawer(&View,SDPG_Foreground,FAOMaskDrawingPolicyFactory::ContextType(2),TRUE,FALSE);
	for( INT PrimitiveIndex = 0; PrimitiveIndex < View.VisibleDynamicPrimitives.Num(); PrimitiveIndex++ )
	{
		const FPrimitiveSceneInfo* PrimitiveSceneInfo = View.VisibleDynamicPrimitives(PrimitiveIndex);
		const UBOOL bVisible = View.PrimitiveVisibilityMap(PrimitiveSceneInfo->Id);
		const FPrimitiveViewRelevance& Relevance = View.PrimitiveViewRelevanceMap(PrimitiveSceneInfo->Id);

		// exe 0x10ECAF19 ..: needs the pass's DPG, enough size and, for primitives that allow AO, a previous transform that differs from the current one
		UBOOL bResetsHistory = FALSE;
		if( Relevance.GetDPG(DPGIndex) && IsAOPrimitiveBigEnough(View,PrimitiveSceneInfo) )
		{
			if( !PrimitiveSceneInfo->Component->bAllowAmbientOcclusion )
			{
				bResetsHistory = TRUE;
			}
			else
			{
				const FMotionBlurInfo* MotionBlurInfo = NULL;
				if( PrimitiveSceneInfo->Scene->GetPrimitiveMotionBlurInfo(PrimitiveSceneInfo,MotionBlurInfo) && MotionBlurInfo
					&& !PrimitiveSceneInfo->Component->LocalToWorld.Equals(MotionBlurInfo->PreviousLocalToWorld,0.000099999997f) )
				{
					bResetsHistory = TRUE;
				}
			}
		}

		if( !bVisible || PrimitiveSceneInfo->bStaticShadowing || !Relevance.bOpaqueRelevance )
		{
			continue;
		}

		if( bResetsHistory && !Relevance.bForegroundDPG )
		{
			Drawer.SetPrimitive(PrimitiveSceneInfo);
			PrimitiveSceneInfo->Proxy->DrawDynamicElements(&Drawer,&View,DPGIndex,0);
		}
		else if( bResetsHistory || Relevance.bForegroundDPG )
		{
			ForegroundDrawer.SetPrimitive(PrimitiveSceneInfo);
			PrimitiveSceneInfo->Proxy->DrawDynamicElements(&ForegroundDrawer,&View,SDPG_Foreground,0);
		}
	}
}

/**
 * exe 0x10ECA080 (the full screen part): downsample the scene depth into the AO buffer.
 * @return retail's "downsample skipped" flag (always FALSE, see below); the driver stores it in FViewInfo +0x6D4 bit 0 and passes it to the apply pass
 */
static UBOOL RenderAODownsampleDepth(FViewInfo& View,const FAmbientOcclusionViewParams& VP,UINT DPGIndex)
{
	// exe 0x10ECA080 editor branch: a view that does not cover the whole AO buffer first clears its rectangle to (occlusion 0, depth 65504)
	if( GIsEditor && ((UINT)VP.SizeX < GSceneRenderTargets.GetAOBufferSizeX() || (UINT)VP.SizeY < GSceneRenderTargets.GetAOBufferSizeY()) )
	{
		GSceneRenderTargets.BeginRenderingAmbientOcclusion();
		const FLinearColor ClearColor(0.0f,65504.0f,0.0f,0.0f);	// PORT3240: retail 0x10ECA0F9 loads 65504.0 (0x477FE000, the largest half float)
		RHISetViewport(VP.X,VP.Y,0.0f,VP.X + VP.SizeX,VP.Y + VP.SizeY,1.0f);
		FBatchedElements BatchedElements;
		const INT V0 = BatchedElements.AddVertex(FVector4(-1.0f,-1.0f,0.0f,1.0f),FVector2D(0.0f,0.0f),ClearColor,FHitProxyId());
		const INT V1 = BatchedElements.AddVertex(FVector4( 1.0f,-1.0f,0.0f,1.0f),FVector2D(1.0f,0.0f),ClearColor,FHitProxyId());
		const INT V2 = BatchedElements.AddVertex(FVector4(-1.0f, 1.0f,0.0f,1.0f),FVector2D(0.0f,1.0f),ClearColor,FHitProxyId());
		const INT V3 = BatchedElements.AddVertex(FVector4( 1.0f, 1.0f,0.0f,1.0f),FVector2D(1.0f,1.0f),ClearColor,FHitProxyId());
		RHISetBlendState(TStaticBlendState<>::GetRHI());
		RHISetDepthState(TStaticDepthState<FALSE,CF_Always>::GetRHI());
		RHISetRasterizerState(TStaticRasterizerState<FM_Solid,CM_None>::GetRHI());
		BatchedElements.AddTriangle(V0,V1,V3,GWhiteTexture,BLEND_Opaque);
		BatchedElements.AddTriangle(V0,V3,V2,GWhiteTexture,BLEND_Opaque);
		BatchedElements.Draw(FMatrix::Identity,GSceneRenderTargets.GetAOBufferSizeX(),GSceneRenderTargets.GetAOBufferSizeY(),FALSE,1.0f);
		GSceneRenderTargets.FinishRenderingAmbientOcclusion(GetAOResolveParams(VP));
	}

	// PORT3240: retail 0x10ECA4A1..0x10ECA6B4: the "DownsampleDepth" event ends before the "MaskNonOccluders" event begins (the port nested them)
	const UBOOL bDownsampleSkipped = FALSE;
	{
		SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("DownsampleDepth"));

		GSceneRenderTargets.BeginRenderingAmbientOcclusion();
		// PORT3240: retail 0x10ECA4A6 skips the downsample (and returns TRUE) when AO factor == 2 && ShowFlags (Family +0x18) & 0x800 && dword_123DDDF8 &&
		// dword_1236630C; dword_123DDDF8 is a .bss dword nothing writes (single read xref), so the skip never happens.
		SetAOPassStatesRasterDepthBlend();	// PORT3240: retail 0x10ECA4F6 / 0x10ECA539 / 0x10ECA57C order: rasterizer, depth, blend
		SetAOViewport(VP);

		TShaderMapRef<FDownsampleDepthVertexShader> VertexShader(GetGlobalShaderMap());
		TShaderMapRef<FDownsampleDepthPixelShader> PixelShader(GetGlobalShaderMap());
		static FGlobalBoundShaderState BoundShaderState;
		SetGlobalBoundShaderState(BoundShaderState,GFilterVertexDeclaration.VertexDeclarationRHI,*VertexShader,*PixelShader,sizeof(FFilterVertex));

		// exe 0x10EBF180
		VertexShader->SetParameters(FVector2D(0.5f / (FLOAT)GSceneRenderTargets.GetBufferSizeX(),0.5f / (FLOAT)GSceneRenderTargets.GetBufferSizeY()));
		PixelShader->SetParameters(&View);

		DrawDenormalizedQuad(
			0.0f,0.0f,(FLOAT)VP.SizeX,(FLOAT)VP.SizeY,
			(FLOAT)View.RenderTargetX,(FLOAT)View.RenderTargetY,(FLOAT)View.RenderTargetSizeX,(FLOAT)View.RenderTargetSizeY,
			VP.SizeX,VP.SizeY,
			GSceneRenderTargets.GetBufferSizeX(),GSceneRenderTargets.GetBufferSizeY());
	}

	RenderAOMaskNonOccluders(View,VP,DPGIndex);

	GSceneRenderTargets.FinishRenderingAmbientOcclusion(GetAOResolveParams(VP));
	return bDownsampleSkipped;
}

/**
 * exe 0x10EC3A20 (bArbitraryProjection FALSE) / 0x10EC36B0 (TRUE): the occlusion pixel shader parameters. The two differ only in the projection constant:
 * ProjectionScale for the default shader, the full ProjectionMatrix for the ARBITRARY_PROJECTION shader.
 */
template<UBOOL bArbitraryProjection>
static void SetAOOcclusionPixelShaderParameters(TAmbientOcclusionPixelShader<FDefaultQualityAO,bArbitraryProjection>* PixelShader,const FViewInfo& View,const FAmbientOcclusionViewParams& VP,const FAmbientOcclusionSettings& S)
{
	PixelShader->AOParams.Set(VP,PixelShader,0);

	// the eight corners of the unit cube (exe static initializer 0x11C6E4E0: FVector(+-1,+-1,+-1) normalised with appInvSqrt = 0x3F13CD3A)
	static FVector4 OcclusionSampleOffsets[8];
	static UBOOL bOffsetsInitialized = FALSE;
	if( !bOffsetsInitialized )
	{
		const FLOAT K = 0.57735026f;
		const FLOAT Signs[8][3] = { {1,1,1},{1,1,-1},{1,-1,1},{-1,1,1},{1,-1,-1},{-1,-1,1},{-1,1,-1},{-1,-1,-1} };
		for( INT i = 0; i < 8; i++ )
		{
			OcclusionSampleOffsets[i] = FVector4(Signs[i][0] * K,Signs[i][1] * K,Signs[i][2] * K,1.0f);
		}
		bOffsetsInitialized = TRUE;
	}
	SetPixelShaderValues(PixelShader->GetPixelShader(),PixelShader->OcclusionSampleOffsetsParameter,OcclusionSampleOffsets,8);

	// PORT3240: retail reads GEngine->RandomNormalTexture->Resource without NULL checks; the port keeps its guards (a NULL texture crashes retail)
	UTexture2D* RandomNormalTexture = GEngine->RandomNormalTexture;
	if( RandomNormalTexture && RandomNormalTexture->Resource )
	{
		SetTextureParameter(
			PixelShader->GetPixelShader(),
			PixelShader->RandomNormalTextureParameter,
			TStaticSamplerState<SF_Nearest,AM_Wrap,AM_Wrap,AM_Wrap>::GetRHI(),
			RandomNormalTexture->Resource->TextureRHI,0,RandomNormalTexture->Resource->bSRGB);
	}

	if( bArbitraryProjection )
	{
		// PORT3240: retail 0x10EC3819 (ARBITRARY_PROJECTION shader): the full projection matrix instead of ProjectionScale
		SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->ProjectionMatrixParameter,View.ProjectionMatrix);
	}
	else
	{
		const FLOAT ProjectionScaleX = View.ProjectionMatrix.M[0][0] * PixelShader->AOParams.ScreenPositionScaleBias.X;
		const FLOAT ProjectionScaleY = View.ProjectionMatrix.M[1][1] * PixelShader->AOParams.ScreenPositionScaleBias.Y;
		SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->ProjectionScaleParameter,FVector2D(ProjectionScaleX,ProjectionScaleY));
	}

	if( RandomNormalTexture )
	{
		SetPixelShaderValue(
			PixelShader->GetPixelShader(),
			PixelShader->NoiseScaleParameter,
			FVector4(
				(FLOAT)GSceneRenderTargets.GetAOBufferSizeX() / (FLOAT)RandomNormalTexture->SizeX,
				(FLOAT)GSceneRenderTargets.GetAOBufferSizeY() / (FLOAT)RandomNormalTexture->SizeY,
				0.0f,0.0f));
	}

	SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->OcclusionCalcParametersParameter,
		FVector4(S.OcclusionRadius,S.OcclusionAttenuation,S.HaloDistanceThreshold,S.HaloOcclusion));
	SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->HaloDistanceScaleParameter,S.HaloDistanceScale);
	SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->OcclusionRemapParametersParameter,
		FVector4(S.OcclusionPower,S.OcclusionScale,S.OcclusionBias,S.MinOcclusion));
	SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->OcclusionFadeoutParametersParameter,
		FVector4(S.OcclusionFadeoutMinDistance,1.0f / (S.OcclusionFadeoutMaxDistance - S.OcclusionFadeoutMinDistance),0.0f,0.0f));
	// PORT3240: retail 0x10EC3D4E..0x10EC3D7A evaluates this on the x87 stack (53 bit precision, D3DCREATE_FPU_PRESERVE) and rounds once:
	// (70 / BufferSizeX) / (M[0][0] * AOScreenPositionScaleBias.X), every step in double
	const DOUBLE MaxRadiusTransform =
		(70.0 / (DOUBLE)GSceneRenderTargets.GetBufferSizeX())
		/ ((DOUBLE)View.ProjectionMatrix.M[0][0] * (DOUBLE)PixelShader->AOParams.ScreenPositionScaleBias.X);
	SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->MaxRadiusTransformParameter,(FLOAT)MaxRadiusTransform);
}

/** exe 0x10EC6E00: the occlusion pass. */
static void RenderAOOcclusion(FViewInfo& View,const FAmbientOcclusionViewParams& VP,const FAmbientOcclusionSettings& S)
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("Occlusion"));

	GSceneRenderTargets.BeginRenderingAmbientOcclusion();
	SetAOPassStates();
	SetAOViewport(VP);

	TShaderMapRef<FAmbientOcclusionVertexShader> VertexShader(GetGlobalShaderMap());
	VertexShader->SetParameters(GetAOScreenToView(View));

	// PORT3240: retail 0x10EC6F7E: tiled screenshots (dword_123DB9C0 = GIsTiledScreenshot) use the ARBITRARY_PROJECTION shader (0x10EC36B0); the port
	// always used the default one. Retail also sets the pixel shader parameters before SetGlobalBoundShaderState.
	extern UBOOL GIsTiledScreenshot;
	if( GIsTiledScreenshot )
	{
		TShaderMapRef<TAmbientOcclusionPixelShader<FDefaultQualityAO,TRUE> > PixelShader(GetGlobalShaderMap());
		SetAOOcclusionPixelShaderParameters<TRUE>(*PixelShader,View,VP,S);
		static FGlobalBoundShaderState BoundShaderState;
		SetGlobalBoundShaderState(BoundShaderState,GFilterVertexDeclaration.VertexDeclarationRHI,*VertexShader,*PixelShader,sizeof(FFilterVertex));
	}
	else
	{
		TShaderMapRef<TAmbientOcclusionPixelShader<FDefaultQualityAO,FALSE> > PixelShader(GetGlobalShaderMap());
		SetAOOcclusionPixelShaderParameters<FALSE>(*PixelShader,View,VP,S);
		static FGlobalBoundShaderState BoundShaderState;
		SetGlobalBoundShaderState(BoundShaderState,GFilterVertexDeclaration.VertexDeclarationRHI,*VertexShader,*PixelShader,sizeof(FFilterVertex));
	}

	DrawAOQuad(VP);
	GSceneRenderTargets.FinishRenderingAmbientOcclusion(GetAOResolveParams(VP));
}

/** exe 0x10EC7140: one edge preserving filter pass with N samples (N / 2 float4 of packed offset pairs). */
template<UINT N>
static void RenderAOEdgeFilterN(FViewInfo& View,const FAmbientOcclusionViewParams& VP,const FAmbientOcclusionSettings& S,UBOOL bHorizontal,const FVector2D* Offsets)
{
	TShaderMapRef<FEdgePreservingFilterVertexShader> VertexShader(GetGlobalShaderMap());
	TShaderMapRef<TEdgePreservingFilterPixelShader<N> > PixelShader(GetGlobalShaderMap());

	// exe 0x10EC3DC0 ... 0x10EC55E0
	// PORT3240: retail (0x10EC74CD, 0x10EC7568, ...) sets the pixel shader parameters before SetGlobalBoundShaderState (the port set them after)
	PixelShader->AOParams.Set(VP,*PixelShader,0);

	FVector4 PackedOffsets[N / 2];
	for( UINT Pair = 0; Pair < N / 2; Pair++ )
	{
		PackedOffsets[Pair] = FVector4(Offsets[2 * Pair].X,Offsets[2 * Pair].Y,Offsets[2 * Pair + 1].X,Offsets[2 * Pair + 1].Y);
	}
	SetPixelShaderValues(PixelShader->GetPixelShader(),PixelShader->FilterSampleOffsetsParameter,PackedOffsets,N / 2);

	// PORT3240: retail 0x10EC3FA2..0x10EC400E (and the other sample counts) multiplies on the x87 stack (53 bit precision) and rounds once:
	// ScreenPositionScaleBias * Projection * FilterDistanceScale * BufferSize, then * (FLOAT)(2 / N) (no multiply for N = 2)
	DOUBLE FilterRadius;
	if( bHorizontal )
	{
		FilterRadius = (DOUBLE)View.ScreenPositionScaleBias.X * (DOUBLE)View.ProjectionMatrix.M[0][0];
		FilterRadius = FilterRadius * (DOUBLE)S.FilterDistanceScale;
		FilterRadius = FilterRadius * (DOUBLE)GSceneRenderTargets.GetBufferSizeX();
	}
	else
	{
		FilterRadius = (DOUBLE)Abs(View.ScreenPositionScaleBias.Y) * (DOUBLE)View.ProjectionMatrix.M[1][1];
		FilterRadius = FilterRadius * (DOUBLE)S.FilterDistanceScale;
		FilterRadius = FilterRadius * (DOUBLE)GSceneRenderTargets.GetBufferSizeY();
	}
	if( N != 2 )
	{
		const FLOAT SampleScale = 2.0f / (FLOAT)N;	// exe float constants, e.g. 0x11CC8B08 = 0.5f (N 4), 0x11DAFA14 = 0x3EAAAAAB (N 6)
		FilterRadius = FilterRadius * (DOUBLE)SampleScale;
	}
	SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->FilterParametersParameter,
		FVector4(S.EdgeDistanceThreshold,S.EdgeDistanceScale,(FLOAT)FilterRadius,0.0f));

	static FGlobalBoundShaderState BoundShaderState[2];
	SetGlobalBoundShaderState(BoundShaderState[bHorizontal ? 1 : 0],GFilterVertexDeclaration.VertexDeclarationRHI,*VertexShader,*PixelShader,sizeof(FFilterVertex));

	DrawAOQuad(VP);
}

/** exe 0x10EC7140 */
static void RenderAOEdgeFilter(FViewInfo& View,const FAmbientOcclusionViewParams& VP,const FAmbientOcclusionSettings& S,UBOOL bHorizontal)
{
	// the filter size is in full resolution texels, the sample count must be even and is limited to 30
	// PORT3240: retail 0x10EC7180 divides unsigned (FilterSize / the global AO buffer factor), then takes the signed remainder
	const INT HalfResSize = (INT)((UINT)S.FilterSize / GSceneRenderTargets.GetAOBufferFactor());
	INT NumSamples = HalfResSize - (HalfResSize % 2);
	if( NumSamples > 30 )
	{
		NumSamples = 30;
	}
	else if( NumSamples < 2 )
	{
		return;
	}

	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("EdgePreservingFilter"));

	GSceneRenderTargets.BeginRenderingAmbientOcclusion();
	SetAOPassStates();

	// offsets -N/2 .. -1, 1 .. N/2 along the filter axis in texels of the AO buffer
	FVector2D Offsets[30];
	const FLOAT TexelSizeX = 1.0f / (FLOAT)GSceneRenderTargets.GetAOBufferSizeX();
	const FLOAT TexelSizeY = 1.0f / (FLOAT)GSceneRenderTargets.GetAOBufferSizeY();
	for( INT Index = 0; Index < NumSamples; Index++ )
	{
		INT Offset = Index - NumSamples / 2;
		if( Offset >= 0 )
		{
			Offset++;
		}
		Offsets[Index] = bHorizontal ? FVector2D((FLOAT)Offset * TexelSizeX,0.0f) : FVector2D(0.0f,(FLOAT)Offset * TexelSizeY);
	}

	SetAOViewport(VP);

	switch( NumSamples )
	{
#define AO_FILTER_CASE(N) case N: RenderAOEdgeFilterN<N>(View,VP,S,bHorizontal,Offsets); break;
		AO_FILTER_CASE(2) AO_FILTER_CASE(4) AO_FILTER_CASE(6) AO_FILTER_CASE(8) AO_FILTER_CASE(10)
		AO_FILTER_CASE(12) AO_FILTER_CASE(14) AO_FILTER_CASE(16) AO_FILTER_CASE(18) AO_FILTER_CASE(20)
		AO_FILTER_CASE(22) AO_FILTER_CASE(24) AO_FILTER_CASE(26) AO_FILTER_CASE(28) AO_FILTER_CASE(30)
#undef AO_FILTER_CASE
	default:
		appErrorf(TEXT("Invalid number of filter samples: %u"),NumSamples);
		break;
	}

	GSceneRenderTargets.FinishRenderingAmbientOcclusion(GetAOResolveParams(VP));
}

/** exe 0x10ECA950 (the static part): blend the current occlusion into the AO history. */
static void RenderAOHistoryUpdate(FViewInfo& View,const FAmbientOcclusionViewParams& VP,const FAmbientOcclusionSettings& S,UINT DPGIndex)
{
	if( GSceneRenderTargets.GetAOHistoryNeedsClear() )
	{
		// the history targets were just (re)created: start from black (exe: dword_1235E680 = 0,0,0,1)
		GSceneRenderTargets.BeginRenderingAOHistory();
		RHISetViewport(0,0,0.0f,GSceneRenderTargets.GetAOBufferSizeX(),GSceneRenderTargets.GetAOBufferSizeY(),1.0f);
		RHIClear(TRUE,FLinearColor(0.0f,0.0f,0.0f,1.0f),FALSE,0,FALSE,0);
		GSceneRenderTargets.FinishRenderingAOHistory(FResolveParams());
		GSceneRenderTargets.ClearAOHistoryNeedsClear();
	}

	// convergence rates from the frame time (exe 0x10ECA950)
	// PORT3240: retail 0x10ECAA59 clamps with "< 0.0001" (keeps a NaN delta; Max() would replace it)
	const FLOAT DeltaTime = View.Family->DeltaWorldTime < 0.0001f ? 0.0001f : View.Family->DeltaWorldTime;
	FLOAT HistoryRate = 1.0f - 1.0f / (S.HistoryConvergenceTime * (1.0f / DeltaTime));
	HistoryRate = HistoryRate >= 0.0f ? Min(HistoryRate,0.9999f) : 0.0f;
	FLOAT WeightRate = View.Family->DeltaWorldTime / S.HistoryWeightConvergenceTime;
	WeightRate = WeightRate >= 0.0001f ? Min(WeightRate,1.0f) : 0.0001f;
	// PORT3240: retail 0x10ECAAD3 resets both rates when FViewInfo +0x6C8 bit 1 is set, but only the FViewInfo ctors write that bit
	// (cleared at 0x10F92261 / 0x10F94501) and nothing sets it, so retail never resets the history here. bIgnoreOcclusionQueries is not
	// an equivalent: InitViews sets it on every camera cut (0x10F904D6).

	GSceneRenderTargets.BeginRenderingAOHistory();
	SetAOPassStatesRasterDepthBlend();	// PORT3240: retail 0x10ECAB07 / 0x10ECAB4B / 0x10ECAB8F order: rasterizer, depth, blend

	{
		SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("StaticHistoryUpdate"));

		TShaderMapRef<FHistoryUpdateVertexShader> VertexShader(GetGlobalShaderMap());
		TShaderMapRef<FStaticHistoryUpdatePixelShader> PixelShader(GetGlobalShaderMap());
		static FGlobalBoundShaderState BoundShaderState;
		SetGlobalBoundShaderState(BoundShaderState,GFilterVertexDeclaration.VertexDeclarationRHI,*VertexShader,*PixelShader,sizeof(FFilterVertex));
		SetAOViewport(VP);

		VertexShader->SetParameters(GetAOScreenToWorldOffset(View));

		// exe 0x10EC3560
		PixelShader->AOParams.Set(VP,*PixelShader,0);
		const FMatrix OriginDelta(
			FPlane(1.0f,0.0f,0.0f,0.0f),
			FPlane(0.0f,1.0f,0.0f,0.0f),
			FPlane(0.0f,0.0f,1.0f,0.0f),
			FPlane(View.ViewOrigin.X - View.PrevViewOrigin.X,View.ViewOrigin.Y - View.PrevViewOrigin.Y,View.ViewOrigin.Z - View.PrevViewOrigin.Z,1.0f));
		SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->PrevViewProjMatrixParameter,OriginDelta * View.PrevViewRotationProjMatrix);	// PORT3240: retail 0x10EC3645 reads FViewInfo +1760 (rotation-only previous view * projection)
		SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->HistoryConvergenceRatesParameter,FVector2D(HistoryRate,WeightRate));

		DrawAOQuad(VP);
	}

	RenderAODynamicHistoryUpdate(View,VP,DPGIndex);

	GSceneRenderTargets.FinishRenderingAOHistory(GetAOResolveParams(VP));
}

/** exe 0x10EC5880 (AOApply_Normal) / 0x10EC5A30 (AOApply_ReadFromAOHistory): the apply pixel shader parameters. */
template<EAOApplyType ApplyType>
static void SetAOApplyPixelShaderParameters(TAOApplyPixelShader<ApplyType>* PixelShader,const FAmbientOcclusionViewParams& VP,const FAmbientOcclusionSettings& S)
{
	PixelShader->AOParams.Set(VP,PixelShader,0);
	SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->FogInScatteringParameter,FLinearColor(0.0f,0.0f,0.0f,1.0f));
	SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->TargetSizeParameter,FVector2D((FLOAT)GSceneRenderTargets.GetBufferSizeX(),(FLOAT)GSceneRenderTargets.GetBufferSizeY()));
	// PORT3240: retail 0x10EC5935..0x10EC59AD binds GSceneRenderTargets item 13 (+0x258, never created, so a NULL texture) with the nearest / clamp
	// sampler (0x10EC2550) when FogFactorTexture is bound (only AOAndFogApplyMain declares it)
	SetTextureParameter(
		PixelShader->GetPixelShader(),
		PixelShader->FogFactorTextureParameter,
		TStaticSamplerState<SF_Nearest,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI(),
		FTexture2DRHIRef());
	SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShader->OcclusionColorParameter,S.OcclusionColor);
}

/** exe 0x10EC8280: apply the (filtered or historical) occlusion to the scene color. */
static void RenderAOApply(FViewInfo& View,const FAmbientOcclusionViewParams& VP,const FAmbientOcclusionSettings& S,UBOOL bUseHistory)
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("AmbientOcclusionApply"));

	GSceneRenderTargets.BeginRenderingSceneColor(FALSE);

	// exe 0x10EC2A30: dest * alpha + src * (1 - alpha)
	RHISetBlendState(TStaticBlendState<BO_Add,BF_InverseSourceAlpha,BF_SourceAlpha,BO_Add,BF_One,BF_Zero>::GetRHI());
	RHISetRasterizerState(TStaticRasterizerState<FM_Solid,CM_None>::GetRHI());
	RHISetDepthState(TStaticDepthState<FALSE,CF_Always>::GetRHI());
	RHISetColorWriteMask(CW_RED|CW_GREEN|CW_BLUE);
	RHISetViewport(View.RenderTargetX,View.RenderTargetY,0.0f,View.RenderTargetX + View.RenderTargetSizeX,View.RenderTargetY + View.RenderTargetSizeY,1.0f);

	TShaderMapRef<FAmbientOcclusionVertexShader> VertexShader(GetGlobalShaderMap());
	VertexShader->SetParameters(GetAOScreenToView(View));

	// the fog terms of the apply shader are Xbox only: FogInScattering = (0,0,0,1) (exe dword_1235E680), fog texture = the never created target 13
	// PORT3240: retail 0x10EC5880 / 0x10EC5A30 order: AOParams, FogInScattering, TargetSize, FogFactorTexture, OcclusionColor (the port set
	// OcclusionColor first and skipped the fog texture), all before SetGlobalBoundShaderState (0x10EC86F7 / 0x10EC8614; the port set them after).
	if( bUseHistory )
	{
		TShaderMapRef<TAOApplyPixelShader<AOApply_ReadFromAOHistory> > PixelShader(GetGlobalShaderMap());
		SetAOApplyPixelShaderParameters(*PixelShader,VP,S);
		static FGlobalBoundShaderState BoundShaderState;
		SetGlobalBoundShaderState(BoundShaderState,GFilterVertexDeclaration.VertexDeclarationRHI,*VertexShader,*PixelShader,sizeof(FFilterVertex));
	}
	else
	{
		TShaderMapRef<TAOApplyPixelShader<AOApply_Normal> > PixelShader(GetGlobalShaderMap());
		SetAOApplyPixelShaderParameters(*PixelShader,VP,S);
		static FGlobalBoundShaderState BoundShaderState;
		SetGlobalBoundShaderState(BoundShaderState,GFilterVertexDeclaration.VertexDeclarationRHI,*VertexShader,*PixelShader,sizeof(FFilterVertex));
	}

	DrawDenormalizedQuad(
		0.0f,0.0f,(FLOAT)View.RenderTargetSizeX,(FLOAT)View.RenderTargetSizeY,
		(FLOAT)VP.X,(FLOAT)VP.Y,(FLOAT)VP.SizeX,(FLOAT)VP.SizeY,
		View.RenderTargetSizeX,View.RenderTargetSizeY,
		GSceneRenderTargets.GetAOBufferSizeX(),GSceneRenderTargets.GetAOBufferSizeY());

	RHISetColorWriteMask(CW_RED|CW_GREEN|CW_BLUE|CW_ALPHA);
	// PORT3240: retail: dword_123E772C = 1, then 0x10FB1380(bKeepChanges = !(dword_12366308 && dword_1236630C) = FALSE): the change is resolved
	// lazily; the readers sample the scene color render target's own texture while that flag is set (0x10FB41E8 / 0x110ABC34, see the sun scatter pass)
	GSceneRenderTargets.SetSceneColorUnresolved();
	GSceneRenderTargets.FinishRenderingSceneColor(FALSE);
}

UBOOL Port3240_RenderAmbientOcclusion(UINT InDepthPriorityGroup,FViewInfo& View,const FAmbientOcclusionSettings& S)
{
	// exe 0x10ECB0E0 gate: not on the SM2 shader platform and the render thread setting must allow ambient occlusion
	if( GRHIShaderPlatform == SP_PCD3D_SM2 || !GSystemSettings.RenderThreadSettings.bAllowAmbientOcclusion )
	{
		return FALSE;
	}
	check(InDepthPriorityGroup == SDPG_World);

	GSceneRenderTargets.SetAOBufferFactor(S.OcclusionQuality != 0 ? 2 : 1);

	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("AmbientOcclusion"));

	const FAmbientOcclusionViewParams VP = GetAOViewParams(View);
	// exe: HistoryConvergenceTime > 0.01 && dword_12370780 (always 1) && !dword_123DB9C0
	// PORT3240: retail 0x10ECB201: dword_123DB9C0 is GIsTiledScreenshot (also tested by InitViews 0x10F90434), so no history in tiled shots
	extern UBOOL GIsTiledScreenshot;
	const UBOOL bUseHistory = S.HistoryConvergenceTime > 0.01f && !GIsTiledScreenshot;

	// PORT3240: retail 0x10ECB21D..0x10ECB233 stores the downsample's "skipped" result in FViewInfo +0x6D4 bit 0 (bSkipFog, read by RenderFog) and
	// passes it to the apply pass, which would pick the Xbox fog variants; the result is always FALSE (see RenderAODownsampleDepth).
	const UBOOL bDownsampleSkipped = RenderAODownsampleDepth(View,VP,InDepthPriorityGroup);
	View.bSkipFog = bDownsampleSkipped;
	RenderAOOcclusion(View,VP,S);
	RenderAOEdgeFilter(View,VP,S,TRUE);
	RenderAOEdgeFilter(View,VP,S,FALSE);
	if( bUseHistory )
	{
		RenderAOHistoryUpdate(View,VP,S,InDepthPriorityGroup);
	}
	RenderAOApply(View,VP,S,bUseHistory);
	return TRUE;
}
