/*=============================================================================
	DepthRendering.cpp: Depth rendering implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "ScenePrivate.h"

/**
 * A vertex shader for rendering the depth of a mesh.
 */
template <UBOOL bUsePositionOnlyStream>
class TDepthOnlyVertexShader : public FShader
{
	DECLARE_SHADER_TYPE(TDepthOnlyVertexShader,MeshMaterial);
public:

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		//only the local vertex factory supports the position-only stream
		if (bUsePositionOnlyStream)
		{
			if (appStrstr(VertexFactoryType->GetName(), TEXT("FLocalVertex")))
			{
				return Material->IsSpecialEngineMaterial();
			}
			return FALSE;
		}

		//only compile for default materials, or materials that are masked, 
		return Material->IsSpecialEngineMaterial() || Material->IsMasked() 
			//or opaque two-sided materials, since these cannot be represented by the default material
			|| (Material->IsTwoSided() && !IsTranslucentBlendMode(Material->GetBlendMode()));
	}

	TDepthOnlyVertexShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer):
		FShader(Initializer),
		VertexFactoryParameters(Initializer.VertexFactoryType,Initializer.ParameterMap)
	{
	}
	TDepthOnlyVertexShader() {}
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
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

IMPLEMENT_MATERIAL_SHADER_TYPE(template<>,TDepthOnlyVertexShader<TRUE>,TEXT("PositionOnlyDepthVertexShader"),TEXT("Main"),SF_Vertex,0,0);
IMPLEMENT_MATERIAL_SHADER_TYPE(template<>,TDepthOnlyVertexShader<FALSE>,TEXT("DepthOnlyVertexShader"),TEXT("Main"),SF_Vertex,0,0);

/**
* A pixel shader for rendering the depth of a mesh.
*/
class FDepthOnlyPixelShader : public FShader
{
	DECLARE_SHADER_TYPE(FDepthOnlyPixelShader,MeshMaterial);
public:

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		//only compile for default materials, or materials that are masked, 
		return Material->IsSpecialEngineMaterial() || Material->IsMasked() 
			//or opaque two-sided materials, since these cannot be represented by the default material
			|| (Material->IsTwoSided() && !IsTranslucentBlendMode(Material->GetBlendMode()));
	}

	FDepthOnlyPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer):
	FShader(Initializer)
	{
		MaterialParameters.Bind(Initializer.Material,Initializer.ParameterMap);
	}

	FDepthOnlyPixelShader() {}

	void SetParameters(const FVertexFactory* VertexFactory,const FMaterialRenderProxy* MaterialRenderProxy,const FSceneView* View)
	{
		// Use a NULL pixel shader for opaque materials.
		if(MaterialRenderProxy->GetMaterial()->GetBlendMode() == BLEND_Masked)
		{
			FMaterialRenderContext MaterialRenderContext(MaterialRenderProxy, View->Family->CurrentWorldTime, View->Family->CurrentRealTime, View);
			MaterialParameters.Set(this,MaterialRenderContext);
		}
	}

	void SetLocalTransforms(const FMaterialRenderProxy* MaterialRenderProxy,const FMatrix& LocalToWorld,UBOOL bBackFace)
	{
		MaterialParameters.SetLocalTransforms(this,MaterialRenderProxy,LocalToWorld,bBackFace);
	}

	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << MaterialParameters;
		return bShaderHasOutdatedParameters;
	}

private:
	FMaterialPixelShaderParameters MaterialParameters;
};

IMPLEMENT_MATERIAL_SHADER_TYPE(,FDepthOnlyPixelShader,TEXT("DepthOnlyPixelShader"),TEXT("Main"),SF_Pixel,0,0);


FDepthDrawingPolicy::FDepthDrawingPolicy(
	const FVertexFactory* InVertexFactory,
	const FMaterialRenderProxy* InMaterialRenderProxy
	):
	FMeshDrawingPolicy(InVertexFactory,InMaterialRenderProxy)
{
	const FMaterialShaderMap* MaterialShaderIndex = InMaterialRenderProxy->GetMaterial()->GetShaderMap();
	const FMeshMaterialShaderMap* MeshShaderIndex = MaterialShaderIndex->GetMeshShaderMap(InVertexFactory->GetType());
	VertexShader = MeshShaderIndex->GetShader<TDepthOnlyVertexShader<FALSE> >();
	PixelShader = MeshShaderIndex->GetShader<FDepthOnlyPixelShader>();
}

void FDepthDrawingPolicy::DrawShared(const FSceneView* View,FBoundShaderStateRHIParamRef BoundShaderState) const
{
	// Set the depth-only shader parameters for the material.
	VertexShader->SetParameters(VertexFactory,MaterialRenderProxy,View);
	PixelShader->SetParameters(VertexFactory,MaterialRenderProxy,View);

	// Set the shared mesh resources.
	FMeshDrawingPolicy::DrawShared(View);

	// Set the actual shader & vertex declaration state
	RHISetBoundShaderState( BoundShaderState);
}

/** 
* Create bound shader state using the vertex decl from the mesh draw policy
* as well as the shaders needed to draw the mesh
* @param DynamicStride - optional stride for dynamic vertex data
* @return new bound shader state object
*/
FBoundShaderStateRHIRef FDepthDrawingPolicy::CreateBoundShaderState(DWORD DynamicStride)
{
	FVertexDeclarationRHIParamRef VertexDeclaration;
	DWORD StreamStrides[MaxVertexElementCount];
	
	FMeshDrawingPolicy::GetVertexDeclarationInfo(VertexDeclaration, StreamStrides);

	if (DynamicStride)
	{
        StreamStrides[0] = DynamicStride;
	}	

	// Use a NULL pixel shader for opaque materials.
	FPixelShaderRHIRef PixelShaderRef = FPixelShaderRHIRef();
	
	// Use the material's pixel shader for masked materials.
	if (MaterialRenderProxy->GetMaterial()->GetBlendMode() == BLEND_Masked)
	{
		PixelShaderRef = PixelShader->GetPixelShader();
	}
	
	return RHICreateBoundShaderState(VertexDeclaration, StreamStrides, VertexShader->GetVertexShader(), PixelShader->GetPixelShader());
}

void FDepthDrawingPolicy::SetMeshRenderState(
	const FPrimitiveSceneInfo* PrimitiveSceneInfo,
	const FMeshElement& Mesh,
	UBOOL bBackFace,
	const ElementDataType& ElementData
	) const
{
	VertexShader->SetLocalTransforms(Mesh.LocalToWorld,Mesh.WorldToLocal);
	PixelShader->SetLocalTransforms(Mesh.MaterialRenderProxy,Mesh.LocalToWorld,bBackFace);
	FMeshDrawingPolicy::SetMeshRenderState(PrimitiveSceneInfo,Mesh,bBackFace,ElementData);
}

INT Compare(const FDepthDrawingPolicy& A,const FDepthDrawingPolicy& B)
{
	COMPAREDRAWINGPOLICYMEMBERS(VertexShader);
	COMPAREDRAWINGPOLICYMEMBERS(PixelShader);
	COMPAREDRAWINGPOLICYMEMBERS(VertexFactory);
	COMPAREDRAWINGPOLICYMEMBERS(MaterialRenderProxy);
	return 0;
}


FPositionOnlyDepthDrawingPolicy::FPositionOnlyDepthDrawingPolicy(
	const FVertexFactory* InVertexFactory,
	const FMaterialRenderProxy* InMaterialRenderProxy
	):
	FMeshDrawingPolicy(InVertexFactory,InMaterialRenderProxy)
{
	const FMaterialShaderMap* MaterialShaderIndex = InMaterialRenderProxy->GetMaterial()->GetShaderMap();
	const FMeshMaterialShaderMap* MeshShaderIndex = MaterialShaderIndex->GetMeshShaderMap(InVertexFactory->GetType());
	VertexShader = MeshShaderIndex->GetShader<TDepthOnlyVertexShader<TRUE> >();
}

void FPositionOnlyDepthDrawingPolicy::DrawShared(const FSceneView* View,FBoundShaderStateRHIParamRef BoundShaderState) const
{
	// Set the depth-only shader parameters for the material.
	VertexShader->SetParameters(VertexFactory,MaterialRenderProxy,View);

	// Set the shared mesh resources.
	VertexFactory->SetPositionStream();

	// Set the actual shader & vertex declaration state
	RHISetBoundShaderState( BoundShaderState);
}

/** 
* Create bound shader state using the vertex decl from the mesh draw policy
* as well as the shaders needed to draw the mesh
* @param DynamicStride - optional stride for dynamic vertex data
* @return new bound shader state object
*/
FBoundShaderStateRHIRef FPositionOnlyDepthDrawingPolicy::CreateBoundShaderState(DWORD DynamicStride)
{
	FVertexDeclarationRHIParamRef VertexDeclaration;
	DWORD StreamStrides[MaxVertexElementCount];
	
	VertexFactory->GetPositionStreamStride(StreamStrides);
	VertexDeclaration = VertexFactory->GetPositionDeclaration();

	if (DynamicStride)
	{
        StreamStrides[0] = DynamicStride;
	}	

	checkSlow(MaterialRenderProxy->GetMaterial()->GetBlendMode() == BLEND_Opaque);
	return RHICreateBoundShaderState(VertexDeclaration, StreamStrides, VertexShader->GetVertexShader(), FPixelShaderRHIRef());
}

void FPositionOnlyDepthDrawingPolicy::SetMeshRenderState(
	const FPrimitiveSceneInfo* PrimitiveSceneInfo,
	const FMeshElement& Mesh,
	UBOOL bBackFace,
	const ElementDataType& ElementData
	) const
{
	VertexShader->SetLocalTransforms(Mesh.LocalToWorld,Mesh.WorldToLocal);
	FMeshDrawingPolicy::SetMeshRenderState(PrimitiveSceneInfo,Mesh,bBackFace,ElementData);
}

INT Compare(const FPositionOnlyDepthDrawingPolicy& A,const FPositionOnlyDepthDrawingPolicy& B)
{
	COMPAREDRAWINGPOLICYMEMBERS(VertexShader);
	COMPAREDRAWINGPOLICYMEMBERS(VertexFactory);
	COMPAREDRAWINGPOLICYMEMBERS(MaterialRenderProxy);
	return 0;
}

void FDepthDrawingPolicyFactory::AddStaticMesh(FScene* Scene,FStaticMesh* StaticMesh,ContextType)
{
	const FMaterialRenderProxy* MaterialRenderProxy = StaticMesh->MaterialRenderProxy;
	const FMaterial* Material = MaterialRenderProxy->GetMaterial();
	const EBlendMode BlendMode = Material->GetBlendMode();

	if (BlendMode == BLEND_Opaque)
	{
		if (StaticMesh->VertexFactory->SupportsPositionOnlyStream())
		{
			// Add the static mesh to the depth-only draw list.
			Scene->DPGs[StaticMesh->DepthPriorityGroup].PositionOnlyDepthDrawList.AddMesh(
				StaticMesh,
				FPositionOnlyDepthDrawingPolicy::ElementDataType(),
				FPositionOnlyDepthDrawingPolicy(StaticMesh->VertexFactory,GEngine->DefaultMaterial->GetRenderProxy(FALSE))
				);
		}
		else
		{
			if (!Material->IsTwoSided())
			{
				// Override with the default material for everything but opaque two sided materials
				MaterialRenderProxy = GEngine->DefaultMaterial->GetRenderProxy(FALSE);
			}

			// Add the static mesh to the depth-only draw list.
			Scene->DPGs[StaticMesh->DepthPriorityGroup].DepthDrawList.AddMesh(
				StaticMesh,
				FDepthDrawingPolicy::ElementDataType(),
				FDepthDrawingPolicy(StaticMesh->VertexFactory,MaterialRenderProxy)
				);
		}
	}
	else if (BlendMode == BLEND_Masked)
	{
		//BLEND_Masked does not imply IsMasked() will return true, so we still have to check it
		if (!Material->IsMasked() && !Material->IsTwoSided())
		{
			// Override with the default material for everything but opaque two sided materials
			MaterialRenderProxy = GEngine->DefaultMaterial->GetRenderProxy(FALSE);
		}

		// Add the static mesh to the masked depth-only draw list.
		Scene->DPGs[StaticMesh->DepthPriorityGroup].MaskedDepthDrawList.AddMesh(
			StaticMesh,
			FDepthDrawingPolicy::ElementDataType(),
			FDepthDrawingPolicy(StaticMesh->VertexFactory,MaterialRenderProxy)
			);
	}
}

UBOOL FDepthDrawingPolicyFactory::DrawDynamicMesh(
	const FSceneView* View,
	ContextType DrawingContext,
	const FMeshElement& Mesh,
	UBOOL bBackFace,
	UBOOL bPreFog,
	const FPrimitiveSceneInfo* PrimitiveSceneInfo,
	FHitProxyId HitProxyId
	)
{
	UBOOL bDirty = FALSE;

	//Do a per-FMeshElement check on top of the proxy check in RenderPrePass to handle the case where a proxy that is relevant 
	//to the depth only pass has to submit multiple FMeshElements but only some of them should be used as occluders.
	if (Mesh.bUseAsOccluder)
	{
		const FMaterialRenderProxy* MaterialRenderProxy = Mesh.MaterialRenderProxy;
		const FMaterial* Material = MaterialRenderProxy->GetMaterial();
		const EBlendMode BlendMode = Material->GetBlendMode();

		if (BlendMode == BLEND_Opaque && Mesh.VertexFactory->SupportsPositionOnlyStream())
		{
			//render opaque primitives that support a separate position-only vertex buffer
			FPositionOnlyDepthDrawingPolicy DrawingPolicy(Mesh.VertexFactory,GEngine->DefaultMaterial->GetRenderProxy(FALSE));
			DrawingPolicy.DrawShared(View,DrawingPolicy.CreateBoundShaderState(Mesh.GetDynamicVertexStride()));
			DrawingPolicy.SetMeshRenderState(PrimitiveSceneInfo,Mesh,bBackFace,FPositionOnlyDepthDrawingPolicy::ElementDataType());
			DrawingPolicy.DrawMesh(Mesh);
			bDirty = TRUE;
		}
		else if (!IsTranslucentBlendMode(BlendMode))
		{
			if (!Material->IsMasked() && !Material->IsTwoSided())
			{
				// Override with the default material for opaque materials that are not two sided
				MaterialRenderProxy = GEngine->DefaultMaterial->GetRenderProxy(FALSE);
			}

			FDepthDrawingPolicy DrawingPolicy(Mesh.VertexFactory,MaterialRenderProxy);
			DrawingPolicy.DrawShared(View,DrawingPolicy.CreateBoundShaderState(Mesh.GetDynamicVertexStride()));
			DrawingPolicy.SetMeshRenderState(PrimitiveSceneInfo,Mesh,bBackFace,FMeshDrawingPolicy::ElementDataType());
			DrawingPolicy.DrawMesh(Mesh);
			bDirty = TRUE;
		}
	}
	
	return bDirty;
}

UBOOL FDepthDrawingPolicyFactory::IsMaterialIgnored(const FMaterialRenderProxy* MaterialRenderProxy)
{
	return IsTranslucentBlendMode(MaterialRenderProxy->GetMaterial()->GetBlendMode());
}
