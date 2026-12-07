/*=============================================================================
	LightRendering.cpp: Light rendering implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "ScenePrivate.h"

/**
 * Helper function to encapsulate the logic for whether a light should be rendered,
 * which is needed in more than one place.
 * 
 */
static UBOOL ShouldRenderLight(const FVisibleLightInfo& VisibleLightInfo, UINT DPGIndex)
{
	// only render the light if it has visible primitives and is in the view frustum,
	// since only lights whose volumes are visible will contribute to the visible primitives.
	return VisibleLightInfo.DPGInfo[DPGIndex].bHasVisibleLitPrimitives && VisibleLightInfo.bInViewFrustum;
}

// PORT3240: retail FLightSceneInfo layout (ctor 0x11010CB0, AffectsPrimitive 0x1100FE70, RenderLightFunction 0x110C4150). The base class
// ends at +0x1F4 (directional 0x10F21C50 / point 0x10F30590 subclass members start at dword 125): four 24-byte FGlobalBoundShaderStates
// (+0x184 mod shadow projection, +0x19C/+0x1B4/+0x1CC branching PCF low/medium/high, ctor 0x1101104B..0x1101107B) and the 16-byte
// mod shadow volume bound shader state (+0x1E4, references zeroed at 0x11011080..0x1101108C).
static_assert( STRUCT_OFFSET(FLightSceneInfo,LightComponent) == 0x10, "PORT3240: retail FLightSceneInfo +0x10 LightComponent (0x11010CE8)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,WorldToLight) == 0x40, "PORT3240: retail FLightSceneInfo +0x40 WorldToLight (0x11010D3E)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,Id) == 0xF0, "PORT3240: retail FLightSceneInfo +0xF0 Id (0x11010DF0)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,LightFunction) == 0x100, "PORT3240: retail FLightSceneInfo +0x100 LightFunction (0x110C4193)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,LightFunctionBoundShaderState) == 0x104, "PORT3240: retail FLightSceneInfo +0x104 light function bound shader state (0x110C4529)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,LightType) == 0x118, "PORT3240: retail FLightSceneInfo +0x118 LightType (0x11010F01)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,MinShadowResolution) == 0x11C, "PORT3240: retail FLightSceneInfo +0x11C MinShadowResolution (0x11010F31)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,LevelName) == 0x124, "PORT3240: retail FLightSceneInfo +0x124 LevelName (0x11010F6E)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,ModShadowColor) == 0x150, "PORT3240: retail FLightSceneInfo +0x150 ModShadowColor (0x11010FBD)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,ModShadowFadeoutTime) == 0x160, "PORT3240: retail FLightSceneInfo +0x160 ModShadowFadeoutTime (0x11098040)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,LightEnvironments) == 0x168, "PORT3240: retail FLightSceneInfo +0x168 LightEnvironments (0x11010FFF)" );
#if !FINAL_RELEASE
static_assert( STRUCT_OFFSET(FLightSceneInfo,LightComponentStr) == 0x178, "PORT3240: retail FLightSceneInfo +0x178 LightComponentStr (0x1101102E); bWithinLightLOD is bit 0 of +0x174 (0x11011028)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,ModShadowProjBoundShaderState) == 0x184, "PORT3240: retail FLightSceneInfo +0x184 mod shadow projection bound shader state (0x1101104B)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,ModBranchingPCFLowQualityBoundShaderState) == 0x19C, "PORT3240: retail FLightSceneInfo +0x19C (0x1101105B)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,ModBranchingPCFMediumQualityBoundShaderState) == 0x1B4, "PORT3240: retail FLightSceneInfo +0x1B4 (0x1101106B)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,ModBranchingPCFHighQualityBoundShaderState) == 0x1CC, "PORT3240: retail FLightSceneInfo +0x1CC (0x1101107B)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,ModShadowVolumeBoundShaderState) == 0x1E4, "PORT3240: retail FLightSceneInfo +0x1E4 mod shadow volume bound shader state (0x11011080, 0x10F22F43)" );
static_assert( STRUCT_OFFSET(FLightSceneInfo,ModShadowVolumeBoundShaderState) + sizeof(FBoundShaderStateRHIRef) == 0x1F4, "PORT3240: retail FLightSceneInfo data ends at +0x1F4 (subclass members at dword 125)" );
#endif
static_assert( sizeof(FGlobalBoundShaderState) == 24, "PORT3240: retail FGlobalBoundShaderState is 24 bytes (ctor 0x10AA1420)" );
static_assert( STRUCT_OFFSET(FGlobalBoundShaderState,RecompileGroup) == 4 && STRUCT_OFFSET(FGlobalBoundShaderState,BoundShaderState) == 8, "PORT3240: retail FGlobalBoundShaderState +4 recompile group, +8 bound shader state (0x10AA96C0)" );

FLightSceneInfo::FLightSceneInfo(const ULightComponent* Component)
	: LightComponent(Component)
	, LightGuid(Component->LightGuid)
	, LightmapGuid(Component->LightmapGuid)
	, WorldToLight(Component->WorldToLight)
	, LightToWorld(Component->LightToWorld)
	, Position(Component->GetPosition())
	, Color(FLinearColor(Component->LightColor) * Component->Brightness)
	, LightingChannels(Component->LightingChannels)
	, StaticPrimitiveList(NULL)
	, DynamicPrimitiveList(NULL)
	, NumShadowVolumeInteractions(0)
	, Id(INDEX_NONE)
	, bProjectedShadows(Component->HasProjectedShadowing())
	, bStaticLighting(Component->HasStaticShadowing())
	, bStaticShadowing(Component->HasStaticShadowing())
	, bCastDynamicShadow(Component->CastShadows && Component->CastDynamicShadows)
	, bCastStaticShadow(Component->CastShadows && Component->CastStaticShadows)
	, bOnlyAffectSameAndSpecifiedLevels(Component->bOnlyAffectSameAndSpecifiedLevels)
	, bUseVolumes(Component->bUseVolumes)
	, bAffectsDefaultLightEnvironment(Component->bAffectsDefaultLightEnvironment)
	, LightType(Component->GetLightType())
	, LightShadowMode(Component->LightShadowMode)
	, ShadowProjectionTechnique(Component->ShadowProjectionTechnique)
	, ShadowFilterQuality(Component->ShadowFilterQuality)
	, MinShadowResolution(Component->MinShadowResolution)
	, MaxShadowResolution(Component->MaxShadowResolution)
	, LevelName(Component->GetOutermost()->GetFName())
	, OtherLevelsToAffect(Component->OtherLevelsToAffect)
	, ExclusionConvexVolumes(Component->ExclusionConvexVolumes)
	, InclusionConvexVolumes(Component->InclusionConvexVolumes)
	, ModShadowColor(Component->ModShadowColor)
	, ModShadowFadeoutTime(Component->ModShadowFadeoutTime)
	, ModShadowFadeoutExponent(Component->ModShadowFadeoutExponent)
	, bWithinLightLOD(GEngine->LightLOD >= Component->LightLODPriority)	// PORT3240: retail 0x11011018 (0x10CBFCB0)
	// PORT3240: retail 0x1101102E-0x1101103A leaves LightComponentStr (+0x178) empty (no owner/component name is built)
{
	if ( Component->Function && Component->Function->SourceMaterial && Component->Function->SourceMaterial->GetMaterial()->bUsedAsLightFunction )
	{
		LightFunctionScale = Component->Function->Scale;
		LightFunction = Component->Function->SourceMaterial->GetRenderProxy(FALSE);
	}
	else
	{
		LightFunction = NULL;
	}
}

void FLightSceneInfo::Detach()
{
	check(IsInRenderingThread());

	while(StaticPrimitiveList)
	{
		delete StaticPrimitiveList;
	};
	while(DynamicPrimitiveList)
	{
		delete DynamicPrimitiveList;
	};
	NumShadowVolumeInteractions = 0;
}

UBOOL FLightSceneInfo::AffectsLightEnvironment(const FLightEnvironmentSceneInfo* LightEnvironmentSceneInfo) const
{
	if(!LightEnvironmentSceneInfo && !bAffectsDefaultLightEnvironment)
	{
		return FALSE;
	}
	
	if(LightEnvironmentSceneInfo && !LightEnvironmentSceneInfo->Lights.Find(LightComponent))
	{
		return FALSE;
	}

	return TRUE;
}

UBOOL FLightSceneInfo::AffectsPrimitive(const FPrimitiveSceneInfoCompact& CompactPrimitiveSceneInfo) const
{
	// PORT3240: retail 0x1100FE7D - a light above the light LOD affects nothing.
	if(!bWithinLightLOD)
	{
		return FALSE;
	}

	// Prefetch the full primitive scene info while culling the primitive by bounds.
	PREFETCH(CompactPrimitiveSceneInfo.PrimitiveSceneInfo);

	// Check against the bounds first, since the contents of PrimitiveSceneInfo may not be in the cache yet.
	if(!AffectsBounds(CompactPrimitiveSceneInfo.Bounds))
	{
		return FALSE;
	}

	if(!CompactPrimitiveSceneInfo.bAcceptsLights)
	{
		return FALSE;
	}

	const FPrimitiveSceneInfo* PrimitiveSceneInfo = CompactPrimitiveSceneInfo.PrimitiveSceneInfo;

	if(!AffectsLightEnvironment(PrimitiveSceneInfo->LightEnvironmentSceneInfo))
	{
		return FALSE;
	}

	if( !LightingChannels.OverlapsWith( PrimitiveSceneInfo->LightingChannels ) )
	{
		return FALSE;
	}

	if( !PrimitiveSceneInfo->bAcceptsDynamicLights && !bStaticShadowing )
	{
		return FALSE;
	}

	// Check whether the package the primitive resides in is set to have self contained lighting.
	if(PrimitiveSceneInfo->bSelfContainedLighting && bStaticShadowing)
	{
		// Only allow interaction in the case of self contained lighting if both light and primitive are in the 
		// the same package/ level, aka share an outermost.
		if(LevelName != PrimitiveSceneInfo->LevelName)
		{
			return FALSE;
		}
	}

	if( bOnlyAffectSameAndSpecifiedLevels )
	{
		// Retrieve the FName of the light's and primtive's level.
		FName LightLevelName			= LevelName;
		FName PrimitiveLevelName		= PrimitiveSceneInfo->LevelName;
		UBOOL bShouldAffectPrimitive	= FALSE;

		// Check whether the light's level matches the primitives.
		if( LightLevelName == PrimitiveLevelName )
		{
			bShouldAffectPrimitive = TRUE;
		}
		// Check whether the primitve's level is in the OtherLevelsToAffect array.
		else
		{
			// Iterate over all levels and look for match.
			for( INT LevelIndex=0; LevelIndex<OtherLevelsToAffect.Num(); LevelIndex++ )
			{
				const FName& OtherLevelName = OtherLevelsToAffect(LevelIndex);
				if( OtherLevelName == PrimitiveLevelName )
				{
					// Match found, early out.
					bShouldAffectPrimitive = TRUE;
					break;
				}
			}
		}

		// Light should not affect primitive, early out.
		if( !bShouldAffectPrimitive )
		{
			return FALSE;
		}
	}

	// Use inclusion/ exclusion volumes to determine whether primitive is affected by light.
	if( bUseVolumes )
	{
		// Exclusion volumes have higher priority. Return FALSE if primitive intersects or is
		// encompassed by any exclusion volume.
		for( INT VolumeIndex=0; VolumeIndex<ExclusionConvexVolumes.Num(); VolumeIndex++ )
		{
			const FConvexVolume& ExclusionConvexVolume	= ExclusionConvexVolumes(VolumeIndex);
			if( ExclusionConvexVolume.IntersectBox( PrimitiveSceneInfo->Bounds.Origin, PrimitiveSceneInfo->Bounds.BoxExtent ) )
			{
				return FALSE;	
			}
		}

		// Check whether primitive intersects or is encompassed by any inclusion volume.
		UBOOL bIntersectsInclusionVolume = FALSE;
		for( INT VolumeIndex=0; VolumeIndex<InclusionConvexVolumes.Num(); VolumeIndex++ )
		{
			const FConvexVolume& InclusionConvexVolume	= InclusionConvexVolumes(VolumeIndex);
			if( InclusionConvexVolume.IntersectBox( PrimitiveSceneInfo->Bounds.Origin, PrimitiveSceneInfo->Bounds.BoxExtent ) )
			{
				bIntersectsInclusionVolume = TRUE;
				break;
			}
		}
		// No interaction unless there is intersection or there are no inclusion volumes, in which case
		// we assume that the whole world is included unless explicitly excluded.
		if( !bIntersectsInclusionVolume && InclusionConvexVolumes.Num() )
		{
			return FALSE;
		}
	}

	return TRUE;
}

ELightInteractionType FMeshLightingDrawingPolicyFactory::AddStaticMesh(FScene* Scene,FStaticMesh* StaticMesh,FLightSceneInfo* Light)
{
	if(!StaticMesh->IsTranslucent() && !StaticMesh->IsDistortion())
	{
		// Don't draw the light on the mesh if it's unlit.
		const FMaterial* const Material = StaticMesh->MaterialRenderProxy->GetMaterial();
		if(Material->GetLightingModel() != MLM_Unlit)
		{
			return Light->GetDPGInfo(StaticMesh->DepthPriorityGroup)->AttachStaticMesh(Light,StaticMesh);
		}
	}

	return LIT_CachedIrrelevant;
}

UBOOL FMeshLightingDrawingPolicyFactory::DrawDynamicMesh(
	const FSceneView* View,
	const FLightSceneInfo* Light,
	const FMeshElement& Mesh,
	UBOOL bBackFace,
	UBOOL bPreFog,
	const FPrimitiveSceneInfo* PrimitiveSceneInfo,
	FHitProxyId HitProxyId
	)
{
	if(!Mesh.IsTranslucent() && !Mesh.IsDistortion())
	{
		// Don't draw the light on the mesh if it's unlit.
		const FMaterial* const Material = Mesh.MaterialRenderProxy->GetMaterial();
		if(!IsTranslucentBlendMode(Material->GetBlendMode()) && Material->GetLightingModel() != MLM_Unlit)
		{
			// Draw the light's effect on the primitive.
			return Light->GetDPGInfo(Mesh.DepthPriorityGroup)->DrawDynamicMesh(
				View,
				Light,
				Mesh,
				bBackFace,
				bPreFog,
				PrimitiveSceneInfo,
				HitProxyId
				);
		}
	}

	return FALSE;
}


UBOOL FSceneRenderer::RenderLights(UINT DPGIndex)
{
	UBOOL bSceneColorDirty = FALSE;
	UBOOL bStencilBufferDirty = FALSE;	// The stencil buffer should've been cleared to 0 already

	// Draw each light.
	for(TSparseArray<FLightSceneInfo*>::TConstIterator LightIt(Scene->Lights);LightIt;++LightIt)
	{
		const FLightSceneInfo* LightSceneInfo = *LightIt;
		const INT LightId = LightIt.GetIndex();

		const UBOOL bIsLightBlack =
			Square(LightSceneInfo->Color.R) < DELTA &&
			Square(LightSceneInfo->Color.G) < DELTA &&
			Square(LightSceneInfo->Color.B) < DELTA;

		// Nothing to do for black lights as modulated shadows are rendered independently.
		if( bIsLightBlack )
		{
			continue;
		}

		// Check if the light is visible in any of the views.
		UBOOL bLightIsVisibleInAnyView = FALSE;
		for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
		{
			if (ShouldRenderLight(Views(ViewIndex).VisibleLightInfos(LightId), DPGIndex))
			{
				bLightIsVisibleInAnyView = TRUE;
				break;
			}
		}

#if PORT3240_TESTHOOKS
		if( bLightIsVisibleInAnyView )	// PORT3240 TEMP OCCDIAG: which dynamic lights render light passes
		{
			static INT bDiag = -1; if( bDiag < 0 ) bDiag = ParseParam(appCmdLine(),TEXT("OCCDIAG")) ? 1 : 0;
			static INT DiagFrame = 0; static UINT LastFrame = 0;
			{ extern volatile LONG GPort3240FrameTrace; if( GPort3240FrameTrace == 1 ) debugf(TEXT("FRAMETRACE light %s"), LightSceneInfo->LightComponent ? *LightSceneInfo->LightComponent->GetPathName() : TEXT("?")); }
			if( bDiag && Views.Num() > 0 )
			{
				const FVisibleLightInfo& VLI = Views(0).VisibleLightInfos(LightId);
				if( (DiagFrame++ % 4000) < 8 )
				{
					const ULightComponent* LC = LightSceneInfo->LightComponent;
					debugf(TEXT("OCCDIAG light %s type %d owner %s dynlit %d static %d shadowmode %d"), LightSceneInfo->GetLightName(), (INT)LightSceneInfo->LightType,
						LC ? *LC->GetPathName() : TEXT("None"), VLI.DPGInfo[DPGIndex].VisibleDynamicLitPrimitives.Num(), LightSceneInfo->bStaticShadowing, (INT)LightSceneInfo->LightShadowMode);
					for( INT i=0; i<Min(4,VLI.DPGInfo[DPGIndex].VisibleDynamicLitPrimitives.Num()); i++ )
					{
						const FPrimitiveSceneInfo* P = VLI.DPGInfo[DPGIndex].VisibleDynamicLitPrimitives(i);
						debugf(TEXT("OCCDIAG    prim %s owner %s"), P->Component ? *P->Component->GetName() : TEXT("?"), P->Owner ? *P->Owner->GetName() : TEXT("None"));
					}
				}
			}
		}
#endif
		if(bLightIsVisibleInAnyView)
		{
			UBOOL bUseAttenuationBuffer = FALSE;
			UBOOL bUseStencilBuffer = FALSE;
			UBOOL bSavedRawSceneColor = FALSE;

			SCOPED_DRAW_EVENT(EventLightPass)(DEC_SCENE_ITEMS,TEXT("Light Pass %s"),LightSceneInfo->GetLightName());

			// Check for a need to use the attenuation buffer
			const UBOOL bDrawShadows =	(ViewFamily.ShowFlags & SHOW_DynamicShadows) 
									&&	GSystemSettings.bAllowDynamicShadows	// PORT3240: retail 0x11011918 reads the game thread setting (0x123DA2CC), not RenderThreadSettings
									&&	LightSceneInfo->LightShadowMode != LightShadow_Modulate;
			if(bDrawShadows)
			{
				// Render non-modulated projected shadows to the attenuation buffer.
				bUseAttenuationBuffer |= CheckForProjectedShadows( LightSceneInfo, DPGIndex );

				// Render shadow volumes to the scene depth stencil buffer.
				bUseStencilBuffer |= CheckForShadowVolumes( LightSceneInfo, DPGIndex );
			}

			// Render light function to the attenuation buffer.
			bUseAttenuationBuffer |= CheckForLightFunction( LightSceneInfo, DPGIndex );

			if (bUseAttenuationBuffer)
			{
				if (bSceneColorDirty)
				{
					// Save the color buffer
					GSceneRenderTargets.SaveSceneColorRaw();
					bSavedRawSceneColor = TRUE;
				}

				// Clear the light attenuation surface to white.
				GSceneRenderTargets.BeginRenderingLightAttenuation();
				RHIClear(TRUE,FLinearColor::White,FALSE,0,FALSE,0);
				
				if(bDrawShadows)
				{
					// Render non-modulated projected shadows to the attenuation buffer.
					RenderProjectedShadows( LightSceneInfo, DPGIndex );
				}
			}

			if (bUseStencilBuffer && bDrawShadows)
			{
				// Render shadow volumes to the scene depth stencil buffer.
				bStencilBufferDirty |= RenderShadowVolumes( LightSceneInfo, DPGIndex );
			}
	
			if (bUseAttenuationBuffer)
			{
				// Render light function to the attenuation buffer.
				RenderLightFunction( LightSceneInfo, DPGIndex );

				// Resolve light attenuation buffer
				GSceneRenderTargets.FinishRenderingLightAttenuation();
			}

			GSceneRenderTargets.SetLightAttenuationMode(bUseAttenuationBuffer);

			// Rendering the light pass to the scene color buffer.

			if( bSavedRawSceneColor )
			{
				GSceneRenderTargets.RestoreSceneColorRaw();
				GSceneRenderTargets.BeginRenderingSceneColor(FALSE);
			}
			else
			{
				GSceneRenderTargets.BeginRenderingSceneColor(bUseAttenuationBuffer);
			}

			// Render the light to the scene color buffer, conditionally using the attenuation buffer or a 1x1 white texture as input 
			bSceneColorDirty |= RenderLight( LightSceneInfo, DPGIndex );

			// Do not resolve to scene color texture, this is done lazily,
			// unless the light contribution was manually blended, in which case the next lighting pass will need 
			// this pass's lighting in the scene color texture.
			GSceneRenderTargets.FinishRenderingSceneColor(!CanBlendWithFPRenderTarget(GRHIShaderPlatform));

			// PORT3240: retail 0x11011A93..0x11011AC8 clears the stencil buffer right after the light pass that wrote shadow volumes into it
			// (inside the pass's draw event), not before the next visible light, so the last light also leaves it cleared.
			if(bStencilBufferDirty)
			{
				GSceneRenderTargets.BeginRenderingShadowVolumes();
				RHIClear(FALSE,FLinearColor::Black,FALSE,0,TRUE,0);
				GSceneRenderTargets.FinishRenderingShadowVolumes();

				bStencilBufferDirty = FALSE;
			}
		}
	}

	// Restore the default mode
	GSceneRenderTargets.SetLightAttenuationMode(TRUE);

	return bSceneColorDirty;
}

/**
 * Used by RenderLights to render a light to the scene color buffer.
 *
 * @param LightSceneInfo Represents the current light
 * @param LightIndex The light's index into FScene::Lights
 * @return TRUE if anything got rendered
 */
UBOOL FSceneRenderer::RenderLight( const FLightSceneInfo* LightSceneInfo, UINT DPGIndex )
{
	SCOPE_CYCLE_COUNTER(STAT_LightingDrawTime);
	SCOPED_DRAW_EVENT(EventRenderLight)(DEC_SCENE_ITEMS,TEXT("Light"));

#if XBOX
	// Add an additional -0.0001f depth bias, to avoid z-fighting.
	// The Xbox shader compiler can generate slightly different vertex positions.
	extern FLOAT GDepthBiasOffset;
	GDepthBiasOffset = -0.0001f;
#endif

	UBOOL bDirty = FALSE;
	for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
	{
		SCOPED_DRAW_EVENT(EventView)(DEC_SCENE_ITEMS,TEXT("View%d"),ViewIndex);

		const FViewInfo& View = Views(ViewIndex);
		const FVisibleLightInfo& VisibleLightInfo = View.VisibleLightInfos(LightSceneInfo->Id);

		if( ShouldRenderLight(VisibleLightInfo, DPGIndex) )
		{
			// Set the device viewport for the view.
			RHISetViewport(View.RenderTargetX,View.RenderTargetY,0.0f,View.RenderTargetX + View.RenderTargetSizeX,View.RenderTargetY + View.RenderTargetSizeY,1.0f);
			RHISetViewParameters(&View, View.ViewProjectionMatrix, View.ViewOrigin );

			// Set the light's scissor rectangle.
			LightSceneInfo->SetScissorRect(&View);

			if (CanBlendWithFPRenderTarget(GRHIShaderPlatform))
			{
				// Additive blending, depth tests, no depth writes.
				RHISetBlendState(TStaticBlendState<BO_Add,BF_One,BF_One,BO_Add,BF_Zero,BF_One>::GetRHI());
			}
			else
			{
				// Blending will be done in the lighting shader
				RHISetBlendState(TStaticBlendState<>::GetRHI());
			}
			
			RHISetDepthState(TStaticDepthState<FALSE,CF_LessEqual>::GetRHI());
			RHISetStencilState(TStaticStencilState<TRUE,CF_Equal>::GetRHI());

			// Draw the light's effect on static meshes.
			bDirty |= LightSceneInfo->GetDPGInfo(DPGIndex)->DrawStaticMeshes(&View,View.StaticMeshVisibilityMap);

			// Draw the light's effect on dynamic meshes.
			{
				TDynamicPrimitiveDrawer<FMeshLightingDrawingPolicyFactory> Drawer(&View,DPGIndex,LightSceneInfo,TRUE);
				for(INT PrimitiveIndex = 0;PrimitiveIndex < VisibleLightInfo.DPGInfo[DPGIndex].VisibleDynamicLitPrimitives.Num();PrimitiveIndex++)
				{
					const FPrimitiveSceneInfo* PrimitiveSceneInfo = VisibleLightInfo.DPGInfo[DPGIndex].VisibleDynamicLitPrimitives(PrimitiveIndex);
					if(View.PrimitiveVisibilityMap(PrimitiveSceneInfo->Id))
					{
						Drawer.SetPrimitive(PrimitiveSceneInfo);
						PrimitiveSceneInfo->Proxy->DrawDynamicElements(&Drawer,&View,DPGIndex);
					}
				}

				// Render decals for visible primitives affected by this light.
				for(INT PrimitiveIndex = 0;PrimitiveIndex < VisibleLightInfo.DPGInfo[DPGIndex].VisibleLitDecalPrimitives.Num();PrimitiveIndex++)
				{
					const FPrimitiveSceneInfo* PrimitiveSceneInfo = VisibleLightInfo.DPGInfo[DPGIndex].VisibleLitDecalPrimitives(PrimitiveIndex);
					if(View.PrimitiveVisibilityMap(PrimitiveSceneInfo->Id))
					{
						Drawer.SetPrimitive(PrimitiveSceneInfo);
						PrimitiveSceneInfo->Proxy->DrawLitDecalElements(&Drawer,&View,DPGIndex,TRUE);
					}
				}
				bDirty |= Drawer.IsDirty();
			}

			// Reset the scissor rectangle and stencil state.
			RHISetScissorRect(FALSE,0,0,0,0);
			RHISetDepthBoundsTest( FALSE, 0.0f, 1.0f);
			RHISetStencilState(TStaticStencilState<>::GetRHI());
		}
	}
#if XBOX
	extern FLOAT GDepthBiasOffset;
	GDepthBiasOffset = 0.0f;
#endif
	return bDirty;
}

UBOOL FSceneRenderer::RenderModulatedShadows(UINT DPGIndex)
{
	SCOPE_CYCLE_COUNTER(STAT_ModulatedShadowDrawTime);
	SCOPED_DRAW_EVENT(EventRenderModShadow)(DEC_SCENE_ITEMS,TEXT("ModShadow"));

	UBOOL bSceneColorDirty = FALSE;
	
	// We just assume that the stencil buffer was left dirty by RenderLights.
	// PORT3240: retail 0x110105B9 starts this TRUE and never clears it or the stencil buffer here (RenderLights leaves the stencil buffer
	// cleared, 0x11011A93), so every modulated light with shadow volumes attenuates them.
	UBOOL bStencilBufferDirty = TRUE;

	// Draw each light.
	for(INT LightIndex=0; LightIndex<VisibleShadowCastingLightInfos.Num(); LightIndex++ )
	{
		const FLightSceneInfo* LightSceneInfo = VisibleShadowCastingLightInfos(LightIndex);
		
		// Only look at lights using modulated shadows.
		if( LightSceneInfo->LightShadowMode == LightShadow_Modulate )
		{
			UBOOL bUseStencilBuffer = CheckForShadowVolumes( LightSceneInfo, DPGIndex );

			// Render modulated projected shadows to scene color buffer.
			GSceneRenderTargets.BeginRenderingSceneColor(FALSE);
			bSceneColorDirty |= RenderProjectedShadows( LightSceneInfo, DPGIndex );
			GSceneRenderTargets.FinishRenderingSceneColor(FALSE);

			// Modulate the attenuated shadow volumes with the scene color buffer.
			if(bUseStencilBuffer)
			{
				// Render shadow volumes to the scene depth stencil buffer.
				bStencilBufferDirty |= RenderShadowVolumes(LightSceneInfo,DPGIndex);

				//Set Scene Color as the render target even if no shadow volumes were rendered, 
				//because the current color buffer may have been set to something else in RenderShadowVolumes
				GSceneRenderTargets.BeginRenderingSceneColor(FALSE);

				if(bStencilBufferDirty)
				{
					// Render attenuated shadows to light attenuation target
					bSceneColorDirty |= AttenuateShadowVolumes( LightSceneInfo );
					GSceneRenderTargets.FinishRenderingSceneColor(FALSE);
				}
			}
		}
	}	
	return bSceneColorDirty;
}
