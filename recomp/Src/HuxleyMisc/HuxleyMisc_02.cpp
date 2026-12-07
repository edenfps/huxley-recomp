// HuxleyMisc_02.cpp - small Huxley source files, slice 02 (functions idx 60-101 of huxleymisc.tags.tsv,
// 0x112263A0 - 0x11229160; decomp/huxleymisc.c lines 2023-4213). See HuxleyMisc_02.NOTES.md.
//
// Two files are covered: ahuxleybot.cpp (path override, squad routes, translocator spec colour) and huxleyai_drone.cpp
// (AI Kismet sequence instancing). Most of the range is generated code (deleting destructors, InternalConstructors,
// IMPLEMENT_CLASS pieces, a Cast<>/ConstructObject<> instance); those are only listed in the NOTES, with a comment
// at the place where they sit in the file.
//
// Definitions that need a declaration the generated headers do not have yet are inside RECOMP_PENDING_DECLS; the
// declarations are in HuxleyMisc_02.decls.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyMisc_02.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	ahuxleybot.cpp
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x112263A0  [AHuxleyBot::OverridePathTo]  vtable +860 (slot 215 = AController::OverridePathTo)
// Called by FindPath just before the network traversal. When the route cache from the last search is still good, the bot
// keeps it (trimmed to the part between the pawn's anchor and the first end point), sets RouteDist and returns TRUE so the
// normal pathfinding is skipped. Every failed test clears bForceRefreshRoute and returns FALSE.
// Hex-Rays reuses the stack slots of EndAnchor / GoalLocation / bWeightDetours as locals; the real parameters are as below.
UBOOL AHuxleyBot::OverridePathTo(ANavigationPoint* EndAnchor, AActor* Goal, const FVector& GoalLocation, UBOOL bWeightDetours, FLOAT& BestWeight)
{
	INT PawnRadius, PawnHeight, PawnMaxFallSpeed, PawnMoveFlags;
	INT DriverRadius, DriverHeight, DriverMaxFallSpeed, DriverMoveFlags;
	UBOOL bHasDriver, bRouteValid;
	INT StartIdx, EndIdx, Idx, RouteCost, Cost;
	AVehicle* Vehicle;

	// only a route that was marked reusable, and not marked for refresh, and not while this bot is the squad's route maker
	if( !bAllowRouteReuse )					goto Reject;	// flags 0x364 & 0x40
	if( bForceRefreshRoute )				goto Reject;	// flags 0x364 & 0x80
	if( Squad && Squad->PendingSquadRouteMaker == this )	goto Reject;
	if( RouteCache.Num() <= 1 )				goto Reject;
	if( Pawn->Anchor->bEndPoint )			goto Reject;	// anchor already is an end point

	StartIdx = RouteCache.FindItemIndex(Pawn->Anchor);		// 0x11224EF0
	if( StartIdx == -1 )					goto Reject;

	// what the pawn (and, if it sits in a vehicle, the driver) needs from a ReachSpec
	PawnRadius			= (INT)Pawn->CylinderComponent->CollisionRadius;
	PawnHeight			= (INT)Pawn->CylinderComponent->CollisionHeight;
	PawnMaxFallSpeed	= (INT)(Pawn->AIMaxFallSpeedFactor * Pawn->MaxFallSpeed);
	PawnMoveFlags		= Pawn->calcMoveFlags();				// vtable +928 (slot 232)
	bHasDriver			= FALSE;
	DriverRadius = DriverHeight = DriverMaxFallSpeed = DriverMoveFlags = 0;
	Vehicle = Cast<AVehicle>(Pawn);							// 0x10BDBC50
	if( Vehicle && Vehicle->Driver )
	{
		bHasDriver			= TRUE;
		DriverRadius		= (INT)Vehicle->Driver->CylinderComponent->CollisionRadius;
		DriverHeight		= (INT)Vehicle->Driver->CylinderComponent->CollisionHeight;
		DriverMaxFallSpeed	= (INT)(Vehicle->Driver->AIMaxFallSpeedFactor * Vehicle->Driver->MaxFallSpeed);
		DriverMoveFlags		= Vehicle->Driver->calcMoveFlags();
	}

	// walk the cached route from the anchor to the first end point, summing the cost of each hop; any hop the pawn
	// (or its driver) cannot take, or that costs 10000000 or more, throws the route away
	bRouteValid = TRUE;
	RouteCost = 0;
	EndIdx = -1;
	Idx = StartIdx;
	while( EndIdx == -1 )
	{
		if( RouteCache(Idx)->bEndPoint )
		{
			EndIdx = Idx;
		}
		else if( Idx >= RouteCache.Num() - 1 || !RouteCache(Idx + 1) )
		{
			bRouteValid = FALSE;
		}
		else
		{
			UReachSpec* Spec = RouteCache(Idx)->GetReachSpecTo(RouteCache(Idx + 1));	// 0x10BECE10
			if( !Spec || !Spec->End.Nav
				|| (!Spec->supports(PawnRadius, PawnHeight, PawnMoveFlags, PawnMaxFallSpeed)	// 0x10B6A000
					&& (!bHasDriver || !Spec->supports(DriverRadius, DriverHeight, DriverMoveFlags, DriverMaxFallSpeed))) )
			{
				bRouteValid = FALSE;
			}
			else
			{
				Cost = Spec->CostFor(Pawn);					// vtable +276 (slot 69)
				if( Cost >= 10000000 && bHasDriver )
				{
					// price the hop again as the driver, who temporarily belongs to this controller
					AController* OldDriverController = Vehicle->Driver->Controller;
					Vehicle->Driver->Controller = this;
					Pawn = Vehicle->Driver;
					Cost = Spec->CostFor(Vehicle->Driver);
					Vehicle->Driver->Controller = OldDriverController;
					Pawn = Vehicle;
				}
				if( Cost < 10000000 )
					RouteCost += Cost;
				else
					bRouteValid = FALSE;
			}
		}
		Idx++;
		if( !bRouteValid )
			goto Reject;
	}

	if( !bRouteValid )								// (cannot happen, the loop above already jumped)
		goto Reject;

	{
		FLOAT dx = EndAnchor->Location.X - GoalLocation.X;
		FLOAT dy = EndAnchor->Location.Y - GoalLocation.Y;
		FLOAT dz = EndAnchor->Location.Z - GoalLocation.Z;
		FLOAT DistToGoal = appSqrt(dy * dy + dx * dx + dz * dz);
		INT LastKept = EndIdx - StartIdx - 1;
		RouteDist = (FLOAT)((DOUBLE)DistToGoal + (DOUBLE)RouteCost);

		// keep only the nodes after the anchor up to and including the end point
		RouteCache.Remove(0, StartIdx + 1);
		if( RouteCache.Num() > LastKept + 1 )
			RouteCache.Remove(LastKept + 1, RouteCache.Num() - LastKept - 1);

		// optional detour to a nearby pickup, only for pawns that are not vehicles
		if( bWeightDetours )
		{
			if( !Pawn->IsA(AVehicle::StaticClass()) )			// 0x109069F0 / 0x10A69FE0
			{
				ANavigationPoint* BestDetour = NULL;
				for( INT PathIdx = 0; PathIdx < Pawn->Anchor->PathList.Num(); PathIdx++ )
				{
					UReachSpec* Spec = Pawn->Anchor->PathList(PathIdx);
					if( Spec->End.Nav )
					{
						if( Spec->supports(PawnRadius, PawnHeight, PawnMoveFlags, PawnMaxFallSpeed) )
						{
							FLOAT SpecCost = (FLOAT)Spec->CostFor(Pawn);
							if( SpecCost < 2400.f )
							{
								UReachSpec* BackSpec = Spec->End.Nav->GetReachSpecTo(Pawn->Anchor);
								if( BackSpec && !BackSpec->IsForced() )		// vtable +288 (slot 72)
								{
									Spec->End.Nav->LastDetourWeight = Spec->End.Nav->eventDetourWeight(Pawn, SpecCost);	// 0x10C06310
									if( Spec->End.Nav->LastDetourWeight > 0.f )
										BestDetour = Spec->End.Nav;
								}
							}
						}
					}
				}
				if( BestDetour && !RouteCache.ContainsItem(BestDetour) && eventAllowDetourTo(BestDetour) )	// 0x11224F20, 0x10C06280
				{
					UReachSpec* ToFirst = BestDetour->GetReachSpecTo(RouteCache(0));
					if( ToFirst
						&& ToFirst->supports(PawnRadius, PawnHeight, PawnMoveFlags, PawnMaxFallSpeed)
						&& ToFirst->CostFor(Pawn) < 10000000 )
					{
						RouteCache.Insert(0, 1);						// 0x1090A3F0
						RouteCache(0) = BestDetour;
					}
					else
					{
						// no usable hop from the detour back onto the route: go through the anchor first
						RouteCache.Insert(0, 2);
						RouteCache(0) = BestDetour;
						RouteCache(1) = Pawn->Anchor;
					}
				}
			}
		}

		// radius of the next hop (used for steering) comes from the ReachSpec between the first two cached nodes
		if( RouteCache.Num() <= 1 )
		{
			Pawn->NextPathRadius = 0.f;
		}
		else
		{
			UReachSpec* NextSpec = RouteCache(0)->GetReachSpecTo(RouteCache(1));
			if( NextSpec )
				Pawn->NextPathRadius = (FLOAT)NextSpec->CollisionRadius;
			else
				Pawn->NextPathRadius = 0.f;
		}

		BestWeight = 1.f;
		if( Vehicle )
		{
			UReachSpec* FirstSpec = Pawn->Anchor->GetReachSpecTo(RouteCache(0));
			if( FirstSpec )
			{
				if( (!FirstSpec->supports(PawnRadius, PawnHeight, PawnMoveFlags, PawnMaxFallSpeed) || FirstSpec->CostFor(Pawn) >= 10000000)
					&& !Vehicle->eventContinueOnFoot() )	// 0x10C01B20 (FName "ContinueOnFoot", Vehicle.uc event bool)
				{
					BestWeight = 0.f;
				}
			}
		}
		return TRUE;
	}

Reject:
	bForceRefreshRoute = FALSE;
	return FALSE;
}

// 0x11226A80  [UHuxleyTranslocatorReachSpec::PathColor]  vtable +300 (slot 75, UReachSpec::PathColor; returns FPlane by hidden pointer)
FPlane UHuxleyTranslocatorReachSpec::PathColor()
{
	return FPlane(1.f, 0.5f, 1.f, 0.f);
}

#endif // RECOMP_PENDING_DECLS

// 0x11226B00  generated: UHuxleyTranslocatorReachSpec scalar deleting destructor (vtable +8; operator delete size 180)
// 0x11226B30  generated: trivial `return this` (no xrefs)

// 0x11226B40  [AHuxleyBot::FindPathToSquadRoute]  (exec thunk 0x111439C0 in HuxleyGame_01)
// Pathfinds to the squad's route objective. While the bot is on the squad's cached route (ObjectiveRouteCache) it only
// routes to a node three steps ahead (SquadRouteGoal), and the rest of the cached route is appended to RouteCache.
AActor* AHuxleyBot::FindPathToSquadRoute(UBOOL bWeightDetours)
{
	if( Squad && Squad->RouteObjective )
	{
		INT NumRoute = Squad->ObjectiveRouteCache.Num();
		if( !Pawn->ValidAnchor() || NumRoute == 0 )				// 0x10C05FA0
		{
			return FindPath(FVector(0.f, 0.f, 0.f), Squad->RouteObjective, bWeightDetours, 10000000, FALSE);		// 0x10BDCA50
		}

		AActor* Result = NULL;
		if( SquadRouteGoal && SquadRouteGoal == RouteGoal && SquadRouteGoal != Pawn->Anchor )
		{
			// already heading for the next squad goal: just continue to it
			Result = FindPath(FVector(0.f, 0.f, 0.f), SquadRouteGoal, bWeightDetours, 10000000, FALSE);
			if( Result && SquadRouteGoal != Pawn->Anchor )
				return Result;
		}

		Squad->RouteObjective->bTransientEndPoint = TRUE;			// flags 0x1C4 |= 2

		INT AnchorIdx = INDEX_NONE;
		for( INT i = 0; i < NumRoute; i++ )
		{
			if( !Squad->ObjectiveRouteCache(i) )
				break;
			if( Squad->ObjectiveRouteCache(i) == Pawn->Anchor )
			{
				AnchorIdx = i;
				break;
			}
		}

		if( AnchorIdx != INDEX_NONE )
		{
			// the anchor is on the squad route: aim three nodes ahead (or at the objective near the end of the route)
			SquadRouteGoal = Squad->RouteObjective;
			if( AnchorIdx < NumRoute - 4 )
				SquadRouteGoal = Squad->ObjectiveRouteCache(AnchorIdx + 3);
			Result = FindPath(FVector(0.f, 0.f, 0.f), SquadRouteGoal, bWeightDetours, 10000000, FALSE);
			if( SquadRouteGoal != Squad->RouteObjective )
			{
				// the rest of the squad route goes on after the nodes just pathed to
				for( INT i = AnchorIdx + 4; i < NumRoute; i++ )
					RouteCache.AddItem(Squad->ObjectiveRouteCache(i));		// 0x10BBC830
			}
			return Result;
		}

		// not on the squad route: mark its nodes as end points and path to the objective
		SquadRouteGoal = NULL;
		for( INT i = 0; i < NumRoute; i++ )
		{
			if( !Squad->ObjectiveRouteCache(i) )
				break;
			Squad->ObjectiveRouteCache(i)->bTransientEndPoint = TRUE;
		}
		return FindPath(FVector(0.f, 0.f, 0.f), Squad->RouteObjective, bWeightDetours, 10000000, FALSE);
	}

	if( !FName::SafeSuppressed((EName)773) )					// inlined: !GIsInitialized || !(Names(773).Flags & 0x1000)
	{
		// exe: GetName() then GetStateFrame()->Node (this+0x18) (UStruct*) full name; 0x10BDC6B0 builds the second string
		GLog->Logf((EName)773, TEXT("Warning: No squad route for FindPathToSquadRoute by %s in %s"), *GetName(), *GetStateFrame()->Node->GetFullName());
	}
	return NULL;
}

// 0x11226EC0  [AHuxleyBot::BuildSquadRoute]  (exec thunk 0x11143A40 in HuxleyGame_01)
// Pathfinds Iterations times to the squad's route objective; every time, the nodes of the found route (and the nodes
// their paths lead to) get a PathCost penalty that is largest in the middle of the route, so that the next iteration
// finds a different route. The routes are concatenated into Squad->ObjectiveRouteCache, the penalties are cleared.
void AHuxleyBot::BuildSquadRoute(INT Iterations)
{
	// the exe empties the cache and claims PendingSquadRouteMaker before testing Squad (crashes for a bot without squad)
	Squad->ObjectiveRouteCache.Empty();
	Squad->PendingSquadRouteMaker = this;

	if( Squad && Squad->RouteObjective && Pawn && Pawn->ValidAnchor() )
	{
		if( Iterations > 0 )
		{
			INT Remaining = Iterations;
			do
			{
				Remaining--;
				if( !FindPath(FVector(0.f, 0.f, 0.f), Squad->RouteObjective, FALSE, 10000000, FALSE) )
				{
					// no path logging gate here (no SafeSuppressed test in the exe)
					GLog->Logf((EName)773, TEXT("Warning: No squad route found in BuildSquadRoute by %s in %s"), *GetName(), *GetStateFrame()->Node->GetFullName());
					goto Done;
				}

				INT NumNodes = RouteCache.Num();
				for( INT NodeIdx = 0; NodeIdx < NumNodes; NodeIdx++ )
				{
					ANavigationPoint* Node = RouteCache(NodeIdx);
					if( Node )
					{
						// weight is the distance to the nearer end of the route, scaled so the middle gets 1000
						INT Weight = ((DOUBLE)NumNodes * 0.5 < (DOUBLE)NodeIdx) ? (NumNodes - NodeIdx) : NodeIdx;
						FLOAT Penalty = (FLOAT)((DOUBLE)(2000 / NumNodes) * (DOUBLE)Weight);
						Node->PathCost += (INT)Penalty;
						for( INT PathIdx = 0; PathIdx < Node->PathList.Num(); PathIdx++ )
						{
							UReachSpec* Spec = Node->PathList(PathIdx);
							if( Spec->End.Nav )
								Spec->End.Nav->PathCost += (INT)Penalty;
						}
					}
				}
			}
			while( Remaining > 0 );

			for( ANavigationPoint* Nav = GWorld->GetFirstNavigationPoint(); Nav; Nav = Nav->nextNavigationPoint )	// 0x10AD2BF0
				Nav->PathCost = 0;

			// RouteCache only holds the last iteration's route; it is what ends up in the squad route
			for( INT NodeIdx = 0; NodeIdx < RouteCache.Num(); NodeIdx++ )
				Squad->ObjectiveRouteCache.AddItem(RouteCache(NodeIdx));
		}
		else if( !FName::SafeSuppressed((EName)767) )				// 0x10908450
		{
			GLog->Logf((EName)767, TEXT("Invalid Iterations of %i passed to HuxleyBot::BuildSquadRoute()"), Iterations);
		}
Done:
		Squad->PendingSquadRouteMaker = NULL;
	}
}

// 0x112271D0  generated: AHuxleyBot::~AHuxleyBot body (vptr, base chain 0x109A2EB0, SavedPositions TArray dtor 0x11225FC0,
//             SoakString, GoalString, AHuxleyAI dtor 0x11178000)
// 0x11227250 / 0x112272F0 / 0x112273B0 / 0x11227450 / 0x112274F0 / 0x11227590  generated: scalar deleting destructors (vtable +8)
//             of AHuxleyBot / AHuxleyAI_Drone / AHuxleyAI_Benquo / AHuxleyAI_Covox / AHuxleyAI_OthelloBase / AHuxleyAvoidMarker
// 0x112275E0  generated: AHuxleySquadAI::~AHuxleySquadAI body (ObjectiveRouteCache dtor 0x1095B580, seven FStrings, AReplicationInfo dtor 0x10B1E0A0)
// 0x112276B0  generated: AHuxleySquadAI scalar deleting destructor
// 0x112276E0 / 0x11227800 / 0x11227830 / 0x11227860 / 0x11227890 / 0x112278C0  generated: InternalConstructor (placement new)
//             of UHuxleyTranslocatorReachSpec / AHuxleyBot / AHuxleyAI_Covox / AHuxleyAI_OthelloBase / AHuxleyAvoidMarker / AHuxleySquadAI
// 0x11227700 / 0x112278F0 / 0x112279F0 / 0x11227AF0 / 0x11227BF0 / 0x11227CF0  generated: GetPrivateStaticClass (IMPLEMENT_CLASS, AHuxleyBot.cpp lines
//             14 / 11 / 12 / 13 / 15 / 17) of UHuxleyTranslocatorReachSpec (180) / HuxleyBot (1436) / HuxleyAI_Covox (1596) /
//             HuxleyAvoidMarker (460) / HuxleySquadAI (640) / HuxleyAI_OthelloBase (1572); package "Engine" class flags 0x408408400004000

/*-----------------------------------------------------------------------------
	huxleyai_drone.cpp
-----------------------------------------------------------------------------*/

// 0x112283A0  [AHuxleyAI_Drone::DetachAISequence]  (exec thunk 0x11143BA0 in HuxleyGame_02; 0x11228650 is a 5-byte jmp to this)
// Unlinks the AI template sequence from the game sequence and forgets the instance. The instance itself is not destroyed.
void AHuxleyAI_Drone::DetachAISequence()
{
	if( AISequenceInstance )
	{
		USequence* CurrentSeqParent = Cast<USequence>(AISequenceInstance->GetOuter());		// 0x10AE8470
		check( CurrentSeqParent->ObjName == FString( TEXT( "AITemplate" )));					// HuxleyAI_Drone.cpp line 195

		USequence* GameSeq = GWorld->GetGameSequence(NULL);									// 0x10ACF890
		USequence* Template = HuxAISequence;
		GameSeq->SequenceObjects.RemoveItem(Template);										// 0x10AD11F0
		if( GWorld->HasBegunPlay() )															// 0x10AD2F30
			GameSeq->NestedSequences.RemoveItem(HuxAISequence);								// 0x10AD3F80
		AISequenceInstance = NULL;
	}
}

#if RECOMP_PENDING_DECLS

// 0x112284C0  [AHuxleyAI_Drone::CreateAITemplateSequence]  (name ours)
// Creates the "AITemplate" USequence, outered to the drone, as a child of the game sequence.
USequence* AHuxleyAI_Drone::CreateAITemplateSequence()
{
	USequence* GameSeq = GWorld->GetGameSequence(NULL);
	USequence* Template = ConstructObject<USequence>(USequence::StaticClass(), this, FName(TEXT("AITemplate"), FNAME_Add), RF_Transactional);	// 0x10AE8390
	Template->ObjName = TEXT("AITemplate");
	GameSeq->SequenceObjects.AddItem(Template);											// 0x10AD4320
	if( GWorld->HasBegunPlay() )
		GameSeq->NestedSequences.AddItem(Template);										// 0x10AD3ED0
	return Template;
}

// 0x11228700  [AHuxleyAI_Drone::InstantiateAISequence]  (name ours; called by the AttachAISequence body 0x112299C0)
// Makes sure the game sequence exists, creates the AITemplate wrapper sequence and duplicates pSeqObj into it as
// AISequenceInstance, named InstanceName (or pSeqObj's own ObjName when InstanceName is empty).
void AHuxleyAI_Drone::InstantiateAISequence(USequence* pSeqObj, const FString& InstanceName)
{
	if( pSeqObj )
	{
		if( !GWorld->GetGameSequence(NULL) )
		{
			USequence* MainSeq = ConstructObject<USequence>(USequence::StaticClass(), GWorld->CurrentLevel, FName(TEXT("Main_Sequence"), FNAME_Add), RF_Transactional);
			GWorld->SetGameSequence(MainSeq, NULL);										// 0x10AD74E0 (asserts GameSequences.Num() == 1)
		}
		if( GWorld->GetGameSequence(NULL) )
		{
			HuxAISequence = CreateAITemplateSequence();
			HuxAISequence->Modify(FALSE);												// vtable +24 (slot 6; UObject::Modify by the 2007 order)

			FString SeqName = pSeqObj->ObjName;											// 0x10902DB0
			if( InstanceName.Len() > 0 )
				SeqName = InstanceName;													// 0x10902FB0

			HuxAISequence->ClearNameUsage(FName(*SeqName, FNAME_Add), REN_None);			// 0x10BAD500
			// flag mask ~(RF_RootSet | RF_DisregardForGC) = 0xFFFFFF7FFFFFBFFF
			AISequenceInstance = Cast<USequence>(StaticDuplicateObject(pSeqObj, pSeqObj, HuxAISequence, *SeqName, ~(RF_RootSet | RF_DisregardForGC), NULL, FALSE));	// 0x109B44A0, 0x10AE8470
			HuxAISequence->ObjName = HuxAISequence->GetName();							// 0x10918B00
			HuxAISequence->SequenceObjects.AddItem(AISequenceInstance);
			AISequenceInstance->ParentSequence = HuxAISequence;
			if( GWorld->HasBegunPlay() )
				HuxAISequence->NestedSequences.AddItem(AISequenceInstance);
			AISequenceInstance->CheckParentSequencePointers();							// 0x10BAD6F0
		}
	}
}

#endif // RECOMP_PENDING_DECLS

// 0x112286D0  generated: AHuxleyAI_Publius scalar deleting destructor (vtable +8)

// 0x11228920  [AHuxleyAI_Drone::AttachAIController]  (exec thunk 0x11143C00 in HuxleyGame_02)
// Every UHuxleySeqVar_AIBot in the AI sequence instance is replaced, in every variable link that holds it, by a fresh
// UHuxleySeqVar_AIBot whose ObjValue is this drone, so the sequence's "AI Bot" variable points at this controller.
void AHuxleyAI_Drone::AttachAIController()
{
	if( AISequenceInstance )
	{
		for( INT ObjIdx = 0; ObjIdx < AISequenceInstance->SequenceObjects.Num(); ObjIdx++ )
		{
			UHuxleySeqVar_AIBot* BotVar = Cast<UHuxleySeqVar_AIBot>(AISequenceInstance->SequenceObjects(ObjIdx));		// 0x112280E0
			if( BotVar )
			{
				for( INT OpIdx = 0; OpIdx < AISequenceInstance->SequenceObjects.Num(); OpIdx++ )
				{
					USequenceOp* Op = Cast<USequenceOp>(AISequenceInstance->SequenceObjects(OpIdx));					// 0x10AE6FF0
					if( Op )
					{
						for( INT LinkIdx = 0; LinkIdx < Op->VariableLinks.Num(); LinkIdx++ )
						{
							FSeqVarLink& VarLink = Op->VariableLinks(LinkIdx);
							INT VarIdx = VarLink.LinkedVariables.FindItemIndex(BotVar);
							if( VarIdx != INDEX_NONE )
							{
								VarLink.LinkedVariables.Remove(VarIdx, 1);												// 0x10AE6800
								UHuxleySeqVar_AIBot* NewVar = ConstructObject<UHuxleySeqVar_AIBot>(UHuxleySeqVar_AIBot::StaticClass(), AISequenceInstance, NAME_None, RF_Transactional);	// 0x112282C0
								NewVar->Modify(FALSE);																	// vtable +24 (slot 6)
								NewVar->ObjValue = this;																// +0x94 (USeqVar_Object::ObjValue)
								NewVar->ParentSequence = AISequenceInstance;											// +0x4C
								VarLink.LinkedVariables.AddUniqueItem(NewVar);											// 0x10B85D40
								NewVar->OnCreated();																	// vtable +300 (slot 75)
							}
						}
					}
				}
			}
		}
	}
}

// 0x11228B60 / 0x11228B90  generated: InternalConstructor of AHuxleyAI_Benquo / AHuxleyAI_Publius
// 0x11228BC0 / 0x11228CC0 / 0x11228DC0  generated: GetPrivateStaticClass (HuxleyAI_Drone.cpp lines 3 / 4 / 5) of HuxleyAI_Drone (1572) /
//             HuxleyAI_Benquo (1596) / HuxleyAI_Publius (1616); InternalConstructor of Drone is 0x11228B30 (not in this slice)
// 0x11228EC0  generated: AHuxleyAI_Benquo::InitializePrivateStaticClass (cache global 0x123F12E4, super = Drone's 0x123F12E0)
// 0x11228FD0  generated: AHuxleyAI_Benquo::HasParentClassChanged (vtable +4)
// 0x11229010  generated: AHuxleyAI_Publius::InitializePrivateStaticClass (cache global 0x123F12E8)
// 0x11229120  generated: AHuxleyAI_Publius::HasParentClassChanged (vtable +4)

#if RECOMP_PENDING_DECLS

// 0x11229160  [AHuxleyAI_Drone::ReattachAISequence]  (name ours; called by the AttachAISequence body 0x112299C0)
// Rebuilds AISequenceInstance from AIComponent->AISequence while keeping the Kismet wiring of the old instance:
// remembers (1) every link of the parent sequence that pointed at the old instance, (2) its output links and
// (3) its variable links, detaches the old instance, creates a new one and restores the remembered links by name.
// The pSeqObj argument the caller pushes is not used by the exe.
void AHuxleyAI_Drone::ReattachAISequence(USequence* pSeqObj)
{
	INT PosX = 0, PosY = 0;
	FString OldName;
	TArray<FHuxleyAISeqConnection>	SeqInputLinks;		// v69
	TArray<FSeqOpOutputLink>		SeqOutputLinks;		// v82
	TArray<FSeqVarLink>				SeqVarLinks;		// v85

	if( AISequenceInstance )
	{
		PosX = AISequenceInstance->ObjPosX;
		PosY = AISequenceInstance->ObjPosY;
		OldName = AISequenceInstance->ObjName;

		USequence* ParentSeq = AISequenceInstance->ParentSequence;
		if( ParentSeq )
		{
			for( INT ObjIdx = 0; ObjIdx < ParentSeq->SequenceObjects.Num(); ObjIdx++ )
			{
				USequenceOp* Op = Cast<USequenceOp>(ParentSeq->SequenceObjects(ObjIdx));		// 0x10AE6FF0
				if( Op )
				{
					for( INT OutIdx = 0; OutIdx < Op->OutputLinks.Num(); OutIdx++ )
					{
						FSeqOpOutputLink& OutLink = Op->OutputLinks(OutIdx);
						for( INT LinkIdx = 0; LinkIdx < OutLink.Links.Num(); LinkIdx++ )
						{
							if( OutLink.Links(LinkIdx).LinkedOp == AISequenceInstance )
							{
								FString InputName = AISequenceInstance->InputLinks(OutLink.Links(LinkIdx).InputLinkIdx).LinkDesc;
								SeqInputLinks.AddItem(FHuxleyAISeqConnection(Op, OutIdx, InputName));	// 0x10AE8B10
							}
						}
					}
				}
			}
		}
		SeqOutputLinks = AISequenceInstance->OutputLinks;		// 0x10AEBA10 (TArray<FSeqOpOutputLink> assignment)
		SeqVarLinks = AISequenceInstance->VariableLinks;		// 0x10AEBAA0
	}

	DetachAISequence();																// 0x112283A0
	InstantiateAISequence(AIComponent->AISequence, OldName);							// 0x11228700, AISequence = *(AIComponent + 108)

	if( AISequenceInstance )
	{
		AISequenceInstance->ObjPosX = PosX;
		AISequenceInstance->ObjPosY = PosY;

		// put the remembered output link targets back, matching links by their description (case-insensitive)
		for( INT i = 0; i < SeqOutputLinks.Num(); i++ )
		{
			FSeqOpOutputLink Saved = SeqOutputLinks(i);									// 0x10AEAEF0 copy
			UBOOL bFound = FALSE;
			for( INT k = 0; k < AISequenceInstance->OutputLinks.Num(); k++ )
			{
				if( bFound )
					break;
				if( Saved.LinkDesc == AISequenceInstance->OutputLinks(k).LinkDesc )
				{
					bFound = TRUE;
					AISequenceInstance->OutputLinks(k).Links = Saved.Links;				// 0x10AE78D0
				}
			}
		}

		// same for the variable links
		for( INT i = 0; i < SeqVarLinks.Num(); i++ )
		{
			FSeqVarLink Saved = SeqVarLinks(i);											// 0x10AEAFD0 copy
			UBOOL bFound = FALSE;
			for( INT k = 0; k < AISequenceInstance->VariableLinks.Num(); k++ )
			{
				if( bFound )
					break;
				if( Saved.LinkDesc == AISequenceInstance->VariableLinks(k).LinkDesc )
				{
					bFound = TRUE;
					AISequenceInstance->VariableLinks(k).LinkedVariables = Saved.LinkedVariables;
				}
			}
		}

		// reconnect the links of the parent sequence that pointed at the old instance
		if( AISequenceInstance->ParentSequence )
		{
			for( INT i = 0; i < SeqInputLinks.Num(); i++ )
			{
				INT InputIdx = -1;
				if( AISequenceInstance->InputLinks.Num() > 0 )
				{
					for( INT k = 0; InputIdx == -1 && k < AISequenceInstance->InputLinks.Num(); k++ )
					{
						if( SeqInputLinks(i).InputLinkDesc == AISequenceInstance->InputLinks(k).LinkDesc )
							InputIdx = k;
					}
					if( InputIdx == -1 )
						continue;

					USequenceOp* ConnOp = SeqInputLinks(i).ConnOp;
					check( SeqInputLinks( i ).OutputConnIndex < ConnOp->OutputLinks.Num() );		// HuxleyAI_Drone.cpp line 132
					FSeqOpOutputLink& OutLink = ConnOp->OutputLinks(SeqInputLinks(i).OutputConnIndex);
					INT NewIdx = OutLink.Links.AddZeroed();
					OutLink.Links(NewIdx).LinkedOp = AISequenceInstance;
					OutLink.Links(NewIdx).InputLinkIdx = InputIdx;
				}
			}
		}
	}
}

#endif // RECOMP_PENDING_DECLS

// 0x112280E0 / 0x112282C0 (not in this slice, used above)  generated: Cast<UHuxleySeqVar_AIBot>, ConstructObject<UHuxleySeqVar_AIBot>
