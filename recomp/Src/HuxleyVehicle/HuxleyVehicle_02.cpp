// HuxleyVehicle_02.cpp - huxleyvehicle.cpp reconstruction, slice 02 (idx 42-74, 0x1120FF00 - 0x11212F20+0xBC, 33 functions).
// 5 hand-written functions below (4 methods plus the file-local heading helper); the other 28 are generated (Cast<> template,
// internal constructors, TArray::Remove instantiations, IMPLEMENT_CLASS pieces) and are only listed in HuxleyVehicle_02.NOTES.md.
//
// Engine members are named after the reference headers (package 490); the exe offsets used (3240 layout) are given in
// the comments as "+0x..." and agree with recomp\Inc\EngineLayouts3240.txt (checked one by one, see NOTES section 3).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"

/*-----------------------------------------------------------------------------
	Helper: heading of a direction in the XY plane (0x11210090)
-----------------------------------------------------------------------------*/

// 0x11210090  (__cdecl, FVector by value on the stack: the exe pushes X, Y, Z; Z is never read)
// Returns the signed angle in [-PI, PI] between the +X axis and the XY projection of Dir.
// The normalisation is the inlined FVector(X,Y,0).SafeNormal(): square sum 1 is kept, square sum below the tolerance
// 1e-8 gives the zero vector (and therefore PI/2 from acos(0)), the rest goes through the Newton rsqrt step.
static FLOAT HxGetHeadingAngle(FVector Dir)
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

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	AHuxleyVehicle (and every subclass that does not override it)
-----------------------------------------------------------------------------*/

// 0x11211BA0  slot 145 +580  (ASVehicle::OnRigidBodyCollision override; the vtable is shared by AHuxleyAirVehicle,
// CityPersonalVehicle, MultiAirVehicle, MultiVehicle_*, Vehicle_Deployable, Vehicle_TrackTurretBase, SpawnPoolBase and CityTransport)
void AHuxleyVehicle::OnRigidBodyCollision(const FRigidBodyCollisionInfo& Info0, const FRigidBodyCollisionInfo& Info1, const FCollisionImpactData& RigidCollisionData)
{
	// 0x10C0DC60 = ASVehicle's implementation: AActor's (0x10BE8A10), then bChassisTouchingGround (ASVehicle bit 6 of +0x450)
	Super::OnRigidBodyCollision(Info0, Info1, RigidCollisionData);

	AActor* OtherActor = (Info0.Actor == this) ? Info1.Actor : Info0.Actor;

	// magnitude of the normal force (exe sums Y*Y, X*X, Z*Z in that order)
	const FLOAT NormalForceSq = RigidCollisionData.TotalNormalForceVector.Y * RigidCollisionData.TotalNormalForceVector.Y
		+ RigidCollisionData.TotalNormalForceVector.X * RigidCollisionData.TotalNormalForceVector.X
		+ RigidCollisionData.TotalNormalForceVector.Z * RigidCollisionData.TotalNormalForceVector.Z;
	const FLOAT NormalForce = appSqrt(NormalForceSq);

	if (NormalForce > 0.f)
	{
		// a contact deeper than DestroyOnPenetrationThreshold (+0x904) marks the vehicle as inside destroyable geometry
		// (flag bit 12 of the dword at +0x558, 0x1000)
		for (INT ContactIndex = 0; ContactIndex < RigidCollisionData.ContactInfos.Num(); ContactIndex++)
		{
			if (RigidCollisionData.ContactInfos(ContactIndex).ContactPenetration > DestroyOnPenetrationThreshold)	// FRigidBodyContactInfo +24
			{
				bIsInDestroyablePenetration = TRUE;
			}
		}
	}

	// bots remember the vehicle that last bumped them: AHuxleyBot::LastBlockingVehicle (+0x430)
	AHuxleyBot* Bot = Cast<AHuxleyBot>(Controller);	// 0x111AF1A0
	if (Bot)
	{
		Bot->LastBlockingVehicle = Cast<AVehicle>(OtherActor);	// 0x10BDBC50 (Engine class Vehicle)
	}

	if (NormalForce > 0.0001f)
	{
		// Mesh->LocalToWorld first row (+0x70 into the mesh) = the vehicle's forward axis in world space
		const FLOAT InvForce = 1.f / NormalForce;
		const FVector ForceDir(RigidCollisionData.TotalNormalForceVector.X * InvForce, RigidCollisionData.TotalNormalForceVector.Y * InvForce, InvForce * RigidCollisionData.TotalNormalForceVector.Z);
		const FLOAT ForwardDot = Mesh->LocalToWorld.M[0][1] * ForceDir.Y + Mesh->LocalToWorld.M[0][0] * ForceDir.X + Mesh->LocalToWorld.M[0][2] * ForceDir.Z;
		if (fabs(ForwardDot) > 0.7f)
		{
			bFrontalCollision = TRUE;	// 0x1000000 of the dword at +0x554
			if (OtherActor)
			{
				if (OtherActor->Physics != PHYS_RigidBody)	// exe compares the byte at +100 with 10; 3240 enum order assumed
				{
					bFrontalCollisionWithFixed = TRUE;	// 0x2000000
				}
			}
		}
	}

	// death-impact debris sound: not on a dedicated server, only once the vehicle is dead, at most every 0.6 s
	if (GWorld->GetNetMode() != NM_DedicatedServer && Health <= 0)
	{
		const DOUBLE NextImpactTime = LastDeathImpactTime + 0.6;
		if (GWorld->GetTimeSeconds() > NextImpactTime && Info0.Actor && Info1.Actor)
		{
			LastDeathImpactTime = GWorld->GetTimeSeconds();
			// exe reads ContactInfos[0].ContactPosition without checking the array (flagged in NOTES)
			FVector ImpactLocation = RigidCollisionData.ContactInfos(0).ContactPosition;
			USoundCue* ImpactCue = NULL;
			UBOOL bHaveCue = FALSE;
			if (NormalForce >= 20000.f)
			{
				ImpactCue = LargeChunkImpactSound;	// +0x7C8
				bHaveCue = (ImpactCue != NULL);
			}
			if (!bHaveCue)
			{
				if (NormalForce >= 4000.f && (ImpactCue = MediumChunkImpactSound) != NULL)	// +0x7CC
				{
					bHaveCue = TRUE;
				}
				else if (NormalForce >= 1000.f && (ImpactCue = SmallChunkImpactSound) != NULL)	// +0x7D0
				{
					bHaveCue = TRUE;
				}
			}
			if (bHaveCue)
			{
				PlaySound(ImpactCue, TRUE, TRUE, TRUE, &ImpactLocation, FALSE);	// 0x10BBBC00
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyWeaponPawn
-----------------------------------------------------------------------------*/

// 0x11211E30  slot 111 +444  (AActor::TickSpecial override; no call to the parent)
// Keeps the vehicle's weapon for this seat aimed where the seat's controller looks: while the seat is controlled
// (authority, or locally controlled) and its driver is a HuxleyPawn without bFixedView, the vehicle is handed the
// controller's rotation.
void AHuxleyWeaponPawn::TickSpecial(FLOAT DeltaSeconds)
{
	if (Controller && (Role == ROLE_Authority || IsLocallyControlled()))	// 0x10B69910 = APawn::IsLocallyControlled
	{
		if (Driver)	// AVehicle::Driver +0x3B4
		{
			if (MyVehicle)	// +0x558
			{
				AHuxleyPawn* DriverPawn = Cast<AHuxleyPawn>(Driver);	// 0x111BE440
				if (DriverPawn)
				{
					if (!DriverPawn->bFixedView)	// first bitfield of AHuxleyPawn (+0x3B4, bit 0)
					{
						// AHuxleyVehicle vtable +1120 (slot 280, 0x1121CBA0): seat index, then the controller's Rotation (3 ints) by value
						MyVehicle->SetSeatWeaponRotation(MySeatIndex, Controller->Rotation);
					}
				}
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyVehicleSimChopper
-----------------------------------------------------------------------------*/

// 0x11211EC0  slot 85 +340  (USVehicleSimBase::UpdateVehicle override; UHuxleyVehicleSimCityHover inherits it,
// UHuxleyVehicleSimHover has its own at 0x11214880)
// Flight model of the helicopter-style vehicles: builds a force and a torque from the driver's gas/steering/rise,
// heading control towards the driver's view, damping and stabilisation, then hands both to the vehicle.
// Floats: the exe evaluates most of this in x87/SSE mixed precision; the operation order below follows it.
void UHuxleyVehicleSimChopper::UpdateVehicle(ASVehicle* Vehicle, FLOAT DeltaTime)
{
	if (Vehicle->bDriving)	// AVehicle +0x3B8 bit 0
	{
		const FLOAT Steering = Vehicle->OutputSteering;	// ASVehicle +0x4C8
		const FLOAT Gas = Vehicle->OutputGas;			// +0x4C0
		const FLOAT Rise = Vehicle->OutputRise;			// +0x4CC
		FVector Force(0.f, 0.f, 0.f);
		FVector Torque(0.f, 0.f, 0.f);

		// vtable +364 (slot 91): the vehicle's rotation matrix axes (the third axis is not used here)
		FVector AxisX, AxisY, AxisZ;
		GetVehicleAxes(Vehicle, AxisX, AxisY, AxisZ);

		// flat forward / right directions (Z dropped when thrust may not use Z)
		FVector Forward(AxisX.X, AxisX.Y, AxisX.Z);
		if (!bAllowZThrust)
		{
			Forward.Z = 0.f;
		}
		Forward.Normalize(1.e-8f);	// 0x10A196F0
		FVector Right(AxisY.X, AxisY.Y, AxisY.Z);
		if (!bAllowZThrust)
		{
			Right.Z = 0.f;
		}
		Right.Normalize(1.e-8f);

		// 0x10BDFCA0 = AActor::GetCurrentRBState; the result is ignored (and the state stays uninitialised when the
		// vehicle is not in PHYS_RigidBody - exe quirk, flagged in NOTES)
		FRigidBodyState RBState;
		Vehicle->GetCurrentRBState(RBState);

		const FLOAT YawRate = RBState.AngVel.X * 0.f + RBState.AngVel.Y * 0.f + RBState.AngVel.Z;
		FLOAT RollRate = AxisX.Y * RBState.AngVel.Y + AxisX.X * RBState.AngVel.X + AxisX.Z * RBState.AngVel.Z;
		FLOAT PitchRate = RBState.AngVel.Z * AxisY.Z + RBState.AngVel.X * AxisY.X + RBState.AngVel.Y * AxisY.Y;
		FLOAT VelForward = Vehicle->Velocity.Z * Forward.Z + Vehicle->Velocity.X * Forward.X + Vehicle->Velocity.Y * Forward.Y;
		FLOAT VelRight = Vehicle->Velocity.Y * Right.Y + Vehicle->Velocity.X * Right.X + Vehicle->Velocity.Z * Right.Z;
		const FLOAT VelUp = Vehicle->Velocity.Y * 0.f + Vehicle->Velocity.X * 0.f + Vehicle->Velocity.Z;
		FLOAT YawRateDamped = YawRate;

		// braking stabilisation while the driver gives no input (vtable +356, slot 89)
		if (bStabilizeStops)
		{
			const UBOOL bNoInput = (Gas == 0.f && Steering == 0.f);
			const FVector Stabilise = GetStabilizationForce(Vehicle, DeltaTime, bNoInput);
			Force.X = Stabilise.X + Force.X;
			Force.Y = Stabilise.Y + Force.Y;
			Force.Z = Stabilise.Z + Force.Z;
		}

		// vertical stabilisation (0x1120DFA0)
		if (bStabilizeVert)
		{
			const FVector VertForce = GetVerticalStabilizationForce(Vehicle, DeltaTime, Rise == 0.f);
			Force.X = Force.X + VertForce.X;
			Force.Y = VertForce.Y + Force.Y;
			Force.Z = VertForce.Z + Force.Z;
		}

		// thrust along the flat forward direction
		FLOAT ThrustMax;
		UBOOL bReversing = FALSE;
		if (bFullThrustOnDirectionChange)
		{
			const FVector ThrustDir(Forward.X * Gas, Forward.Y * Gas, Forward.Z * Gas);
			const FLOAT AlongVelocity = Vehicle->Velocity.Y * ThrustDir.Y + Vehicle->Velocity.X * ThrustDir.X + Vehicle->Velocity.Z * ThrustDir.Z;
			bReversing = (AlongVelocity < 0.f);
		}
		if (bReversing)
		{
			// thrust opposes the current motion: the larger of DirectionChangeForce and MaxThrustForce
			const FLOAT DirChange = DirectionChangeForce;
			const FLOAT MaxThrust = MaxThrustForce;
			if (DirChange < (DOUBLE)MaxThrust)
			{
				ThrustMax = MaxThrust;
			}
			else
			{
				ThrustMax = DirChange;
			}
		}
		else if (Gas >= 0.f)
		{
			ThrustMax = MaxThrustForce;
		}
		else
		{
			ThrustMax = MaxReverseForce;
		}
		{
			const FLOAT Thrust = ThrustMax * Gas;
			Force.X = Thrust * Forward.X + Force.X;
			Force.Y = Forward.Y * Thrust + Force.Y;
			Force.Z = Thrust * Forward.Z + Force.Z;
		}

		// strafe along the flat right direction (note: the exe subtracts, i.e. Steering > 0 pushes to -Right)
		UBOOL bStrafeReversing = FALSE;
		if (bFullThrustOnDirectionChange)
		{
			const FVector StrafeDir(Right.X * Steering, Right.Y * Steering, Right.Z * Steering);
			const FLOAT AlongVelocity = Vehicle->Velocity.Y * StrafeDir.Y + StrafeDir.X * Vehicle->Velocity.X + Vehicle->Velocity.Z * StrafeDir.Z;
			bStrafeReversing = (AlongVelocity > 0.f);
		}
		if (bStrafeReversing)
		{
			// exe quirk (flagged): the direction-change strafe force is max(DirectionChangeForce, MaxThrustForce);
			// MaxStrafeForce is only used on the normal path below
			const FLOAT DirChange = DirectionChangeForce;
			const FLOAT MaxThrust = MaxThrustForce;
			FLOAT StrafeMax;
			if (DirChange < (DOUBLE)MaxThrust)
			{
				StrafeMax = MaxThrust;
			}
			else
			{
				StrafeMax = DirChange;
			}
			const FLOAT Strafe = StrafeMax * Steering;
			Force.X = Force.X - Strafe * Right.X;
			Force.Y = Force.Y - Right.Y * Strafe;
			Force.Z = Force.Z - Strafe * Right.Z;
		}
		else
		{
			const FLOAT Strafe = MaxStrafeForce * Steering;
			Force.X = Force.X - Strafe * Right.X;
			Force.Y = Force.Y - Right.Y * Strafe;
			Force.Z = Force.Z - Strafe * Right.Z;
		}

		// damping along the flat directions, weaker the more the driver is steering/pushing
		const FLOAT AbsGas = (FLOAT)fabs(Gas);
		VelForward = (FLOAT)((1.0 - AbsGas) * LongDamping * VelForward);
		Force.X = Force.X - Forward.X * VelForward;
		Force.Y = Force.Y - Forward.Y * VelForward;
		Force.Z = Force.Z - Forward.Z * VelForward;
		const FLOAT AbsSteering = (FLOAT)fabs(Steering);
		VelRight = (FLOAT)((1.0 - AbsSteering) * LatDamping * VelRight);
		Force.X = Force.X - VelRight * Right.X;
		Force.Y = Force.Y - Right.Y * VelRight;
		Force.Z = Force.Z - VelRight * Right.Z;

		// random force/torque timer
		UBOOL bNewRandom = FALSE;
		AccumulatedTime = AccumulatedTime + DeltaTime;
		if (AccumulatedTime > RandForceInterval)
		{
			AccumulatedTime = 0.f;
			bNewRandom = TRUE;
		}

		// rise: damped when idle, driven otherwise; above the world's StallZ only the part that does not climb further
		FLOAT RiseForce;
		const FLOAT ZeroMul = 0.f;
		if (Vehicle->Location.Z <= Vehicle->WorldInfo->StallZ)	// AActor +0xEC+8 vs AWorldInfo +0x35C
		{
			if (Rise == 0.f)
			{
				// idle: Force -= (0*d, 0*d, d) with d = UpDamping * Velocity.Z
				const FLOAT UpDrag = UpDamping * VelUp;
				const FLOAT ZeroUpDrag = ZeroMul * UpDrag;
				Force.X = Force.X - ZeroUpDrag;
				Force.Y = Force.Y - ZeroUpDrag;
				Force.Z = Force.Z - UpDrag;
				if (bNewRandom && Vehicle->Role == ROLE_Authority)
				{
					// 0x1093DD40 = rand() / 32767 (appFrand); each value is (r - 0.5 + r - 0.5) * MaxRandForce
					DOUBLE R0 = appFrand();
					RandForce.X = (FLOAT)((R0 - 0.5 + R0 - 0.5) * MaxRandForce);
					DOUBLE R1 = appFrand();
					RandForce.Y = (FLOAT)((R1 - 0.5 + R1 - 0.5) * MaxRandForce);
					DOUBLE R2 = appFrand();
					RandForce.Z = (FLOAT)((R2 - 0.5 + R2 - 0.5) * MaxRandForce);
					DOUBLE R3 = appFrand();
					RandTorque.X = (FLOAT)((R3 - 0.5 + R3 - 0.5) * MaxRandForce);
					DOUBLE R4 = appFrand();
					RandTorque.Y = (FLOAT)((R4 - 0.5 + R4 - 0.5) * MaxRandForce);
					DOUBLE R5 = appFrand();
					RandTorque.Z = (FLOAT)((R5 - 0.5 + R5 - 0.5) * MaxRandForce);
					Force.X = Force.X + RandForce.X;
					Force.Y = RandForce.Y + Force.Y;
					Force.Z = RandForce.Z + Force.Z;
					Torque.X = RandTorque.X + 0.f;
					Torque.Y = RandTorque.Y + 0.f;
					Torque.Z = RandTorque.Z + 0.f;
				}
				goto HeadingControl;
			}
			RiseForce = MaxRiseForce * Rise;
		}
		else
		{
			const FLOAT DragLimit = UpDamping * -1.f * VelUp;
			const FLOAT DriveForce = MaxRiseForce * Rise;
			RiseForce = (DriveForce < (DOUBLE)DragLimit) ? DriveForce : DragLimit;
		}
		{
			const FLOAT ZeroRise = ZeroMul * RiseForce;
			Force.X = ZeroRise + Force.X;
			Force.Y = ZeroRise + Force.Y;
			Force.Z = RiseForce + Force.Z;
		}

HeadingControl:
		// heading control: turn towards the direction the driver is looking
		FRotator ViewRot(Vehicle->DriverViewPitch, Vehicle->DriverViewYaw, 0);	// ASVehicle +0x4E8 / +0x4EC (INT)
		const FVector ViewDir = ViewRot.Vector();	// 0x10A1D7C0
		const FLOAT CurrentHeading = HxGetHeadingAngle(Forward);
		const FLOAT ViewHeading = HxGetHeadingAngle(ViewDir);
		if (!bHeadingInitialized)
		{
			TargetHeading = CurrentHeading;
			bHeadingInitialized = TRUE;
		}
		FLOAT HeadingDelta = ViewHeading - TargetHeading;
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
		{
			const FLOAT MaxStep = MaxYawRate * DeltaTime;
			const FLOAT MinStep = -MaxStep;
			if (MinStep <= HeadingDelta)
			{
				if (!(MaxStep > HeadingDelta))
				{
					HeadingDelta = MaxStep;
				}
			}
			else
			{
				HeadingDelta = MinStep;
			}
		}
		TargetHeading = UnwindHeading(HeadingDelta + TargetHeading);	// 0x10D61160
		FLOAT TurnError = TargetHeading - CurrentHeading;
		if (TurnError <= 3.141592653589793)
		{
			if (TurnError < -3.141592653589793)
			{
				TurnError = (FLOAT)(TurnError + 6.283185307179586);
			}
		}
		else
		{
			TurnError = (FLOAT)(TurnError - 6.283185307179586);
		}

		// yaw torque
		FLOAT YawTorque = (FLOAT)(TurnError / 3.141592653589793 * TurnTorqueFactor);
		{
			const FLOAT MinT = -0.f - TurnTorqueMax;
			if (MinT <= (DOUBLE)YawTorque)
			{
				if (!(TurnTorqueMax > YawTorque))
				{
					YawTorque = TurnTorqueMax;
				}
			}
			else
			{
				YawTorque = MinT;
			}
		}
		{
			const FLOAT ZeroYaw = 0.f * YawTorque;
			Torque.X = ZeroYaw + Torque.X;
			Torque.Y = ZeroYaw + Torque.Y;
			Torque.Z = YawTorque + Torque.Z;
		}

		// roll torque: into the turn and into the strafe
		FLOAT RollTorque = (FLOAT)(-TurnError / 3.141592653589793 * RollTorqueTurnFactor + RollTorqueStrafeFactor * Steering);
		{
			const FLOAT MaxRoll = RollTorqueMax;
			const FLOAT MinRoll = -0.f - MaxRoll;
			if (MinRoll <= (DOUBLE)RollTorque)
			{
				if (!(MaxRoll > RollTorque))
				{
					RollTorque = MaxRoll;
				}
			}
			else
			{
				RollTorque = MinRoll;
			}
		}
		Torque.X = AxisX.X * RollTorque + Torque.X;
		Torque.Y = AxisX.Y * RollTorque + Torque.Y;
		Torque.Z = RollTorque * AxisX.Z + Torque.Z;

		// pitch torque from gas
		FLOAT PitchTorque = PitchTorqueFactor * Gas;
		{
			const FLOAT MaxPitch = PitchTorqueMax;
			const FLOAT MinPitch = -0.f - MaxPitch;
			if (MinPitch <= (DOUBLE)PitchTorque)
			{
				if (!(MaxPitch > PitchTorque))
				{
					PitchTorque = MaxPitch;
				}
			}
			else
			{
				PitchTorque = MinPitch;
			}
		}
		Torque.X = AxisY.X * PitchTorque + Torque.X;
		Torque.Y = AxisY.Y * PitchTorque + Torque.Y;
		Torque.Z = PitchTorque * AxisY.Z + Torque.Z;

		// pitch follows the view: (vehicle forward Z - view direction Z) * PitchViewCorrelation, about the right axis.
		// The second Vector() call's rotator is the vehicle's own Rotation (ecx = vehicle + 0xF8 in the exe)
		const FVector VehicleDir = Vehicle->Rotation.Vector();
		const FLOAT PitchCorrection = (VehicleDir.Z - ViewDir.Z) * PitchViewCorrelation;
		Torque.X = PitchCorrection * AxisY.X + Torque.X;
		Torque.Y = AxisY.Y * PitchCorrection + Torque.Y;
		Torque.Z = PitchCorrection * AxisY.Z + Torque.Z;

		// angular damping (turn damping switches to StrafeTurnDamping while strafing, if enabled)
		const FLOAT TurnDampingNow = (!bStrafeAffectsTurnDamping || Steering == 0.f) ? TurnDamping : StrafeTurnDamping;
		YawRateDamped = TurnDampingNow * YawRateDamped;
		{
			const FLOAT ZeroYawDamp = 0.f * YawRateDamped;
			Torque.X = Torque.X - ZeroYawDamp;
			Torque.Y = Torque.Y - ZeroYawDamp;
			Torque.Z = Torque.Z - YawRateDamped;
		}
		RollRate = RollDamping * RollRate;
		Torque.X = Torque.X - RollRate * AxisX.X;
		Torque.Y = Torque.Y - AxisX.Y * RollRate;
		Torque.Z = Torque.Z - RollRate * AxisX.Z;
		PitchRate = PitchDamping * PitchRate;
		Torque.X = Torque.X - AxisY.X * PitchRate;
		Torque.Y = Torque.Y - AxisY.Y * PitchRate;
		Torque.Z = Torque.Z - AxisY.Z * PitchRate;

		// ASVehicle vtable +1044 (slot 261, GetDampingForce; AHuxleyVehicleBase overrides it at 0x1120E2C0)
		const FVector Damping = Vehicle->GetDampingForce(Force);
		Force.X = Force.X - Damping.X;
		Force.Y = Force.Y - Damping.Y;
		Force.Z = Force.Z - Damping.Z;

		// hard air speed limit
		if (HardLimitAirSpeedScale > 0.f)
		{
			FLOAT Speed = Vehicle->Velocity.Y * Vehicle->Velocity.Y + Vehicle->Velocity.X * Vehicle->Velocity.X + Vehicle->Velocity.Z * Vehicle->Velocity.Z;
			Speed = appSqrt(Speed);
			const FLOAT SpeedLimit = Vehicle->AirSpeed * HardLimitAirSpeedScale;	// APawn +0x268
			if (Speed > SpeedLimit)
			{
				const FLOAT InvSpeed = 1.f / Speed;
				const FVector Dir(InvSpeed * Vehicle->Velocity.X, Vehicle->Velocity.Y * InvSpeed, InvSpeed * Vehicle->Velocity.Z);
				const FVector NewVelocity(Dir.X * SpeedLimit, Dir.Y * SpeedLimit, SpeedLimit * Dir.Z);
				Vehicle->Mesh->SetRBLinearVelocity(NewVelocity, FALSE);	// APawn::Mesh +0x358, component vtable +396 (slot 99)
			}
		}

		Vehicle->AddForce(FVector(Force.X, Force.Y, Force.Z));	// vtable +1048 (slot 262)
		Vehicle->AddTorque(FVector(Torque.X, Torque.Y, Torque.Z));	// vtable +1056 (slot 264)

		// wheels are released while driving (USVehicleWheel::BrakeTorque +0x58); the exe dereferences every entry unchecked
		for (INT WheelIndex = 0; WheelIndex < Vehicle->Wheels.Num(); WheelIndex++)
		{
			Vehicle->Wheels(WheelIndex)->BrakeTorque = 0.f;
		}
	}
	else if (bStabilizeStops)
	{
		// parked: wheels brake with StoppedBrakeTorque (+0x138), and the stabilisation force/torque hold the vehicle still
		for (INT WheelIndex = 0; WheelIndex < Vehicle->Wheels.Num(); WheelIndex++)
		{
			Vehicle->Wheels(WheelIndex)->BrakeTorque = StoppedBrakeTorque;
		}

		const FVector StopForce = GetStabilizationForce(Vehicle, DeltaTime, TRUE);	// vtable +356
		const FLOAT StopForceSq = StopForce.Y * StopForce.Y + StopForce.X * StopForce.X + StopForce.Z * StopForce.Z;
		if (StopForceSq > 0.25f)
		{
			Vehicle->AddForce(FVector(StopForce.X, StopForce.Y, StopForce.Z));
		}

		const FVector StopTorque = GetStabilizationTorque(Vehicle, DeltaTime, TRUE);	// vtable +360
		const FLOAT StopTorqueSq = StopTorque.Y * StopTorque.Y + StopTorque.X * StopTorque.X + StopTorque.Z * StopTorque.Z;
		if (StopTorqueSq > 0.25f)
		{
			Vehicle->AddTorque(FVector(StopTorque.X, StopTorque.Y, StopTorque.Z));
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_TankTread
-----------------------------------------------------------------------------*/

// 0x11212F20  slot 69 +276  (USkelControlBase::TickSkelControl override)
// Tank tread follower: traces down from the tread bone (and sideways for AlternateScanOffsets) to find how far the
// ground is from the bone, then eases Adjustment towards that over time. Only runs while the owner moves
// (velocity squared above 10).
void UHuxleySkelControl_TankTread::TickSkelControl(FLOAT DeltaSeconds, USkeletalMeshComponent* SkelComp)
{
	if (SkelComp && !bInitialized && (TreadBone != NAME_None))	// +0xCC bit 0; FName Index/Number at +0xA4/+0xA8
	{
		TreadIndex = SkelComp->MatchRefBone(TreadBone);	// 0x10B59990 (needs the mesh at SkelComp+0x1D8)
		if (TreadIndex == -1)
		{
			// the exe prints the name straight from the name table entry (+16)
			debugf(TEXT("Bone not found: %s"), *TreadBone.ToString());	// 0x1096BA00(GLog, ...)
		}
		bInitialized = TRUE;
		Adjustment = 0.f;
		TargetAdjustment = 0.f;
	}

	USkelControlBase::TickSkelControl(DeltaSeconds, SkelComp);	// 0x10B51360

	if (bInitialized)
	{
		if (TreadIndex != -1)
		{
			AActor* Owner = SkelComp->GetOwner();	// UActorComponent::Owner +0x54 (protected in the reference header)
			if (Owner)
			{
				const FLOAT OwnerSpeedSq = Owner->Velocity.Y * Owner->Velocity.Y + Owner->Velocity.X * Owner->Velocity.X + Owner->Velocity.Z * Owner->Velocity.Z;
				if (OwnerSpeedSq > 10.f)
				{
					// reference-pose position of the tread bone, scaled by the owner's DrawScale * DrawScale3D
					const FLOAT DrawScaleNow = Owner->DrawScale;
					const FLOAT ScaleX = Owner->DrawScale3D.X * DrawScaleNow;
					const FLOAT ScaleY = Owner->DrawScale3D.Y * DrawScaleNow;
					const FLOAT ScaleZ = DrawScaleNow * Owner->DrawScale3D.Z;
					const FVector& BonePos = SkelComp->SkeletalMesh->RefSkeleton(TreadIndex).BonePos.Position;	// FMeshBone 68 bytes, position at +28
					const FLOAT RefX = BonePos.X * ScaleX;
					const FLOAT RefY = BonePos.Y * ScaleY;
					const FLOAT RefZ = BonePos.Z * ScaleZ;

					// owner matrix (vtable +400, AActor::LocalToWorld) and component matrix, both with scaling removed
					FMatrix OwnerMatrix = Owner->LocalToWorld();
					OwnerMatrix.RemoveScaling(1.e-8f);	// 0x10957060
					FMatrix CompMatrix = SkelComp->LocalToWorld;	// +0x70, 64 bytes copied
					CompMatrix.RemoveScaling(1.e-8f);

					// trace start: bone position pushed SpaceAbove up along the owner's Z; end: SpaceBelow down.
					// (the exe multiplies the unused rows by 0.0 and adds them in, i.e. TransformNormal(0,0,Space))
					const FVector UpOffset = OwnerMatrix.TransformNormal(FVector(0.f, 0.f, SpaceAbove));
					const FVector DownOffset = OwnerMatrix.TransformNormal(FVector(0.f, 0.f, SpaceBelow));
					const FVector BoneWorld = CompMatrix.TransformFVector(FVector(RefX, RefY, RefZ));
					const FVector TraceStart(BoneWorld.X + UpOffset.X, BoneWorld.Y + UpOffset.Y, BoneWorld.Z + UpOffset.Z);
					const FVector TraceEnd(BoneWorld.X - DownOffset.X, BoneWorld.Y - DownOffset.Y, BoneWorld.Z - DownOffset.Z);

					// centre scan: sideways offset (0, CenterOffset, 0)
					TargetAdjustment = TraceTreadHeight(TraceStart, TraceEnd, FVector(0.f, CenterOffset, 0.f), Owner);	// 0x1120F640

					// which way is the owner moving? decides which of the extra scan offsets matter
					const FVector OwnerDir = Owner->Rotation.Vector();	// ecx = Owner + 0xF8
					const FLOAT DirDot = OwnerDir.Y * Owner->Velocity.Y + Owner->Velocity.X * OwnerDir.X + OwnerDir.Z * Owner->Velocity.Z;
					bLastDirWasBackwards = (DirDot < 0.f);

					for (INT ScanIndex = 0; ScanIndex < AlternateScanOffsets.Num(); ScanIndex++)
					{
						if (bAlwaysScan
							|| (bLastDirWasBackwards && AlternateScanOffsets(ScanIndex) < 0.f)
							|| (!bLastDirWasBackwards && AlternateScanOffsets(ScanIndex) > 0.f))
						{
							const FLOAT ScanResult = TraceTreadHeight(TraceStart, TraceEnd, FVector(AlternateScanOffsets(ScanIndex), CenterOffset, 0.f), Owner);
							if (ScanResult > (DOUBLE)TargetAdjustment)
							{
								TargetAdjustment = ScanResult;
							}
						}
					}

					// ease Adjustment towards the target at 4 per second (0x10957360 = Clamp<FLOAT>(Value, Min, Max))
					const FLOAT Current = Adjustment;
					const FLOAT Target = TargetAdjustment;
					if (Current > (DOUBLE)Target)
					{
						const FLOAT Eased = (FLOAT)((DOUBLE)Current - (Current - Target) * DeltaSeconds * 4.0);
						Adjustment = Clamp<FLOAT>(Eased, Target, Current);
					}
					else if (Target > (DOUBLE)Current)
					{
						const FLOAT Eased = (FLOAT)((DOUBLE)Current + (Target - Current) * DeltaSeconds * 4.0);
						Adjustment = Clamp<FLOAT>(Eased, Current, Target);
					}
				}
			}
		}
	}
}

#endif // RECOMP_PENDING_DECLS
