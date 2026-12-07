// HuxleyVehicle_01.cpp - huxleyvehicle.cpp reconstruction, slice 01 (idx 1-41, 0x1120D6E0 - 0x1120FEA0, huxleyvehicle.c lines 1-1766).
// 35 of the 41 functions are real source (one of them, IsSeatControllerReplicationViewer, lives inside its exec thunk in the exe);
// the others (Cast<> templates, TArray operator(), the SpawnPoolBase static-config-name stub) are generated and only listed in
// HuxleyVehicle_01.NOTES.md.
//
// Engine members are named after the reference headers (package 490); every exe offset used (3240 layout) is given in a
// comment as "+0x.." and was checked against recomp\Inc\EngineLayouts3240.txt (see NOTES section 3).
// Float code keeps the exe's operation order; the exe is built with mixed SSE/x87 so intermediates that Hex-Rays shows as
// double (a "* 182.0444" or "* 0.95" literal) are kept as double expressions here.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"

// Raw access for exe members whose generated/reference name is unsure (bit position or class layout differs).
#define HXV_BYTE_AT(P, Off)	(*(BYTE*)((BYTE*)(P) + (Off)))

// Raw seat access without TArray's bounds check (the exe indexes Seats unchecked: 348-byte elements, data pointer first).
#define HXV_SEAT(Vehicle, Index)	(((FVehicleSeat*)(Vehicle)->Seats.GetData())[(Index)])

// ANavigationPoint vtable slot 207 (+828): base implementation 0x10B1D5A0 returns FALSE. Name unknown, called by
// AHuxleyVehicle::ReachThresholdTest. thiscall through the vtable.
// It IS ANavigationPoint::GetAPickupFactory (retail: base 0x10B1D5A0 returns NULL, APickupFactory 0x10B1DC50 returns this);
// our engine's vtable has it at slot 205 (slot 207 is AddForcedSpecs), so this is a named call.
static FORCEINLINE UBOOL HxCallNavSlot207(ANavigationPoint* Nav)
{
	return Nav->GetAPickupFactory() != NULL;
}

/*-----------------------------------------------------------------------------
	UHuxleyVehicleSimHover
-----------------------------------------------------------------------------*/

// The two slot-141 (physRigidBody) overrides below need `virtual void physRigidBody(FLOAT)` in AHuxleyVehicle / AHuxleyCityPersonalVehicle,
// which HuxleyVehicle_01.decls now declares (it used to say TickSpecial, a wrong name for slot 141: the real TickSpecial is slot 111,
// HuxleyVehicle_03/04). The generated Inc header only has it after the next regen; set this to 1 (or build with
// -DHX_VEHICLE_PHYSRIGIDBODY_DECLARED=1) once regen.cmd has run.
#ifndef HX_VEHICLE_PHYSRIGIDBODY_DECLARED
#define HX_VEHICLE_PHYSRIGIDBODY_DECLARED 1
#endif

#if RECOMP_PENDING_DECLS

// 0x1120D6E0  slot 91 (+364)  the vehicle's X/Y/Z axes; when bCanClimbSlopes is set and the vehicle is on the ground the axes are
// flattened onto the plane given by the summed contact normals of the wheels that touch the ground.
void UHuxleyVehicleSimHover::GetVehicleAxes(ASVehicle* Vehicle, FVector& OutX, FVector& OutY, FVector& OutZ)
{
	const FRotationMatrix Matrix(Vehicle->Rotation);			// 0x10957170, Rotation at +0xF8
	OutX = FVector(Matrix.M[0][0], Matrix.M[0][1], Matrix.M[0][2]);
	OutY = FVector(Matrix.M[1][0], Matrix.M[1][1], Matrix.M[1][2]);
	OutZ = FVector(Matrix.M[2][0], Matrix.M[2][1], Matrix.M[2][2]);

	if (bCanClimbSlopes && Vehicle->bVehicleOnGround)			// +0x140 bit 4, ASVehicle +0x450 bit 3
	{
		FVector Normal(0.f, 0.f, 0.f);
		for (INT WheelIndex = 0; WheelIndex < Vehicle->Wheels.Num(); WheelIndex++)
		{
			USVehicleWheel* vw = Vehicle->Wheels(WheelIndex);
			check(vw);					// ".\Src\HuxleyVehicle.cpp" line 160
			check(vw->WheelShape);		// line 162
			if (vw->bWheelOnGround)		// USVehicleWheel +0x60 bit 5 (0x20)
			{
				Normal.X = Normal.X + vw->ContactNormal.X;	// +0xC8
				Normal.Y = vw->ContactNormal.Y + Normal.Y;
				Normal.Z = vw->ContactNormal.Z + Normal.Z;
			}
		}

		if (Normal.X != 0.f || Normal.Y != 0.f || Normal.Z != 0.f)
		{
			Normal.Normalize(1.e-8f);		// 0x10A196F0, in place (the decompile loses its `this`)

			// remove the part of each axis along the normal; the dot products are summed in the exe's order
			const FLOAT DotX = OutX.Z * Normal.Z + OutX.Y * Normal.Y + OutX.X * Normal.X;
			OutX.X = OutX.X - Normal.X * DotX;
			OutX.Y = OutX.Y - Normal.Y * DotX;
			OutX.Z = OutX.Z - DotX * Normal.Z;

			const FLOAT DotY = OutY.X * Normal.X + OutY.Y * Normal.Y + OutY.Z * Normal.Z;
			OutY.X = OutY.X - Normal.X * DotY;
			OutY.Y = OutY.Y - Normal.Y * DotY;
			OutY.Z = OutY.Z - DotY * Normal.Z;

			const FLOAT DotZ = OutZ.X * Normal.X + OutZ.Y * Normal.Y + OutZ.Z * Normal.Z;
			OutZ.X = OutZ.X - Normal.X * DotZ;
			OutZ.Y = OutZ.Y - Normal.Y * DotZ;
			OutZ.Z = OutZ.Z - DotZ * Normal.Z;
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyVehicleSimHoverTank
-----------------------------------------------------------------------------*/

// 0x1120DAF0  slot 84 (+336)
void UHuxleyVehicleSimHoverTank::ProcessCarInput(ASVehicle* Vehicle)
{
	if (Vehicle->HasRelevantDriver())		// vtable +1004, base 0x10C01AD0 = Driver != NULL
	{
		Vehicle->OutputGas = Vehicle->Throttle;			// +0x4C0 = +0x3DC
		Vehicle->OutputSteering = Vehicle->Steering;	// +0x4C8 = +0x3D8
		Vehicle->OutputRise = Vehicle->Rise;			// +0x4CC = +0x3E0
		check(Vehicle->CollisionComponent);				// ".\Src\HuxleyVehicle.cpp" line 306
		Vehicle->CollisionComponent->WakeRigidBody();	// vtable +412, FName argument NAME_None
	}
	else
	{
		Vehicle->bOutputHandbrake = TRUE;				// +0x450 |= 0x800
		Vehicle->OutputBrake = 1.f;						// +0x4BC
		Vehicle->OutputGas = 0.f;
	}

	if (Vehicle->IsHumanControlled())					// PORT3240: retail 0x1120DBD5 calls 0x10B698E0 = APawn::IsHumanControlled (Controller && Controller->GetAPlayerController())
	{
		Vehicle->DriverViewPitch = Vehicle->Controller->Rotation.Pitch;		// +0x4E8 = Controller +0xF8
		Vehicle->DriverViewYaw = Vehicle->Controller->Rotation.Yaw;			// +0x4EC = Controller +0xFC
	}
	else
	{
		Vehicle->DriverViewPitch = Vehicle->Rotation.Pitch;
		Vehicle->DriverViewYaw = Vehicle->Rotation.Yaw;
	}
}

// 0x1120DC20  slot 88 (+352)  speed as a fraction of MaxSpeed, scaled to 10000
FLOAT UHuxleyVehicleSimHoverTank::GetEngineOutput(ASVehicle* Vehicle)
{
	const FLOAT SpeedSq = Vehicle->Velocity.Y * Vehicle->Velocity.Y + Vehicle->Velocity.X * Vehicle->Velocity.X + Vehicle->Velocity.Z * Vehicle->Velocity.Z;
	const FLOAT Speed = (FLOAT)sqrt((DOUBLE)SpeedSq);
	return (FLOAT)(Speed / Vehicle->MaxSpeed * 10000.0);		// MaxSpeed +0x470
}

// 0x1120DC80  slot 89 (+356)  braking force opposing the velocity; the strength relaxes towards StabilizationForceMultiplier and
// is boosted while the vehicle keeps moving along its previous velocity. Remembers the velocity for the next call.
FVector UHuxleyVehicleSimHoverTank::GetStabilizationForce(ASVehicle* Vehicle, FLOAT DeltaTime, UBOOL bApply)
{
	FVector Result;
	const FLOAT VelX = Vehicle->Velocity.X;
	const FLOAT VelY = Vehicle->Velocity.Y;
	const FLOAT VelZ = Vehicle->Velocity.Z;
	FLOAT MinAlongSq = 0.f;

	if (bApply)
	{
		const DOUBLE Dt = DeltaTime;
		FLOAT Blend = (FLOAT)(1.0 - (Dt + Dt));
		if (Blend <= 0.f)
		{
			Blend = 0.f;
		}
		const FLOAT Relaxed = (CurrentStabilizationMultiplier - StabilizationForceMultiplier) * Blend + StabilizationForceMultiplier;
		CurrentStabilizationMultiplier = Relaxed;

		const FLOAT OldSpeedSq = OldVelocity.Y * OldVelocity.Y + OldVelocity.X * OldVelocity.X + OldVelocity.Z * OldVelocity.Z;
		const FLOAT Threshold = (FLOAT)(OldSpeedSq * (1.0 - Dt));
		if (Threshold > 0.f)
		{
			MinAlongSq = Threshold;
		}
		const FLOAT Along = OldVelocity.X * VelX + OldVelocity.Y * VelY + OldVelocity.Z * VelZ;
		if (Along > (DOUBLE)MinAlongSq)
		{
			CurrentStabilizationMultiplier = (FLOAT)((DOUBLE)Relaxed * (DeltaTime * 4.0 + 1.0));
		}

		const FLOAT Scale = (FLOAT)(CurrentStabilizationMultiplier * -1.0);
		Result.X = VelX * Scale;
		Result.Y = VelY * Scale;
		Result.Z = Scale * VelZ;
	}
	else
	{
		CurrentStabilizationMultiplier = StabilizationForceMultiplier;
		Result = FVector(0.f, 0.f, 0.f);
	}

	OldVelocity = FVector(VelX, VelY, VelZ);
	return Result;
}

// 0x1120DE30  slot 90 (+360)  torque that damps the yaw rate (angular velocity along the vehicle's up axis) with TurnDamping
FVector UHuxleyVehicleSimHoverTank::GetStabilizationTorque(ASVehicle* Vehicle, FLOAT DeltaTime, UBOOL bApply)
{
	const FRotationMatrix Matrix(Vehicle->Rotation);	// 0x10957170
	FRigidBodyState RBState;							// EXE QUIRK: the result of GetCurrentRBState (0x10BDFCA0) is ignored, so
	Vehicle->GetCurrentRBState(RBState);				// the state is uninitialised when the vehicle has no rigid body.
	const FVector Up(Matrix.M[2][0], Matrix.M[2][1], Matrix.M[2][2]);
	const FLOAT AngAlongUp = Up.Y * RBState.AngVel.Y + Up.X * RBState.AngVel.X + Up.Z * RBState.AngVel.Z;
	const FLOAT Damping = AngAlongUp * -1.f * TurnDamping;		// +0xAC
	return FVector(Up.X * Damping, Up.Y * Damping, Damping * Up.Z);
}

/*-----------------------------------------------------------------------------
	UHuxleyVehicleSimChopper / UHuxleyVehicleSimCityHover
-----------------------------------------------------------------------------*/

// 0x1120DEC0  slot 88 (+352)
FLOAT UHuxleyVehicleSimChopper::GetEngineOutput(ASVehicle* Vehicle)
{
	const FLOAT SpeedSq = Vehicle->Velocity.Y * Vehicle->Velocity.Y + Vehicle->Velocity.X * Vehicle->Velocity.X + Vehicle->Velocity.Z * Vehicle->Velocity.Z;
	const FLOAT Speed = (FLOAT)sqrt((DOUBLE)SpeedSq);
	return (FLOAT)(Speed / Vehicle->MaxSpeed * 5000.0);
}

// 0x1120EF20  slot 88 (+352)  (CityHover: identical to the Chopper's, kept as its own function in the exe)
FLOAT UHuxleyVehicleSimCityHover::GetEngineOutput(ASVehicle* Vehicle)
{
	const FLOAT SpeedSq = Vehicle->Velocity.Y * Vehicle->Velocity.Y + Vehicle->Velocity.X * Vehicle->Velocity.X + Vehicle->Velocity.Z * Vehicle->Velocity.Z;
	const FLOAT Speed = (FLOAT)sqrt((DOUBLE)SpeedSq);
	return (FLOAT)(Speed / Vehicle->MaxSpeed * 5000.0);
}

// 0x1120DF20  slot 89 (+356)  horizontal stabilisation: -Velocity.XY * StabilizationForceMultiplier (+0x120), zero Z
FVector UHuxleyVehicleSimChopper::GetStabilizationForce(ASVehicle* Vehicle, FLOAT DeltaTime, UBOOL bApply)
{
	FVector Result;
	const FLOAT VelX = Vehicle->Velocity.X;
	const FLOAT VelY = Vehicle->Velocity.Y;
	if (bApply)
	{
		const FLOAT Scale = -StabilizationForceMultiplier;
		Result.X = VelX * Scale;
		Result.Y = VelY * Scale;
		Result.Z = (FLOAT)(Scale * 0.0);
	}
	else
	{
		Result = FVector(0.f, 0.f, 0.f);
	}
	return Result;
}

// 0x1120DFA0  non-virtual  vertical stabilisation: (0, 0, -VerticalStabilizationForceMultiplier * Velocity.Z)
FVector UHuxleyVehicleSimChopper::GetVerticalStabilizationForce(ASVehicle* Vehicle, FLOAT DeltaTime, UBOOL bApply)
{
	FVector Result;
	const FLOAT VelZ = Vehicle->Velocity.Z;
	if (bApply)
	{
		const FLOAT Scale = -VerticalStabilizationForceMultiplier;	// +0x124
		const FLOAT Zero = (FLOAT)(0.0 * Scale);
		Result.X = Zero;
		Result.Y = Zero;
		Result.Z = Scale * VelZ;
	}
	else
	{
		Result = FVector(0.f, 0.f, 0.f);
	}
	return Result;
}

// 0x1120E010  slot 90 (+360)  yaw-rate damping torque (same shape as HoverTank's, TurnDamping is at +0xC0 here)
FVector UHuxleyVehicleSimChopper::GetStabilizationTorque(ASVehicle* Vehicle, FLOAT DeltaTime, UBOOL bApply)
{
	const FRotationMatrix Matrix(Vehicle->Rotation);
	FRigidBodyState RBState;							// EXE QUIRK: uninitialised if GetCurrentRBState fails (result ignored)
	Vehicle->GetCurrentRBState(RBState);
	const FVector Up(Matrix.M[2][0], Matrix.M[2][1], Matrix.M[2][2]);
	const FLOAT AngAlongUp = Up.Y * RBState.AngVel.Y + Up.X * RBState.AngVel.X + Up.Z * RBState.AngVel.Z;
	const FLOAT Damping = AngAlongUp * -1.f * TurnDamping;
	return FVector(Up.X * Damping, Up.Y * Damping, Damping * Up.Z);
}

// 0x1120EFF0  slot 84 (+336)  (CityHover and Hover inherit this one)
void UHuxleyVehicleSimChopper::ProcessCarInput(ASVehicle* Vehicle)
{
	if (Vehicle->HasRelevantDriver())
	{
		Vehicle->OutputGas = Vehicle->Throttle;
		Vehicle->OutputSteering = Vehicle->Steering;
		Vehicle->OutputRise = Vehicle->Rise;
		check(Vehicle->CollisionComponent);				// ".\Src\HuxleyVehicle.cpp" line 3308
		Vehicle->CollisionComponent->WakeRigidBody();
	}
	else
	{
		Vehicle->bOutputHandbrake = FALSE;				// &= ~0x800 (HoverTank sets it instead)
		Vehicle->OutputBrake = 1.f;
		Vehicle->OutputGas = 0.f;
		Vehicle->OutputSteering = 0.f;
	}

	if (Vehicle->Controller)
	{
		if (Vehicle->IsHumanControlled())		// PORT3240: retail 0x1120F0ED calls 0x10B698E0 = APawn::IsHumanControlled
		{
			Vehicle->DriverViewPitch = Vehicle->Controller->Rotation.Pitch;
			Vehicle->DriverViewYaw = Vehicle->Controller->Rotation.Yaw;
		}
		else
		{
			// remote driver: aim from the vehicle towards the controller's focal point (Controller +0x1F4, Location +0xEC)
			FVector ToFocus;
			ToFocus.Y = Vehicle->Controller->FocalPoint.Y - Vehicle->Location.Y;
			ToFocus.Z = Vehicle->Controller->FocalPoint.Z - Vehicle->Location.Z;
			ToFocus.X = Vehicle->Controller->FocalPoint.X - Vehicle->Location.X;
			const FRotator ViewRot = ToFocus.Rotation();	// 0x10A19BE0
			Vehicle->DriverViewPitch = ViewRot.Pitch;
			Vehicle->DriverViewYaw = ViewRot.Yaw;
		}
	}
	else
	{
		Vehicle->DriverViewPitch = Vehicle->Rotation.Pitch;
		Vehicle->DriverViewYaw = Vehicle->Rotation.Yaw;
	}
}

// 0x1120F1B0  slot 91 (+364)  the vehicle's axes (CityHover inherits)
void UHuxleyVehicleSimChopper::GetVehicleAxes(ASVehicle* Vehicle, FVector& OutX, FVector& OutY, FVector& OutZ)
{
	const FRotationMatrix Matrix(Vehicle->Rotation);
	OutX = FVector(Matrix.M[0][0], Matrix.M[0][1], Matrix.M[0][2]);
	OutY = FVector(Matrix.M[1][0], Matrix.M[1][1], Matrix.M[1][2]);
	OutZ = FVector(Matrix.M[2][0], Matrix.M[2][1], Matrix.M[2][2]);
}

/*-----------------------------------------------------------------------------
	AHuxleyVehicle
-----------------------------------------------------------------------------*/

// 0x1120E180  slot 226 (+904)  wide ground vehicles on a path: the reach threshold grows by how much the path's width exceeds the
// vehicle's collision radius; the down threshold always gets ExtraReachDownThreshold added.
UBOOL AHuxleyVehicle::ReachThresholdTest(const FVector& TestPosition, const FVector& Dest, AActor* GoalActor, FLOAT UpThresholdAdjust, FLOAT DownThresholdAdjust, FLOAT ThresholdAdjust)
{
	if (Physics == PHYS_RigidBody)				// +0x64 == 10
	{
		if (Controller != NULL && Controller->CurrentPath != NULL)	// Controller +0x230
		{
			ANavigationPoint* Nav = Cast<ANavigationPoint>(GoalActor);		// 0x10AD0930
			if (Nav != NULL)
			{
				if ((*(DWORD*)((BYTE*)Nav + 0x1FC) & 0x80000) == 0							// ANavigationPoint bit 19 (bMustTouchToReach in the layout)
					|| (*(DWORD*)((BYTE*)Nav + 0x80) & 0x40000) == 0							// AActor bCollideActors
					|| ((HXV_BYTE_AT(this, 0x1E8) & 2) == 0 && HxCallNavSlot207(Nav)))		// APawn bit 1 of +0x1E8 (bCanPickupInventory in the layout)
				{
					FLOAT PathRadius = (FLOAT)Controller->CurrentPath->CollisionRadius;		// UReachSpec +0x70
					if (Controller->NextRoutePath != NULL)									// Controller +0x234
					{
						PathRadius = Min<FLOAT>(PathRadius, (FLOAT)Controller->NextRoutePath->CollisionRadius);		// 0x10907960 = Min
					}
					const FLOAT CylinderRadius = CylinderComponent->CollisionRadius;		// +0x35C, +0x1CC
					if (PathRadius > (DOUBLE)CylinderRadius)
					{
						ThresholdAdjust = PathRadius - CylinderRadius + ThresholdAdjust;
					}
				}
			}
		}
	}
	return Super::ReachThresholdTest(TestPosition, Dest, GoalActor, UpThresholdAdjust, ExtraReachDownThreshold + DownThresholdAdjust, ThresholdAdjust);	// 0x10B6CF30
}

// 0x1120E2B0  slot 237 (+948)  empty, takes two stack arguments
void AHuxleyVehicle::InitForPathfinding(AActor* Goal, ANavigationPoint* EndAnchor)
{
}

// 0x1120E2C0  slot 261 (+1044)  ASVehicle::GetDampingForce override: a force along the (optionally Z-less) velocity direction whose
// size is |InForce| scaled by min(speed^2 / (AirSpeed*1.03)^2, 2).
FVector AHuxleyVehicle::GetDampingForce(const FVector& InForce)
{
	const FLOAT VelX = Velocity.X;
	const FLOAT VelY = Velocity.Y;
	FLOAT VelZ = Velocity.Z;
	if ((HXV_BYTE_AT(this, 0x558 + 3) & 0x08) != 0													// bNoZDamping (+0x558 bit 27)
		|| ((HXV_BYTE_AT(this, 0x558 + 3) & 0x04) != 0 && !HasWheelsOnGround()))					// bNoZDampingInAir (bit 26), vtable +1032
	{
		VelZ = 0.f;
	}

	// inlined SafeNormal of (VelX, VelY, VelZ) with the exe's Newton step
	const FLOAT SquareSum = VelZ * VelZ + VelY * VelY + VelX * VelX;
	FLOAT DirX, DirY, DirZ;
	if (SquareSum == 1.f)
	{
		DirX = VelX;
		DirY = VelY;
		DirZ = VelZ;
	}
	else if (SquareSum >= 1.e-8f)
	{
		const FLOAT Root = (FLOAT)sqrt((DOUBLE)SquareSum);
		const FLOAT Scale = (FLOAT)((FLOAT)(3.f - (FLOAT)((FLOAT)((FLOAT)(1.f / Root) * SquareSum) * (FLOAT)(1.f / Root))) * (FLOAT)((FLOAT)(1.f / Root) * 0.5f));
		DirX = VelX * Scale;
		DirY = VelY * Scale;
		DirZ = Scale * VelZ;
	}
	else
	{
		DirX = 0.f;
		DirY = 0.f;
		DirZ = 0.f;
	}

	const FLOAT ForceSq = InForce.Y * InForce.Y + InForce.X * InForce.X + InForce.Z * InForce.Z;
	const FLOAT ForceSize = (FLOAT)sqrt((DOUBLE)ForceSq);
	const FLOAT RefSpeed = (FLOAT)(AirSpeed * 1.029999971389771);		// APawn +0x268
	const FLOAT RefSpeedSq = RefSpeed * RefSpeed;
	const FLOAT Ratio = SquareSum / RefSpeedSq;
	const FLOAT Factor = (Ratio > 2.0) ? 2.f : Ratio;
	const FLOAT Magnitude = Factor * ForceSize;
	return FVector(Magnitude * DirX, DirY * Magnitude, Magnitude * DirZ);
}

// 0x1120E4C0  slot 22 (+88)  the 2007 engine only sends OnPropertyChange from the editor; Huxley's native override sends it at run time
// too. (<uninitialized> branch is the inlined UObject::GetName check on ObjectInternalInteger.)
void AHuxleyVehicle::PostEditChange(UProperty* PropertyThatChanged)
{
	if (!GIsEditor)
	{
		FName PropertyName;
		if ((INT)PropertyThatChanged->GetIndex() == INDEX_NONE)
		{
			PropertyName = FName(TEXT("<uninitialized>"));
		}
		else
		{
			PropertyName = PropertyThatChanged->GetFName();		// +0x2C
		}
		eventOnPropertyChange(PropertyName);					// generated wrapper 0x1120B5A0
	}
	Super::PostEditChange(PropertyThatChanged);					// 0x10C10630 (ASVehicle)
}

#if HX_VEHICLE_PHYSRIGIDBODY_DECLARED
// 0x1120E520  slot 141 (+564)  AActor::physRigidBody override (NOT TickSpecial: that is slot 111 = 0x112164E0, HuxleyVehicle_03; both
// are in the AHuxleyVehicle vtable, ASVehicle's slot 141 = 0x10C0F5E0 = ASVehicle::physRigidBody). ASVehicle::physRigidBody, then
// engine pitch and tire friction sound
void AHuxleyVehicle::physRigidBody(FLOAT DeltaSeconds)
{
	Super::physRigidBody(DeltaSeconds);			// 0x10C0F5E0

	UBOOL bTireSlipping = FALSE;
	if (EngineSound_FP != NULL && SimObj != NULL)			// +0x9DC, +0x428
	{
		EngineSound_FP->SetFloatParameter(FName(TEXT("PitchModulationParam")), SimObj->GetEngineOutput(this));	// 0x10B04E90; GetEngineOutput vtable +352
	}

	for (INT WheelIndex = 0; WheelIndex < Wheels.Num(); WheelIndex++)
	{
		USVehicleWheel* vw = Wheels(WheelIndex);
		check(vw);					// ".\Src\HuxleyVehicle.cpp" line 1857
		if (vw->bWheelOnGround)		// USVehicleWheel +0x60 bit 5
		{
			const FLOAT WheelSpeedError = vw->SpinVel * vw->WheelRadius - ForwardVel;		// +0xBC * +0x88 - ASVehicle +0x4D0
			bTireSlipping = fabs(WheelSpeedError) > (DOUBLE)TireFrictionSoundThreshhold;	// +0xA8C; the last wheel on the ground decides
		}
	}

	if (bTireSlipping)
	{
		if (TireFrictionSound != NULL)							// +0xA88
		{
			if (!TireFrictionSound->bWasPlaying)				// UAudioComponent +0x74 bit 7
			{
				TireFrictionSound->Play();						// 0x10B081B0
			}
		}
	}
	else
	{
		if (TireFrictionSound != NULL)
		{
			TireFrictionSound->Stop();							// 0x10B06140
		}
	}
}

#endif // HX_VEHICLE_PHYSRIGIDBODY_DECLARED

// 0x1120EE20  slot 86 (+344)  dead vehicles ignore pawns; everything else is APawn's rule (0x10B14820)
UBOOL AHuxleyVehicle::IgnoreBlockingBy(const AActor* Other) const
{
	if (bDeadVehicle)
	{
		if (Other->IsA(APawn::StaticClass()))		// inlined IsA against the APawn class (0x10B72FB0)
		{
			return TRUE;
		}
	}
	return Super::IgnoreBlockingBy(Other);
}

// 0x1120EBD0  slot 255 (+1020)  AI check: close enough to the objective to jump out?
UBOOL AHuxleyVehicle::JumpOutCheck(AActor* GoalActor, FLOAT Distance, FLOAT ZDiff)
{
	if (GoalActor == NULL || ZDiff <= -500.0 || WorldInfo->TimeSeconds - LastJumpOutCheck <= 1.0)	// WorldInfo +0xA0, TimeSeconds +0x2D8, +0x728
	{
		return FALSE;
	}

	FLOAT GoalRadius, GoalHeight;
	GoalActor->GetBoundingCylinder(GoalRadius, GoalHeight);		// vtable +300
	const FLOAT DoubleRadius = GoalRadius + GoalRadius;
	const FLOAT Limit = (ObjectiveGetOutDist < (DOUBLE)DoubleRadius) ? ObjectiveGetOutDist : GoalRadius + GoalRadius;	// +0x5B0
	if (Limit <= (DOUBLE)Distance)
	{
		return FALSE;
	}

	LastJumpOutCheck = WorldInfo->TimeSeconds;
	eventJumpOutCheck();										// generated wrapper 0x1120B6D0
	return Controller == NULL;
}

#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	AHuxleyVehicle natives (declared by the generated header)
-----------------------------------------------------------------------------*/

// 0x1120E690  slot 272 (+1088)  world position of the seat's pivot bone (seats with a gun), else the vehicle's location
FVector AHuxleyVehicle::GetSeatPivotPoint(INT SeatIndex)
{
	if (Mesh != NULL && HXV_SEAT(this, SeatIndex).GunClass != NULL)		// Mesh +0x358, FVehicleSeat.GunClass +0x8
	{
		return Mesh->GetBoneLocation(HXV_SEAT(this, SeatIndex).GunPivotPoint, 0);	// 0x10B5E300, FName at seat +0x1C
	}
	return Location;
}

// 0x1120ECB0  slot 273 (+1092)  which barrel fires next: BarrelIndex wrapped by the number of gun sockets
INT AHuxleyVehicle::GetBarrelIndex(INT SeatIndex)
{
	if (HXV_SEAT(this, SeatIndex).GunSocket.Num() <= 0)		// seat +0x14
	{
		return 0;
	}
	return HXV_SEAT(this, SeatIndex).BarrelIndex % HXV_SEAT(this, SeatIndex).GunSocket.Num();	// seat +0x24
}

// 0x1120E0A0  AHuxleyVehicle::execIsSeatControllerReplicationViewer  native(999) final bool IsSeatControllerReplicationViewer(int SeatIndex)
// (the exe has no separate IsSeatControllerReplicationViewer: the body is inline in the thunk)
void AHuxleyVehicle::execIsSeatControllerReplicationViewer(FFrame& Stack, RESULT_DECL)
{
	P_GET_INT(SeatIndex);
	P_FINISH;
	// true if the seat's pawn is controlled by a controller the world is currently replicating to (WorldInfo.ReplicationViewers)
	if (SeatIndex >= Seats.Num())
	{
		{ *(UBOOL*)Result = FALSE; return; }
	}
	AVehicle* SeatPawn = HXV_SEAT(this, SeatIndex).SeatPawn;		// seat +0x4
	if (SeatPawn == NULL)
	{
		{ *(UBOOL*)Result = FALSE; return; }
	}
	AWorldInfo* World = WorldInfo;			// +0xA0; ReplicationViewers at +0x384, FNetViewer is 32 bytes
	AController* SeatController = SeatPawn->Controller;		// +0x1D0
	for (INT ViewerIndex = 0; ViewerIndex < World->ReplicationViewers.Num(); ViewerIndex++)
	{
		if ((AController*)World->ReplicationViewers(ViewerIndex).InViewer == SeatController)
		{
			{ *(UBOOL*)Result = TRUE; return; }
		}
	}
	*(UBOOL*)Result = FALSE;
}

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	AHuxleyCityPersonalVehicle / AHuxleyWeaponPawn / AHuxleyMultiVehicle_SquadCarrier / AHuxleySpawnPoolBase
-----------------------------------------------------------------------------*/

#if HX_VEHICLE_PHYSRIGIDBODY_DECLARED
// 0x1120EF80  slot 141 (+564)  physRigidBody override (the TickSpecial of this class is 0x11218A70, HuxleyVehicle_04)
void AHuxleyCityPersonalVehicle::physRigidBody(FLOAT DeltaSeconds)
{
	AHuxleyVehicle::physRigidBody(DeltaSeconds);			// 0x1120E520 (direct call)
	if (EngineSound != NULL)							// ASVehicle +0x48C
	{
		if (SimObj != NULL)
		{
			EngineSound->SetFloatParameter(FName(TEXT("PitchModulationParam")), SimObj->GetEngineOutput(this));
		}
	}
}

#endif // HX_VEHICLE_PHYSRIGIDBODY_DECLARED

// 0x1120EE90  slot 80 (+320)  the weapon pawn aims at its vehicle's target point, shifted by its own adjustment
FVector AHuxleyWeaponPawn::GetTargetLocation(AActor* RequestedBy)
{
	if (MyVehicle != NULL)		// +0x558
	{
		const FVector VehicleTarget = MyVehicle->GetTargetLocation(RequestedBy);		// vtable +320
		return FVector(TargetLocationAdjustment.X + VehicleTarget.X, TargetLocationAdjustment.Y + VehicleTarget.Y, TargetLocationAdjustment.Z + VehicleTarget.Z);	// +0x3E4
	}
	return Super::GetTargetLocation(RequestedBy);		// AVehicle::GetTargetLocation 0x10C034F0
}

// 0x1120FB30  slot 251 (+1004)  the carrier counts as driven if it has a driver or any of seats 1-3 holds a controlled pawn
UBOOL AHuxleyMultiVehicle_SquadCarrier::HasRelevantDriver()
{
	if (Driver != NULL)		// +0x3B4
	{
		return TRUE;
	}
	if (Seats.Num() <= 3)
	{
		return FALSE;
	}
	AVehicle* Seat1 = HXV_SEAT(this, 1).SeatPawn;
	if (Seat1 == NULL || Seat1->Controller == NULL)
	{
		AVehicle* Seat2 = HXV_SEAT(this, 2).SeatPawn;
		if (Seat2 == NULL || Seat2->Controller == NULL)
		{
			AVehicle* Seat3 = HXV_SEAT(this, 3).SeatPawn;
			if (Seat3 == NULL || Seat3->Controller == NULL)
			{
				return FALSE;
			}
		}
	}
	return TRUE;
}

// 0x1120FBA0  slot 22 (+88)  editing fCrackSubEnd moves the crack mesh
void AHuxleySpawnPoolBase::PostEditChange(UProperty* PropertyThatChanged)
{
	const FName CrackSubEndName(TEXT("fCrackSubEnd"));
	FName PropertyName;
	if ((INT)PropertyThatChanged->GetIndex() == INDEX_NONE)
	{
		PropertyName = FName(TEXT("<uninitialized>"));
	}
	else
	{
		PropertyName = PropertyThatChanged->GetFName();
	}
	if (PropertyName == CrackSubEndName)
	{
		CrackMesh->Translation = FVector(0.f, 0.f, fCrackSubEnd);		// +0xB94 -> +0x190, no NULL check in the exe
	}
	AHuxleyVehicle::PostEditChange(PropertyThatChanged);		// 0x1120E4C0
}

/*-----------------------------------------------------------------------------
	UHuxleyMultiVehicleSim_Wheelboard
-----------------------------------------------------------------------------*/

// 0x1120F550  slot 84 (+336)
void UHuxleyMultiVehicleSim_Wheelboard::ProcessCarInput(ASVehicle* Vehicle)
{
	if (Vehicle->Driver != NULL)		// +0x3B4 (this one tests Driver, not HasRelevantDriver)
	{
		Vehicle->OutputGas = Vehicle->Throttle;
		Vehicle->OutputSteering = Vehicle->Steering;
		Vehicle->OutputRise = Vehicle->Rise;
		check(Vehicle->CollisionComponent);				// ".\Src\HuxleyVehicle.cpp" line 3824
		Vehicle->CollisionComponent->WakeRigidBody();
	}
	else
	{
		Vehicle->bOutputHandbrake = FALSE;
		Vehicle->OutputBrake = 1.f;
		Vehicle->OutputGas = 0.f;
	}
}

// 0x1120F290  slot 85 (+340)  push the board along the driver's flattened view axes and damp its spin
void UHuxleyMultiVehicleSim_Wheelboard::UpdateVehicle(ASVehicle* Vehicle, FLOAT DeltaTime)
{
	FVector Force(0.f, 0.f, 0.f);
	FVector Torque(0.f, 0.f, 0.f);

	if (Vehicle->bDriving && Vehicle->bChassisTouchingGround)		// AVehicle +0x3B8 bit 0, ASVehicle +0x450 bit 6
	{
		const FRotationMatrix ViewMatrix(Vehicle->Controller->Rotation);	// 0x10957170 on Controller +0xF8
		const FVector ViewX(ViewMatrix.M[0][0], ViewMatrix.M[0][1], ViewMatrix.M[0][2]);
		const FVector ViewY(ViewMatrix.M[1][0], ViewMatrix.M[1][1], ViewMatrix.M[1][2]);

		// flatten both axes onto the ground plane: V - V.ProjectOnTo(0,0,1); with a unit axis the divisor is 1.0
		const FVector Up(0.f, 0.f, 1.f);
		const FLOAT UpSq = 0.f * 0.f + 0.f * 0.f + 1.0;
		const FLOAT ProjX = (ViewX.Y * 0.f + ViewX.X * 0.f + ViewX.Z) / UpSq;
		const FLOAT FlatXx = ViewX.X - ProjX * 0.f;
		const FLOAT FlatXy = ViewX.Y - ProjX * 0.f;
		const FLOAT FlatXz = ViewX.Z - ProjX;
		const FLOAT GasScale = Vehicle->OutputGas * MaxThrustForce;		// +0x4C0 * +0x98
		const FVector Thrust(FlatXx * GasScale + 0.f, FlatXy * GasScale + 0.f, GasScale * FlatXz + 0.f);

		const FLOAT ProjY = (ViewY.Y * 0.f + ViewY.X * 0.f + ViewY.Z) / UpSq;
		const FLOAT FlatYx = ViewY.X - 0.f * ProjY;
		const FLOAT FlatYy = ViewY.Y - 0.f * ProjY;
		const FLOAT FlatYz = ViewY.Z - ProjY;
		const FLOAT StrafeScale = -Vehicle->OutputSteering * MaxStrafeForce;	// +0x4C8 * +0x9C
		Force = FVector(FlatYx * StrafeScale + Thrust.X, FlatYy * StrafeScale + Thrust.Y, StrafeScale * FlatYz + Thrust.Z);

		FRigidBodyState RBState;							// EXE QUIRK: GetCurrentRBState result ignored (0x10BDFCA0)
		Vehicle->GetCurrentRBState(RBState);
		const FLOAT Damping = AngularDamping;				// +0xA0
		Torque = FVector(0.f - RBState.AngVel.X * Damping, 0.f - RBState.AngVel.Y * Damping, 0.f - Damping * RBState.AngVel.Z);
	}

	Vehicle->AddForce(Force);		// vtable +1048
	Vehicle->AddTorque(Torque);		// vtable +1056
}

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_Oscillate / DamageHinge / DamageSpring / TankTread
-----------------------------------------------------------------------------*/

// 0x1120ECF0  slot 69 (+276)  ping-pongs CurrentTime between -Period and +Period once the world is running and scales MaxDelta by it
void UHuxleySkelControl_Oscillate::TickSkelControl(FLOAT DeltaSeconds, USkeletalMeshComponent* SkelComp)
{
	if (GWorld->HasBegunPlay())		// 0x10AD2F30 (check(PersistentLevel), ".\Src\UnWorld.cpp" line 2704)
	{
		if (bReverseDirection)		// +0xE0 bit 0
		{
			const FLOAT NewTime = CurrentTime - DeltaSeconds;		// +0xDC
			const FLOAT NegPeriod = (FLOAT)(-0.0 - Period);			// +0xD8
			CurrentTime = NewTime;
			if (NegPeriod >= NewTime)
			{
				bReverseDirection = FALSE;
				CurrentTime = (FLOAT)(NegPeriod - (NewTime + Period));
			}
		}
		else
		{
			const FLOAT NewTime = CurrentTime + DeltaSeconds;
			CurrentTime = NewTime;
			if (NewTime >= Period)
			{
				bReverseDirection = TRUE;
				CurrentTime = Period - (NewTime - Period);
			}
		}
	}

	const FLOAT Alpha = CurrentTime / Period;
	BoneTranslation = FVector(MaxDelta.X * Alpha, MaxDelta.Y * Alpha, Alpha * MaxDelta.Z);		// +0xA0 = +0xCC * Alpha
	Super::TickSkelControl(DeltaSeconds, SkelComp);		// 0x10B51360
}

// 0x1120FC40  slot 69 (+276)  hinge swings with the owner's angular velocity about PivotAxis, springs back, capped at MaxAngle
void UHuxleySkelControl_DamageHinge::TickSkelControl(FLOAT DeltaSeconds, USkeletalMeshComponent* SkelComp)
{
	Super::TickSkelControl(DeltaSeconds, SkelComp);		// 0x1120AC60 (UHuxleySkelControl_Damage)

	if (!bIsBroken && bInitialized)		// +0x110 bit 0, +0xCC bit 0
	{
		FLOAT AngVel;
		if (PivotAxis == 1)				// +0x160
		{
			AngVel = OwnerVehicle->VState.RBState.AngVel.X;			// OwnerVehicle +0xD0; vehicle +0x518
		}
		else if (PivotAxis == 4)
		{
			AngVel = OwnerVehicle->VState.RBState.AngVel.Z;			// +0x520
		}
		else
		{
			AngVel = OwnerVehicle->VState.RBState.AngVel.Y;			// +0x51C
		}

		FLOAT Drive = AVModifier * AngVel;		// +0x164
		if (Drive > -2.0 && Drive < 2.0)
		{
			Drive = 0.f;
		}
		const FLOAT MaxUnits = (FLOAT)(MaxAngle * 182.0444);		// +0x15C
		const DOUBLE Current = CurrentAngle;						// +0x168
		const FLOAT Spring = SpringStiffness * Current;				// +0x16C
		const FLOAT NewAngle = (FLOAT)(Current + Spring * 0.95 + Drive);
		CurrentAngle = NewAngle;
		FLOAT Clamped = NewAngle;
		if (NewAngle >= 0.f)
		{
			if (MaxUnits <= (DOUBLE)NewAngle)
			{
				Clamped = MaxUnits;
			}
		}
		else
		{
			Clamped = 0.f;
		}
		CurrentAngle = Clamped;
		BoneRotation.Pitch = (INT)Clamped;		// +0xB8
	}
}

// 0x1120FD90  slot 81 (+324)  one spring step for an angle (rotator units): moved by AVModifier*AngularVelocity, scaled by the
// stiffness and falloff, and clamped to [LowerLimit, UpperLimit]. Returns the new angle (also stored in Angle).
INT UHuxleySkelControl_DamageSpring::UpdateSpringAngle(INT& Angle, FLOAT AngularVelocity, FLOAT LowerLimit, FLOAT UpperLimit)
{
	const FLOAT CurrentAngleF = (FLOAT)Angle;
	if (AngularVelocity > -2.0 && AngularVelocity < 2.0)
	{
		AngularVelocity = 0.f;
	}
	const FLOAT Moved = AVModifier * AngularVelocity + CurrentAngleF;			// +0x17C
	const FLOAT Sprung = SpringStiffness * Moved;								// +0x178
	FLOAT NewAngle = (Moved + Sprung) * Falloff;								// +0x174
	if (LowerLimit > (DOUBLE)NewAngle)
	{
		NewAngle = LowerLimit;
	}
	else if (UpperLimit <= (DOUBLE)NewAngle)
	{
		NewAngle = UpperLimit;
	}
	Angle = (INT)NewAngle;
	return (INT)NewAngle;
}

// 0x1120F640  non-virtual (name and signature from HuxleyVehicle_02.decls)  how far the tread is from the ground: a line check from
// Start to End, both moved by ScanOffset rotated into TraceActor's frame. No hit -> -SpaceBelow, hit -> SpaceAbove - distance.
FLOAT UHuxleySkelControl_TankTread::TraceTreadHeight(FVector Start, FVector End, FVector ScanOffset, AActor* TraceActor)
{
	const FRotationMatrix Matrix(TraceActor->Rotation);		// 0x10957170 (the exe builds it twice, same value)
	// FMatrix::TransformNormal as a 4-term dot (the exe multiplies the translation row by 0)
	const FLOAT OffsetX = Matrix.M[3][0] * 0.f + Matrix.M[2][0] * ScanOffset.Z + Matrix.M[0][0] * ScanOffset.X + Matrix.M[1][0] * ScanOffset.Y;
	const FLOAT OffsetY = Matrix.M[1][1] * ScanOffset.Y + Matrix.M[0][1] * ScanOffset.X + Matrix.M[2][1] * ScanOffset.Z + Matrix.M[3][1] * 0.f;
	const FLOAT OffsetZ = ScanOffset.X * Matrix.M[0][2] + ScanOffset.Y * Matrix.M[1][2] + ScanOffset.Z * Matrix.M[2][2] + 0.f * Matrix.M[3][2];

	Start.X = OffsetX + Start.X;
	Start.Y = Start.Y + OffsetY;
	Start.Z = Start.Z + OffsetZ;
	End.X = OffsetX + End.X;
	End.Y = End.Y + OffsetY;
	End.Z = End.Z + OffsetZ;

	FCheckResult Hit(1.f);		// Time = 1.0, Item = -1 (FCheckResult at +0xC..: the exe's layout has Location at +8)
	const UBOOL bNoHit = GWorld->SingleLineCheck(Hit, TraceActor, End, Start, 8415, FVector(0.f, 0.f, 0.f));		// 0x10B7BA00; flags 0x20DF
	if (bNoHit)
	{
		return (FLOAT)(SpaceBelow * -1.0);		// +0xA0
	}
	const FLOAT DX = Start.X - Hit.Location.X;
	const FLOAT DY = Start.Y - Hit.Location.Y;
	const FLOAT DZ = Start.Z - Hit.Location.Z;
	const FLOAT Dist = (FLOAT)sqrt((DOUBLE)(DY * DY + DX * DX + DZ * DZ));
	return (FLOAT)((DOUBLE)SpaceAbove - Dist);		// +0x9C
}

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_TurretConstrained / TurretMultiBone
-----------------------------------------------------------------------------*/

// 0x1120E750  native final InitTurret(Rotator InitRot, SkeletalMeshComponent SkelComp)  (exec thunk is in another slice)
// BoneRotation is InitRot's direction taken into the component's local space (dot with each LocalToWorld row), roll-free
// (Rotation()); both turret targets start at InitRot.
void UHuxleySkelControl_TurretConstrained::InitTurret(FRotator InitRot, USkeletalMeshComponent* SkelComp)
{
	// PORT3240: retail 0x1120E77C-0x1120E7FC transforms the direction by the 3x3 at SkelComp +0x70 (LocalToWorld rows +0x70/+0x80/+0x90,
	// new = (row0.V, row1.V, row2.V)) before FVector::Rotation()
	BoneRotation = SkelComp->LocalToWorld.InverseTransformNormal(InitRot.Vector()).Rotation();		// 0x10A1D7C0, 0x10A19BE0; BoneRotation +0xB8
	ConstrainedBoneRotation = InitRot;				// +0x10C
	DesiredBoneRotation = InitRot;					// +0xFC
}

// 0x1120E860  inverts the axes flagged in +0xCC, then clamps each constrained axis (rotator units, 182.0444 per degree) to the
// limits of the step that contains the yaw (Steps), else to MinAngle/MaxAngle.
FRotator UHuxleySkelControl_TurretConstrained::ConstrainRotation(const FRotator& Rot)
{
	FRotator Out = Rot;

	INT MinPitch = MinAngle.PitchConstraint;		// +0xDC
	INT MinYaw = MinAngle.YawConstraint;
	INT MinRoll = MinAngle.RollConstraint;
	INT MaxPitch = MaxAngle.PitchConstraint;		// +0xD0
	INT MaxYaw = MaxAngle.YawConstraint;
	INT MaxRoll = MaxAngle.RollConstraint;

	Out.Pitch *= bInvertPitch ? -1 : 1;				// +0xCC bit 3 (0x08)
	Out.Yaw *= bInvertYaw ? -1 : 1;					// bit 4 (0x10)
	Out.Roll *= bInvertRoll ? -1 : 1;				// bit 5 (0x20)

	INT Yaw16 = (WORD)Out.Yaw;
	for (INT StepIndex = 0; StepIndex < Steps.Num(); StepIndex++)
	{
		const FTurretStepData& Step = Steps(StepIndex);
		if (Yaw16 >= Step.StepStartAngle && Yaw16 <= Step.StepEndAngle)		// compared as (unsigned) 16-bit yaw
		{
			MinPitch = Step.MinAngle.PitchConstraint;
			MinYaw = Step.MinAngle.YawConstraint;
			MinRoll = Step.MinAngle.RollConstraint;
			MaxPitch = Step.MaxAngle.PitchConstraint;
			MaxYaw = Step.MaxAngle.YawConstraint;
			MaxRoll = Step.MaxAngle.RollConstraint;
			break;
		}
	}

	if (bConstrainYaw)			// bit 1
	{
		INT Yaw = Yaw16;
		if ((DWORD)Yaw > 0x7FFF)
		{
			Yaw = Yaw - 0xFFFF;
		}
		const INT YawMin = (INT)(FLOAT)((DOUBLE)MinYaw * 182.0444);
		const INT YawMax = (INT)(FLOAT)((DOUBLE)MaxYaw * 182.0444);
		if (Yaw <= YawMax)
		{
			if (Yaw < YawMin)
			{
				Yaw = YawMin;
			}
		}
		else
		{
			Yaw = YawMax;
		}
		Out.Yaw = Yaw;
	}

	if (bConstrainPitch)		// bit 0
	{
		INT Pitch = (WORD)Out.Pitch;
		if ((DWORD)Pitch > 0x7FFF)
		{
			Pitch -= 0xFFFF;
		}
		const INT PitchMin = (INT)(FLOAT)((DOUBLE)MinPitch * 182.0444);
		const INT PitchMax = (INT)(FLOAT)((DOUBLE)MaxPitch * 182.0444);
		if (Pitch <= PitchMax)
		{
			if (Pitch < PitchMin)
			{
				Pitch = PitchMin;
			}
		}
		else
		{
			Pitch = PitchMax;
		}
		Out.Pitch = Pitch;
	}

	if (bConstrainRoll)			// bit 2
	{
		INT Roll = (WORD)Out.Roll;
		if ((DWORD)Roll > 0x7FFF)
		{
			Roll -= 0xFFFF;
		}
		const INT RollMin = (INT)(FLOAT)((DOUBLE)MinRoll * 182.0444);
		const INT RollMax = (INT)(FLOAT)(182.0444 * (DOUBLE)MaxRoll);
		if (Roll <= RollMax)
		{
			if (Roll < RollMin)
			{
				Roll = RollMin;
			}
			Out.Roll = Roll;
		}
		else
		{
			Out.Roll = RollMax;
		}
	}
	return Out;
}

// 0x1120EA80  native final bool WouldConstrainPitch(int TestPitch, SkeletalMeshComponent SkelComp)  (exec thunk is in another slice)
// EXE QUIRK: returns TRUE when the pitch survives ConstrainRotation unchanged, i.e. when it would NOT be constrained, which is the
// opposite of the .uc comment ("if the given pitch would be limited"); HuxleyVehicle.CheckTurretPitchLimit relies on the exe's meaning.
UBOOL UHuxleySkelControl_TurretConstrained::WouldConstrainPitch(INT TestPitch, USkeletalMeshComponent* SkelComp)
{
	const FRotator TestRot(TestPitch, 0, 0);
	const FVector WorldDir = TestRot.Vector();						// 0x10A1D7C0
	const FVector LocalDir = SkelComp->LocalToWorld.InverseTransformNormal(WorldDir);	// rows at SkelComp +0x70: x*M[k][0]... dot with each row
	FRotator LocalRot = LocalDir.Rotation();						// 0x10A19BE0
	const FRotator Constrained = ConstrainRotation(LocalRot);		// 0x1120E860
	return (WORD)Constrained.Pitch == (WORD)LocalRot.Pitch
		&& (WORD)Constrained.Yaw == (WORD)LocalRot.Yaw
		&& (WORD)Constrained.Roll == (WORD)LocalRot.Roll;
}

// 0x1120F8E0  slot 71 (+284)  arm and pivot bones of a multi-bone turret tilt with ConstraintPct; everything else is the single-bone rule
void UHuxleySkelControl_TurretMultiBone::CalculateNewBoneTransforms(INT BoneIndex, USkeletalMeshComponent* SkelComp, TArray<FMatrix>& OutBoneTransforms)
{
	if (!bIndexCacheIsValid)		// +0x150 bit 0
	{
		LeftTurretArmIndex = SkelComp->MatchRefBone(LeftTurretArmBone);		// 0x10B59990 on SkelComp (SkeletalMesh +0x1D8)
		RightTurretArmIndex = SkelComp->MatchRefBone(RightTurretArmBone);
		PivotUpIndex = SkelComp->MatchRefBone(PivotUpBone);
		bIndexCacheIsValid = TRUE;
	}

	BoneRotation = ConstrainedBoneRotation;		// +0xB8 <- +0x10C

	if (!bConstrainPitch)						// +0xCC bit 0 (the Constrain flags are not tested again below)
	{
		Super::CalculateNewBoneTransforms(BoneIndex, SkelComp, OutBoneTransforms);		// 0x10B51550
		return;
	}

	if (BoneIndex == LeftTurretArmIndex || BoneIndex == RightTurretArmIndex)
	{
		const FLOAT Pct = ConstraintPct;		// +0x154
		if (Pct <= 0.f || Pct <= PivotUpPerc)	// +0x148
		{
			if (Pct < 0.f)
			{
				const FLOAT DownPerc = PivotDownPerc;		// +0x14C
				if (DownPerc > Pct)
				{
					const FLOAT AbsDown = (FLOAT)fabs(DownPerc);
					BoneRotation.Pitch = (INT)(FLOAT)(AbsDown * ((DOUBLE)MinAngle.PitchConstraint * 182.0444));
				}
			}
		}
		else
		{
			BoneRotation.Pitch = (INT)(FLOAT)(PivotUpPerc * ((DOUBLE)MaxAngle.PitchConstraint * 182.0444));
		}
	}

	if (BoneIndex != PivotUpIndex)		// +0x144
	{
		Super::CalculateNewBoneTransforms(BoneIndex, SkelComp, OutBoneTransforms);
		return;
	}

	const FLOAT Pct = ConstraintPct;
	if (Pct <= 0.f || Pct <= PivotUpPerc)
	{
		if (Pct > 0.f)
		{
			BoneRotation.Pitch = 0;
		}
	}
	else
	{
		BoneRotation.Pitch = (INT)(FLOAT)((Pct - PivotUpPerc) * ((DOUBLE)MaxAngle.PitchConstraint * 182.0444));
	}

	if (Pct < 0.f)
	{
		const FLOAT DownPerc = PivotDownPerc;
		if (DownPerc > Pct)
		{
			BoneRotation.Pitch = (INT)(FLOAT)(182.0444 * (DOUBLE)MinAngle.PitchConstraint * (Pct - DownPerc) * -1.0);
			Super::CalculateNewBoneTransforms(BoneIndex, SkelComp, OutBoneTransforms);
			return;
		}
	}
	if (Pct >= 0.f)
	{
		Super::CalculateNewBoneTransforms(BoneIndex, SkelComp, OutBoneTransforms);
		return;
	}
	BoneRotation.Pitch = 0;
	Super::CalculateNewBoneTransforms(BoneIndex, SkelComp, OutBoneTransforms);
}

#endif // RECOMP_PENDING_DECLS
