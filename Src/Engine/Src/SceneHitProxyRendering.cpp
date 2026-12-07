/*=============================================================================
	SceneHitProxyRendering.cpp: Scene hit proxy rendering.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "ScenePrivate.h"

/**
 * A vertex shader for rendering the depth of a mesh.
 */
class FHitProxyVertexShader : public FShader
{
	DECLARE_SHADER_TYPE(FHitProxyVertexShader,MeshMaterial);
public:

	/** PORT3240: retail FShader slot 10 override (0x1102FD80): only initialized at shader map init in the editor. */
	virtual UBOOL ShouldInitResources(const FMaterial* Material, FVertexFactoryType* VertexFactoryType)
	{
		return GIsEditor != 0;
	}

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		//only compile the hit proxy vertex shader on PC
		return (Platform == SP_PCD3D_SM4 || Platform == SP_PCD3D_SM3 || Platform == SP_PCD3D_SM2) && 
			//and only compile for default materials, or materials that are masked, 
			(Material->IsSpecialEngineMaterial() || Material->IsMasked() || 
			//or opaque two-sided materials, since these cannot be represented by the default material
			(Material->IsTwoSided() && !IsTranslucentBlendMode(Material->GetBlendMode())));
	}

	FHitProxyVertexShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer):
		FShader(Initializer),
		VertexFactoryParameters(Initializer.VertexFactoryType,Initializer.ParameterMap)
	{
	}
	FHitProxyVertexShader() {}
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

IMPLEMENT_MATERIAL_SHADER_TYPE(,FHitProxyVertexShader,TEXT("HitProxyVertexShader"),TEXT("Main"),SF_Vertex,0,0);

/**
 * A pixel shader for rendering the depth of a mesh.
 */
class FHitProxyPixelShader : public FShader
{
	DECLARE_SHADER_TYPE(FHitProxyPixelShader,MeshMaterial);
public:

	/** PORT3240: retail FShader slot 10 override (0x11030C10): only initialized at shader map init in the editor. */
	virtual UBOOL ShouldInitResources(const FMaterial* Material, FVertexFactoryType* VertexFactoryType)
	{
		return GIsEditor != 0;
	}

	static UBOOL ShouldCache(EShaderPlatform Platform,const FMaterial* Material,const FVertexFactoryType* VertexFactoryType)
	{
		//only compile the hit proxy vertex shader on PC
		return (Platform == SP_PCD3D_SM4 || Platform == SP_PCD3D_SM3 || Platform == SP_PCD3D_SM2) 
			//and only compile for default materials, or materials that are masked, 
			&& (Material->IsSpecialEngineMaterial() || Material->IsMasked() 
			//or opaque two-sided materials, since these cannot be represented by the default material
			|| (Material->IsTwoSided() && !IsTranslucentBlendMode(Material->GetBlendMode())));
	}

	FHitProxyPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer):
		FShader(Initializer)
	{
		MaterialParameters.Bind(Initializer.Material,Initializer.ParameterMap);
		HitProxyIdParameter.Bind(Initializer.ParameterMap,TEXT("HitProxyId"));
	}

	FHitProxyPixelShader() {}

	void SetParameters(const FVertexFactory* VertexFactory,const FMaterialRenderProxy* MaterialRenderProxy,const FSceneView* View)
	{
		FMaterialRenderContext MaterialRenderContext(MaterialRenderProxy, View->Family->CurrentWorldTime, View->Family->CurrentRealTime, View);
		MaterialParameters.Set(this,MaterialRenderContext);
	}

	void SetLocalTransforms(const FMaterialRenderProxy* MaterialRenderProxy,const FMatrix& LocalToWorld,UBOOL bBackFace)
	{
		MaterialParameters.SetLocalTransforms(this,MaterialRenderProxy,LocalToWorld,bBackFace);
	}

	void SetHitProxyId(FHitProxyId HitProxyId)
	{
		SetPixelShaderValue(GetPixelShader(),HitProxyIdParameter,HitProxyId.GetColor().ReinterpretAsLinear());
	}

	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar);
		Ar << MaterialParameters;
		Ar << HitProxyIdParameter;
		return bShaderHasOutdatedParameters;
	}

private:
	FMaterialPixelShaderParameters MaterialParameters;
	FShaderParameter HitProxyIdParameter;
};

IMPLEMENT_MATERIAL_SHADER_TYPE(,FHitProxyPixelShader,TEXT("HitProxyPixelShader"),TEXT("Main"),SF_Pixel,0,0);

FHitProxyDrawingPolicy::FHitProxyDrawingPolicy(
	const FVertexFactory* InVertexFactory,
	const FMaterialRenderProxy* InMaterialRenderProxy
	):
	FMeshDrawingPolicy(InVertexFactory,InMaterialRenderProxy)
{
	const FMaterialShaderMap* MaterialShaderIndex = InMaterialRenderProxy->GetMaterial()->GetShaderMap();
	const FMeshMaterialShaderMap* MeshShaderIndex = MaterialShaderIndex->GetMeshShaderMap(InVertexFactory->GetType());
	VertexShader = MeshShaderIndex->GetShader<FHitProxyVertexShader>();
	PixelShader = MeshShaderIndex->GetShader<FHitProxyPixelShader>();
}

void FHitProxyDrawingPolicy::DrawShared(const FSceneView* View,FBoundShaderStateRHIParamRef BoundShaderState) const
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
FBoundShaderStateRHIRef FHitProxyDrawingPolicy::CreateBoundShaderState(DWORD DynamicStride)
{
	FVertexDeclarationRHIParamRef VertexDeclaration;
	DWORD StreamStrides[MaxVertexElementCount];

	FMeshDrawingPolicy::GetVertexDeclarationInfo(VertexDeclaration, StreamStrides);
	if (DynamicStride)
	{
		StreamStrides[0] = DynamicStride;
	}

	return RHICreateBoundShaderState(VertexDeclaration, StreamStrides, VertexShader->GetVertexShader(), PixelShader->GetPixelShader());	
}

void FHitProxyDrawingPolicy::SetMeshRenderState(
	const FPrimitiveSceneInfo* PrimitiveSceneInfo,
	const FMeshElement& Mesh,
	UBOOL bBackFace,
	const FHitProxyId HitProxyId
	) const
{
	VertexShader->SetLocalTransforms(Mesh.LocalToWorld,Mesh.WorldToLocal);
	PixelShader->SetLocalTransforms(Mesh.MaterialRenderProxy,Mesh.LocalToWorld,bBackFace);
	PixelShader->SetHitProxyId( HitProxyId);	
	FMeshDrawingPolicy::SetMeshRenderState(PrimitiveSceneInfo,Mesh,bBackFace,FMeshDrawingPolicy::ElementDataType());
}

void FHitProxyDrawingPolicyFactory::AddStaticMesh(FScene* Scene,FStaticMesh* StaticMesh,ContextType)
{
	checkSlow( Scene->RequiresHitProxies() );

	// Add the static mesh to the DPG's hit proxy draw list.
	const FMaterialRenderProxy* MaterialRenderProxy = StaticMesh->MaterialRenderProxy;
	const FMaterial* Material = MaterialRenderProxy->GetMaterial();
	if ( !Material->IsMasked() && !Material->IsTwoSided() || IsTranslucentBlendMode(Material->GetBlendMode()))
	{
		// Default material doesn't handle masked, and doesn't have the correct bIsTwoSided setting.
		MaterialRenderProxy = GEngine->DefaultMaterial->GetRenderProxy(FALSE);
	}
	Scene->DPGs[StaticMesh->DepthPriorityGroup].HitProxyDrawList.AddMesh(
		StaticMesh,
		StaticMesh->HitProxyId,
		FHitProxyDrawingPolicy(StaticMesh->VertexFactory,MaterialRenderProxy)
		);
}

UBOOL FHitProxyDrawingPolicyFactory::DrawDynamicMesh(
	const FSceneView* View,
	ContextType DrawingContext,
	const FMeshElement& Mesh,
	UBOOL bBackFace,
	UBOOL bPreFog,
	const FPrimitiveSceneInfo* PrimitiveSceneInfo,
	FHitProxyId HitProxyId
	)
{
	const FMaterialRenderProxy* MaterialRenderProxy = Mesh.MaterialRenderProxy;
	const FMaterial* Material = MaterialRenderProxy->GetMaterial();
	if ( !Material->IsMasked() && !Material->IsTwoSided() || IsTranslucentBlendMode(Material->GetBlendMode()))
	{
		// Default material doesn't handle masked, and doesn't have the correct bIsTwoSided setting.
		MaterialRenderProxy = GEngine->DefaultMaterial->GetRenderProxy(FALSE);
	}
	FHitProxyDrawingPolicy DrawingPolicy( Mesh.VertexFactory, MaterialRenderProxy );
	DrawingPolicy.DrawShared(View,DrawingPolicy.CreateBoundShaderState(Mesh.GetDynamicVertexStride()));
	DrawingPolicy.SetMeshRenderState(PrimitiveSceneInfo,Mesh,bBackFace,HitProxyId);
	DrawingPolicy.DrawMesh(Mesh);
	return TRUE;
}

void FSceneRenderer::RenderHitProxies()
{
#if !CONSOLE
	// PORT3240: retail 0x11032030 draws the hit proxy IDs straight into the view family's render target (with the scene depth
	// surface, GSceneRenderTargets +0xD0 = 0x123E77E0, as depth buffer): no GSceneRenderTargets.Allocate, no separate hit proxy
	// buffer and no copy pass. The view viewports are (X, Y) - (X + RenderTargetSizeX, Y + RenderTargetSizeY) (view +28/+32/+52/+56).
	RHISetRenderTarget(ViewFamily.RenderTarget->GetRenderTargetSurface(),GSceneRenderTargets.GetSceneDepthSurface());

	// Clear color for each view.
	for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
	{
		const FViewInfo& View = Views(ViewIndex);
		RHISetViewport(View.X,View.Y,0.0f,View.X + View.RenderTargetSizeX,View.Y + View.RenderTargetSizeY,1.0f);
		RHIClear(TRUE,FLinearColor::White,FALSE,1,FALSE,0);
	}

	// Find the visible primitives.
	InitViews();

	// Draw the hit proxy IDs for all visible primitives.
	for(UINT DPGIndex = 0;DPGIndex < SDPG_MAX_SceneRender;DPGIndex++)
	{
		// Depth tests + writes, no alpha blending.
		RHISetDepthState(TStaticDepthState<TRUE,CF_LessEqual>::GetRHI());
		RHISetBlendState(TStaticBlendState<>::GetRHI());

		for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
		{
			const FViewInfo& View = Views(ViewIndex);

			// Set the device viewport for the view.
			RHISetViewport(View.X,View.Y,0.0f,View.X + View.RenderTargetSizeX,View.Y + View.RenderTargetSizeY,1.0f);
			RHISetViewParameters(  &View, View.ViewProjectionMatrix, View.ViewOrigin );

			// Clear the depth buffer for each DPG.
			RHIClear(FALSE,FLinearColor::Black,TRUE,1.0f,TRUE,0);

			// Draw the scene's hit proxy draw lists.
			Scene->DPGs[DPGIndex].HitProxyDrawList.DrawVisible(&View,View.StaticMeshVisibilityMap);

			// Draw all dynamic primitives using the hit proxy drawing policy.
			DrawDynamicPrimitiveSet<FHitProxyDrawingPolicyFactory>(
				&View,
				FHitProxyDrawingPolicyFactory::ContextType(),
				DPGIndex,
				TRUE,
				TRUE
				);

			// Draw the view's batched simple elements(lines, sprites, etc).
			View.BatchedViewElements[DPGIndex].Draw(View.ViewProjectionMatrix,View.SizeX,View.SizeY,TRUE);
		}
	}

	// After scene rendering, disable the depth buffer.
	RHISetDepthState(TStaticDepthState<FALSE,CF_Always>::GetRHI());
#endif
}
