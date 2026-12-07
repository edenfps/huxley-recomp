// HuxleyPathing_01.cpp - huxleypathing.cpp reconstruction, the whole file (idx 1-78 of huxleypathing.tags.tsv,
// 0x111BC5A0 - 0x111C04B0+0x77, decomp/huxleypathing.c lines 1-2500). See HuxleyPathing_01.NOTES.md.
//
// huxleypathing.cpp is the UT3-derived navigation code of Huxley: AHuxleyJumpPad, UHuxleyTrajectoryReachSpec /
// UHuxleyJumpPadReachSpec, AHuxleyTeamPlayerStart, AHuxleyScout / AHuxleyMultiScout, AHuxleyBusPath, AHuxleyCeilingNode,
// plus the pathing-related overrides the file holds for other classes (AHuxleyPawn jump tests, AHuxleyCarriedObject anchors,
// AHuxleyPickupFactory / AHuxleyGameObjective editor and path code). Class order of the IMPLEMENT_CLASS lines (source
// lines 11-18): JumpPad, TrajectoryReachSpec, JumpPadReachSpec, TeamPlayerStart, Scout, MultiScout, BusPath, CeilingNode.
//
// 22 of the 78 functions are real source (the 22nd, the sort comparator, is the body of an IMPLEMENT_COMPARE_POINTER).
// The other 56 (IMPLEMENT_CLASS pieces, internal constructors, deleting destructors, casts, the Sort template and a
// few unreferenced template instantiations) are generated and only listed in HuxleyPathing_01.NOTES.md.
//
// Engine members are named after the reference headers (package 490); the exe offset (3240 layout) is given as "+0x.." and
// was checked against recomp\Inc\EngineLayouts3240.txt. Float code keeps the exe's operation order; where Hex-Rays shows a
// double literal / double temporary (x87 code) the same expression is written as double here.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// TRACE_World (0x2086 = Level|Movers|Terrain|LevelGeometry) is the flag the exe passes as 8326; 8838 = TRACE_World | TRACE_StopAtAnyHit.
// (A 3240 FCheckResult is 72 bytes with Location at +8, Normal at +0x14, Time at +0x20, Item at +0x24: the reference
// FCheckResult(1.f) initialises the same fields: Time = 1, Item = -1.)

/*-----------------------------------------------------------------------------
	AHuxleyBusPath
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111BC5A0  vtable AHuxleyBusPath +796 (slot 199) = ANavigationPoint::addReachSpecs(AScout*, UBOOL)
//   Bus paths are never built by the path builder: the body is only check(0) (".\Src\HuxleyPathing.cpp" line 696).
void AHuxleyBusPath::addReachSpecs(AScout* Scout, UBOOL bOnlyChanged)
{
	check(0);
}

// 0x111C04B0  vtable AHuxleyBusPath +844 (slot 211) = ANavigationPoint::CanConnectTo(ANavigationPoint*, UBOOL)
//   EXE QUIRK: casts Nav to AHuxleyBusPath (0x110E8260, result unused), then check(0) (line 711) and falls through to the
//   base implementation (0x10BECF30) in builds where check() is compiled out.
UBOOL AHuxleyBusPath::CanConnectTo(ANavigationPoint* Nav, UBOOL bCheckDistance)
{
	Cast<AHuxleyBusPath>(Nav);
	check(0);
	return Super::CanConnectTo(Nav, bCheckDistance);
}

#endif

/*-----------------------------------------------------------------------------
	AHuxleyCeilingNode
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111BF080  vtable AHuxleyCeilingNode +292 (slot 73) - empty function (a bare retn, no arguments).
//   Slot 73 is ANavigationPoint::FindBase in the 3240 vtable (vtable diff 2026-11-24; this was guessed as InitForPathFinding,
//   which is slot 201 and which retail does not override here): an empty FindBase override.
void AHuxleyCeilingNode::FindBase()
{
}

#endif

/*-----------------------------------------------------------------------------
	AHuxleyCarriedObject (AHuxleyCTFFlag inherits both)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111BC600  vtable AHuxleyCarriedObject +776 (slot 194) = AActor::SpecifyEndAnchor(APawn*)
//   The anchor is only valid for a quarter of a second after it was last updated. (Name from the reference AActor order:
//   SpecifyEndAnchor 194, AnchorNeedNotBeReachable 195, NotifyAnchorFindingResult 196.)
ANavigationPoint* AHuxleyCarriedObject::SpecifyEndAnchor(APawn* RouteFinder)
{
	if (GWorld->GetTimeSeconds() - LastValidAnchorTime >= 0.25f)	// LastValidAnchorTime +0x1C8
	{
		return NULL;
	}
	return LastAnchor;												// +0x1C4
}

// 0x111BE380  vtable AHuxleyCarriedObject +784 (slot 196) = AActor::NotifyAnchorFindingResult(ANavigationPoint*, APawn*)
//   A found anchor is remembered with the time, a missing one fires the script event NotReachableBy(RouteFinder).
void AHuxleyCarriedObject::NotifyAnchorFindingResult(ANavigationPoint* EndAnchor, APawn* RouteFinder)
{
	if (EndAnchor)
	{
		LastValidAnchorTime = GWorld->GetTimeSeconds();
		LastAnchor = EndAnchor;
	}
	else
	{
		eventNotReachableBy(RouteFinder);		// HUXLEYGAME_NotReachableBy (event wrapper, generated)
	}
}

#endif

/*-----------------------------------------------------------------------------
	AHuxleyJumpPad
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111BCFB0  AHuxleyJumpPad::CalculateJumpVelocity(AScout*)  non-virtual, called by PostEditChange, PostEditMove and addReachSpecs
//   Finds the launch velocity that carries a pawn from the pad to JumpTarget in about JumpTime seconds. The arc is
//   v(t) = (Dir * HSpeed) + (0, 0, VSpeed), sampled with 16 line checks (extent = the scout's "Human" size); when a sample is
//   blocked the time guess is changed: first it is shortened (x0.9, x0.8, ... only the sampled part of the arc shrinks, the
//   velocity is NOT recomputed - exe quirk), then below half of JumpTime it switches to 1.2x and grows by 0.2x per
//   failure (velocity recomputed from the new time) until it exceeds twice JumpTime, when the pad gives up.
//   Without a target or with the target straight above/below (zero horizontal distance) JumpVelocity becomes (0,0,0).
UBOOL AHuxleyJumpPad::CalculateJumpVelocity(AScout* Scout)
{
	if (JumpTarget == NULL)								// +0x2AC
	{
		JumpVelocity = FVector(0.f, 0.f, 0.f);			// +0x2A0
		return FALSE;
	}

	const FVector HumanSize = Scout->GetSize(FName(TEXT("Human"), FNAME_Find));		// vtable +1008 (slot 252)
	const FVector Delta(JumpTarget->Location.X - Location.X, JumpTarget->Location.Y - Location.Y, JumpTarget->Location.Z - Location.Z);
	const FLOAT HDist = (FLOAT)appSqrt(Delta.Y * Delta.Y + Delta.X * Delta.X + 0.f * 0.f);		// 2D distance
	if (HDist == 0.f)
	{
		JumpVelocity = FVector(0.f, 0.f, 0.f);
		return FALSE;
	}

	const FLOAT GravityZ = GetGravityZ();				// vtable +308 (slot 77)
	FLOAT TimeGuess = JumpTime;							// +0x2B4
	FCheckResult Hit(1.f);
	UBOOL bShortening = TRUE;
	FLOAT HSpeed = HDist / TimeGuess;
	FLOAT VSpeed = Delta.Z / TimeGuess - TimeGuess * GravityZ;
	const FLOAT InvDist = 1.f / HDist;
	const FVector Dir(InvDist * Delta.X, Delta.Y * InvDist, InvDist * 0.f);

	for (;;)
	{
		FVector Prev = Location;
		FLOAT Alpha = 0.f;
		const FVector Velocity(Dir.X * HSpeed + 0.f, Dir.Y * HSpeed + 0.f, HSpeed * Dir.Z + VSpeed);

		UBOOL bBlocked = FALSE;
		for (;;)
		{
			// Alpha accumulates in double precision (x87 spill), steps of 1/16 are exact.
			const DOUBLE NextAlpha = Alpha + 0.0625;
			const FLOAT Time = (FLOAT)(TimeGuess * NextAlpha);
			const FLOAT Drop = Time * GravityZ * Time;
			const FVector Pos(Location.X + Velocity.X * Time, Location.Y + Velocity.Y * Time, Location.Z + Time * Velocity.Z);
			const FVector End(Pos.X + 0.f, 0.f + Pos.Y, Pos.Z + Drop);

			if (!GWorld->SingleLineCheck(Hit, this, End, Prev, 8838, HumanSize, NULL))		// TRACE_World | TRACE_StopAtAnyHit
			{
				bBlocked = TRUE;
				break;
			}

			Alpha = (FLOAT)NextAlpha;
			Prev = End;
			if (Alpha >= 1.f)
			{
				break;
			}
		}

		if (!bBlocked)
		{
			break;
		}

		if (bShortening)
		{
			TimeGuess = (FLOAT)(TimeGuess - 0.1f * (DOUBLE)JumpTime);
			if ((DOUBLE)JumpTime * 0.5 > TimeGuess)
			{
				bShortening = FALSE;
				TimeGuess = (FLOAT)(JumpTime + 0.2f * (DOUBLE)JumpTime);
			}
		}
		else
		{
			TimeGuess = (FLOAT)(0.2f * (DOUBLE)JumpTime + TimeGuess);
			if (TimeGuess > JumpTime + JumpTime)
			{
				JumpVelocity = FVector(0.f, 0.f, 0.f);
				return FALSE;
			}
			HSpeed = HDist / TimeGuess;
			VSpeed = Delta.Z / TimeGuess - TimeGuess * GravityZ;
		}
	}

	JumpVelocity.X = Dir.X * HSpeed + 0.f;
	JumpVelocity.Y = Dir.Y * HSpeed + 0.f;
	JumpVelocity.Z = HSpeed * Dir.Z + VSpeed;
	return TRUE;
}

// 0x111BD4A0  vtable AHuxleyJumpPad +88 (slot 22) = UObject::PostEditChange(UProperty*)
//   Recomputes the jump velocity with the path builder's scout (0x10FAA420 FPathBuilder::GetScout, 0x10FAA1D0 DestroyScout);
//   Super is AActor::PostEditChange (0x10B2EEE0).
void AHuxleyJumpPad::PostEditChange(UProperty* PropertyThatChanged)
{
	AScout* Scout = FPathBuilder::GetScout();
	CalculateJumpVelocity(Scout);
	FPathBuilder::DestroyScout();
	Super::PostEditChange(PropertyThatChanged);
}

// 0x111BD4D0  vtable AHuxleyJumpPad +376 (slot 94) = AActor::PostEditMove(UBOOL)
//   Same, but only when the move is finished and without DestroyScout (exe has no call for it); Super 0x10BECE60.
void AHuxleyJumpPad::PostEditMove(UBOOL bFinished)
{
	if (bFinished)
	{
		AScout* Scout = FPathBuilder::GetScout();
		CalculateJumpVelocity(Scout);
	}
	Super::PostEditMove(bFinished);
}

// 0x111C0000  vtable AHuxleyJumpPad +796 (slot 199) = ANavigationPoint::addReachSpecs(AScout*, UBOOL)
//   Path builder: map-check errors for pads in zero/positive gravity, for navigation points touching the pad and for a
//   missing JumpTarget; otherwise creates a UHuxleyJumpPadReachSpec pad -> JumpTarget (R_WALK|R_JUMP) with the cost
//   Distance = 3D distance * min(1, 1.5*GroundSpeed / horizontal launch speed).
void AHuxleyJumpPad::addReachSpecs(AScout* Scout, UBOOL bOnlyChanged)
{
	Super::addReachSpecs(Scout, bOnlyChanged);			// 0x10BF4BE0

	if (GetGravityZ() >= 0.f)							// vtable +308
	{
		GWarn->MapCheck_Add(MCTYPE_ERROR, this, TEXT("Jumppads not allowed in zero or positive gravity volumes!"), MCACTION_NONE, TEXT(""));
		return;
	}

	// 0x10AD2BF0 = GWorld->GetFirstNavigationPoint(), +0x238 nextNavigationPoint
	for (ANavigationPoint* Nav = GWorld->GetFirstNavigationPoint(); Nav; Nav = Nav->nextNavigationPoint)
	{
		if (!Nav->bDeleteMe												// AActor +0x7C bit 3
			&& Nav != this
			&& (!bOnlyChanged || bPathsChanged || Nav->bPathsChanged))	// ANavigationPoint +0x1FC bit 9 (0x200)
		{
			const FLOAT DX = Nav->Location.X - Location.X;
			const FLOAT DZ = (FLOAT)fabs(Nav->Location.Z - Location.Z);
			if (CylinderComponent->CollisionHeight + Nav->CylinderComponent->CollisionHeight > DZ)		// +0x268, +0x1C8
			{
				const FLOAT RadiusSum = CylinderComponent->CollisionRadius + Nav->CylinderComponent->CollisionRadius;		// +0x1CC
				const FLOAT DY = Nav->Location.Y - Location.Y;
				const FLOAT DistSquared = DY * DY + DX * DX + 0.f * 0.f;
				if ((DOUBLE)RadiusSum * RadiusSum > DistSquared)
				{
					GWarn->MapCheck_Add(MCTYPE_ERROR, Nav, TEXT("NavigationPoints must not touch a jumppad!"), MCACTION_NONE, TEXT(""));
				}
			}
		}
	}

	if (JumpTarget == NULL)
	{
		GWarn->MapCheck_Add(MCTYPE_ERROR, this, TEXT("No JumpTarget set for this JumpPad"), MCACTION_NONE, TEXT(""));
		return;
	}

	if (CalculateJumpVelocity(Scout))
	{
		// 0x10BF27B0 = StaticConstructObject(Class, Outer = GWorld->Outer, name 0, flags 0, template 0, ...)
		UHuxleyJumpPadReachSpec* Spec = ConstructObject<UHuxleyJumpPadReachSpec>(UHuxleyJumpPadReachSpec::StaticClass(), GWorld->GetOuter());
		const FVector HumanSize = Scout->GetSize(FName(TEXT("Human"), FNAME_Find));
		Spec->CollisionRadius = (INT)HumanSize.X;		// +0x70
		Spec->CollisionHeight = (INT)HumanSize.Y;		// +0x74
		Spec->Start = this;								// +0x58
		Spec->End.Nav = JumpTarget;						// +0x5C (only Nav is set, the FNavReference guid stays zero)
		Spec->reachFlags = R_WALK | R_JUMP;				// +0x78 = 9

		const FVector Launch(JumpVelocity.X, JumpVelocity.Y, JumpVelocity.Z);
		const FLOAT PadToTargetX = Location.X - JumpTarget->Location.X;
		const FLOAT PadToTargetY = Location.Y - JumpTarget->Location.Y;
		const FLOAT PadToTargetZ = Location.Z - JumpTarget->Location.Z;
		const FLOAT Dist3D = (FLOAT)appSqrt(PadToTargetZ * PadToTargetZ + PadToTargetX * PadToTargetX + PadToTargetY * PadToTargetY);
		const DOUBLE SpeedLimit = Scout->TestGroundSpeed * 1.5;			// AScout +0x3C4
		const FLOAT HLaunchSpeed = (FLOAT)appSqrt(Launch.Y * Launch.Y + Launch.X * Launch.X + 0.f * 0.f);
		const FLOAT SpeedRatio = (FLOAT)(SpeedLimit / HLaunchSpeed);
		const FLOAT CostScale = (SpeedRatio < 1.0) ? SpeedRatio : 1.f;
		Spec->Distance = (INT)(CostScale * Dist3D);		// +0x48

		PathList.AddItem(Spec);							// +0x200
	}
}

#endif

/*-----------------------------------------------------------------------------
	UHuxleyTrajectoryReachSpec / UHuxleyJumpPadReachSpec
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111BEB60  vtable UHuxleyTrajectoryReachSpec +312 (slot 78, new virtual)
//   NAME IS A GUESS (UT3's UUTTrajectoryReachSpec::GetInitialVelocity): returns the zero vector through a hidden pointer.
FVector UHuxleyTrajectoryReachSpec::GetInitialVelocity()
{
	return FVector(0.f, 0.f, 0.f);
}

// 0x111C0460  vtable UHuxleyJumpPadReachSpec +312 (slot 78)
//   The launch velocity of the jump pad the spec starts at (Start +0x58 cast through 0x111C03A0), else zero.
FVector UHuxleyJumpPadReachSpec::GetInitialVelocity()
{
	AHuxleyJumpPad* JumpPad = Cast<AHuxleyJumpPad>(Start);
	if (JumpPad)
	{
		return JumpPad->JumpVelocity;					// +0x2A0
	}
	return FVector(0.f, 0.f, 0.f);
}

#endif

/*-----------------------------------------------------------------------------
	AHuxleyTeamPlayerStart
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111BE630  vtable AHuxleyTeamPlayerStart +88 (slot 22) = UObject::PostEditChange(UProperty*)  (AHuxleyRadarDomPlayerStart inherits)
//   Puts the sprite for TeamNumber on the editor sprite component: TeamSprites[TeamNumber] when it exists, otherwise the
//   sprite of the first USpriteComponent of the class default object (0x10EB5F80 = Cast<USpriteComponent>).
//   Super is AActor::PostEditChange (0x10B2EEE0).
void AHuxleyTeamPlayerStart::PostEditChange(UProperty* PropertyThatChanged)
{
	UTexture2D* NewSprite = NULL;
	if (TeamNumber < TeamSprites.Num())					// TeamNumber +0x2A4, TeamSprites +0x2A8
	{
		NewSprite = TeamSprites(TeamNumber);
	}
	else
	{
		AHuxleyTeamPlayerStart* Default = GetClass()->GetDefaultObject<AHuxleyTeamPlayerStart>();
		for (INT Index = 0; Index < Default->Components.Num() && NewSprite == NULL; Index++)
		{
			USpriteComponent* DefaultSprite = Cast<USpriteComponent>(Default->Components(Index));
			if (DefaultSprite)
			{
				NewSprite = DefaultSprite->Sprite;		// USpriteComponent +0x1C8
			}
		}
	}

	if (NewSprite)
	{
		USpriteComponent* Sprite = NULL;
		for (INT Index = 0; Index < Components.Num() && Sprite == NULL; Index++)
		{
			Sprite = Cast<USpriteComponent>(Components(Index));
		}
		if (Sprite)
		{
			Sprite->Sprite = NewSprite;
		}
	}

	Super::PostEditChange(PropertyThatChanged);
}

// 0x111BEA50  vtable AHuxleyTeamPlayerStart +676 (slot 169) = AActor::CheckForErrors()  (AHuxleyRadarDomPlayerStart inherits)
//   Super (0x10C05560) first, then an editor Map Check message when the start was left on team 255. The exe passes
//   message type 4 (reference MCTYPE_INFO = 4; the 3240 enum order is not verified), action 0 and an empty UDN page.
void AHuxleyTeamPlayerStart::CheckForErrors()
{
	Super::CheckForErrors();

	if (TeamNumber == 255)
	{
		GWarn->MapCheck_Add((MapCheckType)4, this, *FString::Printf(TEXT("%s's TeamNumber property is 255, Is this by design?"), *GetName()), MCACTION_NONE, TEXT(""));
	}
}

#endif

/*-----------------------------------------------------------------------------
	AHuxleyPickupFactory / AHuxleyGameObjective
-----------------------------------------------------------------------------*/

// 0x111BE290  the comparator of the Sort in AHuxleyGameObjective::AddForcedSpecs (cdecl, two ANavigationPoint*)
//   EXE QUIRK: returns (INT)(FLOAT)sqrt(DistSquared(A) - DistSquared(B)), i.e. the square root of the DIFFERENCE of the squared
//   distances to the sorting objective (global 0x123F1060): negative differences give NaN -> 0x80000000, so the order is
//   only "a nearer than b" = INT_MIN / "else" = >= 0. Reproduced as is.
static AHuxleyGameObjective* GHuxleyShootSpotObjective = NULL;		// 0x123F1060

IMPLEMENT_COMPARE_POINTER(ANavigationPoint, HuxleyPathing,
{
	const FLOAT AX = GHuxleyShootSpotObjective->Location.X - A->Location.X;		// Location +0xEC
	const FLOAT AY = GHuxleyShootSpotObjective->Location.Y - A->Location.Y;
	const FLOAT AZ = GHuxleyShootSpotObjective->Location.Z - A->Location.Z;
	const FLOAT BX = GHuxleyShootSpotObjective->Location.X - B->Location.X;
	const FLOAT BY = GHuxleyShootSpotObjective->Location.Y - B->Location.Y;
	const FLOAT BZ = GHuxleyShootSpotObjective->Location.Z - B->Location.Z;
	const FLOAT DistA = AZ * AZ + AY * AY + AX * AX;
	const FLOAT DistB = BZ * BZ + BY * BY + BX * BX;
	const FLOAT Difference = DistA - DistB;
	return (INT)(FLOAT)sqrt((DOUBLE)Difference);
})


#if RECOMP_PENDING_DECLS

// 0x111BE790  vtable AHuxleyPickupFactory +376 (slot 94) = AActor::PostEditMove(UBOOL)
//   (inherited by AHuxleyItemPickupFactory, AHuxleyWeaponAmmoChargerBase, AHuxleyLunaritesTransporterBase,
//   AHuxleyPowerPickupFactoryBase.) After a finished move, drops the pickup onto the floor below: line check down by 1.5x the
//   bounding-cylinder height; on a hit the BaseMesh is re-attached with a translation of the class default's BaseMesh
//   translation minus (1 - Normal.Z^2) * Radius on ALL THREE axes (exe quirk, looks like a bug) and, with bAlignToSurface
//   (+0x2BC bit 1), the actor is rotated to the floor (vtable +520 = AActor::FindSlopeRotation).
//   0x10AA30A0 / 0x10A9E010 = FComponentReattachContext ctor / dtor; Super is APickupFactory/ANavigationPoint 0x10BECE60.
void AHuxleyPickupFactory::PostEditMove(UBOOL bFinished)
{
	if (bFinished && BaseMesh)							// BaseMesh +0x2D4
	{
		FLOAT Radius, Height;
		GetBoundingCylinder(Radius, Height);			// vtable +300 (slot 75)
		FCheckResult Hit(1.f);
		const FLOAT Reach = Height * 1.5f;
		const FVector End(Location.X - 0.f, Location.Y - 0.f, Location.Z - Reach);
		GWorld->SingleLineCheck(Hit, this, End, Location, 8326, FVector(0.f, 0.f, 0.f), NULL);		// TRACE_World

		if (Hit.Time < 1.f)
		{
			FComponentReattachContext ReattachContext(BaseMesh);
			if (bAlignToSurface)
			{
				Rotation = FindSlopeRotation(Hit.Normal, Rotation);
			}

			AHuxleyPickupFactory* DefaultFactory = Cast<AHuxleyPickupFactory>(GetClass()->GetDefaultObject());	// 0x111BE3E0
			const FVector DefaultTranslation = DefaultFactory->BaseMesh->Translation;		// UPrimitiveComponent +0x190
			const FLOAT Offset = (FLOAT)((1.0 - Hit.Normal.Z * Hit.Normal.Z) * Radius);
			BaseMesh->Translation.X = DefaultTranslation.X - Offset;
			BaseMesh->Translation.Y = DefaultTranslation.Y - Offset;
			BaseMesh->Translation.Z = DefaultTranslation.Z - Offset;
		}
	}

	Super::PostEditMove(bFinished);
}

// 0x111BEC70  vtable AHuxleyGameObjective +836 (slot 209) = ANavigationPoint::AddForcedSpecs(AScout*) (was declared as ReviewPath, slot 205, which retail
//   does not override - vtable diff 2026-11-24)
//   (inherited by AHuxleyRadarDomObjective, AHuxleyRadarDomRadarBaseNative, AHuxleyCTFBase.) Collects the other navigation
//   points, sorts them by (the quirky) distance to this objective (Sort = 0x111BE4A0), and keeps the first five of them
//   that the scout can see from the objective's target location (0x2286 line check = TRACE_World|StopAtAnyHit, extent 0) as
//   ShootSpots (+0x368). With bAllowOnlyShootable (+0x2A0 bit 6) and at least one shoot spot the objective no longer
//   has to be reachable (ANavigationPoint +0x1FC bit 13, bMustBeReachable), otherwise the bit is copied from the class default.
void AHuxleyGameObjective::AddForcedSpecs(AScout* Scout)
{
	TArray<ANavigationPoint*> NavList;
	for (ANavigationPoint* Nav = GWorld->GetFirstNavigationPoint(); Nav; Nav = Nav->nextNavigationPoint)		// 0x10AD2BF0, +0x238
	{
		// AActor +0x80 bit 21 (bBlockActors), ANavigationPoint +0x1FC bits 10 and 15 (0x8400: bDestinationOnly, bFlyingPreferred)
		if (Nav != this && !Nav->bBlockActors && !Nav->bDestinationOnly && !Nav->bFlyingPreferred)
		{
			NavList.AddItem(Nav);
		}
	}

	GHuxleyShootSpotObjective = this;
	Sort<USE_COMPARE_POINTER(ANavigationPoint, HuxleyPathing)>(NavList.GetTypedData(), NavList.Num());		// 0x111BE4A0
	GHuxleyShootSpotObjective = NULL;

	ShootSpots.Empty();

	FCheckResult Hit(1.f);
	const FVector TargetLocation = GetTargetLocation(NULL);		// vtable +320 (slot 80)
	for (INT Index = 0; Index < NavList.Num(); Index++)
	{
		if (GWorld->SingleLineCheck(Hit, Scout, TargetLocation, NavList(Index)->Location, 8838, FVector(0.f, 0.f, 0.f), NULL))
		{
			ShootSpots.AddItem(NavList(Index));
			if (ShootSpots.Num() >= 5)
			{
				break;
			}
		}
	}

	if (bAllowOnlyShootable && ShootSpots.Num() > 0)
	{
		bMustBeReachable = FALSE;
	}
	else
	{
		bMustBeReachable = GetClass()->GetDefaultObject<ANavigationPoint>()->bMustBeReachable;
	}
}

#endif

/*-----------------------------------------------------------------------------
	AHuxleyPawn jump tests
-----------------------------------------------------------------------------*/

// 0x111BD7B0  vtable AHuxleyPawn +792 (slot 198) = APawn::SuggestJumpVelocity (declared in the header)
//   Clears bRequiresDoubleJump (AHuxleyPawn +0x3B4 bit 20, 0x100000) and runs the base implementation 0x10B6DF40.
UBOOL AHuxleyPawn::SuggestJumpVelocity(FVector& JumpVelocity, FVector Destination, FVector Start)
{
	bRequiresDoubleJump = FALSE;
	return Super::SuggestJumpVelocity(JumpVelocity, Destination, Start) != 0;
}

#if RECOMP_PENDING_DECLS

// 0x111BD810  vtable AHuxleyPawn +912 (slot 228) = APawn::FindJumpUp(FVector, FVector&)  (inherited by every AHuxleyPawn subclass)
//   Base implementation first (0x10B71280, also used by the scout): a step-up of MaxJumpHeight - MaxStepHeight and a walkMove.
//   When that fails and the pawn may double jump (bCanDoubleJump, +0x3B4 bit 19) the same test is repeated with
//   MaxDoubleJumpHeight (+0x40C) and bRequiresDoubleJump is set. The test keeps the Z of the pawn's final position: only the
//   horizontal move is judged (squared distance < 4.1^2 = 16.81 = failure) and on failure only X/Y are restored.
ETestMoveResult AHuxleyPawn::FindJumpUp(FVector Direction, FVector& CurrentPosition)
{
	bRequiresDoubleJump = FALSE;
	ETestMoveResult Result = Super::FindJumpUp(Direction, CurrentPosition);
	if (Result == TESTMOVE_Stopped)
	{
		if (bCanDoubleJump)
		{
			bRequiresDoubleJump = TRUE;

			FVector StartLocation = CurrentPosition;
			FCheckResult Hit(1.f);
			const FVector CollisionExtent = GetDefaultCollisionSize();			// 0x10B6D4D0
			const FVector Up(0.f, 0.f, MaxDoubleJumpHeight - MaxStepHeight);
			TestMove(Up, CurrentPosition, Hit, CollisionExtent);					// 0x10B6E8E0
			Result = walkMove(Direction, CurrentPosition, CollisionExtent, Hit, NULL, 4.1f);		// 0x10B6E9B0
			StartLocation.Z = CurrentPosition.Z;
			if (Result != TESTMOVE_Stopped)
			{
				const FVector Down = FVector(0.f, 0.f, MaxDoubleJumpHeight) * -1.f;	// (-0, -0, -MaxDoubleJumpHeight) in the exe
				TestMove(Down, CurrentPosition, Hit, CollisionExtent);
				const FVector Moved(StartLocation.X - CurrentPosition.X, StartLocation.Y - CurrentPosition.Y, CurrentPosition.Z - CurrentPosition.Z);
				if (Moved.Y * Moved.Y + Moved.X * Moved.X + Moved.Z * Moved.Z < 16.81f)
				{
					return TESTMOVE_Stopped;
				}
			}
			else
			{
				CurrentPosition = StartLocation;
			}
			return Result;
		}
	}
	return Result;
}

// 0x111BDA80  vtable AHuxleyPawn +900 (slot 225) = APawn::TryJumpUp(FVector Dir, FVector Destination, DWORD TraceFlags, UBOOL bNoVisibility)
//   Can the pawn jump up and then move forward (Dir*14) to reach Destination?
//   1. (only when the last argument is TRUE - the reference calls it bNoVisibility, the exe tests it positively) trace
//      up from the head by MaxJumpHeight (ceiling => the reach point becomes the hit location), then from there to the
//      destination; a blocked path is tolerated only if the blocker is the controller's MoveTarget. With bCanDoubleJump
//      and no ceiling hit the same two traces are repeated (identical rays in the exe).
//   2. trace up from the feet by MaxJumpHeight; when more than half of it is free, trace forward from that height; if that
//      is blocked, bCanDoubleJump and the up trace was completely free, trace up to MaxDoubleJumpHeight and forward from
//      there when more than a quarter of the extra height is free.
//   3. finally the controller's view direction (eventGetPlayerViewPoint, 0x10AF0170) is traced for twice the cylinder
//      radius from MaxStepHeight above the feet; the jump is possible when that is free and the last forward trace was too.
//   The step 1 traces are zero-extent; every trace of steps 2 and 3 sweeps GetCylinderExtent() (0x10B16BB0).
UBOOL AHuxleyPawn::TryJumpUp(FVector Dir, FVector Destination, DWORD TraceFlags, UBOOL bNoVisibility)
{
	const FVector NoExtent(0.f, 0.f, 0.f);
	const FVector Out(Dir.X * 14.f, Dir.Y * 14.f, Dir.Z * 14.f);
	FCheckResult Hit(1.f);

	if (bNoVisibility)
	{
		const FLOAT CylinderHeight = CylinderComponent->CollisionHeight;			// +0x35C -> +0x1C8
		const FVector EyeStart(Location.X + 0.f, Location.Y + 0.f, Location.Z + CylinderHeight);
		FVector ClimbEnd(EyeStart.X + 0.f, EyeStart.Y + 0.f, EyeStart.Z + MaxJumpHeight);

		GWorld->SingleLineCheck(Hit, this, ClimbEnd, EyeStart, 8326, NoExtent, NULL);		// TRACE_World
		UBOOL bHitCeiling;
		if (Hit.Time >= 1.f)
		{
			bHitCeiling = FALSE;
		}
		else
		{
			bHitCeiling = TRUE;
			ClimbEnd = Hit.Location;
		}

		GWorld->SingleLineCheck(Hit, this, Destination, ClimbEnd, TraceFlags, NoExtent, NULL);
		if (Hit.Time < 1.f && Hit.Actor != Controller->MoveTarget)
		{
			if (!bCanDoubleJump || bHitCeiling)
			{
				return FALSE;
			}

			GWorld->SingleLineCheck(Hit, this, ClimbEnd, EyeStart, 8326, NoExtent, NULL);
			if (Hit.Time < 1.f)
			{
				ClimbEnd = Hit.Location;
			}
			GWorld->SingleLineCheck(Hit, this, Destination, ClimbEnd, TraceFlags, NoExtent, NULL);
			if (Hit.Time < 1.f && Hit.Actor != Controller->MoveTarget)
			{
				return FALSE;
			}
		}
	}

	const FVector StepEnd(Location.X + 0.f, 0.f + Location.Y, Location.Z + MaxJumpHeight);
	GWorld->SingleLineCheck(Hit, this, StepEnd, Location, 8326, GetCylinderExtent(), NULL);	// PORT3240: retail 0x111BDDC4 extent = GetCylinderExtent (0x10B16BB0)
	const FLOAT UpTime = Hit.Time;

	if (UpTime > 0.5f)
	{
		const FVector Up(0.f * Hit.Time, 0.f * Hit.Time, Hit.Time * MaxJumpHeight);
		const FVector Top(Up.X + Location.X, Location.Y + Up.Y, Location.Z + Up.Z);
		const FVector TopOut(Top.X + Out.X, Top.Y + Out.Y, Top.Z + Out.Z);
		GWorld->SingleLineCheck(Hit, this, TopOut, Top, TraceFlags, GetCylinderExtent(), NULL);	// PORT3240: retail 0x111BDEB2

		if (Hit.Time < 1.f && bCanDoubleJump && UpTime == 1.f)
		{
			const FLOAT DoubleJumpHeight = MaxDoubleJumpHeight;		// +0x40C
			const FVector JumpStart(Location.X + 0.f, Location.Y + 0.f, Location.Z + MaxJumpHeight);
			const FVector DoubleEnd(Location.X + 0.f, Location.Y + 0.f, Location.Z + DoubleJumpHeight);
			GWorld->SingleLineCheck(Hit, this, DoubleEnd, JumpStart, 8326, GetCylinderExtent(), NULL);	// PORT3240: retail 0x111BDF6A
			if (Hit.Time > 0.25f)
			{
				if (Hit.Time == 1.f)
				{
					Hit.Location = FVector(Location.X + 0.f, Location.Y + 0.f, Location.Z + DoubleJumpHeight);
				}
				const FVector HitOut(Hit.Location.X + Out.X, Hit.Location.Y + Out.Y, Hit.Location.Z + Out.Z);
				GWorld->SingleLineCheck(Hit, this, HitOut, Hit.Location, TraceFlags, GetCylinderExtent(), NULL);	// Start aliases Hit.Location, as in the exe; PORT3240: retail 0x111BE02A extent
			}
		}

		const FVector StepStart(Location.X + 0.f, Location.Y + 0.f, Location.Z + MaxStepHeight);
		FVector ViewLocation(Location.X, Location.Y, Location.Z);
		FRotator ViewRotation(Rotation.Pitch, Rotation.Yaw, Rotation.Roll);
		FCheckResult ViewHit(1.f);
		Controller->eventGetPlayerViewPoint(ViewLocation, ViewRotation);		// 0x10AF0170
		FVector ViewDir = ViewRotation.Vector();									// 0x10A1D7C0
		ViewDir.Normalize(1.e-8f);												// 0x10A196F0
		const FLOAT Radius = CylinderComponent->CollisionRadius;					// +0x1CC
		const FVector Scaled(ViewDir.X * Radius, ViewDir.Y * Radius, Radius * ViewDir.Z);
		const FVector Reach(Scaled.X * 2.f, Scaled.Y * 2.f, 2.f * Scaled.Z);
		const FVector ViewEnd(Reach.X + StepStart.X, Reach.Y + StepStart.Y, Reach.Z + StepStart.Z);
		GWorld->SingleLineCheck(ViewHit, this, ViewEnd, StepStart, 8326, GetCylinderExtent(), NULL);	// PORT3240: retail 0x111BE209
		if (ViewHit.Time >= 1.f && Hit.Time == 1.f)
		{
			return TRUE;
		}
	}
	return FALSE;
}

#endif

/*-----------------------------------------------------------------------------
	AHuxleyScout
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111BD500  vtable AHuxleyScout +912 (slot 228) = APawn::FindJumpUp(FVector, FVector&)
//   Like the pawn version, but the scout asks whether its own cylinder is no bigger than its "Human" path size (radius and height, via GetSize
//   vtable +1008) instead of testing bCanDoubleJump, and sets/clears its own bRequiresDoubleJump (AHuxleyScout +0x3DC bit 0).
//   Step-up uses MaxDoubleJumpHeight (+0x3E0). Same horizontal-only distance test as the pawn.
ETestMoveResult AHuxleyScout::FindJumpUp(FVector Direction, FVector& CurrentPosition)
{
	bRequiresDoubleJump = FALSE;
	ETestMoveResult Result = Super::FindJumpUp(Direction, CurrentPosition);		// 0x10B71280
	if (Result == TESTMOVE_Stopped)
	{
		const FVector HumanSize = GetSize(FName(TEXT("Human"), FNAME_Find));
		if (CylinderComponent->CollisionRadius > (DOUBLE)HumanSize.X || CylinderComponent->CollisionHeight > (DOUBLE)HumanSize.Y)
		{
			return TESTMOVE_Stopped;
		}
		bRequiresDoubleJump = TRUE;

		FVector StartLocation = CurrentPosition;
		FCheckResult Hit(1.f);
		const FVector CollisionExtent = GetDefaultCollisionSize();
		const FVector Up(0.f, 0.f, MaxDoubleJumpHeight - MaxStepHeight);
		TestMove(Up, CurrentPosition, Hit, CollisionExtent);
		Result = walkMove(Direction, CurrentPosition, CollisionExtent, Hit, NULL, 4.1f);
		StartLocation.Z = CurrentPosition.Z;
		if (Result != TESTMOVE_Stopped)
		{
			const FVector Down = FVector(0.f, 0.f, MaxDoubleJumpHeight) * -1.f;
			TestMove(Down, CurrentPosition, Hit, CollisionExtent);
			const FVector Moved(StartLocation.X - CurrentPosition.X, StartLocation.Y - CurrentPosition.Y, CurrentPosition.Z - CurrentPosition.Z);
			if (Moved.Y * Moved.Y + Moved.X * Moved.X + Moved.Z * Moved.Z < 16.81f)
			{
				return TESTMOVE_Stopped;
			}
		}
		else
		{
			CurrentPosition = StartLocation;
		}
		return Result;
	}
	return Result;
}

// 0x111BE730  vtable AHuxleyScout +1020 (slot 255) = AScout::SetPrototype()
//   Copies the movement settings of the PrototypePawnClass default pawn (Cast<AHuxleyPawn> 0x111BE440, used unchecked):
//   JumpZ -> TestJumpZ, GroundSpeed -> TestGroundSpeed, MaxStepHeight, MaxJumpHeight, MaxDoubleJumpHeight.
void AHuxleyScout::SetPrototype()
{
	if (PrototypePawnClass)							// +0x3E4
	{
		AHuxleyPawn* DefaultPawn = Cast<AHuxleyPawn>(PrototypePawnClass->GetDefaultObject());
		TestJumpZ = DefaultPawn->JumpZ;					// AScout +0x3C0 <- APawn +0x274
		TestGroundSpeed = DefaultPawn->GroundSpeed;		// +0x3C4 <- +0x260
		MaxStepHeight = DefaultPawn->MaxStepHeight;		// +0x1C4
		MaxJumpHeight = DefaultPawn->MaxJumpHeight;		// +0x1C8
		MaxDoubleJumpHeight = DefaultPawn->MaxDoubleJumpHeight;		// AHuxleyScout +0x3E0 <- AHuxleyPawn +0x40C
	}
}

// 0x111BF220  vtable AHuxleyScout +1012 (slot 253) = AScout::SetPathColor(UReachSpec*)  (AHuxleyMultiScout overrides at 0x111BC340)
//   Colour index of a reach spec by its collision radius against the scout's "Common" and "Vehicle" sizes (GetSize vtable +1008):
//   narrower than Common -> 0, narrower than Vehicle -> 1, else 2. (The reference uses "Max" instead of "Vehicle".)
void AHuxleyScout::SetPathColor(UReachSpec* ReachSpec)
{
	const FVector CommonSize = GetSize(FName(TEXT("Common"), FNAME_Find));
	if ((DOUBLE)ReachSpec->CollisionRadius < CommonSize.X)		// UReachSpec +0x70
	{
		ReachSpec->PathColorIndex = 0;							// +0x81
	}
	else
	{
		const FVector VehicleSize = GetSize(FName(TEXT("Vehicle"), FNAME_Find));
		BYTE ColorIndex = 2;
		if ((DOUBLE)ReachSpec->CollisionRadius < VehicleSize.X)
		{
			ColorIndex = 1;
		}
		ReachSpec->PathColorIndex = ColorIndex;
	}
}

#endif
