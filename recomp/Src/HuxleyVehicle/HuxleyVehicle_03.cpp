// HuxleyVehicle_03.cpp - huxleyvehicle.cpp reconstruction, slice 03 (idx 75-125 of huxleyvehicle.tags.tsv,
// 0x11213570 - 0x112164E0+0x15FF, huxleyvehicle.c lines 3915-6992, 51 functions).
// 11 hand-written functions below; the other 40 are generated (TArray::Empty/AddItem instantiations, IMPLEMENT_CLASS pieces,
// Cast<> templates, trivial constructors) and are only listed in HuxleyVehicle_03.NOTES.md.
//
// Engine members are named after the reference headers (package 490); exe offsets (3240 layout) are in the comments and were
// checked against recomp\Inc\EngineLayouts3240.txt. None of the 11 functions is declared by the generated headers (unnamed
// vtable overrides), so all of them are in RECOMP_PENDING_DECLS together with HuxleyVehicle_03.decls.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	File-local helpers
-----------------------------------------------------------------------------*/

// 0x10BC7AE0 (__stdcall) = the engine's FixedTurn (not in the 490 headers): moves a 16-bit angle towards Desired by at most
// |DeltaRate|, taking the short way round.
static INT HxFixedTurn(INT Current, INT Desired, INT DeltaRate)
{
	if (DeltaRate == 0)
	{
		return Current & 65535;
	}
	INT Result = Current & 65535;
	Current &= 65535;
	Desired &= 65535;
	if (Current > Desired)
	{
		if (Current - Desired < 32768)
		{
			Result -= Min(Current - Desired, Abs(DeltaRate));
		}
		else
		{
			Result += Min(Desired + 65536 - Current, Abs(DeltaRate));
		}
	}
	else
	{
		if (Desired - Current < 32768)
		{
			Result += Min(Desired - Current, Abs(DeltaRate));
		}
		else
		{
			Result -= Min(Current + 65536 - Desired, Abs(DeltaRate));
		}
	}
	return Result & 65535;
}

// 0x10D687B0 (UAnimTree, unanimtree.cpp; not in the 490 headers): empties OutControls, then adds every control of every
// SkelControlLists chain (ControlHead, then NextControl) once. Only used for its side effect on a local array here.
static void HxGatherSkelControls(UAnimTree* Tree, TArray<USkelControlBase*>& OutControls)
{
	OutControls.Empty();
	for (INT ListIndex = 0; ListIndex < Tree->SkelControlLists.Num(); ListIndex++)
	{
		for (USkelControlBase* Control = Tree->SkelControlLists(ListIndex).ControlHead; Control; Control = Control->NextControl)
		{
			OutControls.AddUniqueItem(Control);
		}
	}
}

// Inlined FVector::SafeNormal() with the exe's rsqrt step (square sum 1 kept, below 1e-8 gives zero).
static FVector HxSafeNormal(const FVector& V, FLOAT SquareSum)
{
	if (SquareSum == 1.f)
	{
		return V;
	}
	else if (SquareSum >= 0.0000000099999999f)
	{
		const FLOAT Inv = 1.f / appSqrt(SquareSum);
		const FLOAT Scale = (3.f - ((Inv * SquareSum) * Inv)) * (Inv * 0.5f);
		return FVector(V.X * Scale, V.Y * Scale, Scale * V.Z);
	}
	return FVector(0.f, 0.f, 0.f);
}

/*-----------------------------------------------------------------------------
	UHuxleyMultiVehicleSim_Car
-----------------------------------------------------------------------------*/

// 0x11213570  vtable +352 (slot 88) = USVehicleSimBase::GetEngineOutput(ASVehicle*) override.
//   (IDA: this = ecx, Vehicle = [esp+4]; EngineRPMCurve at this+0xDC; 0x10C89680 = FInterpCurveFloat::Eval(InVal, const T& Default, INT* OutIndex)
//   with Default = 0.0 on the stack and OutIndex = NULL.)
FLOAT UHuxleyMultiVehicleSim_Car::GetEngineOutput(ASVehicle* Vehicle)
{
	return EngineRPMCurve.Eval(Vehicle->ForwardVel, 0.f, NULL);		// ForwardVel at Vehicle+0x4D0
}

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_Damage (also _DamageHinge, _DamageSpring: same slot, not overridden)
-----------------------------------------------------------------------------*/

// 0x112135A0  vtable +284 (slot 71) = USkelControlBase::CalculateNewBoneTransforms. Starts the break-apart timer when the control
//   strength (damage) is past BreakThreshold, and when it expires reports the bone's world position to script (BreakApart),
//   telling it whether any local player can see the owner. Super = USkelControlSingleBone (0x10B51550).
void UHuxleySkelControl_Damage::CalculateNewBoneTransforms(INT BoneIndex, USkeletalMeshComponent* SkelComp, TArray<FMatrix>& OutBoneTransforms)
{
	if (bInitialized)																// +0xCC bit 0
	{
		if (ControlStrength >= BreakThreshold)										// +0x50, +0xE8
		{
			if (!bIsBroken && !bIsBreaking)											// +0x110 bits 0|1 (exe tests (flags & 3) == 0)
			{
				const FLOAT BreakFraction = (ControlStrength - BreakThreshold) / (1.f - BreakThreshold);
				if (BreakFraction > appFrand())										// 0x1093DD40 = rand() * (1/32768)
				{
					bIsBreaking = TRUE;
					BreakTimer = GWorld->GetTimeSeconds() + BreakTime;				// +0x11C, +0xEC
				}
			}
			if (bIsBreaking && GWorld->GetTimeSeconds() >= BreakTimer && HealthPerc >= 0.f)		// HealthPerc +0xD4
			{
				AActor* OwnerActor = SkelComp->GetOwner();							// SkelComp+0x54
				UBOOL bVisible = FALSE;
				if (OwnerActor)
				{
					if (OwnerActor->WorldInfo->NetMode != NM_DedicatedServer)		// WorldInfo +0xA0, NetMode +0x330
					{
						for (INT PlayerIndex = 0; PlayerIndex < GEngine->GamePlayers.Num(); PlayerIndex++)
						{
							ULocalPlayer* LP = GEngine->GamePlayers(PlayerIndex);
							if (LP && LP->Actor)									// LP+0x48
							{
								// Cast<ULocalPlayer>(PC->Player) (PC+0x2C8) = 0x10B14FF0, then 0x10B36CE0 = GetActorVisibility(OwnerActor)
								ULocalPlayer* ViewingPlayer = Cast<ULocalPlayer>(LP->Actor->Player);
								if (ViewingPlayer && ViewingPlayer->GetActorVisibility(OwnerActor))
								{
									bVisible = TRUE;
									break;
								}
							}
						}
					}
				}
				const FMatrix BoneTM = SkelComp->GetBoneMatrix(BoneIndex);			// 0x10B5D830 (world space)
				eventBreakApart(FVector(BoneTM.M[3][0], BoneTM.M[3][1], BoneTM.M[3][2]), bVisible);		// 0x1120B870
			}
		}
	}
	Super::CalculateNewBoneTransforms(BoneIndex, SkelComp, OutBoneTransforms);
}

/*-----------------------------------------------------------------------------
	AVehicleMovementEffect
-----------------------------------------------------------------------------*/

// 0x112143D0  vtable +444 (slot 111) = AActor::TickSpecial override (no Super call in the exe). Fades an "air" streak mesh in with the
//   speed of the vehicle it is based on and turns it to face against the velocity.
//   Base (AActor+0x6C) is the vehicle; AirEffect +0x1C4, MinVelocityForAirEffect +0x1C8 (compared with the SQUARED speed),
//   MaxVelocityForAirEffect +0x1CC, AirEffectScalar +0x1D0, AirMaxDelta +0x1D8, AirCurrentLevel +0x1DC.
void AVehicleMovementEffect::TickSpecial(FLOAT DeltaSeconds)
{
	if (AirEffect)
	{
		if (Base)
		{
			FLOAT SpeedSq = Base->Velocity.Y * Base->Velocity.Y + Base->Velocity.X * Base->Velocity.X + Base->Velocity.Z * Base->Velocity.Z;
			if (SpeedSq <= MinVelocityForAirEffect)
			{
				AirEffect->SetHiddenGame(TRUE);									// vtable +476 (slot 119) with 1
			}
			else
			{
				UMaterialInstanceConstant* AirMIC = Cast<UMaterialInstanceConstant>(AirEffect->GetMaterial(0));	// vtable +512, 0x10BB9990
				if (AirMIC)
				{
					// 0x10907990 = Max, 0x10907960 = Min
					SpeedSq = SpeedSq - MinVelocityForAirEffect;
					SpeedSq = Max(SpeedSq, 0.f) / MaxVelocityForAirEffect;
					const FLOAT Target = Min(1.f, SpeedSq);
					const FLOAT Current = AirCurrentLevel;
					const FLOAT Delta = AirMaxDelta * DeltaSeconds;
					// EXE QUIRK (kept): the ramp only adds Delta when Current <= Target and Target - Current <= Delta, i.e. it
					// overshoots Target by up to Delta, and snaps to Target in every other case (looks like an inverted comparison).
					if (Current - Target <= 0.f && Target - Current <= Delta)
					{
						AirCurrentLevel = Current + Delta;
					}
					else
					{
						AirCurrentLevel = Target;
					}
					AirMIC->SetScalarParameterValue(AirEffectScalar, AirCurrentLevel);		// vtable +392
				}
				else
				{
					// no MIC yet: StaticConstructObject(UMaterialInstanceConstant::StaticClass(), AirEffect) (0x10BB99F0), parent = material 0
					UMaterialInstanceConstant* NewMIC = ConstructObject<UMaterialInstanceConstant>(UMaterialInstanceConstant::StaticClass(), AirEffect);
					if (NewMIC)
					{
						NewMIC->SetParent(AirEffect->GetMaterial(0));						// vtable +384
						AirEffect->SetMaterial(0, NewMIC);									// 0x10C727E0
					}
				}
				AirEffect->SetHiddenGame(FALSE);											// vtable +476 with 0
				FMatrix AirTM = AirEffect->LocalToWorld;									// +0x70, 64 bytes
				AirTM.M[2][0] = 0.f;
				AirTM.M[2][1] = 0.f;
				AirTM.M[2][2] = 0.f;
				const FLOAT VelSq = Base->Velocity.Y * Base->Velocity.Y + Base->Velocity.X * Base->Velocity.X + Base->Velocity.Z * Base->Velocity.Z;
				const FVector VelDir = HxSafeNormal(Base->Velocity, VelSq);
				const FVector NegVelDir(-0.f - VelDir.X, -0.f - VelDir.Y, -0.f - VelDir.Z);
				const FVector AxisX(AirTM.M[0][0], AirTM.M[0][1], AirTM.M[0][2]);
				const FLOAT AxisSq = AxisX.Z * AxisX.Z + AxisX.Y * AxisX.Y + AxisX.X * AxisX.X;
				const FVector AxisDir = HxSafeNormal(AxisX, AxisSq);
				const FQuat Turn = FQuatFindBetween(AxisDir, NegVelDir);					// 0x10A1A9E0
				const FMatrix TurnTM = FQuatRotationTranslationMatrix(Turn, FVector(0.f, 0.f, 0.f));		// 0x109F2F30
				const FMatrix Result = AirTM * TurnTM;										// 0x10956CE0
				AirEffect->Rotation = Result.Rotator();									// +0x19C, 0x10A1A610
				AirEffect->BeginDeferredUpdateTransform();									// 0x10BC5360
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyVehicleSimHover
-----------------------------------------------------------------------------*/

// 0x11214880  vtable +340 (slot 85) = USVehicleSimBase::UpdateVehicle override (Super = UHuxleyVehicleSimChopper 0x11211EC0).
//   Flags dword at +0x140: bDisableWheelsWhenOff 1, bRepulsorCollisionEnabled 2, bCanClimbSlopes 4, bUnPoweredDriving 8.
//   StoppedBrakeTorque +0x138. USVehicleWheel: BrakeTorque +0x58, WheelShape +0x104.
void UHuxleyVehicleSimHover::UpdateVehicle(ASVehicle* Vehicle, FLOAT DeltaTime)
{
	Vehicle->OutputRise = 0.f;															// +0x4CC
	if (bDisableWheelsWhenOff)
	{
		if (!Vehicle->bDriving || bUnPoweredDriving)
		{
			if (bRepulsorCollisionEnabled)
			{
				bRepulsorCollisionEnabled = FALSE;
				for (INT i = 0; i < Vehicle->Wheels.Num(); i++)
				{
					Vehicle->SetWheelCollision(i, FALSE);								// 0x10C10990
					Vehicle->Wheels(i)->BrakeTorque = 0.f;
				}
			}
		}
		else if (!bRepulsorCollisionEnabled && Vehicle->Wheels.Num() > 0)
		{
			for (INT i = 0; i < Vehicle->Wheels.Num(); i++)
			{
				Vehicle->SetWheelCollision(i, TRUE);
				Vehicle->Wheels(i)->BrakeTorque = StoppedBrakeTorque;
			}
			bRepulsorCollisionEnabled = TRUE;
		}
	}
	for (INT i = 0; i < Vehicle->Wheels.Num(); i++)
	{
		USVehicleWheel* Wheel = Vehicle->Wheels(i);
		if (Vehicle->bUpdateWheelShapes)
		{
			NxWheelShape* WheelShape = (NxWheelShape*)Wheel->WheelShape;
			check(WheelShape);															// ".\Src\HuxleyVehicle.cpp" line 224
			SetNxWheelShapeParams(WheelShape, Wheel, 1.f, 1.f);						// vtable +344 (slot 86): USVehicleSimBase's, not overridden by Huxley
		}
		if (Vehicle->bDriving)
		{
			Wheel->BrakeTorque = 0.f;
		}
		else
		{
			Wheel->BrakeTorque = StoppedBrakeTorque;
		}
	}
	Vehicle->bUpdateWheelShapes = FALSE;
	Super::UpdateVehicle(Vehicle, DeltaTime);
}

/*-----------------------------------------------------------------------------
	UHuxleyVehicleSimHoverTank
-----------------------------------------------------------------------------*/

// 0x11214A40  vtable +340 (slot 85) = USVehicleSimBase::UpdateVehicle override (__userpurge: this=ecx, Vehicle and DeltaTime on the stack).
//   Members: MaxThrustForce +0x98, MaxReverseForce +0x9C, LongDamping +0xA0, LatDamping +0xA4, TurnTorqueMax +0xA8, TurnDamping +0xAC,
//   flags +0xB0 (bWasReversedSteering 1, bStabilizeStops 2, bHeadingInitialized 4, bTurnInPlaceOnSteer 8), DrivingGroundDist +0xB8,
//   ParkedGroundDist +0xBC, CurrentGroundDist +0xC0, GroundDistAdjustSpeed +0xC4, WheelAdjustFactor +0xC8, StoppedBrakeTorque +0xE0.
//   ASVehicle: OutputGas +0x4C0, OutputSteering +0x4C8, flags +0x450. Slots 89/90 of this class (0x1120DC80/0x1120DE30) are
//   in another slice. 0x10BDFCA0 = AActor::GetCurrentRBState(FRigidBodyState&) (result unused; only AngVel is read).
void UHuxleyVehicleSimHoverTank::UpdateVehicle(ASVehicle* Vehicle, FLOAT DeltaTime)
{
	if (Vehicle->bDriving)
	{
		const FLOAT Throttle = Vehicle->OutputGas;
		FVector Force(0.f, 0.f, 0.f);
		FVector Torque(0.f, 0.f, 0.f);
		const FMatrix VehicleTM = FRotationMatrix(Vehicle->Rotation);					// 0x10957170 (Vehicle+0xF8)
		FVector Forward(VehicleTM.M[0][0], VehicleTM.M[0][1], 0.f);
		Forward.Normalize();															// 0x10A196F0(1e-8)
		FVector Right(VehicleTM.M[1][0], VehicleTM.M[1][1], 0.f);
		Right.Normalize();
		const FVector Up(VehicleTM.M[2][0], VehicleTM.M[2][1], VehicleTM.M[2][2]);
		const FLOAT ForwardSpeed = Vehicle->Velocity.Z * Forward.Z + Vehicle->Velocity.X * Forward.X + Vehicle->Velocity.Y * Forward.Y;
		const FLOAT LateralSpeed = Vehicle->Velocity.Y * Right.Y + Vehicle->Velocity.X * Right.X + Vehicle->Velocity.Z * 0.f;

		if (bStabilizeStops && Vehicle->bVehicleOnGround)
		{
			Force = GetStabilizationForce(Vehicle, DeltaTime, Throttle == 0.f) + Force;		// vtable +356; sum is (result + Force) in the exe
		}
		if (Throttle >= 0.f || (Vehicle->Velocity.Y * Forward.Y + Vehicle->Velocity.X * Forward.X + Vehicle->Velocity.Z * Forward.Z) >= 0.f)
		{
			const FLOAT Thrust = MaxThrustForce * Throttle;
			Force.X = Thrust * Forward.X + Force.X;
			Force.Y = Force.Y + Forward.Y * Thrust;
			Force.Z = Force.Z + Thrust * Forward.Z;
		}
		else
		{
			const FLOAT Thrust = MaxReverseForce * Throttle;
			Force.X = Thrust * Forward.X + Force.X;
			Force.Y = Force.Y + Forward.Y * Thrust;
			Force.Z = Force.Z + Thrust * Forward.Z;
		}
		if (Vehicle->bVehicleOnGround)
		{
			const FLOAT AbsThrottle = Abs(Throttle);
			const FLOAT LongDamp = (1.f - AbsThrottle) * LongDamping * ForwardSpeed;
			Force.X = Force.X - Forward.X * LongDamp;
			Force.Y = Force.Y - Forward.Y * LongDamp;
			Force.Z = Force.Z - Forward.Z * LongDamp;
			const FLOAT LatDamp = LatDamping * LateralSpeed;
			Force.X = Force.X - LatDamp * Right.X;
			Force.Y = Force.Y - Right.Y * LatDamp;
			Force.Z = Force.Z - LatDamp * Right.Z;
			if (bTurnInPlaceOnSteer || AbsThrottle > 0.1000000014901161f)
			{
				const FLOAT Steer = Vehicle->OutputSteering * -1.f;
				Torque.X = (Up.X * Steer) * TurnTorqueMax;
				Torque.Y = (Up.Y * Steer) * TurnTorqueMax;
				Torque.Z = (Up.Z * Steer) * TurnTorqueMax;
			}
		}
		if (Throttle >= 0.f)
		{
			if (bWasReversedSteering && (Throttle > 0.f || ForwardSpeed > -10.f))
			{
				bWasReversedSteering = FALSE;
			}
		}
		else
		{
			bWasReversedSteering = TRUE;
		}
		if (bWasReversedSteering)
		{
			Torque.X = Torque.X * -1.f;
			Torque.Y = Torque.Y * -1.f;
			Torque.Z = -1.f * Torque.Z;
		}
		FRigidBodyState RBState;
		Vehicle->GetCurrentRBState(RBState);											// 0x10BDFCA0, result unused
		if (Vehicle->bVehicleOnGround)
		{
			const FLOAT AngAlongUp = Up.X * RBState.AngVel.X + Up.Y * RBState.AngVel.Y + Up.Z * RBState.AngVel.Z;
			const FLOAT AngDamp = TurnDamping * AngAlongUp;
			Torque.X = Torque.X - Up.X * AngDamp;
			Torque.Y = Torque.Y - Up.Y * AngDamp;
			Torque.Z = Torque.Z - AngDamp * Up.Z;
			const FVector Damping = Vehicle->GetDampingForce(Force);					// vtable +1044
			Force.X = Force.X - Damping.X;
			Force.Y = Force.Y - Damping.Y;
			Force.Z = Force.Z - Damping.Z;
		}
		Vehicle->AddForce(Force);														// vtable +1048
		Vehicle->AddTorque(Torque);														// vtable +1056
		for (INT i = 0; i < Vehicle->Wheels.Num(); i++)
		{
			Vehicle->Wheels(i)->BrakeTorque = 0.f;
		}
	}
	else if (bStabilizeStops)
	{
		for (INT i = 0; i < Vehicle->Wheels.Num(); i++)
		{
			Vehicle->Wheels(i)->BrakeTorque = StoppedBrakeTorque;
		}
		if (Vehicle->bVehicleOnGround)
		{
			const FVector StabForce = GetStabilizationForce(Vehicle, DeltaTime, TRUE);
			if (StabForce.Y * StabForce.Y + StabForce.X * StabForce.X + StabForce.Z * StabForce.Z > 0.25f)
			{
				Vehicle->AddForce(StabForce);
			}
			const FVector StabTorque = GetStabilizationTorque(Vehicle, DeltaTime, TRUE);	// vtable +360
			if (StabTorque.Y * StabTorque.Y + StabTorque.X * StabTorque.X + StabTorque.Z * StabTorque.Z > 0.25f)
			{
				Vehicle->AddTorque(StabTorque);
			}
		}
	}

	// Ride height: eases CurrentGroundDist towards the driving/parked distance and re-applies the wheel suspension.
	FLOAT WheelExtra = 0.f;
	if (Vehicle->bDriving)
	{
		const FLOAT Target = DrivingGroundDist;
		if (Target > CurrentGroundDist)
		{
			const FLOAT Stepped = CurrentGroundDist + GroundDistAdjustSpeed * DeltaTime;
			CurrentGroundDist = (Stepped < Target) ? Stepped : Target;
			WheelExtra = WheelAdjustFactor;
		}
		else if (!Vehicle->bUpdateWheelShapes)
		{
			return;
		}
	}
	else
	{
		const FLOAT Target = ParkedGroundDist;
		if (CurrentGroundDist > Target)
		{
			const FLOAT Stepped = CurrentGroundDist - GroundDistAdjustSpeed * DeltaTime;
			CurrentGroundDist = (Target < Stepped) ? Stepped : Target;
		}
		else if (!Vehicle->bUpdateWheelShapes)
		{
			return;
		}
	}
	for (INT i = 0; i < Vehicle->Wheels.Num(); i++)
	{
		USVehicleWheel* Wheel = Vehicle->Wheels(i);
		const FLOAT Travel = CurrentGroundDist + WheelExtra - Wheel->WheelRadius;
		Wheel->SuspensionTravel = (Travel > 0.f) ? Travel : 0.f;
		Wheel->BoneOffset.Z = Wheel->SuspensionTravel + Wheel->WheelRadius;				// +0x84
		SetNxWheelShapeParams((NxWheelShape*)Wheel->WheelShape, Wheel, 1.f, 1.f);		// USVehicleSimBase's (slot 86), not overridden by Huxley
	}
	Vehicle->bUpdateWheelShapes = FALSE;

	// Left over from a removed loop: the skel controls of the vehicle's anim tree are gathered into a local array and dropped.
	UAnimNode* RootNode = Vehicle->Mesh->Animations;									// Mesh +0x358, Animations +0x1E4
	if (RootNode)
	{
		UAnimTree* AnimTree = Cast<UAnimTree>(RootNode);
		if (AnimTree == NULL)
		{
			return;
		}
		TArray<USkelControlBase*> Controls;
		HxGatherSkelControls(AnimTree, Controls);
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_HugGround
-----------------------------------------------------------------------------*/

// 0x112153E0  vtable +284 (slot 71) = CalculateNewBoneTransforms. Drops the bone to the ground below the actor (line check from
//   MaxDist above to MaxDist+DesiredGroundDist below the bone) and, with a ParentBone, rotates the bone to keep its distance to it.
//   USkelControlSingleBone: flags +0x9C (bApplyRotation = 4), BoneTranslation +0xA0, BoneRotation +0xB8.
//   HugGround: DesiredGroundDist +0xCC, MaxDist +0xD0, ParentBone +0xD4, bOppositeFromParent +0xDC, XYDistFromParentBone +0xE0,
//   ZDistFromParentBone +0xE4.
void UHuxleySkelControl_HugGround::CalculateNewBoneTransforms(INT BoneIndex, USkeletalMeshComponent* SkelComp, TArray<FMatrix>& OutBoneTransforms)
{
	AActor* OwnerActor = SkelComp->GetOwner();											// SkelComp+0x54
	if (OwnerActor)
	{
		FMatrix ActorTM = OwnerActor->LocalToWorld();									// vtable +400
		ActorTM.RemoveScaling(0.0000000099999999f);										// 0x10957060
		FMatrix CompTM = SkelComp->LocalToWorld;										// SkelComp+0x70
		CompTM.RemoveScaling(0.0000000099999999f);
		const FMatrix& BoneSpace = SkelComp->SpaceBases(BoneIndex);						// SkelComp+0x20C, 64 bytes each
		const FLOAT BoneX = BoneSpace.M[3][0];
		const FLOAT BoneY = BoneSpace.M[3][1];
		const FLOAT BoneZ = BoneSpace.M[3][2];
		const FVector BoneWorld(	BoneZ * CompTM.M[2][0] + BoneY * CompTM.M[1][0] + BoneX * CompTM.M[0][0] + CompTM.M[3][0],
									CompTM.M[0][1] * BoneX + CompTM.M[1][1] * BoneY + CompTM.M[2][1] * BoneZ + CompTM.M[3][1],
									BoneY * CompTM.M[1][2] + BoneX * CompTM.M[0][2] + BoneZ * CompTM.M[2][2] + CompTM.M[3][2]);
		const FLOAT Reach = MaxDist + DesiredGroundDist;
		FVector TraceEnd = BoneWorld - ActorTM.TransformNormal(FVector(0.f, 0.f, Reach));
		FVector TraceStart = ActorTM.TransformNormal(FVector(0.f, 0.f, MaxDist)) + BoneWorld;
		FCheckResult Hit(1.f);
		FVector TraceExtent(0.f, 0.f, 0.f);
		// 0x10B7BA00 = GWorld->SingleLineCheck(Hit, Source, End, Start, TraceFlags, Extent, 0); TRUE = nothing hit.
		// 24710 = 0x6086 (3240 trace flag bits, not mapped to the 490 names).
		if (GWorld->SingleLineCheck(Hit, OwnerActor, TraceEnd, TraceStart, 24710, TraceExtent))
		{
			BoneTranslation = ActorTM.TransformNormal(FVector(0.f, 0.f, -MaxDist));
		}
		else
		{
			const FVector Down = ActorTM.TransformNormal(FVector(0.f, 0.f, DesiredGroundDist));
			BoneTranslation = (Down + Hit.Location) - BoneWorld;
		}
		if (ParentBone != NAME_None)
		{
			const INT ParentIndex = SkelComp->MatchRefBone(ParentBone);					// 0x10B59990 (-1 when not found / None)
			if (ParentIndex == INDEX_NONE)
			{
				if (!FName::SafeSuppressed((EName)767))
				{
					GLog->Logf((EName)767, TEXT("Invalid ParentBone for %s on mesh %s - setting to 'None'"), *GetName(), *SkelComp->SkeletalMesh->GetName());
				}
				ParentBone = NAME_None;
			}
			else
			{
				const FMatrix ParentTM = SkelComp->GetBoneMatrix(ParentIndex);			// 0x10B5D830, world space
				const FVector ParentPos(ParentTM.M[3][0], ParentTM.M[3][1], ParentTM.M[3][2]);
				bApplyRotation = TRUE;
				FVector NewPos = BoneTranslation + BoneWorld;
				FVector ToParent = ParentPos - NewPos;
				if (XYDistFromParentBone > 0.f)
				{
					FVector Flat(ToParent.X, ToParent.Y, 0.f);
					const FLOAT FlatSize = Flat.Size();									// 0x109F24C0
					if (FlatSize > XYDistFromParentBone)
					{
						const FLOAT FlatSq = ToParent.X * ToParent.X + ToParent.Y * ToParent.Y + 0.f * 0.f;
						const FLOAT Inv = 1.f / appSqrt(FlatSq);
						const FLOAT Scale = (3.f - ((Inv * FlatSq) * Inv)) * (Inv * 0.5f);
						const FVector FlatDir(Scale * Flat.X, Flat.Y * Scale, 0.f * Scale);
						const FLOAT Excess = FlatSize - XYDistFromParentBone;
						const FVector Move(FlatDir.X * Excess, FlatDir.Y * Excess, Excess * FlatDir.Z);
						BoneTranslation.X = BoneTranslation.X + Move.X;
						BoneTranslation.Y = Move.Y + BoneTranslation.Y;
						BoneTranslation.Z = Move.Z + BoneTranslation.Z;
						ToParent.X = ToParent.X - Move.X;
						ToParent.Y = ToParent.Y - Move.Y;
						ToParent.Z = ToParent.Z - Move.Z;
					}
				}
				const FLOAT ToParentSq = ToParent.X * ToParent.X + ToParent.Y * ToParent.Y + ToParent.Z * ToParent.Z;
				const FLOAT HalfDist = appSqrt(ToParentSq) * 0.5f;
				const FLOAT ParentFwdZ = ParentTM.Rotator().Vector().Z;					// 0x10A1A610, 0x10A1D7C0
				ToParent.Z = ToParent.Z - ParentFwdZ * HalfDist;
				if (ZDistFromParentBone > 0.f && ToParent.Z > ZDistFromParentBone)
				{
					BoneTranslation.Z = ToParent.Z - ZDistFromParentBone + BoneTranslation.Z;
				}
				FVector Aim;
				if (bOppositeFromParent)
				{
					const FVector Target(BoneTranslation.X + BoneWorld.X, BoneTranslation.Y + BoneWorld.Y, BoneTranslation.Z + BoneWorld.Z);
					Aim = Target - ParentPos;
				}
				else
				{
					const FVector Target(BoneWorld.X + BoneTranslation.X, BoneTranslation.Y + BoneWorld.Y, BoneTranslation.Z + BoneWorld.Z);
					Aim = ParentPos - Target;
				}
				BoneRotation = Aim.Rotation();											// 0x10A19BE0
			}
		}
		else
		{
			bApplyRotation = FALSE;
		}
	}
	Super::CalculateNewBoneTransforms(BoneIndex, SkelComp, OutBoneTransforms);
}

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_LockRotation
-----------------------------------------------------------------------------*/

// 0x11215E20  vtable +280 (slot 70) = GetAffectedBones. Only the bone itself (stdcall in the exe: `this` unused).
void UHuxleySkelControl_LockRotation::GetAffectedBones(INT BoneIndex, USkeletalMeshComponent* SkelComp, TArray<INT>& OutBoneIndices)
{
	OutBoneIndices.AddItem(BoneIndex);
}

// 0x11215E60  vtable +284 (slot 71) = CalculateNewBoneTransforms. Clamps the bone's rotation, in the frame given by
//   LockRotationSpace (+0xB8) / RotationSpaceBoneName (+0xBC), towards LockRotation (+0xA0) by at most MaxDelta (+0xAC) per axis.
//   0x10B5ECE0 = USkeletalMeshComponent::CalcComponentToFrameMatrix (490 name).
void UHuxleySkelControl_LockRotation::CalculateNewBoneTransforms(INT BoneIndex, USkeletalMeshComponent* SkelComp, TArray<FMatrix>& OutBoneTransforms)
{
	if (SkelComp->GetOwner())															// SkelComp+0x54
	{
		FMatrix FrameTM = SkelComp->CalcComponentToFrameMatrix(BoneIndex, LockRotationSpace, RotationSpaceBoneName);
		const FMatrix& BoneSpace = SkelComp->SpaceBases(BoneIndex);
		FrameTM.M[3][0] = 0.f;
		FrameTM.M[3][1] = 0.f;
		FrameTM.M[3][2] = 0.f;
		const FMatrix InFrame = BoneSpace * FrameTM;									// 0x10956CE0
		FRotator Rot = InFrame.Rotator();												// 0x10A1A610
		if (bLockPitch)
		{
			Rot.Pitch = HxFixedTurn(Rot.Pitch, LockRotation.Pitch, MaxDelta.Pitch);
		}
		if (bLockYaw)
		{
			Rot.Yaw = HxFixedTurn(Rot.Yaw, LockRotation.Yaw, MaxDelta.Yaw);
		}
		if (bLockRoll)
		{
			Rot.Roll = HxFixedTurn(Rot.Roll, LockRotation.Roll, MaxDelta.Roll);
		}
		const FMatrix LockedTM = FRotationMatrix(Rot);									// 0x10957170
		const FMatrix InverseFrame = FrameTM.Inverse();									// 0x10957040 = D3DXMatrixInverse
		FMatrix Result = LockedTM * InverseFrame;
		Result.M[3][0] = BoneSpace.M[3][0];
		Result.M[3][1] = BoneSpace.M[3][1];
		Result.M[3][2] = BoneSpace.M[3][2];
		OutBoneTransforms.AddItem(Result);
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_TankTread
-----------------------------------------------------------------------------*/

// 0x112160E0  vtable +280 (slot 70) = GetAffectedBones: the tread bone, unless the control is dormant (+0xCC bit 1).
void UHuxleySkelControl_TankTread::GetAffectedBones(INT BoneIndex, USkeletalMeshComponent* SkelComp, TArray<INT>& OutBoneIndices)
{
	if (!bDormant)
	{
		OutBoneIndices.AddItem(BoneIndex);
	}
}

// 0x11216020  vtable +284 (slot 71) = CalculateNewBoneTransforms: the bone's component-space matrix, lifted by Adjustment + 2.0
//   once the control has been initialised (the "+ 0.0" on X and Y is in the exe's arithmetic and is kept).
void UHuxleySkelControl_TankTread::CalculateNewBoneTransforms(INT BoneIndex, USkeletalMeshComponent* SkelComp, TArray<FMatrix>& OutBoneTransforms)
{
	FMatrix BoneTM = SkelComp->SpaceBases(BoneIndex);
	if (bInitialized)
	{
		const FLOAT Lift = Adjustment + 2.f;											// Adjustment +0xC4
		BoneTM.M[3][0] = BoneTM.M[3][0] + 0.f;
		BoneTM.M[3][1] = BoneTM.M[3][1] + 0.f;
		BoneTM.M[3][2] = BoneTM.M[3][2] + Lift;
	}
	OutBoneTransforms.AddItem(BoneTM);
}

/*-----------------------------------------------------------------------------
	AHuxleyVehicle
-----------------------------------------------------------------------------*/

// 0x112164E0  vtable +444 (slot 111) = AActor::TickSpecial override (Super = 0x10AF0A60, APawn's).
//   (IDA: __userpurge, this = ecx, DeltaSeconds on the stack.) Flags dword 1 at +0x554 (bFrontalCollision bit 24,
//   bFrontalCollisionWithFixed 25, bEjectPassengersWhenFlipped 10), dword 2 at +0x558 (bTakeWaterDamageWhileDriving 1, bDeadVehicle 4,
//   bIsBurning 6, bIsScraping 7, bIsInDestroyablePenetration 12). ASVehicle flags +0x450: bVehicleOnGround 3, bIsInverted 5,
//   bWasChassisTouchingGroundLastTick 7, bCanFlip 8.
void AHuxleyVehicle::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds);
	bFrontalCollision = FALSE;
	bFrontalCollisionWithFixed = FALSE;

	// Destroy the vehicle after it has been inside a destroyable penetration for too long.
	if (bIsInDestroyablePenetration)
	{
		TimeInDestroyablePenetration = TimeInDestroyablePenetration + DeltaSeconds;
	}
	else
	{
		TimeInDestroyablePenetration = 0.f;
	}
	bIsInDestroyablePenetration = FALSE;
	if (TimeInDestroyablePenetration >= DestroyOnPenetrationDuration)
	{
		eventRBPenetrationDestroy();
		if (bDeleteMe || Health < 0)
		{
			return;
		}
	}

	// Damage overlay fade (OverLayIntensity +0xB00, OverLayTime +0xB04, RepOverLayTime +0xB08).
	if (OverLayTime > 0.0099999998f)
	{
		const FLOAT NewTime = OverLayTime - DeltaSeconds;
		OverLayTime = NewTime;
		if (RepOverLayTime - NewTime > 0.5f)
		{
			bNetDirty = TRUE;															// AActor flags +0x84 bit 7
			RepOverLayTime = NewTime;
		}
	}
	if (OverLayTime != 0.f)
	{
		if (OverLayTime <= 0.0099999998f)
		{
			bNetDirty = TRUE;
			OverLayIntensity = 0.f;
			OverLayTime = 0.f;
			RepOverLayTime = 0.f;
		}
		for (INT i = 0; i < Mesh->Materials.Num(); i++)
		{
			if (i < Mesh->Materials.Num())
			{
				UMaterialInstanceConstant* MIC = Cast<UMaterialInstanceConstant>(Mesh->Materials(i));
				if (MIC)
				{
					const FLOAT Overlay = OverLayIntensity * OverLayTime * OverLayTime;
					MIC->SetVectorParameterValue(FName(TEXT("Dmg_Overlay")), FLinearColor(Overlay, Overlay * 0.5f, 0.f, 0.f));		// vtable +388
				}
			}
		}
	}

	if (WorldInfo->NetMode != NM_DedicatedServer)
	{
		if (bDeadVehicle)
		{
			// Burnt-out vehicle: run the burn-out values down and hide it when the burn is over.
			if (bIsBurning)
			{
				if (BurnOutMaterialInstances.Num() > 0)
				{
					RemainingBurn = RemainingBurn - DeltaSeconds;
					INT i = 0;
					do
					{
						BurnOutMaterialInstances(i).CurrValue = BurnOutMaterialInstances(i).CurrValue - DeltaSeconds;
						if (RemainingBurn <= 0.f)
						{
							SetHidden(TRUE);										// 0x10B101B0
						}
						++i;
					}
					while (i < BurnOutMaterialInstances.Num());
				}
			}
			return;
		}

		if (bVehicleOnGround)
		{
			// Tire audio / wheel effects: only when a local player's view target is within MaxWheelEffectDistSq (+0x74C).
			UBOOL bViewerNear = FALSE;
			for (INT PlayerIndex = 0; PlayerIndex < GEngine->GamePlayers.Num(); PlayerIndex++)
			{
				ULocalPlayer* LP = GEngine->GamePlayers(PlayerIndex);
				if (LP && LP->Actor && LP->Actor->ViewTarget)							// LP+0x48, PC+0x300
				{
					AActor* ViewTarget = LP->Actor->ViewTarget;
					const FVector Offset(Location.X - ViewTarget->Location.X, Location.Y - ViewTarget->Location.Y, Location.Z - ViewTarget->Location.Z);
					const FLOAT DistSq = Offset.X * Offset.X + Offset.Y * Offset.Y + Offset.Z * Offset.Z;
					if (MaxWheelEffectDistSq > DistSq)
					{
						bViewerNear = TRUE;
						break;
					}
				}
			}
			UBOOL bHandled = FALSE;			// TRUE once the near-viewer path has run (the others only stop the audio)
			if (!bViewerNear || (TireAudioComp == NULL && WheelParticleEffects.Num() <= 0))
			{
				if (TireAudioComp)
				{
					TireAudioComp->Stop();												// 0x10B06140
				}
			}
			else
			{
				const FLOAT Speed2D = appSqrt(Velocity.Y * Velocity.Y + Velocity.X * Velocity.X);
				if (Speed2D <= 10.f)
				{
					if (TireAudioComp)
					{
						TireAudioComp->Stop();
					}
				}
				else
				{
					bHandled = TRUE;
					FCheckResult Hit(1.f);
					FVector TraceStart = Location;
					if (CylinderComponent)												// +0x35C: CollisionHeight +0x1C8, Translation.Z +0x198
					{
						TraceStart.Z = TraceStart.Z - (CylinderComponent->CollisionHeight - CylinderComponent->Translation.Z);
					}
					FVector TraceEnd(TraceStart.X, TraceStart.Y, TraceStart.Z - 32.f);
					FVector TraceExtent(0.f, 0.f, 0.f);
					GWorld->SingleLineCheck(Hit, this, TraceEnd, TraceStart, 43142, TraceExtent);		// 43142 = 0xA886, 3240 trace flags
					FName TireMaterial(NAME_None);
					if (Hit.Actor)
					{
						APhysicsVolume* HitVolume = Cast<APhysicsVolume>(Hit.Actor);			// 0x10B763B0
						if (HitVolume && HitVolume->bWaterVolume)								// flags +0x20C bit 10
						{
							TireMaterial = WaterEffectType;									// +0x750
						}
						else
						{
							// (0x10BBF0D0, a Hit.PhysMaterial / Material lookup whose result is never read, is dropped.)
							if (Hit.Material)
							{
#if RECOMP_ENGINE_3240
								// Material vtable +308 (slot 77) = GetMaterial(Platform); UMaterial::PhysMaterial +0x50; UPhysicalMaterial +0x8C
								// = PhysicalMaterialProperty (3240 layout).
								UMaterial* BaseMaterial = Hit.Material->GetMaterial();
								if (BaseMaterial && BaseMaterial->PhysMaterial)
								{
									UHuxleyPhysicalMaterialProperty* Property = Cast<UHuxleyPhysicalMaterialProperty>(BaseMaterial->PhysMaterial->PhysicalMaterialProperty);	// 0x1120FF00
									if (Property && Property->MaterialType != NAME_None)			// +0x44
									{
										TireMaterial = Property->MaterialType;
									}
								}
#endif
							}
						}
					}
					if (TireMaterial != CurrentTireMaterial)
					{
						if (TireAudioComp)
						{
							if (TireAudioComp->bWasPlaying)
							{
								TireAudioComp->FadeOut(0.30000001f, 0.f);					// 0x10B069B0
							}
							TireAudioComp = NULL;
						}
						if (TireSoundList.Num() > 0)
						{
							USoundCue* TireSound = NULL;
							if (TireMaterial == NAME_None)
							{
								TireSound = TireSoundList(0).Sound;							// FMaterialSoundEffect.Sound +8
							}
							else
							{
								for (INT i = 0; i < TireSoundList.Num(); i++)
								{
									if (TireSoundList(i).MaterialType == TireMaterial)
									{
										TireSound = TireSoundList(i).Sound;
										break;
									}
								}
							}
							if (TireSound)
							{
								// 0x10BB5300 = AActor::CreateAudioComponent(Sound, bPlay=0, bStopWhenOwnerDestroyed=1, bUseLocation=0, Location, bAttachToSelf=1)
								TireAudioComp = CreateAudioComponent(TireSound, FALSE, TRUE, FALSE, TraceStart, TRUE);
								if (TireAudioComp)
								{
									TireAudioComp->Play();									// 0x10B081B0
								}
							}
						}
						CurrentTireMaterial = TireMaterial;								// +0x7F4
					}
					if (WheelParticleEffects.Num() > 0 && Hit.Time < 1.f)
					{
						INT EffectIndex = 0;
						if (TireMaterial != NAME_None)
						{
							for (INT i = 0; i < WheelParticleEffects.Num(); i++)
							{
								if (WheelParticleEffects(i).MaterialType == TireMaterial)
								{
									EffectIndex = i;
									break;
								}
							}
						}
						for (INT i = 0; i < Wheels.Num(); i++)
						{
							UHuxleyVehicleWheel* HuxleyWheel = Cast<UHuxleyVehicleWheel>(Wheels(i));		// 0x11216170
							if (HuxleyWheel && HuxleyWheel->bUseMaterialSpecificEffects && HuxleyWheel->WheelParticleComp)	// +0x11C bit 0, +0x110
							{
								UParticleSystem* Template = WheelParticleEffects(EffectIndex).ParticleTemplate;			// +8
								if (HuxleyWheel->WheelParticleComp->Template != Template)
								{
									HuxleyWheel->eventSetParticleEffect(this, Template);		// 0x1120B3F0
								}
							}
						}
					}
					if (TireAudioComp)
					{
						if (!TireAudioComp->bWasPlaying)
						{
							TireAudioComp->Play();
						}
						TireAudioComp->AdjustVolume(0.1f, Min(Speed2D / (AirSpeed * 0.1000000014901161f), 1.f));	// 0x10B00660; AirSpeed +0x268
						TireAudioComp->PitchMultiplier = Speed2D / AirSpeed * 1.25f + 0.5f;						// +0x140
					}
				}
			}
			(void)bHandled;
		}

		// Wheel particle systems follow the spin direction of each wheel.
		for (INT i = 0; i < Wheels.Num(); i++)
		{
			if (Wheels(i))
			{
				UHuxleyVehicleWheel* HuxleyWheel = Cast<UHuxleyVehicleWheel>(Wheels(i));
				if (HuxleyWheel)
				{
					UParticleSystemComponent* WheelComp = HuxleyWheel->WheelParticleComp;
					if (WheelComp)
					{
						const FLOAT SpinDir = HuxleyWheel->EffectDesiredSpinDir;			// +0x124
						if (SpinDir != 0.f && (HuxleyWheel->SpinVel / SpinDir > 0.f) != WheelComp->bIsActive)		// SpinVel +0xBC
						{
							if (HuxleyWheel->SpinVel / SpinDir <= 0.f)
							{
								WheelComp->ActivateSystem();								// 0x10D85A80 (exe: ratio <= 0 calls this one; see NOTES 5)
							}
							else
							{
								WheelComp->DeactivateSystem();							// 0x10D79F50
							}
						}
					}
				}
			}
		}
	}

	if (Role == ROLE_Authority)
	{
		// Bots tracking this vehicle record where it is going.
		if (Trackers.Num() > 0)
		{
			const FVector TargetLoc = GetTargetLocation(NULL);					// vtable +320 (3240 takes a second argument bRequestAlternateLoc = FALSE, absent in 490)
			FEnemyPosition Sample;
			Sample.Position = TargetLoc;
			Sample.Velocity.X = Velocity.X;
			Sample.Velocity.Y = Velocity.Y;
			Sample.Velocity.Z = Velocity.Z;
			Sample.Time = WorldInfo->TimeSeconds;
			for (INT i = 0; i < Trackers.Num(); i++)
			{
				AHuxleyBot* Tracker = Trackers(i);
				if (Tracker && !Tracker->bDeleteMe && Tracker->CurrentlyTrackedEnemy == this)		// bot +0x508
				{
					Tracker->SavedPositions.AddItem(Sample);							// bot +0x518, 28-byte items
				}
				else
				{
					Trackers.Remove(i--);												// 0x11210E80
				}
			}
		}

		UBOOL bContinue = TRUE;
		if (PhysicsVolume && PhysicsVolume->bWaterVolume)
		{
			if (!(WaterDamage <= 0.f || (Driver && !bTakeWaterDamageWhileDriving)))
			{
				AccumulatedWaterDamage = WaterDamage * DeltaSeconds + AccumulatedWaterDamage;
				if (AccumulatedWaterDamage >= 2.f)
				{
					// FMemMark Mark(GMem) is the pair of reads of dword_1239AB58/64 and the 0x10A20C00 pop.
					FMemMark Mark(GMem);
					UBOOL bInWater = FALSE;
					const FVector PointLoc = GetTargetLocation(NULL);
					FCheckResult* Link = GWorld->Hash->ActorPointCheck(GMem, PointLoc, FVector(0.f, 0.f, 0.f), 0x8000);	// vtable +20
					for (; Link; Link = Link->GetNext())
					{
						APhysicsVolume* WaterVolume = Cast<APhysicsVolume>(Link->Actor);
						if (WaterVolume && WaterVolume->bWaterVolume)
						{
							bInWater = TRUE;
							break;
						}
					}
					Mark.Pop();
					if (bInWater)
					{
						eventTakeWaterDamage();
					}
					else
					{
						AccumulatedWaterDamage = 0.f;
					}
				}
				bContinue = !bDeleteMe;		// LABEL_155: the exe returns here when the water damage event destroyed the vehicle
			}
		}
		if (!bContinue)
		{
			return;
		}

		if (bContinue)
		{
			// Upside down on its chassis: scraping sound, ejecting the passengers and taking damage.
			if (bIsInverted && bWasChassisTouchingGroundLastTick)
			{
				const FLOAT SinceCheck = WorldInfo->TimeSeconds - LastCheckUpsideDownTime;
				if (SinceCheck > 0.5f)
				{
					if (SinceCheck > 1.f && bIsScraping && ScrapeSound)
					{
						ScrapeSound->Stop();
						bIsScraping = FALSE;
					}
					if (bEjectPassengersWhenFlipped)
					{
						FlippedCount = FlippedCount + 1.f;
						if (FlippedCount > 2.f)
						{
							if (Driver)
							{
								eventDriverLeave(TRUE);									// name 0x123D8038 = Engine "DriverLeave"(bool); wrapper 0x1120AEC0
							}
							for (INT i = 0; i < Seats.Num(); i++)
							{
								AVehicle* SeatPawn = Seats(i).SeatPawn;
								if (SeatPawn)
								{
									SeatPawn->eventDriverLeave(TRUE);
								}
							}
							FlippedCount = 0.f;
						}
						LastCheckUpsideDownTime = WorldInfo->TimeSeconds;
					}
				}
				if (!bCanFlip)
				{
					if (Driver)
					{
						AccruedFireDamage = OccupiedUpsideDownDamagePerSec * DeltaSeconds + AccruedFireDamage;
					}
					else
					{
						AccruedFireDamage = UpsideDownDamagePerSec * DeltaSeconds + AccruedFireDamage;
					}
				}
			}
			else
			{
				if (ScrapeSound)
				{
					if (!bWasChassisTouchingGroundLastTick
						|| (Velocity.Y * Velocity.Y + Velocity.X * Velocity.X + Velocity.Z * Velocity.Z) <= 200000.f
						|| WorldInfo->TimeSeconds - LastCollisionSoundTime <= CollisionIntervalSecs)
					{
						if (bIsScraping)
						{
							ScrapeSound->Stop();
							bIsScraping = FALSE;
						}
					}
					else if (!bIsScraping)
					{
						ScrapeSound->Play();
						bIsScraping = TRUE;
					}
				}
				FlippedCount = 0.f;
			}

			// Abandoned vehicles get CheckReset on the tick that crosses ResetTime.
			UBOOL bAlive = TRUE;
			if (!Controller)
			{
				const FLOAT Now = WorldInfo->TimeSeconds;
				if (!(ResetTime <= Now - DeltaSeconds) && !(Now < ResetTime))
				{
					eventCheckReset();
					bAlive = !bDeleteMe;
				}
			}
			if (!bAlive)
			{
				return;
			}

			// Warn bots in front of a fast vehicle (run-over warning).
			if (WorldInfo->TimeSeconds - LastRunOverWarningTime > 0.5f)
			{
				const FLOAT SpeedSq = Velocity.Y * Velocity.Y + Velocity.X * Velocity.X + Velocity.Z * Velocity.Z;
				if (SpeedSq > MinRunOverSpeed * MinRunOverSpeed)
				{
					const FVector VelDir = HxSafeNormal(Velocity, Velocity.Y * Velocity.Y + Velocity.X * Velocity.X + Velocity.Z * Velocity.Z);
					const FLOAT Range = SpeedSq + SpeedSq;
					for (AController* C = WorldInfo->ControllerList; C; C = C->NextController)
					{
						if (C != Controller && C->Pawn && C->PlayerReplicationInfo)
						{
							APawn* OtherPawn = C->Pawn->IsA(AVehicle::StaticClass()) ? NULL : C->Pawn;	// PORT3240: retail 0x11217538-0x1121757E skips pawns that are vehicles (class getter 0x10B23D20 = Vehicle); was Cast<APawn>, which always passed
							if (OtherPawn)
							{
								const FVector ToPawn(OtherPawn->Location.X - Location.X, OtherPawn->Location.Y - Location.Y, OtherPawn->Location.Z - Location.Z);
								const FLOAT DistSq = ToPawn.Y * ToPawn.Y + ToPawn.X * ToPawn.X + ToPawn.Z * ToPawn.Z;
								if (Range > DistSq)
								{
									AHuxleyBot* Bot = Cast<AHuxleyBot>(C);				// 0x111AF1A0
									if (Bot)
									{
										const FVector ToPawnDir = HxSafeNormal(ToPawn, DistSq);
										const FLOAT Aim = ToPawnDir.Y * VelDir.Y + ToPawnDir.X * VelDir.X + ToPawnDir.Z * VelDir.Z;
										if (Aim > MinRunOverWarningAim)
										{
											Bot->eventReceiveRunOverWarning(this, appSqrt(SpeedSq), VelDir);		// 0x1120AF30
										}
									}
								}
							}
						}
					}
					LastRunOverWarningTime = WorldInfo->TimeSeconds;
				}
			}

			// Burning below the fire threshold, unless somebody is sitting in the vehicle.
#if RECOMP_ENGINE_3240
			const UBOOL bBelowFireThreshold = FireDamageThreshold > (DOUBLE)Health / (DOUBLE)HealthMax;		// APawn::HealthMax +0x2B8 (3240 only)
#else
			const UBOOL bBelowFireThreshold = FALSE;		// ENGINE GAP: the 490 APawn has no HealthMax
#endif
			if (bBelowFireThreshold)
			{
				UBOOL bOccupied = FALSE;
				for (INT i = 0; i < Seats.Num(); i++)
				{
					if (Seats(i).SeatPawn && Seats(i).SeatPawn->Controller)
					{
						bOccupied = TRUE;
						break;
					}
				}
				if (!bOccupied)
				{
					AccruedFireDamage = FireDamagePerSec * DeltaSeconds + AccruedFireDamage;
				}
			}
		}
	}

	if (AccruedFireDamage <= 1.f || (eventTakeFireDamage(), !bDeleteMe))
	{
		if (Controller && (Role == ROLE_Authority || IsLocallyControlled()))				// 0x10B69910
		{
			if (Driver)
			{
				AHuxleyPawn* HuxleyDriver = Cast<AHuxleyPawn>(Driver);						// 0x11233B80
				if (HuxleyDriver && !HuxleyDriver->bFixedView)							// +0x3B4 bit 0
				{
					SetSeatWeaponRotation(0, Controller->Rotation);						// vtable +1120 = 0x1121CBA0
				}
			}
		}
		if (WorldInfo->NetMode != NM_DedicatedServer)
		{
			// Turret motion sounds, one pair per seat.
			for (INT SeatIndex = 0; SeatIndex < Seats.Num(); SeatIndex++)
			{
				FVehicleSeat& Seat = Seats(SeatIndex);
				UAudioComponent* MotionAudio;
				UAudioComponent* MotionStopAudio;
				if (Driver && Driver->Controller && Driver->Controller->IsLocalPlayerController() && Seat.SeatMotionAudio_FP)		// vtable +792
				{
					MotionAudio = Seat.SeatMotionAudio_FP;
					MotionStopAudio = Seat.SeatMotionStopAudio_FP;
				}
				else
				{
					MotionAudio = Seat.SeatMotionAudio;
					MotionStopAudio = Seat.SeatMotionStopAudio;
				}
				if (MotionAudio == NULL)
				{
					continue;
				}
				const FRotator NewRot = SeatWeaponRotation(SeatIndex, FRotator(0, 0, 0), TRUE);			// vtable +1068
				const FVector OldDir = Seat.LastWeaponRotation.Vector();							// 0x10A1D7C0
				const FVector NewDir = NewRot.Vector();
				const FVector DirDelta(NewDir.X - OldDir.X, NewDir.Y - OldDir.Y, NewDir.Z - OldDir.Z);
				const FLOAT Moved = appSqrt(DirDelta.Y * DirDelta.Y + DirDelta.X * DirDelta.X + DirDelta.Z * DirDelta.Z);
				UBOOL bAnyControlMoving = FALSE;
				for (INT i = 0; i < Seat.TurretControllers.Num(); i++)
				{
					if (Seat.TurretControllers(i)->bIsInMotion)									// +0xCC bit 8
					{
						bAnyControlMoving = TRUE;
						break;
					}
				}
				UBOOL bPlayMotion = TRUE;
				UAudioComponent* StopCandidate = NULL;
				if (!bAnyControlMoving && !(Moved > 0.2000000029802322f))
				{
					bPlayMotion = FALSE;
					if (MotionAudio->bWasPlaying && MotionAudio->PlaybackTime > TurretSoundCutoffThreshhold)			// +0xBC, +0xA7C
					{
						MotionAudio->Stop();
						if (Seat.SeatMotionAudio_FP)
						{
							Seat.SeatMotionAudio_FP->Stop();
						}
						StopCandidate = MotionStopAudio;
					}
				}
				if (bPlayMotion)
				{
					if (!MotionAudio->bWasPlaying)
					{
						MotionAudio->Play();
					}
				}
				else if (StopCandidate && !StopCandidate->bWasPlaying)
				{
					StopCandidate->Play();
				}
				Seat.LastWeaponRotation = NewRot;												// +0x70
			}
		}
	}
}

#endif // RECOMP_PENDING_DECLS
