// HuxleyGap_16.cpp - huxleygap slice 16 (functions idx 1373-1437 of huxleygap.tags.tsv, huxleygap.c lines 28753-30925,
// 0x1122D850 - 0x1122FD10 .. 0x11230950).
// 65 functions, 20 of them real source (in huxleypawn.cpp / huxleycharacter.cpp / battle-character code):
//   AHuxleyMMOCharacter_Decoy      GetTeamNum
//   AHuxleyBattleCharacter         ladder helpers (probe volume, floor trace, look-down test, head-state change pre/post) and
//                                  ProcessLadderVolumeChange (native)
//   AHuxleyMMOCharacter_PubliusBase rotateToward
//   AHuxleyPawn                    setPhysics, physFalling, physicsRotation, CalculateSlopeSlide, a new eye-height virtual,
//                                  physRigidBody, DrawCross / ProcessHitCylinder / CompulsionTacticalMove / FixLocation (natives)
//   AHuxleyCharacter               SlideDownMove (the slide-down step called from physWalking) and UpdateSlideDown
// The other 45 are generated (IMPLEMENT_CLASS pieces, event wrappers, return-this stubs, TArray element accessors) and are only
// listed in HuxleyGap_16.NOTES.md.
// Definitions that need a declaration the generated headers do not have yet sit inside RECOMP_PENDING_DECLS (the lines are in
// HuxleyGap_16.decls).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// 0x10BC7AE0 (__stdcall) = the engine's FixedTurn (not in the 490 headers); same declaration as HuxleyGap_13.cpp / HuxleyVehicle_06.types.h.
extern INT FixedTurn(INT Current, INT Desired, INT DeltaRate);		// 0x10BC7AE0

// Engine-package StaticClass() accessors used by physRigidBody (the exe inlines the first one, calls the second). Which engine
// classes they are is NOT known (see NOTES, unresolved).

/*-----------------------------------------------------------------------------
	AHuxleyMMOCharacter_Decoy (huxleymmocharacter.cpp or similar)
-----------------------------------------------------------------------------*/

// 0x1122D850  vtable +316 (slot 79) = GetTeamNum (native): the low byte of TeamNum (+0xF18)
BYTE AHuxleyMMOCharacter_Decoy::GetTeamNum()
{
	return (BYTE)TeamNum;
}

/*-----------------------------------------------------------------------------
	AHuxleyBattleCharacter (ladder code; huxleybattlecharacter.cpp, guess)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x1122E030  non-virtual helper (called from 0x11231200, 0x11231300 and 0x11231550). NAME IS A GUESS.
//   The physics volume at a probe point half a radius in front of the pawn and 1.2 heights below its centre (the point the ladder
//   code uses to see whether the feet are over a ladder volume).
APhysicsVolume* AHuxleyBattleCharacter::GetLadderCheckVolume()
{
	const FVector Extent = GetCylinderExtent();		// 0x10B16BB0: (CollisionRadius, CollisionRadius, CollisionHeight)
	const FLOAT HalfRadius = Extent.X * 0.5f;
	const FVector Forward = Rotation.Vector();		// 0x10A1D7C0 on Rotation (+0xF8)
	FVector Probe;
	Probe.X = Location.X + Forward.X * HalfRadius;
	Probe.Y = Location.Y + Forward.Y * HalfRadius;
	Probe.Z = Location.Z + (-(Extent.Z * 1.2f));		// the exe ignores Forward.Z
	return WorldInfo->GetPhysicsVolume(Probe, this, 0);		// 0x10B76ED0 on WorldInfo (+0xA0)
}

// 0x1122E0F0  non-virtual helper (called from 0x11231200). NAME IS A GUESS. The LadderVol argument is not used.
//   Traces (world only, flags 1, zero extent) from a point one radius in front of the pawn straight down 2.2 heights. The exe
//   returns "SingleLineCheck returned 0", i.e. TRUE when the trace HIT something (ground ahead).
UBOOL AHuxleyBattleCharacter::IsLadderDownBlocked(ALadderVolume* LadderVol)
{
	const FVector Extent = GetCylinderExtent();		// 0x10B16BB0
	FVector Ahead = Rotation.Vector() * Extent.X;	// 0x10A1D7C0
	FVector Zero(0.f, 0.f, 0.f);
	FVector Start;
	Start.X = Ahead.X + Location.X;
	Start.Y = Ahead.Y + Location.Y;
	Start.Z = Ahead.Z + Location.Z;
	FCheckResult Hit(1.0f);
	const FLOAT Drop = -(Extent.Z * 2.2f);
	FVector End;
	End.X = Start.X + 0.f;
	End.Y = Start.Y + 0.f;
	End.Z = Start.Z + Drop;
	return GWorld->SingleLineCheck(Hit, this, End, Start, 1, Zero, NULL) == 0;		// 0x10B7BA00
}

// 0x1122E270  non-virtual helper (called from 0x11231200), retn 0x10. NAME IS A GUESS.
//   TRUE when the controller is looking steeply down (Rotation.Pitch between 0xC000 and 0xE000 as a signed int, i.e. -90..-45
//   degrees) and the pawn's facing is opposed (dot <= -0.9) to the ladder direction passed in. ClimbDir is a by-value copy that
//   the exe normalises in place (0x10A196F0, 1e-8).
UBOOL AHuxleyBattleCharacter::IsFacingLadderEntry(AHuxleyPlayerController* Viewer, FVector ClimbDir)
{
	const FVector Forward = Rotation.Vector();		// 0x10A1D7C0 on this+0xF8
	ClimbDir.Normalize(1.e-8f);						// 0x10A196F0, in place
	const INT ViewPitch = Viewer->Rotation.Pitch;	// +0xF8, no NULL check
	if (ViewPitch >= 49152 && ViewPitch <= 57344)
	{
		const FLOAT Dot = Forward.Y * ClimbDir.Y + ClimbDir.X * Forward.X + ClimbDir.Z * Forward.Z;
		if (Dot <= -0.9f)
		{
			return 1;
		}
	}
	return 0;
}

// 0x1122E3B0  non-virtual helper (called from 0x112317E0 when LadderHeadStateNow changes, before 0x112316F0). NAME IS A GUESS.
//   Only runs when the old head state was 0. Entering state 3 (head over a ladder volume): jump flag cleared, ladder-blocks-skill
//   notified, iron sight released, weapon hidden, and the head-out blend node snapped to 0. Entering state 2: node snapped to 1.
void AHuxleyBattleCharacter::LadderStateFromHeadOut()
{
	if (!LadderHeadStateOld)		// +0xE5D
	{
		if (LadderHeadStateNow == 3)		// +0xE5C
		{
			bJumping = FALSE;		// bit 1 of the dword at +0x3B8 (name from the header)
			eventSkillBlockByLadder();
			eventForceReleaseIronSight();
			eventWeaponHide(TRUE, TRUE);
			LadderHeadOutNode->SetBlendTarget(0.f, 0.f);		// 0x10D61DF0 on +0xE78, no NULL check
		}
		if (LadderHeadStateNow == 2)
		{
			LadderHeadOutNode->SetBlendTarget(1.f, 0.f);
		}
	}
}

// 0x1122E4A0  non-virtual helper (called from 0x112317E0 after 0x112316F0). NAME IS A GUESS.
//   Going from head state 2 to 3 repeats the "head enters a ladder volume" actions (without the jump flag).
void AHuxleyBattleCharacter::LadderStateFromLadderOut()
{
	if (LadderHeadStateOld == 2 && LadderHeadStateNow == 3)
	{
		eventSkillBlockByLadder();
		eventForceReleaseIronSight();
		eventWeaponHide(TRUE, TRUE);
		LadderHeadOutNode->SetBlendTarget(0.f, 0.f);
	}
}

#endif

// 0x1122E310  vtable +1072 (slot 268) = ProcessLadderVolumeChange (native; same slot for BattleCharacter and Decoy)
//   A copy of APawn's SetZone: look up the physics volume at the pawn's location; tell the old volume the pawn is leaving and the
//   pawn that its volume changed, notify the controller, store the new volume, tell the new volume the pawn entered.
//   The events are (by their probe-mask bits) PawnLeavingVolume (volume), PhysicsVolumeChange (pawn), NotifyPhysicsVolumeChange
//   (controller), PawnEnteredVolume (volume). The exe does not NULL-check the new volume.
void AHuxleyBattleCharacter::ProcessLadderVolumeChange()
{
	APhysicsVolume* NewVolume = GWorld->GetWorldInfo()->GetPhysicsVolume(Location, this, 0);		// 0x10AD0BF0 + 0x10B76ED0

	if (PhysicsVolume)		// +0xE8
	{
		PhysicsVolume->eventPawnLeavingVolume(this);		// 0x10B75360
		eventPhysicsVolumeChange(NewVolume);				// 0x10B75280
	}
	if (Controller)
	{
		Controller->eventNotifyPhysicsVolumeChange(NewVolume);		// 0x10B755E0
	}
	PhysicsVolume = NewVolume;
	NewVolume->eventPawnEnteredVolume(this);
}

/*-----------------------------------------------------------------------------
	AHuxleyMMOCharacter_PubliusBase (rotateToward is a copy of APawn's with Huxley's glider and focus additions)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x1122E570  vtable +872 (slot 218) = rotateToward (APawn virtual; slot 217 = IsGlider just before it, same order as the reference)
//   Does nothing while bRollToDesired. A glider gets Acceleration = facing * AccelRate. The desired rotation is the direction to
//   FocalPoint; a flying pawn whose MoveTarget (not yet the Focus) is closer than 1200 and clearly off that direction (dot below
//   0.9) re-aims at the MoveTarget instead and makes it the Focus. Desired yaw is wrapped to 16 bits, pitch/roll come from the
//   AI controller's PubliusViewRotation (+0x644/+0x64C of AHuxleyAI_Publius, read unchecked); a walking pawn with no pawn
//   MoveTarget gets pitch 0.
void AHuxleyMMOCharacter_PubliusBase::rotateToward(FVector FocalPoint)
{
	if (bRollToDesired)		// +0x1E8 bit 8
	{
		return;
	}
	if (IsGlider())		// vtable +868 (slot 217)
	{
		const FLOAT Rate = AccelRate;		// +0x270
		const FVector Forward = Rotation.Vector();		// 0x10A1D7C0
		Acceleration.X = Forward.X * Rate;
		Acceleration.Y = Forward.Y * Rate;
		Acceleration.Z = Forward.Z * Rate;		// Acceleration +0x110
	}

	FVector Direction(FocalPoint.X - Location.X, FocalPoint.Y - Location.Y, FocalPoint.Z - Location.Z);

	if (Physics == PHYS_Flying && Controller && Controller->MoveTarget && Controller->MoveTarget != Controller->Focus)
	{
		FVector ToTarget(Controller->MoveTarget->Location.X - Location.X, Controller->MoveTarget->Location.Y - Location.Y, Controller->MoveTarget->Location.Z - Location.Z);
		FLOAT Size = ToTarget.Size();		// 0x109F24C0
		if (Size < 1200.f)
		{
			Direction = Direction / Size;		// 0x10959170 (FVector operator/(FLOAT)), applied to the focal-point direction
			const FVector TargetDir = ToTarget.SafeNormal();		// inlined in the exe (== 1 -> as is, < 1e-8 -> zero, else rsqrt + Newton step)
			const FLOAT Dot = TargetDir.Y * Direction.Y + TargetDir.X * Direction.X + TargetDir.Z * Direction.Z;
			if (Dot < 0.9f)
			{
				Direction = TargetDir;
				Controller->Focus = Controller->MoveTarget;		// +0x200 = +0x1E4
			}
		}
	}

	AHuxleyAI_Publius* PubliusController = (AHuxleyAI_Publius*)Controller;		// not checked
	const FRotator Aim = Direction.Rotation();		// 0x10A19BE0
	DesiredRotation.Pitch = Aim.Pitch;
	DesiredRotation.Yaw = Aim.Yaw;
	DesiredRotation.Roll = Aim.Roll;
	DesiredRotation.Yaw &= 0xFFFF;		// the exe clears the high word (word at +0x186)
	DesiredRotation.Pitch = (WORD)PubliusController->PubliusViewRotation.Pitch;
	DesiredRotation.Roll = (WORD)PubliusController->PubliusViewRotation.Roll;
	if (Physics == PHYS_Walking && (!Controller || !Controller->MoveTarget || !Controller->MoveTarget->GetAPawn()))		// GetAPawn = AActor vtable +720
	{
		DesiredRotation.Pitch = 0;
	}
}

#endif

/*-----------------------------------------------------------------------------
	AHuxleyPawn (huxleypawn.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x1122E8B0  vtable +484 (slot 121) = AActor::setPhysics override
//   While falling, stamps StartedFallingTime (+0x680, really "last time seen falling") with the world time. If bNotifyStopFalling
//   was set and the pawn was falling, a change to another physics mode fires the StoppedFalling script event. The exe returns
//   the Super's / event's result in eax; setPhysics is void.
void AHuxleyPawn::setPhysics(BYTE NewPhysics, AActor* NewFloor, FVector NewFloorV)
{
	const BYTE OldPhysics = Physics;
	if (OldPhysics == PHYS_Falling)
	{
		StartedFallingTime = WorldInfo->TimeSeconds;		// WorldInfo +0xA0, TimeSeconds +0x2D8
	}
	const UBOOL bWasFalling = bNotifyStopFalling && OldPhysics == PHYS_Falling;
	Super::setPhysics(NewPhysics, NewFloor, NewFloorV);		// 0x10BC7A90
	if (bWasFalling && Physics != PHYS_Falling)
	{
		eventStoppedFalling();
	}
}

#endif

// 0x1122E950  vtable +508 (slot 127) = AActor::physFalling override (APawn::physFalling is the Super, 0x10BD4F90)
//   Moving: remember the world time in StartedFallingTime. Standing still in the air: after 5 s of that the pawn is nudged
//   (location +1,+1,+1) the frame the 5 s mark is crossed, and after 10 s the script event StuckFalling fires every frame.
void AHuxleyPawn::physFalling(FLOAT deltaTime, INT Iterations)
{
	APawn::physFalling(deltaTime, Iterations);		// 0x10BD4F90

	if (Velocity.X != 0.f || Velocity.Y != 0.f || Velocity.Z != 0.f)		// Velocity +0x104
	{
		StartedFallingTime = WorldInfo->TimeSeconds;		// +0x680
	}
	else
	{
		const DOUBLE StuckTime = WorldInfo->TimeSeconds - StartedFallingTime;
		if (StuckTime > 5.0)
		{
			if (StuckTime - deltaTime >= 5.0)
			{
				if (StuckTime > 10.0)
				{
					eventStuckFalling();
				}
			}
			else
			{
				FVector Nudged(Location.X + 1.f, Location.Y + 1.f, Location.Z + 1.f);
				GWorld->FarMoveActor(this, Nudged, 0, 0, 0);		// 0x10B7C410
			}
		}
	}
}

#if RECOMP_PENDING_DECLS

// 0x1122EA50  vtable +964 (slot 241) = APawn::physicsRotation(deltaTime, OldVelocity)
//   A Huxley version of the engine routine: turns Rotation towards DesiredRotation at the controller's rotation rate
//   (Controller->SetRotationRate, slot 226) with FixedTurn; a ladder climber takes the ladder's WallDir; crawlers align to the
//   floor (FindSlopeRotation) or level off; other pawns lean (roll up to MaxLeanRoll, +0x684) into the turn using the lateral
//   acceleration (Velocity - OldVelocity) / deltaTime. Finally Rotation is changed through MoveActor if any 16-bit angle differs.
//   EXE QUIRK: the lean branch clears the high word of the pawn's real Rotation.Roll and re-wraps it, before blending.
void AHuxleyPawn::physicsRotation(FLOAT deltaTime, FVector OldVelocity)
{
	if (!Controller
		|| (!bCrawler		// +0x1E4 bit 6
			&& Rotation.Pitch == DesiredRotation.Pitch && Rotation.Yaw == DesiredRotation.Yaw && Rotation.Roll == DesiredRotation.Roll
			&& MaxLeanRoll <= 0		// +0x684
			&& !IsHumanControlled()))		// PORT3240: retail 0x1122EAAC calls APawn::IsHumanControlled 0x10B698E0 (Controller->GetAPlayerController(), vtable +0x2C4)
	{
		return;
	}

	INT NewPitch = Rotation.Pitch;
	INT NewYaw = Rotation.Yaw;
	INT NewRoll = Rotation.Roll;

	const FRotator DeltaRot = Controller->SetRotationRate(deltaTime);		// vtable +904 (slot 226)

	if (Physics == PHYS_Ladder && OnLadder)		// OnLadder +0x320
	{
		NewPitch = OnLadder->WallDir.Pitch;		// ALadderVolume +0x240
		NewYaw = OnLadder->WallDir.Yaw;
		NewRoll = OnLadder->WallDir.Roll;
	}
	else
	{
		if (DesiredRotation.Yaw != NewYaw)		// DesiredRotation +0x180
		{
			NewYaw = FixedTurn(NewYaw, DesiredRotation.Yaw, DeltaRot.Yaw);
		}
		if (!bRollToDesired)		// +0x1E8 bit 8
		{
			if (Physics == PHYS_Walking || Physics == PHYS_Falling)
			{
				DesiredRotation.Pitch = 0;
			}
		}
		if (!bCrawler || Physics != PHYS_Walking)
		{
			if (DesiredRotation.Pitch != NewPitch)
			{
				NewPitch = FixedTurn(NewPitch, DesiredRotation.Pitch, DeltaRot.Pitch);
			}
		}
	}

	if (!bRollToDesired)
	{
		if (bCrawler)
		{
			if (Physics == PHYS_Walking)
			{
				const FRotator Slope = FindSlopeRotation(Floor, FRotator(NewPitch, NewYaw, NewRoll));		// vtable +520 (slot 130), Floor +0x29C
				NewPitch = Slope.Pitch;
				NewYaw = Slope.Yaw;
				NewRoll = Slope.Roll;
			}
			else
			{
				NewPitch = FixedTurn(NewPitch, 0, DeltaRot.Pitch);
				NewRoll = FixedTurn(NewRoll, 0, DeltaRot.Roll);
			}
		}
		else if (MaxLeanRoll <= 0)
		{
			NewRoll = 0;
		}
		else
		{
			// clamp the current roll (as a 16-bit angle) to +-MaxLeanRoll
			INT Roll = (WORD)NewRoll;
			NewRoll = Roll;
			if (Roll >= 0x8000)
			{
				if (Roll < 0x10000 - MaxLeanRoll)
				{
					Roll = 0x10000 - MaxLeanRoll;
					NewRoll = Roll;
				}
			}
			else if (Roll > MaxLeanRoll)
			{
				Roll = MaxLeanRoll;
				NewRoll = Roll;
			}

			if (Physics == PHYS_Walking && Velocity.SizeSquared() < 40000.f)		// 0x109F24E0 on Velocity
			{
				// slow: ease the roll back to level
				const FLOAT Alpha = Min<FLOAT>(1.f, deltaTime * 8.f);		// 0x10907960
				if (Roll >= 0x8000)
				{
					const FLOAT Eased = (FLOAT)((DOUBLE)(0x10000 - Roll) * Alpha + (DOUBLE)NewRoll);
					Roll = (INT)Eased;
				}
				else
				{
					const FLOAT Eased = (FLOAT)((1.0 - Alpha) * (DOUBLE)NewRoll);
					Roll = (INT)Eased;
				}
				NewRoll = Roll;
			}
			else
			{
				const FVector VelDelta(Velocity.X - OldVelocity.X, Velocity.Y - OldVelocity.Y, Velocity.Z - OldVelocity.Z);
				const FVector Accel = VelDelta / deltaTime;		// 0x10959170
				if (Accel.X * Accel.X + Accel.Y * Accel.Y + Accel.Z * Accel.Z <= 10000.f)
				{
					const FLOAT Alpha = Min<FLOAT>(1.f, deltaTime * 8.f);
					FLOAT Eased;
					if (Roll >= 0x8000)
					{
						Eased = (FLOAT)((DOUBLE)(0x10000 - Roll) * Alpha + (DOUBLE)NewRoll);
					}
					else
					{
						Eased = (FLOAT)((1.0 - Alpha) * (DOUBLE)NewRoll);
					}
					Roll = (INT)Eased;
					NewRoll = Roll;
				}
				else
				{
					// lean into the turn: local lateral acceleration (Y of the inverse yaw/pitch rotation applied to Accel)
					NewRoll = 0;
					const FMatrix Facing = FRotationMatrix(FRotator(NewPitch, NewYaw, 0));		// 0x10957170
					const FMatrix Inv = Facing.Inverse();										// 0x109F2EA0
					const FLOAT LocalY = Inv.M[0][1] * Accel.X + Inv.M[1][1] * Accel.Y + Inv.M[2][1] * Accel.Z + Inv.M[3][1] * 0.f;
					const DOUBLE Lean = (DOUBLE)(LocalY + LocalY) * (DOUBLE)MaxLeanRoll / AccelRate;		// AccelRate +0x270
					INT Target;
					if (LocalY <= 0.f)
					{
						const FLOAT Wrapped = (FLOAT)(Lean + 65536.0);
						const INT WrappedI = (INT)Wrapped;
						const INT Limit = 0x10000 - MaxLeanRoll;
						Target = (Limit >= WrappedI) ? Limit : WrappedI;
					}
					else
					{
						const FLOAT Leaned = (FLOAT)Lean;
						const INT LeanedI = (INT)Leaned;
						Target = (MaxLeanRoll <= LeanedI) ? MaxLeanRoll : LeanedI;
					}
					Rotation.Roll &= 0xFFFF;		// the exe zeroes the word at +0x102 of the pawn's real rotation
					NewRoll = Target;
					if (Target <= 0x8000)
					{
						if (Rotation.Roll > 0x8000)
						{
							Rotation.Roll = Rotation.Roll - 0x10000;
						}
					}
					else if (Rotation.Roll < 0x8000)
					{
						Rotation.Roll = Rotation.Roll + 0x10000;
					}
					const FLOAT BlendAlpha = Min<FLOAT>(1.f, deltaTime * 5.f);
					const FLOAT Blended = (FLOAT)((DOUBLE)BlendAlpha * (DOUBLE)NewRoll + (1.0 - (DOUBLE)BlendAlpha) * (DOUBLE)Rotation.Roll);
					Roll = (INT)Blended;
					NewRoll = Roll;
				}
			}
		}
	}
	else if (DesiredRotation.Roll != NewRoll)		// DesiredRotation.Roll +0x188
	{
		NewRoll = FixedTurn(NewRoll, DesiredRotation.Roll, DeltaRot.Roll);
	}

	if (NewPitch != (WORD)Rotation.Pitch || NewYaw != (WORD)Rotation.Yaw || NewRoll != (WORD)Rotation.Roll)
	{
		FCheckResult Hit(1.0f);
		FVector NoMove(0.f, 0.f, 0.f);
		FRotator NewRotation(NewPitch, NewYaw, NewRoll);
		GWorld->MoveActor(this, NoMove, NewRotation, 0, Hit);		// 0x10B79B80
	}
}

// 0x1122F040  vtable +976 (slot 244) = APawn::CalculateSlopeSlide(Adjusted, Hit), FVector returned through a hidden pointer
//   The slide vector (Adjusted minus its component along the hit normal, scaled by 1 - Time). With SlopeBoostFriction (+0x410)
//   set, and the surface's friction at least that large (or no physical material), an upward slide is capped at
//   (1 - Time) * Adjusted.Z so slopes cannot boost the pawn. Hit.Material (FCheckResult +0x28) is read as a UMaterialInterface
//   whose GetPhysicalMaterial is vtable +320; Hit.Normal +0x14, Hit.Time +0x20.
FVector AHuxleyPawn::CalculateSlopeSlide(const FVector& Adjusted, const FCheckResult& Hit)
{
	const FLOAT AdjY = Adjusted.Y;
	const FLOAT AdjX = Adjusted.X;
	const FLOAT AdjZ = Adjusted.Z;
	const FLOAT Dot = Hit.Normal.Z * AdjZ + Hit.Normal.X * AdjX + Hit.Normal.Y * AdjY;
	const FLOAT AlongX = Hit.Normal.X * Dot;
	const FLOAT AlongY = Hit.Normal.Y * Dot;
	const FLOAT AlongZ = Dot * Hit.Normal.Z;
	const FLOAT Scale = 1.f - Hit.Time;
	FVector Result((AdjX - AlongX) * Scale, (AdjY - AlongY) * Scale, Scale * (AdjZ - AlongZ));

	if (SlopeBoostFriction != 0.f
		&& (!Hit.Material || !Hit.Material->GetPhysicalMaterial() || SlopeBoostFriction <= (DOUBLE)Hit.Material->GetPhysicalMaterial()->Friction))
	{
		const FLOAT SlideZ = Result.Z;
		if (SlideZ > 0.f)
		{
			const FLOAT Limit = (1.f - Hit.Time) * Adjusted.Z;
			if (Limit >= (DOUBLE)SlideZ)
			{
				Result.Z = SlideZ;
				return Result;
			}
			Result.Z = Limit;
		}
	}
	return Result;
}

// 0x1122F1B0  vtable +1036 (slot 259, new virtual of AHuxleyPawn). NAME IS A GUESS.
//   For a (locally) controlled pawn with a controller it runs the UpdateEyeHeight script event; without a controller the eye
//   height drops to 0; for any other pawn (remote proxy) EyeHeight is simply BaseEyeHeight. Callers: vtable only.
// LUNARITE: guest camera stair-smoothing fix (v2) state - the pawn and its Location.Z at the end of the last UpdateEyeHeight. One pair
// for the process, as the live caves keep it (two dwords in the .data tail), not per pawn: only the locally controlled pawn gets here
// with a controller, and the 128-unit check rejects a different pawn reusing the address. (live patch: tools/patches/eyeheight_fix.py,
// G_PAWN 0x12483FF0 / G_Z 0x12483FF4)
static AHuxleyPawn* GHxLunariteEyePawn = NULL;
static FLOAT GHxLunariteEyeZ = 0.f;

void AHuxleyPawn::UpdateEyeHeightNative(FLOAT DeltaSeconds)
{
	if (IsLocallyControlled())		// 0x10B69910 (name as used by the other slices)
	{
		if (Controller)
		{
			if (Port3240_IsLunarite())
			{
				// LUNARITE: UpdateEyeHeight smooths the camera by subtracting (Location.Z - OldZ). A client-predicted pawn combines pending
				// moves (rewind + replay of two frames), so performPhysics left OldZ two frames back and the guest dipped deeper into
				// stairs than the host. Before the event: for the same pawn, unless it warped (|Location.Z - last Z| >= 128; a NaN
				// still passes, as the cave's fcomp/C0 test), OldZ = exactly the previous frame's end Z. After it: OldZ = Location.Z
				// and remember (pawn, Z). (live patch: tools/patches/eyeheight_fix.py v2, pre cave 0x1122F1E4 -> 0x11C9FF60, post cave
				// 0x1122F1F3 -> 0x11C9FF40)
				if (this == GHxLunariteEyePawn && !(Abs(Location.Z - GHxLunariteEyeZ) >= 128.f))
				{
					OldZ = GHxLunariteEyeZ;		// +0x2AC
				}
				eventUpdateEyeHeight(DeltaSeconds);		// 0x1122D900
				OldZ = Location.Z;					// +0x2AC = +0xF4
				GHxLunariteEyeZ = Location.Z;
				GHxLunariteEyePawn = this;
				return;
			}
			eventUpdateEyeHeight(DeltaSeconds);		// 0x1122D900
		}
		else
		{
			EyeHeight = 0.f;		// +0x298
		}
	}
	else
	{
		EyeHeight = BaseEyeHeight;		// +0x294
	}
}

// 0x1122F480  vtable +564 (slot 141) = AActor::physRigidBody override (ragdoll physics)
//   After the Super (0x10BE3E40): if the pawn is falling fast (Velocity.Z < -800) trace 100 units down from the LandedEffectBone
//   with trace flags 0x6296. If the hit is closer than 0.8 of the trace, the hit actor is one of two engine classes, the surface
//   is walkable (Normal.Z >= WalkableFloorZ) and the last landing was more than a second ago, fire RidgidBodyLanded at the bone
//   position lowered by 100 * Time and stamp Landedtime. The exe's hit struct is a default FCheckResult with Time = 1.0.
void AHuxleyPawn::physRigidBody(FLOAT DeltaTime)
{
	AActor::physRigidBody(DeltaTime);		// 0x10BE3E40
#if PORT3240_TESTHOOKS	// TEMP diag (ragdolls through floors): corpse trajectory, same fields as the retail harness trace
	{
		static INT DiagCount = 0;
		if ((DiagCount++ % 25) == 0 && ParseParam(appCmdLine(), TEXT("LANDDIAG")))
		{
			debugf(TEXT("PORT3240 RAGDOLL %s loc %s vel %s"), *GetName(), *Location.ToString(), *Velocity.ToString());
		}
	}
#endif

	const FLOAT Now = GWorld->GetTimeSeconds();		// 0x10AD2FD0
	FCheckResult Hit(1.0f);
	const FVector BoneLoc = Mesh->GetBoneLocation(LandedEffectBone, 0);		// 0x10B5E300; Mesh +0x358, LandedEffectBone +0x5FC

	if (Velocity.Z < -800.f)		// +0x10C
	{
		FVector End(BoneLoc.X + 0.f, BoneLoc.Y + 0.f, BoneLoc.Z - 100.f);
		FVector Extent(0.f, 0.f, 0.f);
		GWorld->SingleLineCheck(Hit, NULL, End, BoneLoc, 25238, Extent, NULL);		// 0x10B7BA00, flags 0x6296
	}

	AActor* HitActor = Hit.Actor;
	if (HitActor && Hit.Time < 0.8f)
	{
		if (HitActor->IsA(AStaticMeshActor::StaticClass()) || HitActor->IsA(AWorldInfo::StaticClass()))		// 0x109069F0
		{
			if (Hit.Normal.Z >= WalkableFloorZ && Now - Landedtime > 1.f)		// WalkableFloorZ +0x1CC, Landedtime +0x5F8
			{
				const FLOAT Zero = 0.f * Hit.Time;
				const FLOAT DropZ = Hit.Time * -100.f;
				FVector HitLocation(Zero + BoneLoc.X, Zero + BoneLoc.Y, DropZ + BoneLoc.Z);
#if PORT3240_TESTHOOKS	// TEMP diag (PvP PMaterial parity): what the ragdoll landed on
				if (!Hit.PhysMaterial && ParseParam(appCmdLine(), TEXT("LANDDIAG")))
				{
					debugf(TEXT("PORT3240 LANDDIAG %s comp %s item %d mat %s time %f"), *HitActor->GetName(),
						Hit.Component ? *Hit.Component->GetPathName() : TEXT("None"), Hit.Item,
						Hit.Material ? *Hit.Material->GetPathName() : TEXT("None"), Hit.Time);
					FCheckResult Above(1.0f);
					GWorld->SingleLineCheck(Above, NULL, FVector(BoneLoc.X, BoneLoc.Y, BoneLoc.Z - 100.f), FVector(BoneLoc.X, BoneLoc.Y, BoneLoc.Z + 200.f), 25238, FVector(0.f, 0.f, 0.f), NULL);
					debugf(TEXT("PORT3240 LANDDIAG bone %s pawn %s vel %s above-hit %s comp %s time %f loc %s"), *BoneLoc.ToString(), *Location.ToString(),
						*Velocity.ToString(), Above.Actor ? *Above.Actor->GetName() : TEXT("None"),
						Above.Component ? *Above.Component->GetPathName() : TEXT("None"), Above.Time, *Above.Location.ToString());
				}
#endif
				eventRidgidBodyLanded(HitActor, HitLocation, Hit.Normal, Hit.PhysMaterial);		// 0x1122DA00
				Landedtime = GWorld->GetTimeSeconds();
			}
		}
	}
}

#endif

// 0x1122F200  vtable +1008 (slot 252) = DrawCross (native), retn 0x14
//   Draws the four space diagonals of an axis-aligned cube of half-size fSize around vLoc through the world's line batcher
//   (same batcher and DrawLine as DrawArrow): (+,+,+)->(-,-,-), (+,-,+)->(-,+,-), (-,+,+)->(+,-,-), (-,-,+)->(+,+,-).
//   The FLinearColor is rebuilt from the FColor before each line (0x10A1E590).
void AHuxleyPawn::DrawCross(FVector vLoc, FLOAT fSize, FColor cCol)
{
	FPrimitiveDrawInterface* Batcher = static_cast<FPrimitiveDrawInterface*>(GWorld->LineBatcher);		// UWorld +0x160
	const FLOAT Lo = -fSize;

	FLinearColor LinearColor(cCol);
	Batcher->DrawLine(FVector(vLoc.X + fSize, vLoc.Y + fSize, vLoc.Z + fSize), FVector(vLoc.X - fSize, vLoc.Y - fSize, vLoc.Z - fSize), LinearColor, 1);

	LinearColor = FLinearColor(cCol);
	Batcher->DrawLine(FVector(vLoc.X + fSize, vLoc.Y - fSize, vLoc.Z + fSize), FVector(vLoc.X - fSize, vLoc.Y + fSize, vLoc.Z - fSize), LinearColor, 1);

	LinearColor = FLinearColor(cCol);
	Batcher->DrawLine(FVector(vLoc.X + Lo, vLoc.Y + fSize, vLoc.Z + fSize), FVector(vLoc.X + fSize, vLoc.Y - fSize, vLoc.Z - fSize), LinearColor, 1);

	LinearColor = FLinearColor(cCol);
	Batcher->DrawLine(FVector(vLoc.X + Lo, vLoc.Y + Lo, vLoc.Z + fSize), FVector(vLoc.X + fSize, vLoc.Y + fSize, vLoc.Z - fSize), LinearColor, 1);
}

// 0x1122F6F0  vtable +1020 (slot 255) = ProcessHitCylinder (native)
//   Re-aims the hit cylinder: length of the horizontal CollisionComponentHitOffset (+0x560) along the pawn's facing, added to the
//   root bone's offset from the pawn location; the resulting vector's length is then laid along the rotation of that vector with
//   the pawn's yaw removed. The result becomes CylinderComponentHit's Translation (UPrimitiveComponent +0x190) and, for a
//   PHYS_Interpolating pawn (Physics == 7), the main CylinderComponent's too.
void AHuxleyPawn::ProcessHitCylinder()
{
	const FLOAT HorizDist = appSqrt(CollisionComponentHitOffset.Y * CollisionComponentHitOffset.Y + CollisionComponentHitOffset.X * CollisionComponentHitOffset.X);
	const FVector Forward = Rotation.Vector();		// 0x10A1D7C0
	FVector Along(Forward.X * HorizDist, Forward.Y * HorizDist, HorizDist * Forward.Z);

	const FVector RootLoc = Mesh->GetBoneLocation(FName(TEXT("root")), 0);		// 0x10B5E300 (FName ctor 1,1 = default find-or-add)
	FVector RootToPawn(RootLoc.X - Location.X, RootLoc.Y - Location.Y, RootLoc.Z - Location.Z);
	FVector Sum(RootToPawn.X + Along.X, RootToPawn.Y + Along.Y, RootToPawn.Z + Along.Z);

	const FLOAT SumLen = appSqrt(Sum.Y * Sum.Y + Sum.X * Sum.X + Sum.Z * Sum.Z);
	FRotator SumRot = Sum.Rotation();		// 0x10A19BE0
	SumRot.Yaw -= Rotation.Yaw;
	const FVector Dir = SumRot.Vector();		// 0x10A1D7C0
	FVector Offset(Dir.X * SumLen, Dir.Y * SumLen, SumLen * Dir.Z);

	CylinderComponentHit->Translation = Offset;		// +0x55C, UPrimitiveComponent +0x190
	if (Physics == PHYS_Interpolating)
	{
		CylinderComponent->Translation = Offset;		// +0x35C
	}
}

// 0x1122F8E0  vtable +1032 (slot 258) = CompulsionTacticalMove (native)
//   Teleport-steps the pawn Distance units (in 100-unit steps of a 0.01 s physics tick) forward or backward along its facing:
//   Velocity and Acceleration are set to 10000 along (or against) the facing, GroundSpeed to 10000, physFalling (vtable +508) or
//   physWalking (+512) is run once per 100 units with deltaTime 0.01, then Velocity, Acceleration and GroundSpeed are restored.
void AHuxleyPawn::CompulsionTacticalMove(FLOAT Distance, UBOOL bForward, UBOOL bInAir)
{
	const FLOAT SavedVelX = Velocity.X;
	const FLOAT SavedVelY = Velocity.Y;
	const FLOAT SavedVelZ = Velocity.Z;
	const FLOAT SavedAccX = Acceleration.X;
	const FLOAT SavedAccY = Acceleration.Y;
	const FLOAT SavedAccZ = Acceleration.Z;
	const FLOAT SavedGroundSpeed = GroundSpeed;		// +0x260

	FVector Dir = Rotation.Vector();		// 0x10A1D7C0
	if (bForward)
	{
		Velocity.X = Dir.X * 10000.f;
		Velocity.Y = Dir.Y * 10000.f;
		Velocity.Z = 10000.f * Dir.Z;
		Dir = Rotation.Vector();
		Acceleration.X = Dir.X * 10000.f;
		Acceleration.Y = Dir.Y * 10000.f;
		Acceleration.Z = 10000.f * Dir.Z;
	}
	else
	{
		FVector Back(-Dir.X, -Dir.Y, -Dir.Z);
		Velocity.X = Back.X * 10000.f;
		Velocity.Y = Back.Y * 10000.f;
		Velocity.Z = 10000.f * Back.Z;
		Dir = Rotation.Vector();
		Back = FVector(-Dir.X, -Dir.Y, -Dir.Z);
		Acceleration.X = Back.X * 10000.f;
		Acceleration.Y = Back.Y * 10000.f;
		Acceleration.Z = 10000.f * Back.Z;
	}
	GroundSpeed = 10000.f;

	FLOAT Remaining = Distance;
	while (Remaining > 0.f)
	{
		Remaining = Remaining - 100.f;
		if (bInAir)
		{
			physFalling(0.01f, 0);		// vtable +508
		}
		else
		{
			physWalking(0.01f, 0);		// vtable +512
		}
	}

	Velocity.X = SavedVelX;
	Velocity.Y = SavedVelY;
	Velocity.Z = SavedVelZ;
	Acceleration.X = SavedAccX;
	Acceleration.Y = SavedAccY;
	Acceleration.Z = SavedAccZ;
	GroundSpeed = SavedGroundSpeed;
}

// 0x1122FB60  vtable +1024 (slot 256) = FixLocation (native): lower the pawn one unit with a no-collision move (FarMoveActor)
void AHuxleyPawn::FixLocation()
{
	FVector Lowered(Location.X, Location.Y, Location.Z - 1.f);
	GWorld->FarMoveActor(this, Lowered, 0, 0, 0);		// 0x10B7C410
}

/*-----------------------------------------------------------------------------
	AHuxleyCharacter (huxleycharacter.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x1122FBB0  non-virtual (called from AHuxleyCharacter::physWalking 0x112322B0 while walking with bSlideDown). NAME IS A GUESS.
//   Moves the pawn horizontally along vSlideDown (+0x6DC; the Z of the move is 0) by deltaTime * CollisionRadius * 5 per call
//   (direction normalised with 0x10A196F0), keeping its rotation. The exe's hit struct is a default FCheckResult (Time 0).
void AHuxleyCharacter::SlideDownMove(FLOAT DeltaSeconds)
{
	FCheckResult Hit;
	FVector Dir(vSlideDown.X, vSlideDown.Y, 0.f);
	Dir.Normalize(1.e-8f);		// 0x10A196F0, in place on the local copy

	FVector Step(Dir.X * DeltaSeconds, Dir.Y * DeltaSeconds, DeltaSeconds * 0.f);
	const FVector Extent = GetCylinderExtent();		// 0x10B16BB0
	const FLOAT Radius = Extent.X;
	Step.X = Step.X * Radius;
	Step.Y = Step.Y * Radius;
	Step.Z = Radius * Step.Z;
	Step.X = Step.X * 5.f;
	Step.Y = Step.Y * 5.f;
	Step.Z = 5.f * Step.Z;
	GWorld->MoveActor(this, Step, Rotation, 0, Hit);		// 0x10B79B80
}

#endif

// 0x1122FD10  non-virtual (name from HuxleyMisc_03.decls: run when the script event CanSlideDownLedges is TRUE; DeltaSeconds unused)
//   Clears bSlideDown (+0x688 bit 8), then probes the ground under five points of the pawn's footprint (centre and four corners at
//   0.66 radius on its X/Y axes) with downward traces (flags 0x2609F, extent 0.33 radius x 0.33 radius x height). Each probe's
//   Time says how far the ground is: with all five farther than 0.1 of the probe the pawn is simply off the ground and goes to
//   PHYS_Falling (setPhysics vtable +484 with its Base and floor (0,0,1)); otherwise, if any probe is above 0.1, the corners that
//   see ground at a different distance than the centre pull a slide direction (averaged pairwise, each step halved), which is
//   normalised, stored in vSlideDown (+0x6DC) and sets bSlideDown.
void AHuxleyCharacter::UpdateSlideDown(FLOAT DeltaSeconds)
{
	bSlideDown = FALSE;

	const FVector CylExtent = GetCylinderExtent();		// 0x10B16BB0
	const FVector TraceExtent(CylExtent.X * 0.33f, 0.33f * CylExtent.Y, CylExtent.Z);

	const FRotationMatrix RotMat(Rotation);		// 0x10957170
	const FLOAT Radius = CylExtent.X;
	const FVector Center(Location.X, Location.Y, Location.Z);

	// Y axis and X axis of the facing, scaled by radius * 0.66
	const FLOAT YaX = (RotMat.M[1][0] * Radius) * 0.66f;
	const FLOAT YaY = (RotMat.M[1][1] * Radius) * 0.66f;
	const FLOAT YaZ = (RotMat.M[1][2] * Radius) * 0.66f;
	const FLOAT XaX = (RotMat.M[0][0] * Radius) * 0.66f;
	const FLOAT XaY = (RotMat.M[0][1] * Radius) * 0.66f;
	const FLOAT XaZ = (Radius * RotMat.M[0][2]) * 0.66f;

	FVector Probe[5];
	Probe[0] = Center;
	Probe[1] = FVector((XaX + YaX) + Center.X, (XaY + YaY) + Center.Y, (XaZ + YaZ) + Center.Z);
	Probe[2] = FVector((XaX * -1.f + YaX) + Center.X, (XaY * -1.f + YaY) + Center.Y, (XaZ * -1.f + YaZ) + Center.Z);
	Probe[3] = FVector((XaX + YaX * -1.f) + Center.X, (XaY + YaY * -1.f) + Center.Y, (XaZ + YaZ * -1.f) + Center.Z);
	Probe[4] = FVector((XaX * -1.f + YaX * -1.f) + Center.X, (XaY * -1.f + YaY * -1.f) + Center.Y, (XaZ * -1.f + YaZ * -1.f) + Center.Z);

	FCheckResult Hit[5];		// the exe's loop zeroes each one (Time 0, Item and LevelIndex -1) without setting Next
	for (INT i = 0; i < 5; i++)
	{
		const FVector Start = Probe[i];
		FVector End = Start;
		End.Z = Start.Z - 5.f * (MaxStepHeight + 1.5f * CylinderComponent->CollisionRadius);		// MaxStepHeight +0x1C4, cylinder +0x1CC
		GWorld->SingleLineCheck(Hit[i], NULL, End, Start, 155807, TraceExtent, NULL);		// 0x10B7BA00, flags 0x2609F
		Probe[i].X = End.X;
		Probe[i].Y = End.Y;
		Probe[i].Z = (FLOAT)(Start.Z - (CylinderComponent->CollisionRadius * 1.5f + MaxStepHeight) * 5.f * Hit[i].Time);
	}

	UBOOL bAnyGap = FALSE;
	INT GapCount = 0;
	const FLOAT CenterTime = Hit[0].Time;
	for (INT i = 0; i < 5; i++)
	{
		if (Hit[i].Time > 0.1f)
		{
			bAnyGap = TRUE;
			GapCount++;
		}
	}

	if (GapCount == 5)
	{
		setPhysics(PHYS_Falling, Base, FVector(0.f, 0.f, 1.f));		// vtable +484 (slot 121)
	}
	else
	{
		FVector Slide(0.f, 0.f, 0.f);
		if (bAnyGap)
		{
			for (INT i = 1; i < 5; i++)
			{
				if (CenterTime != Hit[i].Time)
				{
					FVector Pull;
					if (Hit[i].Time <= CenterTime)
					{
						Pull = FVector(Probe[0].X - Probe[i].X, Probe[0].Y - Probe[i].Y, Probe[0].Z - Probe[i].Z);
					}
					else
					{
						Pull = FVector(Probe[i].X - Probe[0].X, Probe[i].Y - Probe[0].Y, Probe[i].Z - Probe[0].Z);
					}
					Slide = FVector((Pull.X + Slide.X) * 0.5f, (Pull.Y + Slide.Y) * 0.5f, (Pull.Z + Slide.Z) * 0.5f);
				}
			}
			Slide.Normalize(1.e-8f);		// 0x10A196F0 (assumed to be Slide; the exe reads it straight back)
			bSlideDown = TRUE;
			vSlideDown = Slide;		// +0x6DC
		}
	}
}


