/*=============================================================================
	SceneRendering.cpp: Scene rendering.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "ScenePrivate.h"
#include "UnProfiler.h"

/*-----------------------------------------------------------------------------
	Globals
-----------------------------------------------------------------------------*/

/**
	This debug variable is toggled by the 'toggleocclusion' console command.
	Turning it on will still issue all queries but ignore the results, which
	makes it possible to analyze those queries in NvPerfHUD. It will also
	stabilize the succession of draw calls in a paused game.
*/
UBOOL GIgnoreAllOcclusionQueries = FALSE;
#if PORT3240_TESTHOOKS
INT GPort3240OccResults[3] = {0,0,0}; // PORT3240 TEMP OCCDIAG: visible / occluded / no-result
#endif

/**
	TTP_ID_63216 fix
	Global variable used to ignore occlusion queries in next FSceneRenderer::InitViews() 
	call (it is set back to FALSE inside that function).	
*/
UBOOL GOneTimeIgnoreAllOcclusionQueries = FALSE;

/**
	This debug variable is set by the 'FullMotionBlur [N]' console command.
	Setting N to -1 or leaving it blank will make the Motion Blur effect use the
	default setting (whatever the game chooses).
	N = 0 forces FullMotionBlur off.
	N = 1 forces FullMotionBlur on.
 */
INT GMotionBlurFullMotionBlur = -1;

/*-----------------------------------------------------------------------------
	FViewInfo
-----------------------------------------------------------------------------*/

/*
 * PORT3240: retail FViewInfo layout (2048 bytes: FSceneRenderer ctor 0x10F97036 / 0x10F97305, ctor 0x10F920D0, InitViews 0x10F903A0,
 * Render 0x10F95C30, RenderTranslucency 0x110BC3D0). FSceneView (0x338 bytes) now has retail's layout (checked in Scene.cpp), so FViewInfo's
 * members are checked at their absolute retail offsets.
 */
#define PORT3240_CHECK_VIEWINFO(Member,RetailOffset) \
	static_assert( STRUCT_OFFSET(FViewInfo,Member) == RetailOffset, "PORT3240: FViewInfo::" #Member " is not at retail +" #RetailOffset );
static_assert( STRUCT_OFFSET(FViewInfo,ShadowVisibilityMap) == 0x338, "PORT3240: retail FViewInfo members start at +0x338 (end of FSceneView)" );
PORT3240_CHECK_VIEWINFO(PrimitiveViewRelevanceMap,880)		// 0x10F90F36
PORT3240_CHECK_VIEWINFO(StaticMeshVisibilityMap,892)			// 0x10F90FB9
PORT3240_CHECK_VIEWINFO(VisibleDynamicPrimitives,976)			// 0x10F91002
PORT3240_CHECK_VIEWINFO(DecalPrimSet,1000)						// 0x10F910C7
PORT3240_CHECK_VIEWINFO(TranslucentPrimSet,1048)				// 0x110BC462
PORT3240_CHECK_VIEWINFO(DistortionPrimSet,1144)					// 0x10F921F0
PORT3240_CHECK_VIEWINFO(VisibleLightInfos,1192)					// 0x10F912A8
PORT3240_CHECK_VIEWINFO(BatchedViewElements,1204)				// 0x10F9557F (stride 80)
PORT3240_CHECK_VIEWINFO(ViewMeshElements,1524)					// 0x10F92240
PORT3240_CHECK_VIEWINFO(DynamicResources,1576)					// 0x10F9224F (bHasTranslucent/DistortionViewMeshElements bits at +1572, 0x110BC47D)
PORT3240_CHECK_VIEWINFO(FogMinHeight,1588)						// 0x10F924DA
PORT3240_CHECK_VIEWINFO(FogExtinctionDistance,1636)				// 0x10F92519
PORT3240_CHECK_VIEWINFO(FogInScattering,1652)					// 0x10F924F0
PORT3240_CHECK_VIEWINFO(FogStartDistance,1716)					// 0x10F924E2
PORT3240_CHECK_VIEWINFO(bRequiresVelocities,1732)				// 0x10F92277 (bRequiresPrevTransforms bit 0 of +1736)
PORT3240_CHECK_VIEWINFO(bIgnoreOcclusionQueries,1740)			// 0x10F9227D
PORT3240_CHECK_VIEWINFO(bDisableQuerySubmissions,1744)			// 0x10F92283 (bSkipFog bit 0 of +1748)
PORT3240_CHECK_VIEWINFO(PrevViewRotationProjMatrix,1760)		// 0x10F909C3
PORT3240_CHECK_VIEWINFO(PrevViewOrigin,1824)					// 0x10F909CB
PORT3240_CHECK_VIEWINFO(MotionBlurParameters,1836)				// 0x10F92289
PORT3240_CHECK_VIEWINFO(PostProcessSceneProxies,1856)			// 0x10F926B9
PORT3240_CHECK_VIEWINFO(NumVisibleStaticMeshElements,1868)		// 0x10F90FCC
PORT3240_CHECK_VIEWINFO(NumVisibleDynamicPrimitives,1872)		// 0x10F9105B
PORT3240_CHECK_VIEWINFO(IndividualOcclusionQueries,1876)		// 0x10F922EF
PORT3240_CHECK_VIEWINFO(GroupedOcclusionQueries,1916)			// 0x10F92305
PORT3240_CHECK_VIEWINFO(DPGSceneTextureUsage,1956)				// 0x10F91173 / 0x10F95E74 / 0x110BC4D7
#undef PORT3240_CHECK_VIEWINFO
static_assert( sizeof(FViewInfo::FDPGSceneTextureUsage) == 16, "PORT3240: retail per-DPG scene texture usage entry is 16 bytes (0x10F91173)" );
static_assert( sizeof(FViewInfo) == 2048, "PORT3240: retail FViewInfo is 2048 bytes (0x10F97036)" );
static_assert( sizeof(FBatchedElements) == 80, "PORT3240: retail FBatchedElements is 80 bytes (ctor 0x10CB6840, FViewInfo stride 0x50)" );
static_assert( sizeof(FMotionBlurParameters) == 20, "PORT3240: retail FMotionBlurParameters +1836..+1855 (0x10F92289..0x10F922C1)" );
static_assert( sizeof(FOcclusionQueryBatcher) == 40, "PORT3240: retail FOcclusionQueryBatcher is 40 bytes (+1876 / +1916)" );

/** 
 * Initialization constructor. Passes all parameters to FSceneView constructor
 */
FViewInfo::FViewInfo(
	const FSceneViewFamily* InFamily,
	FSceneViewStateInterface* InState,
	FSynchronizedActorVisibilityHistory* InActorVisibilityHistory,
	const AActor* InViewActor,
	const UPostProcessChain* InPostProcessChain,
	const FPostProcessSettings* InPostProcessSettings,
	FViewElementDrawer* InDrawer,
	FLOAT InX,
	FLOAT InY,
	FLOAT InSizeX,
	FLOAT InSizeY,
	const FMatrix& InViewMatrix,
	const FMatrix& InProjectionMatrix,
	const FLinearColor& InBackgroundColor,
	const FLinearColor& InOverlayColor,
	const FLinearColor& InColorScale,
	const TArray<FPrimitiveSceneInfo*>& InHiddenPrimitives,
	FLOAT InLODDistanceFactor
	)
	:	FSceneView(
			InFamily,
			InState,
			InActorVisibilityHistory,
			InViewActor,
			InPostProcessChain,
			InPostProcessSettings,
			InDrawer,
			InX,
			InY,
			InSizeX,
			InSizeY,
			InViewMatrix,
			InProjectionMatrix,
			InBackgroundColor,
			InOverlayColor,
			InColorScale,
			InHiddenPrimitives,
			InLODDistanceFactor
			)
	,	bRequiresVelocities( FALSE )
	,	bRequiresPrevTransforms( FALSE )
	,	PORT3240_UnknownViewFlag( FALSE )
	,	bIgnoreOcclusionQueries( FALSE )
	,	bDisableQuerySubmissions( FALSE )
	,	bSkipFog( FALSE )
	,	NumVisibleStaticMeshElements(0)
	,	NumVisibleDynamicPrimitives(0)
	,	IndividualOcclusionQueries((FSceneViewState*)InState,1)
	,	GroupedOcclusionQueries((FSceneViewState*)InState,FOcclusionQueryBatcher::OccludedPrimitiveQueryBatchSize)
{
	// PORT3240: retail 0x10F92392..0x10F9248A set both previous-frame matrices to identity: FSceneView::PrevViewProjMatrix (+0xC0) and
	// PrevViewRotationProjMatrix (+1760).
	PrevViewProjMatrix.SetIdentity();
	PrevViewRotationProjMatrix.SetIdentity();
	// PORT3240: retail 0x10F920D0 / 0x10F94310 zero the previous view origin (FViewInfo +1824..+1832); it is only filled from the view
	// state in the FSceneRenderer constructor.
	PrevViewOrigin = FVector(0.0f,0.0f,0.0f);
	// PORT3240: retail 0x10F92315..0x10F92387 zero the per-DPG scene texture usage flags (+0x7A4..+0x7F3)
	appMemzero(DPGSceneTextureUsage, sizeof(DPGSceneTextureUsage));

	// Clear fog constants.
	for(INT LayerIndex = 0; LayerIndex < ARRAY_COUNT(FogDistanceScale); LayerIndex++)
	{
		FogMinHeight[LayerIndex] = FogMaxHeight[LayerIndex] = FogDistanceScale[LayerIndex] = 0.0f;
		FogStartDistance[LayerIndex] = 0.f;
		FogInScattering[LayerIndex] = FLinearColor::Black;
		FogExtinctionDistance[LayerIndex] = FLT_MAX;
	}
}

/** 
 * Initialization constructor. 
 * @param InView - copy to init with
 */
FViewInfo::FViewInfo(const FSceneView* InView)
	:	FSceneView(*InView)
	,	bHasTranslucentViewMeshElements( 0 )
	,	bHasDistortionViewMeshElements( 0 )
	,	bRequiresVelocities( FALSE )
	,	bRequiresPrevTransforms( FALSE )
	,	PORT3240_UnknownViewFlag( FALSE )	// PORT3240: retail 0x10F92261 clears +0x6C8 bits 0 and 1
	// PORT3240: retail 0x10F9227D / 0x10F92283 clear both occlusion flags (+0x6CC, +0x6D0) in this constructor too. InitViews only ever
	// sets them TRUE (0x10F90448), so left uninitialized they kept heap garbage: no occlusion query was issued and every primitive in
	// the frustum counted as unoccluded (city frame rate collapsed, worst with the Lunarite draw distance).
	,	bIgnoreOcclusionQueries( FALSE )
	,	bDisableQuerySubmissions( FALSE )
	,	bSkipFog( FALSE )	// PORT3240: retail 0x10F92268
	,	NumVisibleStaticMeshElements(0)
	,	NumVisibleDynamicPrimitives(0)
	,	IndividualOcclusionQueries((FSceneViewState*)InView->State,1)
	,	GroupedOcclusionQueries((FSceneViewState*)InView->State,FOcclusionQueryBatcher::OccludedPrimitiveQueryBatchSize)
{
	// PORT3240: retail 0x10F92392..0x10F9248A set both previous-frame matrices to identity: FSceneView::PrevViewProjMatrix (+0xC0) and
	// PrevViewRotationProjMatrix (+1760).
	PrevViewProjMatrix.SetIdentity();
	PrevViewRotationProjMatrix.SetIdentity();
	// PORT3240: retail 0x10F920D0 / 0x10F94310 zero the previous view origin (FViewInfo +1824..+1832); it is only filled from the view
	// state in the FSceneRenderer constructor.
	PrevViewOrigin = FVector(0.0f,0.0f,0.0f);
	// PORT3240: retail 0x10F92315..0x10F92387 zero the per-DPG scene texture usage flags (+0x7A4..+0x7F3)
	appMemzero(DPGSceneTextureUsage, sizeof(DPGSceneTextureUsage));

	// Clear fog constants.
	for(INT LayerIndex = 0; LayerIndex < ARRAY_COUNT(FogDistanceScale); LayerIndex++)
	{
		FogMinHeight[LayerIndex] = FogMaxHeight[LayerIndex] = FogDistanceScale[LayerIndex] = 0.0f;
		FogStartDistance[LayerIndex] = 0.f;
		FogInScattering[LayerIndex] = FLinearColor::Black;
		FogExtinctionDistance[LayerIndex] = FLT_MAX;
	}

#if PORT3240_TESTHOOKS
	{	// TEMP diag (-UIDRAWDIAG): post process chain of each view
		static INT DiagCount = 0; static UBOOL bDiag = ParseParam(appCmdLine(),TEXT("UIDRAWDIAG"));
		if( bDiag && PostProcessChain && (DiagCount++ % 300) == 0 )
		{
			debugf(TEXT("PPDIAG chain %s effects %d settings %d"), PostProcessChain ? *PostProcessChain->GetPathName() : TEXT("NULL"), PostProcessChain ? PostProcessChain->Effects.Num() : -1, PostProcessSettings != NULL);
			for( INT i = 0; PostProcessChain && i < PostProcessChain->Effects.Num(); i++ )
			{
				UPostProcessEffect* E = PostProcessChain->Effects(i);
				debugf(TEXT("PPDIAG   %s shown %d worldsettings %d ingame %d showflags %08X%08X"), E ? *E->GetFullName() : TEXT("None"), E ? (INT)E->IsShown(InView) : -1, E ? (INT)E->bUseWorldSettings : -1, E ? (INT)E->bShowInGame : -1, (DWORD)(InView->Family->ShowFlags>>32), (DWORD)InView->Family->ShowFlags);
			}
		}
	}
#endif
	if( PostProcessChain )
	{
		// create render proxies for any post process effects in this view
		for( INT EffectIdx=0; EffectIdx < PostProcessChain->Effects.Num(); EffectIdx++ )
		{
			UPostProcessEffect* Effect = PostProcessChain->Effects(EffectIdx);
			// only add a render proxy if the effect is enabled
			if( Effect && Effect->IsShown(InView) )
			{
				FPostProcessSceneProxy* PostProcessSceneProxy = Effect->CreateSceneProxy(
					PostProcessSettings && Effect->bUseWorldSettings ? PostProcessSettings : NULL
					);
				if( PostProcessSceneProxy )
				{
					PostProcessSceneProxies.AddRawItem(PostProcessSceneProxy);
					bRequiresVelocities = bRequiresVelocities || PostProcessSceneProxy->RequiresVelocities( MotionBlurParameters );
					// PORT3240: retail 0x10F926DD
					bRequiresPrevTransforms = bRequiresPrevTransforms || PostProcessSceneProxy->RequiresPrevTransforms( *this );
				}
			}
		}
		// PORT3240: retail 0x10F92727
		if( bRequiresVelocities )
		{
			bRequiresPrevTransforms = TRUE;
		}

		// Mark the final post-processing effect so that we can render it directly to the view render target.
		UINT DPGIndex = SDPG_PostProcess;
		INT FinalIdx = -1;
		for( INT ProxyIdx=0; ProxyIdx < PostProcessSceneProxies.Num(); ProxyIdx++ )
		{
			if( PostProcessSceneProxies(ProxyIdx).GetDepthPriorityGroup() == DPGIndex )
			{
				FinalIdx = ProxyIdx;
				PostProcessSceneProxies(FinalIdx).TerminatesPostProcessChain( FALSE );
			}
		}
		if (FinalIdx != -1)
		{
			PostProcessSceneProxies(FinalIdx).TerminatesPostProcessChain( TRUE );
		}
	}
}

/** 
 * Destructor. 
 */
FViewInfo::~FViewInfo()
{
	for(INT ResourceIndex = 0;ResourceIndex < DynamicResources.Num();ResourceIndex++)
	{
		DynamicResources(ResourceIndex)->ReleasePrimitiveResource();
	}
}

/** 
 * Initializes the dynamic resources used by this view's elements. 
 */
void FViewInfo::InitDynamicResources()
{
	for(INT ResourceIndex = 0;ResourceIndex < DynamicResources.Num();ResourceIndex++)
	{
		DynamicResources(ResourceIndex)->InitPrimitiveResource();
	}
}


/*-----------------------------------------------------------------------------
FSceneRenderer
-----------------------------------------------------------------------------*/

FSceneRenderer::FSceneRenderer(const FSceneViewFamily* InViewFamily,FHitProxyConsumer* HitProxyConsumer,const FMatrix& InCanvasTransform)
:	Scene(InViewFamily->Scene ? (FScene*)InViewFamily->Scene->GetRenderScene() : NULL)
,	ViewFamily(*InViewFamily)
,	CanvasTransform(InCanvasTransform)
{
	// Collect dynamic shadow stats if the view family has the appropriate container object.
	if( InViewFamily->DynamicShadowStats )
	{
		bShouldGatherDynamicShadowStats = TRUE;
	}
	else
	{
		bShouldGatherDynamicShadowStats = FALSE;
	}

	// Copy the individual views.
	Views.Empty(InViewFamily->Views.Num());
	for(INT ViewIndex = 0;ViewIndex < InViewFamily->Views.Num();ViewIndex++)
	{
		// Construct a FViewInfo with the FSceneView properties.
		FViewInfo* ViewInfo = new(Views) FViewInfo(InViewFamily->Views(ViewIndex));
		ViewFamily.Views(ViewIndex) = ViewInfo;
		ViewInfo->Family = &ViewFamily;

		// Batch the view's elements for later rendering.
		if(ViewInfo->Drawer)
		{
			FViewElementPDI ViewElementPDI(ViewInfo,HitProxyConsumer);
			ViewInfo->Drawer->Draw(ViewInfo,&ViewElementPDI);
		}
	}
	
	if(HitProxyConsumer)
	{
		// Set the hit proxies show flag.
		ViewFamily.ShowFlags |= SHOW_HitProxies;
	}

	// Calculate the screen extents of the view family.
	UBOOL bInitializedExtents = FALSE;
	FLOAT MinFamilyX = 0;
	FLOAT MinFamilyY = 0;
	FLOAT MaxFamilyX = 0;
	FLOAT MaxFamilyY = 0;
	for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
	{
		const FSceneView* View = &Views(ViewIndex);
		if(!bInitializedExtents)
		{
			MinFamilyX = View->X;
			MinFamilyY = View->Y;
			MaxFamilyX = View->X + View->SizeX;
			MaxFamilyY = View->Y + View->SizeY;
			bInitializedExtents = TRUE;
		}
		else
		{
			MinFamilyX = Min(MinFamilyX,View->X);
			MinFamilyY = Min(MinFamilyY,View->Y);
			MaxFamilyX = Max(MaxFamilyX,View->X + View->SizeX);
			MaxFamilyY = Max(MaxFamilyY,View->Y + View->SizeY);
		}
	}
	FamilySizeX = appTrunc(MaxFamilyX - MinFamilyX);
	FamilySizeY = appTrunc(MaxFamilyY - MinFamilyY);

	// Allocate the render target space to 
	check(bInitializedExtents);
	for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
	{
		FViewInfo& View = Views(ViewIndex);
		View.RenderTargetX = appTrunc(View.X);	// Huxley retail 0x10F97241: the view's own offset (no family-minimum subtraction), so a family
													// rendered without a resolve (UI mesh widget) lands at its screen position in scene color
		View.RenderTargetY = appTrunc(View.Y);
		View.RenderTargetSizeX = Min<INT>(appTrunc(View.SizeX),ViewFamily.RenderTarget->GetSizeX());
		View.RenderTargetSizeY = Min<INT>(appTrunc(View.SizeY),ViewFamily.RenderTarget->GetSizeY());

		// Set the vector used by shaders to convert projection-space coordinates to texture space.
		View.ScreenPositionScaleBias =
			FVector4(
				View.SizeX / GSceneRenderTargets.GetBufferSizeX() / +2.0f,
				View.SizeY / GSceneRenderTargets.GetBufferSizeY() / -2.0f,
				(View.SizeY / 2.0f + GPixelCenterOffset + View.RenderTargetY) / GSceneRenderTargets.GetBufferSizeY(),
				(View.SizeX / 2.0f + GPixelCenterOffset + View.RenderTargetX) / GSceneRenderTargets.GetBufferSizeX()
				);
	}

#if !FINAL_RELEASE && !SHIPPING_PC_GAME
	// copy off the requests
	// (I apologize for the const_cast, but didn't seem worth refactoring just for the freezerendering command)
	bHasRequestedToggleFreeze = const_cast<FRenderTarget*>(InViewFamily->RenderTarget)->HasToggleFreezeCommand();
#else
	bHasRequestedToggleFreeze = FALSE;
#endif

	// PORT3240: retail RenderPrePass (0x10F95924) draws the depth only pass and issues the occlusion queries (0x10F95B7D) whenever occlusion
	// testing is on, whatever the directional light map setting, and FSceneRenderer::Render has no later ConditionalBeginOcclusionTests.
	bUseDepthOnlyPass = TRUE;
}

/**
 * Helper structure for sorted shadow stats.
 */
struct FSortedShadowStats
{
	/** Light/ primitive interaction.												*/
	FLightPrimitiveInteraction* Interaction;
	/** Shadow stat.																*/
	FCombinedShadowStats		ShadowStat;
};

/** Comparison operator used by sort. Sorts by light and then by pass number.	*/
IMPLEMENT_COMPARE_CONSTREF( FSortedShadowStats, SceneRendering,	{ if( B.Interaction->GetLightId() == A.Interaction->GetLightId() ) { return A.ShadowStat.ShadowPassNumber - B.ShadowStat.ShadowPassNumber; } else { return A.Interaction->GetLightId() - B.Interaction->GetLightId(); } } )

/**
 * Destructor, stringifying stats if stats gathering was enabled. 
 */
FSceneRenderer::~FSceneRenderer()
{
#if STATS
	// Stringify stats.
	if( bShouldGatherDynamicShadowStats )
	{
		check(ViewFamily.DynamicShadowStats);

		// Move from TMap to TArray and sort shadow stats.
		TArray<FSortedShadowStats> SortedShadowStats;
		for( TMap<FLightPrimitiveInteraction*,FCombinedShadowStats>::TIterator It(InteractionToDynamicShadowStatsMap); It; ++It )
		{
			FSortedShadowStats SortedStat;
			SortedStat.Interaction	= It.Key();
			SortedStat.ShadowStat	= It.Value();
			SortedShadowStats.AddItem( SortedStat );
		}

		// Only sort if there is something to sort.
		if( SortedShadowStats.Num() )
		{
			Sort<USE_COMPARE_CONSTREF(FSortedShadowStats,SceneRendering)>( SortedShadowStats.GetTypedData(), SortedShadowStats.Num() );
		}

		const ULightComponent* PreviousLightComponent = NULL;

		// Iterate over sorted list and stringify entries.
		for( INT StatIndex=0; StatIndex<SortedShadowStats.Num(); StatIndex++ )
		{
			const FSortedShadowStats&	SortedStat		= SortedShadowStats(StatIndex);
			FLightPrimitiveInteraction* Interaction		= SortedStat.Interaction;
			const FCombinedShadowStats&	ShadowStat		= SortedStat.ShadowStat;
			const ULightComponent*		LightComponent	= Interaction->GetLight()->LightComponent;
			
			// Only emit light row if the light has changed.
			if( PreviousLightComponent != LightComponent )
			{
				PreviousLightComponent = LightComponent;
				FDynamicShadowStatsRow StatsRow;
				
				// Figure out light name and add it.
				FString	LightName;
				if( LightComponent->GetOwner() )
				{
					LightName = LightComponent->GetOwner()->GetName();
				}
				else
				{
					LightName = FString(TEXT("Ownerless ")) + LightComponent->GetClass()->GetName();
				}
				new(StatsRow.Columns) FString(*LightName);
				
				// Add radius information for pointlight derived classes.
				FString Radius;
				if( LightComponent->IsA(UPointLightComponent::StaticClass()) )
				{
					Radius = FString::Printf(TEXT("Radius: %i"),appTrunc(((UPointLightComponent*)LightComponent)->Radius));
				}
				new(StatsRow.Columns) FString(*Radius);

				// Empty column.
				new(StatsRow.Columns) FString(TEXT(""));

				// Empty column.
				new(StatsRow.Columns) FString(TEXT(""));

				// Class name.
				new(StatsRow.Columns) FString(LightComponent->GetClass()->GetName());

				// Fully qualified name.
				new(StatsRow.Columns) FString(*LightComponent->GetPathName().Replace(PLAYWORLD_PACKAGE_PREFIX,TEXT("")));

				// Add row.
				INT Index = ViewFamily.DynamicShadowStats->AddZeroed();
				(*ViewFamily.DynamicShadowStats)(Index) = StatsRow;
			}

			// Subjects
			for( INT SubjectIndex=0; SubjectIndex<ShadowStat.SubjectPrimitives.Num(); SubjectIndex++ )
			{
				const FPrimitiveSceneInfo*	PrimitiveSceneInfo	= ShadowStat.SubjectPrimitives(SubjectIndex);
				UPrimitiveComponent*		PrimitiveComponent	= PrimitiveSceneInfo->Component;
				FDynamicShadowStatsRow		StatsRow;

				// Empty column.
				new(StatsRow.Columns) FString(TEXT(""));

				// Figure out actor name and add it.
				FString	PrimitiveName;
				if( PrimitiveComponent->GetOwner() )
				{
					PrimitiveName = PrimitiveComponent->GetOwner()->GetName();
				}
				else if( PrimitiveComponent->IsA(UModelComponent::StaticClass()) )
				{
					PrimitiveName = FString(TEXT("BSP"));
				}
				else
				{
					PrimitiveName = FString(TEXT("Ownerless"));
				}
				new(StatsRow.Columns) FString(*PrimitiveName);

				// Shadow type.
				FString ShadowType;
				if( ShadowStat.ShadowResolution != INDEX_NONE )
				{
					ShadowType = FString::Printf(TEXT("Projected (Res: %i)"), ShadowStat.ShadowResolution);
				}
				else
				{
					ShadowType = TEXT("Volume");
				}
				new(StatsRow.Columns) FString(*ShadowType);

				// Shadow pass number.
				FString ShadowPassNumber = TEXT("");
				if( ShadowStat.ShadowResolution != INDEX_NONE )
				{
					if( ShadowStat.ShadowPassNumber != INDEX_NONE )
					{
						ShadowPassNumber = FString::Printf(TEXT("%i"),ShadowStat.ShadowPassNumber);
					}
					else
					{
						ShadowPassNumber = TEXT("N/A");
					}
				}
				new(StatsRow.Columns) FString(*ShadowPassNumber);

				// Class name.
				new(StatsRow.Columns) FString(PrimitiveComponent->GetClass()->GetName());

				// Fully qualified name.
				new(StatsRow.Columns) FString(*PrimitiveComponent->GetPathName().Replace(PLAYWORLD_PACKAGE_PREFIX,TEXT("")));

				// Add row.
				INT Index = ViewFamily.DynamicShadowStats->AddZeroed();
				(*ViewFamily.DynamicShadowStats)(Index) = StatsRow;
			}

			// PreShadow
			for( INT PreShadowIndex=0; PreShadowIndex<ShadowStat.PreShadowPrimitives.Num(); PreShadowIndex++ )
			{
				const FPrimitiveSceneInfo*	PrimitiveSceneInfo	= ShadowStat.PreShadowPrimitives(PreShadowIndex);
				UPrimitiveComponent*		PrimitiveComponent	= PrimitiveSceneInfo->Component;
				FDynamicShadowStatsRow		StatsRow;

				// Empty column.
				new(StatsRow.Columns) FString(TEXT(""));

				// Empty column.
				new(StatsRow.Columns) FString(TEXT(""));

				// Figure out actor name and add it.
				FString	PrimitiveName;
				if( PrimitiveComponent->GetOwner() )
				{
					PrimitiveName = PrimitiveComponent->GetOwner()->GetName();
				}
				else if( PrimitiveComponent->IsA(UModelComponent::StaticClass()) )
				{
					PrimitiveName = FString(TEXT("BSP"));
				}
				else
				{
					PrimitiveName = FString(TEXT("Ownerless"));
				}
				new(StatsRow.Columns) FString(*PrimitiveName);

				// Empty column.
				new(StatsRow.Columns) FString(TEXT(""));

				// Class name.
				new(StatsRow.Columns) FString(PrimitiveComponent->GetClass()->GetName());

				// Fully qualified name.
				new(StatsRow.Columns) FString(*PrimitiveComponent->GetPathName().Replace(PLAYWORLD_PACKAGE_PREFIX,TEXT("")));

				// Add row.
				INT Index = ViewFamily.DynamicShadowStats->AddZeroed();
				(*ViewFamily.DynamicShadowStats)(Index) = StatsRow;
			}
		}
	}
#endif
}


/**
 * Initialize scene's views.
 * Check visibility, sort translucent items, etc.
 */
void FSceneRenderer::InitViews()
{
	SCOPE_CYCLE_COUNTER(STAT_InitViewsTime);

	// PORT3240: retail 0x10F903A0 has no GOneTimeIgnoreAllOcclusionQueries (stock TTP_ID_63216 fix); camera cuts are caught by the
	// time / large-camera-movement test below (0x10F90459).

	// Setup motion blur parameters.
	PreviousFrameTime = ViewFamily.CurrentRealTime;
	for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
	{
		FViewInfo& View = Views(ViewIndex);
		FSceneViewState* ViewState = (FSceneViewState*) View.State;
		static UBOOL bEnableTimeScale = TRUE;

		// We can't use LatentOcclusionQueries when doing TiledScreenshot because in that case
		// 1-frame lag = 1-tile lag = clipped geometry, so we turn off occlusion queries
		// Occlusion culling is also disabled for hit proxy rendering.
		extern UBOOL GIsTiledScreenshot;
		const UBOOL bIsHitTesting = (ViewFamily.ShowFlags & SHOW_HitProxies) != 0;
		// PORT3240: retail 0x10F90434-0x10F90453 sets both "ignore existing results" (+0x6CC) and "no new queries" (+0x6D0)
		if( GIsTiledScreenshot || GIgnoreAllOcclusionQueries || bIsHitTesting )
		{
			View.bDisableQuerySubmissions = TRUE;
			View.bIgnoreOcclusionQueries = TRUE;
		}

		if ( ViewState )
		{
			// PORT3240: retail 0x10F90461-0x10F9054A: ignore last frame's occlusion results when the time was reset, the view was not
			// rendered for GEngine->PrimitiveProbablyVisibleTime, or the camera turned / moved past GEngine->CameraRotationThreshold /
			// CameraTranslationThreshold since the last frame (helper 0x10F87F10); then remember this frame's view matrix and origin.
			{
				const FLOAT OcclusionDeltaTime = View.Family->CurrentRealTime - ViewState->LastRenderTime;
				UBOOL bLargeCameraMovement = FALSE;
				if( !(OcclusionDeltaTime < -0.0001f) && !(ViewState->LastRenderTime < 0.0001f)
					&& !(View.Family->CurrentRealTime > ViewState->LastRenderTime + GEngine->PrimitiveProbablyVisibleTime) )
				{
					const FLOAT CosRotationThreshold = appCos( GEngine->CameraRotationThreshold*PI/180.0f );
					const FMatrix& LastViewMatrix = ViewState->PrevViewMatrixForOcclusionQuery;
					const FVector& LastViewOrigin = ViewState->PrevViewOriginForOcclusionQuery;
					bLargeCameraMovement =
						(View.ViewMatrix.GetAxis(0) | LastViewMatrix.GetAxis(0)) < CosRotationThreshold ||
						(View.ViewMatrix.GetAxis(1) | LastViewMatrix.GetAxis(1)) < CosRotationThreshold ||
						(View.ViewMatrix.GetAxis(2) | LastViewMatrix.GetAxis(2)) < CosRotationThreshold ||
						(FVector(View.ViewOrigin) - LastViewOrigin).Size() > GEngine->CameraTranslationThreshold;
				}
				else
				{
					bLargeCameraMovement = TRUE;
				}
				if( bLargeCameraMovement )
				{
					View.bIgnoreOcclusionQueries = TRUE;
				}
				ViewState->PrevViewMatrixForOcclusionQuery = View.ViewMatrix;
				ViewState->PrevViewOriginForOcclusionQuery = View.ViewOrigin;
			}

			// PORT3240: retail 0x10F90550 gates on the prev-transforms flag (velocities or an effect such as AO history)
			if(View.bRequiresPrevTransforms)
			{
			FLOAT DeltaTime = View.Family->CurrentRealTime - ViewState->LastRenderTime;
				if ( DeltaTime < -0.0001f || ViewState->LastRenderTime < 0.0001f )
				{
					// Time was reset or initialization.
					ViewState->PrevProjMatrix				= View.ProjectionMatrix;
					ViewState->PendingPrevProjMatrix		= View.ProjectionMatrix;
					ViewState->PrevViewMatrix				= View.ViewMatrix;
					ViewState->PrevViewOrigin				= View.ViewOrigin;
					ViewState->PendingPrevViewMatrix		= View.ViewMatrix;
					ViewState->MotionBlurTimeScale			= 1.0f;
				}
				else if ( DeltaTime > 0.0001f )
			{
					// New frame detected.
					ViewState->PrevViewMatrix				= ViewState->PendingPrevViewMatrix;
					ViewState->PrevViewOrigin				= ViewState->PendingPrevViewOrigin;
					ViewState->PrevProjMatrix				= ViewState->PendingPrevProjMatrix;
					ViewState->PendingPrevProjMatrix		= View.ProjectionMatrix;
					ViewState->PendingPrevViewMatrix		= View.ViewMatrix;
					ViewState->PendingPrevViewOrigin		= View.ViewOrigin;
					ViewState->MotionBlurTimeScale			= bEnableTimeScale ? (1.0f / (DeltaTime * 30.0f)) : 1.0f;
			}

				/** Disable motion blur if the camera has changed too much this frame. */
				FLOAT RotationThreshold = appCos( View.MotionBlurParameters.RotationThreshold*PI/180.0f );
				FLOAT AngleAxis0 = View.ViewMatrix.GetAxis(0) | ViewState->PrevViewMatrix.GetAxis(0);
				FLOAT AngleAxis1 = View.ViewMatrix.GetAxis(1) | ViewState->PrevViewMatrix.GetAxis(1);
				FLOAT AngleAxis2 = View.ViewMatrix.GetAxis(2) | ViewState->PrevViewMatrix.GetAxis(2);
				FVector Distance = FVector(View.ViewOrigin) - ViewState->PrevViewOrigin;
				if ( AngleAxis0 < RotationThreshold ||
					AngleAxis1 < RotationThreshold ||
					AngleAxis2 < RotationThreshold ||
					Distance.Size() > View.MotionBlurParameters.TranslationThreshold )
				{
					ViewState->PrevProjMatrix				= View.ProjectionMatrix;
					ViewState->PendingPrevProjMatrix		= View.ProjectionMatrix;
					ViewState->PrevViewMatrix				= View.ViewMatrix;
					ViewState->PendingPrevViewMatrix		= View.ViewMatrix;
					ViewState->PrevViewOrigin				= View.ViewOrigin;
					ViewState->PendingPrevViewOrigin		= View.ViewOrigin;
					ViewState->MotionBlurTimeScale			= 1.0f;

					// PT: If the motion blur shader is the last shader in the post-processing chain then it is the one that is
					//     adjusting for the viewport offset.  So it is always required and we can't just disable the work the
					//     shader does.  The correct fix would be to disable the effect when we don't need it and to properly mark
					//     the uber-postprocessing effect as the last effect in the chain.

					//View.bRequiresVelocities				= FALSE;

					// Issue: This will only get set if View.bRequiresVelocities was true before (i.e. when the motion blur effect is enabled).  That
					//        means the fix for items popping in on camera cuts will only work as long as the motion-blur effect is enabled.

					View.bIgnoreOcclusionQueries = TRUE;
				}

				// PORT3240: retail 0x10F90991 / 0x10F909C3: the full previous view-projection goes to FSceneView +0xC0 (velocity, motion blur),
				// the previous rotation-only view (translation removed, 0x10EBA2D0) times the previous projection to FViewInfo +1760 (AO history).
				View.PrevViewProjMatrix = ViewState->PrevViewMatrix * ViewState->PrevProjMatrix;
				{
					FMatrix PrevViewRotationMatrix = ViewState->PrevViewMatrix;
					PrevViewRotationMatrix.M[3][0] = PrevViewRotationMatrix.M[3][1] = PrevViewRotationMatrix.M[3][2] = 0.0f;
					View.PrevViewRotationProjMatrix = PrevViewRotationMatrix * ViewState->PrevProjMatrix;
				}
				View.PrevViewOrigin = ViewState->PrevViewOrigin;	// PORT3240: retail 0x10F909CB..0x10F909E3 copies three floats
			}
			
			PreviousFrameTime = ViewState->LastRenderTime;
			ViewState->LastRenderTime = View.Family->CurrentRealTime;
		}

		/** Each view starts out rendering to the HDR scene color */
		View.bUseLDRSceneColor = FALSE;
	}

	for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
	{
		FViewInfo& View = Views(ViewIndex);
		FSceneViewState* const ViewState = (FSceneViewState*)View.State;

		if(ViewState)
		{
			// Reset the view's occlusion query pool.
			ViewState->OcclusionQueryPool.Reset();
		}

		// Initialize the view elements' dynamic resources.
		View.InitDynamicResources();

		// Allocate the view's visibility maps.
		View.PrimitiveVisibilityMap = FBitArray(TRUE,Scene->Primitives.GetMaxIndex());
		View.StaticMeshVisibilityMap = FBitArray(FALSE,Scene->StaticMeshes.GetMaxIndex());
		View.StaticMeshOccluderMap = FBitArray(FALSE,Scene->StaticMeshes.GetMaxIndex());
		View.StaticMeshVelocityMap = FBitArray(FALSE,Scene->StaticMeshes.GetMaxIndex());

		View.VisibleLightInfos.Empty(Scene->Lights.GetMaxIndex());
		for(INT LightIndex = 0;LightIndex < Scene->Lights.GetMaxIndex();LightIndex++)
		{
			new(View.VisibleLightInfos) FVisibleLightInfo();
		}

		View.PrimitiveViewRelevanceMap.Empty(Scene->Primitives.GetMaxIndex());
		View.PrimitiveViewRelevanceMap.AddZeroed(Scene->Primitives.GetMaxIndex());

		// Mark the primitives in the view's HiddenPrimitives array as not visible.
		for(INT PrimitiveIndex = 0;PrimitiveIndex < View.HiddenPrimitives.Num();PrimitiveIndex++)
		{
			View.PrimitiveVisibilityMap(View.HiddenPrimitives(PrimitiveIndex)->Id) = FALSE;
		}
	}

	// Cull the scene's primitives against the view frustum.
	INT NumOccludedPrimitives = 0;
	INT NumCulledPrimitives = 0;
	for(TSparseArray<FPrimitiveSceneInfoCompact>::TConstIterator PrimitiveIt(Scene->Primitives);PrimitiveIt;++PrimitiveIt)
	{
		const FPrimitiveSceneInfoCompact& CompactPrimitiveSceneInfo = *PrimitiveIt;

		for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
		{		
			FViewInfo& View = Views(ViewIndex);
			FSceneViewState* ViewState = (FSceneViewState*)View.State;

#if !FINAL_RELEASE
			if( ViewState )
			{
#if !CONSOLE
				// For visibility child views, check if the primitive was visible in the parent view.
				const FSceneViewState* const ViewParent = (FSceneViewState*)ViewState->GetViewParent();
				if(ViewParent && !ViewParent->ParentPrimitives.Contains(CompactPrimitiveSceneInfo.Component) )
				{
					continue;
				}
#endif

				// For views with frozen visibility, check if the primitive is in the frozen visibility set.
				if(ViewState->bIsFrozen && !ViewState->FrozenPrimitives.Contains(CompactPrimitiveSceneInfo.Component) )
				{
					continue;
				}
			}
#endif

			// Distance to camera in perspective viewports.
			FLOAT DistanceSquared = 0.0f;

			// Cull primitives based on distance to camera in perspective viewports and calculate distance, also used later for static
			// mesh elements.
			if( View.ViewOrigin.W > 0.0f )
			{
				// Compute the distance between the view and the primitive.
				DistanceSquared = (CompactPrimitiveSceneInfo.Bounds.Origin - View.ViewOrigin).SizeSquared();
				// Cull the primitive if the view is farther than its cull distance.
				// LUNARITE: no draw-distance pop-in - nothing is culled by its cached cull distance (the distance is still computed,
				// for LOD) unless the player has Binaries\d3dx9_31_drawdistance.off. (live patch: d3dx9 proxy RemoveDrawDistance,
				// jbe -> jmp at RVA 0x690E80, retail site 0x10F90E80 in InitViews 0x10F903A0)
				static INT bLunariteNoCullDistance = -1;
				if( bLunariteNoCullDistance < 0 )
				{
					bLunariteNoCullDistance = Port3240_IsLunariteFeatureOn(TEXT("d3dx9_31_drawdistance.off")) ? 1 : 0;
				}
				if( !bLunariteNoCullDistance && DistanceSquared * Square(View.LODDistanceFactor) > Square(CompactPrimitiveSceneInfo.CullDistance) )
				{
					NumCulledPrimitives++;
					continue;
				}
			}

			if(!View.PrimitiveVisibilityMap.AccessCorrespondingBit(PrimitiveIt))
			{
				// Skip primitives which were marked as not visible because they were in the view's HiddenPrimitives array.
				continue;
			}

			// Check the primitive's bounding box against the view frustum.
			UBOOL bPrimitiveIsVisible = FALSE;

			// #63230 fix
			// DESCRIPTION:   There is white occlusion query in the Theater.  
			//                White sections can be seen when turning the camera.
			// SOLUTION:      Replaced sphere test to more accurate bbox test.
			// ORIGINAL LINE: if(View.ViewFrustum.IntersectSphere(CompactPrimitiveSceneInfo.Bounds.Origin,CompactPrimitiveSceneInfo.Bounds.SphereRadius))
			// PORT3240: retail InitViews (0x10F90EDF) keeps the stock sphere test (FConvexVolume::IntersectSphere 0x10FE0120).
			if(View.ViewFrustum.IntersectSphere(CompactPrimitiveSceneInfo.Bounds.Origin,CompactPrimitiveSceneInfo.Bounds.SphereRadius))
			{
				// Prefetch the full primitive scene info.
				PREFETCH(CompactPrimitiveSceneInfo.PrimitiveSceneInfo);
				PREFETCH(CompactPrimitiveSceneInfo.Proxy);

				// Check whether the primitive is occluded this frame.
				const UBOOL bIsOccluded =
					!(ViewFamily.ShowFlags & SHOW_Wireframe) &&
					ViewState &&
					ViewState->UpdatePrimitiveOcclusion(CompactPrimitiveSceneInfo,View,ViewFamily.CurrentRealTime);
				
				// PORT3240: retail 0x10F90F1C-0x10F90F23 skips an occluded primitive outright (NumOccludedPrimitives++, 0x10F913DB): no
				// occlusion-history lookup and no "just entered the frustum, draw it anyway" rule (the base tree's FrustumTestResult fix,
				// which retail's 20-byte FPrimitiveOcclusionHistory 0x110793D0 does not have).
				if(!bIsOccluded)
				{
					// Compute the primitive's view relevance.
					FPrimitiveViewRelevance& ViewRelevance = View.PrimitiveViewRelevanceMap(PrimitiveIt.GetIndex());
					ViewRelevance = CompactPrimitiveSceneInfo.Proxy->GetViewRelevance(&View);

					if(ViewRelevance.bStaticRelevance)
					{
						// Mark the primitive's static meshes as visible.
						for(INT MeshIndex = 0;MeshIndex < CompactPrimitiveSceneInfo.PrimitiveSceneInfo->StaticMeshes.Num();MeshIndex++)
						{
							const FStaticMesh& StaticMesh = CompactPrimitiveSceneInfo.PrimitiveSceneInfo->StaticMeshes(MeshIndex);
							if(DistanceSquared >= StaticMesh.MinDrawDistanceSquared && DistanceSquared < StaticMesh.MaxDrawDistanceSquared)
							{
								// Mark static mesh as visible for rendering
								View.StaticMeshVisibilityMap(StaticMesh.Id) = TRUE;
								View.NumVisibleStaticMeshElements++;
							}
						}
					}

					if(ViewRelevance.bDynamicRelevance)
					{
						// Keep track of visible dynamic primitives.
						View.VisibleDynamicPrimitives.AddItem(CompactPrimitiveSceneInfo.PrimitiveSceneInfo);
						// process view for this primitive proxy
						CompactPrimitiveSceneInfo.Proxy->PreRenderView(&View, GetGlobalSceneRenderState()->FrameNumber);

						View.NumVisibleDynamicPrimitives++;
					}

					// PORT3240: retail ComputeViewVisibility 0x10F91062..0x10F911A4 walks the DPGs for every visible primitive (no translucent /
					// decal pre-test) and records which scene colour / depth reads each DPG's primitives need (FViewInfo +0x7A4 + 16 * DPG).
					for (UINT CheckDPGIndex = 0; CheckDPGIndex < SDPG_MAX_SceneRender; CheckDPGIndex++)
					{
						if (ViewRelevance.GetDPG(CheckDPGIndex) == TRUE)
						{
							if ( ViewRelevance.bDecalRelevance )
							{
								// Add to the set of decal primitives.
								View.DecalPrimSet[CheckDPGIndex].AddScenePrimitive(CompactPrimitiveSceneInfo.PrimitiveSceneInfo);
							}

							FViewInfo::FDPGSceneTextureUsage& DPGUsage = View.DPGSceneTextureUsage[CheckDPGIndex];
							if( ViewRelevance.bTranslucentRelevance	)
							{
								// Add to set of dynamic translucent primitives
								View.TranslucentPrimSet[CheckDPGIndex].AddScenePrimitive(CompactPrimitiveSceneInfo.PrimitiveSceneInfo,View,ViewRelevance.bUsesSceneColor);

								if( ViewRelevance.bDistortionRelevance )
								{
									// Add to set of dynamic distortion primitives
									View.DistortionPrimSet[CheckDPGIndex].AddScenePrimitive(CompactPrimitiveSceneInfo.PrimitiveSceneInfo,View);
									DPGUsage.bHasDistortion = TRUE;						// retail 0x10F9115F
								}
								if( ViewRelevance.bUsesSceneColor )
								{
									DPGUsage.bTranslucentUsesSceneColor = TRUE;			// retail 0x10F91173
								}
								if( ViewRelevance.bUsesSceneDepth )
								{
									DPGUsage.bTranslucentUsesSceneDepth = TRUE;			// retail 0x10F9118B
								}
							}
							else if( CheckDPGIndex == SDPG_Foreground && ViewRelevance.bUsesSceneColor )
							{
								DPGUsage.bOpaqueUsesSceneColor = TRUE;					// retail 0x10F911A4
							}
						}
					}

					if( ViewRelevance.IsRelevant() )
					{
						// This primitive is in the view frustum, view relevant, and unoccluded; it's visible.
						bPrimitiveIsVisible = TRUE;

						// If the primitive's static meshes need to be updated before they can be drawn, update them now.
						CompactPrimitiveSceneInfo.PrimitiveSceneInfo->ConditionalUpdateStaticMeshes();

						// Add to the scene's list of primitive which are visible and that have lit decals.
						const UBOOL bHasLitDecals = CompactPrimitiveSceneInfo.Proxy->HasLitDecals(&View);
						if ( bHasLitDecals )
						{
							View.VisibleLitDecalPrimitives.AddItem( CompactPrimitiveSceneInfo.PrimitiveSceneInfo );
						}

						// Iterate over the lights affecting the primitive.
						for(const FLightPrimitiveInteraction* Interaction = CompactPrimitiveSceneInfo.PrimitiveSceneInfo->LightList;
							Interaction;
							Interaction = Interaction->GetNextLight()
							)
						{
							// The light doesn't need to be rendered if it only affects light-maps or if it is a skylight.
							const UBOOL bRenderLight =
								(ViewRelevance.bForceDirectionalLightsDynamic && Interaction->GetLight()->LightType == LightType_Directional) || 
								(!Interaction->IsLightMapped() && Interaction->GetLight()->LightType != LightType_Sky);

							if ( bRenderLight )
							{
								FVisibleLightInfo& VisibleLightInfo = View.VisibleLightInfos(Interaction->GetLightId());
								for(UINT DPGIndex = 0;DPGIndex < SDPG_MAX_SceneRender;DPGIndex++)
								{
									if(ViewRelevance.GetDPG(DPGIndex))
									{
										// indicate that the light is affecting some static or dynamic lit primitives
										VisibleLightInfo.DPGInfo[DPGIndex].bHasVisibleLitPrimitives = TRUE;

										if( ViewRelevance.bDynamicRelevance )
										{
											// Add dynamic primitives to the light's list of visible dynamic affected primitives.
											VisibleLightInfo.DPGInfo[DPGIndex].VisibleDynamicLitPrimitives.AddItem(CompactPrimitiveSceneInfo.PrimitiveSceneInfo);
										}
										if ( bHasLitDecals )
										{
											// Add to the light's list of The primitives which are visible, affected by this light and receiving lit decals.
											VisibleLightInfo.DPGInfo[DPGIndex].VisibleLitDecalPrimitives.AddItem(CompactPrimitiveSceneInfo.PrimitiveSceneInfo);
											CompactPrimitiveSceneInfo.Proxy->InitLitDecalFlags(DPGIndex);
										}
									}
								}
							}
						}
					}
				}
				else
				{
					NumOccludedPrimitives++;
				}
			}

			// Update the primitive's visibility state.
			View.PrimitiveVisibilityMap.AccessCorrespondingBit(PrimitiveIt) = bPrimitiveIsVisible;
		}
	}
#if PORT3240_TESTHOOKS
	{ // PORT3240 TEMP OCCDIAG
		static INT OccDiagOn = -1; if( OccDiagOn < 0 ) OccDiagOn = ParseParam(appCmdLine(),TEXT("OCCDIAG")) ? 1 : 0;
		static INT OccDiagFrame = 0;
		if( OccDiagOn )
		{ // log any frame that culls almost nothing
			INT NumP = 0; for(TSparseArray<FPrimitiveSceneInfoCompact>::TConstIterator It(Scene->Primitives);It;++It) NumP++;
			if( NumP > 3000 && NumCulledPrimitives < NumP / 4 && Views.Num() > 0 )
			{
				const FViewInfo& V = Views(0);
				debugf(TEXT("OCCDIAG lowcull prims %d culled %d occl %d wt %.3f rt %.3f origin %f %f %f %f lod %f ignore %d"), NumP, NumCulledPrimitives, NumOccludedPrimitives,
					ViewFamily.CurrentWorldTime, ViewFamily.CurrentRealTime, V.ViewOrigin.X, V.ViewOrigin.Y, V.ViewOrigin.Z, V.ViewOrigin.W, V.LODDistanceFactor, V.bIgnoreOcclusionQueries);
				debugf(TEXT("OCCDIAG lowcull proj %f %f %f %f view %f %f %f %f size %d %d flags %I64x"), V.ProjectionMatrix.M[0][0], V.ProjectionMatrix.M[1][1], V.ProjectionMatrix.M[2][2], V.ProjectionMatrix.M[3][2],
					V.ViewMatrix.M[0][0], V.ViewMatrix.M[1][1], V.ViewMatrix.M[2][2], V.ViewMatrix.M[3][0], V.SizeX, V.SizeY, (QWORD)ViewFamily.ShowFlags);
			}
		}
		if( OccDiagOn && (++OccDiagFrame % 200) == 1 ) { GPort3240OccResults[0]=GPort3240OccResults[1]=GPort3240OccResults[2]=0; }
		if( OccDiagOn && (OccDiagFrame % 200) == 0 && Views.Num() > 0 )
		{
			const FViewInfo& V0 = Views(0);
			INT NumPrims = 0; for(TSparseArray<FPrimitiveSceneInfoCompact>::TConstIterator It(Scene->Primitives);It;++It) NumPrims++;
			INT NumVis = 0; for(INT i=0;i<Scene->Primitives.GetMaxIndex();i++) if( V0.PrimitiveVisibilityMap(i) ) NumVis++;
			debugf(TEXT("OCCDIAG views %d state %d ignore %d prims %d culled %d occluded %d visible %d hist %d indiv %d grouped %d"),
				Views.Num(), V0.State != NULL, V0.bIgnoreOcclusionQueries, NumPrims, NumCulledPrimitives, NumOccludedPrimitives, NumVis,
				-1,
				V0.IndividualOcclusionQueries.GetNumBatchOcclusionQueries(), V0.GroupedOcclusionQueries.GetNumBatchOcclusionQueries());
			debugf(TEXT("OCCDIAG results vis %d occ %d noresult %d"), GPort3240OccResults[0], GPort3240OccResults[1], GPort3240OccResults[2]);
		}
	}
#endif
	INC_DWORD_STAT_BY(STAT_OccludedPrimitives,NumOccludedPrimitives);
	INC_DWORD_STAT_BY(STAT_CulledPrimitives,NumCulledPrimitives);

	for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
	{		
		FViewInfo& View = Views(ViewIndex);

		// sort the translucent primitives
		for( INT DPGIndex=0; DPGIndex < SDPG_MAX_SceneRender; DPGIndex++ )
		{
			View.TranslucentPrimSet[DPGIndex].SortPrimitives();
		}
	}

	// determine visibility of each light
	for(TSparseArray<FLightSceneInfo*>::TConstIterator LightIt(Scene->Lights);LightIt;++LightIt)
	{
		FLightSceneInfo* LightSceneInfo = *LightIt;

		// view frustum cull lights in each view
		for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
		{		
			FViewInfo& View = Views(ViewIndex);

			// only check if the light has any visible lit primitives 
			// (or uses modulated shadows since they are always rendered)
			if (LightSceneInfo->LightShadowMode == LightShadow_Modulate || 
				View.VisibleLightInfos(LightSceneInfo->Id).HasVisibleLitPrimitives())
			{
				// dir lights are always visible, and point/spot only if in the frustum
				if (LightSceneInfo->LightType == LightType_Point || LightSceneInfo->LightType == LightType_Spot)
				{
					if (View.ViewFrustum.IntersectSphere(LightSceneInfo->GetOrigin(), LightSceneInfo->GetRadius()))
					{
						View.VisibleLightInfos(LightSceneInfo->Id).bInViewFrustum = TRUE;
					}
				}
				else
				{
					View.VisibleLightInfos(LightSceneInfo->Id).bInViewFrustum = TRUE;
				}
			}
		}
	}

	// PORT3240: retail 0x10F916C1 reads the game thread setting GSystemSettings.bAllowDynamicShadows (0x123DA2CC), not RenderThreadSettings
	if( (ViewFamily.ShowFlags & SHOW_DynamicShadows) && GSystemSettings.bAllowDynamicShadows )
	{
		// Setup dynamic shadows.
		InitDynamicShadows();
	}

	// Initialize the fog constants.
	InitFogConstants();
}

/** 
* @return text description for each DPG 
*/
TCHAR* GetSceneDPGName( ESceneDepthPriorityGroup DPG )
{
	switch(DPG)
	{
	case SDPG_UnrealEdBackground:
		return TEXT("UnrealEd Background");
	case SDPG_World:
		return TEXT("World");
	case SDPG_Foreground:
		return TEXT("Foreground");
	case SDPG_UnrealEdForeground:
		return TEXT("UnrealEd Foreground");
	case SDPG_PostProcess:
		return TEXT("PostProcess");
	default:
		return TEXT("Unknown");
	};
}

/** 
* Renders the view family. 
*/
#if PORT3240_TESTHOOKS
INT GSceneDiag = -1;
#endif
void FSceneRenderer::Render()
{
#if PORT3240_TESTHOOKS
	if( GSceneDiag < 0 )
	{
		GSceneDiag = 0;
		Parse(appCmdLine(), TEXT("SCENEDIAG="), GSceneDiag);
	}
#endif
	PROFILER_RC( *FString::Printf( TEXT("SceneRender 0x%X") ) );

#if PORT3240_TESTHOOKS
	if( GSceneDiag > 0 )
	{
		static INT RC = 0;
		if( (RC++ % 120) == 0 ) debugf(TEXT("SCENEDIAG Render() views=%d"), Views.Num());
	}
#endif
	// Allocate the maximum scene render target space for the current view family.
	GSceneRenderTargets.Allocate( ViewFamily.RenderTarget->GetSizeX(), ViewFamily.RenderTarget->GetSizeY() );

	UBOOL SavedGInvertCullMode = GInvertCullMode;
	if( Views.Num() > 0 && 
		Views(0).ViewMatrix.Determinant() < 0.0f )
	{
		GInvertCullMode = TRUE;
	}	

	// Find the visible primitives.
	InitViews();

	const UBOOL bIsWireframe = (ViewFamily.ShowFlags & SHOW_Wireframe) != 0;

	// Whether to clear the scene color buffer before rendering color for the first DPG. When using tiling, this 
	// gets cleared later automatically.
	UBOOL bRequiresClear = !GUseTilingCode && (ViewFamily.bClearScene || bIsWireframe);

	for(UINT DPGIndex = 0;DPGIndex < SDPG_MAX_SceneRender;DPGIndex++)
	{
		// WARNING: if any Xbox360 rendering uses SDPG_UnrealEdBackground, it will not show up with tiling enabled
		// unless you go out of your way to Resolve the scene color and Restore it at the beginning of the tiling pass.
		// SDPG_World and SDPG_Foreground work just fine, however.
		UBOOL bWorldDpg = (DPGIndex == SDPG_World);

		// Skip Editor-only DPGs for game rendering.
		if( GIsGame && (DPGIndex == SDPG_UnrealEdBackground || DPGIndex == SDPG_UnrealEdForeground) )
		{
			continue;
		}

		SCOPED_DRAW_EVENT(EventDPG)(DEC_SCENE_ITEMS,TEXT("DPG %s"),GetSceneDPGName((ESceneDepthPriorityGroup)DPGIndex));

		// force using occ queries for wireframe if rendering is parented or frozen in the first view
		check(Views.Num());
		UBOOL bIsOcclusionAllowed = (DPGIndex == SDPG_World) && !GIgnoreAllOcclusionQueries;
#if FINAL_RELEASE
		const UBOOL bIsViewFrozen = FALSE;
		const UBOOL bHasViewParent = FALSE;
#else
		const UBOOL bIsViewFrozen = Views(0).State && ((FSceneViewState*)Views(0).State)->bIsFrozen;
		const UBOOL bHasViewParent = Views(0).State && ((FSceneViewState*)Views(0).State)->HasViewParent();
#endif
		const UBOOL bIsOcclusionTesting = bIsOcclusionAllowed && (!bIsWireframe || bIsViewFrozen || bHasViewParent);

		if( GUseTilingCode && bWorldDpg )
		{
			RHIMSAAInitPrepass();
		}

		// PORT3240: retail 0x10F95E65..0x10F95E99 - the scene color resolves are deferred (GSceneRenderTargets bSceneColorUnresolved, retail
		// +0x1C, ORed by every pass below). Before the pre-pass, pending changes are resolved when a view has a non-translucent primitive of
		// this DPG that samples scene color (FViewInfo +0x7A4 + 16 * DPG, set by InitViews for the foreground DPG only).
		for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
		{
			if( Views(ViewIndex).DPGSceneTextureUsage[DPGIndex].bOpaqueUsesSceneColor )
			{
				GSceneRenderTargets.ResolveSceneColorIfPending();
				break;
			}
		}

		// Draw the scene pre-pass
		RenderPrePass(DPGIndex,bIsOcclusionTesting);

		// Render the velocities of movable objects for the motion blur effect.
		// PORT3240: retail 0x10F95EA7-0x10F95EB8 has no motion blur setting gate here (RenderVelocities only draws for views with bRequiresVelocities)
		if( !GUseTilingCode && bWorldDpg )
		{
			RenderVelocities(DPGIndex);
		}

		if( GUseTilingCode && bWorldDpg )
		{
			RHIMSAABeginRendering();
		}
		else
		{
			// Begin drawing the scene color.
			GSceneRenderTargets.BeginRenderingSceneColor();
		}

		UBOOL bBasePassDirtiedColor = FALSE;

#if PORT3240_TESTHOOKS
		// PORT3240 diagnostics: -SCENEDIAG=2 clears scene color to green, 3 to green and skips the base pass
		if( GSceneDiag == 2 || GSceneDiag == 3 || GSceneDiag == 6 || GSceneDiag >= 10 )
		{
			RHISetViewport( 0, 0, 0.0f, ViewFamily.RenderTarget->GetSizeX(), ViewFamily.RenderTarget->GetSizeY(), 1.0f );
			RHIClear( TRUE, FLinearColor(0,1,0,1), FALSE, 0, FALSE, 0 );
		}
#endif

		// Clear scene color buffer if necessary.
		if( bRequiresClear )
		{
			SCOPED_DRAW_EVENT( EventClear )( DEC_SCENE_ITEMS, TEXT( "ClearView" ) );

			// Clear the entire viewport to make sure no post process filters in any data from an invalid region
			RHISetViewport(  0, 0, 0.0f, ViewFamily.RenderTarget->GetSizeX(), ViewFamily.RenderTarget->GetSizeY(), 1.0f );
			RHIClear(  TRUE, FLinearColor::Black, FALSE, 0, FALSE, 0 );

			// Clear the viewports to their background color
			if( GIsEditor )
			{
				// Clear each viewport to its own background color
				for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
				{
					SCOPED_DRAW_EVENT(EventView)(DEC_SCENE_ITEMS,TEXT("ClearView%d"),ViewIndex);

					FViewInfo& View = Views(ViewIndex);

					// Set the device viewport for the view.
					RHISetViewport(View.RenderTargetX,View.RenderTargetY,0.0f,View.RenderTargetX + View.RenderTargetSizeX,View.RenderTargetY + View.RenderTargetSizeY,1.0f);

					// Clear the scene color surface when rendering the first DPG.
					RHIClear(TRUE,View.BackgroundColor,FALSE,0,FALSE,0);
				}

				// Clear the depths to max depth so that depth bias blend materials always show up
				ClearSceneColorDepth();
			}
			// Only clear once.
			bRequiresClear = FALSE;
		}

		// Draw the base pass pass for all visible primitives.
#if PORT3240_TESTHOOKS
		if ( GSceneDiag >= 10 )
		{
			// PORT3240 diagnostics: -SCENEDIAG=10 clears scene color to green and skips the whole scene
		}
		else
#endif
		if ( ViewFamily.ShowFlags & SHOW_TextureDensity )
		{
			bBasePassDirtiedColor |= RenderTextureDensities(DPGIndex);
		}
		else
		{
			// First base pass pass is for the Begin/End tiling block
			bBasePassDirtiedColor |= RenderBasePass(DPGIndex,TRUE);
		}
		GSceneRenderTargets.MarkSceneColorUnresolved(bBasePassDirtiedColor);	// PORT3240: retail 0x10F960AC

		// PORT3240: retail 0x10F95C30 issues no occlusion tests after the base pass; RenderPrePass always issues them (0x10F95B7D).

		if( GUseTilingCode && bWorldDpg )
		{
			RHISetBlendState( TStaticBlendState<>::GetRHI());
			RHIMSAAEndRendering(GSceneRenderTargets.GetSceneDepthTexture(), GSceneRenderTargets.GetSceneColorTexture());
		}
		// PORT3240: retail 0x10F96119..0x10F96191 resolves the base pass only when dynamic shadows are drawn (the game thread setting
		// GSystemSettings.bAllowDynamicShadows, 0x123DA2CC) or floating point filtering is not supported; otherwise the changes stay pending.
		else if( ((ViewFamily.ShowFlags & SHOW_DynamicShadows) && GSystemSettings.bAllowDynamicShadows) || !GSupportsFPFiltering )
		{
			// Finish rendering the base pass scene color for this DPG.
			// Always force a resolve for SDPG_World even if nothing was rendered as we may need to restore the scene color during lighting passes
			GSceneRenderTargets.FinishRenderingSceneColor(bBasePassDirtiedColor||bWorldDpg);
		}

#if PORT3240_TESTHOOKS
		if( GSceneDiag >= 10 )
		{
			continue;
		}
#endif

		if( bWorldDpg )
		{
			if( GUseTilingCode )
			{
				// Need to set the render targets before we try resolving, so call in twice
				GSceneRenderTargets.BeginRenderingSceneColor(FALSE);
				RHIMSAARestoreDepth(GSceneRenderTargets.GetSceneDepthTexture());
				// render velocities for motion blur
				RenderVelocities(DPGIndex);
				// restore the scene color from texture
				GSceneRenderTargets.BeginRenderingSceneColor(TRUE);

				// render a second pass for base pass items which should not use MSAA predicated tiling
				// this will include anything which uses dynamic data that needs to allocate space on the command buffer
				// since that could easily cause the static buffer used for tiling to run out of space
				const UBOOL bBasePassDirtiedColorUntiled = RenderBasePass(DPGIndex,FALSE);
				GSceneRenderTargets.MarkSceneColorUnresolved(bBasePassDirtiedColorUntiled);	// PORT3240: retail 0x10F961D9
				bBasePassDirtiedColor |= bBasePassDirtiedColorUntiled;

				// PORT3240: retail 0x10F961E3 resolves the depth buffer when either base pass drew
				if( bBasePassDirtiedColor )
				{
					GSceneRenderTargets.ResolveSceneDepthTexture();
				}
			}
			else
			{
				// Scene depth values resolved to scene depth texture
				// only resolve depth values from world dpg
				GSceneRenderTargets.ResolveSceneDepthTexture();
			}
		}

		if(ViewFamily.ShowFlags & SHOW_Lighting)
		{
			// Render the scene lighting.
			GSceneRenderTargets.MarkSceneColorUnresolved(RenderLights(DPGIndex));	// PORT3240: retail 0x10F96205

			// PORT3240: retail 0x10F9622F reads the game thread setting GSystemSettings.bAllowDynamicShadows (0x123DA2CC)
			if( !(ViewFamily.ShowFlags & SHOW_ShaderComplexity)
			&& ViewFamily.ShowFlags & SHOW_DynamicShadows
			&& GSystemSettings.bAllowDynamicShadows )
			{
				// Render the modulated shadows.
				GSceneRenderTargets.MarkSceneColorUnresolved(RenderModulatedShadows(DPGIndex));	// PORT3240: retail 0x10F96239
			}
		}

		// If any opaque elements were drawn, render pre-fog decals for opaque receivers.
		// PORT3240: retail 0x10F96259 tests the pending scene color flag (base pass, lights or shadows drew)
		if( (bBasePassDirtiedColor || GSceneRenderTargets.IsSceneColorUnresolved()) &&
			(ViewFamily.ShowFlags & SHOW_Decals) )
		{
			GSceneRenderTargets.BeginRenderingSceneColor(FALSE);
			const UBOOL bDecalsRendered = RenderDecals( DPGIndex, FALSE, TRUE );
			GSceneRenderTargets.FinishRenderingSceneColor(FALSE);

			GSceneRenderTargets.MarkSceneColorUnresolved(bDecalsRendered);	// PORT3240: retail 0x10F962C1
			if (bDecalsRendered && !CanBlendWithFPRenderTarget(GRHIShaderPlatform))
			{
				//update scene color texture with the last decal rendered
				GSceneRenderTargets.ResolveSceneColor();
			}
		}

		// PORT3240: retail 0x10F962FB renders the post process effects that affect lighting only (bAffectsLightingOnly, e.g. ambient
		// occlusion) right after the lights, before fog and translucency.
		if(ViewFamily.ShowFlags & SHOW_Lighting)
		{
			GSceneRenderTargets.MarkSceneColorUnresolved(RenderPostProcessEffects(DPGIndex,TRUE));
		}

		// PORT3240: retail 0x10F9630B renders the fog only with floating point render targets (0x123DA42C)
		if( GSystemSettings.bAllowFloatingPointRenderTargets && (ViewFamily.ShowFlags & SHOW_Fog) )
		{
			// Render the scene fog.
			GSceneRenderTargets.MarkSceneColorUnresolved(RenderFog(DPGIndex));	// PORT3240: retail 0x10F96325
		}

		if( ViewFamily.ShowFlags & SHOW_UnlitTranslucency )
		{
			// Distortion pass
			GSceneRenderTargets.MarkSceneColorUnresolved(RenderDistortion(DPGIndex));	// PORT3240: retail 0x10F96342
		}

		// PORT3240: retail has no resolve here; RenderTranslucency resolves pending changes itself when the DPG's translucent primitives
		// sample scene color / depth or have distortion (0x110BC4B5).

		if( ViewFamily.ShowFlags & SHOW_UnlitTranslucency )
		{
			SCOPE_CYCLE_COUNTER(STAT_TranslucencyDrawTime);

			// Translucent pass.
			const UBOOL bTranslucencyDirtiedColor = RenderTranslucency( DPGIndex );

			// If any translucent elements were drawn, render post-fog decals for translucent receivers.
			if( bTranslucencyDirtiedColor )
			{
				if (ViewFamily.ShowFlags & SHOW_Decals)
				{
					RenderDecals( DPGIndex, TRUE, FALSE );
				}

				// PORT3240: retail 0x10F963A0 leaves the translucency unresolved (no FinishRenderingSceneColor(TRUE) here)
				GSceneRenderTargets.MarkSceneColorUnresolved(bTranslucencyDirtiedColor);

				// PORT3240: retail 0x10F963A7..0x10F96406 - without floating point blending the translucency was drawn into the LDR surface
				// and is combined onto scene color (one translucency pass, no separate BLEND_Modulate pass)
				if( !CanBlendWithFPRenderTarget(GRHIShaderPlatform) )
				{
					GSceneRenderTargets.FinishRenderingSceneColorLDR(FALSE);
					CombineLDRTranslucency();
				}
			}
		}

		// post process effects pass for scene DPGs
		RenderPostProcessEffects(DPGIndex,FALSE);	// PORT3240: retail 0x10F96420
	}

	// post process effects pass for post process DPGs
	RenderPostProcessEffects(SDPG_PostProcess,FALSE);	// PORT3240: retail 0x10F96450

	// Finish rendering for each view.
	{
		SCOPED_DRAW_EVENT(EventFinish)(DEC_SCENE_ITEMS,TEXT("FinishRendering"));
		
		for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
		{	
			SCOPED_DRAW_EVENT(EventView)(DEC_SCENE_ITEMS,TEXT("View%d"),ViewIndex);

			FinishRenderViewTarget(&Views(ViewIndex));
		}
	}

#if !FINAL_RELEASE
	// display a message saying we're frozen
	{
		SCOPED_DRAW_EVENT(EventFrozenText)(DEC_SCENE_ITEMS,TEXT("FrozenText"));

		for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
		{	
			SCOPED_DRAW_EVENT(EventView)(DEC_SCENE_ITEMS,TEXT("View%d"),ViewIndex);

			FSceneViewState* ViewState = (FSceneViewState*)Views(ViewIndex).State;
			if (ViewState && (ViewState->HasViewParent()
				|| ViewState->bIsFrozen
				))
			{
				// this is a helper class for FCanvas to be able to get screen size
				class FRenderTargetFreeze : public FRenderTarget
				{
				public:
					UINT SizeX, SizeY;
					FRenderTargetFreeze(UINT InSizeX, UINT InSizeY)
						: SizeX(InSizeX), SizeY(InSizeY)
					{}
					UINT GetSizeX() const
					{
						return SizeX;
					};
					UINT GetSizeY() const
					{
						return SizeY;
					};
				} TempRenderTarget(Views(ViewIndex).RenderTargetSizeX, Views(ViewIndex).RenderTargetSizeY);

				// create a temporary FCanvas object with the temp render target
				// so it can get the screen size
				FCanvas Canvas(&TempRenderTarget, NULL);
				const FString StateText =
					ViewState->bIsFrozen ?
					Localize(TEXT("ViewportStatus"),TEXT("RenderingFrozenE"),TEXT("Engine"))
					:
				Localize(TEXT("ViewportStatus"),TEXT("OcclusionChild"),TEXT("Engine"));
				DrawShadowedString(&Canvas, 10, 130, *StateText, GEngine->GetSmallFont(), FLinearColor(0.8,1.0,0.2,1.0));
			}
		}
	}
#endif //!FINAL_RELEASE

	// Save the actor and primitive visibility states for the game thread.
	SaveVisibilityState();

	// Save the post-occlusion visibility stats for the frame and freezing info
	for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
	{
		const FViewInfo& View = Views(ViewIndex);
		INC_DWORD_STAT_BY(STAT_VisibleStaticMeshElements,View.NumVisibleStaticMeshElements);
		INC_DWORD_STAT_BY(STAT_VisibleDynamicPrimitives,View.NumVisibleDynamicPrimitives);

#if !FINAL_RELEASE
		// update freezing info
		FSceneViewState* ViewState = (FSceneViewState*)View.State;
		if (ViewState)
		{
			// if we're finished freezing, now we are frozen
			if (ViewState->bIsFreezing)
			{
				ViewState->bIsFreezing = FALSE;
				ViewState->bIsFrozen = TRUE;
			}

			// handle freeze toggle request
			if (bHasRequestedToggleFreeze)
			{
				// do we want to start freezing?
				if (!ViewState->bIsFrozen)
				{
					ViewState->bIsFrozen = FALSE;
					ViewState->bIsFreezing = TRUE;
					ViewState->FrozenPrimitives.Empty();
				}
				// or stop?
				else
				{
					ViewState->bIsFrozen = FALSE;
					ViewState->bIsFreezing = FALSE;
					ViewState->FrozenPrimitives.Empty();
				}
			}
		}
#endif
	}

	// clear the motion blur information for the scene
	if (ViewFamily.Scene)
	{
		ViewFamily.Scene->ClearMotionBlurInfo();
	}

#if !FINAL_RELEASE
	// clear the commands
	bHasRequestedToggleFreeze = FALSE;
#endif

	GInvertCullMode = SavedGInvertCullMode;
}

/** Renders only the final post processing for the view */
void FSceneRenderer::RenderPostProcessOnly() 
{
	// post process effects passes
	for(UINT DPGIndex = 0;DPGIndex < SDPG_MAX_SceneRender;DPGIndex++)
	{
		RenderPostProcessEffects(DPGIndex);
	}	
	RenderPostProcessEffects(SDPG_PostProcess);

	// Finish rendering for each view.
	{
		SCOPED_DRAW_EVENT(EventFinish)(DEC_SCENE_ITEMS,TEXT("FinishRendering"));
		for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)		
		{	
			SCOPED_DRAW_EVENT(EventView)(DEC_SCENE_ITEMS,TEXT("View%d"),ViewIndex);
			FinishRenderViewTarget(&Views(ViewIndex));
		}
	}
}

/** Renders the scene's prepass and occlusion queries */
UBOOL FSceneRenderer::RenderPrePass(UINT DPGIndex,UBOOL bIsOcclusionTesting)
{
	SCOPED_DRAW_EVENT(EventPrePass)(DEC_SCENE_ITEMS,TEXT("PrePass"));

	UBOOL bWorldDpg = (DPGIndex == SDPG_World);
	UBOOL bDirty=0;

	if( !GUseTilingCode || !bWorldDpg )
	{
		GSceneRenderTargets.BeginRenderingPrePass();
	}
 
	for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
	{
		SCOPED_DRAW_EVENT(EventView)(DEC_SCENE_ITEMS,TEXT("View%d"),ViewIndex);

		FViewInfo& View = Views(ViewIndex);

		RHISetViewParameters(  &View, View.ViewProjectionMatrix, View.ViewOrigin );

		//@GEMINI_TODO: the Editor currently relies on the prepass clearing the depth.
		if( GIsEditor || bIsOcclusionTesting || (DPGIndex == SDPG_World) || (DPGIndex == SDPG_Foreground) )
		{
			// Clear the depth buffer as required
			RHIClear(FALSE,FLinearColor::Black,TRUE,1.0f,TRUE,0);
		}

		// Opaque blending, depth tests and writes.
		RHISetBlendState(TStaticBlendState<>::GetRHI());
		RHISetDepthState(TStaticDepthState<TRUE,CF_LessEqual>::GetRHI());

		// Draw a depth pass to avoid overdraw in the other passes.
		if(bIsOcclusionTesting && bUseDepthOnlyPass)
		{
			// Write the depths of primitives which were unoccluded the previous frame.
			{
				SCOPE_CYCLE_COUNTER(STAT_DepthDrawTime);

				// Build a map from static mesh ID to whether it should be used as an occluder.
				// This TConstSubsetIterator only iterates over the static-meshes which have their bit set in the static-mesh visibility map.
				for(TSparseArray<FStaticMesh*>::TConstSubsetIterator StaticMeshIt(Scene->StaticMeshes,View.StaticMeshVisibilityMap);
					StaticMeshIt;
					++StaticMeshIt
					)
				{
					const FStaticMesh* StaticMesh = *StaticMeshIt;
					if(StaticMesh->PrimitiveSceneInfo->bUseAsOccluder)
					{
						View.StaticMeshOccluderMap.AccessCorrespondingBit(StaticMeshIt) = TRUE;
					}
				}
			
				// Draw foreground occluders in the world DPG to maximize ZCull efficiency during the world BasePass
				if (bWorldDpg)
				{
					// Set the device viewport for the view.  Set the z range so that the foreground primitives will be in front of everything in the world.
					RHISetViewport(View.RenderTargetX,View.RenderTargetY,0.0f,View.RenderTargetX + View.RenderTargetSizeX,View.RenderTargetY + View.RenderTargetSizeY,0.0001f);
					if( GUseTilingCode )
					{
						RHIMSAAFixViewport();
					}

					SCOPED_DRAW_EVENT(EventForegroundInWorldPrePass)(DEC_SCENE_ITEMS,TEXT("ForegroundOccluders"));
					bDirty |= RenderDPGPrePass(SDPG_Foreground, View);
				}

				// Set the device viewport for the view.
				RHISetViewport(View.RenderTargetX,View.RenderTargetY,0.0f,View.RenderTargetX + View.RenderTargetSizeX,View.RenderTargetY + View.RenderTargetSizeY,1.0f);
				if( GUseTilingCode && bWorldDpg )
				{
					RHIMSAAFixViewport();
				}
				// Draw this DPG's occluders
				bDirty |= RenderDPGPrePass(DPGIndex, View);
			}

			// Perform occlusion queries for the world DPG.
			{
				SCOPED_DRAW_EVENT(EventBeginOcclude)(DEC_SCENE_ITEMS,TEXT("BeginOcclusionTests"));
				BeginOcclusionTests(View);
			}
		}
	}
	if( !GUseTilingCode || !bWorldDpg )
	{
		GSceneRenderTargets.FinishRenderingPrePass();
	}

	return bDirty;
}

/**
 * Renders the prepass for the given DPG and View.
 */
UBOOL FSceneRenderer::RenderDPGPrePass(UINT DPGIndex, FViewInfo& View)
{
	UBOOL bDirty = FALSE;
	// Draw the static occluder primitives using a depth drawing policy.
	{
		// Draw opaque occluders which support a separate position-only vertex buffer to minimize vertex fetch bandwidth,
		// which is often the bottleneck during the depth only pass.
		SCOPED_DRAW_EVENT(EventPosOnly)(DEC_SCENE_ITEMS,TEXT("PosOnly Opaque"));
		bDirty |= Scene->DPGs[DPGIndex].PositionOnlyDepthDrawList.DrawVisible(&View,View.StaticMeshOccluderMap);
	}
	{
		// Draw opaque occluders, using double speed z where supported
		SCOPED_DRAW_EVENT(EventOpaque)(DEC_SCENE_ITEMS,TEXT("Opaque"));
		bDirty |= Scene->DPGs[DPGIndex].DepthDrawList.DrawVisible(&View,View.StaticMeshOccluderMap);
	}
	{
		// Draw masked occluders
		SCOPED_DRAW_EVENT(EventMasked)(DEC_SCENE_ITEMS,TEXT("Masked"));
		bDirty |= Scene->DPGs[DPGIndex].MaskedDepthDrawList.DrawVisible(&View,View.StaticMeshOccluderMap);
	}

	// Draw the dynamic occluder primitives using a depth drawing policy.
	TDynamicPrimitiveDrawer<FDepthDrawingPolicyFactory> Drawer(&View,DPGIndex,FDepthDrawingPolicyFactory::ContextType(),TRUE);
	{
		SCOPED_DRAW_EVENT(EventDynamic)(DEC_SCENE_ITEMS,TEXT("Dynamic"));
		for(INT PrimitiveIndex = 0;PrimitiveIndex < View.VisibleDynamicPrimitives.Num();PrimitiveIndex++)
		{
			const FPrimitiveSceneInfo* PrimitiveSceneInfo = View.VisibleDynamicPrimitives(PrimitiveIndex);
			const FPrimitiveViewRelevance& PrimitiveViewRelevance = View.PrimitiveViewRelevanceMap(PrimitiveSceneInfo->Id);
			const UPrimitiveComponent* Component = PrimitiveSceneInfo->Component;

			const FMatrix* CheckMatrix = NULL;
			const FMotionBlurInfo* MBInfo;
			if (PrimitiveSceneInfo->Scene->GetPrimitiveMotionBlurInfo(PrimitiveSceneInfo, MBInfo) == TRUE)
			{
				CheckMatrix = &(MBInfo->PreviousLocalToWorld);
			}

			// Don't draw dynamic primitives with depth-only if we're going to render their velocities anyway.
			const UBOOL bHasVelocity = View.bRequiresVelocities
				&& !PrimitiveSceneInfo->bStaticShadowing
				&& (Abs(PrimitiveSceneInfo->Component->MotionBlurScale - 1.0f) > 0.0001f 
				|| (CheckMatrix && (!Component->LocalToWorld.Equals(*CheckMatrix, 0.0001f)))
				);

			if(	!bHasVelocity &&
				PrimitiveViewRelevance.GetDPG(DPGIndex) && 
				PrimitiveSceneInfo->bUseAsOccluder &&
				// only draw opaque primitives if wireframe is disabled
				(PrimitiveViewRelevance.bOpaqueRelevance || ViewFamily.ShowFlags & SHOW_Wireframe)
				)
			{
				Drawer.SetPrimitive(PrimitiveSceneInfo);
				PrimitiveSceneInfo->Proxy->DrawDynamicElements(
					&Drawer,
					&View,
					DPGIndex
					);
			}
		}
	}
	bDirty |= Drawer.IsDirty();
	return bDirty;
}

/** 
* Renders the scene's base pass 
*
* @param DPGIndex - current depth priority group index
* @param bIsTiledRendering - TRUE if currently within a Begin/End tiled rendering block
* @return TRUE if anything was rendered
*/
UBOOL FSceneRenderer::RenderBasePass(UINT DPGIndex, UBOOL bIsTiledRendering)
{
	SCOPED_DRAW_EVENT(EventBasePass)(DEC_SCENE_ITEMS,TEXT("BasePass"));

	UBOOL bWorldDpg = (DPGIndex == SDPG_World);
	UBOOL bDirty=0;

	// only allow rendering of mesh elements with dynamic data if not rendering in a Begin/End tiling block (only applies to world dpg and if tiling is enabled)
	UBOOL bRenderDynamicData = !bIsTiledRendering || !bWorldDpg || !GUseTilingCode;
	// only allow rendering of mesh elements with static data if within the Begin/End tiling block (only applies to world dpg and if tiling is enabled)
	UBOOL bRenderStaticData = bIsTiledRendering || !bWorldDpg || !GUseTilingCode;

	// Opaque blending, depth tests and writes.
	RHISetBlendState(TStaticBlendState<>::GetRHI());
	RHISetDepthState(TStaticDepthState<TRUE,CF_LessEqual>::GetRHI());

	// Draw the scene's emissive and light-map color.
	for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
	{
		SCOPED_DRAW_EVENT(EventView)(DEC_SCENE_ITEMS,TEXT("View%d"),ViewIndex);
		SCOPE_CYCLE_COUNTER(STAT_BasePassDrawTime);

		FViewInfo& View = Views(ViewIndex);

		// Set the device viewport for the view.
		RHISetViewport(View.RenderTargetX,View.RenderTargetY,0.0f,View.RenderTargetX + View.RenderTargetSizeX,View.RenderTargetY + View.RenderTargetSizeY,1.0f);
		RHISetViewParameters(  &View, View.ViewProjectionMatrix, View.ViewOrigin );

		if( bIsTiledRendering && GUseTilingCode && bWorldDpg )
		{
			RHIMSAAFixViewport();
		}

		if( bRenderStaticData )
		{
			SCOPED_DRAW_EVENT(EventStatic)(DEC_SCENE_ITEMS,TEXT("Static"));

			// Draw the scene's base pass draw lists.
			bDirty |= Scene->DPGs[DPGIndex].BasePassNoLightMapDrawList.DrawVisible(&View,View.StaticMeshVisibilityMap);
			bDirty |= Scene->DPGs[DPGIndex].BasePassDirectionalVertexLightMapDrawList.DrawVisible(&View,View.StaticMeshVisibilityMap);
			bDirty |= Scene->DPGs[DPGIndex].BasePassSimpleVertexLightMapDrawList.DrawVisible(&View,View.StaticMeshVisibilityMap);
			bDirty |= Scene->DPGs[DPGIndex].BasePassDirectionalLightMapTextureDrawList.DrawVisible(&View,View.StaticMeshVisibilityMap);
			bDirty |= Scene->DPGs[DPGIndex].BasePassSimpleLightMapTextureDrawList.DrawVisible(&View,View.StaticMeshVisibilityMap);
			bDirty |= Scene->DPGs[DPGIndex].BasePassOmniLightDrawList.DrawVisible(&View,View.StaticMeshVisibilityMap);	// PORT3240
		}

		// Draw the dynamic non-occluded primitives using a base pass drawing policy.
		TDynamicPrimitiveDrawer<FBasePassOpaqueDrawingPolicyFactory> Drawer(&View,DPGIndex,FBasePassOpaqueDrawingPolicyFactory::ContextType(),TRUE);
		{
			SCOPED_DRAW_EVENT(EventDynamic)(DEC_SCENE_ITEMS,TEXT("Dynamic"));
			for(INT PrimitiveIndex = 0;PrimitiveIndex < View.VisibleDynamicPrimitives.Num();PrimitiveIndex++)
			{
				const FPrimitiveSceneInfo* PrimitiveSceneInfo = View.VisibleDynamicPrimitives(PrimitiveIndex);
				const FPrimitiveViewRelevance& PrimitiveViewRelevance = View.PrimitiveViewRelevanceMap(PrimitiveSceneInfo->Id);

				const UBOOL bVisible = View.PrimitiveVisibilityMap(PrimitiveSceneInfo->Id);
				const UBOOL bRelevantDPG = PrimitiveViewRelevance.GetDPG(DPGIndex) != 0;

				// Only draw the primitive if it's visible and relevant in the current DPG
				if( bVisible && bRelevantDPG && 
					// only draw opaque and masked primitives if wireframe is disabled
					(PrimitiveViewRelevance.bOpaqueRelevance || ViewFamily.ShowFlags & SHOW_Wireframe)
					// only draw static prims or dynamic prims based on tiled block (see above)
					&& (bRenderStaticData || bRenderDynamicData && PrimitiveViewRelevance.bUsesDynamicMeshElementData) )
				{
					DWORD Flags = bRenderStaticData ? 0 : FPrimitiveSceneProxy::DontAllowStaticMeshElementData;
					Flags |= bRenderDynamicData ? 0 : FPrimitiveSceneProxy::DontAllowDynamicMeshElementData;

					Drawer.SetPrimitive(PrimitiveSceneInfo);
					PrimitiveSceneInfo->Proxy->DrawDynamicElements(
						&Drawer,
						&View,
						DPGIndex,
						Flags					
						);
				}
			}
		}

		// only render decals after both the static and dynamic pass have rendered. Assumes that dynamic pass comes after static pass
		if( bRenderDynamicData )
		{
			SCOPED_DRAW_EVENT(EventLitDecals)(DEC_SCENE_ITEMS,TEXT("LitDecals"));
			// Draw decals for non-occluded primitives using a base pass drawing policy.
			for(INT PrimitiveIndex = 0;PrimitiveIndex < View.VisibleLitDecalPrimitives.Num();PrimitiveIndex++)
			{
				const FPrimitiveSceneInfo* PrimitiveSceneInfo = View.VisibleLitDecalPrimitives(PrimitiveIndex);
				const FPrimitiveViewRelevance& PrimitiveViewRelevance = View.PrimitiveViewRelevanceMap(PrimitiveSceneInfo->Id);

				const UBOOL bVisible = View.PrimitiveVisibilityMap(PrimitiveSceneInfo->Id);
				const UBOOL bRelevantDPG = PrimitiveViewRelevance.GetDPG(DPGIndex) != 0;

				// Only draw decals if the primitive is visible and relevant in the current DPG.
				if(bVisible && bRelevantDPG)
				{
					Drawer.SetPrimitive(PrimitiveSceneInfo);
					PrimitiveSceneInfo->Proxy->DrawLitDecalElements(
						&Drawer,
						&View,
						DPGIndex,
						FALSE
						);
				}
			}
		}		

		bDirty |= Drawer.IsDirty(); 

		if( bRenderDynamicData )
		{
			// Draw the base pass for the view's batched mesh elements.
			bDirty |= DrawViewElements<FBasePassOpaqueDrawingPolicyFactory>(&View,FBasePassOpaqueDrawingPolicyFactory::ContextType(),DPGIndex,TRUE);

			// Draw the view's batched simple elements(lines, sprites, etc).
			bDirty |= View.BatchedViewElements[DPGIndex].Draw(View.ViewProjectionMatrix,appTrunc(View.SizeX),appTrunc(View.SizeY),FALSE);
		}

#if 0 // XBOX
		if( DPGIndex == SDPG_World &&
			bIsTiledRendering )
		{
			// Hack to render foreground shadows onto the world when using modulated shadows.
			// We're rendering a depth-only pass for dynamic foreground prims. Then, during the shadow projection
			// pass, we have both world and resolved foreground depth values so that shadows will be projected on the
			// foreground prims as well as the world.

			SCOPED_DRAW_EVENT(EventForegroundHack)(DEC_SCENE_ITEMS,TEXT("Foreground Depths"));

			RHISetColorWriteEnable(FALSE);

			bDirty |= Scene->DPGs[SDPG_Foreground].BasePassNoLightMapDrawList.DrawVisible(&View,View.StaticMeshVisibilityMap);
			bDirty |= Scene->DPGs[SDPG_Foreground].BasePassOmniLightDrawList.DrawVisible(&View,View.StaticMeshVisibilityMap);	// PORT3240

			// using FBasePassDrawingPolicy here instead of FDepthOnlyDrawingPolicy since masked materials are not handled by the depth only policy
			TDynamicPrimitiveDrawer<FBasePassOpaqueDrawingPolicyFactory> ForegroundDrawer(&View,SDPG_Foreground,FBasePassOpaqueDrawingPolicyFactory::ContextType(),TRUE);
			for(INT PrimitiveIndex = 0;PrimitiveIndex < View.VisibleDynamicPrimitives.Num();PrimitiveIndex++)
			{
				const FPrimitiveSceneInfo* PrimitiveSceneInfo = View.VisibleDynamicPrimitives(PrimitiveIndex);
				const FPrimitiveViewRelevance& PrimitiveViewRelevance = View.PrimitiveViewRelevanceMap(PrimitiveSceneInfo->Id);
				const UBOOL bVisible = View.PrimitiveVisibilityMap(PrimitiveSceneInfo->Id);

				if(	bVisible && 
					PrimitiveViewRelevance.GetDPG(SDPG_Foreground) )
				{
					ForegroundDrawer.SetPrimitive(PrimitiveSceneInfo);
					PrimitiveSceneInfo->Proxy->DrawDynamicElements(
						&ForegroundDrawer,
						&View,
						SDPG_Foreground
						);
				}
			}

			RHISetColorWriteEnable(TRUE);

			bDirty |= ForegroundDrawer.IsDirty();
		}
#endif

	}

	return bDirty;
}

/** 
 * Issues occlusion tests if a depth only pass was not rendered.
 */
void FSceneRenderer::ConditionalBeginOcclusionTests()
{
	// Only issue occlusion queries here if we didn't after the depth only pass
	if ( !bUseDepthOnlyPass )
	{
		if( !CanBlendWithFPRenderTarget(GRHIShaderPlatform) )
		{
			// Switch to an LDR render target so that we can disable color writes while issuing occlusion queries.
			// Cards that do not support floating point blending also do not support disabling color writes on floating point render targets.
			GSceneRenderTargets.BeginRenderingPrePass();
		}

		// Perform occlusion queries for each view
		for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
		{
			SCOPED_DRAW_EVENT(EventBeginOcclude)(DEC_SCENE_ITEMS,TEXT("BeginOcclusionTests"));
			FViewInfo& View = Views(ViewIndex);

			RHISetViewParameters( &View, View.ViewProjectionMatrix, View.ViewOrigin );

			RHISetViewport(View.RenderTargetX,View.RenderTargetY,0.0f,View.RenderTargetX + View.RenderTargetSizeX,View.RenderTargetY + View.RenderTargetSizeY,1.0f);

			BeginOcclusionTests(View);
		}

		if( !CanBlendWithFPRenderTarget(GRHIShaderPlatform) )
		{
			GSceneRenderTargets.FinishRenderingPrePass();
		}
	}
}

/** 
* Renders the post process effects for a view. 
* @param DPGIndex - current depth priority group (DPG)
*/
UBOOL FSceneRenderer::RenderPostProcessEffects(UINT DPGIndex, UBOOL bAffectLightingOnly)
{
#if PORT3240_TESTHOOKS
	// PORT3240 diagnostics: -SCENEDIAG=4 skips all post process effects (final gamma copy of HDR scene color remains)
	if( GSceneDiag >= 4 && GSceneDiag != 11 )
	{
		return FALSE;
	}
#endif
	SCOPED_DRAW_EVENT(EventPP)(DEC_SCENE_ITEMS,TEXT("PostProcessEffects"));

	UBOOL bSetAllocations = FALSE;
	UBOOL bDirty = FALSE;

	for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
	{
		SCOPED_DRAW_EVENT(EventView)(DEC_SCENE_ITEMS,TEXT("View%d"),ViewIndex);

		FViewInfo& View = Views(ViewIndex);
		RHISetViewParameters(  &View, View.ViewProjectionMatrix, View.ViewOrigin );

		// render any custom post process effects
		for( INT EffectIdx=0; EffectIdx < View.PostProcessSceneProxies.Num(); EffectIdx++ )
		{
			FPostProcessSceneProxy* PPEffectProxy = &View.PostProcessSceneProxies(EffectIdx);
			// PORT3240: retail 0x10F881B5 also requires the proxy's bAffectsLightingOnly flag to match the pass
			if( PPEffectProxy && 
				PPEffectProxy->GetDepthPriorityGroup() == DPGIndex &&
				(PPEffectProxy->GetAffectsLightingOnly() != 0) == (bAffectLightingOnly != 0) )
			{
				if (!bSetAllocations)
				{
					// allocate more GPRs for pixel shaders
					RHISetShaderRegisterAllocation(32, 96);
					bSetAllocations = TRUE;
				}

				// render the effect
				bDirty |= PPEffectProxy->Render( DPGIndex,View,CanvasTransform);	// PORT3240: retail 0x10F881EC
			}
		}
	}

	if (bSetAllocations)
	{
		// restore default GPR allocation
		RHISetShaderRegisterAllocation(64, 64);
	}
	return bDirty;
}

/**
* Clears the scene color depth (stored in alpha channel) to max depth
* This is needed for depth bias blend materials to show up correctly
*/
void FSceneRenderer::ClearSceneColorDepth()
{
	//@todo: setup scene color depth for platforms that don't support floating point blending, and therefore color write mask.
	if (CanBlendWithFPRenderTarget(GRHIShaderPlatform))
	{
		SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("Clear Depth"));

		const FLinearColor ClearDepthColor(0,0,0,65530);
		
		FBatchedElements BatchedElements;
		INT V00 = BatchedElements.AddVertex(FVector4(-1,-1,0,1),FVector2D(0,0),ClearDepthColor,FHitProxyId());
		INT V10 = BatchedElements.AddVertex(FVector4(1,-1,0,1),FVector2D(1,0),ClearDepthColor,FHitProxyId());
		INT V01 = BatchedElements.AddVertex(FVector4(-1,1,0,1),FVector2D(0,1),ClearDepthColor,FHitProxyId());
		INT V11 = BatchedElements.AddVertex(FVector4(1,1,0,1),FVector2D(1,1),ClearDepthColor,FHitProxyId());

		// No alpha blending, no depth tests or writes, no backface culling.
		RHISetBlendState(TStaticBlendState<>::GetRHI());
		RHISetDepthState(TStaticDepthState<FALSE,CF_Always>::GetRHI());
		RHISetRasterizerState(TStaticRasterizerState<FM_Solid,CM_None>::GetRHI());
		RHISetColorWriteMask(CW_ALPHA);

		// Draw a quad using the generated vertices.
		BatchedElements.AddTriangle(V00,V10,V11,GWhiteTexture,BLEND_Opaque);
		BatchedElements.AddTriangle(V00,V11,V01,GWhiteTexture,BLEND_Opaque);
		BatchedElements.Draw(
			FMatrix::Identity,
			ViewFamily.RenderTarget->GetSizeX(),
			ViewFamily.RenderTarget->GetSizeY(),
			FALSE
			);

		RHISetColorWriteMask(CW_RGBA);
	}
}

/** 
* Renders the scene to capture target textures 
*/
void FSceneRenderer::RenderSceneCaptures()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("Scene Captures"));

	// disable tiling for rendering captures
	UBOOL SavedUseTilingCode = GUseTilingCode;
	GUseTilingCode = FALSE;

	for( TSparseArray<FCaptureSceneInfo*>::TConstIterator CaptureIt(Scene->SceneCaptures); CaptureIt; ++CaptureIt )
	{
		FCaptureSceneInfo* CaptureInfo = *CaptureIt;
        CaptureInfo->CaptureScene(this);
	}

	// restore tiling setting
	GUseTilingCode = SavedUseTilingCode;
}

/** Updates the game-thread actor and primitive visibility states. */
void FSceneRenderer::SaveVisibilityState()
{
	class FActorVisibilitySet : public FActorVisibilityHistoryInterface
	{
	public:

		/**
		 * Adds an actor to the visibility set.  Ensures that duplicates are not added.
		 * @param VisibleActor - The actor which is visible.
		 */
		void AddActor(const AActor* VisibleActor)
		{
			if(!VisibleActors.Find(VisibleActor))
			{
				VisibleActors.Set(VisibleActor,TRUE);
			}
		}

		// FActorVisibilityHistoryInterface
		virtual UBOOL GetActorVisibility(const AActor* TestActor) const
		{
			return VisibleActors.Find(TestActor) != NULL;
		}

	private:

		// The set of visible actors.
		TMap<const AActor*,UBOOL> VisibleActors;
	};

	// Update LastRenderTime for the primitives which were visible.
	for(INT ViewIndex = 0;ViewIndex < Views.Num();ViewIndex++)
	{
		const FViewInfo& View = Views(ViewIndex);

		// Allocate an actor visibility set for the actor.
		FActorVisibilitySet* ActorVisibilitySet = new FActorVisibilitySet;

		// check if we are freezing the frame
		FSceneViewState* ViewState = (FSceneViewState*)View.State;
		const UBOOL bIsParent = ViewState && ViewState->IsViewParent();
		if ( bIsParent )
		{
			ViewState->ParentPrimitives.Empty();
		}
#if !FINAL_RELEASE
		const UBOOL bIsFreezing = ViewState && ViewState->bIsFreezing;
#endif

		// Iterate over the visible primitives.
		for(TSparseArray<FPrimitiveSceneInfoCompact>::TConstSubsetIterator PrimitiveIt(Scene->Primitives,View.PrimitiveVisibilityMap);
			PrimitiveIt;
			++PrimitiveIt
			)
		{
			FPrimitiveSceneInfo* PrimitiveSceneInfo = PrimitiveIt->PrimitiveSceneInfo;
			// PORT3240: retail SaveVisibilityState (0x10F91860) stamps the scene info for every primitive in the visibility map and
			// records when it became visible again (+164) when it was not rendered the previous frame.
			if( ViewFamily.CurrentWorldTime - ViewFamily.DeltaWorldTime - 0.00001f > PrimitiveSceneInfo->LastRenderTime )
			{
				PrimitiveSceneInfo->PORT3240_Unknown164 = *(DWORD*)&ViewFamily.CurrentWorldTime;
			}
			PrimitiveSceneInfo->LastRenderTime = ViewFamily.CurrentWorldTime;

			// When using latent occlusion culling, this check will indicate the primitive is occluded unless it has been unoccluded the past two frames.
			// This ignores the first frame a primitive becomes visible without occlusion information and waits until the occlusion query results are available
			// the next frame before signaling to the game systems that the primitive is visible.
			const UBOOL bWasOccluded = ViewState && ViewState->WasPrimitivePreviouslyOccluded(PrimitiveIt->Component,ViewFamily.CurrentRealTime);
#if PORT3240_TESTHOOKS
			{ // PORT3240 TEMP OCCDIAG: who stamps the chimney emitter
				static INT bDiag = -1; if( bDiag < 0 ) bDiag = ParseParam(appCmdLine(),TEXT("OCCDIAG")) ? 1 : 0;
				static FName NAME_Emitter21(TEXT("Emitter_21"));
				if( bDiag && ViewFamily.CurrentWorldTime < 5.f && PrimitiveSceneInfo->Owner && PrimitiveSceneInfo->Owner->GetFName() == NAME_Emitter21 )
				{
					debugf(TEXT("OCCDIAG emitter21 wt %.3f wasocc %d ignore %d state %d origin %.0f %.0f %.0f %.0f bounds %.0f %.0f %.0f ext %.0f %.0f %.0f"), ViewFamily.CurrentWorldTime, bWasOccluded, View.bIgnoreOcclusionQueries, ViewState != NULL, View.ViewOrigin.X, View.ViewOrigin.Y, View.ViewOrigin.Z, View.ViewOrigin.W, PrimitiveIt->Bounds.Origin.X, PrimitiveIt->Bounds.Origin.Y, PrimitiveIt->Bounds.Origin.Z, PrimitiveIt->Bounds.BoxExtent.X, PrimitiveIt->Bounds.BoxExtent.Y, PrimitiveIt->Bounds.BoxExtent.Z);
				}
			}
#endif
			if(!bWasOccluded)
			{
				PrimitiveIt->Component->LastRenderTime = ViewFamily.CurrentWorldTime;
				if(PrimitiveSceneInfo->Owner)
				{
					ActorVisibilitySet->AddActor(PrimitiveSceneInfo->Owner);
					PrimitiveSceneInfo->Owner->LastRenderTime = ViewFamily.CurrentWorldTime;
				}
				if(PrimitiveSceneInfo->LightEnvironmentSceneInfo)
				{
					PrimitiveSceneInfo->LightEnvironmentSceneInfo->Component->LastRenderTime = ViewFamily.CurrentWorldTime;
				}
				// Store the primitive for parent occlusion rendering.
				if ( bIsParent )
				{
					ViewState->ParentPrimitives.Add(PrimitiveIt->Component);
				}
			}
#if !FINAL_RELEASE
			// if we are freezing the scene, then remember the primitive was rendered
			if (bIsFreezing)
			{
				ViewState->FrozenPrimitives.Add(PrimitiveIt->Component);
			}
#endif
		}
		
		// Update the view's actor visibility history with the new visibility set.
		if(View.ActorVisibilityHistory)
		{
			View.ActorVisibilityHistory->SetStates(ActorVisibilitySet);
		}
		else
		{
			delete ActorVisibilitySet;
		}
	}
}

/** 
* Global state shared by all FSceneRender instances 
* @return global state
*/
FGlobalSceneRenderState* FSceneRenderer::GetGlobalSceneRenderState()
{
	static FGlobalSceneRenderState GlobalSceneRenderState;
	return &GlobalSceneRenderState;
}


/*-----------------------------------------------------------------------------
BeginRenderingViewFamily
-----------------------------------------------------------------------------*/

/**
 * Helper function performing actual work in render thread.
 *
 * @param SceneRenderer	Scene renderer to use for rendering.
 */
static void RenderViewFamily_RenderThread( FSceneRenderer* SceneRenderer )
{
	{
		SCOPE_CYCLE_COUNTER(STAT_TotalSceneRenderingTime);

		// keep track of global frame number
		SceneRenderer->GetGlobalSceneRenderState()->FrameNumber++;

		// Commit the scene's pending light attachments.
		SceneRenderer->Scene->CommitPendingLightAttachments();

		if(SceneRenderer->ViewFamily.ShowFlags & SHOW_HitProxies)
		{
			// Render the scene's hit proxies.
			SceneRenderer->RenderHitProxies();
		}
		else
		{
			if(SceneRenderer->ViewFamily.ShowFlags & SHOW_SceneCaptureUpdates)
			{
				// Render the scene for each capture
				SceneRenderer->RenderSceneCaptures();
			}

			// Render the scene.
			SceneRenderer->Render();
		}

		// Delete the scene renderer.
		delete SceneRenderer;
	}

	INC_DWORD_STAT_BY(STAT_DrawEvents,FDrawEvent::Counter);
	STAT(FDrawEvent::Counter=0);

#if STATS && CONSOLE
	/** Update STATS with the total GPU time taken to render the last frame. */
	SET_CYCLE_COUNTER(STAT_TotalGPUFrameTime, RHIGetGPUFrameCycles(), 1);
#endif
}

void BeginRenderingViewFamily(FCanvas* Canvas,const FSceneViewFamily* ViewFamily)
{
	// Enforce the editor only show flags restrictions.
	check(GIsEditor || !(ViewFamily->ShowFlags & SHOW_EditorOnly_Mask));

	// Flush the canvas first.
	Canvas->Flush();

	if( ViewFamily->Scene )
	{
		// Set the world's "needs full lighting rebuild" flag if the scene has any uncached static lighting interactions.
		FScene* const Scene = (FScene*)ViewFamily->Scene->GetRenderScene();
		UWorld* const World = Scene->GetWorld();
		if(World && Scene->NumUncachedStaticLightingInteractions)
		{
			World->GetWorldInfo()->SetMapNeedsLightingFullyRebuilt(TRUE);
		}

#if GEMINI_TODO
		// We need to pass the scene's hit proxies through to the hit proxy consumer!
		// Otherwise its possible the hit proxy consumer will cache a hit proxy ID it doesn't have a reference for.
		// Note that the effects of not doing this correctly are minor: clicking on a primitive that moved without invalidating the viewport's
		// cached hit proxies won't work.  Is this worth the pain?
#endif

		// Construct the scene renderer.  This copies the view family attributes into its own structures.
		FSceneRenderer* SceneRenderer = ::new FSceneRenderer(ViewFamily,Canvas->GetHitProxyConsumer(),Canvas->GetFullTransform());

		ENQUEUE_UNIQUE_RENDER_COMMAND_ONEPARAMETER(
			FDrawSceneCommand,
			FSceneRenderer*,SceneRenderer,SceneRenderer,
		{
			GSceneRenderTargets.bPostProcessOnlyFamily = FALSE;	// retail 0x10F99505
			RenderViewFamily_RenderThread(SceneRenderer);
		});
	}
	else
	{
		// Construct the scene renderer.  This copies the view family attributes into its own structures.
		FSceneRenderer* SceneRenderer = ::new FSceneRenderer(ViewFamily,Canvas->GetHitProxyConsumer(),Canvas->GetFullTransform());

		ENQUEUE_UNIQUE_RENDER_COMMAND_ONEPARAMETER(
			FDrawSceneCommandPP,
			FSceneRenderer*,SceneRenderer,SceneRenderer,
		{
			GSceneRenderTargets.bPostProcessOnlyFamily = TRUE;	// retail 0x10F99183
			SceneRenderer->RenderPostProcessOnly();
			delete SceneRenderer;
		});
	}

	// We need to flush rendering commands if stats gathering is enabled to ensure that the stats are valid/ captured
	// before this function returns.
	if( ViewFamily->DynamicShadowStats )
	{
		FlushRenderingCommands();
	}
}

/*-----------------------------------------------------------------------------
	Stat declarations.
-----------------------------------------------------------------------------*/

DECLARE_STATS_GROUP(TEXT("SceneRendering"),STATGROUP_SceneRendering);
DECLARE_CYCLE_STAT(TEXT("Occlusion query time"),STAT_OcclusionQueryTime,STATGROUP_SceneRendering);
DECLARE_CYCLE_STAT(TEXT("InitViews time"),STAT_InitViewsTime,STATGROUP_SceneRendering);
DECLARE_CYCLE_STAT(TEXT("Dynamic shadow setup time"),STAT_DynamicShadowSetupTime,STATGROUP_SceneRendering);
DECLARE_CYCLE_STAT(TEXT("Translucency setup time"),STAT_TranslucencySetupTime,STATGROUP_SceneRendering);
DECLARE_CYCLE_STAT(TEXT("Total CPU rendering time"),STAT_TotalSceneRenderingTime,STATGROUP_SceneRendering);
DECLARE_CYCLE_STAT(TEXT("Total GPU rendering time"),STAT_TotalGPUFrameTime,STATGROUP_SceneRendering);

DECLARE_CYCLE_STAT(TEXT("Depth drawing time"),STAT_DepthDrawTime,STATGROUP_SceneRendering);
DECLARE_CYCLE_STAT(TEXT("Base pass drawing time"),STAT_BasePassDrawTime,STATGROUP_SceneRendering);
DECLARE_CYCLE_STAT(TEXT("Shadow volume drawing time"),STAT_ShadowVolumeDrawTime,STATGROUP_SceneRendering);
DECLARE_CYCLE_STAT(TEXT("Light function drawing time"),STAT_LightFunctionDrawTime,STATGROUP_SceneRendering);
DECLARE_CYCLE_STAT(TEXT("Lighting drawing time"),STAT_LightingDrawTime,STATGROUP_SceneRendering);
DECLARE_CYCLE_STAT(TEXT("Proj Shadow drawing time"),STAT_ProjectedShadowDrawTime,STATGROUP_SceneRendering);
DECLARE_CYCLE_STAT(TEXT("Mod Shadow drawing time"),STAT_ModulatedShadowDrawTime,STATGROUP_SceneRendering);
DECLARE_CYCLE_STAT(TEXT("Translucency drawing time"),STAT_TranslucencyDrawTime,STATGROUP_SceneRendering);

DECLARE_DWORD_COUNTER_STAT(TEXT("Culled primitives"),STAT_CulledPrimitives,STATGROUP_SceneRendering);
DECLARE_DWORD_COUNTER_STAT(TEXT("Occluded primitives"),STAT_OccludedPrimitives,STATGROUP_SceneRendering);
DECLARE_DWORD_COUNTER_STAT(TEXT("Occlusion queries"),STAT_OcclusionQueries,STATGROUP_SceneRendering);
DECLARE_DWORD_COUNTER_STAT(TEXT("Projected shadows"),STAT_ProjectedShadows,STATGROUP_SceneRendering);
DECLARE_DWORD_COUNTER_STAT(TEXT("Visible static mesh elements"),STAT_VisibleStaticMeshElements,STATGROUP_SceneRendering);
DECLARE_DWORD_COUNTER_STAT(TEXT("Visible dynamic primitives"),STAT_VisibleDynamicPrimitives,STATGROUP_SceneRendering);
DECLARE_DWORD_COUNTER_STAT(TEXT("Draw events"),STAT_DrawEvents,STATGROUP_SceneRendering);

DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Lights"),STAT_SceneLights,STATGROUP_SceneRendering);

