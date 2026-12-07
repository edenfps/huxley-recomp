/*=============================================================================
	Port3240_PostShaders.h: shader types that the 3240 exe (HuxleyMMOGame.exe) registers and the 2007 Gears tree did not have:
	  * ambient occlusion (exe AmbientOcclusionRendering.cpp, 0x10EBF670..0x10ECB0E0; Webzen shader file AmbientOcclusionShader.usf
	    and AmbientOcclusionMeshShaders.usf)
	  * sun scatter + radial filter (exe 0x10ED2790 / 0x10ED2900; SunScatterPixelShader.usf)

	Every class gives the exe address of its compiled-instance constructor (Bind), Serialize and registration (static constructor).
	The parameter layout and the Serialize order are those of the retail shader cache (RefShaderCache-PC-D3D-SM3.upk), so the
	cached records bind instead of being skipped.
=============================================================================*/

#ifndef __PORT3240_POSTSHADERS_H__
#define __PORT3240_POSTSHADERS_H__

/*-----------------------------------------------------------------------------
	Ambient occlusion
-----------------------------------------------------------------------------*/

/**
 * exe 0x10EBA660 (7 dwords): the view rectangle in AO buffer space. X / Y / SizeX / SizeY are the render target rectangle of the view divided by the AO
 * buffer downsample factor; FSizeX / FSizeY are the view size (float) divided by the factor and truncated.
 */
struct FAmbientOcclusionViewParams
{
	INT Factor;
	INT X;
	INT Y;
	INT SizeX;
	INT SizeY;
	FLOAT FSizeX;
	FLOAT FSizeY;
};

/** exe 0x10EC2FA0 (Set), Bind 0x10EBF4B0 etc.: the parameters every ambient occlusion pixel shader needs to read the occlusion / history textures. */
class FAmbientOcclusionParams
{
public:
	FAmbientOcclusionParams()
		:	ScreenPositionScaleBias(0.f,0.f,0.f,1.f)
	{}

	void Bind(const FShaderParameterMap& ParameterMap)
	{
		AmbientOcclusionTextureParameter.Bind(ParameterMap,TEXT("AmbientOcclusionTexture"),TRUE);
		AOHistoryTextureParameter.Bind(ParameterMap,TEXT("AOHistoryTexture"),TRUE);
		AOScreenPositionScaleBiasParameter.Bind(ParameterMap,TEXT("AOScreenPositionScaleBias"),TRUE);
		ScreenEdgeLimitsParameter.Bind(ParameterMap,TEXT("ScreenEdgeLimits"),TRUE);
	}

	/**
	 * exe 0x10EC2FA0: sets the AO scene constants and binds the AO / AO history textures.
	 * @param ViewParams - the per view AO rectangle (exe 0x10EBA660)
	 * @param Shader - the pixel shader that owns these parameters
	 * @param Mode - 1 = sample the occlusion texture with a linear filter, otherwise nearest (every exe caller passes 0)
	 */
	void Set(const FAmbientOcclusionViewParams& ViewParams,FShader* Shader,INT Mode);

	friend FArchive& operator<<(FArchive& Ar,FAmbientOcclusionParams& P)
	{
		Ar << P.AmbientOcclusionTextureParameter << P.AOHistoryTextureParameter << P.AOScreenPositionScaleBiasParameter << P.ScreenEdgeLimitsParameter;
		return Ar;
	}

	/** exe 0x10EC2FA0: the AOScreenPositionScaleBias value last computed by Set (16 byte aligned vector at the start of the exe struct). */
	FVector4 ScreenPositionScaleBias;
	FShaderResourceParameter AmbientOcclusionTextureParameter;
	FShaderResourceParameter AOHistoryTextureParameter;
	FShaderParameter AOScreenPositionScaleBiasParameter;
	FShaderParameter ScreenEdgeLimitsParameter;
};

/** Sample count / quality of the occlusion pixel shader (exe: NUM_OCCLUSION_SAMPLES 8, AO_QUALITY 0 for the only quality the exe registers). */
class FDefaultQualityAO
{
public:
	enum { NumSamples = 8 };
	enum { Quality = 0 };
};

/** exe 0x10EBA720: DownsampleDepthVertexMain (HalfSceneColorTexelSize). */
class FDownsampleDepthVertexShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FDownsampleDepthVertexShader,Global);
public:
	static UBOOL ShouldCache(EShaderPlatform Platform) { return Platform != SP_PCD3D_SM2; }	// exe 0x10EB98E0
	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment) {}

	FDownsampleDepthVertexShader() {}
	FDownsampleDepthVertexShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
		HalfSceneColorTexelSizeParameter.Bind(Initializer.ParameterMap,TEXT("HalfSceneColorTexelSize"),TRUE);
	}

	/** exe 0x10EBA7A0 */
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << HalfSceneColorTexelSizeParameter;
		return bShaderHasOutdatedParameters;
	}

	void SetParameters(const FVector2D& HalfSceneColorTexelSize)
	{
		SetVertexShaderValue(GetVertexShader(),HalfSceneColorTexelSizeParameter,HalfSceneColorTexelSize);
	}

private:
	FShaderParameter HalfSceneColorTexelSizeParameter;
};

/** exe 0x10EBA820: DownsampleDepthPixelMain (scene depth only). */
class FDownsampleDepthPixelShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FDownsampleDepthPixelShader,Global);
public:
	static UBOOL ShouldCache(EShaderPlatform Platform) { return Platform != SP_PCD3D_SM2; }	// exe 0x10EB98F0
	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment) {}

	FDownsampleDepthPixelShader() {}
	FDownsampleDepthPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
		SceneTextureParameters.Bind(Initializer.ParameterMap);
	}

	/** exe 0x10EBA8A0 */
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << SceneTextureParameters;
		return bShaderHasOutdatedParameters;
	}

	void SetParameters(const FSceneView* View)
	{
		SceneTextureParameters.Set(View,this);
	}

private:
	FSceneTextureShaderParameters SceneTextureParameters;
};

/** exe 0x10EBA920: OcclusionVertexMain (ScreenToView). Shared by the occlusion pass and the apply pass. */
class FAmbientOcclusionVertexShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FAmbientOcclusionVertexShader,Global);
public:
	static UBOOL ShouldCache(EShaderPlatform Platform) { return Platform != SP_PCD3D_SM2; }	// exe 0x10EB9930
	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment) {}

	FAmbientOcclusionVertexShader() {}
	FAmbientOcclusionVertexShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
		ScreenToViewParameter.Bind(Initializer.ParameterMap,TEXT("ScreenToView"),TRUE);
	}

	/** exe 0x10EBA9A0 */
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << ScreenToViewParameter;
		return bShaderHasOutdatedParameters;
	}

	void SetParameters(const FMatrix& ScreenToView)
	{
		SetVertexShaderValue(GetVertexShader(),ScreenToViewParameter,ScreenToView);
	}

private:
	FShaderParameter ScreenToViewParameter;
};

/** exe 0x10EC70D0 (serialized ctor) / 0x10EBF350 (compiled): FilterVertexMain, no parameters; Serialize = FShader::Serialize (0x10EBABC0 thunk). */
class FEdgePreservingFilterVertexShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FEdgePreservingFilterVertexShader,Global);
public:
	static UBOOL ShouldCache(EShaderPlatform Platform) { return Platform != SP_PCD3D_SM2; }	// exe 0x10EB9950
	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment) {}

	FEdgePreservingFilterVertexShader() {}
	FEdgePreservingFilterVertexShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{}
};

/** exe 0x10EBABE0: HistoryUpdateVertexMain (ScreenToWorldOffset). */
class FHistoryUpdateVertexShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FHistoryUpdateVertexShader,Global);
public:
	static UBOOL ShouldCache(EShaderPlatform Platform) { return Platform != SP_PCD3D_SM2; }	// exe 0x10EB9960
	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment) {}

	FHistoryUpdateVertexShader() {}
	FHistoryUpdateVertexShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
		ScreenToWorldOffsetParameter.Bind(Initializer.ParameterMap,TEXT("ScreenToWorldOffset"),TRUE);
	}

	/** exe 0x10EBAC60 */
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << ScreenToWorldOffsetParameter;
		return bShaderHasOutdatedParameters;
	}

	void SetParameters(const FMatrix& ScreenToWorldOffset)
	{
		SetVertexShaderValue(GetVertexShader(),ScreenToWorldOffsetParameter,ScreenToWorldOffset);
	}

private:
	FShaderParameter ScreenToWorldOffsetParameter;
};

/** exe 0x10EBF4B0: StaticHistoryUpdatePixelMain. */
class FStaticHistoryUpdatePixelShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FStaticHistoryUpdatePixelShader,Global);
public:
	static UBOOL ShouldCache(EShaderPlatform Platform) { return Platform != SP_PCD3D_SM2; }	// exe 0x10EB9980
	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment) {}

	FStaticHistoryUpdatePixelShader() {}
	FStaticHistoryUpdatePixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
		AOParams.Bind(Initializer.ParameterMap);
		PrevViewProjMatrixParameter.Bind(Initializer.ParameterMap,TEXT("PrevViewProjMatrix"),TRUE);
		HistoryConvergenceRatesParameter.Bind(Initializer.ParameterMap,TEXT("HistoryConvergenceRates"),TRUE);
	}

	/** exe 0x10EBF5C0 */
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << AOParams << PrevViewProjMatrixParameter << HistoryConvergenceRatesParameter;
		return bShaderHasOutdatedParameters;
	}

	FAmbientOcclusionParams AOParams;
	FShaderParameter PrevViewProjMatrixParameter;
	FShaderParameter HistoryConvergenceRatesParameter;
};

/**
 * exe 0x10EBB890 (TRUE) / 0x10EBBB50 (FALSE): OcclusionPixelMain. The template flag selects ARBITRARY_PROJECTION (exe modify
 * environment 0x10EC8850 / 0x10EC89B0).
 */
template<class QualityPolicy,UBOOL bArbitraryProjection>
class TAmbientOcclusionPixelShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(TAmbientOcclusionPixelShader,Global);
public:
	static UBOOL ShouldCache(EShaderPlatform Platform) { return Platform != SP_PCD3D_SM2; }	// exe 0x10EB9BB0 / 0x10EB9BC0

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		OutEnvironment.Definitions.Set(TEXT("NUM_OCCLUSION_SAMPLES"),*FString::Printf(TEXT("%u"),(UINT)QualityPolicy::NumSamples));
		OutEnvironment.Definitions.Set(TEXT("AO_QUALITY"),*FString::Printf(TEXT("%u"),(UINT)QualityPolicy::Quality));
		OutEnvironment.Definitions.Set(TEXT("ARBITRARY_PROJECTION"),bArbitraryProjection ? TEXT("1") : TEXT("0"));
	}

	TAmbientOcclusionPixelShader() {}
	TAmbientOcclusionPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
		OcclusionSampleOffsetsParameter.Bind(Initializer.ParameterMap,TEXT("OcclusionSampleOffsets"),TRUE);
		RandomNormalTextureParameter.Bind(Initializer.ParameterMap,TEXT("RandomNormalTexture"),TRUE);
		ProjectionScaleParameter.Bind(Initializer.ParameterMap,TEXT("ProjectionScale"),TRUE);
		ProjectionMatrixParameter.Bind(Initializer.ParameterMap,TEXT("ProjectionMatrix"),TRUE);
		NoiseScaleParameter.Bind(Initializer.ParameterMap,TEXT("NoiseScale"),TRUE);
		AOParams.Bind(Initializer.ParameterMap);
		OcclusionCalcParametersParameter.Bind(Initializer.ParameterMap,TEXT("OcclusionCalcParameters"),TRUE);
		HaloDistanceScaleParameter.Bind(Initializer.ParameterMap,TEXT("HaloDistanceScale"),TRUE);
		OcclusionRemapParametersParameter.Bind(Initializer.ParameterMap,TEXT("OcclusionRemapParameters"),TRUE);
		OcclusionFadeoutParametersParameter.Bind(Initializer.ParameterMap,TEXT("OcclusionFadeoutParameters"),TRUE);
		MaxRadiusTransformParameter.Bind(Initializer.ParameterMap,TEXT("MaxRadiusTransform"),TRUE);
	}

	/** exe 0x10EBBA80 */
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << OcclusionSampleOffsetsParameter << RandomNormalTextureParameter << ProjectionScaleParameter << ProjectionMatrixParameter << NoiseScaleParameter;
		Ar << AOParams;
		Ar << OcclusionCalcParametersParameter << HaloDistanceScaleParameter << OcclusionRemapParametersParameter << OcclusionFadeoutParametersParameter << MaxRadiusTransformParameter;
		return bShaderHasOutdatedParameters;
	}

	FShaderParameter OcclusionSampleOffsetsParameter;
	FShaderResourceParameter RandomNormalTextureParameter;
	FShaderParameter ProjectionScaleParameter;
	FShaderParameter ProjectionMatrixParameter;
	FShaderParameter NoiseScaleParameter;
	FAmbientOcclusionParams AOParams;
	FShaderParameter OcclusionCalcParametersParameter;
	FShaderParameter HaloDistanceScaleParameter;
	FShaderParameter OcclusionRemapParametersParameter;
	FShaderParameter OcclusionFadeoutParametersParameter;
	FShaderParameter MaxRadiusTransformParameter;
};

/** exe 0x10EBBE10 (<2> .. <30>): FilterPixelMain; NumSamples = NUM_FILTER_SAMPLES (exe modify environment 0x10EC8B10). */
template<UINT NumSamples>
class TEdgePreservingFilterPixelShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(TEdgePreservingFilterPixelShader,Global);
public:
	static UBOOL ShouldCache(EShaderPlatform Platform) { return Platform != SP_PCD3D_SM2; }	// exe 0x10EB9C30

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		OutEnvironment.Definitions.Set(TEXT("NUM_FILTER_SAMPLES"),*FString::Printf(TEXT("%u"),NumSamples));
	}

	TEdgePreservingFilterPixelShader() {}
	TEdgePreservingFilterPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
		AOParams.Bind(Initializer.ParameterMap);
		FilterSampleOffsetsParameter.Bind(Initializer.ParameterMap,TEXT("FilterSampleOffsets"),TRUE);
		FilterParametersParameter.Bind(Initializer.ParameterMap,TEXT("FilterParameters"),TRUE);
	}

	/** exe 0x10EBBF20 */
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << AOParams << FilterSampleOffsetsParameter << FilterParametersParameter;
		return bShaderHasOutdatedParameters;
	}

	FAmbientOcclusionParams AOParams;
	FShaderParameter FilterSampleOffsetsParameter;
	FShaderParameter FilterParametersParameter;
};

/** The three mask / history pixel shaders (exe template argument names AO_OcclusionMask, AO_HistoryMask, AO_HistoryUpdate). */
enum EAOMaskType
{
	AO_OcclusionMask,
	AO_HistoryMask,
	AO_HistoryUpdate,
};

/** exe 0x10EBD5A0 / 0x10EBD700 / 0x10EBD860: OcclusionMaskPixelMain / HistoryMaskPixelMain / DynamicHistoryUpdatePixelMain. */
template<EAOMaskType MaskType>
class TAOMaskPixelShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(TAOMaskPixelShader,Global);
public:
	static UBOOL ShouldCache(EShaderPlatform Platform) { return Platform != SP_PCD3D_SM2; }	// exe 0x10EB9F30 / 40 / 50
	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment) {}

	TAOMaskPixelShader() {}
	TAOMaskPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
		AOParams.Bind(Initializer.ParameterMap);
		HistoryConvergenceRatesParameter.Bind(Initializer.ParameterMap,TEXT("HistoryConvergenceRates"),TRUE);
	}

	/** exe 0x10EBD690 */
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << AOParams << HistoryConvergenceRatesParameter;
		return bShaderHasOutdatedParameters;
	}

	FAmbientOcclusionParams AOParams;
	FShaderParameter HistoryConvergenceRatesParameter;
};

/** Variants of the final apply pass (exe template argument names). */
enum EAOApplyType
{
	AOApply_Normal,
	AOApply_ReadFromAOHistory,
	AOApply_ApplyFog,
	AOApply_ApplyFogReadFromHistory,
};

/** exe 0x10EBD9C0 (...): AOApplyMain / AOAndFogApplyMain (the fog variants are Xbox only, ShouldCache == (Platform == SP_XBOXD3D)). */
template<EAOApplyType ApplyType>
class TAOApplyPixelShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(TAOApplyPixelShader,Global);
public:
	static UBOOL ShouldCache(EShaderPlatform Platform)
	{
		// exe 0x10EB9FA0 / 0x10EB9FB0 (Platform != SM2), 0x10EB9FC0 / 0x10EB9FF0 (Platform == XBOX)
		return (ApplyType == AOApply_Normal || ApplyType == AOApply_ReadFromAOHistory) ? Platform != SP_PCD3D_SM2 : Platform == SP_XBOXD3D;
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		// exe 0x10EC99F0, 0x10EC9A60, 0x10EC9AD0, 0x10EC9B40
		OutEnvironment.Definitions.Set(TEXT("APPLY_FROM_AOHISTORY"),(ApplyType == AOApply_ReadFromAOHistory || ApplyType == AOApply_ApplyFogReadFromHistory) ? TEXT("1") : TEXT("0"));
	}

	TAOApplyPixelShader() {}
	TAOApplyPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
		AOParams.Bind(Initializer.ParameterMap);
		FogFactorTextureParameter.Bind(Initializer.ParameterMap,TEXT("FogFactorTexture"),TRUE);
		FogInScatteringParameter.Bind(Initializer.ParameterMap,TEXT("FogInScattering"),TRUE);
		TargetSizeParameter.Bind(Initializer.ParameterMap,TEXT("TargetSize"),TRUE);
		OcclusionColorParameter.Bind(Initializer.ParameterMap,TEXT("OcclusionColor"),TRUE);
	}

	/** exe 0x10EBDB10: AOParams, OcclusionColor, FogInScattering, TargetSize, FogFactorTexture */
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << AOParams << OcclusionColorParameter << FogInScatteringParameter << TargetSizeParameter << FogFactorTextureParameter;
		return bShaderHasOutdatedParameters;
	}

	FAmbientOcclusionParams AOParams;
	FShaderParameter OcclusionColorParameter;
	FShaderParameter FogInScatteringParameter;
	FShaderParameter TargetSizeParameter;
	FShaderResourceParameter FogFactorTextureParameter;
};

/**
 * exe 0x10EBD3A0 (<1>, MeshHistoryUpdateVertexMain, never cached: ShouldCache 0x10EBB450 returns FALSE) and 0x10EBD4A0 (<0>,
 * MeshAOMaskVertexMain; ShouldCache 0x10EBB5F0 = Material->IsSpecialEngineMaterial() && Platform != SM2). Both bind
 * PrevViewProjectionMatrix and PreviousLocalToWorld (Serialize 0x10EBD460 / 0x10EBD560).
 */
template<UINT bHistoryUpdate>
class TAOMeshVertexShader : public FShader
{
	DECLARE_SHADER_TYPE(TAOMeshVertexShader,MeshMaterial);
public:
	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		if( bHistoryUpdate )
		{
			return FALSE;
		}
		return Material->IsSpecialEngineMaterial() && Platform != SP_PCD3D_SM2;
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment) {}

	TAOMeshVertexShader() {}
	TAOMeshVertexShader(const FMeshMaterialShaderType::CompiledShaderInitializerType& Initializer)
		:	FShader(Initializer)
		,	VertexFactoryParameters(Initializer.VertexFactoryType,Initializer.ParameterMap)
	{
		PrevViewProjectionMatrixParameter.Bind(Initializer.ParameterMap,TEXT("PrevViewProjectionMatrix"),TRUE);
		PreviousLocalToWorldParameter.Bind(Initializer.ParameterMap,TEXT("PreviousLocalToWorld"),TRUE);
	}

	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		bShaderHasOutdatedParameters |= VertexFactoryParameters.Serialize(Ar);
		Ar << PrevViewProjectionMatrixParameter << PreviousLocalToWorldParameter;
		return bShaderHasOutdatedParameters;
	}

	/**
	 * exe 0x10EBB610: the vertex factory constants, then PrevViewProjectionMatrix = translation(-PreViewTranslation) * PrevViewProjMatrix (FSceneView +0x200 / +0xC0).
	 * Only the history update variant (never cached, see ShouldCache) declares that constant; for MeshAOMaskVertexMain the set is a no-op (unbound).
	 */
	void SetParameters(const FVertexFactory* VertexFactory,const FMaterialRenderProxy* MaterialRenderProxy,const FSceneView* View)
	{
		VertexFactoryParameters.Set(this,VertexFactory,View);
		// PORT3240: retail 0x10EBB64D..0x10EBB70C sets PrevViewProjectionMatrix (the port skipped it)
		const FMatrix PreTranslation(
			FPlane(1.0f,0.0f,0.0f,0.0f),
			FPlane(0.0f,1.0f,0.0f,0.0f),
			FPlane(0.0f,0.0f,1.0f,0.0f),
			FPlane(-View->PreViewTranslation.X,-View->PreViewTranslation.Y,-View->PreViewTranslation.Z,1.0f));
		SetVertexShaderValue(GetVertexShader(),PrevViewProjectionMatrixParameter,PreTranslation * View->PrevViewProjMatrix);
	}

	/**
	 * exe 0x10EBB720: local to world / world to local of the mesh, then PreviousLocalToWorld = LocalToWorld with the view's PreViewTranslation added to its
	 * translation (only declared by the history update variant).
	 */
	void SetLocalTransforms(const FSceneView* View,const FMatrix& LocalToWorld,const FMatrix& WorldToLocal)
	{
		VertexFactoryParameters.SetLocalTransforms(this,LocalToWorld,WorldToLocal);
		// PORT3240: retail 0x10EBB75B..0x10EBB764 (0x10EBA310) adds FSceneView::PreViewTranslation (+0x200) to the translation row
		FMatrix PreviousLocalToWorld = LocalToWorld;
		PreviousLocalToWorld.M[3][0] = PreviousLocalToWorld.M[3][0] + View->PreViewTranslation.X;
		PreviousLocalToWorld.M[3][1] = View->PreViewTranslation.Y + PreviousLocalToWorld.M[3][1];
		PreviousLocalToWorld.M[3][2] = View->PreViewTranslation.Z + PreviousLocalToWorld.M[3][2];
		SetVertexShaderValue(GetVertexShader(),PreviousLocalToWorldParameter,PreviousLocalToWorld);
	}

	FVertexFactoryParameterRef VertexFactoryParameters;
	FShaderParameter PrevViewProjectionMatrixParameter;
	FShaderParameter PreviousLocalToWorldParameter;
};

/*-----------------------------------------------------------------------------
	Sun scatter
-----------------------------------------------------------------------------*/

/** exe 0x10ED2790 (compiled ctor), 0x10ED2880 (Serialize): SunScatterPixelShader.usf Main. */
class FSunScatterPixelShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FSunScatterPixelShader,Global);
public:
	static UBOOL ShouldCache(EShaderPlatform Platform) { return Platform != SP_PCD3D_SM2; }	// exe 0x10ED1FC0
	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment) {}

	FSunScatterPixelShader() {}
	FSunScatterPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
		SceneTextureParameters.Bind(Initializer.ParameterMap);
		ScatterColorParameter.Bind(Initializer.ParameterMap,TEXT("ScatterColor"),TRUE);
		ScreenLightPosParameter.Bind(Initializer.ParameterMap,TEXT("ScreenLightPos"),TRUE);
		MaxOcclusionDepthParameter.Bind(Initializer.ParameterMap,TEXT("MaxOcclusionDepth"),TRUE);
		DensityParameter.Bind(Initializer.ParameterMap,TEXT("Density"),TRUE);
		LightDistScaleParameter.Bind(Initializer.ParameterMap,TEXT("LightDistScale"),TRUE);
	}

	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << SceneTextureParameters << ScatterColorParameter << ScreenLightPosParameter << MaxOcclusionDepthParameter << DensityParameter << LightDistScaleParameter;
		return bShaderHasOutdatedParameters;
	}

	FSceneTextureShaderParameters SceneTextureParameters;
	FShaderParameter ScatterColorParameter;
	FShaderParameter ScreenLightPosParameter;
	FShaderParameter MaxOcclusionDepthParameter;
	FShaderParameter DensityParameter;
	FShaderParameter LightDistScaleParameter;
};

/** exe 0x10ED2900 (compiled ctor), 0x10ED29F0 (Serialize): SunScatterPixelShader.usf RadialFilterMain. */
class FRadialFilterPixelShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FRadialFilterPixelShader,Global);
public:
	static UBOOL ShouldCache(EShaderPlatform Platform) { return Platform != SP_PCD3D_SM2; }	// exe 0x10ED1FE0
	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment) {}

	FRadialFilterPixelShader() {}
	FRadialFilterPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
		SceneTextureParameters.Bind(Initializer.ParameterMap);
		ScreenSizeParameter.Bind(Initializer.ParameterMap,TEXT("ScreenSize"),TRUE);
		ScreenLightPosParameter.Bind(Initializer.ParameterMap,TEXT("ScreenLightPos"),TRUE);
		ScatterTextureParameter.Bind(Initializer.ParameterMap,TEXT("ScatterTexture"),TRUE);
		MaxOcclusionDepthParameter.Bind(Initializer.ParameterMap,TEXT("MaxOcclusionDepth"),TRUE);
	}

	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << SceneTextureParameters << ScreenSizeParameter << ScreenLightPosParameter << ScatterTextureParameter << MaxOcclusionDepthParameter;
		return bShaderHasOutdatedParameters;
	}

	FSceneTextureShaderParameters SceneTextureParameters;
	FShaderParameter ScreenSizeParameter;
	FShaderParameter ScreenLightPosParameter;
	FShaderResourceParameter ScatterTextureParameter;
	/** exe: two further parameter slots (+120, +124) that are zero initialised, never bound and not serialized (layout only). */
	FShaderParameter UnusedParameter0;
	FShaderParameter UnusedParameter1;
	FShaderParameter MaxOcclusionDepthParameter;
};

#endif
