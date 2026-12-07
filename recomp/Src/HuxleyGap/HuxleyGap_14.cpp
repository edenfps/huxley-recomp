// HuxleyGap_14.cpp - unattributed functions idx 1230-1278 of decomp/huxleygap.tags.tsv (0x11222B70 .. 0x11228210+),
// huxleygap.c lines 25078-26848. See HuxleyGap_14.NOTES.md for the 49-function table.
//
// 49 functions: 24 are real source (below), 21 are generated (IMPLEMENT_CLASS pieces, an InternalConstructor, empty stubs) and
// 4 are already defined in HuxleyMisc_01/02; the last 25 are only listed in the NOTES. Everything real is AHuxleyBot
// (ahuxleybot.cpp) or AHuxleyAI_Drone (huxleyai_drone.cpp) code, plus one UHuxleyTranslocatorReachSpec override.
//
// Definitions that need a declaration the generated headers do not have yet sit inside #if RECOMP_PENDING_DECLS
// (the declarations are in HuxleyGap_14.decls).
//
// Exe facts used in several places (verified in the disassembly):
//  - GWorld is the global at 0x123DA1FC; `GWorld->GetWorldInfo()` is the double dereference the exe inlines.
//  - 0x10B7BA00 = UWorld::SingleLineCheck(FCheckResult& Hit, AActor* SourceActor, const FVector& End, const FVector& Start,
//    DWORD TraceFlags, const FVector& Extent, <last arg 0>). 8838 = 0x2286 are the trace flags used by all four callers.
//  - 0x10AEFFC0 = FCheckResult::FCheckResult(FLOAT InTime = 1.f, FCheckResult* InNext = NULL).
//  - 0x10C09710 = APawn::findPathToward, 0x10BDB350 = AController::SetPath(1), 0x10BDCA50 = AController::FindPath,
//    0x10C05FA0 = APawn::ValidAnchor, 0x10BECE10 = ANavigationPoint::GetReachSpecTo, 0x10B6A000 = UReachSpec::supports,
//    0x10B16BB0 = AActor::GetCylinderExtent, 0x10B16E00 = AActor::IsOverlapping, 0x10BC5F50 = APawn::NewFallVelocity,
//    0x10A196F0 = FVector::Normalize(Tolerance), 0x10959170 = FVector::operator/(FLOAT), 0x109F2760 = FVector::operator*(FLOAT),
//    0x1093DD40 = appFrand(), 0x10957360 = Clamp<FLOAT>, 0x10907960 = Min<FLOAT>, 0x1095D9C0 = UObject::IsProbing(FName).
//  - Cast<> instances: 0x10AD0930 Cast<ANavigationPoint>, 0x10B5B0F0 Cast<APawn>, 0x111AF1A0 Cast<AHuxleyBot>,
//    0x10AE6FF0 Cast<USequenceOp>, 0x10B150F0 Cast<UCylinderComponent>.
//  - The Bot event wrappers called here are generated code in the slice before this one: 0x11222340 eventRatePickup,
//    0x112223F0 eventSuperDesireability, 0x11222440 eventMissedDodge, 0x11222530 eventSpecialJumpTo,
//    0x112225F0 eventTranslocateTo, 0x11222630 eventMayDodgeToMoveTarget.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// Latent action numbers the bot natives store in FStateFrame::LatentAction (GNatives[LatentAction] is the poll function).
// Names are ours; 512 is not used in this slice.
#define HX_AI_PollWaitToSeeEnemy		511		// polled by 0x11223270
#define HX_AI_PollLatentWhatToDoNext	513		// polled by 0x112232F0

// Retail AActor vtable +672 (slot 168, base 0x10C03030, never overridden in the cases below) = AActor::BlockedByVehicle: TRUE when the
// actor collides with actors (AActor bit 0x40000 at +0x80) and any entry of its Touching array answers a nonzero AActor::GetAVehicle
// (retail slot 181, only AVehicle overrides it) -- i.e. "is overlapping a vehicle". The engine now has both virtuals at the retail slots.
static inline UBOOL GapActorIsOverlappingVehicle(AActor* Actor)
{
	return Actor->BlockedByVehicle();
}

// UAdvancedReachSpec::StaticClass() is the class getter 0x10A63C00 (global 0x123DB5D0), used by the IsA tests below.

// 0x10B7F750  non-virtual engine function on USequenceEvent used only by 0x11228210. Not in the 490 headers and not the
// 490 USequenceEvent::CheckActivate (that one takes originator/instigator): 3240 version with one argument.
// Body: bEnabled && (bClientSideOnly ? IsClient : IsServer) && (MaxTriggerCount == 0 || TriggerCount < MaxTriggerCount),
// then (if !bTest) ActivateEvent(NULL, NULL, NULL, 0, 0) through vtable +400, return TRUE.
extern UBOOL HuxleyEngine_SequenceEvent_ActivateSimple(USequenceEvent* Event, UBOOL bTest);		// 0x10B7F750

/*-----------------------------------------------------------------------------
	ahuxleybot.cpp  -  node evaluator
-----------------------------------------------------------------------------*/

// 0x11223760  [cdecl, FLOAT (*)(ANavigationPoint*, APawn*, FLOAT) = APawn::NodeEvaluator]
// Node evaluator handed to APawn::findPathToward by FindBestInventoryPath. Rates the DroppedPickup cached on a navigation
// point, then the pickup factory of the point (following ReplacementFactory while the factory is not probing Touch).
// Returns 2.0 as an "unbeatable" weight, otherwise a weight (rate / distance) or the best weight found so far (0 when
// nothing rated). EXE QUIRKS kept: the DroppedPickup branch re-reads N->InventoryCache after it may have cleared it, and
// the weight of that branch is only used when it beats BestWeight.
static FLOAT HuxleyBot_InventoryEval(ANavigationPoint* N, APawn* P, FLOAT BestWeight)
{
	FLOAT Weight = 0.f;											// exe: v13, the value returned when nothing beats BestWeight

	ADroppedPickup* Dropped = N->InventoryCache;				// +604
	if (Dropped)
	{
		FLOAT PathDist = (FLOAT)N->visitedWeight;				// +560, an INT converted to float
		if (Dropped->LifeSpan * P->GroundSpeed > PathDist)
		{
			FLOAT Rate = 0.f;
			FLOAT Dist = PathDist + N->InventoryDist;			// +608
			if (Dist < 1.f)
			{
				Dist = 1.f;
			}
			AInventory* Inv = Dropped->Inventory;
			if (Dropped->bDeleteMe || Inv == NULL || Inv->bDeleteMe)
			{
				N->InventoryCache = NULL;
			}
			else if (Inv->MaxDesireability / Dist > BestWeight)
			{
				Rate = P->Controller->eventRatePickup(Dropped, Inv->GetClass());	// 0x11222340
			}
			Weight = Rate / Dist;
			if (Weight > BestWeight && !GapActorIsOverlappingVehicle(N->InventoryCache))	// AActor vtable +672 (slot 168), unnamed
			{
				if (Rate >= 1.f)
				{
					return 2.f;
				}
				BestWeight = Rate / Dist;
			}
		}
	}

	ANavigationPoint* Nav = N;
	APickupFactory* Pickup = Nav->GetAPickupFactory();			// vtable +828 (slot 207)
	if (Pickup == NULL)
	{
		return Weight;
	}
	// walk to the replacement factory while this one is not probing Touch
	for (APickupFactory* Replacement = Pickup->ReplacementFactory; Replacement != NULL; Replacement = Replacement->ReplacementFactory)
	{
		FStateFrame* StateFrame = Pickup->GetStateFrame();
		if (StateFrame == NULL || (StateFrame->ProbeMask & 0x2000) != 0)	// 0x2000 = probe NAME_Touch (313 - 300)
		{
			break;
		}
		Pickup = Replacement;
	}

	INT PathWeight = N->visitedWeight;
	if (PathWeight <= 1)
	{
		PathWeight = 1;
	}
	FLOAT Dist = (FLOAT)PathWeight;

	if (Pickup->bDeleteMe
		|| (!Pickup->IsProbing(NAME_Touch)
			&& (!Pickup->bPredictRespawns || P->Controller->RespawnPredictionTime <= Pickup->LatentFloat)))
	{
		return Weight;
	}
	if (Pickup->MaxDesireability / Dist <= BestWeight)
	{
		return Weight;
	}
	FLOAT PickupRate = P->Controller->eventRatePickup(Pickup, Pickup->InventoryType);	// 0x11222340
	if (!Pickup->IsProbing(NAME_Touch))
	{
		Dist = P->GroundSpeed * Pickup->LatentFloat + Dist;
	}
	if (Dist * Weight > PickupRate)
	{
		return Weight;
	}
	DOUBLE Needed = Dist * BestWeight;
	if (Needed > PickupRate || GapActorIsOverlappingVehicle(Pickup))
	{
		return Weight;
	}
	if (PickupRate >= 1.f && PickupRate > Needed)
	{
		return 2.f;
	}
	return PickupRate / Dist;
}

/*-----------------------------------------------------------------------------
	AHuxleyBot  -  natives (ahuxleybot.cpp)
-----------------------------------------------------------------------------*/

// 0x11223140  [AHuxleyBot::FindBestSuperPickup]  vtable +948 (slot 237), called by execFindBestSuperPickup
// Marks every super pickup that is worth walking to as an end point (bTransientEndPoint) and pathfinds to the last marked
// navigation point, at most MaxDist away. EXE QUIRK: the point remembered is the last one whose bTransientEndPoint is set
// when the list is walked, including points that were already marked before this call.
AActor* AHuxleyBot::FindBestSuperPickup(FLOAT MaxDist)
{
	ANavigationPoint* BestNav = NULL;
	if (Pawn == NULL)
	{
		return NULL;
	}
	bPreparingMove = FALSE;											// Controller flags +0x1D4 & ~0x1000
	PendingMover = NULL;											// +0x250
	for (ANavigationPoint* N = GWorld->GetWorldInfo()->NavigationPointList; N != NULL; N = N->nextNavigationPoint)
	{
		APickupFactory* Pickup = N->GetAPickupFactory();			// vtable +828 (slot 207)
		if (Pickup != NULL
			&& Pickup->bIsSuperItem
			&& (Pickup->GetStateFrame() == NULL || (Pickup->GetStateFrame()->ProbeMask & 0x2000) != 0)	// IsProbing(NAME_Touch)
			&& !GapActorIsOverlappingVehicle(Pickup)					// AActor vtable +672 (slot 168), unnamed
			&& eventSuperDesireability(Pickup) > 0.f)				// 0x112223F0
		{
			Pickup->bTransientEndPoint = TRUE;
		}
		if (N->bTransientEndPoint)
		{
			BestNav = N;
		}
	}
	return FindPath(FVector(0.f, 0.f, 0.f), BestNav, TRUE, (INT)MaxDist, FALSE);		// 0x10BDCA50
}

// 0x11223240  [AHuxleyBot::WaitToSeeEnemy]  native latent function (called by execWaitToSeeEnemy)
// Looks at the enemy until the pawn has turned to it (polled by execPollWaitToSeeEnemy).
void AHuxleyBot::WaitToSeeEnemy()
{
	if (Pawn != NULL && Enemy != NULL)
	{
		Focus = Enemy;
		GetStateFrame()->LatentAction = HX_AI_PollWaitToSeeEnemy;	// exe stores a full DWORD (FStateFrame +0x28)
	}
}

#if RECOMP_PENDING_DECLS

// 0x11223270  [AHuxleyBot poll native for latent action 511]  registered in GNatives, not named in any table
// Keeps waiting while the enemy was seen in the last 0.1 s and the pawn has not reached the desired rotation; any other
// case (no pawn/enemy included) finishes the latent action.
void AHuxleyBot::execPollWaitToSeeEnemy(FFrame& Stack, RESULT_DECL)
{
	if (Pawn != NULL && Enemy != NULL)
	{
		if (GWorld->GetWorldInfo()->TimeSeconds - LastSeenTime <= 0.1)
		{
			if (Pawn->ReachedDesiredRotation())						// vtable +876 (slot 219)
			{
				GetStateFrame()->LatentAction = 0;
			}
		}
	}
	else
	{
		GetStateFrame()->LatentAction = 0;
	}
}

IMPLEMENT_FUNCTION(AHuxleyBot, HX_AI_PollWaitToSeeEnemy, execPollWaitToSeeEnemy);	// retail GRegisterNative(511, ...)
#endif

// 0x112232E0  [AHuxleyBot::LatentWhatToDoNext]  native latent function (called by execLatentWhatToDoNext)
void AHuxleyBot::LatentWhatToDoNext()
{
	GetStateFrame()->LatentAction = HX_AI_PollLatentWhatToDoNext;	// exe stores a full DWORD
}

#if RECOMP_PENDING_DECLS

// 0x112232F0  [AHuxleyBot poll native for latent action 513]  registered in GNatives, not named in any table
// Finishes the latent action when there is no pawn, no decision component or the component is not triggered.
void AHuxleyBot::execPollLatentWhatToDoNext(FFrame& Stack, RESULT_DECL)
{
	if (Pawn == NULL || DecisionComponent == NULL || !DecisionComponent->bTriggered)
	{
		GetStateFrame()->LatentAction = 0;
	}
}

IMPLEMENT_FUNCTION(AHuxleyBot, HX_AI_PollLatentWhatToDoNext, execPollLatentWhatToDoNext);	// retail GRegisterNative(513, ...)
#endif

// 0x11223320  [AHuxleyBot::CanMakePathTo]  native, called by execCanMakePathTo
// TRUE when the bot can walk straight from its current path to navigation point A through the end of the path: the current
// path and the reach spec from its end to A are both plain walking specs the pawn supports, A is not an advanced spec and
// is not blocked, nothing is in the way eye-level to A, and the end of the current path lies within the narrower spec
// radius of the line pawn->A.
UBOOL AHuxleyBot::CanMakePathTo(AActor* A)
{
	UBOOL bResult = FALSE;
	ANavigationPoint* Nav = Cast<ANavigationPoint>(A);				// 0x10AD0930
	if (Nav == NULL)
	{
		return bResult;
	}
	if (!Pawn->ValidAnchor())										// 0x10C05FA0
	{
		return bResult;
	}
	UReachSpec* Spec1 = CurrentPath;								// +0x230
	if (Spec1 == NULL || (Spec1->reachFlags & 1) != Spec1->reachFlags)
	{
		return bResult;
	}
	UReachSpec* Spec2 = Spec1->End.Nav->GetReachSpecTo(Nav);		// 0x10BECE10, End = +0x5C
	if (Spec2 == NULL || (Spec2->reachFlags & 1) != Spec2->reachFlags)
	{
		return bResult;
	}

	INT MaxFallSpeed = (INT)(Pawn->AIMaxFallSpeedFactor * Pawn->MaxFallSpeed);
	INT Height = (INT)Pawn->CylinderComponent->CollisionHeight;
	INT Radius = (INT)Pawn->CylinderComponent->CollisionRadius;
	if (!Spec2->supports(Radius, Height, Pawn->calcMoveFlags(), MaxFallSpeed))	// 0x10B6A000, calcMoveFlags = vtable +928 (slot 232)
	{
		return bResult;
	}
	if (Spec2->IsA(UAdvancedReachSpec::StaticClass()) || Spec2->CostFor(Pawn) >= 10000000)	// CostFor = vtable +276 (slot 69)
	{
		return bResult;
	}

	FCheckResult Hit(1.f);											// 0x10AEFFC0
	FVector Start(Pawn->Location.X + 0.f, Pawn->Location.Y + 0.f, Pawn->Location.Z + Pawn->EyeHeight);
	GWorld->SingleLineCheck(Hit, this, Nav->Location, Start, 8838, FVector(0.f, 0.f, 0.f));	// SourceActor is the controller itself
	if (Hit.Actor != NULL)
	{
		return bResult;
	}

	FLOAT MinRadius = Min((FLOAT)Spec1->CollisionRadius, (FLOAT)Spec2->CollisionRadius);	// 0x10907960
	FVector ToNav = Nav->Location - Pawn->Location;
	FVector Dir = ToNav.SafeNormal();
	FVector ToPathEnd = Spec1->End.Nav->Location - Pawn->Location;
	FLOAT Along = ToPathEnd | Dir;
	FVector Closest = Pawn->Location + Dir * Along;
	FVector Off = Spec1->End.Nav->Location - Closest;
	return MinRadius * MinRadius > Off.SizeSquared();
}

// 0x11223A10  [AHuxleyBot::FindBestInventoryPath]  native, called by execFindBestInventoryPath
// Walks to the pickup cached on the pawn's anchor when it is still worth it, otherwise pathfinds with the inventory
// evaluator; MinWeight is the weight to beat and receives the weight found.
AActor* AHuxleyBot::FindBestInventoryPath(FLOAT& MinWeight)
{
	AActor* Result = NULL;
	if (Pawn == NULL)
	{
		return NULL;
	}
	bPreparingMove = FALSE;
	if (Pawn->ValidAnchor())										// 0x10C05FA0
	{
		ANavigationPoint* Anchor = Pawn->Anchor;
		ADroppedPickup* Cache = Anchor->InventoryCache;
		if (Cache != NULL && Cache->InventoryClass != NULL)			// ADroppedPickup +0x1C8
		{
			if (Cache->bDeleteMe)
			{
				Anchor->InventoryCache = NULL;
			}
			else if (eventRatePickup(Cache, Cache->InventoryClass) > 0.f)		// 0x11222340
			{
				if (Pawn->actorReachable(Pawn->Anchor->InventoryCache, 0, 0))	// vtable +892 (slot 223)
				{
					return Pawn->Anchor->InventoryCache;
				}
				Pawn->Anchor->InventoryCache = NULL;
			}
		}
	}
	INT MaxPathLength = 0;
	if (MinWeight > 0.f)
	{
		FLOAT Scaled = (FLOAT)(10.0 / MinWeight);
		MaxPathLength = (INT)Scaled;
	}
	FLOAT Found = Pawn->findPathToward(NULL, FVector(0.f, 0.f, 0.f), HuxleyBot_InventoryEval, MinWeight, FALSE, MaxPathLength, FALSE, 100);	// 0x10C09710
	MinWeight = Found;
	if (Found > 0.f)
	{
		Result = SetPath(1);										// 0x10BDB350
	}
	return Result;
}

/*-----------------------------------------------------------------------------
	AHuxleyBot  -  AController virtual overrides (ahuxleybot.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x112248D0  vtable +844 (slot 211 = AController::PrepareForMove)
// The base gives the ReachSpec a chance to prepare (Path->PrepareForMove(this), vtable +284 slot 71); if that fails and the
// pawn is walking, within step height of the spec's end, and the spec is a plain walking spec, the bot may dodge to the
// move target with probability DodgeToGoalPct (event MayDodgeToMoveTarget). When the dodge event changed the move target
// away from NavGoal the move is cancelled (NULL, NextRoutePath cleared).
// EXE QUIRK: the exe also calls Cast<ANavigationPoint>(MoveTarget) (0x10AD0930) there and drops the result.
UReachSpec* AHuxleyBot::PrepareForMove(ANavigationPoint* NavGoal, UReachSpec* Path)
{
	UReachSpec* Result = Path;
	if (!Path->PrepareForMove(this))
	{
		if (Pawn->Physics == PHYS_Walking
			&& Pawn->Location.Z + Pawn->MaxStepHeight >= Path->End.Nav->Location.Z)
		{
			if (!Path->IsA(UAdvancedReachSpec::StaticClass())
				&& (Path->reachFlags & 1) == Path->reachFlags
				&& DodgeToGoalPct > appFrand())							// 0x1093DD40
			{
				eventMayDodgeToMoveTarget();							// 0x11222630
				if (NavGoal != MoveTarget)
				{
					Result = NULL;
					NextRoutePath = NULL;								// +0x234
				}
			}
		}
	}
	return Result;
}

// 0x112241D0  vtable +880 (slot 220 = AController::PostPollMove; name from the 490 header order, slots 217/218 pinned)
// Steers the pawn's acceleration away from the two avoid markers it overlaps (FearSpots, weighted by FearFactor). Spots
// that are destroyed or no longer overlapped are dropped. Only rotates the acceleration, its length is kept.
// EXE QUIRKS: IsOverlapping is called on the controller itself (this), not on the pawn; the "flip" test in the head-on case
// compares Side against Side*2 (always >= 0), so it never flips.
void AHuxleyBot::PostPollMove()
{
	if (Pawn->Acceleration.X != 0.f || Pawn->Acceleration.Y != 0.f || Pawn->Acceleration.Z != 0.f)
	{
		FVector Avoid(0.f, 0.f, 0.f);
		for (INT i = 0; i < 2; i++)
		{
			AHuxleyAvoidMarker* Spot = FearSpots[i];
			if (Spot != NULL)
			{
				if (Spot->bDeleteMe)
				{
					FearSpots[i] = NULL;
				}
				else if (IsOverlapping(Spot, NULL))						// 0x10B16E00
				{
					FVector Diff = Pawn->Location - Spot->Location;
					Avoid += Diff * Spot->FearFactor;
				}
				else
				{
					FearSpots[i] = NULL;
				}
			}
		}
		if (Avoid.X != 0.f || Avoid.Y != 0.f || Avoid.Z != 0.f)
		{
			Avoid.Normalize(SMALL_NUMBER);								// 0x10A196F0
			FLOAT AccelSize = appSqrt(Pawn->Acceleration.X * Pawn->Acceleration.X + Pawn->Acceleration.Y * Pawn->Acceleration.Y + Pawn->Acceleration.Z * Pawn->Acceleration.Z);
			FLOAT InvSize = 1.f / AccelSize;
			FVector AccelDir(Pawn->Acceleration.X * InvSize, Pawn->Acceleration.Y * InvSize, Pawn->Acceleration.Z * InvSize);
			FLOAT Dot = AccelDir | Avoid;
			if (Dot <= 0.7f)
			{
				if (Dot < -0.7f)
				{
					FVector Side = (AccelDir ^ FVector(0.f, 0.f, 1.f)).SafeNormal();
					Avoid = Side * 2.f;
					if ((Side | Avoid) < 0.f)
					{
						Avoid = Avoid * -1.f;
					}
				}
				FVector NewDir = (AccelDir + Avoid).SafeNormal();
				Pawn->Acceleration = NewDir;
				Pawn->Acceleration = Pawn->Acceleration * AccelSize;
			}
		}
	}
}

// 0x11224B40  vtable +900 (slot 225 = AController::ForceReached)
// While the bot's last blocking vehicle overlaps the navigation point (height and radius), the point counts as reached when
// the vehicle's ReachedBy (vtable +664, slot 166) says so for the pawn. When the point is the current MoveTarget the
// blocking vehicle is forgotten.
UBOOL AHuxleyBot::ForceReached(ANavigationPoint* Nav, const FVector& TestPosition)
{
	AVehicle* Blocker = LastBlockingVehicle;
	if (Pawn != NULL && Blocker != NULL && !Blocker->bDeleteMe && Blocker != Pawn)
	{
		UCylinderComponent* NavCyl = Nav->CylinderComponent;
		UCylinderComponent* BlockerCyl = Blocker->CylinderComponent;
		FLOAT DeltaZ = Blocker->Location.Z - Nav->Location.Z;
		if (NavCyl->CollisionHeight + BlockerCyl->CollisionHeight > Abs(DeltaZ))
		{
			FVector Delta = Blocker->Location - Nav->Location;
			if (NavCyl->CollisionRadius + BlockerCyl->CollisionRadius > Delta.Size2D()		// 0x109F2500
				&& Blocker->ReachedBy(Pawn, TestPosition, Nav->Location))					// vtable +664 (slot 166)
			{
				return TRUE;
			}
		}
	}
	if (Nav == MoveTarget)
	{
		LastBlockingVehicle = NULL;
	}
	return FALSE;
}

// 0x11224A20  vtable +904 (slot 226 = AController::SetRotationRate; FRotator returned through a hidden pointer)
// Yaw rate: against the focused enemy the pawn turns at AcquisitionYawRate until it has acquired the target (or the enemy is
// invisible), else at the larger of the pawn's and the controller's yaw rate; without an enemy focus it is twice the yaw
// difference clamped to [pawn rate, 2 * pawn rate]. Pitch, yaw and roll all get the same value.
FRotator AHuxleyBot::SetRotationRate(FLOAT DeltaTime)
{
	if (bForceDesiredRotation)											// Controller flags +0x1D4 bit 16
	{
		Pawn->DesiredRotation = DesiredRotation;						// +0x180 copied from this controller
	}
	INT DeltaYaw = (INT)(WORD)Rotation.Yaw - Pawn->DesiredRotation.Yaw;
	if (DeltaYaw < 0)
	{
		DeltaYaw = Pawn->DesiredRotation.Yaw - (INT)(WORD)Rotation.Yaw;
	}
	INT Rate;
	INT AbsDelta = DeltaYaw;
	if (Enemy != NULL && Focus == Enemy)
	{
		if (!bEnemyAcquired || Enemy->IsInvisible())					// APawn::IsInvisible, vtable +804 (slot 201)
		{
			Rate = AcquisitionYawRate;
		}
		else if (Pawn->RotationRate.Yaw < RotationRate.Yaw)
		{
			Rate = RotationRate.Yaw;
		}
		else
		{
			Rate = Pawn->RotationRate.Yaw;
		}
		if (AbsDelta < 2048 || AbsDelta > 63287)
		{
			bEnemyAcquired = TRUE;
		}
	}
	else
	{
		if (DeltaYaw > 0x8000)
		{
			AbsDelta = 0x10000 - DeltaYaw;
		}
		INT PawnRate = Pawn->RotationRate.Yaw;
		if (2 * AbsDelta >= PawnRate)
		{
			Rate = 2 * AbsDelta;
			if (2 * AbsDelta >= 2 * PawnRate)
			{
				Rate = 2 * PawnRate;
			}
		}
		else
		{
			Rate = PawnRate;
		}
	}
	INT Scaled = (INT)((DOUBLE)Rate * DeltaTime);
	return FRotator(Scaled, Scaled, Scaled);
}

// 0x11223BD0  vtable +912 (slot 228 = AController::PreAirSteering; DeltaTime unused)
// During a planned jump (Skill >= 2) the pawn is accelerated against the recorded impact velocity so that it lands on target;
// otherwise the recorded impact velocity is cleared. The acceleration is applied only while the pawn is rising or in low gravity.
void AHuxleyBot::PreAirSteering(FLOAT DeltaTime)
{
	if (Pawn != NULL && (ImpactVelocity.X != 0.f || ImpactVelocity.Y != 0.f || ImpactVelocity.Z != 0.f))
	{
		if (bPlannedJump && Skill >= 2.f)
		{
			if (Pawn->Velocity.Z >= 0.f || Pawn->GetGravityZ() <= GWorld->GetWorldInfo()->DefaultGravityZ * 0.9)	// GetGravityZ = vtable +308 (slot 77)
			{
				FLOAT AccelRate = Pawn->AccelRate;
				Pawn->Acceleration.X = ImpactVelocity.X * -1.f * AccelRate;
				Pawn->Acceleration.Y = ImpactVelocity.Y * -1.f * AccelRate;
				Pawn->Acceleration.Z = AccelRate * (ImpactVelocity.Z * -1.f);
				Pawn->Acceleration.Z = 0.f;
			}
		}
		else
		{
			ImpactVelocity = FVector(0.f, 0.f, 0.f);
		}
	}
}

// 0x11223D50  vtable +916 (slot 229 = AController::PostAirSteering)
// Re-integrates the recorded impact velocity with the pawn's acceleration (NewFallVelocity); it is dropped once it points
// against its old direction.
void AHuxleyBot::PostAirSteering(FLOAT DeltaTime)
{
	if (ImpactVelocity.X != 0.f || ImpactVelocity.Y != 0.f || ImpactVelocity.Z != 0.f)
	{
		FVector Old = ImpactVelocity;
		ImpactVelocity = Pawn->NewFallVelocity(Old, Pawn->Acceleration, DeltaTime);		// 0x10BC5F50
		FLOAT Dot = ImpactVelocity.Y * Old.Y + ImpactVelocity.X * Old.X + ImpactVelocity.Z * Old.Z;
		if (Dot < 0.f)
		{
			ImpactVelocity = FVector(0.f, 0.f, 0.f);
		}
	}
}

// 0x11223E90  vtable +920 (slot 230 = AController::PostPhysFalling; DeltaTime unused)
// After a dodge (bInDodgeMove) the bot calls MissedDodge when the pawn is falling below DodgeLandZ (+10) and two floor checks
// along its velocity find no floor. The flag is cleared first, so a return from the degenerate-velocity path still clears it.
// EXE QUIRKS: the second check starts at the controller's own Location and uses the controller's GetCylinderExtent
// (this, not the pawn); the first check uses Location - (0,0,CollisionHeight) of the pawn as its start.
void AHuxleyBot::PostPhysFalling(FLOAT DeltaTime)
{
	if (!bInDodgeMove)
	{
		return;
	}
	if (Pawn->Velocity.Z < 0.f && DodgeLandZ + 10.f > Pawn->Location.Z)
	{
		bInDodgeMove = FALSE;
		FLOAT Height = Pawn->CylinderComponent->CollisionHeight;
		FVector Start(Pawn->Location.X - 0.f, Pawn->Location.Y - 0.f, Pawn->Location.Z - Height);

		FLOAT SquareSum = Pawn->Velocity.Z * Pawn->Velocity.Z + Pawn->Velocity.X * Pawn->Velocity.X + Pawn->Velocity.Y * Pawn->Velocity.Y;
		FVector Dir;
		if (SquareSum == 1.f)
		{
			Dir = Pawn->Velocity;
		}
		else
		{
			if (SquareSum < SMALL_NUMBER)
			{
				return;
			}
			Dir = Pawn->Velocity.SafeNormal();
		}
		if (Dir.Z != 0.f)
		{
			FLOAT AbsZ = Abs(Dir.Z);
			FLOAT Reach = Pawn->MaxStepHeight + Pawn->MaxStepHeight + 20.f;
			FVector Scaled = Dir * Reach;
			FVector Step = Scaled / AbsZ;								// 0x10959170
			FCheckResult Hit(1.f);										// 0x10AEFFC0
			FVector End(Step.X + Start.X, Step.Y + Start.Y, Start.Z + Step.Z);
			GWorld->SingleLineCheck(Hit, Pawn, End, Start, 8838, FVector(0.f, 0.f, 0.f));
			if (Hit.Time == 1.f)
			{
				FVector End2(Step.X + Pawn->Location.X, Pawn->Location.Y + Step.Y, Pawn->Location.Z + Step.Z);
				GWorld->SingleLineCheck(Hit, Pawn, End2, Location, 8838, GetCylinderExtent());	// Location = the controller's, 0x10B16BB0 on this
				if (Hit.Time == 1.f)
				{
					eventMissedDodge();									// 0x11222440
				}
			}
		}
	}
}

// 0x11224700  vtable +932 (slot 233 = AController::AirControlFromWall)
// While falling against a wall the bot steers along its flat velocity at full AccelRate. Does nothing when the controller has
// bNotifyFallingHitWall set. Note it overwrites Acceleration and then reports it in RealAcceleration.
UBOOL AHuxleyBot::AirControlFromWall(FLOAT DeltaTime, FVector& RealAcceleration)
{
	if (bNotifyFallingHitWall)											// Controller flags +0x1D4 bit 15
	{
		return FALSE;
	}
	Pawn->Acceleration.X = Pawn->Velocity.X;
	Pawn->Acceleration.Y = Pawn->Velocity.Y;
	Pawn->Acceleration.Z = Pawn->Velocity.Z;
	Pawn->Acceleration.Z = 0.f;
	FVector Dir = Pawn->Acceleration;
	FLOAT SquareSum = Dir.Y * Dir.Y + Dir.X * Dir.X + Dir.Z * Dir.Z;
	if (SquareSum != 1.f)
	{
		if (SquareSum >= SMALL_NUMBER)
		{
			Dir = Dir.SafeNormal();
		}
		else
		{
			Dir = FVector(0.f, 0.f, 0.f);
		}
	}
	Pawn->Acceleration = Dir;
	Pawn->Acceleration = Pawn->Acceleration * Pawn->AccelRate;
	RealAcceleration = Pawn->Acceleration;
	return TRUE;
}

// 0x11223B90  vtable +936 (slot 234 = AController::NotifyJumpApex)
void AHuxleyBot::NotifyJumpApex()
{
	eventNotifyJumpApex();												// FindFunctionChecked(NAME_NotifyJumpApex) + ProcessEvent
	bJumpOverWall = FALSE;												// +0x360 & ~0x10000000
}

// 0x11224C60  vtable +956 (slot 239, new Huxley virtual; name UpdateFocalPoint declared by HuxleyGap_08.decls)
// Recomputes FocalPoint from Focus and turns the pawn to it. A focused navigation point that is the current move target of a
// moving pawn on a current path is aimed at relative to the path (flying pawns: AdjustLoc while adjusting), a focused pawn
// is aimed at its eyes, faded by distance (1 - dist/1000).
// EXE QUIRK: the exe returns whatever APawn::rotateToward (void) left in eax; callers ignore it, 0 is returned here.
INT AHuxleyBot::UpdateFocalPoint()
{
	if (Focus != NULL)
	{
		ANavigationPoint* FocusNav = Cast<ANavigationPoint>(Focus);		// 0x10AD0930
		if (FocusNav != NULL && CurrentPath != NULL && MoveTarget == FocusNav
			&& !(Pawn->Velocity.X == 0.f && Pawn->Velocity.Y == 0.f && Pawn->Velocity.Z == 0.f))
		{
			if (Pawn->IsGlider())										// vtable +868 (slot 217)
			{
				if (bAdjusting)											// Controller flags +0x1D4 & 0x800
				{
					FocalPoint = AdjustLoc;
				}
				else
				{
					FocalPoint = Focus->Location;
				}
			}
			else
			{
				FVector Delta = Focus->Location - CurrentPath->Start->Location;
				FocalPoint = Pawn->Location + Delta;
			}
		}
		else
		{
			FocalPoint = Focus->Location;
		}
	}
	if (Pawn->Physics != PHYS_RigidBody && Focus != NULL)
	{
		if (Focus->IsA(APawn::StaticClass()))
		{
			FVector Delta = Focus->Location - Pawn->Location;
			FLOAT Fade = 1.f - Delta.Size() / 1000.f;
			FocalPoint.Z = Clamp(Fade, 0.f, 1.f) * ((APawn*)Focus)->EyeHeight + Focus->Location.Z;
		}
	}
	Pawn->rotateToward(FocalPoint);										// vtable +872 (slot 218)
	return 0;
}

#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	AHuxleyAI_Drone  (huxleyai_drone.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x11227ED0  [AHuxleyAI_Drone::PawnReachedDesiredRotation]  native, called by execPawnReachedDesiredRotation
// Refreshes the focal point (virtual UpdateFocalPoint, vtable +956) and asks the pawn whether it reached the rotation.
UBOOL AHuxleyAI_Drone::PawnReachedDesiredRotation()
{
	UpdateFocalPoint();													// vtable +956 (slot 239); needs HuxleyGap_08.decls
	return Pawn->ReachedDesiredRotation() != 0;							// vtable +876 (slot 219)
}

#endif

// 0x11228140  [AHuxleyAI_Drone::DeActivatedAllSeruence]  native, called by execDeActivatedAllSeruence
// Clears every pending impulse on the input/output links of the Kismet ops in the AI sequence and deactivates them.
// EXE QUIRK: the loop re-reads AISequenceInstance after each object (a NULL there would crash).
void AHuxleyAI_Drone::DeActivatedAllSeruence()
{
	USequence* Sequence = AISequenceInstance;							// +0x2E8
	if (Sequence != NULL)
	{
		for (INT ObjIndex = 0; ObjIndex < Sequence->SequenceObjects.Num(); ObjIndex++)
		{
			USequenceOp* Op = Cast<USequenceOp>(Sequence->SequenceObjects(ObjIndex));	// 0x10AE6FF0
			if (Op != NULL)
			{
				for (INT LinkIndex = 0; LinkIndex < Op->InputLinks.Num(); LinkIndex++)
				{
					Op->InputLinks(LinkIndex).bHasImpulse = FALSE;
				}
				for (INT LinkIndex = 0; LinkIndex < Op->OutputLinks.Num(); LinkIndex++)
				{
					Op->OutputLinks(LinkIndex).bHasImpulse = FALSE;
				}
				Op->DeActivated();										// vtable +352 (slot 88)
			}
			Sequence = AISequenceInstance;
		}
	}
}

// 0x11228210  [AHuxleyAI_Drone::AISequenceActivated]  native, called by execAISequenceActivated
// Fires the first "AI Sequence Activated" event (UHuxleySeqEvent_AISequenceActivated) found in the AI sequence.
// Not written: a Cast<USequenceOp>(obj) whose result is dropped, and a call to an empty function (0x1122xxxx nullsub_1151,
// this = the event, argument = the drone) right after the event fires.
void AHuxleyAI_Drone::AISequenceActivated()
{
	if (AISequenceInstance != NULL)
	{
		for (INT ObjIndex = 0; ObjIndex < AISequenceInstance->SequenceObjects.Num(); ObjIndex++)
		{
			USequenceObject* Obj = AISequenceInstance->SequenceObjects(ObjIndex);
			if (Obj->IsA(UHuxleySeqEvent_AISequenceActivated::StaticClass()))
			{
				HuxleyEngine_SequenceEvent_ActivateSimple((USequenceEvent*)Obj, FALSE);	// 0x10B7F750
				return;
			}
		}
	}
}

#if RECOMP_PENDING_DECLS

// 0x11227EC0  vtable +752 (slot 188 = AActor::ClearComponents; the base 0x10BC1C10 detaches every component)
// The drone family deliberately does nothing (AHuxleyBot and above keep the base).
void AHuxleyAI_Drone::ClearComponents()
{
}

// 0x11227F00  vtable +824 (slot 206 = AController::CanHear; base 0x10BDB060)
// Pure forward of the three arguments to AController::CanHear. (The exe wrapper looks like stdcall because the compiler
// reserved a stack slot for ecx; it does not pass the controller as `Other`.)
UBOOL AHuxleyAI_Drone::CanHear(const FVector& NoiseLoc, FLOAT Loudness, AActor* Other)
{
	return AController::CanHear(NoiseLoc, Loudness, Other);
}

/*-----------------------------------------------------------------------------
	UHuxleyTranslocatorReachSpec  (ahuxleybot.cpp)
-----------------------------------------------------------------------------*/

// 0x11227DF0  vtable +284 (slot 71 = UReachSpec::PrepareForMove)
// For a bot controller only: if the spec needs a jump (RequiredJumpZ > 0) and the bot can reach it (MaxSpecialJumpZ), fire
// SpecialJumpTo(End, RequiredJumpZ); else when translocating is allowed zero the pawn's acceleration and fire TranslocateTo(End).
// Returns TRUE when an event fired. Not a bot, or no pawn: FALSE.
UBOOL UHuxleyTranslocatorReachSpec::PrepareForMove(AController* C)
{
	if (C == NULL || C->Pawn == NULL)
	{
		return FALSE;
	}
	AHuxleyBot* Bot = Cast<AHuxleyBot>(C);								// 0x111AF1A0
	if (Bot == NULL)
	{
		return FALSE;
	}
	FLOAT JumpZ = RequiredJumpZ;										// +0xAC
	if (JumpZ > 0.f && Bot->MaxSpecialJumpZ > JumpZ)
	{
		Bot->eventSpecialJumpTo(End.Nav, JumpZ);						// 0x11222530
		return TRUE;
	}
	if (!Bot->bAllowedToTranslocate)									// flags +0x360 & 0x8000000
	{
		return FALSE;
	}
	Bot->Pawn->Acceleration = FVector(0.f, 0.f, 0.f);
	Bot->eventTranslocateTo(End.Nav);									// 0x112225F0
	return TRUE;
}

#endif // RECOMP_PENDING_DECLS
