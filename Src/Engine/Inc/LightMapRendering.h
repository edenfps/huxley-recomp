/*=============================================================================
	LightMapRendering.h: Light map rendering definitions.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#ifndef __LIGHTMAPRENDERING_H__
#define __LIGHTMAPRENDERING_H__

/**
 */
class FNullLightMapShaderComponent
{
public:
	void Bind(const FShaderParameterMap& ParameterMap)
	{}
	void Serialize(FArchive& Ar)
	{}
};

/**
 * PORT3240: FShader::ShouldInitResources of the base pass shaders (retail slot 10 overrides of the TBasePassVertexShader / TBasePassPixelShader
 * vtables 0x11EDA3B0 .. 0x11EDA968 and 0x11EDAB24 .. 0x11EDAD34). Always TRUE in the editor; the game only initializes the RHI shader eagerly
 * when the light-map policy and the vertex factory (GPU skin or not) can use it, the others are initialized on first use.
 */
namespace BasePassInitResources
{
	/** retail 0x11013E60 (NoLightMap vertex shaders, NoLightMap pixel shader with sky light 0x1101E630): material not used with static lighting, or translucent. */
	FORCEINLINE UBOOL NoLightMapMaterial(const FMaterial* Material)
	{
		return GIsEditor || !Material->IsUsedWithStaticLighting() || Material->GetBlendMode() == BLEND_Translucent;
	}
	/** retail 0x1101E5B0 (NoLightMap pixel shader without sky light): translucent materials only. */
	FORCEINLINE UBOOL NoLightMapMaterialNoSky(const FMaterial* Material)
	{
		return GIsEditor || Material->GetBlendMode() == BLEND_Translucent;
	}
	/** retail 0x11016190 (light-mapped vertex shaders, pixel shaders with sky light): everything that is not GPU skinned. */
	FORCEINLINE UBOOL NotSkinned(const FVertexFactoryType* VertexFactoryType)
	{
		return GIsEditor || !IsGPUSkinVertexFactoryType(VertexFactoryType);
	}
	/** retail 0x1101E900 (light-mapped pixel shaders without sky light): translucent materials that are not GPU skinned. */
	FORCEINLINE UBOOL NotSkinnedTranslucent(const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		return GIsEditor || (Material->GetBlendMode() == BLEND_Translucent && !IsGPUSkinVertexFactoryType(VertexFactoryType));
	}
	/** retail 0x11018690 (omni light vertex shaders, pixel shaders with sky light): GPU skinned only. */
	FORCEINLINE UBOOL Skinned(const FVertexFactoryType* VertexFactoryType)
	{
		return GIsEditor || IsGPUSkinVertexFactoryType(VertexFactoryType);
	}
	/** retail 0x1101F640 (omni light pixel shader without sky light): translucent materials that are GPU skinned. */
	FORCEINLINE UBOOL SkinnedTranslucent(const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		return GIsEditor || (Material->GetBlendMode() == BLEND_Translucent && IsGPUSkinVertexFactoryType(VertexFactoryType));
	}
}

/**
 * A policy for shaders without a light-map.
 */
class FNoLightMapPolicy
{
public:

	/** PORT3240: FShader::ShouldInitResources of TBasePassVertexShader<FNoLightMapPolicy,*> (retail 0x11013E60, 0x11015AB0, 0x11015C60, 0x11015E10, 0x11015FC0). */
	static UBOOL ShouldInitVertexShaderResources(const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		return BasePassInitResources::NoLightMapMaterial(Material);
	}
	/** PORT3240: FShader::ShouldInitResources of TBasePassPixelShader<FNoLightMapPolicy,bEnableSkyLight> (retail 0x1101E5B0 without, 0x1101E630 with sky light). */
	static UBOOL ShouldInitPixelShaderResources(const FMaterial* Material,const FVertexFactoryType* VertexFactoryType,UBOOL bEnableSkyLight)
	{
		return bEnableSkyLight ? BasePassInitResources::NoLightMapMaterial(Material) : BasePassInitResources::NoLightMapMaterialNoSky(Material);
	}

	typedef FNullLightMapShaderComponent VertexParametersType;
	typedef FNullLightMapShaderComponent PixelParametersType;
	typedef FMeshDrawingPolicy::ElementDataType ElementDataType;

	// Translucent lit materials without a light-map should be drawn unlit.
	static const UBOOL bDrawLitTranslucencyUnlit = TRUE;

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType,UBOOL bEnableSkyLight=FALSE)
	{
		return TRUE;
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		OutEnvironment.Definitions.Set(TEXT("NUM_LIGHTMAP_COEFFICIENTS"),*FString::Printf(TEXT("%u"),NUM_DIRECTIONAL_LIGHTMAP_COEF));
	}

	void Set(
		const VertexParametersType* VertexShaderParameters,
		const PixelParametersType* PixelShaderParameters,
		FShader* PixelShader,
		const FVertexFactory* VertexFactory,
		const FMaterialRenderProxy* MaterialRenderProxy,
		const FSceneView* View
		) const
	{
		check(VertexFactory);
		VertexFactory->Set();
	}

	/**
	* Get the decl and stream strides for this policy type and vertexfactory
	* @param VertexDeclaration - output decl
	* @param StreamStrides - output array of vertex stream strides
	* @param VertexFactory - factory to be used by this policy
	*/
	void GetVertexDeclarationInfo(FVertexDeclarationRHIParamRef &VertexDeclaration, DWORD *StreamStrides, const FVertexFactory* VertexFactory)
	{
		check(VertexFactory);
		VertexFactory->GetStreamStrides(StreamStrides);
		VertexDeclaration = VertexFactory->GetDeclaration();
	}

	void SetMesh(
		const VertexParametersType* VertexShaderParameters,
		const PixelParametersType* PixelShaderParameters,
		FShader* VertexShader,
		FShader* PixelShader,
		const FVertexFactory* VertexFactory,
		const FMaterialRenderProxy* MaterialRenderProxy,
		const ElementDataType& ElementData
		) const
	{}

	friend UBOOL operator==(const FNoLightMapPolicy A,const FNoLightMapPolicy B)
	{
		return TRUE;
	}

	friend INT Compare(const FNoLightMapPolicy&,const FNoLightMapPolicy&)
	{
		return 0;
	}

};

/**
 * PORT3240: Webzen's single pass dynamic light environment ("SinglePassDLE"): meshes without a light-map that are lit by a light
 * environment get one merged omni light (SkyLightComponent OmniLightColor / OmniLightDirection) in the base pass instead of
 * separate lighting passes. The shaders are the normal base pass shaders compiled with OMNI_LIGHT=1; the policy binds the light
 * direction in the vertex shader and the light color in the pixel shader.
 * Registered by exe 0x11C73460 .. 0x11C736A0 (TBasePassVertexShaderFOmniLightPolicy*, TBasePassPixelShaderFOmniLightPolicy*), compiled
 * constructors 0x11018560 / 0x11018CD0 (vertex: LightDirection) and 0x1101D1A0 (pixel: LightColor), modify environment 0x11021420.
 * Draw side (ported): ProcessBasePassMesh (exe 0x11025960) selects this policy for LMIT_None, lit meshes whose primitive has a non-zero
 * FPrimitiveSceneInfo::OmniLightDirection; the element data is the primitive scene info and SetMesh (exe 0x10F8D480) sets LightDirection
 * (vertex shader, float4(PSI->OmniLightDirection,0), exe 0x10F8A3E0) and LightColor (pixel shader, PSI->OmniLightColor, exe 0x10EBED70)
 * per mesh. The drawing policy construction (0x11020910) is the stock TBasePassDrawingPolicy constructor with this policy.
 */
class FOmniLightPolicy
{
public:

	/** PORT3240: FShader::ShouldInitResources of TBasePassVertexShader<FOmniLightPolicy,*> (retail 0x11018690, 0x11018870, 0x11018A50, 0x11018C30, 0x11018E10). */
	static UBOOL ShouldInitVertexShaderResources(const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		return BasePassInitResources::Skinned(VertexFactoryType);
	}
	/** PORT3240: FShader::ShouldInitResources of TBasePassPixelShader<FOmniLightPolicy,bEnableSkyLight> (retail 0x1101F640 without, 0x1101F6C0 with sky light). */
	static UBOOL ShouldInitPixelShaderResources(const FMaterial* Material,const FVertexFactoryType* VertexFactoryType,UBOOL bEnableSkyLight)
	{
		return bEnableSkyLight ? BasePassInitResources::Skinned(VertexFactoryType) : BasePassInitResources::SkinnedTranslucent(Material,VertexFactoryType);
	}

	class VertexParametersType
	{
	public:
		void Bind(const FShaderParameterMap& ParameterMap)
		{
			LightDirectionParameter.Bind(ParameterMap,TEXT("LightDirection"),TRUE);
		}
		void Serialize(FArchive& Ar)
		{
			Ar << LightDirectionParameter;
		}
		FShaderParameter LightDirectionParameter;
	};

	class PixelParametersType
	{
	public:
		void Bind(const FShaderParameterMap& ParameterMap)
		{
			LightColorParameter.Bind(ParameterMap,TEXT("LightColor"),TRUE);
		}
		void Serialize(FArchive& Ar)
		{
			Ar << LightColorParameter;
		}
		FShaderParameter LightColorParameter;
	};

	/** The element data is the primitive scene info which carries the omni light (exe 0x10F8D480: ElementData -> +168 direction, +180 colour). */
	typedef const FPrimitiveSceneInfo* ElementDataType;

	static const UBOOL bDrawLitTranslucencyUnlit = FALSE;

	/** exe 0x11011F20 / 0x11013CC0: lit materials that are not translucent or additive. */
	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType,UBOOL bEnableSkyLight=FALSE)
	{
		const EBlendMode BlendMode = Material->GetBlendMode();
		return Material->GetLightingModel() != MLM_Unlit
			&& BlendMode != BLEND_Translucent
			&& BlendMode != BLEND_Additive;
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		OutEnvironment.Definitions.Set(TEXT("NUM_LIGHTMAP_COEFFICIENTS"),*FString::Printf(TEXT("%u"),NUM_DIRECTIONAL_LIGHTMAP_COEF));
		OutEnvironment.Definitions.Set(TEXT("OMNI_LIGHT"),TEXT("1"));
	}

	void Set(
		const VertexParametersType* VertexShaderParameters,
		const PixelParametersType* PixelShaderParameters,
		FShader* PixelShader,
		const FVertexFactory* VertexFactory,
		const FMaterialRenderProxy* MaterialRenderProxy,
		const FSceneView* View
		) const
	{
		check(VertexFactory);
		VertexFactory->Set();
	}

	void GetVertexDeclarationInfo(FVertexDeclarationRHIParamRef &VertexDeclaration, DWORD *StreamStrides, const FVertexFactory* VertexFactory)
	{
		check(VertexFactory);
		VertexFactory->GetStreamStrides(StreamStrides);
		VertexDeclaration = VertexFactory->GetDeclaration();
	}

	/** Defined in BasePassRendering.cpp (needs FPrimitiveSceneInfo): sets the per mesh omni light parameters. */
	void SetMesh(
		const VertexParametersType* VertexShaderParameters,
		const PixelParametersType* PixelShaderParameters,
		FShader* VertexShader,
		FShader* PixelShader,
		const FVertexFactory* VertexFactory,
		const FMaterialRenderProxy* MaterialRenderProxy,
		const ElementDataType& ElementData
		) const;

	friend UBOOL operator==(const FOmniLightPolicy A,const FOmniLightPolicy B)
	{
		return TRUE;
	}

	friend INT Compare(const FOmniLightPolicy&,const FOmniLightPolicy&)
	{
		return 0;
	}
};

/**
 * Base policy for shaders with vertex lightmaps.
 */
class FVertexLightMapPolicy
{
public:

	/** PORT3240: FShader::ShouldInitResources of TBasePassVertexShader<light-map policies deriving from this,*> (retail 0x11016190 .. 0x11017B90 (light map scale, vertex light-map policies)). */
	static UBOOL ShouldInitVertexShaderResources(const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		return BasePassInitResources::NotSkinned(VertexFactoryType);
	}
	/** PORT3240: FShader::ShouldInitResources of TBasePassPixelShader<light-map policies deriving from this,bEnableSkyLight> (retail 0x1101E980 / 0x1101E900, 0x1101ECD0 / 0x1101EC50 (vertex light-map policies), sky light first). */
	static UBOOL ShouldInitPixelShaderResources(const FMaterial* Material,const FVertexFactoryType* VertexFactoryType,UBOOL bEnableSkyLight)
	{
		return bEnableSkyLight ? BasePassInitResources::NotSkinned(VertexFactoryType) : BasePassInitResources::NotSkinnedTranslucent(Material,VertexFactoryType);
	}

	typedef FLightMapInteraction ElementDataType;

	static const UBOOL bDrawLitTranslucencyUnlit = FALSE;

	class VertexParametersType
	{
	public:
		void Bind(const FShaderParameterMap& ParameterMap)
		{
			LightMapScaleParameter.Bind(ParameterMap,TEXT("LightMapScale"));
		}
		void SetLightMapScale(FShader* VertexShader,const FLightMapInteraction& LightMap) const
		{
			SetVertexShaderValues(VertexShader->GetVertexShader(),LightMapScaleParameter,LightMap.GetScaleArray(),LightMap.GetNumLightmapCoefficients());
		}
		void Serialize(FArchive& Ar)
		{
			Ar << LightMapScaleParameter;
		}
	private:
		FShaderParameter LightMapScaleParameter;
	};

	typedef FNullLightMapShaderComponent PixelParametersType;

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		return Material->GetLightingModel() != MLM_Unlit
			&& VertexFactoryType->SupportsStaticLighting()
			&& (Material->IsUsedWithStaticLighting() || Material->IsSpecialEngineMaterial())
			//terrain never uses vertex lightmaps
			&& !Material->IsTerrainMaterial();
	}

	void Set(
		const VertexParametersType* VertexShaderParameters,
		const PixelParametersType* PixelShaderParameters,
		FShader* PixelShader,
		const FVertexFactory* VertexFactory,
		const FMaterialRenderProxy* MaterialRenderProxy,
		const FSceneView* View
		) const
	{}
};

/**
 * Policy for directional vertex lightmaps, where lighting is stored along each of the lightmap bases.
 */
class FDirectionalVertexLightMapPolicy : public FVertexLightMapPolicy
{
public:

	/**
	* Get the decl and stream strides for this policy type and vertexfactory
	* @param VertexDeclaration - output decl
	* @param StreamStrides - output array of vertex stream strides
	* @param VertexFactory - factory to be used by this policy
	*/
	void GetVertexDeclarationInfo(FVertexDeclarationRHIParamRef &VertexDeclaration, DWORD *StreamStrides, const FVertexFactory* VertexFactory)
	{
		check(VertexFactory);
		VertexFactory->GetVertexLightMapStreamStrides(StreamStrides,TRUE);
		VertexDeclaration = VertexFactory->GetVertexLightMapDeclaration(TRUE);
	}

	void SetMesh(
		const VertexParametersType* VertexShaderParameters,
		const PixelParametersType* PixelShaderParameters,
		FShader* VertexShader,
		FShader* PixelShader,
		const FVertexFactory* VertexFactory,
		const FMaterialRenderProxy* MaterialRenderProxy,
		const FLightMapInteraction& LightMapInteraction
		) const
	{
		check(VertexFactory);
		VertexFactory->SetVertexLightMap(LightMapInteraction.GetVertexBuffer(),TRUE);
		VertexShaderParameters->SetLightMapScale(VertexShader,LightMapInteraction);
	}

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType,UBOOL bEnableSkyLight=FALSE)
	{
		// PORT3240: retail has no RequiresSimpleStaticLighting test here (FMaterial has no such virtual in this build).
		return FVertexLightMapPolicy::ShouldCache(Platform, Material, VertexFactoryType);
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		OutEnvironment.Definitions.Set(TEXT("VERTEX_LIGHTMAP"),TEXT("1"));
		OutEnvironment.Definitions.Set(TEXT("NUM_LIGHTMAP_COEFFICIENTS"),*FString::Printf(TEXT("%u"),NUM_DIRECTIONAL_LIGHTMAP_COEF));
	}

	friend UBOOL operator==(const FDirectionalVertexLightMapPolicy A,const FDirectionalVertexLightMapPolicy B)
	{
		return TRUE;
	}

	friend INT Compare(const FDirectionalVertexLightMapPolicy&,const FDirectionalVertexLightMapPolicy&)
	{
		return 0;
	}
};

/**
 * Policy for simple vertex lightmaps, where lighting is only stored along the surface normal.
 */
class FSimpleVertexLightMapPolicy : public FVertexLightMapPolicy
{
public:

	/**
	* Get the decl and stream strides for this policy type and vertexfactory
	* @param VertexDeclaration - output decl
	* @param StreamStrides - output array of vertex stream strides
	* @param VertexFactory - factory to be used by this policy
	*/
	void GetVertexDeclarationInfo(FVertexDeclarationRHIParamRef &VertexDeclaration, DWORD *StreamStrides, const FVertexFactory* VertexFactory)
	{
		check(VertexFactory);
		VertexFactory->GetVertexLightMapStreamStrides(StreamStrides,FALSE);
		VertexDeclaration = VertexFactory->GetVertexLightMapDeclaration(FALSE);
	}

	void SetMesh(
		const VertexParametersType* VertexShaderParameters,
		const PixelParametersType* PixelShaderParameters,
		FShader* VertexShader,
		FShader* PixelShader,
		const FVertexFactory* VertexFactory,
		const FMaterialRenderProxy* MaterialRenderProxy,
		const FLightMapInteraction& LightMapInteraction
		) const
	{
		check(VertexFactory);
		VertexFactory->SetVertexLightMap(LightMapInteraction.GetVertexBuffer(),FALSE);
		VertexShaderParameters->SetLightMapScale(VertexShader,LightMapInteraction);
	}

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType,UBOOL bEnableSkyLight=FALSE)
	{
		return FVertexLightMapPolicy::ShouldCache(Platform, Material, VertexFactoryType)
			//only compile for PC
			&& (Platform == SP_PCD3D_SM4 || Platform == SP_PCD3D_SM3 || Platform == SP_PCD3D_SM2)
			//don't compile skylight versions
			&& !bEnableSkyLight;
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		OutEnvironment.Definitions.Set(TEXT("SIMPLE_VERTEX_LIGHTMAP"),TEXT("1"));
		OutEnvironment.Definitions.Set(TEXT("NUM_LIGHTMAP_COEFFICIENTS"),*FString::Printf(TEXT("%u"),NUM_SIMPLE_LIGHTMAP_COEF));
	}

	friend UBOOL operator==(const FSimpleVertexLightMapPolicy A,const FSimpleVertexLightMapPolicy B)
	{
		return TRUE;
	}

	friend INT Compare(const FSimpleVertexLightMapPolicy&,const FSimpleVertexLightMapPolicy&)
	{
		return 0;
	}
};

/**
 * Base policy for shaders with lightmap textures.
 */
class FLightMapTexturePolicy
{
public:

	/** PORT3240: FShader::ShouldInitResources of TBasePassVertexShader<light-map policies deriving from this,*> (retail 0x110172E0.. (texture light-map policies)). */
	static UBOOL ShouldInitVertexShaderResources(const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		return BasePassInitResources::NotSkinned(VertexFactoryType);
	}
	/** PORT3240: FShader::ShouldInitResources of TBasePassPixelShader<light-map policies deriving from this,bEnableSkyLight> (retail 0x1101F020 / 0x1101EFA0, 0x1101F370 / 0x1101F2F0 (texture light-map policies), sky light first). */
	static UBOOL ShouldInitPixelShaderResources(const FMaterial* Material,const FVertexFactoryType* VertexFactoryType,UBOOL bEnableSkyLight)
	{
		return bEnableSkyLight ? BasePassInitResources::NotSkinned(VertexFactoryType) : BasePassInitResources::NotSkinnedTranslucent(Material,VertexFactoryType);
	}

	typedef FLightMapInteraction ElementDataType;

	static const UBOOL bDrawLitTranslucencyUnlit = FALSE;

	class PixelParametersType
	{
	public:
		void Bind(const FShaderParameterMap& ParameterMap)
		{
			LightMapTexturesParameter.Bind(ParameterMap,TEXT("LightMapTextures"),TRUE);
			LightMapScaleParameter.Bind(ParameterMap,TEXT("LightMapScale"),TRUE);
		}
		void SetLightMapTextures(
			FShader* PixelShader,
			const UTexture2D* const * LightMapTextures,
			UINT NumLightmapTextures) const
		{
			for(UINT CoefficientIndex = 0;CoefficientIndex < NumLightmapTextures;CoefficientIndex++)
			{
				SetTextureParameter(
					PixelShader->GetPixelShader(),
					LightMapTexturesParameter,
					LightMapTextures[CoefficientIndex]->Resource,
					CoefficientIndex
					);
			}
		}
		void SetLightMapScale(FShader* PixelShader,const FLightMapInteraction& LightMapInteraction) const
		{
			SetPixelShaderValues(PixelShader->GetPixelShader(),LightMapScaleParameter,LightMapInteraction.GetScaleArray(),LightMapInteraction.GetNumLightmapCoefficients());
		}
		void Serialize(FArchive& Ar)
		{
			Ar << LightMapTexturesParameter;
			Ar << LightMapScaleParameter;
		}
	private:
		FShaderResourceParameter LightMapTexturesParameter;
		FShaderParameter LightMapScaleParameter;
	};

	class VertexParametersType
	{
	public:
		void Bind(const FShaderParameterMap& ParameterMap)
		{
			ShadowCoordinateScaleBiasParameter.Bind(ParameterMap,TEXT("ShadowCoordinateScaleBias"),TRUE);
		}
		void SetCoordinateTransform(FShader* VertexShader,const FVector2D& ShadowCoordinateScale,const FVector2D& ShadowCoordinateBias) const
		{
			SetVertexShaderValue(VertexShader->GetVertexShader(),ShadowCoordinateScaleBiasParameter,FVector4(
				ShadowCoordinateScale.X,
				ShadowCoordinateScale.Y,
				ShadowCoordinateBias.Y,
				ShadowCoordinateBias.X
				));
		}
		void Serialize(FArchive& Ar)
		{
			Ar << ShadowCoordinateScaleBiasParameter;
		}
	private:
		FShaderParameter ShadowCoordinateScaleBiasParameter;
	};

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		return Material->GetLightingModel() != MLM_Unlit && VertexFactoryType->SupportsStaticLighting() && (Material->IsUsedWithStaticLighting() || Material->IsSpecialEngineMaterial());
	}

	/**
	* Get the decl and stream strides for this policy type and vertexfactory
	* @param VertexDeclaration - output decl
	* @param StreamStrides - output array of vertex stream strides
	* @param VertexFactory - factory to be used by this policy
	*/
	void GetVertexDeclarationInfo(FVertexDeclarationRHIParamRef &VertexDeclaration, DWORD *StreamStrides, const FVertexFactory* VertexFactory)
	{
		check(VertexFactory);
		VertexFactory->GetStreamStrides(StreamStrides);
		VertexDeclaration = VertexFactory->GetDeclaration();
	}

	void SetMesh(
		const VertexParametersType* VertexShaderParameters,
		const PixelParametersType* PixelShaderParameters,
		FShader* VertexShader,
		FShader* PixelShader,
		const FVertexFactory* VertexFactory,
		const FMaterialRenderProxy* MaterialRenderProxy,
		const FLightMapInteraction& LightMapInteraction
		) const
	{
		VertexShaderParameters->SetCoordinateTransform(
			VertexShader,
			LightMapInteraction.GetCoordinateScale(),
			LightMapInteraction.GetCoordinateBias()
			);
		if(PixelShaderParameters)
		{
			PixelShaderParameters->SetLightMapScale(PixelShader,LightMapInteraction);
		}
	}
};

/**
 * Policy for directional texture lightmaps, where lighting is stored along each of the lightmap bases.
 */
class FDirectionalLightMapTexturePolicy : public FLightMapTexturePolicy
{
public:

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType,UBOOL bEnableSkyLight=FALSE)
	{
		// PORT3240: retail has no RequiresSimpleStaticLighting test here (FMaterial has no such virtual in this build).
		return FLightMapTexturePolicy::ShouldCache(Platform,Material,VertexFactoryType);
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		OutEnvironment.Definitions.Set(TEXT("TEXTURE_LIGHTMAP"),TEXT("1"));
		OutEnvironment.Definitions.Set(TEXT("NUM_LIGHTMAP_COEFFICIENTS"),*FString::Printf(TEXT("%u"),NUM_DIRECTIONAL_LIGHTMAP_COEF));
	}

	void Set(
		const VertexParametersType* VertexShaderParameters,
		const PixelParametersType* PixelShaderParameters,
		FShader* PixelShader,
		const FVertexFactory* VertexFactory,
		const FMaterialRenderProxy* MaterialRenderProxy,
		const FSceneView* View
		) const
	{
		check(VertexFactory);
		VertexFactory->Set();
		if(PixelShaderParameters)
		{
			PixelShaderParameters->SetLightMapTextures(PixelShader,LightMapTextures,NUM_DIRECTIONAL_LIGHTMAP_COEF);
		}
	}

	/** Initialization constructor. */
	FDirectionalLightMapTexturePolicy(const FLightMapInteraction& LightMapInteraction)
	{
		for(UINT CoefficientIndex = 0;CoefficientIndex < NUM_DIRECTIONAL_LIGHTMAP_COEF;CoefficientIndex++)
		{
			LightMapTextures[CoefficientIndex] = LightMapInteraction.GetTexture(CoefficientIndex);
		}
	}

	friend UBOOL operator==(const FDirectionalLightMapTexturePolicy A,const FDirectionalLightMapTexturePolicy B)
	{
		for(UINT CoefficientIndex = 0;CoefficientIndex < NUM_DIRECTIONAL_LIGHTMAP_COEF;CoefficientIndex++)
		{
			if(A.LightMapTextures[CoefficientIndex] != B.LightMapTextures[CoefficientIndex])
			{
				return FALSE;
			}
		}
		return TRUE;
	}

	friend INT Compare(const FDirectionalLightMapTexturePolicy& A,const FDirectionalLightMapTexturePolicy& B)
	{
		COMPAREDRAWINGPOLICYMEMBERS(LightMapTextures[0]);
		COMPAREDRAWINGPOLICYMEMBERS(LightMapTextures[1]);
		COMPAREDRAWINGPOLICYMEMBERS(LightMapTextures[2]);
		return 0;
	}

private:
	const UTexture2D* LightMapTextures[NUM_DIRECTIONAL_LIGHTMAP_COEF];
};

/**
 * Policy for simple texture lightmaps, where lighting is only stored along the surface normal.
 */
class FSimpleLightMapTexturePolicy : public FLightMapTexturePolicy
{
public:

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType,UBOOL bEnableSkyLight=FALSE)
	{
		return FLightMapTexturePolicy::ShouldCache(Platform,Material,VertexFactoryType)
			//only compile for PC
			&& (Platform == SP_PCD3D_SM4 || Platform == SP_PCD3D_SM3 || Platform == SP_PCD3D_SM2)
			//don't compile skylight versions
			&& !bEnableSkyLight;
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		OutEnvironment.Definitions.Set(TEXT("SIMPLE_TEXTURE_LIGHTMAP"),TEXT("1"));
		OutEnvironment.Definitions.Set(TEXT("NUM_LIGHTMAP_COEFFICIENTS"),*FString::Printf(TEXT("%u"),NUM_SIMPLE_LIGHTMAP_COEF));
	}

	/** Initialization constructor. */
	FSimpleLightMapTexturePolicy(const FLightMapInteraction& LightMapInteraction)
	{
		for(UINT CoefficientIndex = 0;CoefficientIndex < NUM_SIMPLE_LIGHTMAP_COEF;CoefficientIndex++)
		{
			LightMapTextures[CoefficientIndex] = LightMapInteraction.GetTexture(CoefficientIndex);
		}
	}

	void Set(
		const VertexParametersType* VertexShaderParameters,
		const PixelParametersType* PixelShaderParameters,
		FShader* PixelShader,
		const FVertexFactory* VertexFactory,
		const FMaterialRenderProxy* MaterialRenderProxy,
		const FSceneView* View
		) const
	{
		check(VertexFactory);
		VertexFactory->Set();
		if (PixelShaderParameters)
		{
			PixelShaderParameters->SetLightMapTextures(PixelShader,LightMapTextures,NUM_SIMPLE_LIGHTMAP_COEF);
		}
	}

	friend UBOOL operator==(const FSimpleLightMapTexturePolicy A,const FSimpleLightMapTexturePolicy B)
	{
		for(UINT CoefficientIndex = 0;CoefficientIndex < NUM_SIMPLE_LIGHTMAP_COEF;CoefficientIndex++)
		{
			if(A.LightMapTextures[CoefficientIndex] != B.LightMapTextures[CoefficientIndex])
			{
				return FALSE;
			}
		}
		return TRUE;
	}

	friend INT Compare(const FSimpleLightMapTexturePolicy& A,const FSimpleLightMapTexturePolicy& B)
	{
		COMPAREDRAWINGPOLICYMEMBERS(LightMapTextures[0]);
		return 0;
	}

private:
	const UTexture2D* LightMapTextures[NUM_SIMPLE_LIGHTMAP_COEF];
};


#endif // __LIGHTMAPRENDERING_H__
