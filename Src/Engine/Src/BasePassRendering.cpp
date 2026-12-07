/*=============================================================================
	BasePassRendering.cpp: Base pass rendering implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "ScenePrivate.h"

// This is necessary because the C preprocessor thinks the comma in the template parameter list is a comma in the macro parameter list.
#define IMPLEMENT_BASEPASS_VERTEXSHADER_TYPE(LightMapPolicyType,FogDensityPolicyType) \
	typedef TBasePassVertexShader<LightMapPolicyType,FogDensityPolicyType> TBasePassVertexShader##LightMapPolicyType##FogDensityPolicyType; \
	IMPLEMENT_MATERIAL_SHADER_TYPE(template<>,TBasePassVertexShader##LightMapPolicyType##FogDensityPolicyType,TEXT("BasePassVertexShader"),TEXT("Main"),SF_Vertex,VER_REENABLED_PARTICLE_FOGGING,0);

#define IMPLEMENT_BASEPASS_PIXELSHADER_TYPE(LightMapPolicyType,bEnableSkyLight,SkyLightShaderName) \
	typedef TBasePassPixelShader<LightMapPolicyType,bEnableSkyLight> TBasePassPixelShader##LightMapPolicyType##SkyLightShaderName; \
	IMPLEMENT_MATERIAL_SHADER_TYPE(template<>,TBasePassPixelShader##LightMapPolicyType##SkyLightShaderName,TEXT("BasePassPixelShader"),TEXT("Main"),SF_Pixel,0,0);

#define IMPLEMENT_BASEPASS_LIGHTMAPPED_SHADER_TYPE(LightMapPolicyType) \
	IMPLEMENT_BASEPASS_VERTEXSHADER_TYPE(LightMapPolicyType,FNoDensityPolicy); \
	IMPLEMENT_BASEPASS_VERTEXSHADER_TYPE(LightMapPolicyType,FConstantDensityPolicy); \
	IMPLEMENT_BASEPASS_VERTEXSHADER_TYPE(LightMapPolicyType,FLinearHalfspaceDensityPolicy); \
	IMPLEMENT_BASEPASS_VERTEXSHADER_TYPE(LightMapPolicyType,FSphereDensityPolicy); \
	IMPLEMENT_BASEPASS_VERTEXSHADER_TYPE(LightMapPolicyType,FConeDensityPolicy); \
	IMPLEMENT_BASEPASS_PIXELSHADER_TYPE(LightMapPolicyType,FALSE,NoSkyLight); \
	IMPLEMENT_BASEPASS_PIXELSHADER_TYPE(LightMapPolicyType,TRUE,SkyLight);

IMPLEMENT_BASEPASS_LIGHTMAPPED_SHADER_TYPE(FNoLightMapPolicy);
IMPLEMENT_BASEPASS_LIGHTMAPPED_SHADER_TYPE(FDirectionalVertexLightMapPolicy);
IMPLEMENT_BASEPASS_LIGHTMAPPED_SHADER_TYPE(FSimpleVertexLightMapPolicy);
IMPLEMENT_BASEPASS_LIGHTMAPPED_SHADER_TYPE(FDirectionalLightMapTexturePolicy);
IMPLEMENT_BASEPASS_LIGHTMAPPED_SHADER_TYPE(FSimpleLightMapTexturePolicy);
// PORT3240: Webzen's single pass dynamic light environment omni light policy (exe 0x11C73460 .. 0x11C736A0, registered after the simple light-map texture policy)
IMPLEMENT_BASEPASS_LIGHTMAPPED_SHADER_TYPE(FOmniLightPolicy);

/**
 * PORT3240: AlphaOverride blend states (see BasePassRendering.h). Retail has two static states,
 * <BO_Add,BF_ConstantBlendColor,BF_InverseConstantBlendColor,BO_Add,BF_Zero,BF_One,CF_Always,255> (0x10F89CC0) and
 * <...,BO_Add,BF_Zero,BF_InverseConstantBlendColor,CF_Always,255> (0x10F89D20), and DrawShared overwrites the D3D9 state's
 * AlphaRef (+0x30) with (BYTE)(INT)(Alpha*255) right before RHISetBlendState (0x110B4A15); the RHI then replicates the alpha
 * ref into D3DRS_BLENDFACTOR (0x110D1B16). Our RHI states are immutable, so one state per (variant, alpha byte) is created on
 * first use; the device state that results is identical.
 */
class FAlphaOverrideBlendStates : public FRenderResource
{
public:
	FBlendStateRHIRef States[2][256];

	virtual void ReleaseRHI()
	{
		for(INT Variant = 0;Variant < 2;Variant++)
		{
			for(INT AlphaRef = 0;AlphaRef < 256;AlphaRef++)
			{
				States[Variant][AlphaRef].SafeRelease();
			}
		}
	}
};
static TGlobalResource<FAlphaOverrideBlendStates> GAlphaOverrideBlendStates;

FBlendStateRHIParamRef GetAlphaOverrideBlendState(UBOOL bCanBlendWithFPRenderTarget,BYTE AlphaRef)
{
	FBlendStateRHIRef& State = GAlphaOverrideBlendStates.States[bCanBlendWithFPRenderTarget ? 1 : 0][AlphaRef];
	if(!IsValidRef(State))
	{
		FBlendStateInitializerRHI Initializer =
		{
			BO_Add,
			BF_ConstantBlendColor,
			BF_InverseConstantBlendColor,
			BO_Add,
			BF_Zero,
			bCanBlendWithFPRenderTarget ? BF_One : BF_InverseConstantBlendColor,
			CF_Always,
			AlphaRef
		};
		State = RHICreateBlendState(Initializer);
	}
	return State;
}

/**
 * exe 0x10F8D480 (TBasePassDrawingPolicy<FOmniLightPolicy,...>::SetMeshRenderState): the mesh's omni light comes from its primitive scene info.
 * Vertex shader LightDirection = float4(PSI+168,0) (exe 0x10F8A3E0), pixel shader LightColor = PSI+180 (one register, exe 0x10EBED70).
 */
void FOmniLightPolicy::SetMesh(
	const VertexParametersType* VertexShaderParameters,
	const PixelParametersType* PixelShaderParameters,
	FShader* VertexShader,
	FShader* PixelShader,
	const FVertexFactory* VertexFactory,
	const FMaterialRenderProxy* MaterialRenderProxy,
	const ElementDataType& ElementData
	) const
{
	const FVector4 LightDirection = ElementData ? FVector4(ElementData->OmniLightDirection,0.f) : FVector4(0,0,0,0);
	const FVector4 LightColor = ElementData ?
		FVector4(ElementData->OmniLightColor.R,ElementData->OmniLightColor.G,ElementData->OmniLightColor.B,ElementData->OmniLightColor.A) :	// PORT3240: FLinearColor at PSI +0xB4
		FVector4(0,0,0,0);
	if(VertexShaderParameters)
	{
		SetVertexShaderValue(VertexShader->GetVertexShader(),VertexShaderParameters->LightDirectionParameter,LightDirection);
	}
	if(PixelShaderParameters)
	{
		SetPixelShaderValue(PixelShader->GetPixelShader(),PixelShaderParameters->LightColorParameter,LightColor);
	}
}

/** The action used to draw a base pass static mesh element. */
class FDrawBasePassStaticMeshAction
{
public:

	FScene* Scene;
	FStaticMesh* StaticMesh;

	/** Initialization constructor. */
	FDrawBasePassStaticMeshAction(FScene* InScene,FStaticMesh* InStaticMesh):
		Scene(InScene),
		StaticMesh(InStaticMesh)
	{}

	/** Draws the translucent mesh with a specific light-map type, and fog volume type */
	template<typename LightMapPolicyType,typename FogDensityPolicyType>
	void Process(
		const FProcessBasePassMeshParameters& Parameters,
		const LightMapPolicyType& LightMapPolicy,
		const typename LightMapPolicyType::ElementDataType& LightMapElementData,
		const typename FogDensityPolicyType::ElementDataType& FogDensityElementData
		) const
	{
		// Find the appropriate draw list for the static mesh based on the light-map policy type.
		TStaticMeshDrawList<TBasePassDrawingPolicy<LightMapPolicyType,FNoDensityPolicy> >& DrawList =
			Scene->DPGs[StaticMesh->DepthPriorityGroup].GetBasePassDrawList<LightMapPolicyType>();

		const UBOOL bPrimitiveHasDynamicSkyLighting = Parameters.PrimitiveSceneInfo && Parameters.PrimitiveSceneInfo->HasDynamicSkyLighting();

		for(UINT bDynamicSkyLight = FALSE;bDynamicSkyLight <= TRUE;bDynamicSkyLight++)
		{
			// When building the patched shader set, we want to include patched shaders for both the skylight and non-skylight versions of
			// the base pass shader.
			extern UBOOL GIsBuildingPatchedShaderSet;
			if(	(bPrimitiveHasDynamicSkyLighting == bDynamicSkyLight || GIsBuildingPatchedShaderSet)
				&& LightMapPolicyType::ShouldCache(GRHIShaderPlatform,Parameters.Material,Parameters.Mesh.VertexFactory->GetType(),bDynamicSkyLight))
			{
				// Add the static mesh to the draw list.
				DrawList.AddMesh(
					StaticMesh,
					typename TBasePassDrawingPolicy<LightMapPolicyType,FNoDensityPolicy>::ElementDataType(LightMapElementData,FNoDensityPolicy::ElementDataType()),
					TBasePassDrawingPolicy<LightMapPolicyType,FNoDensityPolicy>(
						StaticMesh->VertexFactory,
						StaticMesh->MaterialRenderProxy,
						LightMapPolicy,
						bDynamicSkyLight && (Parameters.LightingModel != MLM_Unlit),
						FALSE,
						// PORT3240: retail 0x110281D0..0x11028410 (static draw list AddMesh, one per light-map policy) pass a constant 1.0
						// (fld1) to the policy ctor 0x1101DBB0; only the translucency pass (0x110BAED2) passes FMeshElement +0xBC. Elements
						// built with AddZeroed (SpeedTree SRH elements, retail 0x10EEFDB7) have AlphaOverride 0 and must still draw opaque.
						1.0f
						)
					);
			}
		}
	}
};

void FBasePassOpaqueDrawingPolicyFactory::AddStaticMesh(FScene* Scene,FStaticMesh* StaticMesh,ContextType)
{
	// Determine the mesh's material and blend mode.
	const FMaterial* Material = StaticMesh->MaterialRenderProxy->GetMaterial();
	const EBlendMode BlendMode = Material->GetBlendMode();

	// Only draw opaque, non-distorted materials.
	if(!IsTranslucentBlendMode(BlendMode) && !Material->IsDistorted())
	{
		ProcessBasePassMesh(
			FProcessBasePassMeshParameters(
				*StaticMesh,
				Material,
				StaticMesh->PrimitiveSceneInfo
				),
			FDrawBasePassStaticMeshAction(Scene,StaticMesh)
			);
	}
}

/** The action used to draw a base pass dynamic mesh element. */
class FDrawBasePassDynamicMeshAction
{
public:

	const FSceneView& View;
	UBOOL bBackFace;
	UBOOL bPreFog;
	FHitProxyId HitProxyId;

	/** Initialization constructor. */
	FDrawBasePassDynamicMeshAction(
		const FSceneView& InView,
		const UBOOL bInBackFace,
		const FHitProxyId InHitProxyId
		):
		View(InView),
		bBackFace(bInBackFace),
		HitProxyId(InHitProxyId)
	{}

	/** Draws the translucent mesh with a specific light-map type, fog volume type, and shader complexity predicate. */
	template<typename LightMapPolicyType>
	void Process(
		const FProcessBasePassMeshParameters& Parameters,
		const LightMapPolicyType& LightMapPolicy,
		const typename LightMapPolicyType::ElementDataType& LightMapElementData
		) const
	{
		const UBOOL bIsLitMaterial = Parameters.LightingModel != MLM_Unlit;
		const UBOOL bPrimitiveHasDynamicSkyLighting = Parameters.PrimitiveSceneInfo && Parameters.PrimitiveSceneInfo->HasDynamicSkyLighting();

		for(UINT bDynamicSkyLight = FALSE;bDynamicSkyLight <= TRUE;bDynamicSkyLight++)
		{
			// When building the patched shader set, we want to include patched shaders for both the skylight and non-skylight versions of
			// the base pass shader.
			extern UBOOL GIsBuildingPatchedShaderSet;
			if(	(bPrimitiveHasDynamicSkyLighting == bDynamicSkyLight || GIsBuildingPatchedShaderSet)
				&& LightMapPolicyType::ShouldCache(GRHIShaderPlatform,Parameters.Material,Parameters.Mesh.VertexFactory->GetType(),bDynamicSkyLight))
			{
				TBasePassDrawingPolicy<LightMapPolicyType,FNoDensityPolicy> DrawingPolicy(
					Parameters.Mesh.VertexFactory,
					Parameters.Mesh.MaterialRenderProxy,
					LightMapPolicy,
					bDynamicSkyLight && bIsLitMaterial,
					View.Family->ShowFlags & SHOW_ShaderComplexity,
					// PORT3240: retail 0x110237D0 (opaque dynamic base pass action) passes a constant 1.0 (fld1 at 0x11023825) to the policy
					// ctor 0x1101DBB0, not the mesh's AlphaOverride (SpeedTree elements are zeroed: 0 would blend them with a stale factor)
					1.0f
					);
				DrawingPolicy.DrawShared(
					&View,
					DrawingPolicy.CreateBoundShaderState(Parameters.Mesh.GetDynamicVertexStride())
					);
				DrawingPolicy.SetMeshRenderState(
					Parameters.PrimitiveSceneInfo,
					Parameters.Mesh,
					bBackFace,
					typename TBasePassDrawingPolicy<LightMapPolicyType,FNoDensityPolicy>::ElementDataType(
						LightMapElementData,
						FNoDensityPolicy::ElementDataType()
						)
					);
				DrawingPolicy.DrawMesh(Parameters.Mesh);
			}
		}
	}

	/** Draws the translucent mesh with a specific light-map type, and fog volume type */
	template<typename LightMapPolicyType,typename FogDensityPolicyType>
	void Process(
		const FProcessBasePassMeshParameters& Parameters,
		const LightMapPolicyType& LightMapPolicy,
		const typename LightMapPolicyType::ElementDataType& LightMapElementData,
		const typename FogDensityPolicyType::ElementDataType& FogDensityElementData
		) const
	{
		if(View.Family->ShowFlags & SHOW_Lighting)
		{
			Process<LightMapPolicyType>(Parameters,LightMapPolicy,LightMapElementData);
		}
		else
		{
			Process<FNoLightMapPolicy>(Parameters,FNoLightMapPolicy(),FNoLightMapPolicy::ElementDataType());
		}
	}
};

UBOOL FBasePassOpaqueDrawingPolicyFactory::DrawDynamicMesh(
	const FSceneView* View,
	ContextType DrawingContext,
	const FMeshElement& Mesh,
	UBOOL bBackFace,
	UBOOL bPreFog,
	const FPrimitiveSceneInfo* PrimitiveSceneInfo,
	FHitProxyId HitProxyId
	)
{
	// Determine the mesh's material and blend mode.
	const FMaterial* Material = Mesh.MaterialRenderProxy->GetMaterial();
	const EBlendMode BlendMode = Material->GetBlendMode();

	// Only draw opaque, non-distorted materials.
	if(!IsTranslucentBlendMode(BlendMode) && !Material->IsDistorted())
	{
		ProcessBasePassMesh(
			FProcessBasePassMeshParameters(
				Mesh,
				Mesh.MaterialRenderProxy->GetMaterial(),
				PrimitiveSceneInfo
				),
			FDrawBasePassDynamicMeshAction(
				*View,
				bBackFace,
				HitProxyId
				)
			);
		return TRUE;
	}
	else
	{
		return FALSE;
	}
}

