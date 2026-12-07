/*=============================================================================
	SkyLightComponent.cpp: SkyLightComponent implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "ScenePrivate.h"

IMPLEMENT_CLASS(USkyLightComponent);

extern TGlobalResource<FShadowFrustumVertexDeclaration> GShadowFrustumVertexDeclaration;

/**
 * Information used to render a sky light.
 */
class FSkyLightSceneInfo : public FLightSceneInfo, public FLightSceneDPGInfoInterface
{
public:
	
	/** Initialization constructor. */
	FSkyLightSceneInfo(const USkyLightComponent* Component):
		FLightSceneInfo(Component),
		LowerColor(FLinearColor(Component->LowerColor) * Component->LowerBrightness),
		OmniLightDirection(Component->OmniLightDirection),			// exe 0x10F426A0
		OmniLightColor(Component->OmniLightColor.R,Component->OmniLightColor.G,Component->OmniLightColor.B,Component->OmniLightColor.A)
	{
	}

	// FLightSceneInfo interface.
	// exe 0x10F429C0
	virtual void AttachPrimitive(const FLightPrimitiveInteraction& Interaction)
	{
		if(!Interaction.IsLightMapped())
		{
			Interaction.GetPrimitiveSceneInfo()->UpperSkyLightColor += Color;
			Interaction.GetPrimitiveSceneInfo()->LowerSkyLightColor += LowerColor;

			// Update the primitive's static meshes, to ensure they use the right version of the base pass shaders.
			Interaction.GetPrimitiveSceneInfo()->BeginDeferredUpdateStaticMeshes();
		}

		// PORT3240: the merged omni light of the single pass light environment is given to every attached primitive (also light-mapped ones).
		// PORT3240: FPrimitiveSceneInfo::OmniLightColor is an unaligned FLinearColor at +0xB4 (retail 0x10F42A83).
		Interaction.GetPrimitiveSceneInfo()->OmniLightColor = FLinearColor(OmniLightColor.X,OmniLightColor.Y,OmniLightColor.Z,OmniLightColor.W);
		Interaction.GetPrimitiveSceneInfo()->OmniLightDirection = OmniLightDirection;
	}
	// exe 0x10F42AE0: only the direction is cleared (that is what makes ProcessBasePassMesh stop using the omni light policy).
	virtual void DetachPrimitive(const FLightPrimitiveInteraction& Interaction)
	{
		Interaction.GetPrimitiveSceneInfo()->OmniLightDirection = FVector(0,0,0);

		if(!Interaction.IsLightMapped())
		{
			Interaction.GetPrimitiveSceneInfo()->UpperSkyLightColor -= Color;
			Interaction.GetPrimitiveSceneInfo()->LowerSkyLightColor -= LowerColor;

			// Update the primitive's static meshes, to ensure they use the right version of the base pass shaders.
			Interaction.GetPrimitiveSceneInfo()->BeginDeferredUpdateStaticMeshes();
		}
	}
	virtual const FLightSceneDPGInfoInterface* GetDPGInfo(UINT DPGIndex) const
	{
		check(DPGIndex < SDPG_MAX_SceneRender);
		return this;
	}
	virtual FLightSceneDPGInfoInterface* GetDPGInfo(UINT DPGIndex)
	{
		check(DPGIndex < SDPG_MAX_SceneRender);
		return this;
	}
	/**
	* @return modulated shadow projection pixel shader for this light type
	*/
	virtual class FShadowProjectionPixelShaderInterface* GetModShadowProjPixelShader() const
	{
		return NULL;
	}

	/**
	* @return Branching PCF modulated shadow projection pixel shader for this light type
	*/
	virtual class FBranchingPCFProjectionPixelShaderInterface* GetBranchingPCFModProjPixelShader() const
	{
		return NULL;
	}

	/**
	* @return modulated shadow projection pixel shader for this light type
	*/
	virtual class FModShadowVolumePixelShader* GetModShadowVolumeShader() const
	{
		return NULL;
	}

	/**
	* @return modulated shadow projection bound shader state for this light type
	*/
	virtual FGlobalBoundShaderState* GetModShadowProjBoundShaderState() const
	{
		return &ModShadowProjBoundShaderState;
	}

#if SUPPORTS_VSM
	/**
	* @return VSM modulated shadow projection pixel shader for this light type
	*/
	virtual class FVSMModProjectionPixelShader* GetVSMModProjPixelShader() const
	{
		return NULL;
	}
	/**
	* @return VSM modulated shadow projection bound shader state for this light type
	*/
	virtual FBoundShaderStateRHIParamRef GetVSMModProjBoundShaderState() const
	{
		if (!IsValidRef(VSMModProjBoundShaderState))
		{
			DWORD Strides[MaxVertexElementCount];
			appMemzero(Strides, sizeof(Strides));
			Strides[0] = sizeof(FVector);

			TShaderMapRef<FModShadowProjectionVertexShader> ModShadowProjVertexShader(GetGlobalShaderMap());

			VSMModProjBoundShaderState = RHICreateBoundShaderState(GShadowFrustumVertexDeclaration.VertexDeclarationRHI, Strides, ModShadowProjVertexShader->GetVertexShader(), FPixelShaderRHIRef());
		}

		return VSMModProjBoundShaderState;
	}
#endif //#if SUPPORTS_VSM

	/**
	* @return PCF Branching modulated shadow projection bound shader state for this light type
	*/
	virtual FGlobalBoundShaderState* GetBranchingPCFModProjBoundShaderState() const
	{
		//allow the BPCF implementation to choose which of the loaded bound shader states should be used
		FGlobalBoundShaderState* CurrentBPCFBoundShaderState = ChooseBPCFBoundShaderState(ShadowFilterQuality, &ModBranchingPCFLowQualityBoundShaderState, 
			&ModBranchingPCFMediumQualityBoundShaderState, &ModBranchingPCFHighQualityBoundShaderState);

		return CurrentBPCFBoundShaderState;
	}


	/**
	* @return modulated shadow volume bound shader state for this light type
	*/
	virtual FBoundShaderStateRHIParamRef GetModShadowVolumeBoundShaderState() const
	{
		// PORT3240: retail 0x10F42C12..0x10F42C22 also recreates it when it was created for another shader platform
		if (!IsValidRef(ModShadowVolumeBoundShaderState) || ModShadowVolumeBoundShaderState.GetPlatform() != (INT)GRHIShaderPlatform)
		{
			DWORD Strides[MaxVertexElementCount];
			appMemzero(Strides, sizeof(Strides));
			Strides[0] = sizeof(FSimpleElementVertex);

			TShaderMapRef<FModShadowVolumeVertexShader> ModShadowVolumeVertexShader(GetGlobalShaderMap());
			
			ModShadowVolumeBoundShaderState = RHICreateBoundShaderState(GSimpleElementVertexDeclaration.VertexDeclarationRHI, Strides, ModShadowVolumeVertexShader->GetVertexShader(), FPixelShaderRHIRef());
		}

		return ModShadowVolumeBoundShaderState;
	}

	// FLightSceneDPGInfoInterface
	virtual UBOOL DrawStaticMeshes(
		const FSceneView* View,
		const FBitArray& StaticMeshVisibilityMap
		) const
	{
		return FALSE;
	}

	virtual ELightInteractionType AttachStaticMesh(const FLightSceneInfo* LightSceneInfo,FStaticMesh* Mesh)
	{
		return LIT_Uncached;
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
		return FALSE;
	}

private:

	/** The light color of the lower hemisphere of the sky light. */
	FLinearColor LowerColor;

	/** PORT3240: exe FSkyLightSceneInfo +520 / +532, copied from the component's OmniLightDirection / OmniLightColor (exe 0x10F426A0). */
	FVector OmniLightDirection;
	FVector4 OmniLightColor;
};

FLightSceneInfo* USkyLightComponent::CreateSceneInfo() const
{
	return new FSkyLightSceneInfo(this);
}

FVector4 USkyLightComponent::GetPosition() const
{
	return FVector4(0,0,1,0);
}

/**
* @return ELightComponentType for the light component class 
*/
ELightComponentType USkyLightComponent::GetLightType() const
{
	return LightType_Sky;
}

/**
 * Called when a property is being changed.
 *
 * @param PropertyThatChanged	Property that changed or NULL if unknown or multiple
 */
void  USkyLightComponent::PostEditChange(UProperty* PropertyThatChanged)
{
	Super::PostEditChange( PropertyThatChanged );
}

/**
 * Called after data has been serialized.
 */
void USkyLightComponent::PostLoad()
{
	Super::PostLoad();
}




