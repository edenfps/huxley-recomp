// HuxleyVehicle_06.cpp - huxleyvehicle.cpp reconstruction, slice 06 (functions idx 247-289 of huxleyvehicle.tags.tsv,
// 0x1121E5E0 - 0x11220B70+0x562, huxleyvehicle.c lines 11555-13967). See HuxleyVehicle_06.NOTES.md for the 43-function table.
//
// 43 functions: 5 are real source and are below (UHuxleyVehicleSimTank::UpdateVehicle, AHuxleyVehicle::UpdateDamageMaterial,
// UHuxleySkelControl_TurretConstrained::TickSkelControl, UHuxleyMultiVehicleSim_Car::UpdateVehicle and, as file-local code,
// nothing else); the other 38 are generated (inline constructors, IMPLEMENT_CLASS pieces, one Cast/GetArchetype template)
// and are only listed in the NOTES.
//
// Float math: operation order follows the exe. The exe runs these on the x87 stack (extended precision between stores), so a
// result can differ from the SSE/float evaluation here in the last bit; every FLOAT store below is a point where the exe
// also rounds to a float (fstp dword).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyVehicle_06.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	File-local helpers (copies of exe-inlined code)
-----------------------------------------------------------------------------*/

// Clamp(X, -1, 1) as the exe compiles it: -1.0 if -1.0 > X, X if 1.0 > X, else 1.0 (NaN falls through to 1.0).
static FORCEINLINE FLOAT HxClampUnit(FLOAT X)
{
	if (-1.f > X)
	{
		return -1.f;
	}
	if (1.f > X)
	{
		return X;
	}
	return 1.f;
}

// 0x11210090 (huxleyvehicle.cpp heading helper, __cdecl, FVector by value, Z unused). The same routine is a file-local
// function in HuxleyVehicle_02.cpp; copied here because it is static there.
static FLOAT HxGetHeadingAngleV06(FVector Dir)
{
	const FLOAT SquareSum = Dir.Y * Dir.Y + Dir.X * Dir.X + 0.f * 0.f;
	FLOAT NormX, NormY;
	if (SquareSum == 1.f)
	{
		NormX = Dir.X;
		NormY = Dir.Y;
	}
	else if (SquareSum >= 1.e-8f)
	{
		const FLOAT Root = appSqrt(SquareSum);
		const FLOAT Inv = 1.f / Root;
		const FLOAT Scale = (3.f - ((Inv * SquareSum) * Inv)) * (Inv * 0.5f);
		NormX = Dir.X * Scale;
		NormY = Dir.Y * Scale;
	}
	else
	{
		NormX = 0.f;
		NormY = 0.f;
	}

	FLOAT ClampedX;
	if (NormX < -1.f)
	{
		ClampedX = -1.f;
	}
	else if (NormX >= 1.f)
	{
		ClampedX = 1.f;
	}
	else
	{
		ClampedX = NormX;
	}

	const FLOAT Angle = (FLOAT)acos(ClampedX);
	if (NormY < 0.f)
	{
		return Angle * -1.f;
	}
	return Angle;
}

// FMatrix::InverseTransformNormal as the exe inlines it in the turret code (sum grouping as Hex-Rays shows it).
static FORCEINLINE FVector HxInverseTransformNormalV06(const FMatrix& M, const FVector& V)
{
	return FVector(
		V.Z * M.M[0][2] + V.X * M.M[0][0] + V.Y * M.M[0][1],
		M.M[1][2] * V.Z + M.M[1][1] * V.Y + M.M[1][0] * V.X,
		M.M[2][0] * V.X + M.M[2][1] * V.Y + M.M[2][2] * V.Z);
}

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleyVehicleSimTank
-----------------------------------------------------------------------------*/

// 0x1121FE10  slot 85 +340  (USVehicleSimBase::UpdateVehicle override; the class has no other vtable method of its own besides slot 88)
// Sets the track torques from throttle/steering, integrates the two track velocities and hands them to ApplyWheels.
void UHuxleyVehicleSimTank::UpdateVehicle(ASVehicle* Vehicle, FLOAT DeltaTime)
{
	AHuxleyVehicle* HuxleyVehicle = Cast<AHuxleyVehicle>(Vehicle);		// 0x1115FF20 (never tested for NULL in the exe)
	const FRotationMatrix VehicleAxes(Vehicle->Rotation);				// 0x10957170; only M[0][2] (forward Z) and M[2][2] (up Z) are read

	// engine torque from throttle (full range when turning in place)
	const FLOAT Gas = Vehicle->OutputGas;
	const FLOAT AbsGas = (FLOAT)fabs(Gas);
	FLOAT Torque;
	if (bTurnInPlaceOnSteer || Vehicle->OutputRise > 0.f)
	{
		const FLOAT SteerPart = Vehicle->OutputSteering * TurnInPlaceThrottle;
		const FLOAT Throttle = HxClampUnit((FLOAT)fabs(SteerPart) + AbsGas);
		Torque = MaxEngineTorque * Throttle;
	}
	else
	{
		Torque = MaxEngineTorque * HxClampUnit(AbsGas);
	}

	// no engine torque while the vehicle sits on a slope steeper than WalkableFloorZ and the throttle pushes it uphill
	if (Vehicle->WalkableFloorZ > VehicleAxes.M[2][2] && ((Gas > 0.f) == (VehicleAxes.M[0][2] > 0.f)))
	{
		Torque = 0.f;
	}

	// split between the tracks
	const FLOAT Steering = Vehicle->OutputSteering;
	if (Steering == 0.f)
	{
		const FLOAT Half = Torque * 0.5f;
		LeftTrackTorque = Half;
		RightTrackTorque = Half;
	}
	else
	{
		FLOAT InsideShare;
		if (AbsGas > 0.f)
		{
			InsideShare = (FLOAT)((DOUBLE)(FLOAT)fabs(Steering) * ((DOUBLE)InsideTrackTorqueFactor - 0.5) + 0.5);
		}
		else
		{
			InsideShare = -0.5f;		// 0x11D1978C
		}
		const FLOAT InsideTorque = InsideShare * Torque;
		const FLOAT OutsideTorque = (FLOAT)((DOUBLE)Torque * (1.0 - (DOUBLE)(FLOAT)fabs(InsideShare)));
		if (Steering >= 0.f)
		{
			LeftTrackTorque = InsideTorque;
			RightTrackTorque = OutsideTorque;
		}
		else
		{
			LeftTrackTorque = OutsideTorque;
			RightTrackTorque = InsideTorque;
		}
	}
	if (Gas < 0.f)
	{
		LeftTrackTorque = LeftTrackTorque * -1.f;
		RightTrackTorque = -1.f * RightTrackTorque;
	}

	// engine damping, track velocity integration
	LeftTrackVel = LeftTrackVel + (LeftTrackTorque - LeftTrackVel * EngineDamping) * DeltaTime;
	RightTrackVel = (RightTrackTorque - EngineDamping * RightTrackVel) * DeltaTime + RightTrackVel;

	// driving straight: pull both tracks towards their mean (EqualiseTrackSpeed per second)
	if (Vehicle->OutputSteering == 0.f)
	{
		const FLOAT MeanVel = (FLOAT)(0.5 * (DOUBLE)(LeftTrackVel + RightTrackVel));
		FLOAT Alpha = DeltaTime * EqualiseTrackSpeed;
		if (Alpha >= 0.f)
		{
			if (Alpha >= 1.f)
			{
				Alpha = 1.f;
			}
		}
		else
		{
			Alpha = 0.f;
		}
		LeftTrackVel = LeftTrackVel + (MeanVel - LeftTrackVel) * Alpha;
		RightTrackVel = RightTrackVel + Alpha * (MeanVel - RightTrackVel);
	}

	// wheel friction: the two stored defaults (USVehicleSimBase +0x70 / +0x78 = WheelLongExtremumValue / WheelLongAsymptoteValue)
	// of the class default object, scaled by FrontalCollisionGripFactor while the vehicle is in a frontal collision
	USVehicleSimBase* DefaultSim = (USVehicleSimBase*)GetClass()->GetDefaultObject();	// UClass::GetDefaultObject(Class, 0)
	if (HuxleyVehicle->bFrontalCollision)								// byte +0x557 bit 0
	{
		const FLOAT Factor = FrontalCollisionGripFactor;
		WheelLongExtremumValue = DefaultSim->WheelLongExtremumValue * Factor;
		WheelLongAsymptoteValue = Factor * DefaultSim->WheelLongAsymptoteValue;
	}
	else
	{
		WheelLongExtremumValue = DefaultSim->WheelLongExtremumValue;
		WheelLongAsymptoteValue = DefaultSim->WheelLongAsymptoteValue;
	}

	// vtable +360 (slot 90) = USVehicleSimTank::ApplyWheels
	ApplyWheels(LeftTrackVel, RightTrackVel, Vehicle);
}

#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	AHuxleyVehicle (shared by every AHuxleyVehicle subclass that does not override it)
-----------------------------------------------------------------------------*/

// 0x11220250  slot 277 +1108 = UpdateDamageMaterial (declared in the generated header)
// vtable owners: AHuxleyVehicle, AHuxleyAirVehicle, AHuxleyCityPersonalVehicle, AHuxleyMultiAirVehicle, AHuxleyMultiVehicle_Fighter,
// AHuxleyMultiVehicle_SquadCarrier, AHuxleyMultiVehicle, AHuxleyMultiVehicle_BattleBuggy, AHuxleyMultiVehicle_Tank,
// AHuxleyVehicle_Deployable, AHuxleyVehicle_TrackTurretBase, AHuxleySpawnPoolBase, AHuxleyCityTransport.
// For every damage-morph target (one entry per morph level, each naming material parameters in DamagePropNames) the health of the
// level is added to a per-parameter running sum, the same health taken from the default object (archetype) to a per-parameter
// total; each parameter then gets  (1 - Sum / Total) * DamageParamScaleLevels[param].Scale  on both damage material instances.
void AHuxleyVehicle::UpdateDamageMaterial()
{
	if (!DamageMaterialInstance[0] && !DamageMaterialInstance[1])
	{
		return;
	}

	TArray<FName> ParamNames;
	TArray<INT>   ParamHealth;
	TArray<INT>   ParamMaxHealth;
	TArray<FLOAT> ParamScales;

	AHuxleyVehicle* Default = GetArchetype<AHuxleyVehicle>();	// 0x1121F5D0: Cast<AHuxleyVehicle>(ObjectArchetype) (UObject +0x40); used unchecked

	for (INT LevelIndex = 0; LevelIndex < DamageMorphTargets.Num(); LevelIndex++)
	{
		for (INT PropIndex = 0; PropIndex < DamageMorphTargets(LevelIndex).DamagePropNames.Num(); PropIndex++)
		{
			const FName& PropName = DamageMorphTargets(LevelIndex).DamagePropNames(PropIndex);
			INT FoundIndex;
			// the exe tests Num() before FindItem (0x10B822E0 = TArray<FName>::FindItem)
			if (ParamNames.Num() && ParamNames.FindItem(PropName, FoundIndex))
			{
				ParamHealth(FoundIndex) += DamageMorphTargets(LevelIndex).Health;
				ParamMaxHealth(FoundIndex) += Default->DamageMorphTargets(LevelIndex).Health;
				continue;
			}

			ParamNames.AddItem(PropName);
			ParamHealth.AddItem(DamageMorphTargets(LevelIndex).Health);
			ParamMaxHealth.AddItem(Default->DamageMorphTargets(LevelIndex).Health);

			// DamageParamScaleLevels: linear search by name, 1.0 when absent
			INT ScaleIndex = -1;
			for (INT i = 0; i < DamageParamScaleLevels.Num(); i++)
			{
				if (DamageParamScaleLevels(i).DamageParamName == PropName)
				{
					ScaleIndex = i;
					break;
				}
			}
			if (ScaleIndex == -1)
			{
				ParamScales.AddItem(1.f);
			}
			else
			{
				ParamScales.AddItem(DamageParamScaleLevels(ScaleIndex).Scale);
			}
		}
	}

	for (INT i = 0; i < ParamNames.Num(); i++)
	{
		const FLOAT Value = (FLOAT)((1.0 - (DOUBLE)ParamHealth(i) / (DOUBLE)ParamMaxHealth(i)) * (DOUBLE)ParamScales(i));
		if (DamageMaterialInstance[0])
		{
			DamageMaterialInstance[0]->SetScalarParameterValue(ParamNames(i), Value);	// vtable +392 (slot 98)
		}
		if (DamageMaterialInstance[1])
		{
			DamageMaterialInstance[1]->SetScalarParameterValue(ParamNames(i), Value);
		}
	}
}

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_TurretConstrained
-----------------------------------------------------------------------------*/

// 0x11220640  slot 69 +276  (USkelControlBase::TickSkelControl override)
// Converts the wanted turret rotation into the bone's local space, limits it (ConstrainRotation), turns the bone towards it at
// LagDegreesPerSecond, stores the result in BoneRotation, keeps the world-space copy in ConstrainedBoneRotation and raises
// OnTurretStatusChange when the "in motion" state flips.
void UHuxleySkelControl_TurretConstrained::TickSkelControl(FLOAT DeltaSeconds, USkeletalMeshComponent* SkelComp)
{
	AHuxleyVehicle* Vehicle = Cast<AHuxleyVehicle>(SkelComp->GetOwner());		// 0x1115FF20

	// a firing seat freezes the turret: nothing (not even the Super call) happens while its flash location or count is set
	if (bFixedWhenFiring && Vehicle)
	{
		// vtable +1072 (slot 268 SeatFlashLocation), +1076 (slot 269 SeatFlashCount); 0x10AEEF30 = FVector::operator!=
		if (Vehicle->SeatFlashLocation(AssociatedSeatIndex, FVector(0.f, 0.f, 0.f), TRUE) != FVector(0.f, 0.f, 0.f))
		{
			return;
		}
		if (Vehicle->SeatFlashCount(AssociatedSeatIndex, 0, TRUE))
		{
			return;
		}
	}

	if (bResetWhenUnattended && Vehicle
		&& AssociatedSeatIndex >= 0 && AssociatedSeatIndex < Vehicle->Seats.Num()
		&& !((1 << AssociatedSeatIndex) & Vehicle->SeatMask))
	{
		// unattended seat: fade the control out
		StrengthTarget = 0.f;
		ControlStrength = 0.f;
	}
	else
	{
		StrengthTarget = 1.f;
		ControlStrength = 1.f;

		// wanted rotation, into the bone's local space, then constrained (0x10A1D7C0 = FRotator::Vector, 0x10A19BE0 = FVector::Rotation)
		const FVector DesiredDir = DesiredBoneRotation.Vector();
		const FVector DesiredLocalDir = HxInverseTransformNormalV06(SkelComp->LocalToWorld, DesiredDir);
		const FRotator Target = ConstrainRotation(DesiredLocalDir.Rotation());

		// the rotation the turret had last tick (world space) in local space, angles masked to 16 bits
		const FVector LastDir = ConstrainedBoneRotation.Vector();
		const FVector LastLocalDir = HxInverseTransformNormalV06(SkelComp->LocalToWorld, LastDir);
		const FRotator LastLocal = LastLocalDir.Rotation();
		INT NewPitch = LastLocal.Pitch & 0xFFFF;
		INT NewYaw   = LastLocal.Yaw   & 0xFFFF;
		INT NewRoll  = LastLocal.Roll  & 0xFFFF;

		if (NewPitch != Target.Pitch || NewYaw != Target.Yaw || NewRoll != Target.Roll)
		{
			if (LagDegreesPerSecond > 0.f && SkelComp->GetOwner())
			{
				// 182.0444 = 65536 / 360 (exe constant 0x11FBB868, literal 182.0444)
				const INT Step = (INT)(FLOAT)((DOUBLE)LagDegreesPerSecond * 182.0444 * (DOUBLE)DeltaSeconds);
				if (NewYaw != Target.Yaw)
				{
					NewYaw = FixedTurn(NewYaw, Target.Yaw, Step);			// 0x10BC7AE0
				}
				if (NewPitch != Target.Pitch)
				{
					NewPitch = FixedTurn(NewPitch, Target.Pitch, (INT)(FLOAT)(PitchSpeedScale * (DOUBLE)Step));
				}
				if (NewRoll != Target.Roll)
				{
					NewRoll = FixedTurn(NewRoll, Target.Roll, Step);
				}
			}
			else
			{
				NewPitch = Target.Pitch;
				NewYaw = Target.Yaw;
				NewRoll = Target.Roll;
			}
		}

		UBOOL bMoved;
		if (BoneRotation.Pitch == NewPitch && BoneRotation.Yaw == NewYaw && BoneRotation.Roll == NewRoll)
		{
			bMoved = FALSE;
		}
		else
		{
			BoneRotation.Pitch = NewPitch;
			BoneRotation.Yaw = NewYaw;
			BoneRotation.Roll = NewRoll;
			bMoved = TRUE;
		}

		// world-space copy: direction of the new local rotation through LocalToWorld (w = 0), back to a rotator
		const FVector NewLocalDir = FRotator(NewPitch, NewYaw, NewRoll).Vector();
		const FVector4 WorldDir = SkelComp->LocalToWorld.TransformFVector4(FVector4(NewLocalDir, 0.f));
		ConstrainedBoneRotation = WorldDir.Rotation();							// 0x10A19C40 = FVector4::Rotation

		if (bMoved != (bIsInMotion ? 1 : 0))
		{
			bIsInMotion = bMoved;
			if (DELEGATE_IS_SET(OnTurretStatusChange))							// 0x10B00B10 = FScriptDelegate::IsCallable
			{
				{
					// 0x1120B960 = the generated delegate caller: ProcessDelegate(OnTurretStatusChange, &__OnTurretStatusChange__Delegate, &Parms)
					extern FName HUXLEYGAME_OnTurretStatusChange;		// Generated/HuxleyRegistrants.cpp
					struct { UBOOL bInMotion; } Parms = { bIsInMotion != 0 };
					ProcessDelegate(HUXLEYGAME_OnTurretStatusChange, &__OnTurretStatusChange__Delegate, &Parms);
				}
			}
		}
	}

	USkelControlBase::TickSkelControl(DeltaSeconds, SkelComp);			// 0x10B51360
}

/*-----------------------------------------------------------------------------
	UHuxleyMultiVehicleSim_Car
-----------------------------------------------------------------------------*/

// 0x11220B70  slot 85 +340  (USVehicleSimBase::UpdateVehicle override)
// Drives a wheeled Huxley vehicle: steering angle by speed with a "too few wheels on the ground" reduction, steering toward
// ForceMovementDirection when one is set, a throttle ramp with a hand-over when the direction reverses, engine/brake torque
// split over the powered wheels with limited-slip sharing, the frontal-collision and hard-turn grip scales passed to the
// wheel shapes. Not driving: wheels are released (optionally braked).
void UHuxleyMultiVehicleSim_Car::UpdateVehicle(ASVehicle* Vehicle, FLOAT DeltaTime)
{
	if (Vehicle->bDriving)											// byte +0x3B8 bit 0
	{
		const FLOAT AbsForwardVel = (FLOAT)fabs(Vehicle->ForwardVel);
		const FLOAT Speed = (FLOAT)sqrt(Vehicle->Velocity.Y * Vehicle->Velocity.Y + Vehicle->Velocity.X * Vehicle->Velocity.X + Vehicle->Velocity.Z * Vehicle->Velocity.Z);
		FLOAT SteerAngle = MaxSteerAngleCurve.Eval(Speed, 0.f);			// 0x10C89680

		INT NumWheelsOnGround = 0;
		for (INT i = 0; i < Vehicle->Wheels.Num(); i++)
		{
			if (Vehicle->Wheels(i)->bWheelOnGround)						// +0x60 bit 5 (0x20)
			{
				NumWheelsOnGround++;
			}
		}

		UBOOL bHandbrakeForced = FALSE;								// v89
		if (NumWheelsOnGround >= NumWheelsForFullSteering || AbsForwardVel <= StopThreshold)
		{
			// enough wheels down (or standing): steering reduction recovers
			const FLOAT Ramped = (FLOAT)((DOUBLE)SteeringReductionRampUpRate * 0.5 * DeltaTime + CurrentSteeringReduction);
			CurrentSteeringReduction = (Ramped >= 1.f) ? 1.f : Ramped;
		}
		else
		{
			// airborne-ish: damp the throttle and let the steering reduction grow
			FLOAT ReductionRateScale = 1.f;
			Vehicle->OutputGas = (FLOAT)((DOUBLE)Vehicle->OutputGas * (DOUBLE)0.3f);
			if (NumWheelsOnGround < NumWheelsForFullSteering - 1)
			{
				ReductionRateScale = 3.f;
				Vehicle->OutputGas = (FLOAT)((DOUBLE)Vehicle->OutputGas * (DOUBLE)0.2f);
				if (bAutoHandbrake															// bit 3 of +0x100
					&& NumWheelsOnGround == 2 && Vehicle->Wheels.Num() == 4
					&& !((Vehicle->Wheels(0)->bWheelOnGround ? 1 : 0) ^ (Vehicle->Wheels(2)->bWheelOnGround ? 1 : 0)))
				{
					Vehicle->bOutputHandbrake = TRUE;								// ASVehicle +0x450 |= 0x800
					bHandbrakeForced = TRUE;
				}
			}
			const FLOAT MinReduction = SteeringReductionFactor;
			const FLOAT Reduced = CurrentSteeringReduction - SteeringReductionRampUpRate * ReductionRateScale * DeltaTime;
			CurrentSteeringReduction = (MinReduction < (DOUBLE)Reduced) ? Reduced : MinReduction;

			const FLOAT CurrentReduction = CurrentSteeringReduction;
			if (AbsForwardVel > SteeringReductionMinSpeed)
			{
				if (AbsForwardVel <= SteeringReductionSpeed)
				{
					SteerAngle = (FLOAT)((1.0 - (AbsForwardVel - SteeringReductionMinSpeed) / (SteeringReductionSpeed - SteeringReductionMinSpeed) * (1.0 - CurrentReduction)) * SteerAngle);
				}
				else
				{
					SteerAngle = CurrentReduction * SteerAngle;
				}
				// (the exe leaves CurrentSteeringReduction as stored above in this case)
			}
			else
			{
				const FLOAT Ramped = (FLOAT)((DOUBLE)SteeringReductionRampUpRate * 0.5 * DeltaTime + CurrentReduction);
				CurrentSteeringReduction = (Ramped >= 1.f) ? 1.f : Ramped;
			}
		}

		// steering
		const FLOAT MaxSteerStep = DeltaTime * SteerSpeed;
		AHuxleyVehicle* HuxleyVehicle = Cast<AHuxleyVehicle>(Vehicle);		// 0x1115FF20
		FRotationMatrix VehicleAxes(Vehicle->Rotation);						// 0x10957170, recomputed below as in the exe
		if (HuxleyVehicle && (HuxleyVehicle->ForceMovementDirection.X != 0.f || HuxleyVehicle->ForceMovementDirection.Y != 0.f || HuxleyVehicle->ForceMovementDirection.Z != 0.f))
		{
			// steer towards ForceMovementDirection (ForceMovementDirection = AHuxleyVehicle +0xA60)
			const FVector Forward(VehicleAxes.M[0][0], VehicleAxes.M[0][1], VehicleAxes.M[0][2]);
			const FLOAT CurrentHeading = HxGetHeadingAngleV06(Forward);		// 0x11210090
			const FLOAT WantedHeading = HxGetHeadingAngleV06(HuxleyVehicle->ForceMovementDirection);
			FLOAT HeadingDelta = WantedHeading - CurrentHeading;
			if (HeadingDelta <= 3.141592653589793)
			{
				if (HeadingDelta < -3.141592653589793)
				{
					HeadingDelta = (FLOAT)(HeadingDelta + 6.283185307179586);
				}
			}
			else
			{
				HeadingDelta = (FLOAT)(HeadingDelta - 6.283185307179586);
			}
			const FLOAT DeltaDegrees = (FLOAT)(HeadingDelta * 57.2957795132);
			const FLOAT NegStep = -MaxSteerStep;
			FLOAT NewSteering;
			if (NegStep <= (DOUBLE)DeltaDegrees)
			{
				if (MaxSteerStep <= (DOUBLE)DeltaDegrees)
				{
					NewSteering = MaxSteerStep;
				}
				else
				{
					NewSteering = (FLOAT)(HeadingDelta * 57.2957795132);
				}
			}
			else
			{
				NewSteering = -MaxSteerStep;
			}
			ActualSteering = NewSteering;
			if (Vehicle->OutputGas < 0.f)
			{
				ActualSteering = NewSteering * -1.f;
			}

			const FLOAT Facing = HuxleyVehicle->ForceMovementDirection.Y * Forward.Y + HuxleyVehicle->ForceMovementDirection.X * Forward.X + HuxleyVehicle->ForceMovementDirection.Z * Forward.Z;
			if (!HuxleyVehicle->bForceDirectionAllowedNegative			// AHuxleyVehicle +0x558 bit 29
				&& ((Facing < 0.9999 && Facing < 0.f && Vehicle->OutputGas > 0.f) || (Facing > 0.f && Vehicle->OutputGas < 0.f)))
			{
				Vehicle->OutputGas = 0.f;
				Vehicle->OutputBrake = 1.f;
			}
		}
		else
		{
			const FLOAT Current = ActualSteering;
			FLOAT SteerDelta = -Vehicle->OutputSteering * SteerAngle - Current;
			const FLOAT NegStep = -MaxSteerStep;
			if (NegStep <= (DOUBLE)SteerDelta)
			{
				if (!(MaxSteerStep > (DOUBLE)SteerDelta))
				{
					SteerDelta = MaxSteerStep;
				}
			}
			else
			{
				SteerDelta = NegStep;
			}
			ActualSteering = Current + SteerDelta;
		}

		// throttle ramp
		VehicleAxes = FRotationMatrix(Vehicle->Rotation);					// 0x10957170 again
		FLOAT RpmFactor = (Vehicle->AirSpeed - AbsForwardVel) / Vehicle->AirSpeed;
		RpmFactor = RpmFactor * RpmFactor;
		RpmFactor = RpmFactor * RpmFactor;
		const FLOAT ThrottleStep = RpmFactor * ThrottleSpeed;				// v64: ramp rate that fades out near AirSpeed
		const FLOAT Gas = Vehicle->OutputGas;
		FLOAT OldThrottle = ActualThrottle;									// v25
		const FLOAT ThrottleBefore = OldThrottle;							// v94: restored by the hard-turn rule below
		if (Gas == 0.f || ((Gas > 0.f) != (OldThrottle > 0.f)))
		{
			bHasForcedThrottle = FALSE;										// +0x100 &= ~2
		}

		if (Gas < 0.f)
		{
			if (Vehicle->ForwardVel >= 0.f)
			{
				// braking/reversing from a forward roll: the throttle falls by DeltaTime towards the (negative) request
				bForceThrottle = TRUE;										// +0x100 |= 1
				const FLOAT Lowered = OldThrottle - DeltaTime;
				ActualThrottle = (Lowered >= Gas) ? Lowered : Gas;
			}
			else
			{
				FLOAT NewThrottle;
				if (bForceThrottle && !bHasForcedThrottle)					// (flags & 1) && !(flags & 2)
				{
					const FLOAT Step = ThrottleStep * -1.f * DeltaTime;
					NewThrottle = (Step >= Gas) ? Step : Gas;
					bHasForcedThrottle = TRUE;
				}
				else if (Gas >= OldThrottle)
				{
					NewThrottle = Gas;
				}
				else
				{
					const FLOAT Lowered = OldThrottle - ThrottleStep * DeltaTime;
					NewThrottle = (Lowered >= Gas) ? Lowered : Gas;
				}
				ActualThrottle = NewThrottle;
				bForceThrottle = FALSE;										// +0x100 &= ~1
			}
		}
		else
		{
			if (OldThrottle < 0.f)
			{
				OldThrottle = 0.f;
			}
			ActualThrottle = OldThrottle;
			if (Vehicle->ForwardVel <= 0.f)
			{
				bForceThrottle = TRUE;
				const FLOAT Raised = OldThrottle + DeltaTime;
				ActualThrottle = (Gas >= Raised) ? Raised : Gas;
			}
			else
			{
				FLOAT NewThrottle;
				if (bForceThrottle && !bHasForcedThrottle)
				{
					const FLOAT Step = ThrottleStep * DeltaTime;
					NewThrottle = (Gas >= Step) ? Step : Gas;
					bHasForcedThrottle = TRUE;
				}
				else if (OldThrottle >= Gas)
				{
					NewThrottle = Gas;
				}
				else
				{
					const FLOAT Raised = OldThrottle + ThrottleStep * DeltaTime;
					NewThrottle = (Gas >= Raised) ? Raised : Gas;
				}
				ActualThrottle = NewThrottle;
				bForceThrottle = FALSE;
			}
		}

		// torques
		FLOAT BrakeTorqueTotal = Vehicle->OutputBrake * MaxBrakeTorque;		// v83
		FLOAT EngineTorqueTotal = ActualThrottle * TorqueVSpeedCurve.Eval(Vehicle->ForwardVel, 0.f);	// v60, curve at +0xCC
		FLOAT LatGripScale = 1.f;											// v91

		const FVector Facing = Vehicle->Rotation.Vector();					// 0x10A1D7C0
		if (Vehicle->ForwardVel <= Vehicle->AirSpeed
			|| (Facing.Y * Vehicle->Velocity.Y + Facing.X * Vehicle->Velocity.X + Facing.Z * Vehicle->Velocity.Z) <= 0.f)
		{
			if (ActualThrottle == 0.f)
			{
				// off the throttle: engine braking above the stop threshold
				if (AbsForwardVel > StopThreshold)
				{
					EngineTorqueTotal = EngineTorqueTotal - EngineBrakeFactor * Vehicle->ForwardVel;
				}
			}
			else
			{
				const FLOAT AbsSteer = (FLOAT)fabs(Vehicle->OutputSteering);
				if (AbsSteer > 0.6f)
				{
					const FLOAT ForwardVel = Vehicle->ForwardVel;
					if ((FLOAT)fabs(ForwardVel) > MinHardTurnSpeed
						&& ((Vehicle->OutputGas > 0.f) == (ForwardVel > 0.f))
						&& (!Vehicle->bOutputHandbrake || bHandbrakeForced))	// ASVehicle +0x450 & 0x800
					{
						// hard turn: keep the previous throttle, more motor torque and a grip change for the whole turn
						ActualThrottle = ThrottleBefore;
						const FLOAT TurnAmount = (FLOAT)((AbsSteer - (DOUBLE)0.6f) * 2.5);
						EngineTorqueTotal = (FLOAT)((FLOAT)((HardTurnMotorTorque - 1.0) * TurnAmount + 1.0) * EngineTorqueTotal);
						LatGripScale = (FLOAT)(TurnAmount * (ConsoleHardTurnGripFactor - 1.0) + 1.0);
					}
				}
			}
		}
		else
		{
			// above AirSpeed and still accelerating forward: no engine, full brake
			EngineTorqueTotal = 0.f;
			BrakeTorqueTotal = MaxBrakeTorque;
		}

		if (Vehicle->WalkableFloorZ > VehicleAxes.M[2][2])					// slope steeper than the walkable floor: no engine torque
		{
			EngineTorqueTotal = 0.f;
		}

		// total wheel spin, only needed for the limited-slip share
		FLOAT TotalSpinVel = 0.f;
		if (LSDFactor > 0.f)
		{
			for (INT i = 0; i < Vehicle->Wheels.Num(); i++)
			{
				TotalSpinVel = Vehicle->Wheels(i)->SpinVel + TotalSpinVel;	// wheel +0xBC
			}
		}

		const FLOAT NumPowered = (FLOAT)Vehicle->NumPoweredWheels;
		const FLOAT TotalMotor = NumPowered * EngineTorqueTotal;
		const FLOAT TotalBrake = NumPowered * BrakeTorqueTotal;
		const FLOAT EvenShare = 1.f / NumPowered;
		FLOAT LongGripScale = 1.f;											// v93
		if (HuxleyVehicle->bFrontalCollision)								// byte +0x557 bit 0 of the (unchecked) cast
		{
			LongGripScale = FrontalCollisionGripFactor;
		}

		for (INT i = 0; i < Vehicle->Wheels.Num(); i++)
		{
			USVehicleWheel* Wheel = Vehicle->Wheels(i);
			if (Wheel->bPoweredWheel)										// +0x60 bit 0
			{
				FLOAT Share;
				if (LSDFactor <= 0.f)
				{
					Share = EvenShare;
				}
				else
				{
					FLOAT SlipShare;
					if (TotalSpinVel <= 0.1f)
					{
						SlipShare = EvenShare;
					}
					else
					{
						SlipShare = (FLOAT)((TotalSpinVel - Wheel->SpinVel) / (TotalSpinVel * ((DOUBLE)Vehicle->NumPoweredWheels - 1.0)));
					}
					Share = (FLOAT)((1.0 - LSDFactor) * EvenShare + LSDFactor * SlipShare);
				}
				Wheel->BrakeTorque = Share * TotalBrake;
				const FLOAT Motor = Share * TotalMotor;
				Wheel->MotorTorque = Motor;
				if (Wheel->bWheelOnGround)									// bit 5 (0x20)
				{
					Wheel->ChassisTorque = Motor * -1.f * ChassisTorqueScale;
				}
				else
				{
					Wheel->ChassisTorque = 0.f;
				}

				void* WheelShape = HXV06_WHEEL_SHAPE(Wheel);
				if (WheelShape == NULL)
				{
					check(WheelShape);										// ".\Src\HuxleyVehicle.cpp" line 4222
				}
				const FLOAT LatGrip = (Wheel->SteerFactor == 0.f) ? LatGripScale : 1.f;
				HXV06_SIM_VFN_SETNXWHEELSHAPEPARAMS(this)(this, WheelShape, Wheel, LongGripScale, LatGrip);	// vtable +344 (slot 86)
			}
			Wheel->Steer = Wheel->SteerFactor * ActualSteering;
		}
	}
	else
	{
		// nobody driving: powered wheels get no motor torque; optionally brake the vehicle to a stop
		const FLOAT NumPowered = (FLOAT)Vehicle->NumPoweredWheels;
		FLOAT TotalBrake = 0.f;
		FLOAT TotalMotor = 0.f;
		const FLOAT EvenShare = 1.f / NumPowered;
		if (bDriverlessBraking)											// +0x100 bit 2
		{
			const FLOAT ForwardVel = Vehicle->ForwardVel;
			if ((FLOAT)fabs(ForwardVel) <= StopThreshold)
			{
				TotalBrake = NumPowered * MaxBrakeTorque;
			}
			else
			{
				const FLOAT Engine = 0.f - ForwardVel * EngineBrakeFactor;
				TotalMotor = NumPowered * Engine;
			}
		}
		for (INT i = 0; i < Vehicle->Wheels.Num(); i++)
		{
			USVehicleWheel* Wheel = Vehicle->Wheels(i);
			if (Wheel->bPoweredWheel)
			{
				Wheel->BrakeTorque = EvenShare * TotalBrake;
				const FLOAT Motor = EvenShare * TotalMotor;
				Wheel->MotorTorque = Motor;
				if (Wheel->bWheelOnGround)
				{
					Wheel->ChassisTorque = Motor * -1.f * ChassisTorqueScale;
				}
				else
				{
					Wheel->ChassisTorque = 0.f;
				}
			}
			*(DWORD*)&Wheel->Steer = 0;										// the exe stores integer 0
		}
	}
}

#endif // RECOMP_PENDING_DECLS
