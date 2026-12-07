// HuxleyGap_12.cpp -- slice 12 of the unattributed functions in Huxley's code range (huxleygap.tags.tsv idx 996-1134,
// huxleygap.c lines 21286-23292, 139 functions: 0x111DC9C0 - 0x111DD6A0 and 0x1120A900 - 0x1120C520).
//
// Mostly generated code (IMPLEMENT_CLASS pieces, event wrappers, deleting destructors, TArray accessors, return-this stubs);
// those are only listed in HuxleyGap_12.NOTES.md. The real code is the small vehicle overrides of huxleyvehicle.cpp
// (AHuxleyVehicle, AHuxleyAirVehicle, AHuxleyCityPersonalVehicle, AHuxleyWeaponPawn, AHuxleySpawnPoolBase, the sim classes,
// the damage skel controls, the wheel) and one UI helper (0x111DD530).
//
// Definitions whose declaration is not in the generated headers yet sit inside #if RECOMP_PENDING_DECLS (see the .decls file).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

/*-----------------------------------------------------------------------------
	huxleyui.cpp helper
-----------------------------------------------------------------------------*/

// 0x111DD530  usercall, the TArray<FSubProvider>* arrives in EAX, FieldName on the stack (2 ints), cdecl-style cleanup by the caller
// (called by 0x111DD8C0 = UHuxleyUIStructDataProvider::GetElementCount thunk and by 0x111F7640 UHuxleyUIDynamicDataProvider::GetElementCount).
// The number of elements of a field is the highest ArrayIndex registered for it plus one; both callers' bodies are already
// written inline (HuxleyUI_01.cpp / HuxleyUI_10.cpp), this is the out-of-line copy the exe also contains.
INT HuxleyUI_GetSubProviderElementCount(const TArray<FSubProvider>& SubProviders, FName FieldName)
{
	INT Highest = -1;
	for (INT Index = 0; Index < SubProviders.Num(); Index++)
	{
		if (SubProviders(Index).PropertyName == FieldName && SubProviders(Index).ArrayIndex > Highest)
		{
			Highest = SubProviders(Index).ArrayIndex;
		}
	}
	return Highest + 1;
}

/*-----------------------------------------------------------------------------
	UHuxleyVehicleWheel  (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1120A900  vtable +280 (slot 70)  USVehicleWheel::WantsParticleComponent override
// Wheels with material specific effects always want the particle component; the rest ask the base (0x10C0D7F0 =
// WheelParticleSystem && WheelParticleComp).
UBOOL UHuxleyVehicleWheel::WantsParticleComponent()
{
	if (bUseMaterialSpecificEffects)		// +0x11C bit 0
	{
		return TRUE;
	}
	return USVehicleWheel::WantsParticleComponent();		// 0x10C0D7F0 (the exe turns a non-zero result into 1)
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyVehicleSimTank  (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1120A920  vtable +352 (slot 88)  USVehicleSimBase::GetEngineOutput override: 2.5 * (|LeftTrackVel| + |RightTrackVel|).
// The two absolute values are rounded to float, the sum and the scale are done in double, the result is returned as float.
FLOAT UHuxleyVehicleSimTank::GetEngineOutput(ASVehicle* Vehicle)
{
	const FLOAT Left = (FLOAT)fabs(LeftTrackVel);		// +0xCC
	const FLOAT Right = (FLOAT)fabs(RightTrackVel);		// +0xD0
	return (FLOAT)(((DOUBLE)Left + (DOUBLE)Right) * 2.5);
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyVehicle  (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

// 0x1120A950  vtable +1100 (slot 275)  DrawVehicleIcon (script native, header declares it)
// Draws the team icon (VehicleIconTexture + VehicleIconCoords[TeamNum]) centred on IconLocation.XY, IconWidth wide and keeping the
// aspect ratio of the coordinates. IconAlpha and PlayerOwner are not used by the exe. CurX/CurY are set even when no texture is set.
void AHuxleyVehicle::DrawVehicleIcon(UCanvas* Canvas, FVector IconLocation, FLOAT IconWidth, FLOAT IconAlpha, AHuxleyPlayerController* PlayerOwner, BYTE TeamNum, FLinearColor DrawColor)
{
	const FTextureCoordinates& Coords = VehicleIconCoords[TeamNum];		// +0x63C + 16 * TeamNum (the exe does no range check on the BYTE)
	const FLOAT Ratio = Coords.VL / Coords.UL;
	const FLOAT HalfWidth = 0.5f * IconWidth;
	const FLOAT X = IconLocation.X - HalfWidth;
	const FLOAT Y = IconLocation.Y - HalfWidth * Ratio;
	Canvas->CurX = X;
	Canvas->CurY = Y;
	if (VehicleIconTexture)		// +0x638
	{
		Canvas->DrawTile(VehicleIconTexture, X + Canvas->OrgX, Y + Canvas->OrgY, IconWidth, Ratio * IconWidth,		// 0x10CB9250 = UCanvas::DrawTile
			Coords.U, Coords.V, Coords.UL, Coords.VL, DrawColor);
	}
}

// 0x1120AA60  vtable +1024 (slot 256)  AVehicle::GetMaxRiseForce override: constant (AHuxleyMultiVehicle overrides it at 0x11218C80)
#if RECOMP_PENDING_DECLS
FLOAT AHuxleyVehicle::GetMaxRiseForce()
{
	return 100.0f;
}
#endif

// 0x1120AA70  vtable +1096 (slot 274)  InUseableRange (script native, header declares it)
// True when the player's pawn is closer than this vehicle's cylinder radius + height + the pawn's VehicleCheckRadius.
// QUIRK: false (not an assert) when PC, PC->Pawn or the cylinder are missing.
UBOOL AHuxleyVehicle::InUseableRange(AHuxleyPlayerController* PC, FLOAT Dist)
{
	if (PC)
	{
		APawn* PlayerPawn = PC->Pawn;		// AController +0x1C4
		if (PlayerPawn)
		{
			if (CylinderComponent && CylinderComponent->CollisionRadius + CylinderComponent->CollisionHeight + PlayerPawn->VehicleCheckRadius > Dist)		// +0x35C; +0x1CC, +0x1C8; pawn +0x370
			{
				return TRUE;
			}
		}
	}
	return FALSE;
}

// 0x1120AAC0  vtable +1116 (slot 279)  native GetAlternateLockTarget: none in the base class
AActor* AHuxleyVehicle::GetAlternateLockTarget()
{
	return NULL;
}

// 0x1120AB20  vtable +1084 (slot 271)  ForceWeaponRotation: forwards to the virtual at +1120 (slot 280, 0x1121CBA0; name is a guess, see HuxleyVehicle_02.decls)
void AHuxleyVehicle::ForceWeaponRotation(INT SeatIndex, FRotator NewRotation)
{
	SetSeatWeaponRotation(SeatIndex, NewRotation);
}

// 0x1120AB50  vtable +316 (slot 79)  AActor::GetTeamNum override (native GetTeamNum): the controller's / driver's team when there is one,
// otherwise the vehicle's own Team (+0x565). 255 is the "no team" result of the base (0x10B69DD0 = APawn::GetTeamNum).
BYTE AHuxleyVehicle::GetTeamNum()
{
	const BYTE BaseTeam = APawn::GetTeamNum();		// 0x10B69DD0
	if (BaseTeam == 255)
	{
		return Team;
	}
	return BaseTeam;
}

/*-----------------------------------------------------------------------------
	AHuxleyAirVehicle / AHuxleyCityPersonalVehicle  (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

// 0x1120AB70  vtable +308 (slot 77)  GetGravityZ (script native, header declares it)
// A driven air vehicle (AVehicle bit 0 at +0x3B8 = bDriving) feels almost no gravity.
FLOAT AHuxleyAirVehicle::GetGravityZ()
{
	if (bDriving)
	{
		return -0.1f;
	}
	return AActor::GetGravityZ();		// 0x10BC5DE0
}

#if RECOMP_PENDING_DECLS
// 0x1120ABA0  vtable +308 (slot 77)  AActor::GetGravityZ override of the city personal vehicle (the base class's AirVehicle override is not called)
// World gravity scaled by the world's rigid body gravity scale and the script's CustomGravityScale (+0xB58).
// 0x10AD0C00 = UWorld::GetGravityZ (WorldInfo's virtual +308).
FLOAT AHuxleyCityPersonalVehicle::GetGravityZ()
{
	return GWorld->GetGravityZ() * (WorldInfo->RBPhysicsGravityScaling * CustomGravityScale);		// WorldInfo +0xA0, RBPhysicsGravityScaling +0x36C
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyMultiVehicleSim_Car  (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1120AAD0  vtable +356 (slot 89)  USVehicleSimCar::UpdateHandbrake override (called from ProcessCarInput 0x10DE5E30, which this class
// calls from its own ProcessCarInput): bOutputHandbrake follows "Rise > 0" unless the player is holding the handbrake down.
void UHuxleyMultiVehicleSim_Car::UpdateHandbrake(ASVehicle* Vehicle)
{
	if (!Vehicle->bHoldingDownHandbrake)		// ASVehicle +0x450 bit 12 (0x1000)
	{
		Vehicle->bOutputHandbrake = Vehicle->Rise > 0.0f;		// bit 11 (0x800); AVehicle::Rise +0x3E0
	}
}

// 0x1120ABD0  vtable +336 (slot 84)  USVehicleSimBase::ProcessCarInput override
// Runs the stock car input (0x10DE5E30, UnCar.cpp), then copies the view angles the driver look-around uses: a locally
// (human-) controlled vehicle takes the controller's pitch/yaw, everything else the vehicle's own.
void UHuxleyMultiVehicleSim_Car::ProcessCarInput(ASVehicle* Vehicle)
{
	USVehicleSimCar::ProcessCarInput(Vehicle);		// 0x10DE5E30
	if (Vehicle->IsHumanControlled())		// PORT3240: retail 0x1120ABDD calls 0x10B698E0 = APawn::IsHumanControlled (Controller && Controller->GetAPlayerController(), vtable +708)
	{
		Vehicle->DriverViewPitch = Vehicle->Controller->Rotation.Pitch;		// ASVehicle +0x4E8 / +0x4EC; controller +0xF8 / +0xFC
		Vehicle->DriverViewYaw = Vehicle->Controller->Rotation.Yaw;
	}
	else
	{
		Vehicle->DriverViewPitch = Vehicle->Rotation.Pitch;		// vehicle +0xF8 / +0xFC
		Vehicle->DriverViewYaw = Vehicle->Rotation.Yaw;
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyMultiVehicleSim_Wheelboard  (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1120B0C0  vtable +356 (slot 89, new in this class; USVehicleSimBase has no slot 89)  returns TRUE, one stack argument (retn 4)
// Nothing in the exe was seen calling it. Name and argument are guesses (UnknownSlot89, ASVehicle* because every other sim virtual takes it).
UBOOL UHuxleyMultiVehicleSim_Wheelboard::UnknownSlot89(ASVehicle* Vehicle)
{
	return TRUE;
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyWeaponPawn  (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1120AB90  vtable +848 (slot 212)  APawn::GetVehicleBase override: the vehicle this weapon seat belongs to (MyVehicle, +0x558)
AVehicle* AHuxleyWeaponPawn::GetVehicleBase()
{
	return MyVehicle;
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleySpawnPoolBase  (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

// 0x1120AC30  vtable +1124 (slot 281)  SetLocationForce (script native, header declares it): moves the pool without collision tests
void AHuxleySpawnPoolBase::SetLocationForce(FVector vNewLoc)
{
	GWorld->FarMoveActor(this, vNewLoc, FALSE, FALSE, FALSE);		// 0x10B7C410 (UnLevAct.cpp, "Actor!=NULL"): bTest, bNoCheck, bAttachedMove all 0
}

// 0x1120AC50  vtable +316 (slot 79)  GetTeamNum (script native, header declares it): the pool's TeamIndex (+0xBA8)
BYTE AHuxleySpawnPoolBase::GetTeamNum()
{
	return TeamIndex;
}

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_Damage / UHuxleySkelControl_DamageSpring  (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1120AC60  vtable +276 (slot 69)  USkelControlBase::TickSkelControl override
// Finds the owner vehicle once (slot 80, 0x11221C90, name is a guess), then drives ControlStrength from the vehicle's health:
// 1.0 while the part is broken, 0 below ActivationThreshold, otherwise the missing health fraction.
void UHuxleySkelControl_Damage::TickSkelControl(FLOAT DeltaSeconds, USkeletalMeshComponent* SkelComp)
{
	Super::TickSkelControl(DeltaSeconds, SkelComp);		// 0x10B51360
	if (!bInitialized)		// +0xCC bit 0
	{
		bInitialized = FindOwnerVehicle(SkelComp);		// vtable +320 (slot 80); only bit 0 of the result is kept
	}
	if (bInitialized && OwnerVehicle)		// OwnerVehicle +0xD0
	{
		const FLOAT Health = HealthPerc;		// +0xD4
		if (Health >= 1.0f)
		{
			bIsBroken = FALSE;			// +0x110 bits 0 and 1 cleared together (&= ~3)
			bIsBreaking = FALSE;
		}
		if (bIsBroken)
		{
			ControlStrength = 1.0f;		// +0x50
		}
		else if (ActivationThreshold <= Health)		// +0xE0 (the exe compares in double)
		{
			ControlStrength = 0.0f;
		}
		else
		{
			ControlStrength = 1.0f - Health;
		}
	}
}

// 0x1120AD10  vtable +292 (slot 73)  USkelControlBase::GetBoneScale override (also used by _DamageHinge and _DamageSpring)
// Not scaled in the editor; a dead part (HealthPerc 0) uses DeathBoneScale, a broken one DamageBoneScale, otherwise the stock BoneScale.
FLOAT UHuxleySkelControl_Damage::GetBoneScale(INT BoneIndex, USkeletalMeshComponent* SkelComp)
{
	if (GIsEditor && !GIsGame)
	{
		return BoneScale;		// +0x84
	}
	if (HealthPerc == 0.0f)		// +0xD4
	{
		return DeathBoneScale;		// +0x134
	}
	if (bIsBroken)		// +0x110 bit 0
	{
		return DamageBoneScale;		// +0xD8
	}
	return BoneScale;
}

// 0x1120AD60  vtable +276 (slot 69)  USkelControlBase::TickSkelControl override of the spring variant
// After the base damage tick, a part that is intact and initialised springs its three bone rotation angles with the owner's angular
// velocity (VState.RBState.AngVel): pitch with Y, roll with X, yaw with Z. QUIRK: OwnerVehicle is not null-checked here
// (Initialized implies it was found).
void UHuxleySkelControl_DamageSpring::TickSkelControl(FLOAT DeltaSeconds, USkeletalMeshComponent* SkelComp)
{
	UHuxleySkelControl_Damage::TickSkelControl(DeltaSeconds, SkelComp);		// 0x1120AC60
	if (!bIsBroken && bInitialized)		// +0x110 bit 0, +0xCC bit 0
	{
		const FLOAT AngVelX = OwnerVehicle->VState.RBState.AngVel.X;		// vehicle +0x518 / +0x51C / +0x520
		const FLOAT AngVelY = OwnerVehicle->VState.RBState.AngVel.Y;
		const FLOAT AngVelZ = OwnerVehicle->VState.RBState.AngVel.Z;
		BoneRotation.Pitch = UpdateSpringAngle(CurrentAngle.Pitch, AngVelY, (FLOAT)MinAngle.Pitch, (FLOAT)MaxAngle.Pitch);		// vtable +324 (slot 81); BoneRotation +0xB8
		BoneRotation.Roll = UpdateSpringAngle(CurrentAngle.Roll, AngVelX, (FLOAT)MinAngle.Roll, (FLOAT)MaxAngle.Roll);			// +0xC0
		BoneRotation.Yaw = UpdateSpringAngle(CurrentAngle.Yaw, AngVelZ, (FLOAT)MinAngle.Yaw, (FLOAT)MaxAngle.Yaw);				// +0xBC
	}
}
#endif
