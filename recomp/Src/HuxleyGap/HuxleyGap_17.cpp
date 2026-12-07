// HuxleyGap_17.cpp -- slice 17 of the unattributed functions in Huxley's code range (huxleygap.tags.tsv idx 1438-1492,
// 0x11230950 - 0x11235690, huxleygap.c lines 30926-32888, 55 functions).
//
// This is the middle of huxleypawn.cpp: AHuxleyPawn::TickSpecial (overlay fade), the ladder code of AHuxleyBattleCharacter
// (SetZone override, ladder head state, GetLadderTargetLoc / ProcessLadderDownIn natives, NativePostRenderFor), the foot
// placement of AHuxleyCharacter, the physWalking overrides, and the destructors / class-constructor pieces the compiler
// emitted next to them. Only the real source functions are written below; every generated routine is listed in
// HuxleyGap_17.NOTES.md.
//
// Several routines call neighbours in slice 16 (0x1122Dxxx - 0x1122Fxxx, same file). Their names are guesses and are declared in
// HuxleyGap_17.decls; the three event wrappers among them (0x1122DBF0 LadderBlockBySkill, 0x1122DC30 SkillBlockByLadder,
// 0x1122DC90 LadderDownStartAni, 0x1122DCC0 FixCameraForLadder) are the generated eventXxx() already in the header.
//
// Offsets in comments are the 32-bit retail ones. `// 64BIT:` marks anything that depends on pointer size.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#if RECOMP_ENGINE_3240
// ATerrain (exe class global 0x123DD118): EngineTerrainClasses.h needs UnTerrain.h's types, so take the UClass by name once.
static UClass* HxTerrainClass()
{
	static UClass* Class = NULL;
	if (Class == NULL)
	{
		Class = FindObjectChecked<UClass>(ANY_PACKAGE, TEXT("Terrain"));
	}
	return Class;
}
#endif

#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	AHuxleyPawn  (source file: huxleypawn.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11231B10 [AHuxleyPawn vtable +444, slot 111 = AActor::TickSpecial]   retn 4
//   Every-tick pawn bookkeeping (inherited by every Huxley pawn unless overridden, see AHuxleyCharacter / AHuxleyBattleCharacter):
//   1. Locked movement / rotation: while bLockMovement the horizontal velocity is forced to ForcedVelocity and the
//      acceleration is cleared; while bLockRotation the rotation is forced to ForcedRotation.
//   2. Super::TickSpecial (0x10AF0A60, engine APawn), then ProcessHitCylinder (vtable +1020) and, while bUpdateEyeheight,
//      the pawn's UpdateEyeHeight virtual (slot 259 +1036, 0x1122F1B0).
//   3. The damage overlay. RemainingOverlayDuration counts down. While it is 0 the overlay is hidden (script event
//      SetOverlayHidden(true)) and OverlayColor is cleared; the replicated copy ClientOverlayDuration follows it and the
//      actor is marked net dirty (bNetDirty) whenever that copy changes. While it runs and OverlayFadeDuration is larger
//      than what is left, CurrentOverlayColor is cleared and OverlayColor fades in proportion Remaining/Fade. Whenever
//      CurrentOverlayColor differs from OverlayColor it is rebuilt and pushed as the vector parameter
//      DamageOverlayParameterName into OverlayMaterialInstance and into every BodyMaterialInstances entry.
//   4. The two scalar overlay parameters: with bDrawHDamageOverlay (and not bCloaking) the overlay is shown, parameter
//      HDamageOverlayParameterName = 1 and RageOverlayParameterName = bDrawRageOverlay ? 1 : 0; otherwise
//      HDamageOverlayParameterName = 0. Both only if there is an OverlayMaterialInstance.
//   5. LookYaw = Rotation.Yaw, and on a non-dedicated-server pawn with a mesh that is not in rigid-body physics the held
//      weapon (cast to AHuxleyWeapon, 0x11230950) gets its script event SetPosition(this) (0x1122DB10).
//   Exe quirks kept: ClientOverlayDuration is compared with RemainingOverlayDuration as raw integer bits (not as floats);
//   the "!= 0" test in the first branch is a float compare.
void AHuxleyPawn::TickSpecial(FLOAT DeltaSeconds)
{
	if (bLockMovement)		// bit 7 of +0x3B8
	{
		Velocity.X = ForcedVelocity.X;			// +0x104 = +0x5D0
		Velocity.Y = ForcedVelocity.Y;			// +0x108 = +0x5D4
		Acceleration.X = 0.f;
		Acceleration.Y = 0.f;
		Acceleration.Z = 0.f;
	}
	if (bLockRotation)		// bit 8 of +0x3B8
	{
		Rotation.Pitch = ForcedRotation.Pitch;	// +0xF8 = +0x5DC
		Rotation.Yaw = ForcedRotation.Yaw;
		Rotation.Roll = ForcedRotation.Roll;
	}

	Super::TickSpecial(DeltaSeconds);			// 0x10AF0A60
	ProcessHitCylinder();						// vtable +1020 (slot 255)
	if (bUpdateEyeheight)						// bit 14 of +0x3B4
	{
		UpdateEyeHeightNative(DeltaSeconds);	// vtable +1036 (slot 259) 0x1122F1B0
	}

	UBOOL bFading = FALSE;
	if (RemainingOverlayDuration <= 0.f)		// +0x4C8
	{
		if (ClientOverlayDuration != 0.f)		// +0x4CC
		{
			bNetDirty = TRUE;					// bit 7 of +0x84
			ClientOverlayDuration = 0.f;
		}
		eventSetOverlayHidden(TRUE);
		OverlayColor.R = 0.f;					// +0x4D0 .. +0x4DF
		OverlayColor.G = 0.f;
		OverlayColor.B = 0.f;
		OverlayColor.A = 0.f;
	}
	else
	{
		if (*(INT*)&ClientOverlayDuration != *(INT*)&RemainingOverlayDuration)		// raw bit compare in the exe
		{
			bNetDirty = TRUE;
			ClientOverlayDuration = RemainingOverlayDuration;
		}
		if (OverlayFadeDuration > RemainingOverlayDuration)		// +0x4C4
		{
			CurrentOverlayColor.R = 0.f;		// +0x4E0 .. +0x4EF
			CurrentOverlayColor.G = 0.f;
			CurrentOverlayColor.B = 0.f;
			CurrentOverlayColor.A = 0.f;
			bFading = TRUE;
		}
		RemainingOverlayDuration = RemainingOverlayDuration - DeltaSeconds;
	}

	if (!(CurrentOverlayColor == OverlayColor))		// FLinearColor::operator== (0x10CAB470): four exact float compares
	{
		CurrentOverlayColor = OverlayColor;
		if (bFading)
		{
			const FLOAT Scale = RemainingOverlayDuration / OverlayFadeDuration;
			CurrentOverlayColor.R = CurrentOverlayColor.R * Scale;
			CurrentOverlayColor.G = CurrentOverlayColor.G * Scale;
			CurrentOverlayColor.B = CurrentOverlayColor.B * Scale;
			CurrentOverlayColor.A = CurrentOverlayColor.A * Scale;
		}
		if (OverlayMaterialInstance != NULL)		// +0x52C
		{
			OverlayMaterialInstance->SetVectorParameterValue(DamageOverlayParameterName, CurrentOverlayColor);		// vtable +388
		}
		for (INT i = 0; i < BodyMaterialInstances.Num(); i++)		// +0x520 (Data), +0x524 (Num)
		{
			if (BodyMaterialInstances(i) != NULL)
			{
				BodyMaterialInstances(i)->SetVectorParameterValue(DamageOverlayParameterName, CurrentOverlayColor);
			}
		}
	}

	if (bDrawHDamageOverlay && !bCloaking)		// bit 29 set, bit 31 clear of +0x3B4
	{
		if (OverlayMaterialInstance != NULL)
		{
			eventSetOverlayHidden(FALSE);
			OverlayMaterialInstance->SetScalarParameterValue(HDamageOverlayParameterName, 1.f);		// vtable +392
			OverlayMaterialInstance->SetScalarParameterValue(RageOverlayParameterName, bDrawRageOverlay ? 1.f : 0.f);
		}
	}
	else if (OverlayMaterialInstance != NULL)
	{
		OverlayMaterialInstance->SetScalarParameterValue(HDamageOverlayParameterName, 0.f);
	}

	LookYaw = Rotation.Yaw;						// +0x548 = +0xFC
	if (WorldInfo->NetMode != NM_DedicatedServer && Mesh != NULL && Physics != PHYS_RigidBody)		// WorldInfo +0xA0, NetMode +0x330, Mesh +0x358
	{
		AHuxleyWeapon* HuxleyWeapon = Cast<AHuxleyWeapon>(Weapon);		// 0x11230950, Weapon +0x38C
		if (HuxleyWeapon != NULL)
		{
			HuxleyWeapon->eventSetPosition(this);		// 0x1122DB10
		}
	}
}

// 0x11231F50 [AHuxleyPawn vtable +768, slot 192 = AActor::ActorLineCheck]   retn 0x14
//   Line check against every primitive component in Components; returns TRUE when nothing was hit. The result is
//   accumulated into one FCheckResult (no early out). Identical to the reference engine's AActor::ActorLineCheck, so this is
//   most likely the engine's APawn/AGamePawn override placed in Huxley's object range (the first pawn class that overrides
//   slot 192); written here as an AHuxleyPawn member because the vtable listing names AHuxleyPawn as the owner.
//   UActorComponent test: the exe casts with the Engine class global 0x123DC440 (UPrimitiveComponent).
UBOOL AHuxleyPawn::ActorLineCheck(FCheckResult& Result, const FVector& End, const FVector& Start, const FVector& Extent, DWORD TraceFlags)
{
	UBOOL bHit = FALSE;
	for (INT ComponentIndex = 0; ComponentIndex < Components.Num(); ComponentIndex++)		// Components +0x44 (Data), +0x48 (Num)
	{
		UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Components(ComponentIndex));
		if (Primitive != NULL && !Primitive->LineCheck(Result, End, Start, Extent, TraceFlags))		// vtable +372
		{
			bHit = TRUE;
		}
	}
	return !bHit;
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyCharacter  (source file: huxleypawn.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x112322B0 [AHuxleyCharacter vtable +512, slot 128 = AActor::physWalking]   retn 8
//   Engine APawn::physWalking (0x10BD31E0), then, while walking and bSlideDown (bit 8 of +0x688), the slide-down step
//   (0x1122FBB0, see SlideDownMove). Inherited by Multi / Enemy / Hybrid / MMO characters.
void AHuxleyCharacter::physWalking(FLOAT deltaTime, INT Iterations)
{
	APawn::physWalking(deltaTime, Iterations);			// 0x10BD31E0
	if (Physics == PHYS_Walking && bSlideDown)			// +0x64 == 1, bit 8 of +0x688
	{
		SlideDownMove(deltaTime);						// 0x1122FBB0
	}
}

// 0x11232010 [AHuxleyCharacter non-virtual, thiscall, hidden return pointer first, FVector by value after it]   retn 0x10
//   Foot-to-floor offset for a foot position. Traces straight down from (Where.X, Where.Y, Location.Z + the cylinder's
//   Translation.Z) a distance of the cylinder extent's Z, with an extent box of fFootSize x fFootSize x that Z, against the
//   world (trace flags 0x2086), and returns (0, 0, Hit.Time * ExtentZ), the Z clamped to fFootOffsetStand (fFootOffsetSit
//   while crouched, bIsCrouched = bit 3 of +0x1E4) and raised by fHeightCorrectionOnStaticMesh when the trace hit a static
//   mesh actor or terrain. Where.Z is ignored: the exe overwrites its by-value copy with Location.Z + the cylinder offset.
//   Name is a guess.
//   Exe quirks: the returned vector is built as `Out.X *= 0.0f` etc. on the caller's uninitialised result slot (the hidden
//   return pointer), so X/Y are 0 unless that slot held NaN/Inf; reproduced here as 0.
//   The cylinder offset is read at UCylinderComponent+0x198 (= UPrimitiveComponent::Translation.Z in the 3240 layout, +0x190
//   is Translation) and 0.0 is added; the reference engine headers have no such member, so it is read by raw offset.
//   SingleLineCheck's seventh argument (0) is an extra parameter of the 3240 engine (also in HuxleyMMOCharacter_01.cpp).
FVector AHuxleyCharacter::CalcFootHeightOffset(FVector Where)
{
	FLOAT CylinderOffsetZ = 0.f;
	UCylinderComponent* Cylinder = Cast<UCylinderComponent>(CollisionComponent);		// 0x10B150F0, CollisionComponent +0x168
	if (Cylinder != NULL)
	{
		CylinderOffsetZ = *(FLOAT*)((BYTE*)Cylinder + 0x198) + 0.f;						// Translation.Z
	}
	const FLOAT TopZ = Location.Z + CylinderOffsetZ;									// the exe's `v50`

	const FVector CylinderExtent = GetCylinderExtent();									// 0x10B16BB0

	FVector Out(0.f, 0.f, 0.f);

	FCheckResult Hit(1.f);																// zeroed, Time = 1.0, Item/BoneName fields -1
	const FVector Start(Where.X, Where.Y, TopZ - 0.f);
	const FVector End(Where.X, Where.Y, (TopZ - 0.f) - CylinderExtent.Z);
	const FVector BoxExtent(fFootSize, fFootSize, CylinderExtent.Z);					// fFootSize +0x6C0
	GWorld->SingleLineCheck(Hit, NULL, End, Start, 0x2086, BoxExtent, NULL);			// 0x10B7BA00 (GWorld = 0x123DA1FC)

	Out.Z = Hit.Time * CylinderExtent.Z;
	if (!bIsCrouched)
	{
		if (Out.Z > fFootOffsetStand)		// +0x6C8
		{
			Out.Z = fFootOffsetStand;
		}
	}
	else
	{
		if (Out.Z > fFootOffsetSit)			// +0x6C4
		{
			Out.Z = fFootOffsetSit;
		}
	}

	// 0x123DC0B8 = AStaticMeshActorBase class, 0x123DD118 = ATerrain class (UnTerrain.cpp, size 656).
	// ATerrain is declared in EngineTerrainClasses.h, which RecompEngine.h does not include: the terrain half is guarded.
	if (Hit.Actor != NULL
		&& (Hit.Actor->IsA(AStaticMeshActorBase::StaticClass())
#if RECOMP_ENGINE_3240
			|| Hit.Actor->IsA(HxTerrainClass())
#endif
			))
	{
		Out.Z = fHeightCorrectionOnStaticMesh + Out.Z;		// +0x6D8
	}
	return Out;
}

// 0x11232970 [AHuxleyCharacter non-virtual, thiscall, retn 4]   Name is a guess.
//   Foot translation of a moving pawn: fFootNodeAim = 0. Walking: probe point = Location (crouched) or Location + horizontal
//   velocity direction (normalised with SMALL_NUMBER) * cylinder radius; NewTranslation = CalcFootHeightOffset(probe) with
//   Z += 0.0. Any other physics: NewTranslation *= 0.0 (the exe multiplies, not assigns). The stack argument is unused.
void AHuxleyCharacter::CalcFootTranslationMoving(FLOAT DeltaSeconds)
{
	fFootNodeAim = 0.f;			// +0x73C
	if (Physics == PHYS_Walking)
	{
		FVector Dir(Velocity.X, Velocity.Y, 0.f);
		Dir.Normalize(SMALL_NUMBER);
		FVector Probe;
		if (bIsCrouched)		// bit 3 of +0x1E4
		{
			Probe = Location;
		}
		else
		{
			const FLOAT Radius = GetCylinderExtent().X;
			const FVector Step(Dir.X * Radius, Dir.Y * Radius, Radius * 0.f);
			Probe = FVector(Location.X + Step.X, Location.Y + Step.Y, Location.Z + Step.Z);
		}
		const FVector Offset = CalcFootHeightOffset(Probe);
		NewTranslation.X = Offset.X;		// +0x70C
		NewTranslation.Y = Offset.Y;
		NewTranslation.Z = Offset.Z;
		NewTranslation.Z = NewTranslation.Z + 0.f;
	}
	else
	{
		NewTranslation.X = NewTranslation.X * 0.f;
		NewTranslation.Y = NewTranslation.Y * 0.f;
		NewTranslation.Z = NewTranslation.Z * 0.f;
		NewTranslation.Z = NewTranslation.Z + 0.f;
	}
}

// 0x11232AE0 [AHuxleyCharacter non-virtual, DeltaSeconds on the stack, retn 4]   Name is a guess.
//   Foot translation of a standing pawn. The first call clears the foot state (bInited, bit 11 of +0x688). Walking: bMoved
//   (bit 9) = Location differs from vOldLocation, bRotated (bit 10) = Rotation differs from rOldRotation (the old copies are
//   refreshed, and on movement fLastMoving is reloaded from fLastMovingSubTime); fLastMoving counts down. While moving,
//   turning or fLastMoving > 0 both feet are re-probed: vFootLocAdjR / vFootLocAdjL = CalcFootHeightOffset(bone location of
//   NameFootR / NameFootL). The lower foot supplies NewTranslation (the higher one while crouched) and fFootNodeAim =
//   (difference of the feet Z) / fFootOffsetStand. Not walking: NewTranslation *= 0.0.
//   The register argument edi (leaked from the caller) is passed on to CalcFootHeightOffset and ignored there.
void AHuxleyCharacter::CalcFootTranslationStanding(FLOAT DeltaSeconds)
{
	if (!bInited)		// bit 11 of +0x688
	{
		bInited = TRUE;
		vFootLocAdjR = FVector(0.f, 0.f, 0.f);		// +0x74C
		vFootLocAdjL = FVector(0.f, 0.f, 0.f);		// +0x740
		rOldRotation.Pitch = 0;						// +0x758
		rOldRotation.Yaw = 0;
		rOldRotation.Roll = 0;
		vOldLocation = FVector(0.f, 0.f, 0.f);		// +0x764
	}

	if (Physics == PHYS_Walking)
	{
		bMoved = (vOldLocation.X != Location.X || vOldLocation.Y != Location.Y || vOldLocation.Z != Location.Z);		// bit 9
		if (bMoved)
		{
			fLastMoving = fLastMovingSubTime;		// +0x770 = +0x774
			vOldLocation = Location;
		}
		bRotated = (rOldRotation.Pitch != Rotation.Pitch || rOldRotation.Yaw != Rotation.Yaw || rOldRotation.Roll != Rotation.Roll);		// bit 10, integer compares
		if (bRotated)
		{
			rOldRotation = Rotation;
		}
		if (fLastMoving > 0.f)
		{
			fLastMoving = fLastMoving - DeltaSeconds;
		}

		if (bMoved || bRotated || fLastMoving > 0.f)
		{
			vFootLocAdjR = CalcFootHeightOffset(Mesh->GetBoneLocation(NameFootR, 0));		// 0x10B5E300, Mesh +0x358, NameFootR +0x6B8
			vFootLocAdjL = CalcFootHeightOffset(Mesh->GetBoneLocation(NameFootL, 0));		// NameFootL +0x6B0
		}

		const FLOAT ZR = vFootLocAdjR.Z;
		const FLOAT ZL = vFootLocAdjL.Z;
		const FVector* Chosen;
		FLOAT ZDelta;
		if (bIsCrouched)
		{
			Chosen = (ZL <= ZR) ? &vFootLocAdjL : &vFootLocAdjR;
			ZDelta = ZL - ZR;
		}
		else
		{
			Chosen = (ZL <= ZR) ? &vFootLocAdjR : &vFootLocAdjL;
			ZDelta = ZR - ZL;
		}
		const FLOAT Aim = ZDelta / fFootOffsetStand;		// +0x6C8

		NewTranslation.X = Chosen->X;						// +0x70C
		NewTranslation.Y = Chosen->Y;
		NewTranslation.Z = Chosen->Z;
		fFootNodeAim = Aim;									// +0x73C
		NewTranslation.Z = NewTranslation.Z + 0.f;
	}
	else
	{
		NewTranslation.X = NewTranslation.X * 0.f;
		NewTranslation.Y = NewTranslation.Y * 0.f;
		NewTranslation.Z = 0.f * NewTranslation.Z;
	}
}

// 0x11232FA0 [AHuxleyCharacter vtable +836, slot 209 = ForceProcessFootToFloor (native, script `ForceProcessFootToFloor()`)]
//   With bEnableFootPlacement: reset the vertical aim of both idle blend nodes (UAnimNodeSequenceBlendByAim +0x10C = Aim.Y)
//   and fFootNodeAim, run the standing or the moving foot translation (standing when the velocity length is 0 and the pawn is
//   walking), then store NewTranslationWorld = Location - NewTranslation and copy it to OldTranslationWorld (so the next
//   UpdateFootPlacement does not blend).
void AHuxleyCharacter::ForceProcessFootToFloor()
{
	if (bEnableFootPlacement)		// bit 6 of +0x688
	{
		if (NodeIdleCtrl != NULL)			// +0x6EC
		{
			*(FLOAT*)((BYTE*)NodeIdleCtrl + 0x10C) = 0.f;		// Aim.Y
		}
		if (NodeIdleCtrl_Crouch != NULL)	// +0x6F0
		{
			*(FLOAT*)((BYTE*)NodeIdleCtrl_Crouch + 0x10C) = 0.f;
		}
		fFootNodeAim = 0.f;

		const FLOAT SpeedSq = Velocity.Y * Velocity.Y + Velocity.X * Velocity.X + Velocity.Z * Velocity.Z;
		const FLOAT Speed = appSqrt(SpeedSq);
		if (Speed <= 0.f && Physics == PHYS_Walking)
		{
			CalcFootTranslationStanding(0.f);
		}
		else
		{
			CalcFootTranslationMoving(0.f);
		}

		const FLOAT X = Location.X - NewTranslation.X;
		const FLOAT Y = Location.Y - NewTranslation.Y;
		const FLOAT Z = Location.Z - NewTranslation.Z;
		NewTranslationWorld.X = X;		// +0x718
		OldTranslationWorld.X = X;		// +0x700
		NewTranslationWorld.Y = Y;
		OldTranslationWorld.Y = Y;
		NewTranslationWorld.Z = Z;
		OldTranslationWorld.Z = Z;
	}
}

// 0x112330B0 [AHuxleyCharacter non-virtual, called from TickSpecial 0x11234A20]   (name from HuxleyMisc_03.decls)
//   Per-tick foot placement: the same node reset and standing / moving foot translation as ForceProcessFootToFloor, then
//   NewTranslationWorld = Location - NewTranslation. If it differs from OldTranslationWorld, a walking pawn with a small tick
//   (<= 0.1 s) copies X/Y and moves Z toward the new value by DeltaSeconds / 0.1 of the gap; any other case copies it whole.
//   OldTranslation.Z = Location.Z - OldTranslationWorld.Z, and the mesh component's Translation (SkeletalMeshComponent
//   +0x190 in the 3240 layout, +400 decimal) = vTranslationOrg - OldTranslation (X, Y, Z).
//   The 0.1 constant is the double 0.1000000014901161 (the float 0.1f widened); kept as a float literal with the same value.
void AHuxleyCharacter::UpdateFootPlacement(FLOAT DeltaSeconds)
{
	if (NodeIdleCtrl != NULL)
	{
		*(FLOAT*)((BYTE*)NodeIdleCtrl + 0x10C) = 0.f;
	}
	if (NodeIdleCtrl_Crouch != NULL)
	{
		*(FLOAT*)((BYTE*)NodeIdleCtrl_Crouch + 0x10C) = 0.f;
	}
	fFootNodeAim = 0.f;

	const FLOAT SpeedSq = Velocity.Z * Velocity.Z + Velocity.X * Velocity.X + Velocity.Y * Velocity.Y;
	const FLOAT Speed = appSqrt(SpeedSq);
	if (Speed <= 0.f && Physics == PHYS_Walking)
	{
		CalcFootTranslationStanding(DeltaSeconds);
	}
	else
	{
		CalcFootTranslationMoving(DeltaSeconds);
	}

	const FLOAT NewX = Location.X - NewTranslation.X;
	const FLOAT NewY = Location.Y - NewTranslation.Y;
	const FLOAT NewZ = Location.Z - NewTranslation.Z;
	NewTranslationWorld.X = NewX;
	NewTranslationWorld.Y = NewY;
	NewTranslationWorld.Z = NewZ;

	if (OldTranslationWorld.X != NewTranslationWorld.X || OldTranslationWorld.Y != NewTranslationWorld.Y || OldTranslationWorld.Z != NewTranslationWorld.Z)
	{
		if (DeltaSeconds <= (FLOAT)0.1000000014901161 && Physics == PHYS_Walking)
		{
			OldTranslationWorld.X = NewX;
			OldTranslationWorld.Y = NewY;
			OldTranslationWorld.Z = (FLOAT)(DeltaSeconds * (NewZ - OldTranslationWorld.Z) / 0.1000000014901161 + OldTranslationWorld.Z);
		}
		else
		{
			OldTranslationWorld.X = NewX;
			OldTranslationWorld.Y = NewY;
			OldTranslationWorld.Z = NewZ;
		}
	}

	OldTranslation.Z = Location.Z - OldTranslationWorld.Z;		// +0x6FC

	const FLOAT DX = vTranslationOrg.X - OldTranslation.X;		// +0x724 - +0x6F4
	const FLOAT DY = vTranslationOrg.Y - OldTranslation.Y;
	const FLOAT DZ = vTranslationOrg.Z - OldTranslation.Z;
	FLOAT* MeshTranslation = (FLOAT*)((BYTE*)Mesh + 400);		// Mesh +0x358; USkeletalMeshComponent Translation (+0x190); 64BIT: offset is 32-bit layout
	MeshTranslation[0] = DX;
	MeshTranslation[1] = DY;
	MeshTranslation[2] = DZ;
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyBattleCharacter  (source file: huxleypawn.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11231900 [AHuxleyBattleCharacter vtable +324, slot 81 = AActor::NativePostRenderFor]   retn 0x20
//   Enemy beacon: runs the engine NativePostRenderFor (0x10B11220) only for a pawn that
//   - is rendered for a local player PC (Cast<ULocalPlayer>(PC->Player), 0x10B14FF0), and either has bPostRenderIfNotVisible
//     or was visible to that player (ULocalPlayer::GetActorVisibility, 0x10B36CE0 -> 0x10EA29C0 on +0x94),
//   - is in front of the camera ((Location - CameraPosition) . CameraDir > 0),
//   - is not the player's own view target (PC->ViewTarget != this),
//   - is nearer than EnemyBeaconMaxDist with the player's LODDistanceFactor applied
//     (EnemyBeaconMaxDist^2 > distSq * LODDistanceFactor^2),
//   - has a PlayerReplicationInfo and the game replication info says it is not on PC's team
//     (WorldInfo->GRI->OnSameTeam(this, PC), vtable +792), and
//   - the last post-render trace was at least 0.5 s ago or bStigmatizedBy (bit 6 of +0x9EC) is set.
//   Exe quirk: PC->ViewTarget (+0x300) is loaded before the others but only compared with `this`; and `Super` is the engine
//   routine at 0x10B11220, not an AHuxleyMMOCharacter override.
void AHuxleyBattleCharacter::NativePostRenderFor(APlayerController* PC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir)
{
	if (PC == NULL)
	{
		return;
	}
	ULocalPlayer* LP = Cast<ULocalPlayer>(PC->Player);		// 0x10B14FF0, PC->Player +0x2C8
	if (LP == NULL)
	{
		return;
	}
	if (!bPostRenderIfNotVisible && !LP->GetActorVisibility(this))		// bit 0 of +0x80
	{
		return;
	}

	const FLOAT DX = Location.X - CameraPosition.X;
	const FLOAT DY = Location.Y - CameraPosition.Y;
	const FLOAT DZ = Location.Z - CameraPosition.Z;
	const FLOAT Facing = CameraDir.Y * DY + DX * CameraDir.X + CameraDir.Z * DZ;
	if (!(Facing > 0.f))
	{
		return;
	}
	if (PC->ViewTarget == this)		// +0x300
	{
		return;
	}

	const FLOAT CX = CameraPosition.X - Location.X;
	const FLOAT CY = CameraPosition.Y - Location.Y;
	const FLOAT CZ = CameraPosition.Z - Location.Z;
	const FLOAT DistSq = CZ * CZ + CY * CY + CX * CX;
	const FLOAT LODScaleSq = PC->LODDistanceFactor * PC->LODDistanceFactor;		// +0x314
	const FLOAT MaxDistSq = EnemyBeaconMaxDist * EnemyBeaconMaxDist;			// +0xEE0
	if (!(MaxDistSq > DistSq * LODScaleSq))
	{
		return;
	}

	AGameReplicationInfo* GRI = WorldInfo->GRI;		// +0x32C
	if (GRI == NULL)
	{
		return;
	}
	if (PlayerReplicationInfo != NULL && PC->ViewTarget != NULL && !GRI->OnSameTeam(this, PC)		// PlayerReplicationInfo +0x31C
		&& (WorldInfo->TimeSeconds - LastPostRenderTraceTime >= 0.5f || bStigmatizedBy))		// +0x2D8, +0xEE8
	{
		Super::NativePostRenderFor(PC, Canvas, CameraPosition, CameraDir);		// 0x10B11220
	}
}

// 0x11231300 [AHuxleyBattleCharacter vtable +1064, slot 266 = GetLadderTargetLoc (native)]
//   Called by script LadderDownStartAniStart. Finds the ladder volume under the pawn if LadderVolNow is unset (the volume
//   probe of 0x1122E030 must be a ladder volume), then lays out the climb-down animation path from the volume's WallDir:
//   with D = normalised WallDir direction and R = cylinder radius (extent X):
//     vLadderDownStart = (Vol.X + 0.5 * D.X * R, Vol.Y + 0.5 * D.Y * R, pawn Z)
//     vLadderDownEnd   = (Vol.X - 0.75 * D.X * R, Vol.Y - 0.75 * D.Y * R, pawn Z - 1.5 * extent Z)
//     rLadderDownEnd = WallDir, rLadderDownStart = WallDir with Yaw - 0x8000 (turned around).
//   The exe computes in x87 (double multiplies with the double constants 0.5, 0.75, 1.5, stored to float); floats here.
//   Exe quirk: D.Z is also scaled and added (its Z result is computed but never stored: the end Z uses the pawn's Z).
void AHuxleyBattleCharacter::GetLadderTargetLoc()
{
	const FVector Extent = GetCylinderExtent();		// 0x10B16BB0
	if (LadderVolNow == NULL)						// +0xE88
	{
		APhysicsVolume* Volume = GetLadderCheckVolume();		// 0x1122E030
		if (Volume != NULL && Volume->IsA(ALadderVolume::StaticClass()))		// 0x109069F0
		{
			LadderVolNow = Cast<ALadderVolume>(Volume);		// 0x10BF1660
		}
	}
	if (LadderVolNow != NULL)
	{
		FVector Dir = LadderVolNow->WallDir.Vector();		// WallDir +0x240, FRotator::Vector 0x10A1D7C0
		Dir.Normalize(SMALL_NUMBER);						// 0x10A196F0 (SMALL_NUMBER = 1e-8)
		const FLOAT PawnZ = Location.Z;						// +0xF4
		const FVector Scaled(Dir.X * Extent.X, Dir.Y * Extent.X, Extent.X * Dir.Z);

		vLadderDownStart.X = LadderVolNow->Location.X + Scaled.X * 0.5;		// vLadderDownStart +0xE8C, volume Location +0xEC
		vLadderDownStart.Y = LadderVolNow->Location.Y + Scaled.Y * 0.5;
		vLadderDownStart.Z = PawnZ;

		vLadderDownEnd.X = LadderVolNow->Location.X - Scaled.X * 0.75;		// +0xE98
		vLadderDownEnd.Y = LadderVolNow->Location.Y - Scaled.Y * 0.75;
		vLadderDownEnd.Z = PawnZ - Extent.Z * 1.5;

		rLadderDownEnd = LadderVolNow->WallDir;				// +0xEB0
		rLadderDownStart = LadderVolNow->WallDir;			// +0xEA4
		rLadderDownStart.Yaw -= 0x8000;
	}
}

// 0x11231550 [AHuxleyBattleCharacter vtable +1068, slot 267 = ProcessLadderDownIn (native), retn 4]
//   Finishes the climb-down start: with a NULL ladder volume it falls back to the ladder under the pawn (0x1122E030); then
//   SetLocation(vLadderDownEnd), SetRotation(L->WallDir); the owning AHuxleyPlayerController (Cast 0x111600C0) gets its
//   rotation set to (its own Pitch, WallDir.Yaw, WallDir.Roll) and bKeepMovedir (bit 26 of +0x4F4) set; then
//   ProcessLadderVolumeChange (vtable +1072) and the script event FixCameraForLadder(true, L).
//   Exe quirks: the controller rotation uses the pawn's Controller (+0x1D0) rotation Pitch (+0xF8) as the pitch; the cast of
//   the controller is not checked for NULL before the flag write, as in the exe (Controller non-NULL but not a player
//   controller would crash it).
void AHuxleyBattleCharacter::ProcessLadderDownIn(ALadderVolume* LadderVol)
{
	if (LadderVol == NULL)
	{
		APhysicsVolume* Volume = GetLadderCheckVolume();		// 0x1122E030
		if (Volume == NULL || !Volume->IsA(ALadderVolume::StaticClass()))
		{
			return;
		}
		LadderVol = Cast<ALadderVolume>(Volume);
		if (LadderVol == NULL)
		{
			return;
		}
	}

	SetLocation(vLadderDownEnd);			// 0x10BB5340, +0xE98
	SetRotation(LadderVol->WallDir);		// 0x10BB6DE0

	if (Controller != NULL)					// +0x1D0
	{
		AHuxleyPlayerController* PC = Cast<AHuxleyPlayerController>(Controller);		// 0x111600C0
		const INT ControllerPitch = Controller->Rotation.Pitch;							// +0xF8
		PC->SetRotation(FRotator(ControllerPitch, LadderVol->WallDir.Yaw, LadderVol->WallDir.Roll));
		PC->bKeepMovedir = TRUE;															// bit 26 of +0x4F4
	}

	ProcessLadderVolumeChange();			// vtable +1072 (slot 268)
	eventFixCameraForLadder(TRUE, LadderVol);
}

// 0x112316F0 [AHuxleyBattleCharacter non-virtual]   Name is a guess (leaving the ladder-head state).
//   Runs from UpdateLadderHeadState just before LadderHeadStateOld is overwritten, so LadderHeadStateOld (+0xE5D) is the
//   state being left. Leaving LVOL_HEADIN (3): to NVOL_HEADOUT (0) the weapon is shown again (script WeaponHide(false, true)),
//   LadderHeadOutNode->SetBlendTarget(1, 0) and the player controller's bKeepMovedir is cleared; to LVOL_HEADOUT (2) the same
//   without clearing bKeepMovedir.
//   Exe quirk: LadderHeadOutNode (+0xE78) is used without a NULL check.
void AHuxleyBattleCharacter::LadderHeadStateLeaveHeadIn()
{
	if (LadderHeadStateOld == 3)		// +0xE5D, ELADDERHEADSTAT: 0 NVOL_HEADOUT, 1 NVOL_HEADIN, 2 LVOL_HEADOUT, 3 LVOL_HEADIN
	{
		if (LadderHeadStateNow == 0)	// +0xE5C
		{
			eventWeaponHide(FALSE, TRUE);
			LadderHeadOutNode->SetBlendTarget(1.f, 0.f);		// 0x10D61DF0
			AHuxleyPlayerController* PC = Cast<AHuxleyPlayerController>(Controller);	// 0x111600C0
			if (PC != NULL)
			{
				PC->bKeepMovedir = FALSE;
			}
		}
		if (LadderHeadStateNow == 2)
		{
			eventWeaponHide(FALSE, TRUE);
			LadderHeadOutNode->SetBlendTarget(1.f, 0.f);
		}
	}
}

// 0x112317E0 [AHuxleyBattleCharacter non-virtual]   Name is a guess. Called from TickSpecial while LadderHeadOutNode exists.
//   LadderHeadStateNow = 0 off a ladder; on a ladder (Physics == PHYS_Ladder, 9) 3 (LVOL_HEADIN) when the head volume
//   (HeadVolume +0x2B0) is a ladder volume, else 2 (LVOL_HEADOUT). When it changed since last tick: the three transition
//   routines (0x1122E3B0, LadderHeadStateLeaveHeadIn, 0x1122E4A0) run and LadderHeadStateOld = Now.
void AHuxleyBattleCharacter::UpdateLadderHeadState()
{
	if (Physics == PHYS_Ladder)
	{
		if (Cast<ALadderVolume>(HeadVolume) != NULL)		// 0x10BF1660, HeadVolume +0x2B0
		{
			LadderHeadStateNow = 3;
		}
		else
		{
			LadderHeadStateNow = 2;
		}
	}
	else
	{
		LadderHeadStateNow = 0;
	}

	if (LadderHeadStateOld != LadderHeadStateNow)
	{
		LadderStateFromHeadOut();				// 0x1122E3B0
		LadderHeadStateLeaveHeadIn();			// 0x112316F0
		LadderStateFromLadderOut();				// 0x1122E4A0
		LadderHeadStateOld = LadderHeadStateNow;
	}
}

// 0x11231200 [AHuxleyBattleCharacter non-virtual]   Name is a guess. Called from SetZone when the volume did not change.
//   Starts the climb-down-onto-a-ladder animation: not while it already plays, only while walking or falling, when the probe
//   volume (0x1122E030) is a ladder volume, the pawn is controlled by an AHuxleyPlayerController, no skill blocks ladders
//   (eventLadderBlockBySkill 0x1122DBF0), the player is looking toward the ladder (0x1122E270, called with the volume's WallDir
//   as a vector) and the path is not blocked (0x1122E0F0). Then SkillBlockByLadder() and LadderDownStartAni() are raised.
void AHuxleyBattleCharacter::CheckLadderDownStart()
{
	if (bLadderDownAniPlaying)		// bit 10 of +0x3B8
	{
		return;
	}
	if (Physics != PHYS_Walking && Physics != PHYS_Falling)		// +0x64 == 1 or 2
	{
		return;
	}
	APhysicsVolume* Volume = GetLadderCheckVolume();			// 0x1122E030
	if (Volume == NULL || !Volume->IsA(ALadderVolume::StaticClass()))
	{
		return;
	}
	ALadderVolume* Ladder = Cast<ALadderVolume>(Volume);
	if (Ladder == NULL)
	{
		return;
	}
	AHuxleyPlayerController* PC = Cast<AHuxleyPlayerController>(Controller);		// 0x111600C0
	if (PC == NULL)
	{
		return;
	}
	if (eventLadderBlockBySkill())		// 0x1122DBF0
	{
		return;
	}
	const FVector WallDirection = Ladder->WallDir.Vector();		// WallDir +0x240
	if (IsFacingLadderEntry(PC, WallDirection) && !IsLadderDownBlocked(Ladder))		// 0x1122E270, 0x1122E0F0
	{
		eventSkillBlockByLadder();		// 0x1122DC30
		eventLadderDownStartAni();		// 0x1122DC90
	}
}

// 0x11231850 [AHuxleyBattleCharacter non-virtual]   Name is a guess. Called last from SetZone.
//   Keeps LadderVolNow (+0xE88) in step with the physics: dropped when the pawn is not on a ladder. On a ladder with no
//   volume yet, the volume at the pawn's Location is looked up (WorldInfo->GetPhysicsVolume, no touch check): a ladder volume
//   becomes LadderVolNow and the pawn takes its WallDir as its rotation; a non-ladder volume ends the ladder (swimming if it
//   is a water volume, bit 10 of +0x20C, else falling); no volume at all means falling.
void AHuxleyBattleCharacter::UpdateLadderVolNow()
{
	const BYTE CurrentPhysics = Physics;
	if (CurrentPhysics != PHYS_Ladder)
	{
		if (LadderVolNow != NULL)
		{
			LadderVolNow = NULL;
		}
	}
	if (CurrentPhysics == PHYS_Ladder && LadderVolNow == NULL)
	{
		APhysicsVolume* Volume = WorldInfo->GetPhysicsVolume(Location, this, FALSE);		// WorldInfo +0xA0, 0x10B76ED0
		if (Volume != NULL)
		{
			if (Volume->IsA(ALadderVolume::StaticClass()))		// class getter 0x10A5C720
			{
				LadderVolNow = Cast<ALadderVolume>(Volume);
				SetRotation(LadderVolNow->WallDir);				// 0x10BB6DE0
			}
			else
			{
				Physics = (BYTE)((Volume->bWaterVolume ? 1 : 0) | PHYS_Falling);		// bit 10 of +0x20C | 2
			}
		}
		else
		{
			Physics = PHYS_Falling;
		}
	}
}

// 0x112326F0 [AHuxleyBattleCharacter vtable +464, slot 116 = AActor::SetZone]   retn 8
//   APawn::SetZone with the ladder additions (the reference engine's version is the template).
//   Nothing happens for a deleted pawn or while the climb-down animation plays. The physics volume at Location and the head
//   volume at Location + (0, 0, BaseEyeHeight) are looked up with the touch check only for a colliding pawn on a real update.
//   Volume change (not a test): leaving a ladder volume raises FixCameraForLadder(false, old) (0x1122DCC0), the old volume
//   gets PawnLeavingVolume, the pawn PhysicsVolumeChange, the controller NotifyPhysicsVolumeChange; entering the new one
//   raises PawnEnteredVolume and, when the head is in the same volume and it is a ladder volume, FixCameraForLadder(true, new).
//   Head volume change: Controller->NotifyHeadVolumeChange (or the pawn's HeadVolumeChange when it returns FALSE).
//   Finally, unless the volume changed on this call or the pawn already climbs, CheckLadderDownStart, then UpdateLadderVolNow.
void AHuxleyBattleCharacter::SetZone(UBOOL bTest, UBOOL bForceRefresh)
{
	UBOOL bVolumeChangedAndNotified = FALSE;
	if (bDeleteMe || bLadderDownAniPlaying)		// bit 3 of +0x7C, bit 10 of +0x3B8
	{
		return;
	}

	const UBOOL bUseTouch = bCollideActors && !bTest && !bForceRefresh;		// bit 18 of +0x80
	APhysicsVolume* NewVolume = GWorld->GetWorldInfo()->GetPhysicsVolume(Location, this, bUseTouch);		// 0x10AD0BF0, 0x10B76ED0
	const UBOOL bUseTouchHead = bCollideActors && !bTest && !bForceRefresh;
	const FVector HeadLocation(Location.X + 0.f, Location.Y + 0.f, Location.Z + BaseEyeHeight);		// BaseEyeHeight +0x294
	APhysicsVolume* NewHeadVolume = GWorld->GetWorldInfo()->GetPhysicsVolume(HeadLocation, this, bUseTouchHead);

	if (NewVolume != PhysicsVolume)		// PhysicsVolume +0xE8
	{
		if (!bTest)
		{
			ALadderVolume* OldLadder = Cast<ALadderVolume>(PhysicsVolume);		// 0x10BF1660
			if (OldLadder != NULL)
			{
				eventFixCameraForLadder(FALSE, OldLadder);						// 0x1122DCC0
			}
			if (PhysicsVolume != NULL)
			{
				PhysicsVolume->eventPawnLeavingVolume(this);					// 0x10B75360
				eventPhysicsVolumeChange(NewVolume);							// 0x10B75280
			}
			if (Controller != NULL)
			{
				Controller->eventNotifyPhysicsVolumeChange(NewVolume);			// 0x10B755E0
			}
			bVolumeChangedAndNotified = TRUE;
		}
		PhysicsVolume = NewVolume;
		if (!bTest)
		{
			PhysicsVolume->eventPawnEnteredVolume(this);						// 0x10B753B0
			ALadderVolume* NewLadder = Cast<ALadderVolume>(PhysicsVolume);
			if (NewVolume == NewHeadVolume)
			{
				if (NewLadder != NULL)
				{
					eventFixCameraForLadder(TRUE, NewLadder);
				}
			}
		}
	}

	if (NewHeadVolume != HeadVolume)	// HeadVolume +0x2B0
	{
		if (!bTest)
		{
			if (Controller == NULL || !Controller->eventNotifyHeadVolumeChange(NewHeadVolume))		// 0x10B75570
			{
				eventHeadVolumeChange(NewHeadVolume);							// 0x10B756A0
			}
		}
		HeadVolume = NewHeadVolume;
	}

	if (!bVolumeChangedAndNotified && Physics != PHYS_Ladder)
	{
		CheckLadderDownStart();			// 0x11231200
	}
	UpdateLadderVolNow();				// 0x11231850
}

// 0x11232890 [AHuxleyBattleCharacter vtable +512, slot 128 = AActor::physWalking]   retn 8
//   While the climb-down animation plays (bLadderDownAniPlaying) the pawn is held still at vLadderDownStart (velocity and
//   acceleration cleared, SetLocation). Otherwise it is AHuxleyCharacter::physWalking, which the exe inlined here (APawn::
//   physWalking 0x10BD31E0 + the slide-down step when walking and bSlideDown).
void AHuxleyBattleCharacter::physWalking(FLOAT deltaTime, INT Iterations)
{
	if (bLadderDownAniPlaying)
	{
		Velocity.X = 0.f;				// +0x104 .. +0x10C
		Velocity.Y = 0.f;
		Velocity.Z = 0.f;
		Acceleration.X = 0.f;			// +0x110 .. +0x118
		Acceleration.Y = 0.f;
		Acceleration.Z = 0.f;
		SetLocation(vLadderDownStart);	// 0x10BB5340, +0xE8C
	}
	else
	{
		AHuxleyCharacter::physWalking(deltaTime, Iterations);		// inlined by the exe (LTCG)
	}
}

// 0x11235310 [AHuxleyBattleCharacter vtable +444, slot 111 = AActor::TickSpecial]   retn 4
//   Super (AHuxleyCharacter 0x11234A20), the ladder head-state update while LadderHeadOutNode exists, the climb-down timer
//   (fLadderDownRestTime +0xEBC counts down, never below 0 -- stored as the integer 0 when it goes negative), the aim
//   offsets cleared while climbing down or with the head in a ladder (AimOffsetPct +0x778/+0x77C = 0) and, for a pawn with
//   Role == ROLE_Authority, the water-time bookkeeping: with BreathTime (+0x2BC) > 0 the pair LastUpdateInWaterTime /
//   InWaterTime is refreshed at most every 0.25 s, otherwise InWaterTime = 0.
void AHuxleyBattleCharacter::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds);		// 0x11234A20
	if (LadderHeadOutNode != NULL)			// +0xE78
	{
		UpdateLadderHeadState();			// 0x112317E0
	}
	const UBOOL bLadderAniPlaying = bLadderDownAniPlaying;
	if (bLadderAniPlaying)
	{
		fLadderDownRestTime = fLadderDownRestTime - DeltaSeconds;
		if (fLadderDownRestTime < 0.f)
		{
			*(INT*)&fLadderDownRestTime = 0;
		}
	}
	if (bLadderAniPlaying || LadderHeadStateNow == 3)
	{
		AimOffsetPct.X = 0.f;
		AimOffsetPct.Y = 0.f;
	}
	if (Role == ROLE_Authority)				// +0x66 == 3
	{
		if (BreathTime <= 0.f)
		{
			*(INT*)&InWaterTime = 0;		// +0xEFC
		}
		else if (WorldInfo->TimeSeconds - LastUpdateInWaterTime > 0.25f)		// +0x2D8, +0xEF8
		{
			LastUpdateInWaterTime = WorldInfo->TimeSeconds;
			InWaterTime = BreathTime;
		}
	}
}
#endif
