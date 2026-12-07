// HuxleyGap_13.cpp - unattributed functions idx 1135-1229 of decomp/huxleygap.tags.tsv (0x1120C630 .. 0x11222A60).
// About two thirds of the slice is compiler-generated IMPLEMENT_CLASS pieces for the vehicle/bot classes (listed in
// HuxleyGap_13.NOTES.md, not written). The real code is the vehicle skeletal controls (fighter wings/tail, SQC nozzle,
// multi-bone turret, damage controls), one vehicle-sim speed function, and a handful of AHuxleyBot / AHuxleyPawn /
// AHuxleyScout virtual overrides.
// Definitions that need a declaration the generated headers do not have yet sit inside #if RECOMP_PENDING_DECLS
// (the lines are in HuxleyGap_13.decls).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

// 0x10BC7AE0 (__stdcall) = the engine's FixedTurn (not in the 490 headers); same declaration as HuxleyVehicle_06.types.h.
extern INT FixedTurn(INT Current, INT Desired, INT DeltaRate);		// 0x10BC7AE0

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_TurretMultiBone (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

// 0x112218A0  slot 69 (+276)  (USkelControlBase::TickSkelControl override)
// Runs the constrained-turret tick (0x11220640), then, when pitch is constrained, expresses the turret's pitch as a fraction of
// the pitch limit (MinAngle for a downward pitch, MaxAngle for an upward one) in ConstraintPct. EXE QUIRK: a pitch above half
// a turn is wrapped with 65535.0, not 65536.
void UHuxleySkelControl_TurretMultiBone::TickSkelControl(FLOAT DeltaSeconds, USkeletalMeshComponent* SkelComp)
{
	UHuxleySkelControl_TurretConstrained::TickSkelControl(DeltaSeconds, SkelComp);		// 0x11220640

	if (bConstrainPitch)		// +0xCC bit 0
	{
		FLOAT Pitch = (FLOAT)(WORD)ConstrainedBoneRotation.Pitch;		// +0x10C
		if (Pitch > 32767.0)
		{
			Pitch = (FLOAT)(Pitch - 65535.0);
		}
		if (Pitch <= 0.0)
		{
			ConstraintPct = (FLOAT)(Pitch / ((DOUBLE)MinAngle.PitchConstraint * 182.0444) * -1.0);		// MinAngle +0xDC, ConstraintPct +0x154
		}
		else
		{
			ConstraintPct = (FLOAT)(Pitch / ((DOUBLE)MaxAngle.PitchConstraint * 182.0444));				// MaxAngle +0xD0
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_SQCNozzle (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

// 0x11221940  slot 69 (+276)  (USkelControlBase::TickSkelControl override)
// While the owner vehicle is driven, the nozzle pitch turns towards the forward / backward cruise pitch when the vehicle's
// vertical speed exceeds CruiseVelocity (otherwise towards 0), at PitchRate per second. Then the base tick (0x10B51360).
// The exe reads the SkelComp owner without a NULL check on SkelComp.
void UHuxleySkelControl_SQCNozzle::TickSkelControl(FLOAT DeltaSeconds, USkeletalMeshComponent* SkelComp)
{
	AHuxleyVehicle* Vehicle = Cast<AHuxleyVehicle>(SkelComp->GetOwner());		// 0x1115FF20; Owner = SkelComp +0x54
	if (Vehicle && Vehicle->bDriving)											// AVehicle +0x3B8 bit 0
	{
		const FLOAT VelZ = Vehicle->Velocity.Z;									// +0x10C
		INT Target = 0;
		const FLOAT AbsVelZ = (FLOAT)fabs((DOUBLE)VelZ);
		if (AbsVelZ > (DOUBLE)CruiseVelocity)									// +0xE4
		{
			if (VelZ <= 0.0)
			{
				Target = BackwardCruisePitch;									// +0xE0
			}
			else
			{
				Target = ForwardCruisePitch;									// +0xDC
			}
		}
		BoneRotation.Pitch = FixedTurn(BoneRotation.Pitch, Target, (INT)((DOUBLE)PitchRate * DeltaSeconds));		// BoneRotation +0xB8, PitchRate +0xE8
	}
	USkelControlSingleBone::TickSkelControl(DeltaSeconds, SkelComp);			// 0x10B51360
}

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_FighterWing (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

// 0x112219F0  slot 69 (+276)  (USkelControlBase::TickSkelControl override)
// While the owner vehicle is driven: with no steering input the wing pitch follows the vehicle's speed along its facing
// (forward / backward cruise pitch beyond CruiseVelocity, else 0); with steering it banks to MaxBankPitch (steering > 0) or
// MinBankPitch (steering < 0). Turned at PitchRate per second. Then the base tick (0x10B51360).
void UHuxleySkelControl_FighterWing::TickSkelControl(FLOAT DeltaSeconds, USkeletalMeshComponent* SkelComp)
{
	AHuxleyVehicle* Vehicle = Cast<AHuxleyVehicle>(SkelComp->GetOwner());		// 0x1115FF20
	if (Vehicle && Vehicle->bDriving)
	{
		const FVector Forward = Vehicle->Rotation.Vector();						// Rotation +0xF8, 0x10A1D7C0
		const FLOAT SpeedAlongFacing = Vehicle->Velocity.Y * Forward.Y + Vehicle->Velocity.X * Forward.X + Vehicle->Velocity.Z * Forward.Z;
		const FLOAT Steering = Vehicle->Steering;								// AVehicle +0x3D8
		INT Target = 0;
		if (Steering == 0.0)
		{
			const FLOAT AbsSpeed = (FLOAT)fabs((DOUBLE)SpeedAlongFacing);
			if (AbsSpeed > (DOUBLE)CruiseVelocity)								// +0xE4
			{
				if (SpeedAlongFacing <= 0.0)
				{
					Target = BackwardCruisePitch;								// +0xE0
				}
				else
				{
					Target = ForwardCruisePitch;								// +0xDC
				}
			}
		}
		else if (Steering >= 0.0)
		{
			Target = MaxBankPitch;												// +0xD4
		}
		else
		{
			Target = MinBankPitch;												// +0xD0
		}
		BoneRotation.Pitch = FixedTurn(BoneRotation.Pitch, Target, (INT)((DOUBLE)PitchRate * DeltaSeconds));		// PitchRate +0xE8
	}
	USkelControlSingleBone::TickSkelControl(DeltaSeconds, SkelComp);			// 0x10B51360
}

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_FighterTail (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

// 0x11221AF0  slot 69 (+276)  (USkelControlBase::TickSkelControl override)
// Base tick first. Then, for a driven vehicle, the tail yaw lags behind the vehicle's yaw change: the signed yaw delta since the
// last tick (outside Deadzone, clamped to 400 units) picks a target of +-YawConstraint degrees, scaled by delta/400, and the
// actual tail yaw is slewed towards it at YawConstraint degrees per second. EXE QUIRK: bInitialized resets LastVehicleYaw and
// TailYaw on EVERY tick while it is set, and nothing in this function ever sets it (the flag name looks inverted).
void UHuxleySkelControl_FighterTail::TickSkelControl(FLOAT DeltaSeconds, USkeletalMeshComponent* SkelComp)
{
	USkelControlSingleBone::TickSkelControl(DeltaSeconds, SkelComp);			// 0x10B51360

	if (SkelComp)
	{
		AHuxleyVehicle* Vehicle = Cast<AHuxleyVehicle>(SkelComp->GetOwner());	// 0x1115FF20
		if (Vehicle)
		{
			if (bInitialized)													// +0xE0 bit 0
			{
				LastVehicleYaw = Vehicle->Rotation.Yaw;							// +0xD4, vehicle +0xFC
				TailYaw = 0;													// +0xD8
			}
			if (Vehicle->bDriving)
			{
				const INT VehicleYaw = Vehicle->Rotation.Yaw;
				INT YawDelta = (WORD)(VehicleYaw - LastVehicleYaw);
				if ((UINT)YawDelta > 0x7FFF)
				{
					YawDelta -= 0x10000;
				}
				const INT AbsDelta = YawDelta < 0 ? -YawDelta : YawDelta;
				if (AbsDelta <= Deadzone)										// +0xD0
				{
					DesiredTailYaw = 0;											// +0xDC
				}
				else
				{
					INT Clamped = 0;
					if (AbsDelta >= 0)
					{
						Clamped = AbsDelta;
						if (AbsDelta >= 400)
						{
							Clamped = 400;
						}
					}
					const FLOAT Fraction = (FLOAT)((DOUBLE)Clamped / 400.0);
					DesiredTailYaw = (2 * (YawDelta > 0) - 1) * (INT)(Fraction * ((DOUBLE)YawConstraint * 182.0444));		// YawConstraint +0xCC
				}
				LastVehicleYaw = VehicleYaw;
				if (DesiredTailYaw < TailYaw)
				{
					const FLOAT Step = (FLOAT)(182.0444 * (DOUBLE)YawConstraint * DeltaSeconds);
					TailYaw -= (INT)Step;
					if (TailYaw < DesiredTailYaw)
					{
						TailYaw = DesiredTailYaw;
					}
				}
				else if (DesiredTailYaw > TailYaw)
				{
					const FLOAT Step = (FLOAT)(182.0444 * (DOUBLE)YawConstraint * DeltaSeconds);
					TailYaw += (INT)Step;
					if (TailYaw > DesiredTailYaw)
					{
						TailYaw = DesiredTailYaw;
					}
				}
				BoneRotation.Yaw = (WORD)TailYaw;								// BoneRotation +0xB8 -> Yaw +0xBC
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_Damage / UHuxleySkelControl_DamageSpring (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

// 0x11221C90  slot 80 (+320, new)  also inherited by UHuxleySkelControl_DamageHinge (same address)
// Called from UHuxleySkelControl_Damage's tick (0x1120AC60: `bInitialized = vtable[+320](SkelComp)`). Returns TRUE once the
// owner vehicle is known; looks it up from the SkelComp's owner when bInitialized is not yet set.
UBOOL UHuxleySkelControl_Damage::FindOwnerVehicle(USkeletalMeshComponent* SkelComp)
{
	if (!bInitialized)															// +0xCC bit 0
	{
		if (SkelComp)
		{
			AActor* Owner = SkelComp->GetOwner();								// SkelComp +0x54
			if (Owner)
			{
				OwnerVehicle = Cast<AHuxleyVehicle>(Owner);						// +0xD0, 0x1115FF20
			}
		}
		return OwnerVehicle != NULL;
	}
	return TRUE;
}

// 0x11221CD0  slot 80 (+320)  (UHuxleySkelControl_DamageSpring override)
// Same owner lookup as the base (it does NOT set bInitialized here), and once the owner is known it jitters AVModifier
// by -10%..+10% with the CRT rand(): AVModifier += 0.2*AVModifier*r - 0.1*AVModifier, r = rand()/32767.
// (the 3240 make header spells the override FindOwnerVehicle like the base class: same vtable slot 80)
UBOOL UHuxleySkelControl_DamageSpring::FindOwnerVehicle(USkeletalMeshComponent* SkelComp)
{
	UBOOL bResult;
	if (bInitialized)															// +0xCC bit 0
	{
		bResult = TRUE;
	}
	else
	{
		if (SkelComp)
		{
			AActor* Owner = SkelComp->GetOwner();
			if (Owner)
			{
				OwnerVehicle = Cast<AHuxleyVehicle>(Owner);						// +0xD0
			}
		}
		bResult = OwnerVehicle != NULL;
		if (!OwnerVehicle)
		{
			return bResult;
		}
	}
	const FLOAT Random = (FLOAT)((DOUBLE)appRand() / 32767.0);
	AVModifier = (FLOAT)(AVModifier + 0.2 * AVModifier * Random - AVModifier * 0.1);		// +0x17C
	return bResult;
}

/*-----------------------------------------------------------------------------
	UHuxleyVehicleSimHover (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

// 0x1120D680  slot 88 (+352)  USVehicleSimBase::GetEngineOutput override: speed as a fraction of MaxSpeed, scaled to 5000
// (identical to UHuxleyVehicleSimChopper's 0x1120DEC0; the exe keeps a separate copy per class). `this` is not used.
FLOAT UHuxleyVehicleSimHover::GetEngineOutput(ASVehicle* Vehicle)
{
	const FLOAT SpeedSq = Vehicle->Velocity.Y * Vehicle->Velocity.Y + Vehicle->Velocity.X * Vehicle->Velocity.X + Vehicle->Velocity.Z * Vehicle->Velocity.Z;
	const FLOAT Speed = (FLOAT)sqrt((DOUBLE)SpeedSq);
	return (FLOAT)(Speed / Vehicle->MaxSpeed * 5000.0);		// MaxSpeed +0x470
}

/*-----------------------------------------------------------------------------
	AHuxleyBot (ahuxleybot.cpp)
-----------------------------------------------------------------------------*/

// 0x11222150  slot 238 (+952)  NEW virtual of AHuxleyBot (name is a guess; retail's AController::LineOfSightTo slot is NOT overridden, this
//   was declared as an override of it until the 2026-11-24 vtable diff) (3 args, retn 0Ch). Caches the visibility of the current
// enemy for one world tick: the engine test (0x10BDA9C0) runs for Enemy only when the cached time or the cached enemy differs.
DWORD AHuxleyBot::LineOfSightToCached(const AActor* Other, INT bUseLOSFlag, const FVector* chkLocation)
{
	if (!Other)
	{
		return 0;
	}
	if (Other == Enemy)															// AController::Enemy +0x2A0
	{
		if (EnemyVisibilityTime != WorldInfo->TimeSeconds || VisibleEnemy != Enemy)		// +0x450, +0x454; WorldInfo +0xA0, TimeSeconds +0x2D8
		{
			VisibleEnemy = Enemy;
			EnemyVisibilityTime = WorldInfo->TimeSeconds;
			bEnemyIsVisible = AController::LineOfSightTo(Enemy, 0, NULL) & 1;	// +0x364 bit 4; 0x10BDA9C0
		}
		return bEnemyIsVisible;
	}
	return AController::LineOfSightTo(Other, bUseLOSFlag, chkLocation);			// 0x10BDA9C0
}

// 0x112221F0  slot 222 (+888)  AController::UpdateEnemyInfo override (slot 221 = GetViewTarget, called through vtable +884).
// The argument is unused. Stamps when and where the enemy was last seen and from where.
void AHuxleyBot::UpdateEnemyInfo(APawn* AcquiredEnemy)
{
	LastSeenTime = GWorld->GetTimeSeconds();									// +0x358, 0x10AD2FD0
	LastSeeingPos = GetViewTarget()->Location;									// +0x34C, vtable +884, Location +0xEC
	LastSeenPos = Enemy->Location;												// +0x340 (Enemy +0x2A0, no NULL check)
	bEnemyInfoValid = TRUE;														// +0x360 bit 1
}

// 0x112222C0  slot 214 (+856)  AController::MarkEndPoints override. When this bot's squad is routing to the goal (or this bot is
// the squad's pending route maker) the end anchor is marked as an end point. NOTE: the exe returns EndAnchor in eax on that path
// and tail-calls the base (returning its result) on the other; the 490 header declares MarkEndPoints as void.
void AHuxleyBot::MarkEndPoints(ANavigationPoint* EndAnchor, AActor* Goal, const FVector& GoalLocation)
{
	if (!Squad || (Goal != SquadRouteGoal && Squad->PendingSquadRouteMaker != this))		// Squad +0x410, SquadRouteGoal +0x418, Squad +0x27C
	{
		AAIController::MarkEndPoints(EndAnchor, Goal, GoalLocation);			// 0x10C06110
		return;
	}
	EndAnchor->bEndPoint = TRUE;												// ANavigationPoint +0x1C4 bit 0
}

/*-----------------------------------------------------------------------------
	AHuxleyPawn / AHuxleyScout (huxleypawn.cpp, huxleypathing.cpp)
-----------------------------------------------------------------------------*/

// 0x11222290  slot 227 (+908)  APawn::SetHighJumpFlag override (inherited by every AHuxleyPawn subclass).
// Read-and-clear of bRequiresDoubleJump (+0x3B4 bit 20, mask 0x100000).
UBOOL AHuxleyPawn::SetHighJumpFlag()
{
	if (!bRequiresDoubleJump)
	{
		return FALSE;
	}
	bRequiresDoubleJump = FALSE;
	return TRUE;
}

// 0x11222270  slot 227 (+908)  AHuxleyScout (inherited by AHuxleyMultiScout): same read-and-clear on its own flag word
// (bRequiresDoubleJump = +0x3DC bit 0).
UBOOL AHuxleyScout::SetHighJumpFlag()
{
	if (!bRequiresDoubleJump)
	{
		return FALSE;
	}
	bRequiresDoubleJump = FALSE;
	return TRUE;
}

/*-----------------------------------------------------------------------------
	UHuxleyBotDecisionComponent (huxleybotdecisioncomponent.cpp, guess)
-----------------------------------------------------------------------------*/

// 0x11222300  slot 75 (+300)  UActorComponent::Tick override: only calls the base (0x10BC1330; check(bAttached) at
// ".\Src\UnActorComponent.cpp" line 506).
void UHuxleyBotDecisionComponent::Tick(FLOAT DeltaTime)
{
	UActorComponent::Tick(DeltaTime);
}

#endif // RECOMP_PENDING_DECLS
