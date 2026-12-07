// HuxleyAnimNodes_03.cpp - uhuxleyanimnodes.cpp reconstruction, slice 03 (functions idx 172-217 of
// uhuxleyanimnodes.tags.tsv, 0x11260330 - 0x112627F0, uhuxleyanimnodes.c lines 3607-5510).
// See HuxleyAnimNodes_03.NOTES.md for the 46-function table.
//
// 46 functions: 20 are generated (IMPLEMENT_CLASS pieces, Cast<> templates, struct ctors, TArray Remove/Empty/AddZeroed
// instantiations) and only listed in the NOTES; 26 are real source and are below. The unnamed virtuals and the
// non-virtual helpers are declared in HuxleyAnimNodes_03.decls, so their definitions sit inside RECOMP_PENDING_DECLS.
//
// Slot numbers (proven by the exe's own vtable calls, see also HuxleyAnimNodes_01.cpp): UObject +88 slot 22 PostEditChange;
// USkelControlBase +276 slot 69 TickSkelControl; UAnimNode +276 slot 69 PlayAnim, +280 StopAnim, +284 InitAnim,
// +296 TickAnim, +324 slot 81 SetAnim; UAnimNodeBlendBase +372 slot 93 OnChildAnimEnd, +376/+380 OnAddChild/OnRemoveChild;
// UAnimNodeBlendList +388 slot 97 SetActiveChild; UHuxleyAnimBlendBase +396 slot 99 SetActiveChildEx.
//
// Cast<> instantiations of the exe used here (all generated, class checks walk the SuperStruct chain):
//   0x10D64480 Cast<UAnimNodeSequence>   0x111BE440 Cast<AHuxleyPawn>      0x11199FE0 Cast<AHuxleyCharacter>
//   0x11260580 Cast<AHuxleyMultiCharacter>   0x11260520 Cast<AHuxleyMMOCharacter>   0x111602C0 Cast<AHuxleyBattleCharacter>
//   0x111600C0 Cast<AHuxleyPlayerController>   0x1121D3F0 Cast<AHuxleyWeaponPawn>   0x1115FF20 Cast<AHuxleyVehicle>
//   0x111AF140 Cast<AHuxleyAI_Drone> (result unused)
// Children[i] of a blend node is read as raw memory (stride 64, Anim at +8) in most of these: the exe has no bounds
// check, so GetData() is used instead of operator().
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// generated script-name constant (AUTOGENERATE_NAME in the retail class header)
extern FName HUXLEYGAME_OwnerNotification;	// 0x123EFD34

// 0x10BC7AE0 (__stdcall) = the engine's FixedTurn (not in the 490 headers): moves a 16-bit angle towards Desired by at
// most DeltaRate. Same declaration as in HuxleyVehicle_06.types.h.
extern INT FixedTurn(INT Current, INT Desired, INT DeltaRate);	// 0x10BC7AE0

// 0x10D760E0 (__stdcall, engine, not in 490): index of the direct child of Parent that is Node (a sequence child) or
// that contains Node further down (a blend child, searched recursively through Cast<UAnimNodeBlendBase>); -1 if none.
extern INT __stdcall HxAnimBlendBase_FindChildContaining(UAnimNodeBlendBase* Parent, UAnimNodeSequence* Node);	// 0x10D760E0

// Unchecked element access: TArray::operator() asserts on the index, the exe does not (GetData() is a void* in UE3).
template<class T> static inline T& HxRaw(TArray<T>& Array, INT Index)
{
	return ((T*)Array.GetData())[Index];
}

#if RECOMP_PENDING_DECLS

// Owner of an anim node's mesh: SkelComponent (UAnimNode +0x44) -> Owner (UActorComponent +0x54) -> GetAPawn()
// (AActor vtable +720, slot 180). Several exe functions skip the null checks; those spots say so.

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByEvent
-----------------------------------------------------------------------------*/

// 0x11260330 [UHuxleyAnimBlendByEvent vtable +372, slot 93 = UAnimNodeBlendBase::OnChildAnimEnd]  retn 0xC
//   While bInEvent is set the script event Resume(Child) is raised (generated wrapper: FindFunctionChecked
//   HUXLEYGAME_Resume + ProcessEvent). The Super (0x10D61C20) runs after it.
void UHuxleyAnimBlendByEvent::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	if (bInEvent)
	{
		eventResume(Child);
	}
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByFall  (BlendByFallForPanthino inherits the slots)
-----------------------------------------------------------------------------*/

// 0x11260D00 [UHuxleyAnimBlendByFall vtable +388, slot 97 = UAnimNodeBlendList::SetActiveChild; shared by ForPanthino]  retn 8
//   Super (0x10D67F70), then makes sure the new active child's sequence is playing: an out-of-range index is replaced by
//   0 for this lookup only, and a sequence that is not already playing is started with its own looping flag and rate.
void UHuxleyAnimBlendByFall::SetActiveChild(INT ChildIndex, FLOAT BlendTime)
{
	Super::SetActiveChild(ChildIndex, BlendTime);		// 0x10D67F70
	INT Index = ChildIndex;
	if (Index < 0 || Index >= Children.Num())
	{
		Index = 0;
	}
	UAnimNodeSequence* Seq = Cast<UAnimNodeSequence>(HxRaw(Children, Index).Anim);		// 0x10D64480, Anim at +8
	if (Seq && !Seq->bPlaying)
	{
		Seq->PlayAnim(Seq->bLooping ? TRUE : FALSE, Seq->Rate, 0.f);
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByWeapon
-----------------------------------------------------------------------------*/

// 0x11260D80 [UHuxleyAnimBlendByWeapon vtable +372, slot 93 = OnChildAnimEnd]  retn 0xC
//   Super (0x10D61C20) first. A looping weapon blend that has a LoopingAnim name re-targets its second child's sequence
//   to that animation and restarts it looping at rate 1; one that is not looping raises the script event
//   AnimStopFire(BlendTime) (generated wrapper, FindFunctionChecked HUXLEYGAME_AnimStopFire). bLooping is bit 0 of +0x100.
void UHuxleyAnimBlendByWeapon::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
	if (bLooping)
	{
		if (LoopingAnim != NAME_None)
		{
			UAnimNodeSequence* Seq = Cast<UAnimNodeSequence>(HxRaw(Children, 1).Anim);	// Children +0xBC, element 1 Anim at +0x48
			if (Seq)
			{
				Seq->SetAnim(LoopingAnim);			// vtable +324, slot 81
				Seq->PlayAnim(TRUE, 1.f, 0.f);		// vtable +276
			}
		}
	}
	else
	{
		eventAnimStopFire(BlendTime);
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByDirection  (BlendByDirectionLadder and BlendByDodge inherit the slot)
-----------------------------------------------------------------------------*/

// 0x11260E50 [UHuxleyAnimBlendByDirection vtable +388, slot 97 = SetActiveChild; shared by DirectionLadder, ByDodge]  retn 8
//   Super (0x10D67F70), then restarts the new child's sequence with the same looping flag, rate 1, starting at the
//   CurrentTime the previous direction's sequence had reached (0 when LastDirection is 4 = none). ChildIndex is NOT range
//   checked (Children.Data[ChildIndex] read as it stands), and LastDirection is used as an index unchecked as well.
void UHuxleyAnimBlendByDirection::SetActiveChild(INT ChildIndex, FLOAT BlendTime)
{
	Super::SetActiveChild(ChildIndex, BlendTime);		// 0x10D67F70
	UAnimNodeSequence* Seq = Cast<UAnimNodeSequence>(HxRaw(Children, ChildIndex).Anim);		// 0x10D64480
	if (Seq)
	{
		FLOAT StartTime = 0.f;
		if (LastDirection != 4)
		{
			UAnimNodeSequence* PrevSeq = Cast<UAnimNodeSequence>(HxRaw(Children, LastDirection).Anim);
			if (PrevSeq)
			{
				StartTime = PrevSeq->CurrentTime;		// UAnimNodeSequence +0xCC
			}
		}
		Seq->PlayAnim(Seq->bLooping ? TRUE : FALSE, 1.f, StartTime);
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByDirectionLadder
-----------------------------------------------------------------------------*/

// 0x11260F10 [UHuxleyAnimBlendByDirectionLadder, non-virtual (name is a guess); only caller is TickAnim 0x112627F0]  retn 0
//   Like UHuxleyAnimBlendByDirection::CalcDirection (0x1125D560), but for the vertical axis of a ladder: the pawn's
//   ACCELERATION (not Velocity) with Y forced to 0 is normalised in place (0x10A196F0, tolerance 1e-8) and dotted with the
//   third row of the pawn's rotation matrix (the Z axis, 0x10957170 on Pawn +0xF8). Nearly zero acceleration (1e-4) -> 0;
//   dot > 0.82 -> 0 (up); dot < -0.82 -> 1 (down); anything in between, and a node with no owner/pawn, keeps LastDirection.
//   The exe also casts Pawn->Controller (+0x1D0) to AHuxleyPlayerController (0x111600C0) and discards the result.
INT UHuxleyAnimBlendByDirectionLadder::CalcLadderDirection()
{
	if (SkelComponent && SkelComponent->GetOwner())
	{
		APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();
		if (Pawn)
		{
			Cast<AHuxleyPlayerController>(Pawn->Controller);		// 0x111600C0, result unused

			FVector Dir(Pawn->Acceleration.X, 0.f, Pawn->Acceleration.Z);		// Acceleration APawn +0x110
			Dir.Normalize(1.e-8f);					// 0x10A196F0
			if (Dir.IsNearlyZero(0.0001f))			// 0x10A39090
			{
				return 0;
			}
			FRotationMatrix RotMat(Pawn->Rotation);	// 0x10957170
			FLOAT UpDot = (RotMat.M[2][0] * Dir.X + RotMat.M[2][1] * Dir.Y) + RotMat.M[2][2] * Dir.Z;
			if (UpDot > 0.82f)			// the exe compares against the double 0.8199999928474426 = (double)0.82f
			{
				return 0;
			}
			if (UpDot < -0.82f)
			{
				return 1;
			}
		}
	}
	return LastDirection;		// byte +0x100
}

// 0x112627F0 [UHuxleyAnimBlendByDirectionLadder vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   Only for AHuxleyBattleCharacter owners (Cast 0x111602C0; the exe dereferences SkelComponent without a check). A pawn
//   with zero speed stops the node's animation. Otherwise the ladder direction picks the child: while the pawn is already
//   on the ladder (bUsingLadder, AHuxleyBattleCharacter +0xE60 bit 0) the same direction just keeps the active sequence
//   playing and a new direction switches with SetActiveChildEx(dir, 2 = PlayType, no re-create) and restarts it; the
//   first tick sets bUsingLadder and goes through SetActiveChild with the script blend time GetBlendTime(dir).
//   Super = UAnimNodeBlendList::TickAnim (0x10D62610), skipped when bStopTick is set.
void UHuxleyAnimBlendByDirectionLadder::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	AHuxleyBattleCharacter* Pawn = Cast<AHuxleyBattleCharacter>(SkelComponent->GetOwner());
	if (Pawn)
	{
		FLOAT SpeedSq = Pawn->Velocity.Y * Pawn->Velocity.Y + Pawn->Velocity.X * Pawn->Velocity.X + Pawn->Velocity.Z * Pawn->Velocity.Z;
		FLOAT Speed = (FLOAT)sqrt((DOUBLE)SpeedSq);
		if (Speed <= 0.f)
		{
			StopAnim();					// vtable +280
		}
		else
		{
			INT NewDir = CalcLadderDirection();
			if (Pawn->bUsingLadder)
			{
				if (NewDir == LastDirection)
				{
					if (ActiveAnimSeq && !ActiveAnimSeq->bPlaying)
					{
						PlayAnim(TRUE, 1.f, 0.f);			// vtable +276 on the blend node itself
					}
				}
				else
				{
					SetActiveChildEx(NewDir, 2, FALSE);		// vtable +396, slot 99
					if (ActiveAnimSeq)
					{
						PlayAnim(TRUE, 1.f, 0.f);
					}
					LastDirection = (BYTE)NewDir;
				}
			}
			else
			{
				Pawn->bUsingLadder = TRUE;
				FLOAT NewBlendTime = eventGetBlendTime(NewDir, FALSE);		// generated wrapper 0x1125B430
				SetActiveChild(NewDir, NewBlendTime);		// vtable +388, slot 97 (UHuxleyAnimBlendByDirection override)
				PlayAnim(TRUE, 1.f, 0.f);
			}
		}
	}
	if (!bStopTick)
	{
		UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_Twist
-----------------------------------------------------------------------------*/

// Calls the OwnerNotification(BoneName, Offset) delegate with a bone entry's name and current BoneYawOffset: the
// generated delegate wrapper (0x1125B240), inlined in the exe: ProcessDelegate (vtable +248, slot 62) on the delegate at +0xE8.
static void HxTwistOwnerNotification(UHuxleySkelControl_Twist* Twist, const FTwistBoneData& Bone)
{
	struct
	{
		FName BoneName;
		INT Offset;
	} Parms;
	Parms.BoneName = Bone.BoneName;
	Parms.Offset = Bone.BoneYawOffset;
	Twist->ProcessDelegate(HUXLEYGAME_OwnerNotification, &Twist->__OwnerNotification__Delegate, &Parms, NULL);
}

// 0x11261010 [UHuxleySkelControl_Twist vtable +276, slot 69 = USkelControlBase::TickSkelControl]  retn 8
//   Drives a chain of twist bones (TwistData, ordered root to tip) so a character's head turns with the view while the
//   spine segments trail behind it, and recentres them after AutoCenteringDelay seconds of standing still. Angles are
//   16-bit (65536 per turn) in INTs. Everything here follows the exe's operation order; HeadYaw is kept 16 bit (the exe
//   zeroes the high half of the field with a 16-bit store).
//   Quirks kept: TwistData(0), TwistData(Num-1) and TwistData(Num-2..0) are written without a bounds check (Num == 0 would
//   write before the array); the elapsed-time test is done in double (x87) as in the exe.
void UHuxleySkelControl_Twist::TickSkelControl(FLOAT DeltaSeconds, USkeletalMeshComponent* SkelComp)
{
	if (SkelComp == NULL || SkelComp->GetOwner() == NULL)
	{
		return;
	}
	AHuxleyPawn* Pawn = Cast<AHuxleyPawn>(SkelComp->GetOwner());		// 0x111BE440
	if (Pawn == NULL)
	{
		return;
	}

	// ---- 1. HeadYaw for this tick
	if (!bForcedLookAt)
	{
		HeadYaw = Pawn->LookYaw;		// AHuxleyPawn +0x548
	}
	else if (!bRecentering)
	{
		// forced look-at: yaw of (pawn location - focal actor location, or - ForceFocalPoint) (0x10A19BE0 FVector::Rotation)
		FVector Delta;
		if (ForceFocalActor)
		{
			Delta.X = Pawn->Location.X - ForceFocalActor->Location.X;
			Delta.Y = Pawn->Location.Y - ForceFocalActor->Location.Y;
			Delta.Z = Pawn->Location.Z - ForceFocalActor->Location.Z;
		}
		else
		{
			Delta.X = Pawn->Location.X - ForceFocalPoint.X;
			Delta.Y = Pawn->Location.Y - ForceFocalPoint.Y;
			Delta.Z = Pawn->Location.Z - ForceFocalPoint.Z;
		}
		FRotator FocalRot = Delta.Rotation();
		HeadYaw = (INT)(WORD)FocalRot.Yaw;
	}
	else
	{
		// forced look-at that is recentring: swing HeadYaw back to the view yaw. Tolerance = sum of the BoneYawTolerance
		// of all bones but the last (the exe loops Num-1 times, only when Num-1 > 0).
		INT ViewYaw = Pawn->LookYaw & 0xFFFF;
		INT Tolerance = 0;
		for (INT i = 0; i < TwistData.Num() - 1; i++)
		{
			Tolerance += HxRaw(TwistData, i).BoneYawTolerance;
		}
		INT YawDiff = (HeadYaw - ViewYaw) & 0xFFFF;
		if (YawDiff <= 0x7FFF)
		{
			if (YawDiff > Tolerance)
			{
				HeadYaw = Tolerance + HeadYaw - YawDiff;
			}
		}
		else
		{
			INT Wrapped = YawDiff - 0xFFFF;
			if (Wrapped < 0)
			{
				Wrapped = -Wrapped;
			}
			if (Wrapped > Tolerance)
			{
				HeadYaw = Wrapped + HeadYaw - Tolerance;
			}
		}
		FLOAT TurnStep = DeltaSeconds * 16384.0;
		HeadYaw = FixedTurn(HeadYaw, ViewYaw, (INT)TurnStep);		// 0x10BC7AE0
		if (((HeadYaw ^ ViewYaw) & 0xFFFF) == 0)
		{
			// arrived: forced look-at ends, every bone snaps to the view yaw
			bForcedLookAt = FALSE;
			bRecentering = FALSE;
			for (INT i = 0; i < TwistData.Num(); i++)
			{
				HxRaw(TwistData, i).BoneYawOffset = Pawn->LookYaw;
				HxRaw(TwistData, i).BoneAdj = 0;
			}
		}
	}

	HeadYaw &= 0xFFFF;		// the exe stores 0 into the high word of HeadYaw (+0xBE)

	// ---- 2. first update: resolve the bone indices
	if (!bInitialized)
	{
		for (INT i = 0; i < TwistData.Num(); i++)
		{
			HxRaw(TwistData, i).BoneIndex = SkelComp->MatchRefBone(HxRaw(TwistData, i).BoneName);		// 0x10B59990
			HxRaw(TwistData, i).BoneYawOffset = HeadYaw;
		}
		LastHeadYaw = HeadYaw;
		for (INT i = 0; i < LeanData.Num(); i++)
		{
			HxRaw(LeanData, i).BoneIndex = SkelComp->MatchRefBone(HxRaw(LeanData, i).BoneName);
		}
		bInitialized = TRUE;
	}

	// ---- 3a. forced look-at (still set after step 1): the bones fan out from the view yaw towards HeadYaw
	if (bForcedLookAt)
	{
		INT Remaining = Pawn->LookYaw - HeadYaw;
		INT Sign = 1;
		INT AbsRemaining = Remaining;
		if (Remaining < 0)
		{
			AbsRemaining = -Remaining;
		}
		if (AbsRemaining <= 0x7FFF)
		{
			if (Remaining < 0)
			{
				Sign = -1;
			}
		}
		else
		{
			if (Remaining > 0)
			{
				Sign = -1;
			}
			if (Remaining < 0)
			{
				Remaining = -Remaining;
			}
			Remaining -= 0x10000;
			if (Remaining < 0)
			{
				Remaining = -Remaining;
			}
		}
		if (TwistData.Num() - 1 > 0)
		{
			FLOAT TurnRate = DeltaSeconds * 16384.0;
			for (INT i = 0; i < TwistData.Num() - 1; i++)
			{
				FTwistBoneData* Bone = &HxRaw(TwistData, i);
				if (Remaining > Bone->BoneYawTolerance)
				{
					Bone->BoneYawOffset = (WORD)(Bone->BoneYawTolerance * Sign);
					Remaining -= HxRaw(TwistData, i).BoneYawTolerance;
				}
				else
				{
					Bone->BoneYawOffset = (WORD)(Remaining * Sign);
					Remaining = 0;
				}
				Bone = &HxRaw(TwistData, i);
				INT Step = (INT)TurnRate;
				INT AbsOffset = Bone->BoneYawOffset;
				if (AbsOffset < 0)
				{
					AbsOffset = -AbsOffset;
				}
				if (AbsOffset == Bone->BoneYawTolerance)
				{
					Step *= 2;
				}
				if (Bone->BoneAdj != Bone->BoneYawOffset)
				{
					Bone->BoneAdj = FixedTurn(Bone->BoneAdj, Bone->BoneYawOffset, Step);		// 0x10BC7AE0
				}
			}
		}
		// the last bone is simply the view yaw with no adjustment (unchecked index Num-1)
		FTwistBoneData* LastBone = &HxRaw(TwistData, TwistData.Num() - 1);
		LastBone->BoneYawOffset = Pawn->LookYaw;
		LastBone->BoneAdj = 0;
		LastHeadYaw = HeadYaw;
		return;
	}

	// ---- 3b. free look: bone 0 follows HeadYaw, each further bone trails its parent within its tolerance
	INT TotalDelta = 0;
	UBOOL bAnyInMotion = FALSE;
	HxRaw(TwistData, 0).BoneYawOffset = HeadYaw;		// unchecked, Num >= 1 assumed
	for (INT Index = 1; Index < TwistData.Num(); Index++)
	{
		FTwistBoneData* Bone = &HxRaw(TwistData, Index);
		FTwistBoneData* Prev = &HxRaw(TwistData, Index - 1);

		INT Diff = Prev->BoneYawOffset - Bone->BoneYawOffset;
		INT AbsDiff = Diff;
		if (Diff < 0)
		{
			AbsDiff = Bone->BoneYawOffset - Prev->BoneYawOffset;
		}
		INT Sign = 1;
		INT AbsDelta;
		if (AbsDiff <= 0x7FFF)
		{
			if (Diff < 0)
			{
				Sign = -1;
			}
			AbsDelta = (Diff >= 0) ? Diff : -Diff;
		}
		else
		{
			if (Diff > 0)
			{
				Sign = -1;
			}
			if (Diff < 0)
			{
				Diff = Bone->BoneYawOffset - Prev->BoneYawOffset;
			}
			Diff -= 0x10000;
			if (Diff < 0)
			{
				Diff = -Diff;
			}
			AbsDelta = Diff;
		}

		if (AbsDelta > Bone->BoneYawTolerance)
		{
			// beyond tolerance: the bone is dragged along behind its parent and starts moving
			Bone->BoneYawOffset = (WORD)(Prev->BoneYawOffset - Bone->BoneYawTolerance * Sign);
			FLOAT SpeedSq = Pawn->Velocity.Y * Pawn->Velocity.Y + Pawn->Velocity.X * Pawn->Velocity.X + Pawn->Velocity.Z * Pawn->Velocity.Z;
			FLOAT Speed = (FLOAT)sqrt((DOUBLE)SpeedSq);
			if (Speed > 0.f)
			{
				if (DELEGATE_IS_SET(OwnerNotification))
				{
					HxTwistOwnerNotification(this, *Bone);
				}
				Bone->bInMotion = TRUE;
			}
		}
		else
		{
			INT AbsDiff2 = (Diff < 0) ? -Diff : Diff;
			if (AbsDiff2 > 0 && Bone->bInMotion)
			{
				// within tolerance but still recentring: ease towards HeadYaw
				FLOAT Step = (FLOAT)((DOUBLE)AutoCenteringRate * DeltaSeconds);
				Bone->BoneYawOffset = FixedTurn(Bone->BoneYawOffset, HeadYaw, (INT)Step);		// 0x10BC7AE0
			}
		}

		if (Bone->BoneYawOffset == HeadYaw)
		{
			Bone->bInMotion = FALSE;
			if (DELEGATE_IS_SET(OwnerNotification))
			{
				HxTwistOwnerNotification(this, *Bone);
			}
		}

		TotalDelta += Diff;
		if (Bone->bInMotion)
		{
			bAnyInMotion = TRUE;
		}
	}

	// BoneAdj of every bone = (own yaw - next bone's yaw) as 16 bit; the last one is relative to HeadYaw
	INT Last = TwistData.Num() - 1;
	HxRaw(TwistData, Last).BoneAdj = (WORD)((WORD)HxRaw(TwistData, Last).BoneYawOffset - (WORD)HeadYaw);
	if (Last >= 0 && TwistData.Num() != 1)
	{
		do
		{
			Last--;
			HxRaw(TwistData, Last).BoneAdj = (WORD)((WORD)HxRaw(TwistData, Last).BoneYawOffset - (WORD)HxRaw(TwistData, Last + 1).BoneYawOffset);
		}
		while (Last > 0);
	}

	// recentring timer: remember when HeadYaw last moved; after AutoCenteringDelay at rest with nothing in motion, every
	// bone but the first is flagged as moving (and notified) so it eases back to HeadYaw.
	if (LastHeadYaw == HeadYaw)
	{
		if (TotalDelta == 0)
		{
			LastZeroed = GWorld->GetWorldInfo()->TimeSeconds;		// 0x10AD0BF0, TimeSeconds +0x2D8
		}
		else if (bAnyInMotion || (DOUBLE)GWorld->GetWorldInfo()->TimeSeconds - (DOUBLE)LastZeroed <= (DOUBLE)AutoCenteringDelay)
		{
			// nothing to do
		}
		else
		{
			for (INT Index = 1; Index < TwistData.Num(); Index++)
			{
				if (DELEGATE_IS_SET(OwnerNotification))
				{
					HxTwistOwnerNotification(this, HxRaw(TwistData, Index));
				}
				HxRaw(TwistData, Index).bInMotion = TRUE;
			}
			LastZeroed = GWorld->GetWorldInfo()->TimeSeconds;
		}
	}
	else
	{
		LastZeroed = GWorld->GetWorldInfo()->TimeSeconds;
	}
	LastHeadYaw = HeadYaw;
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByCityDriving
-----------------------------------------------------------------------------*/

// 0x11261890 [UHuxleyAnimBlendByCityDriving vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   Blend weight 1 while the owner pawn is driving (or is the gunner of) an AHuxleyVehicle, else 0, applied at once
//   (SetBlendTarget(target, 0) = 0x10D61DF0). Pawn->DrivenVehicle is APawn +0x368; a weapon-pawn seat leads to its
//   MyVehicle (+0x558) (the exe casts the driven vehicle to AHuxleyWeaponPawn three times, once more to throw it away).
//   Super = UAnimNodeBlend::TickAnim (0x10D61D10), always run.
void UHuxleyAnimBlendByCityDriving::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (SkelComponent && SkelComponent->GetOwner())
	{
		APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();
		if (Pawn)
		{
			FLOAT Target = 0.f;
			AVehicle* Driven = Pawn->DrivenVehicle;
			if (Driven)
			{
				AHuxleyVehicle* Vehicle;
				if (Cast<AHuxleyWeaponPawn>(Driven))		// 0x1121D3F0
				{
					Vehicle = Cast<AHuxleyWeaponPawn>(Driven)->MyVehicle;
					Cast<AHuxleyWeaponPawn>(Driven);		// result unused
				}
				else
				{
					Vehicle = Cast<AHuxleyVehicle>(Driven);		// 0x1115FF20
				}
				if (Vehicle)
				{
					Target = 1.f;
				}
			}
			SetBlendTarget(Target, 0.f);		// 0x10D61DF0
		}
	}
	UAnimNodeBlend::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D61D10
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendStopByMoving
-----------------------------------------------------------------------------*/

// 0x11261950 [UHuxleyAnimBlendStopByMoving, non-virtual (name is a guess); caller is its TickAnim, uhuxleyanimnodes.c line 5602]  retn 0
//   TRUE when the owner actor is still "moving": 3D speed > StopAnimSpeed, or its yaw changed by more than RoatateThresh
//   since the last call (LastPawnYaw is updated here), or the active child's sequence is not playing. Owner is used as
//   an AActor (Rotation.Yaw +0xFC, Velocity +0x104), without any null check on SkelComponent/Owner.
UBOOL UHuxleyAnimBlendStopByMoving::IsPawnMoving()
{
	INT OwnerYaw = SkelComponent->GetOwner()->Rotation.Yaw;
	INT YawChange = OwnerYaw - LastPawnYaw;
	if (YawChange < 0)
	{
		YawChange = LastPawnYaw - OwnerYaw;
	}
	UBOOL bTurned = YawChange > RoatateThresh;
	UAnimNodeSequence* Seq = Cast<UAnimNodeSequence>(HxRaw(Children, ActiveChildIndex).Anim);	// 0x10D64480
	LastPawnYaw = OwnerYaw;

	AActor* OwnerActor = SkelComponent->GetOwner();
	FLOAT SpeedSq = OwnerActor->Velocity.Y * OwnerActor->Velocity.Y + OwnerActor->Velocity.X * OwnerActor->Velocity.X + OwnerActor->Velocity.Z * OwnerActor->Velocity.Z;
	FLOAT Speed = (FLOAT)sqrt((DOUBLE)SpeedSq);
	return Speed > (DOUBLE)StopAnimSpeed || bTurned || (Seq && !Seq->bPlaying);
}

/*-----------------------------------------------------------------------------
	UHuxAnimNodeRandom  (UHuxleyAnimBlendRandomSimple inherits the slot)
-----------------------------------------------------------------------------*/

// 0x11261A10 [UHuxAnimNodeRandom vtable +372, slot 93 = UAnimNodeBlendBase::OnChildAnimEnd; shared by UHuxleyAnimBlendRandomSimple]  retn 0xC
//   For a character owner: looks at the name of the second child's sequence and, unless it is one of the melee attack
//   animations, raises the script event MeleeAttackEnded on the character. BUG IN THE EXE, KEPT: the test is
//   `strcmp(name, "attack_nhl") || strcmp(name, "attack_nhr") || strcmp(...nvl) || ...nvr || bite_n || cross_attack ||
//   lash_R || lash_L`, i.e. "differs from at least one of them", which is true for every name, so the event is always
//   raised whenever the second child has a sequence (the intent was clearly the opposite). The exe casts the character's
//   Controller (+0x1D0) with 0x111AF140 and discards it. Super = UAnimNodeRandom::OnChildAnimEnd (0x10D6F5F0). The exe
//   dereferences SkelComponent without a check.
void UHuxAnimNodeRandom::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	AHuxleyCharacter* Char = Cast<AHuxleyCharacter>(SkelComponent->GetOwner());		// 0x11199FE0
	if (Char)
	{
		UAnimNodeSequence* Seq = Cast<UAnimNodeSequence>(HxRaw(Children, 1).Anim);	// 0x10D64480
		Cast<AHuxleyAI_Drone>(Char->Controller);		// 0x111AF140, result unused (class from its static-class getter 0x11143CA0)
		if (Seq)
		{
			FString SeqNameString = Seq->AnimSeqName.ToString();		// FName::Names[Index] + 16
			const TCHAR* SeqName = *SeqNameString;
			if (appStrcmp(SeqName, TEXT("attack_nhl"))
				|| appStrcmp(SeqName, TEXT("attack_nhr"))
				|| appStrcmp(SeqName, TEXT("attack_nvl"))			// 0x10914EA0 (wcscmp wrapper) from here on
				|| appStrcmp(SeqName, TEXT("attack_nvr"))
				|| appStrcmp(SeqName, TEXT("bite_n"))
				|| appStrcmp(SeqName, TEXT("cross_attack"))
				|| appStrcmp(SeqName, TEXT("lash_R"))
				|| appStrcmp(SeqName, TEXT("lash_L")))
			{
				Char->eventMeleeAttackEnded();		// generated wrapper, FindFunctionChecked HUXLEYGAME_MeleeAttackEnded
			}
		}
	}
	UAnimNodeRandom::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D6F5F0
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendForLadder
-----------------------------------------------------------------------------*/

// 0x11261BA0 [UHuxleyAnimBlendForLadder vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   Copies bInputLock (+0x110 bit 0) into the owner player controller's bIgnoreMoveInput (APlayerController +0x2F9,
//   byte 0/1). Super = UAnimNodeBlendList::TickAnim (0x10D62610), skipped when bStopTick is set.
void UHuxleyAnimBlendForLadder::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (SkelComponent && SkelComponent->GetOwner())
	{
		APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();
		if (Pawn)
		{
			AHuxleyPlayerController* PC = Cast<AHuxleyPlayerController>(Pawn->Controller);		// 0x111600C0, Controller +0x1D0
			if (PC)
			{
				PC->bIgnoreMoveInput = bInputLock ? 1 : 0;
			}
		}
	}
	if (!bStopTick)
	{
		UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
	}
}
#endif	// RECOMP_PENDING_DECLS

// 0x11261C10 [UHuxleyAnimBlendForLadder vtable +412, slot 103 = ChangeState (native exec target)]  retn 4
//   For a MMO character owner (Cast 0x11260520): when the state really changes (clamped to 5), LadderState is stored and
//   the sub node (SubNode +0x114) is switched: state 4 -> its child 1 (and that child's sequence is the one restarted),
//   any other state -> its child 0 with the restarted sequence taken from THIS node's CURRENT active child, read before
//   the node's own SetActiveChild(NewLadderState, 0) below (probably an exe slip, kept). The sequence is restarted
//   (PlayAnim(FALSE, 1, 0)) and bInputLock (+0x110 bit 0) is set.
void UHuxleyAnimBlendForLadder::ChangeState(BYTE NewLadderState)
{
	if (NewLadderState > 5)
	{
		NewLadderState = 5;
	}
	if (SkelComponent && SkelComponent->GetOwner())
	{
		if (Cast<AHuxleyMMOCharacter>(SkelComponent->GetOwner()))		// 0x11260520
		{
			if (LadderState != NewLadderState)
			{
				UAnimNodeSequence* Seq = NULL;
				LadderState = NewLadderState;
				if (NewLadderState == 4)
				{
					if (SubNode)
					{
						SubNode->SetActiveChild(1, 0.f);		// vtable +388
						Seq = Cast<UAnimNodeSequence>(HxRaw(SubNode->Children, 1).Anim);	// 0x10D64480
					}
				}
				else
				{
					if (SubNode)
					{
						SubNode->SetActiveChild(0, 0.f);
					}
					Seq = Cast<UAnimNodeSequence>(HxRaw(Children, ActiveChildIndex).Anim);	// ActiveChildIndex +0xDC
				}
				SetActiveChild(NewLadderState, 0.f);		// vtable +388 on this node
				if (Seq)
				{
					Seq->PlayAnim(FALSE, 1.f, 0.f);			// vtable +276
				}
				bInputLock = TRUE;
			}
		}
	}
}

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByTackle
-----------------------------------------------------------------------------*/

// 0x11261D20 [UHuxleyAnimBlendByTackle vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   A multi character that is tackling (AHuxleyMultiCharacter bIsTackling, +0x9EC bit 9; Cast 0x11260580) blends to
//   child 1 over TackleFadeInTime, any other pawn to child 0 over TackleFadeOutTime (SetActiveChild, vtable +388).
//   Super = UAnimNodeBlendList::TickAnim (0x10D62610), skipped when bStopTick is set.
void UHuxleyAnimBlendByTackle::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (SkelComponent && SkelComponent->GetOwner())
	{
		APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();
		if (Pawn)
		{
			AHuxleyMultiCharacter* Multi = Cast<AHuxleyMultiCharacter>(Pawn);		// 0x11260580
			if (Multi && Multi->bIsTackling)
			{
				SetActiveChild(1, TackleFadeInTime);
			}
			else
			{
				SetActiveChild(0, TackleFadeOutTime);
			}
		}
	}
	if (!bStopTick)
	{
		UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByDamage
-----------------------------------------------------------------------------*/

// 0x11261DB0 [UHuxleyAnimBlendByDamage vtable +372, slot 93 = OnChildAnimEnd]  retn 0xC
//   For a character owner (Cast 0x11199FE0, no SkelComponent check): when the child that ended is NOT child 0 of this
//   node (0x10D760E0 returns the child index holding the sequence, -1 if none; the exe tests the result for non-zero, so
//   "not found" counts too) the script event SetActiveChild(0) is raised. Super (0x10D61C20) runs last.
void UHuxleyAnimBlendByDamage::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	AHuxleyCharacter* Char = Cast<AHuxleyCharacter>(SkelComponent->GetOwner());
	if (Char)
	{
		if (HxAnimBlendBase_FindChildContaining(this, Child) != 0)		// 0x10D75180 = Cast<UAnimNodeBlendBase>(this), then 0x10D760E0
		{
			eventSetActiveChild(0);
		}
	}
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendForDeathAni
-----------------------------------------------------------------------------*/

// 0x11261E40 [UHuxleyAnimBlendForDeathAni vtable +372, slot 93 = OnChildAnimEnd]  retn 0xC
//   For a character owner (Cast 0x11199FE0, no SkelComponent check): when the ended sequence belongs to child 1 or 2,
//   a fourth child (Children.Data[3].Anim set) takes over via SetActiveChild(3, 1.0); without one the character gets the
//   script event DeathAnimEnd(bRagDoll = !bDoNotDeathRagDoll) (AHuxleyCharacter +0x688 bit 17; generated wrapper 0x1125B1F0).
//   Super (0x10D61C20) runs last.
void UHuxleyAnimBlendForDeathAni::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	AHuxleyCharacter* Char = Cast<AHuxleyCharacter>(SkelComponent->GetOwner());
	if (Char)
	{
		INT ChildIndex = HxAnimBlendBase_FindChildContaining(this, Child);		// 0x10D760E0
		if (ChildIndex == 1 || ChildIndex == 2)
		{
			if (HxRaw(Children, 3).Anim)
			{
				SetActiveChild(3, 1.f);		// vtable +388
			}
			else
			{
				Char->eventDeathAnimEnd(Char->bDoNotDeathRagDoll ? FALSE : TRUE);
			}
		}
	}
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByHitDir / ByLastRunDir / ByHitArea
-----------------------------------------------------------------------------*/

// The three nodes read a byte of the owning AHuxleyCharacter at +0x98C (HitDir) / +0x98D (LastRunDir). recomp/Inc places
// LastDamageDir at +0x980 and LastRunDir at +0x981 (see NOTES, header problem); the member names are used below.

// 0x11261ED0 [UHuxleyAnimBlendByHitDir vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   Once per hit (bAniSet, +0x100 bit 0): for a character owner switches to the child named by the character's byte at
//   +0x98C (LastDamageDir) with blend time 0. Super = UAnimNodeBlendList::TickAnim (0x10D62610), skipped when bStopTick.
void UHuxleyAnimBlendByHitDir::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (SkelComponent && SkelComponent->GetOwner())
	{
		AHuxleyCharacter* Char = Cast<AHuxleyCharacter>(SkelComponent->GetOwner());		// 0x11199FE0
		if (Char && !bAniSet)
		{
			bAniSet = TRUE;
			SetActiveChild(Char->LastDamageDir, 0.f);		// vtable +388; exe reads the byte at Char +0x98C
		}
	}
	if (!bStopTick)
	{
		UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
	}
}

// 0x11261F50 [UHuxleyAnimBlendByHitDir vtable +372, slot 93 = OnChildAnimEnd]  retn 0xC
//   A character owner re-arms the node (bAniSet cleared); Super (0x10D61C20) always runs. No SkelComponent check.
void UHuxleyAnimBlendByHitDir::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	if (Cast<AHuxleyCharacter>(SkelComponent->GetOwner()))		// 0x11199FE0
	{
		bAniSet = FALSE;
	}
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
}

// 0x11261F90 [UHuxleyAnimBlendByLastRunDir vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   Same as ByHitDir::TickAnim with bAniSet at +0xFC and the character's byte at +0x98D (LastRunDir).
void UHuxleyAnimBlendByLastRunDir::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (SkelComponent && SkelComponent->GetOwner())
	{
		AHuxleyCharacter* Char = Cast<AHuxleyCharacter>(SkelComponent->GetOwner());		// 0x11199FE0
		if (Char && !bAniSet)
		{
			bAniSet = TRUE;
			SetActiveChild(Char->LastRunDir, 0.f);			// vtable +388; exe reads the byte at Char +0x98D
		}
	}
	if (!bStopTick)
	{
		UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
	}
}

// 0x11262010 [UHuxleyAnimBlendByLastRunDir vtable +372, slot 93 = OnChildAnimEnd]  retn 0xC
void UHuxleyAnimBlendByLastRunDir::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	if (Cast<AHuxleyCharacter>(SkelComponent->GetOwner()))		// 0x11199FE0
	{
		bAniSet = FALSE;
	}
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
}

// 0x11262050 [UHuxleyAnimBlendByHitArea vtable +372, slot 93 = OnChildAnimEnd]  retn 0xC
//   Casts the owner to AHuxleyCharacter (0x11199FE0, SkelComponent unchecked) and throws the result away; only the
//   Super (0x10D61C20) has an effect.
void UHuxleyAnimBlendByHitArea::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	Cast<AHuxleyCharacter>(SkelComponent->GetOwner());		// result unused
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimNodeSequenceEx
-----------------------------------------------------------------------------*/

// 0x11262080 [UHuxleyAnimNodeSequenceEx vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   With an AnimSeq (UAnimNodeSequence +0xD4) runs CheckLoopEvents (0x1125E630, slice 02) first with the time this tick
//   will advance, DeltaSeconds * (AnimSeq->RateScale (+0x60) * Rate), then the Super (0x10E600B0 =
//   UAnimNodeSequence::TickAnim). The product is formed in double and rounded to float on the argument store.
void UHuxleyAnimNodeSequenceEx::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (AnimSeq)
	{
		FLOAT MoveDelta = (FLOAT)((DOUBLE)DeltaSeconds * ((DOUBLE)AnimSeq->RateScale * (DOUBLE)Rate));
		CheckLoopEvents(MoveDelta, DeltaSeconds);
	}
	Super::TickAnim(DeltaSeconds, TotalWeight);		// 0x10E600B0
}

/*-----------------------------------------------------------------------------
	UHuxleyAnim_AimOffset
-----------------------------------------------------------------------------*/

// 0x112620E0 [UHuxleyAnim_AimOffset vtable +284, slot 71 = UAnimNode::InitAnim]  retn 8
//   Super (0x10D6DC10 = UAnimNodeAimOffset::InitAnim), then caches the mesh owner as PawnOwner (+0x178, AHuxleyCharacter,
//   Cast 0x11199FE0) when it changed and the mesh has an owner.
void UHuxleyAnim_AimOffset::InitAnim(USkeletalMeshComponent* meshComp, UAnimNodeBlendBase* Parent)
{
	Super::InitAnim(meshComp, Parent);		// 0x10D6DC10
	if (PawnOwner != meshComp->GetOwner())
	{
		if (meshComp->GetOwner())
		{
			PawnOwner = Cast<AHuxleyCharacter>(meshComp->GetOwner());
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBaseBlendNode  (BlendByPhysicsEx, PubliusBaseBlendNode, PubliusCeilingFall, PubliusJump inherit the slot)
-----------------------------------------------------------------------------*/

// 0x11262120 [UHuxleyAnimBaseBlendNode vtable +284, slot 71 = UAnimNode::InitAnim; shared by PhysicsEx, PubliusBaseBlendNode,
//   PubliusCeilingFall, PubliusJump]  retn 8
//   Super (0x10D67EC0 = UAnimNodeBlendList::InitAnim), then re-caches the mesh owner as HuxleyPawnOwner (+0xF8, Cast
//   0x111BE440) when it changed. A NULL owner is stored as NULL (no guard, unlike the AimOffset node).
void UHuxleyAnimBaseBlendNode::InitAnim(USkeletalMeshComponent* meshComp, UAnimNodeBlendBase* Parent)
{
	Super::InitAnim(meshComp, Parent);		// 0x10D67EC0
	if (HuxleyPawnOwner != meshComp->GetOwner())
	{
		HuxleyPawnOwner = Cast<AHuxleyPawn>(meshComp->GetOwner());
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimPubliusJump
-----------------------------------------------------------------------------*/

// 0x11262160 [UHuxleyAnimPubliusJump vtable +388, slot 97 = SetActiveChild]  retn 8
//   Super (0x10D67F70), then restarts the new child's sequence (looping flag kept, rate 1, from 0). ChildIndex is not
//   range checked.
void UHuxleyAnimPubliusJump::SetActiveChild(INT ChildIndex, FLOAT BlendTime)
{
	Super::SetActiveChild(ChildIndex, BlendTime);		// 0x10D67F70
	UAnimNodeSequence* Seq = Cast<UAnimNodeSequence>(HxRaw(Children, ChildIndex).Anim);		// 0x10D64480
	if (Seq)
	{
		Seq->PlayAnim(Seq->bLooping ? TRUE : FALSE, 1.f, 0.f);
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByTransition
-----------------------------------------------------------------------------*/

// 0x112621D0 [UHuxleyAnimBlendByTransition vtable +284, slot 71 = UAnimNode::InitAnim]  retn 8
//   Same as UHuxleyAnimBaseBlendNode::InitAnim with HuxleyPawnOwner at +0xF4 (this class derives from UHuxleyAnimBlendList
//   directly). Super = UAnimNodeBlendList::InitAnim (0x10D67EC0).
void UHuxleyAnimBlendByTransition::InitAnim(USkeletalMeshComponent* meshComp, UAnimNodeBlendBase* Parent)
{
	Super::InitAnim(meshComp, Parent);		// 0x10D67EC0
	if (HuxleyPawnOwner != meshComp->GetOwner())
	{
		HuxleyPawnOwner = Cast<AHuxleyPawn>(meshComp->GetOwner());
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByFall  (BlendByFallForPanthino inherits the slot)
-----------------------------------------------------------------------------*/

// 0x112626D0 [UHuxleyAnimBlendByFall vtable +88, slot 22 = UObject::PostEditChange(UProperty*); shared by ForPanthino]  retn 4
//   Editor hook: when the changed property is bIgnoreDoubleJumps the Children array is resized to match: with the flag
//   set, children are removed (Children.Remove(4, 1) + OnRemoveChild(4), vtable +380) until 4 are left; with it clear
//   and Num != 8, FOUR zeroed children are appended (one at a time, OnAddChild(newIndex), vtable +376). Quirks kept: a
//   node with fewer than 4 children would loop forever in the first branch, and the second branch adds 4 whatever the
//   count is (as long as it is not 8). The Super is NOT called: the exe ends with UObject::MarkPackageDirty(TRUE)
//   (0x109A81B0) in every case. A property whose internal index is -1 is named "<uninitialized>" (GetFName of 3240).
void UHuxleyAnimBlendByFall::PostEditChange(UProperty* PropertyThatChanged)
{
	FName PropName = (PropertyThatChanged->GetIndex() == INDEX_NONE) ? FName(TEXT("<uninitialized>")) : PropertyThatChanged->GetFName();
	if (PropName == FName(TEXT("bIgnoreDoubleJumps")))
	{
		if (bIgnoreDoubleJumps)
		{
			while (Children.Num() != 4)
			{
				Children.Remove(4, 1);		// 0x10D603E0
				OnRemoveChild(4);			// vtable +380, slot 95
			}
		}
		else if (Children.Num() != 8)
		{
			for (INT i = 0; i < 4; i++)
			{
				INT NewIndex = Children.AddZeroed(1);
				OnAddChild(NewIndex);		// vtable +376, slot 94
			}
		}
	}
	MarkPackageDirty(TRUE);		// 0x109A81B0
}

#endif	// RECOMP_PENDING_DECLS
