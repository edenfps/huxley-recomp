// HuxleyGap_15.cpp - huxleygap slice 15 (functions idx 1279-1372 of huxleygap.tags.tsv, huxleygap.c lines 26849-28752,
// 0x112299C0 - 0x1122D81F).
// Real code in this slice (23 functions written):
//   huxleyaisequence.cpp      AHuxleyAI_Drone::AttachAISequence body
//   huxleyitemtransaction.cpp UHuxleyItemTransaction::Init
//   huxleynetworktransaction.cpp UHuxleyNetworkTransaction::Init
//   huxleyradardom.cpp        PlayerStart PreBeginPlay, RocketTowerBase (IsValidEnemyTargetFor, rotateToward, a dead physFlying copy),
//                             RocketTowerController::UpdatePawnRotation, RadarBaseNative (NativePostRenderFor, TickSpecial)
//   huxleypawn.cpp            AHuxleyPawn: GetGravityZ, SetBase, HasAudibleAmbientSound, performPhysics, IsEditor, DrawArrow, ForceMove,
//                             IsInvisible/SetVisible, InitRagdoll; AHuxleyEnemyCharacter::RemoveController;
//                             AHuxleyCharacter::UpdateFootAimNode; AHuxleyMultiCharacter::SetEnableInterAct
// Everything else (IMPLEMENT_CLASS pieces, deleting dtors, InternalConstructors, TArray helpers, Cast<>, return-this stubs, the
// RadarBaseNative destructor body) and two empty virtuals whose slots have no name is only listed in HuxleyGap_15.NOTES.md.
// Definitions that need a declaration the generated headers do not have are inside RECOMP_PENDING_DECLS (HuxleyGap_15.decls).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// ---- globals outside this slice ----
extern INT GHuxleyAITemplateCounter;		// 0x123F12EC  serial number used for the "AITemplate%d" wrapper sequence names (file static of huxleyaisequence.cpp)
// GWorld = 0x123DA1FC; GIsEditor: engine globals, declared by the engine headers.

/*-----------------------------------------------------------------------------
	AHuxleyAI_Drone   (huxleyaisequence.cpp)
-----------------------------------------------------------------------------*/

// 0x112299C0  [AHuxleyAI_Drone::execAttachAISequence body]
//   Builds the name "AITemplate<N>" with a process-wide counter (the counter advances on every call, both branches), then either
//   instantiates the sequence for the first time (AISequenceInstance == NULL) or re-attaches the existing instance.
void AHuxleyAI_Drone::AttachAISequence(USequence* pSeqObj)
{
	FString InstanceName = FString::Printf(TEXT("AITemplate%d"), GHuxleyAITemplateCounter);		// 0x1093FF10
	if (AISequenceInstance == NULL)
	{
		InstantiateAISequence(pSeqObj, InstanceName);		// 0x11228700
	}
	else
	{
		ReattachAISequence(pSeqObj);						// 0x11229160 (pSeqObj unused by the callee)
	}
	++GHuxleyAITemplateCounter;
}

/*-----------------------------------------------------------------------------
	UHuxleyItemTransaction   (huxleyitemtransaction.cpp)
-----------------------------------------------------------------------------*/

// 0x11229A50  vtable +276 (slot 69) = Init(UHuxleySubsystem*), retn 4
//   Stores the subsystem and zeroes the transaction scratch fields. Only these five are touched; byInven, byCell2 and byTradeSlot
//   keep whatever they had (the object is zero-initialised by the allocator anyway).
void UHuxleyItemTransaction::Init(UHuxleySubsystem* System)
{
	m_refSystem = System;
	m_stTransaction.LastSent = 0;			// +0x51
	m_stTransaction.nItemID = 0;			// +0x44
	m_stTransaction.nItemNum = 0;			// +0x48
	m_stTransaction.byCell = 0;				// +0x4D
	m_stTransaction.byArmorCell = 0;		// +0x4F
}

/*-----------------------------------------------------------------------------
	UHuxleyNetworkTransaction   (huxleynetworktransaction.cpp)
-----------------------------------------------------------------------------*/

// 0x1122A110  vtable +276 (slot 69) = Init(UHuxleySubsystem*), retn 4 (the exe also leaves the argument in eax; the script event returns void)
void UHuxleyNetworkTransaction::Init(UHuxleySubsystem* System)
{
	m_refSystem = System;
	m_stTransaction.LastSent = 0;			// +0x44
}

/*-----------------------------------------------------------------------------
	AHuxleyRadarDomPlayerStart   (huxleyradardom.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1122A440  vtable +476 (slot 119) = AActor::PreBeginPlay override
//   Squad points are never radar start points of type 1 (the type is forced to 0); and only type-1 starts stay enabled.
//   bEnabled is the first bit of the dword at +0x2A0 (APlayerStart), bSquadPoint bit 1 of the dword at +0x2B4.
void AHuxleyRadarDomPlayerStart::PreBeginPlay()
{
	Super::PreBeginPlay();					// 0x10B76A40
	if (bSquadPoint)
	{
		RadarPlayerStartType = 0;
	}
	if (RadarPlayerStartType != 1)
	{
		bEnabled = FALSE;
	}
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyRadarDomRocketTowerBase   (huxleyradardom.cpp)
-----------------------------------------------------------------------------*/

// 0x1122A490  vtable +800 (slot 200) = IsValidEnemyTargetFor, retn 8: a rocket tower is never a valid enemy target
UBOOL AHuxleyRadarDomRocketTowerBase::IsValidEnemyTargetFor(const APlayerReplicationInfo* PRI, UBOOL bNoPRIisEnemy) const
{
	return FALSE;
}

#if RECOMP_PENDING_DECLS
// 0x1122B3F0  vtable +872 (slot 218) = APawn::rotateToward(FVector FocalPoint) override, retn 0xC (exe returns eax = 0)
//   Points the tower at the focal point: DesiredRotation = (FocalPoint - Location).Rotation(), then the yaw is masked to 16 bits
//   (only the high word of Yaw is cleared; this is the "&= 0xFFFF" part) and the pitch is forced to 0, so the tower only turns
//   around its vertical axis. The decompiler drops the subtraction; the disassembly has fsub [esi+0ECh/0F0h/0F4h].
void AHuxleyRadarDomRocketTowerBase::rotateToward(FVector FocalPoint)
{
	FVector Dir(FocalPoint.X - Location.X, FocalPoint.Y - Location.Y, FocalPoint.Z - Location.Z);
	DesiredRotation = Dir.Rotation();		// 0x10A19BE0
	DesiredRotation.Yaw &= 0xFFFF;
	DesiredRotation.Pitch = 0;
}

// 0x1122B130  UNREFERENCED (no xref, no vtable slot). A reduced copy of APawn::physFlying: acceleration direction, CalcVelocity with
//   AirSpeed and half the volume's fluid friction, then one MoveActor of (Velocity + ZoneVelocity) * deltaTime. No iterations loop,
//   no landing logic. Owner and name are GUESSES (it sits between the RocketTowerController and RocketTowerBase code of
//   huxleyradardom.cpp; the code uses this->Velocity/Acceleration/AirSpeed so any APawn would do). Returns the MoveActor result.
INT AHuxleyRadarDomRocketTowerBase::PhysFlyingUnused(FLOAT deltaTime, INT Iterations)
{
	FVector AccelDir = Acceleration.SafeNormal();
	CalcVelocity(AccelDir, deltaTime, AirSpeed, PhysicsVolume->FluidFriction * 0.5f, 1, 0, 0);		// virtual +1000 (slot 250)
	bJustTeleported = FALSE;
	FVector Adjusted((Velocity.X + PhysicsVolume->ZoneVelocity.X) * deltaTime,
					 (Velocity.Y + PhysicsVolume->ZoneVelocity.Y) * deltaTime,
					 (Velocity.Z + PhysicsVolume->ZoneVelocity.Z) * deltaTime);
	FCheckResult Hit(1.f);
	return GWorld->MoveActor(this, Adjusted, Rotation, 0, Hit);		// 0x10B79B80
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyRadarDomRocketTowerController   (huxleyradardom.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1122A4A0  vtable +896 (slot 224) = AController::UpdatePawnRotation override
//   Same as AController::UpdatePawnRotation without the pitch/yaw bookkeeping: look at the focus actor, let the pawn rotate toward
//   the focal point (virtual +872, the tower's rotateToward above) and copy the pawn's rotation back.
void AHuxleyRadarDomRocketTowerController::UpdatePawnRotation()
{
	if (Focus)
	{
		FocalPoint = Focus->Location;
	}
	Pawn->rotateToward(FocalPoint);
	Rotation = Pawn->Rotation;
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyRadarDomRadarBaseNative   (huxleyradardom.cpp)
-----------------------------------------------------------------------------*/

// 0x1122B7F0  vtable +324 (slot 81) = NativePostRenderFor, retn 0x20
//   Posts the script event PostRenderFor (generated wrapper 0x10B11220) when the radar base is in front of the camera, the viewer is
//   a local player who can see it (or the actor ignores visibility) and the controller's LODDistanceFactor-scaled squared distance lies
//   between MinBeaconDistance squared and MaxBeaconDistance squared (AHuxleyGameObjective +0x38C / +0x388).
void AHuxleyRadarDomRadarBaseNative::NativePostRenderFor(APlayerController* PC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir)
{
	FVector ToActor;
	ToActor.X = Location.X - CameraPosition.X;
	ToActor.Y = Location.Y - CameraPosition.Y;
	ToActor.Z = Location.Z - CameraPosition.Z;
	const FLOAT Facing = CameraDir.Y * ToActor.Y + ToActor.X * CameraDir.X + CameraDir.Z * ToActor.Z;
	if (Facing > 0.0f && PC)
	{
		ULocalPlayer* LP = Cast<ULocalPlayer>(PC->Player);		// 0x10B14FF0
		if (LP && (bPostRenderIfNotVisible || LP->GetActorVisibility(this)))		// 0x10B36CE0
		{
			FVector FromActor;
			FromActor.X = CameraPosition.X - Location.X;
			FromActor.Y = CameraPosition.Y - Location.Y;
			FromActor.Z = CameraPosition.Z - Location.Z;
			const FLOAT DistSq = FromActor.Y * FromActor.Y + FromActor.X * FromActor.X + FromActor.Z * FromActor.Z;
			const FLOAT LODScale = PC->LODDistanceFactor;
			if (LODScale * LODScale * DistSq <= MaxBeaconDistance * MaxBeaconDistance)
			{
				if (MinBeaconDistance * MinBeaconDistance <= DistSq * (LODScale * LODScale))
				{
					eventPostRenderFor(PC, Canvas, CameraPosition, CameraDir);		// 0x10B11220
				}
			}
		}
	}
}

#if RECOMP_PENDING_DECLS
// Helper for TickSpecial below (inlined in the exe, written twice: once per stair side, once per direction). One stair of one
// board: stair 0 of each side simply moves by its own SpeedRate; every other stair follows the one before it.
//   bRising  (DirVecZ >= 0): a stair keeps moving until it is HeightOfStair above its predecessor, then is snapped to exactly that
//   !bRising (DirVecZ <  0): a stair keeps moving until it reaches its predecessor's height, then is snapped onto it
static void HuxRadarMoveStair(AHuxleyRadarDomRadarBoardNative* Board, AHuxleyRadarDomRadarStairNative** Stairs, INT Index, FLOAT Delta, UBOOL bRising)
{
	AHuxleyRadarDomRadarStairNative* Stair = Stairs[Index];
	if (!Stair)
	{
		return;
	}
	if (Index == 0)
	{
		const FLOAT Speed = Stair->SpeedRate;
		const FLOAT Zero = 0.0f * Speed;
		Stair->Move(FVector(Zero, Zero, Speed * Delta));
		return;
	}
	AHuxleyRadarDomRadarStairNative* Prev = Stairs[Index - 1];
	if (!Prev)
	{
		return;
	}
	const FLOAT PrevZ = Prev->Location.Z;
	if (bRising)
	{
		if (PrevZ - Stair->Location.Z < Board->HeightOfStair)
		{
			const FLOAT Speed = Stair->SpeedRate;
			const FLOAT Zero = 0.0f * Speed;
			Stair->Move(FVector(Zero, Zero, Speed * Delta));
		}
		else
		{
			Stair->SetLocation(FVector(Stair->Location.X, Stair->Location.Y, PrevZ - Board->HeightOfStair));		// 0x10BB5340
		}
	}
	else
	{
		if (Stair->Location.Z <= PrevZ)
		{
			const FLOAT Speed = Stair->SpeedRate;
			const FLOAT Zero = 0.0f * Speed;
			Stair->Move(FVector(Zero, Zero, Speed * Delta));
		}
		else
		{
			Stair->SetLocation(FVector(Stair->Location.X, Stair->Location.Y, PrevZ));
		}
	}
}

// 0x1122CE70  vtable +444 (slot 111) = AActor::TickSpecial override
//   While the radar base moves vertically (DirVecZ != 0): move the base itself, then every linked radar board by the same amount,
//   and walk both stair columns (10 stairs per side, left side first) of each board. Move() is the sliding AActor::Move 0x10BC6F50,
//   SetLocation is 0x10BB5340. The Super call is the empty AActor::TickSpecial (nullsub_13) and only happens in this branch.
//   QUIRK: the link loop stops after 8 entries although RadarBaseLink has MAXNUMLINKS = 12 slots (it also stops at the first NULL).
void AHuxleyRadarDomRadarBaseNative::TickSpecial(FLOAT DeltaSeconds)
{
	if (DirVecZ != 0.0f)
	{
		const FLOAT Delta = (FLOAT)(DirVecZ * DeltaSeconds + 0.0);
		Move(FVector(0.0f, 0.0f, Delta));
		for (INT LinkIndex = 0; LinkIndex < 8; LinkIndex++)
		{
			if (!RadarBaseLink[LinkIndex].LinkObject)
			{
				break;
			}
			AHuxleyRadarDomRadarBoardNative* Board = Cast<AHuxleyRadarDomRadarBoardNative>(RadarBaseLink[LinkIndex].LinkObject);		// 0x1122CE10
			if (Board)
			{
				Board->Move(FVector(0.0f, 0.0f, Delta));
				const UBOOL bRising = (DirVecZ >= 0.0f);
				for (INT i = 0; i < 10; i++)
				{
					HuxRadarMoveStair(Board, Board->LeftStair, i, Delta, bRising);		// board +0x250
					HuxRadarMoveStair(Board, Board->RightStair, i, Delta, bRising);		// board +0x228
				}
			}
		}
		Super::TickSpecial(DeltaSeconds);		// nullsub_13 (AActor::TickSpecial is empty)
	}
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyEnemyCharacter   (huxleypawn.cpp)
-----------------------------------------------------------------------------*/

// 0x1122D440  vtable +1040 (slot 260) = RemoveController (native in script), inherited by Hybrid/OthelloBase/PubliusBase
//   Detaches the controller from the world's controller list and destroys it. Uses the exe's Controller (APawn +0x1D0).
void AHuxleyEnemyCharacter::RemoveController()
{
	GWorld->RemoveController(Controller);					// 0x10AD2E70
	GWorld->DestroyActor(Controller, FALSE, TRUE);			// 0x10B78630
}

/*-----------------------------------------------------------------------------
	AHuxleyPawn   (huxleypawn.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1122D470  vtable +984 (slot 246) = APawn::HasAudibleAmbientSound(const FVector& SrcLocation), retn 4
//   True when either the pawn's or the weapon's ambient sound cue is audible from SrcLocation (USoundCue::IsAudible 0x10C4BA40, no
//   occlusion test). bIsOccluded is an out parameter the exe does not initialise (it reuses the argument slot); since
//   bCheckOcclusion is FALSE the callee only writes it, never reads it.
UBOOL AHuxleyPawn::HasAudibleAmbientSound(const FVector& SrcLocation)
{
	INT bIsOccluded = 0;
	return (PawnAmbientSoundCue && PawnAmbientSoundCue->IsAudible(Location, SrcLocation, this, bIsOccluded, 0))
		|| (WeaponAmbientSoundCue && WeaponAmbientSoundCue->IsAudible(Location, SrcLocation, this, bIsOccluded, 0));
}

// 0x1122D4D0  vtable +308 (slot 77) = AActor::GetGravityZ override (x87 float return)
//   Gravity scaled by CustomGravityScaling; a pawn that is a rigid body inside a water volume gets (1 - Buoyancy) of it.
FLOAT AHuxleyPawn::GetGravityZ()
{
	if (Physics == PHYS_RigidBody && PhysicsVolume->bWaterVolume)
	{
		return Super::GetGravityZ() * (1.0f - Buoyancy) * CustomGravityScaling;		// 0x10BC5DE0 (AActor::GetGravityZ)
	}
	return Super::GetGravityZ() * CustomGravityScaling;
}

// 0x1122D520  vtable +432 (slot 108) = AActor::SetBase override, retn 0x20
//   When the pawn is being detached (NewBase == NULL) it inherits the horizontal velocity of the base it leaves.
void AHuxleyPawn::SetBase(AActor* NewBase, FVector NewFloor, INT bNotifyActor, USkeletalMeshComponent* SkelComp, FName AttachName)
{
	if (NewBase == NULL && Base != NULL)
	{
		Velocity.X = Base->Velocity.X + Velocity.X;
		Velocity.Y = Base->Velocity.Y + Velocity.Y;
	}
	Super::SetBase(NewBase, NewFloor, bNotifyActor, SkelComp, AttachName);		// 0x10B1A680 (APawn::SetBase)
}

// 0x1122D680  vtable +488 (slot 122) = AActor::performPhysics override, retn 4
//   Clears a byte flag of the world (GWorld +0x278, not in the reference UWorld), runs the normal pawn physics (0x10BC7880), and if
//   something set the flag during the move calls FixLocation (virtual +1024).
//   OFFSET: *(BYTE*)((BYTE*)GWorld + 0x278) -- a Huxley addition to UWorld, name unknown.
// Our UWorld is 588 bytes (0x24C): the exe's flag at +0x278 lies PAST the end of the object, so writing it corrupts the heap. The flag lives in
// this global instead; whatever sets the exe's UWorld+0x278 inside a move (engine side, not ported yet) should set GHuxWorldFixLocationFlag.
BYTE GHuxWorldFixLocationFlag = 0;

void AHuxleyPawn::performPhysics(FLOAT DeltaSeconds)
{
	GHuxWorldFixLocationFlag = 0;
	Super::performPhysics(DeltaSeconds);
	if (GHuxWorldFixLocationFlag)
	{
		FixLocation();
	}
}
#endif

// 0x1122D590  vtable +804 (slot 201) = IsInvisible (native): true while the Visible bit (+0x3B8 bit 5) is clear
UBOOL AHuxleyPawn::IsInvisible()
{
	return !Visible;
}

// 0x1122D5A0  vtable +1028 (slot 257) = SetVisible (native): writes the Visible bit (+0x3B8 bit 5)
void AHuxleyPawn::SetVisible(UBOOL bNewVisible)
{
	Visible = bNewVisible;
}

// 0x1122D5C0  vtable +1004 (slot 251) = IsEditor (native): returns the whole GIsEditor dword
UBOOL AHuxleyPawn::IsEditor()
{
	return GIsEditor;
}

// 0x1122D5D0  vtable +1012 (slot 253) = DrawArrow (native), retn 0x20
//   Draws a world line from vStart to fEnd (really an end POINT despite the name) through the world's line batcher, then a cross of
//   size fSize at the end point (virtual DrawCross, +1008). The batcher's FPrimitiveDrawInterface base sits at ULineBatchComponent
//   +0x1C8 in the exe; its DrawLine is (Start, End, const FLinearColor&, BYTE DepthPriority = 1).
//   NOTE: 3240's FPrimitiveDrawInterface has the same DrawLine signature as the reference; the batcher is UWorld +0x160.
void AHuxleyPawn::DrawArrow(FVector vStart, FVector fEnd, FLOAT fSize, FColor cCol)
{
	FLinearColor LinearColor(cCol);		// 0x10A1E590
	static_cast<FPrimitiveDrawInterface*>(GWorld->LineBatcher)->DrawLine(vStart, fEnd, LinearColor, 1);
	DrawCross(fEnd, fSize, cCol);
}

// 0x1122D650  vtable +1016 (slot 254) = ForceMove (native): tail call of the by-value SetLocation 0x10BB5340 (FarMoveActor, no collision test)
void AHuxleyPawn::ForceMove(FVector vStep)
{
	SetLocation(vStep);
}

// 0x1122D6C0  vtable +840 (slot 210) = InitRagdoll (native): puts the mesh on RB channel 11 then runs the engine's InitRagdoll (0x10BE5500)
//   (a jmp: the exe returns the engine call's result)
UBOOL AHuxleyPawn::InitRagdoll()
{
	Mesh->RBChannel = 11;
#if RECOMP_ENGINE_3240
	return Super::InitRagdoll();		// 0x10BE5500
#else
	return 0;		// the 490 reference has no APawn::InitRagdoll (3240 does: "InitRagdoll: Pawn (%s) is deleted!")
#endif
}

/*-----------------------------------------------------------------------------
	AHuxleyCharacter   (huxleycharacter.cpp, guess)
-----------------------------------------------------------------------------*/

// 0x1122D710  non-virtual, retn 4 (declared by HuxleyMisc_03.decls; name theirs)
//   Moves the Aim.X of the standing (and crouching) idle aim node toward fFootNodeAim: smoothly over 0.1 s while walking with a
//   frame time <= 0.1, else snapped. The second node follows with the already-updated first node's value.
void AHuxleyCharacter::UpdateFootAimNode(FLOAT DeltaSeconds)
{
	if (NodeIdleCtrl)
	{
		const FLOAT Target = fFootNodeAim;
		if (Target != NodeIdleCtrl->Aim.X)
		{
			if (DeltaSeconds <= 0.1f && Physics == PHYS_Walking)
			{
				NodeIdleCtrl->Aim.X = NodeIdleCtrl->Aim.X + (Target - NodeIdleCtrl->Aim.X) * DeltaSeconds / 0.1f;
				if (NodeIdleCtrl_Crouch)
				{
					NodeIdleCtrl_Crouch->Aim.X = DeltaSeconds * (fFootNodeAim - NodeIdleCtrl->Aim.X) / 0.1f + NodeIdleCtrl_Crouch->Aim.X;
				}
			}
			else
			{
				NodeIdleCtrl->Aim.X = Target;
				if (NodeIdleCtrl_Crouch)
				{
					NodeIdleCtrl_Crouch->Aim.X = fFootNodeAim;
				}
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyMultiCharacter   (huxleymulticharacter.cpp, guess)
-----------------------------------------------------------------------------*/

// 0x1122D800  non-virtual native body of SetEnableInterAct, retn 4
//   On a change of the flag: raise the AActor dword +0x84 bit 0x80 (not in the reference bitfield, raw access as in
//   HuxleyGame_01.cpp SetLampStatNative), store the bit and tail-jump to the non-virtual AActor::MarkComponentsAsDirty(FALSE) (0x10BC5770).
void AHuxleyMultiCharacter::SetEnableInterAct(UBOOL bNewEnableSeqEvent)
{
	if ((UBOOL)bEnableInteract != bNewEnableSeqEvent)
	{
		*(DWORD*)((BYTE*)this + 0x84) |= 0x80;
		bEnableInteract = bNewEnableSeqEvent;
		MarkComponentsAsDirty(FALSE);		// PORT3240: retail 0x1122D83C (was virtual ForceUpdateComponents(FALSE, FALSE))
	}
}
