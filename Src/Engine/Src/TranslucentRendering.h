/*=============================================================================
	TranslucentRendering.h: Translucent rendering definitions.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

/**
* Vertex shader used for combining LDR translucency with scene color when floating point blending isn't supported
*/
class FLDRTranslucencyCombineVertexShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FLDRTranslucencyCombineVertexShader,Global);

	static UBOOL ShouldCache(EShaderPlatform Platform)
	{
		return TRUE;
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
	}

	FLDRTranslucencyCombineVertexShader() {}

public:

	FLDRTranslucencyCombineVertexShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
	}
};

//TTP: 52569
/**
* Vertex shader used for combining LDR translucency (BLEND_Modulate) with scene color when floating point blending isn't supported
*/
class FLDRTranslucencyCombineModulateVertexShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FLDRTranslucencyCombineModulateVertexShader,Global);

	static UBOOL ShouldCache(EShaderPlatform Platform)
	{
		// PORT3240: the 3240 exe has no LDR modulate combine shaders (not in the retail shader cache, no .usf); SM2 only, never cached
		return FALSE;
	}

	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment)
	{
	}

	FLDRTranslucencyCombineModulateVertexShader() {}

public:

	FLDRTranslucencyCombineModulateVertexShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
		:	FGlobalShader(Initializer)
	{
	}
};
//TTP: 52569

/**
* Translucent draw policy factory.
* Creates the policies needed for rendering a mesh based on its material
*/
class FTranslucencyDrawingPolicyFactory
{
public:
	enum { bAllowSimpleElements = FALSE };
	struct ContextType {};

	/**
	* Render a dynamic mesh using a translucent draw policy 
	* @return TRUE if the mesh rendered
	*/
	static UBOOL DrawDynamicMesh(
		const FViewInfo* View,
		ContextType DrawingContext,
		const FMeshElement& Mesh,
		UBOOL bBackFace,
		UBOOL bPreFog,
		const FPrimitiveSceneInfo* PrimitiveSceneInfo,
		FHitProxyId HitProxyId
		);

	/**
	* Render a dynamic mesh using a translucent draw policy 
	* @return TRUE if the mesh rendered
	*/
	static UBOOL DrawStaticMesh(
		const FViewInfo* View,
		ContextType DrawingContext,
		const FStaticMesh& StaticMesh,
		UBOOL bPreFog,
		const FPrimitiveSceneInfo* PrimitiveSceneInfo,
		FHitProxyId HitProxyId
		);

	static UBOOL IsMaterialIgnored(const FMaterialRenderProxy* MaterialRenderProxy)
	{
		return !IsTranslucentBlendMode(MaterialRenderProxy->GetMaterial()->GetBlendMode());
	}
};
