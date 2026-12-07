/*=============================================================================
	LightRendering.h: Light rendering definitions.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#ifndef _INC_LIGHTRENDERING
#define _INC_LIGHTRENDERING

/**
 */
class FNullLightShaderComponent
{
public:
	void Bind(const FShaderParameterMap& ParameterMap)
	{}
	void Serialize(FArchive& Ar)
	{}
};

/**
 * A shadowing policy for TMeshLightingDrawingPolicy which uses no static shadowing.
 */
class FNoStaticShadowingPolicy
{
public:

	typedef FNullLightShaderComponent VertexParametersType;
	typedef FNullLightShaderComponent PixelParametersType;
	typedef FMeshDrawingPolicy::ElementDataType ElementDataType;

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		return TRUE;
	}

	/**
	 * PORT3240: FShader::ShouldInitResources of TLightVertexShader / TLightPixelShader with this policy (retail 0x10F0C8A0, 0x10F0E8E0,
	 * 0x10F24730, 0x10F26440, 0x10F33C80, 0x10F35660): everything except the GPU skin vertex factories, which are initialized on first use.
	 */
	static UBOOL ShouldInitLightShaderResources(FVertexFactoryType* VertexFactoryType)
	{
		return !IsGPUSkinVertexFactoryType(VertexFactoryType);
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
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
		const FMeshElement& Mesh,
		const ElementDataType& ElementData
		) const
	{}
	friend UBOOL operator==(const FNoStaticShadowingPolicy A,const FNoStaticShadowingPolicy B)
	{
		return TRUE;
	}
	friend INT Compare(const FNoStaticShadowingPolicy&,const FNoStaticShadowingPolicy&)
	{
		return 0;
	}
};

/**
 * A shadowing policy for TMeshLightingDrawingPolicy which uses a 2D shadow texture.
 */
class FShadowTexturePolicy
{
public:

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

	class PixelParametersType
	{
	public:
		void Bind(const FShaderParameterMap& ParameterMap)
		{
			ShadowTextureParameter.Bind(ParameterMap,TEXT("ShadowTexture"),TRUE);
		}
		void SetShadowTexture(FShader* PixelShader,const FTexture* ShadowTexture) const
		{
			SetTextureParameter(PixelShader->GetPixelShader(),ShadowTextureParameter,ShadowTexture);
		}
		void Serialize(FArchive& Ar)
		{
			Ar << ShadowTextureParameter;
		}
	private:
		FShaderResourceParameter ShadowTextureParameter;
	};

	struct ElementDataType : public FMeshDrawingPolicy::ElementDataType
	{
		FVector2D ShadowCoordinateScale;
		FVector2D ShadowCoordinateBias;

		/** Default constructor. */
		ElementDataType() {}

		/** Initialization constructor. */
		ElementDataType(const FVector2D& InShadowCoordinateScale,const FVector2D& InShadowCoordinateBias):
			ShadowCoordinateScale(InShadowCoordinateScale),
			ShadowCoordinateBias(InShadowCoordinateBias)
		{}
	};

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		return VertexFactoryType->SupportsStaticLighting() && (Material->IsUsedWithStaticLighting() || Material->IsSpecialEngineMaterial());
	}

	/** PORT3240: FShader::ShouldInitResources of TLightVertexShader / TLightPixelShader with this policy: always FALSE (retail 0x10F0CA60, 0x10F0EA90, 0x10F248D0, 0x10F265D0, 0x10F33E20, 0x10F35840). */
	static UBOOL ShouldInitLightShaderResources(FVertexFactoryType* VertexFactoryType)
	{
		return FALSE;
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		OutEnvironment.Definitions.Set(TEXT("STATICLIGHTING_TEXTUREMASK"),TEXT("1"));
	}

	FShadowTexturePolicy(const UTexture2D* InTexture):
		Texture(InTexture)
	{}

	// FShadowingPolicyInterface.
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
			PixelShaderParameters->SetShadowTexture(PixelShader,Texture->Resource);
		}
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
		const FMeshElement& Mesh,
		const ElementDataType& ElementData
		) const
	{
		VertexShaderParameters->SetCoordinateTransform(
			VertexShader,
			ElementData.ShadowCoordinateScale,
			ElementData.ShadowCoordinateBias
			);
	}
	friend UBOOL operator==(const FShadowTexturePolicy A,const FShadowTexturePolicy B)
	{
		return A.Texture == B.Texture;
	}
	friend INT Compare(const FShadowTexturePolicy& A,const FShadowTexturePolicy& B)
	{
		COMPAREDRAWINGPOLICYMEMBERS(Texture);
		return 0;
	}

private:
	const UTexture2D* Texture;
};

/**
 * A shadowing policy for TMeshLightingDrawingPolicy which uses a shadow vertex buffer.
 */
class FShadowVertexBufferPolicy
{
public:

	typedef FNullLightShaderComponent VertexParametersType;
	typedef FNullLightShaderComponent PixelParametersType;
	typedef FMeshDrawingPolicy::ElementDataType ElementDataType;

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		return VertexFactoryType->SupportsStaticLighting() && 
			(Material->IsUsedWithStaticLighting() || Material->IsSpecialEngineMaterial())
			//terrain never uses vertex shadowmaps
			&& !Material->IsTerrainMaterial();
	}

	/** PORT3240: FShader::ShouldInitResources of TLightVertexShader / TLightPixelShader with this policy: always FALSE (retail 0x10F0CBB0, 0x10F0EBF0, 0x10F24A20, 0x10F26730, 0x10F33F70, 0x10F359F0). */
	static UBOOL ShouldInitLightShaderResources(FVertexFactoryType* VertexFactoryType)
	{
		return FALSE;
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		OutEnvironment.Definitions.Set(TEXT("STATICLIGHTING_VERTEXMASK"),TEXT("1"));
	}

	FShadowVertexBufferPolicy(const FVertexBuffer* InVertexBuffer):
		VertexBuffer(InVertexBuffer)
	{}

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
		VertexFactory->SetVertexShadowMap(VertexBuffer);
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
		VertexFactory->GetVertexShadowMapStreamStrides(StreamStrides);
		VertexDeclaration = VertexFactory->GetVertexShadowMapDeclaration();
	}

	void SetMesh(
		const VertexParametersType* VertexShaderParameters,
		const PixelParametersType* PixelShaderParameters,
		FShader* VertexShader,
		FShader* PixelShader,
		const FMeshElement& Mesh,
		const ElementDataType& ElementData
		) const
	{}
	friend UBOOL operator==(const FShadowVertexBufferPolicy A,const FShadowVertexBufferPolicy B)
	{
		return A.VertexBuffer == B.VertexBuffer;
	}
	friend INT Compare(const FShadowVertexBufferPolicy& A,const FShadowVertexBufferPolicy& B)
	{
		COMPAREDRAWINGPOLICYMEMBERS(VertexBuffer);
		return 0;
	}

private:
	const FVertexBuffer* VertexBuffer;
};

/**
 * The pixel shader used to draw the effect of a light on a mesh.
 */
template<typename LightTypePolicy,typename ShadowingTypePolicy>
class TLightPixelShader :
	public FShader,
	public LightTypePolicy::PixelParametersType,
	public ShadowingTypePolicy::PixelParametersType
{
	DECLARE_SHADER_TYPE(TLightPixelShader,MeshMaterial);
public:

	/** PORT3240: retail FShader slot 10 override, decided by the shadowing policy. */
	virtual UBOOL ShouldInitResources(const FMaterial* Material, FVertexFactoryType* VertexFactoryType)
	{
		return ShadowingTypePolicy::ShouldInitLightShaderResources(VertexFactoryType);
	}

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		return	!IsTranslucentBlendMode(Material->GetBlendMode()) &&
				Material->GetLightingModel() != MLM_Unlit &&
				ShadowingTypePolicy::ShouldCache(Platform,Material,VertexFactoryType);
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		//The HLSL compiler for xenon will not always use predicated instructions without this flag.  
		//On PC the compiler consistently makes the right decision.
		new(OutEnvironment.CompilerFlags) ECompilerFlags(CFLAG_PreferFlowControl);

#if XBOX
		// workaround for validator issue when using the [ifAll] attribute on Xenon
		new(OutEnvironment.CompilerFlags) ECompilerFlags(CFLAG_SkipValidation);
#endif

		ShadowingTypePolicy::ModifyCompilationEnvironment(OutEnvironment);
	}

	TLightPixelShader() {}

	TLightPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer):
		FShader(Initializer)
	{
		LightTypePolicy::PixelParametersType::Bind(Initializer.ParameterMap);
		ShadowingTypePolicy::PixelParametersType::Bind(Initializer.ParameterMap);
		MaterialParameters.Bind(Initializer.Material,Initializer.ParameterMap);
		LightAttenuationTextureParameter.Bind(Initializer.ParameterMap,TEXT("LightAttenuationTexture"),TRUE);
	}

	void SetParameters(const FMaterialRenderProxy* MaterialRenderProxy,const FSceneView* View)
	{
		FMaterialRenderContext MaterialRenderContext(MaterialRenderProxy, View->Family->CurrentWorldTime, View->Family->CurrentRealTime, View);
		MaterialParameters.Set(this,MaterialRenderContext);

		if(LightAttenuationTextureParameter.IsBound())
		{
			SetTextureParameter(
				GetPixelShader(),
				LightAttenuationTextureParameter,
				TStaticSamplerState<SF_Nearest,AM_Wrap,AM_Wrap,AM_Wrap>::GetRHI(),
				GSceneRenderTargets.GetEffectiveLightAttenuationTexture()
				);
		}
	}

	void SetLocalTransforms(const FMaterialRenderProxy* MaterialRenderProxy,const FMatrix& LocalToWorld,UBOOL bBackFace)
	{
		MaterialParameters.SetLocalTransforms(this,MaterialRenderProxy,LocalToWorld,bBackFace);
	}

	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		LightTypePolicy::PixelParametersType::Serialize(Ar);
		ShadowingTypePolicy::PixelParametersType::Serialize(Ar);
		Ar << MaterialParameters;
		Ar << LightAttenuationTextureParameter;

		//removed duplicated parameter
		if (Ar.Ver() < VER_FP_BLENDING_FALLBACK)
		{
			FShaderParameter DummyScreenPositionScaleBiasParameter;
			Ar << DummyScreenPositionScaleBiasParameter;
		}
		return bShaderHasOutdatedParameters;
	}

private:
	FMaterialPixelShaderParameters MaterialParameters;
	FShaderResourceParameter LightAttenuationTextureParameter;
};

/**
 * The vertex shader used to draw the effect of a light on a mesh.
 */
template<typename LightTypePolicy,typename ShadowingTypePolicy>
class TLightVertexShader :
	public FShader,
	public LightTypePolicy::VertexParametersType,
	public ShadowingTypePolicy::VertexParametersType
{
	DECLARE_SHADER_TYPE(TLightVertexShader,MeshMaterial);
public:

	/** PORT3240: retail FShader slot 10 override, decided by the shadowing policy. */
	virtual UBOOL ShouldInitResources(const FMaterial* Material, FVertexFactoryType* VertexFactoryType)
	{
		return ShadowingTypePolicy::ShouldInitLightShaderResources(VertexFactoryType);
	}

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		return	!IsTranslucentBlendMode(Material->GetBlendMode()) &&
				Material->GetLightingModel() != MLM_Unlit &&
				ShadowingTypePolicy::ShouldCache(Platform,Material,VertexFactoryType);
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
		ShadowingTypePolicy::ModifyCompilationEnvironment(OutEnvironment);
	}

	TLightVertexShader() {}

	TLightVertexShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer):
		FShader(Initializer),
		VertexFactoryParameters(Initializer.VertexFactoryType,Initializer.ParameterMap)
	{
		LightTypePolicy::VertexParametersType::Bind(Initializer.ParameterMap);
		ShadowingTypePolicy::VertexParametersType::Bind(Initializer.ParameterMap);
	}

	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		LightTypePolicy::VertexParametersType::Serialize(Ar);
		ShadowingTypePolicy::VertexParametersType::Serialize(Ar);
		bShaderHasOutdatedParameters |= VertexFactoryParameters.Serialize(Ar);
		return bShaderHasOutdatedParameters;
	}

	void SetParameters(const FVertexFactory* VertexFactory,const FMaterialRenderProxy* MaterialRenderProxy,const FSceneView* View)
	{
		VertexFactoryParameters.Set(this,VertexFactory,View);
	}
	void SetLocalTransforms(const FMatrix& LocalToWorld,const FMatrix& WorldToLocal)
	{
		VertexFactoryParameters.SetLocalTransforms(this,LocalToWorld,WorldToLocal);
	}

private:
	FVertexFactoryParameterRef VertexFactoryParameters;
};

/** 
* Implements the vertex shader and 2 versions of the pixel shader for a given light type.  
* One pixel shader is used when floating point blending is supported, the other does blending in the shader.
*/
#define IMPLEMENT_LIGHTSHADOWING_SHADER_TYPE(LightPolicyType,VertexShaderFilename,PixelShaderFilename,ShadowingPolicyType,MinPackageVersion,MinLicenseePackageVersion) \
	typedef TLightVertexShader<LightPolicyType,ShadowingPolicyType> TLightVertexShader##LightPolicyType##ShadowingPolicyType; \
	IMPLEMENT_MATERIAL_SHADER_TYPE( \
		template<>, \
		TLightVertexShader##LightPolicyType##ShadowingPolicyType, \
		VertexShaderFilename, \
		TEXT("Main"), \
		SF_Vertex, \
		MinPackageVersion, \
		MinLicenseePackageVersion \
	); \
	typedef TLightPixelShader<LightPolicyType,ShadowingPolicyType> TLightPixelShader##LightPolicyType##ShadowingPolicyType; \
	IMPLEMENT_MATERIAL_SHADER_TYPE( \
		template<>, \
		TLightPixelShader##LightPolicyType##ShadowingPolicyType, \
		PixelShaderFilename, \
		TEXT("Main"), \
		SF_Pixel, \
		MinPackageVersion, \
		MinLicenseePackageVersion \
	); 

/** 
* Implements a version of TBranchingPCFModProjectionPixelShader
*/
#define IMPLEMENT_LIGHT_BPCF_SHADER_TYPE(LightPolicyType,EntryFunctionName,BranchingPCFPolicy,MinPackageVersion,MinLicenseePackageVersion) \
	typedef TBranchingPCFModProjectionPixelShader<LightPolicyType,BranchingPCFPolicy> TBranchingPCFModProjectionPixelShader##LightPolicyType##BranchingPCFPolicy; \
	IMPLEMENT_SHADER_TYPE( \
		template<>, \
		TBranchingPCFModProjectionPixelShader##LightPolicyType##BranchingPCFPolicy, \
		TEXT("BranchingPCFModProjectionPixelShader"), \
		EntryFunctionName, \
		SF_Pixel, \
		MinPackageVersion, \
		MinLicenseePackageVersion \
	);

/** 
* Implements a version of TModShadowVolumePixelShader
*/
#define IMPLEMENT_LIGHT_VOLUME_SHADER_TYPE(LightPolicyType,EntryFunctionName,MinPackageVersion,MinLicenseePackageVersion) \
	typedef TModShadowVolumePixelShader<LightPolicyType> TModShadowVolumePixelShader##LightPolicyType; \
	IMPLEMENT_SHADER_TYPE( \
		template<>, \
		TModShadowVolumePixelShader##LightPolicyType, \
		TEXT("ModShadowVolumePixelShader"), \
		EntryFunctionName, \
		SF_Pixel, \
		MinPackageVersion, \
		MinLicenseePackageVersion \
	);

/** 
* Implements a version of TModShadowProjectionPixelShader
*/
#define IMPLEMENT_LIGHT_UNIFORMPCF_SHADER_TYPE(LightPolicyType,EntryFunctionName,UniformPCFPolicy,MinPackageVersion,MinLicenseePackageVersion) \
	typedef TModShadowProjectionPixelShader<LightPolicyType,UniformPCFPolicy> TModShadowProjectionPixelShader##LightPolicyType##UniformPCFPolicy; \
	IMPLEMENT_SHADER_TYPE( \
		template<>, \
		TModShadowProjectionPixelShader##LightPolicyType##UniformPCFPolicy, \
		TEXT("ModShadowProjectionPixelShader"), \
		EntryFunctionName, \
		SF_Pixel, \
		MinPackageVersion, \
		MinLicenseePackageVersion \
	);
/**
* Implements all of the shader types which must be compiled for a particular light policy type. 
*
* A IMPLEMENT_LIGHTSHADOWING_SHADER_TYPE for each static shadowing policy
* A IMPLEMENT_LIGHT_VOLUME_SHADER_TYPE, which is the shadow volume pixel shader used with modulative shadows
* 5 IMPLEMENT_LIGHT_UNIFORMPCF_SHADER_TYPE's for support for Hardware PCF, Fetch4 and a fallback for SM2.
* 9 IMPLEMENT_LIGHT_BPCF_SHADER_TYPE's for Hardware PCF, Fetch4 and 3 quality levels.
*/

#define IMPLEMENT_LIGHT_SHADER_TYPE(LightPolicyType,VertexShaderFilename,PixelShaderFilename,MinPackageVersion,MinLicenseePackageVersion) \
	IMPLEMENT_LIGHTSHADOWING_SHADER_TYPE(LightPolicyType,VertexShaderFilename,PixelShaderFilename,FNoStaticShadowingPolicy,Max(VER_STATIC_MATERIAL_PARAMETERS,MinPackageVersion),MinLicenseePackageVersion) \
	IMPLEMENT_LIGHTSHADOWING_SHADER_TYPE(LightPolicyType,VertexShaderFilename,PixelShaderFilename,FShadowTexturePolicy,Max(VER_STATIC_MATERIAL_PARAMETERS,MinPackageVersion),MinLicenseePackageVersion) \
	IMPLEMENT_LIGHTSHADOWING_SHADER_TYPE(LightPolicyType,VertexShaderFilename,PixelShaderFilename,FShadowVertexBufferPolicy,Max(VER_STATIC_MATERIAL_PARAMETERS,MinPackageVersion),MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_VOLUME_SHADER_TYPE(LightPolicyType,TEXT("Main"),Max(VER_FP_BLENDING_FALLBACK,MinPackageVersion),MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_UNIFORMPCF_SHADER_TYPE(LightPolicyType,TEXT("HardwarePCFMain"),F4SampleHwPCF,Max(VER_IMPLEMENTED_FETCH4,MinPackageVersion),MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_UNIFORMPCF_SHADER_TYPE(LightPolicyType,TEXT("Main"),F4SampleManualPCF,Max(VER_IMPLEMENTED_FETCH4,MinPackageVersion),MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_UNIFORMPCF_SHADER_TYPE(LightPolicyType,TEXT("HardwarePCFMain"),F16SampleHwPCF,Max(VER_IMPLEMENTED_FETCH4,MinPackageVersion),MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_UNIFORMPCF_SHADER_TYPE(LightPolicyType,TEXT("Fetch4Main"),F16SampleFetch4PCF,MinPackageVersion,MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_UNIFORMPCF_SHADER_TYPE(LightPolicyType,TEXT("Main"),F16SampleManualPCF,Max(VER_IMPLEMENTED_FETCH4,MinPackageVersion),MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_BPCF_SHADER_TYPE(LightPolicyType,TEXT("HardwarePCFMain"),FLowQualityHwPCF,Max(VER_IMPLEMENTED_FETCH4,MinPackageVersion),MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_BPCF_SHADER_TYPE(LightPolicyType,TEXT("HardwarePCFMain"),FMediumQualityHwPCF,Max(VER_IMPLEMENTED_FETCH4,MinPackageVersion),MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_BPCF_SHADER_TYPE(LightPolicyType,TEXT("HardwarePCFMain"),FHighQualityHwPCF,Max(VER_IMPLEMENTED_FETCH4,MinPackageVersion),MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_BPCF_SHADER_TYPE(LightPolicyType,TEXT("Fetch4Main"),FLowQualityFetch4PCF,MinPackageVersion,MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_BPCF_SHADER_TYPE(LightPolicyType,TEXT("Fetch4Main"),FMediumQualityFetch4PCF,MinPackageVersion,MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_BPCF_SHADER_TYPE(LightPolicyType,TEXT("Fetch4Main"),FHighQualityFetch4PCF,MinPackageVersion,MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_BPCF_SHADER_TYPE(LightPolicyType,TEXT("Main"),FLowQualityManualPCF,Max(VER_IMPLEMENTED_FETCH4,MinPackageVersion),MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_BPCF_SHADER_TYPE(LightPolicyType,TEXT("Main"),FMediumQualityManualPCF,Max(VER_IMPLEMENTED_FETCH4,MinPackageVersion),MinLicenseePackageVersion) \
	IMPLEMENT_LIGHT_BPCF_SHADER_TYPE(LightPolicyType,TEXT("Main"),FHighQualityManualPCF,Max(VER_IMPLEMENTED_FETCH4,MinPackageVersion),MinLicenseePackageVersion) 

/**
 * Draws a light's interaction with a mesh.
 */
template<typename ShadowPolicyType,typename LightPolicyType>
class TMeshLightingDrawingPolicy : public FMeshDrawingPolicy
{
public:

	typedef typename ShadowPolicyType::ElementDataType ElementDataType;
	typedef typename LightPolicyType::SceneInfoType LightSceneInfoType;

	typedef TLightVertexShader<LightPolicyType,ShadowPolicyType> VertexShaderType;

	typedef TLightPixelShader<LightPolicyType,ShadowPolicyType> PixelShaderType;

	void FindShaders(const FVertexFactory* InVertexFactory,const FMaterialRenderProxy* InMaterialRenderProxy)
	{		
		// Find the shaders used to render this material/vertexfactory/light combination.
		FVertexFactoryType* VertexFactoryType = InVertexFactory->GetType();
		const FMaterialShaderMap* MaterialShaderIndex = InMaterialRenderProxy->GetMaterial()->GetShaderMap();
		const FMeshMaterialShaderMap* MeshShaderIndex = MaterialShaderIndex->GetMeshShaderMap(VertexFactoryType);
		VertexShader = *TShaderMapRef<VertexShaderType>(MeshShaderIndex);
		PixelShader = *TShaderMapRef<PixelShaderType>(MeshShaderIndex);
	}

	/** Initialization constructor. */
	TMeshLightingDrawingPolicy(
		const FVertexFactory* InVertexFactory,
		const FMaterialRenderProxy* InMaterialRenderProxy,
		const LightSceneInfoType* InLight,
		ShadowPolicyType InShadowPolicy,
		UBOOL bOverrideWithShaderComplexity = FALSE
		):
		FMeshDrawingPolicy(InVertexFactory,InMaterialRenderProxy,bOverrideWithShaderComplexity),
		Light(InLight),
		ShadowPolicy(InShadowPolicy)
	{
		FindShaders(InVertexFactory,InMaterialRenderProxy);
	}

	TMeshLightingDrawingPolicy(
		const FVertexFactory* InVertexFactory,
		const FMaterialRenderProxy* InMaterialRenderProxy,
		const LightSceneInfoType* InLight
		):
		FMeshDrawingPolicy(InVertexFactory,InMaterialRenderProxy),
		Light(InLight)
	{
		FindShaders(InVertexFactory,InMaterialRenderProxy);
	}

	// FMeshDrawingPolicy interface.
	UBOOL Matches(const TMeshLightingDrawingPolicy& Other) const
	{
		return FMeshDrawingPolicy::Matches(Other) &&
			VertexShader == Other.VertexShader &&
			PixelShader == Other.PixelShader &&
			Light == Other.Light &&
			ShadowPolicy == Other.ShadowPolicy;
	}
	void SetMeshRenderState(
		const FPrimitiveSceneInfo* PrimitiveSceneInfo,
		const FMeshElement& Mesh,
		UBOOL bBackFace,
		const ElementDataType& ElementData
		) const
	{
		ShadowPolicy.SetMesh(VertexShader,PixelShader,VertexShader,PixelShader,Mesh,ElementData);
		PixelShader->SetLocalTransforms(Mesh.MaterialRenderProxy,Mesh.LocalToWorld,bBackFace);
		VertexShader->SetLocalTransforms(Mesh.LocalToWorld,Mesh.WorldToLocal);
		
		FMeshDrawingPolicy::SetMeshRenderState(PrimitiveSceneInfo,Mesh,bBackFace,FMeshDrawingPolicy::ElementDataType());
	}

	void DrawShared(const FSceneView* View,FBoundShaderStateRHIParamRef BoundShaderState) const
	{

#if !FINAL_RELEASE
		if (bOverrideWithShaderComplexity)
		{
			if (GEngine->bUsePixelShaderComplexity && !GEngine->bUseAdditiveComplexity)
			{
				//Replace the emissive shader complexity if lit complexity is greater.
				//This overrides the additive blending usually used for light passes, but we don't have to restore additive blending 
				//because shader complexity will be used for all lit primitives or none of them.
				RHISetBlendState(TStaticBlendState<BO_Max,BF_One,BF_One,BO_Add,BF_Zero,BF_One>::GetRHI());
			}

			TShaderMapRef<FShaderComplexityAccumulatePixelShader> ShaderComplexityPixelShader(GetGlobalShaderMap());
			//don't add any vertex complexity
			ShaderComplexityPixelShader->SetParameters( 0, PixelShader->GetNumInstructions());
		}
		else
#endif
		{
			PixelShader->SetParameters(MaterialRenderProxy,View);
			PixelShader->SetLight(PixelShader,Light);
		}

		ShadowPolicy.Set(VertexShader,bOverrideWithShaderComplexity ? NULL : PixelShader,PixelShader,VertexFactory,MaterialRenderProxy,View);

		VertexShader->SetParameters(VertexFactory,MaterialRenderProxy,View);
		VertexShader->SetLight(VertexShader,Light);
		
		// Set the actual shader & vertex declaration state
		RHISetBoundShaderState( BoundShaderState);
	}

	/** 
	* Create bound shader state using the vertex decl from the mesh draw policy
	* as well as the shaders needed to draw the mesh
	* @param DynamicStride - optional stride for dynamic vertex data
	* @return new bound shader state object
	*/
	FBoundShaderStateRHIRef CreateBoundShaderState(DWORD DynamicStride = 0)
	{
		FVertexDeclarationRHIParamRef VertexDeclaration;
		DWORD StreamStrides[MaxVertexElementCount];

		ShadowPolicy.GetVertexDeclarationInfo(VertexDeclaration, StreamStrides, VertexFactory);
		if (DynamicStride)
		{
			StreamStrides[0] = DynamicStride;
		}

		FPixelShaderRHIParamRef PixelShaderRHIRef = PixelShader->GetPixelShader();

#if !FINAL_RELEASE
		if (bOverrideWithShaderComplexity)
		{
			TShaderMapRef<FShaderComplexityAccumulatePixelShader> ShaderComplexityAccumulatePixelShader(GetGlobalShaderMap());
			PixelShaderRHIRef = ShaderComplexityAccumulatePixelShader->GetPixelShader();
		}
#endif

		return RHICreateBoundShaderState(VertexDeclaration, StreamStrides, VertexShader->GetVertexShader(), PixelShaderRHIRef);
	}

	friend INT Compare(const TMeshLightingDrawingPolicy& A,const TMeshLightingDrawingPolicy& B)
	{
		COMPAREDRAWINGPOLICYMEMBERS(VertexShader);
		COMPAREDRAWINGPOLICYMEMBERS(PixelShader);
		COMPAREDRAWINGPOLICYMEMBERS(VertexFactory);
		COMPAREDRAWINGPOLICYMEMBERS(MaterialRenderProxy);
		return Compare(A.ShadowPolicy,B.ShadowPolicy);
	}

private:
	const LightSceneInfoType* Light;

protected:
	VertexShaderType* VertexShader;
	PixelShaderType* PixelShader;
	ShadowPolicyType ShadowPolicy;
};


/** Information about a light's effect on a scene's DPG. */
template<class LightPolicyType>
class TLightSceneDPGInfo : public FLightSceneDPGInfoInterface
{
public:

	// FLightSceneDPGInfoInterface
	virtual UBOOL DrawStaticMeshes(
		const FSceneView* View,
		const FBitArray& StaticMeshVisibilityMap
		) const
	{
		UBOOL bDirty = FALSE;
		bDirty |= NoStaticShadowingDrawList.DrawVisible(View,StaticMeshVisibilityMap);
		bDirty |= ShadowTextureDrawList.DrawVisible(View,StaticMeshVisibilityMap);
		bDirty |= ShadowVertexBufferDrawList.DrawVisible(View,StaticMeshVisibilityMap);
		return bDirty;
	}

	virtual ELightInteractionType AttachStaticMesh(const FLightSceneInfo* LightSceneInfo,FStaticMesh* Mesh)
	{
		// Check for cached shadow data.
		FLightInteraction CachedInteraction = FLightInteraction::Uncached();
		if(Mesh->LCI)
		{
			CachedInteraction = Mesh->LCI->GetInteraction(LightSceneInfo);
		}

		// Add the mesh to the appropriate draw list for the cached shadow data type.
		switch(CachedInteraction.GetType())
		{
		case LIT_CachedShadowMap1D:
			{
				ShadowVertexBufferDrawList.AddMesh(
					Mesh,
					FShadowVertexBufferPolicy::ElementDataType(),
					TMeshLightingDrawingPolicy<FShadowVertexBufferPolicy,LightPolicyType>(
						Mesh->VertexFactory,
						Mesh->MaterialRenderProxy,
						(typename LightPolicyType::SceneInfoType*)LightSceneInfo,
						FShadowVertexBufferPolicy(CachedInteraction.GetShadowVertexBuffer())
						)
					);
				break;
			}
		case LIT_CachedShadowMap2D:
			{
				ShadowTextureDrawList.AddMesh(
					Mesh,
					FShadowTexturePolicy::ElementDataType(
						CachedInteraction.GetShadowCoordinateScale(),
						CachedInteraction.GetShadowCoordinateBias()
						),
					TMeshLightingDrawingPolicy<FShadowTexturePolicy,LightPolicyType>(
						Mesh->VertexFactory,
						Mesh->MaterialRenderProxy,
						(typename LightPolicyType::SceneInfoType*)LightSceneInfo,
						FShadowTexturePolicy(CachedInteraction.GetShadowTexture())
						)
					);
				break;
			}
		case LIT_Uncached:
			{
				NoStaticShadowingDrawList.AddMesh(
					Mesh,
					FNoStaticShadowingPolicy::ElementDataType(),
					TMeshLightingDrawingPolicy<FNoStaticShadowingPolicy,LightPolicyType>(
						Mesh->VertexFactory,
						Mesh->MaterialRenderProxy,
						(typename LightPolicyType::SceneInfoType*)LightSceneInfo,
						FNoStaticShadowingPolicy()
						)
					);
				break;
			}
		case LIT_CachedIrrelevant:
		case LIT_CachedLightMap:
		default:
			break;
		};

		return CachedInteraction.GetType();
	}

	virtual UBOOL DrawDynamicMesh(
		const FSceneView* View,
		const FLightSceneInfo* LightSceneInfo,
		const FMeshElement& Mesh,
		UBOOL bBackFace,
		UBOOL bPreFog,
		const FPrimitiveSceneInfo* PrimitiveSceneInfo,
		FHitProxyId HitProxyId
		) const
	{
		// Check for cached shadow data.
		FLightInteraction CachedInteraction = FLightInteraction::Uncached();
		if(Mesh.LCI)
		{
			CachedInteraction = Mesh.LCI->GetInteraction(LightSceneInfo);
		}

		const UBOOL bRenderShaderComplexity = View->Family->ShowFlags & SHOW_ShaderComplexity;

		// Add the mesh to the appropriate draw list for the cached shadow data type.
		switch(CachedInteraction.GetType())
		{
		case LIT_CachedShadowMap1D:
			{
				TMeshLightingDrawingPolicy<FShadowVertexBufferPolicy,LightPolicyType> DrawingPolicy(
					Mesh.VertexFactory,
					Mesh.MaterialRenderProxy,
					(typename LightPolicyType::SceneInfoType*)LightSceneInfo,
					FShadowVertexBufferPolicy(CachedInteraction.GetShadowVertexBuffer()),
					bRenderShaderComplexity
					);
				DrawingPolicy.DrawShared(View,DrawingPolicy.CreateBoundShaderState(Mesh.GetDynamicVertexStride()));
				DrawingPolicy.SetMeshRenderState(PrimitiveSceneInfo,Mesh,bBackFace,FShadowVertexBufferPolicy::ElementDataType());
				DrawingPolicy.DrawMesh(Mesh);
				return TRUE;
			}
		case LIT_CachedShadowMap2D:
			{
				TMeshLightingDrawingPolicy<FShadowTexturePolicy,LightPolicyType> DrawingPolicy(
					Mesh.VertexFactory,
					Mesh.MaterialRenderProxy,
					(typename LightPolicyType::SceneInfoType*)LightSceneInfo,
					FShadowTexturePolicy(CachedInteraction.GetShadowTexture()),
					bRenderShaderComplexity
					);
				DrawingPolicy.DrawShared(View,DrawingPolicy.CreateBoundShaderState(Mesh.GetDynamicVertexStride()));
				DrawingPolicy.SetMeshRenderState(
					PrimitiveSceneInfo,
					Mesh,
					bBackFace,
					FShadowTexturePolicy::ElementDataType(
					CachedInteraction.GetShadowCoordinateScale(),
					CachedInteraction.GetShadowCoordinateBias()
					)
					);
				DrawingPolicy.DrawMesh(Mesh);
				return TRUE;
			}
		case LIT_Uncached:
			{
				TMeshLightingDrawingPolicy<FNoStaticShadowingPolicy,LightPolicyType> DrawingPolicy(
					Mesh.VertexFactory,
					Mesh.MaterialRenderProxy,
					(typename LightPolicyType::SceneInfoType*)LightSceneInfo,
					FNoStaticShadowingPolicy(),
					bRenderShaderComplexity
					);
				DrawingPolicy.DrawShared(View,DrawingPolicy.CreateBoundShaderState(Mesh.GetDynamicVertexStride()));
				DrawingPolicy.SetMeshRenderState(PrimitiveSceneInfo,Mesh,bBackFace,FNoStaticShadowingPolicy::ElementDataType());
				DrawingPolicy.DrawMesh(Mesh);
				return TRUE;
			}
		case LIT_CachedIrrelevant:
		case LIT_CachedLightMap:
		default:
			return FALSE;
		};
	}

private:
	TStaticMeshDrawList<TMeshLightingDrawingPolicy<FNoStaticShadowingPolicy,LightPolicyType> > NoStaticShadowingDrawList;
	TStaticMeshDrawList<TMeshLightingDrawingPolicy<FShadowTexturePolicy,LightPolicyType> > ShadowTextureDrawList;
	TStaticMeshDrawList<TMeshLightingDrawingPolicy<FShadowVertexBufferPolicy,LightPolicyType> > ShadowVertexBufferDrawList;
};

#endif
