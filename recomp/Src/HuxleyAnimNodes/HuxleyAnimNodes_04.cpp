// HuxleyAnimNodes_04.cpp - uhuxleyanimnodes.cpp reconstruction, slice 04 (functions idx 218-257 of
// uhuxleyanimnodes.tags.tsv, 0x112629A0 - 0x1126504F, uhuxleyanimnodes.c lines 5511-7290).
// See HuxleyAnimNodes_04.NOTES.md for the 40-function table.
//
// 40 functions: 25 are real source and are below; 15 are generated (a CastChecked<UAnimNodeSequence> template instance,
// 7 trivial return-this stubs, 7 destructor / deleting-destructor bodies) and only listed in the NOTES. The unnamed
// virtuals and helpers are declared in HuxleyAnimNodes_04.decls, so the definitions sit inside RECOMP_PENDING_DECLS.
//
// UAnimNode / UAnimNodeBlendBase / USkelControlBase virtual slots used here (numbers proven by the exe's own calls,
// names from the reference declaration order, as in slice 01): 69 PlayAnim, 70 StopAnim (and USkelControlBase
// GetAffectedBones), 71 CalculateNewBoneTransforms (USkelControlBase), 74 TickAnim, 75 CanBlendOutFrom, 76 CanBlendTo,
// 79 OnBecomeRelevant, 80 OnCeaseRelevant, 81 SetAnim, 82 SetPosition, 84 AActor::IsPlayerPawn (on the pawn),
// 90 GetSliderDrawValue, 92 UAnimNodeSequence::GetNormalizedPosition, 93 OnChildAnimEnd, 94 OnAddChild, 95
// UAnimNodeSequence::GetAnimPlaybackLength (UAnimNodeBlendBase: OnRemoveChild), 97 SetActiveChild.
//
// x87 note: the exe computes many of these float expressions in extended precision and rounds at each store to memory;
// the C++ here keeps the same operation order, in float unless the decompile shows a double (then DOUBLE is used).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// Routines of uhuxleyanimnodes.cpp that live in other slices (still unnamed there). __fastcall(ecx, edx_unused, ...)
// stands in for __thiscall on a free declaration; nothing here is linked.
// 0x11261950 [UHuxleyAnimBlendStopByMoving]: remembers the pawn's yaw in LastPawnYaw (+0x104) and returns TRUE when the
//   yaw changed by more than RoatateThresh, or the pawn's speed exceeds StopAnimSpeed, or the active child's sequence
//   node is not playing.
// (integration: now UHuxleyAnimBlendStopByMoving::IsPawnMoving, HuxleyAnimNodes_03)
// 0x11260290 [UHuxleyAnimBlendByTransition]: clears bPlayingIntro/bPlayingOutro/bPlayedOutro, then SetActiveChild(1,
//   (1 - Children[1].Weight) * ChildBlendInTime[1]) (vtable +388).
// (integration: now UHuxleyAnimBlendByTransition::ResumeMainChild, HuxleyAnimNodes_02)
// 0x1125F710 [UHuxleyAnim_TurnInPlace]: first entry of PlayerNodes (+0x11C) that is non-NULL and has an AnimSeq (+0xD4),
//   else NULL.
// (integration: now UHuxleyAnim_TurnInPlace::GetFirstValidPlayerNode, HuxleyAnimNodes_02)

// 0x109F2930 (__cdecl, one WORD argument): sign-extends a 16-bit angle held in the low word.
static INT HxSignedWord(INT Angle)
{
	const INT Low = Angle & 0xFFFF;
	return Low > 0x7FFF ? Low - 0x10000 : Low;
}

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_Twist
-----------------------------------------------------------------------------*/

// 0x112629A0 [UHuxleySkelControl_Twist vtable +280, slot 70 = USkelControlBase::GetAffectedBones]  retn 0xC
//   Only the bone itself, and only while the control is not dormant (bDormant = bit 1 of the flags at +0xC8).
void UHuxleySkelControl_Twist::GetAffectedBones(INT BoneIndex, USkeletalMeshComponent* SkelComp, TArray<INT>& OutBoneIndices)
{
	check(OutBoneIndices.Num() == 0);		// UHuxleyAnimNodes.cpp line 1522
	if (!bDormant)
	{
		OutBoneIndices.AddItem(BoneIndex);
	}
}

// 0x11263EF0 [UHuxleySkelControl_Twist vtable +284, slot 71 = USkelControlBase::CalculateNewBoneTransforms]  retn 0xC
//   For a pawn that is not driving a vehicle the bone is rotated in the actor-space frame: pitch = the view pitch scaled
//   into the bone's LeanData tolerances (lower tolerance when looking down, upper when looking up), yaw = the bone's
//   TwistData BoneAdj. The result is BoneMatrix * ((FrameTM * RotMatrix) * FrameTM^-1) with the bone's own translation
//   put back. Any other owner (or a vehicle driver) gets the unchanged bone matrix.
//   Quirks kept: a Controller whose Rotation.Pitch is 0 falls back to RemoteViewPitch << 8; the 16-bit wrap of the view
//   pitch subtracts 0xFFFF (not 0x10000); SpaceBases is indexed without a bounds check.
void UHuxleySkelControl_Twist::CalculateNewBoneTransforms(INT BoneIndex, USkeletalMeshComponent* SkelComp, TArray<FMatrix>& OutBoneTransforms)
{
	check(OutBoneTransforms.Num() == 0);		// UHuxleyAnimNodes.cpp line 1530

	INT TwistIndex = INDEX_NONE;
	for (INT i = 0; i < TwistData.Num(); i++)
	{
		if (TwistData(i).BoneIndex == BoneIndex)
		{
			TwistIndex = i;
			break;
		}
	}
	INT LeanIndex = INDEX_NONE;
	for (INT i = 0; i < LeanData.Num(); i++)
	{
		if (LeanData(i).BoneIndex == BoneIndex)
		{
			LeanIndex = i;
			break;
		}
	}

	FMatrix BoneMatrix = SkelComp->SpaceBases.GetTypedData()[BoneIndex];		// SkelComp +0x20C, 64-byte copy

	AHuxleyPawn* Pawn = Cast<AHuxleyPawn>(SkelComp->GetOwner());		// class-chain walk against AHuxleyPawn::StaticClass (0x123F1320)
	if (Pawn && !Pawn->DrivenVehicle)							// APawn +0x368
	{
		FMatrix FrameTM = SkelComp->CalcComponentToFrameMatrix(BoneIndex, BCS_ActorSpace, NAME_None);		// 0x10B5ECE0, space 1
		FrameTM.M[3][0] = 0.f;
		FrameTM.M[3][1] = 0.f;
		FrameTM.M[3][2] = 0.f;

		INT LeanPitch = 0;
		if (LeanIndex >= 0)
		{
			INT ViewPitch;
			if (Pawn->Controller && Pawn->Controller->Rotation.Pitch != 0)	// Controller +0x1D0, Rotation.Pitch at +0xF8
			{
				ViewPitch = Pawn->Controller->Rotation.Pitch;
			}
			else
			{
				ViewPitch = (INT)Pawn->RemoteViewPitch << 8;				// APawn +0x1FE
			}
			if (ViewPitch > 0x7FFF)
			{
				ViewPitch -= 0xFFFF;										// sic: 0xFFFF, not 0x10000
			}

			INT Magnitude;
			if (ViewPitch >= -16384)
			{
				if (ViewPitch >= 0x4000)
				{
					ViewPitch = 0x4000;
					Magnitude = 0x4000;
				}
				else if (ViewPitch >= 0)
				{
					Magnitude = ViewPitch;
				}
				else
				{
					Magnitude = -ViewPitch;
				}
			}
			else
			{
				ViewPitch = -16384;
				Magnitude = 16384;
			}
			const FLOAT PitchAlpha = (FLOAT)Magnitude * 0.00006103515625f;		// 1/16384

			if (ViewPitch < 0)
			{
				LeanPitch = (INT)((DOUBLE)LeanData(LeanIndex).BonePitchLowerTolerance * PitchAlpha);		// __ftol2_sse: truncation
			}
			else if (ViewPitch > 0)
			{
				LeanPitch = (INT)((DOUBLE)LeanData(LeanIndex).BonePitchUpperTolerance * PitchAlpha);
			}
		}
		INT TwistYaw = 0;
		if (TwistIndex >= 0)
		{
			TwistYaw = TwistData(TwistIndex).BoneAdj;
		}
		const FRotator Rot(LeanPitch, TwistYaw, 0);

		const FMatrix InverseFrame = FrameTM.Inverse();							// 0x10957040
		const FMatrix RotMatrix = FRotationMatrix(Rot);							// 0x10957170
		const FMatrix FrameRot = FrameTM * RotMatrix;							// 0x10956CE0 (this * arg)
		const FMatrix InFrame = FrameRot * InverseFrame;
		FMatrix Result = BoneMatrix * InFrame;
		Result.M[3][0] = BoneMatrix.M[3][0];
		Result.M[3][1] = BoneMatrix.M[3][1];
		Result.M[3][2] = BoneMatrix.M[3][2];
		BoneMatrix = Result;
	}
	OutBoneTransforms.AddItem(BoneMatrix);
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendBySpeed
-----------------------------------------------------------------------------*/

// 0x11262A50 [UHuxleyAnimBlendBySpeed vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   Child2Weight = (speed - MinSpeed) / (MaxSpeed - MinSpeed) from the owner's velocity. A MaxSpeed that is not above
//   MinSpeed is logged (name 767, suppressible) and bumped to MinSpeed + 1 first. The Super (0x10D61D10 =
//   UAnimNodeBlend::TickAnim) always runs last. Speed is the square sum Y*Y + X*X + Z*Z, in that order.
void UHuxleyAnimBlendBySpeed::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (SkelComponent && SkelComponent->GetOwner())
	{
		if (MinSpeed >= MaxSpeed)
		{
			if (!FName::SafeSuppressed((EName)767))		// 0x10908450
			{
				GLog->Logf((EName)767, TEXT("%s with MaxSpeed <= MinSpeed, increasing MaxSpeed"), *GetPathName());		// 0x109A2A90 = GetPathName(NULL)
			}
			MaxSpeed = MinSpeed + 1.f;
		}
		const FVector& Vel = SkelComponent->GetOwner()->Velocity;		// Owner +0x104
		const FLOAT SquareSum = Vel.Y * Vel.Y + Vel.X * Vel.X + Vel.Z * Vel.Z;
		const FLOAT Speed = appSqrt(SquareSum);
		Child2Weight = (Speed - MinSpeed) / (MaxSpeed - MinSpeed);
	}
	UAnimNodeBlend::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D61D10
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendStopByMoving
-----------------------------------------------------------------------------*/

// 0x11262BB0 [UHuxleyAnimBlendStopByMoving vtable +296, slot 74 = TickAnim]  retn 8
//   Super tick first (unless bStopTick, bit 0 of the flags at +0xF8), then, with an owner, a pawn that turned or moved
//   (0x11261950) switches to child 0 with a 0.1 s blend (SetActiveChild, vtable +388).
void UHuxleyAnimBlendStopByMoving::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (!bStopTick)
	{
		UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
	}
	if (SkelComponent && SkelComponent->GetOwner())
	{
		if (IsPawnMoving())						// 0x11261950
		{
			SetActiveChild(0, 0.1f);
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendBase
-----------------------------------------------------------------------------*/

// 0x11262C10 [UHuxleyAnimBlendBase vtable +396, slot 99 = SetActiveChildEx; every UHuxleyAnimBlendBase subclass inherits]  retn 0xC
//   Optionally detaches and reattaches the mesh component (FComponentReattachContext: ctor 0x10AA30A0 detaches when the
//   component is attached and has a scene, dtor 0x10A9E010 reattaches; here it lives only for the one statement).
//   When the active child really changes: blend time from the virtual GetBlendTime (+392), the engine's non-virtual
//   UAnimNodeBlendList::SetActiveChild body (0x10D67F70, called directly, not through the vtable), then
//   PlayChildrenAnim(PlayType) (vtable +408).
void UHuxleyAnimBlendBase::SetActiveChildEx(INT ChildIndex, BYTE PlayType, UBOOL ReCreateContext)
{
	if (ReCreateContext && SkelComponent)
	{
		FComponentReattachContext ReattachContext(SkelComponent);
	}
	if (ActiveChildIndex != ChildIndex)
	{
		const FLOAT NewBlendTime = GetBlendTime(ChildIndex, FALSE);
		UAnimNodeBlendList::SetActiveChild(ChildIndex, NewBlendTime);	// 0x10D67F70
		PlayChildrenAnim(PlayType);
	}
}

// 0x11262C80 [UHuxleyAnimBlendBase vtable +400, slot 100 = SetActiveChildUnConditional]  retn 0xC
//   The same without the ChildIndex test: always re-activates.
void UHuxleyAnimBlendBase::SetActiveChildUnConditional(INT ChildIndex, BYTE PlayType, UBOOL ReCreateContext)
{
	if (ReCreateContext && SkelComponent)
	{
		FComponentReattachContext ReattachContext(SkelComponent);
	}
	const FLOAT NewBlendTime = GetBlendTime(ChildIndex, FALSE);
	UAnimNodeBlendList::SetActiveChild(ChildIndex, NewBlendTime);		// 0x10D67F70
	PlayChildrenAnim(PlayType);
}

/*-----------------------------------------------------------------------------
	UHuxAnimNodeRandom  (UHuxleyAnimBlendRandomSimple inherits both)
-----------------------------------------------------------------------------*/

// 0x11262CE0 [UHuxAnimNodeRandom, non-virtual helper (name is a guess)]  retn 0
//   Picks a child index other than the active one, weighted by RandomInfo.Chance (percent roll against Chance, retried
//   until it passes). Quirks kept: the loop test is i <= RandomInfo.Num() (not <), so an index one past the end ends the
//   loop and is returned; with only one child the candidate list is empty and rand() % 0 divides by zero.
INT UHuxAnimNodeRandom::PickRandomChildIndex()
{
	TArray<INT> Candidates;
	for (INT ChildIndex = 0; ChildIndex < Children.Num(); ChildIndex++)
	{
		if (ChildIndex != ActiveChildIndex)
		{
			Candidates.AddItem(ChildIndex);
		}
	}
	INT Picked = Candidates.GetTypedData()[appRand() % Candidates.Num()];
	while (Picked <= RandomInfo.Num())
	{
		const FRandomAnimInfo* Info = RandomInfo.GetTypedData() + Picked;
		const FLOAT Roll = (FLOAT)(appRand() % 100);
		if (!Info)
		{
			break;
		}
		if ((DOUBLE)Info->Chance >= (DOUBLE)Roll / 100.0)
		{
			break;
		}
		Picked = Candidates.GetTypedData()[appRand() % Candidates.Num()];
	}
	return Picked;
}

// 0x11264240 [UHuxAnimNodeRandom vtable +392, slot 98, new (name is a guess); BlendRandomSimple inherits]  retn 4
//   Called with the child whose animation just ended (NULL = start). With children: NULL forgets the active child; a
//   stale Child (not the active one) is ignored; an active child with loops left just loses one loop; otherwise a new
//   child is chosen (0x11262CE0), its loop count rolled between LoopCountMin and LoopCountMax, and it becomes active
//   with its BlendInTime (default 0.1). Whatever is active afterwards is restarted without looping at rate 1.
//   Quirks kept: three debug lines are always logged and "%f" is given an INT (garbage text); Children[ActiveChildIndex]
//   is read unchecked (index -1 when the candidate list was empty).
void UHuxAnimNodeRandom::PickNextChild(UAnimNode* Child)
{
	if (Children.Num())
	{
		if (!Child)
		{
			ActiveChildIndex = -1;
		}
		UBOOL bPickNewChild = TRUE;
		if (ActiveChildIndex >= 0 && ActiveChildIndex < RandomInfo.Num())
		{
			if (Children.GetTypedData()[ActiveChildIndex].Anim != Child)
			{
				return;
			}
			FRandomAnimInfo* Info = RandomInfo.GetTypedData() + ActiveChildIndex;
			if (Info->LoopCount)
			{
				Info->LoopCount--;
				bPickNewChild = FALSE;
			}
		}
		if (bPickNewChild)
		{
			TArray<INT> Candidates;
			for (INT ChildIndex = 0; ChildIndex < Children.Num(); ChildIndex++)
			{
				if (ChildIndex != ActiveChildIndex)
				{
					Candidates.AddItem(ChildIndex);
				}
			}
			if (Candidates.Num())
			{
				const INT DesiredChildIdx = PickRandomChildIndex();
				FLOAT BlendTime = 0.1f;
				GLog->Logf(TEXT("==================================="));
				GLog->Logf(TEXT("DesiredChildIdx : %f"), DesiredChildIdx);		// sic: %f with an INT
				GLog->Logf(TEXT("==================================="));
				if (DesiredChildIdx < RandomInfo.Num())
				{
					FRandomAnimInfo* Info = RandomInfo.GetTypedData() + DesiredChildIdx;
					BlendTime = Info->BlendInTime;
					const INT LoopRange = (INT)Info->LoopCountMax - (INT)Info->LoopCountMin;
					if (LoopRange <= 0)
					{
						Info->LoopCount = Info->LoopCountMin;
					}
					else
					{
						Info->LoopCount = Info->LoopCountMin + appRand() % LoopRange;
					}
				}
				SetActiveChild(DesiredChildIdx, BlendTime);		// vtable +388, slot 97
			}
		}

		UAnimNodeSequence* Seq = Cast<UAnimNodeSequence>(Children.GetTypedData()[ActiveChildIndex].Anim);		// 0x10D64480
		if (Seq)
		{
			Seq->PlayAnim(FALSE, 1.f, 0.f);		// vtable +276, slot 69
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendBySquadMsg
-----------------------------------------------------------------------------*/

// 0x11262E10 [UHuxleyAnimBlendBySquadMsg vtable +376, slot 94 = UAnimNodeBlendBase::OnAddChild]  retn 4
//   Super (0x10D5FAE0 = UAnimNodeBlendBase::OnAddChild, which calls RenameChildConnectors, vtable +384), then the new
//   child starts with a target weight of 0.15 (bits 0x3E19999A).
void UHuxleyAnimBlendBySquadMsg::OnAddChild(INT ChildNum)
{
	Super::OnAddChild(ChildNum);		// 0x10D5FAE0
	TargetWeight.AddItem(0.15f);
}

/*-----------------------------------------------------------------------------
	UHuxleyAnim_TurnInPlace_Player
-----------------------------------------------------------------------------*/

// 0x11262F00 [UHuxleyAnim_TurnInPlace_Player, non-virtual helper (name is a guess)]  retn 8
//   Looks TransName up in TIP_Transitions and plays that entry's animation: SetAnim when the node isn't already on it
//   (vtable +324), then PlayAnim(FALSE, Rate, 0) (+276). An unknown name is only logged.
void UHuxleyAnim_TurnInPlace_Player::PlayTransition(FName TransName)
{
	INT TransitionIndex = INDEX_NONE;
	for (INT i = 0; i < TIP_Transitions.Num(); i++)
	{
		if (TIP_Transitions(i).TransName == TransName)
		{
			TransitionIndex = i;
			break;
		}
	}
	if (TransitionIndex == INDEX_NONE)
	{
		GLog->Logf(TEXT("UHuxleyAnim_TurnInPlace_Player: Transition not found for %s"), *TransName.ToString());		// 0x10996120 = FName::ToString
	}
	else
	{
		const FTIP_Transition& Transition = TIP_Transitions(TransitionIndex);
		if (AnimSeqName != Transition.AnimName)
		{
			SetAnim(Transition.AnimName);
		}
		PlayAnim(FALSE, Rate, 0.f);
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnim_TurnInPlace
-----------------------------------------------------------------------------*/

// 0x11262E70 [UHuxleyAnim_TurnInPlace vtable +360, slot 90 = UAnimNode::GetSliderDrawValue]  retn 8
FString UHuxleyAnim_TurnInPlace::GetSliderDrawValue(INT SliderIndex)
{
	check(0 == SliderIndex);		// UHuxleyAnimNodes.cpp line 3418
	return FString::Printf(TEXT("Yaw Offset: %d"), YawOffset);
}

// 0x112644F0 [UHuxleyAnim_TurnInPlace vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   Turn-in-place for a pawn: tracks the pawn's yaw (CurrentYaw = pawn Rotation.Yaw, or the stored LastPawnYaw without a
//   pawn), accumulates the 16-bit yaw change into YawOffset and the pawn's turn rate into PawnRotationRate. While the
//   node is relevant (TotalWeight > 1e-5) and either a pawn exists or the editor is previewing:
//    - playing a transition: YawOffset drains by RotationOffset/PlayLength*DeltaSeconds per tick (appFloor, 0x1099A390);
//      when the player node stopped or fewer than TransitionBlendTime seconds remain, the blend is aimed back to 0
//      (over the remaining time) and, once Child2Weight is down, the transition ends and YawOffset is re-wrapped;
//      the first half of the animation (CurrentTime / length < 0.5) allows swapping to a better transition;
//    - not playing (or in the first half): the predicted yaw offset (YawOffset + PawnRotationRate * time left) is
//      compared with every RotTransitions entry of the same sign whose |RotationOffset| - TransitionThresholdAngle is below
//      it; the largest |RotationOffset| wins. A new winner either starts a transition (SetBlendTarget(1, TransitionBlendTime),
//      every PlayerNodes entry plays it) or, in the first half, replaces the running one and keeps its time.
//   Otherwise YawOffset is cleared (and every OffsetNodes entry's TurnInPlaceOffset) and a running transition is cut.
//   Always ends with LastPawnYaw / bInitialized (pawn only) and Super (0x10D61D10 = UAnimNodeBlend::TickAnim).
void UHuxleyAnim_TurnInPlace::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	INT CurrentYaw;
	if (HuxleyPawnOwner)
	{
		CurrentYaw = HuxleyPawnOwner->Rotation.Yaw;			// +0xFC
	}
	else
	{
		CurrentYaw = LastPawnYaw;
	}
	PawnRotationRate = 0.f;

	if ((HuxleyPawnOwner || (GIsEditor && !GIsGame)) && TotalWeight > 1.e-5f)
	{
		if (bInitialized)
		{
			const INT DeltaYaw = HxSignedWord(CurrentYaw - LastPawnYaw);
			YawOffset += DeltaYaw;
			PawnRotationRate = (FLOAT)((DOUBLE)DeltaYaw / DeltaSeconds);
		}

		UBOOL bFirstHalf = FALSE;		// v5 / v42 in the decompile always carry the same value
		if (bPlayingTurnTransition)
		{
			UHuxleyAnim_TurnInPlace_Player* PlayerNode = GetFirstValidPlayerNode();		// 0x1125F710
			if (!PlayerNode)
			{
				GLog->Logf(TEXT("No Player node while playing transition!!!"));
				SetBlendTarget(0.f, 0.f);					// 0x10D61DF0
				bPlayingTurnTransition = FALSE;
			}
			else
			{
				const FLOAT PlayLength = PlayerNode->GetAnimPlaybackLength();		// vtable +380
				const FLOAT YawStep = RotTransitions(CurrentTransitionIndex).RotationOffset / PlayLength * DeltaSeconds;
				YawOffset -= appFloor(YawStep);									// 0x1099A390
				const FLOAT TimeLeft = PlayerNode->AnimSeq->SequenceLength - PlayerNode->CurrentTime;		// AnimSeq +0xD4, length +0x58
				UBOOL bCheckBlendOutDone = TRUE;
				if (PlayerNode->bPlaying && TransitionBlendTime < TimeLeft)
				{
					bCheckBlendOutDone = FALSE;
				}
				if (bCheckBlendOutDone)
				{
					if (Child2WeightTarget != 0.f)
					{
						SetBlendTarget(0.f, TimeLeft);
					}
					if (!(Child2Weight > 1.e-5f))
					{
						bPlayingTurnTransition = FALSE;
						YawOffset = HxSignedWord(YawOffset);					// 0x109F2930
					}
				}
				const FLOAT SequenceLength = PlayerNode->AnimSeq->SequenceLength;
				if (SequenceLength > 0.f)
				{
					bFirstHalf = (0.5 > (DOUBLE)PlayerNode->CurrentTime / SequenceLength);
				}
			}
		}

		if (!bPlayingTurnTransition || bFirstHalf)
		{
			const FLOAT CurrentOffset = (FLOAT)HxSignedWord(YawOffset);
			INT BestIndex = -1;
			FLOAT BestOffset = 0.f;
			UHuxleyAnim_TurnInPlace_Player* PlayerNode = GetFirstValidPlayerNode();
			FLOAT TimeLeft = 0.f;
			if (bPlayingTurnTransition && PlayerNode && PlayerNode->AnimSeq)
			{
				const FLOAT PlayedFraction = 1.f - PlayerNode->GetNormalizedPosition();	// vtable +368, in double
				TimeLeft = PlayerNode->GetAnimPlaybackLength() * PlayedFraction;
			}
			const FLOAT PredictedOffset = TimeLeft * PawnRotationRate + CurrentOffset;
			if (RotTransitions.Num() > 0)
			{
				const FLOAT AbsPredicted = Abs(PredictedOffset);
				const FLOAT Threshold = TransitionThresholdAngle;
				for (INT i = 0; i < RotTransitions.Num(); i++)
				{
					const FLOAT RotationOffset = RotTransitions.GetTypedData()[i].RotationOffset;
					const FLOAT AbsOffset = Abs(RotationOffset);
					if (RotationOffset * CurrentOffset >= 0.f && (DOUBLE)AbsPredicted > (DOUBLE)AbsOffset - Threshold)
					{
						if (BestIndex == -1)
						{
							BestOffset = RotationOffset;
							BestIndex = i;
						}
						else if (AbsOffset > Abs(BestOffset))
						{
							BestOffset = RotationOffset;
							BestIndex = i;
						}
					}
				}
				if (BestIndex != -1)
				{
					if (bFirstHalf)
					{
						const FLOAT CurrentRotation = RotTransitions.GetTypedData()[CurrentTransitionIndex].RotationOffset;
						const FLOAT BestRotation = RotTransitions.GetTypedData()[BestIndex].RotationOffset;
						const UBOOL bSameSign = (BestRotation * CurrentRotation > 0.f);
						const FLOAT AbsBest = Abs(BestRotation);
						const FLOAT AbsCurrent = Abs(CurrentRotation);
						if (bSameSign && BestIndex != CurrentTransitionIndex && (AbsCurrent <= AbsBest || (DOUBLE)Threshold + AbsBest > (DOUBLE)AbsPredicted))
						{
							FLOAT KeepTime = 0.f;
							if (PlayerNode)
							{
								KeepTime = PlayerNode->CurrentTime;
							}
							CurrentTransitionIndex = BestIndex;
							for (INT i = 0; i < PlayerNodes.Num(); i++)
							{
								PlayerNodes(i)->PlayTransition(RotTransitions.GetTypedData()[CurrentTransitionIndex].TransName);
								PlayerNodes(i)->SetPosition(KeepTime, FALSE);		// vtable +328, slot 82
							}
						}
					}
					else
					{
						bPlayingTurnTransition = TRUE;
						bRootRotInitialized = FALSE;
						CurrentTransitionIndex = BestIndex;
						SetBlendTarget(1.f, TransitionBlendTime);
						for (INT i = 0; i < PlayerNodes.Num(); i++)
						{
							PlayerNodes(i)->PlayTransition(RotTransitions.GetTypedData()[CurrentTransitionIndex].TransName);
						}
					}
				}
			}
		}
	}
	else
	{
		if (YawOffset)
		{
			YawOffset = 0;
			for (INT i = 0; i < OffsetNodes.Num(); i++)		// the exe unrolls this by four
			{
				if (OffsetNodes(i))
				{
					OffsetNodes(i)->TurnInPlaceOffset = 0.f;	// UHuxleyAnim_AimOffset +0x17C
				}
			}
		}
		if (bPlayingTurnTransition)
		{
			bPlayingTurnTransition = FALSE;
			SetBlendTarget(0.f, 0.f);
		}
	}

	if (HuxleyPawnOwner)
	{
		bInitialized = TRUE;
		LastPawnYaw = CurrentYaw;
	}
	UAnimNodeBlend::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D61D10
}

/*-----------------------------------------------------------------------------
	UHuxleyAnim_BlendAnimsByDirection  (SixWay inherits)
-----------------------------------------------------------------------------*/

// 0x11264450 [UHuxleyAnim_BlendAnimsByDirection vtable +360, slot 90 = GetSliderDrawValue]  retn 8
//   DirAngle in degrees (the constant is the float 180/PI widened to double, double product rounded to float) and a
//   degree sign (176).
FString UHuxleyAnim_BlendAnimsByDirection::GetSliderDrawValue(INT SliderIndex)
{
	check(0 == SliderIndex);		// UHuxleyAnimNodes.cpp line 2981
	const FLOAT Degrees = (FLOAT)((DOUBLE)DirAngle * 57.2957763671875);
	return FString::Printf(TEXT("%3.2f%c"), Degrees, 176);
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendList  (shared by BaseBlendNode, BlendByPhysicsEx, PubliusBaseBlendNode, PubliusCeilingFall,
	PubliusJump, BlendByTransition)
-----------------------------------------------------------------------------*/

// 0x11264B40 [UHuxleyAnimBlendList vtable +360, slot 90 = GetSliderDrawValue]  retn 8
//   The slider position and the name of the child it points at (index = (Num - 1) * SliderPosition truncated; the
//   child is read unchecked, so a position outside 0..1 reads out of range).
FString UHuxleyAnimBlendList::GetSliderDrawValue(INT SliderIndex)
{
	check(0 == SliderIndex);		// UHuxleyAnimNodes.cpp line 3682
	const FLOAT ScaledPosition = (FLOAT)((DOUBLE)(Children.Num() - 1) * SliderPosition);
	const FString ChildName = Children.GetTypedData()[(INT)ScaledPosition].Name.ToString();		// 0x10996120
	return FString::Printf(TEXT("%3.2f %s"), SliderPosition, *ChildName);					// 0x10C4C370
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByTransition  (Children: 0 = intro, 1 = main, 2 = outro; flags at +0xF8: bInitialized 1,
	bPlayingIntro 2, bPlayingOutro 4, bPlayedOutro 8)
-----------------------------------------------------------------------------*/

// 0x11263050 [UHuxleyAnimBlendByTransition, non-virtual helper (name is a guess)]  retn 0
//   Clears the three transition flags. When child 0 (the intro) has sequence nodes: every one plays once (rate 1.5 for a
//   player pawn - AActor vtable +336 = IsPlayerPawn, name from its shape - else 1.0), bPlayingIntro is set and child 0
//   becomes active with blend time (1 - Children[0].Weight) * ChildBlendInTime[0]; returns TRUE. Otherwise FALSE.
UBOOL UHuxleyAnimBlendByTransition::PlayIntro()
{
	bPlayingIntro = FALSE;
	bPlayingOutro = FALSE;
	bPlayedOutro = FALSE;
	if (Children.GetTypedData()[0].Anim)
	{
		TArray<UAnimNodeSequence*> SeqNodes;
		Children.GetTypedData()[0].Anim->GetAnimSeqNodes(SeqNodes, NAME_None);		// 0x10D66D70
		UBOOL bPlayerPawn = FALSE;
		if (HuxleyPawnOwner)
		{
			bPlayerPawn = HuxleyPawnOwner->GetPlayerPawn() != NULL;		// PORT3240: retail 0x112630CA vtable +0x150 (slot 84 = GetPlayerPawn, 0x10B69890)
		}
		for (INT i = 0; i < SeqNodes.Num(); i++)
		{
			SeqNodes(i)->PlayAnim(FALSE, bPlayerPawn ? 1.5f : 1.f, 0.f);
			bPlayingIntro = TRUE;
		}
		if (bPlayingIntro)
		{
			const FLOAT IntroBlend = (FLOAT)((1.0 - Children.GetTypedData()[0].Weight) * ChildBlendInTime.GetTypedData()[0]);
			SetActiveChild(0, IntroBlend);										// vtable +388
			return TRUE;
		}
	}
	return FALSE;
}

// 0x112631C0 [UHuxleyAnimBlendByTransition, non-virtual helper (name is a guess)]  retn 0
//   Stops every sequence node under child 0 (StopAnim, vtable +280).
void UHuxleyAnimBlendByTransition::StopIntroAnims()
{
	if (Children.GetTypedData()[0].Anim)
	{
		TArray<UAnimNodeSequence*> SeqNodes;
		Children.GetTypedData()[0].Anim->GetAnimSeqNodes(SeqNodes, NAME_None);
		for (INT i = 0; i < SeqNodes.Num(); i++)
		{
			SeqNodes(i)->StopAnim();
		}
	}
}

// 0x11263260 [UHuxleyAnimBlendByTransition, non-virtual helper (name is a guess)]  retn 0
//   The same for child 2 (the outro).
void UHuxleyAnimBlendByTransition::StopOutroAnims()
{
	if (Children.GetTypedData()[2].Anim)
	{
		TArray<UAnimNodeSequence*> SeqNodes;
		Children.GetTypedData()[2].Anim->GetAnimSeqNodes(SeqNodes, NAME_None);
		for (INT i = 0; i < SeqNodes.Num(); i++)
		{
			SeqNodes(i)->StopAnim();
		}
	}
}

// 0x11263300 [UHuxleyAnimBlendByTransition, non-virtual helper (name is a guess)]  retn 4
//   TRUE when Node is one of the sequence nodes under child 0.
UBOOL UHuxleyAnimBlendByTransition::IsIntroAnim(UAnimNodeSequence* Node)
{
	if (!Children.GetTypedData()[0].Anim)
	{
		return FALSE;
	}
	TArray<UAnimNodeSequence*> SeqNodes;
	Children.GetTypedData()[0].Anim->GetAnimSeqNodes(SeqNodes, NAME_None);
	for (INT i = 0; i < SeqNodes.Num(); i++)
	{
		if (Node == SeqNodes(i))
		{
			return TRUE;
		}
	}
	return FALSE;
}

// 0x112633D0 [UHuxleyAnimBlendByTransition, non-virtual helper (name is a guess)]  retn 4
//   TRUE when Node is one of the sequence nodes under child 2.
UBOOL UHuxleyAnimBlendByTransition::IsOutroAnim(UAnimNodeSequence* Node)
{
	if (!Children.GetTypedData()[2].Anim)
	{
		return FALSE;
	}
	TArray<UAnimNodeSequence*> SeqNodes;
	Children.GetTypedData()[2].Anim->GetAnimSeqNodes(SeqNodes, NAME_None);
	for (INT i = 0; i < SeqNodes.Num(); i++)
	{
		if (Node == SeqNodes(i))
		{
			return TRUE;
		}
	}
	return FALSE;
}

// 0x11263530 [UHuxleyAnimBlendByTransition, non-virtual helper (name is a guess)]  retn 0
//   The first sequence node under child 0 (NULL when there is none).
UAnimNodeSequence* UHuxleyAnimBlendByTransition::GetIntroAnimNode()
{
	UAnimNodeSequence* Result = NULL;
	if (!Children.GetTypedData()[0].Anim)
	{
		return NULL;
	}
	TArray<UAnimNodeSequence*> SeqNodes;
	Children.GetTypedData()[0].Anim->GetAnimSeqNodes(SeqNodes, NAME_None);
	if (SeqNodes.Num() > 0)
	{
		Result = SeqNodes.GetTypedData()[0];
	}
	return Result;
}

// 0x112634A0 [UHuxleyAnimBlendByTransition vtable +372, slot 93 = UAnimNodeBlendBase::OnChildAnimEnd]  retn 0xC
//   Super (0x10D61C20). While relevant: the end of the intro stops the intro nodes and finishes the intro
//   (0x11260290); otherwise the end of the outro stops the outro nodes and marks it played (bPlayingOutro off,
//   bPlayedOutro on).
void UHuxleyAnimBlendByTransition::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
	if (NodeTotalWeight > 1.e-5f)
	{
		if (bPlayingIntro && IsIntroAnim(Child))
		{
			StopIntroAnims();
			ResumeMainChild();				// 0x11260290
		}
		else if (bPlayingOutro)
		{
			if (IsOutroAnim(Child))
			{
				StopOutroAnims();
				bPlayingOutro = FALSE;
				bPlayedOutro = TRUE;
			}
		}
	}
}

// 0x112635D0 [UHuxleyAnimBlendByTransition vtable +296, slot 74 = TickAnim]  retn 8
//   While relevant: a playing intro that is over (no node / no AnimSeq / within ChildBlendInTime[1] of its end) is
//   finished (0x11260290); a played outro that has the node fully relevant (>= 0.99999) restarts the intro
//   (bPlayedOutro off, PlayIntro); otherwise, when no outro is playing and (not yet initialised, no outro child, or
//   CanBlendOutFrom, vtable +300) and an outro child exists, vtable +304 (CanBlendTo, slice 01) is called and its result
//   thrown away (a no-op in this class: the exe really does this). Then bInitialized, the Super tick (0x10D62610), and the
//   pawn is told (once per world time) that a transition animation is playing: bPlayingTransitionAnimations (AHuxleyPawn
//   +0x478 bit 0) is cleared when PlayingTransitionAnimationsUpdateTime (+0x47C) is stale, and set again while child 0 or
//   child 2 has weight.
void UHuxleyAnimBlendByTransition::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (TotalWeight > 1.e-5f)
	{
		if (bPlayingIntro)
		{
			UAnimNodeSequence* IntroNode = GetIntroAnimNode();
			if (!IntroNode || !IntroNode->AnimSeq
				|| ChildBlendInTime.GetTypedData()[1] > (DOUBLE)(FLOAT)(IntroNode->AnimSeq->SequenceLength - IntroNode->CurrentTime))
			{
				ResumeMainChild();			// 0x11260290
			}
		}
		else if (bPlayedOutro)
		{
			if (Children.GetTypedData()[0].Anim && TotalWeight >= 0.99999f)
			{
				bPlayedOutro = FALSE;
				PlayIntro();
			}
		}
		else if (!bPlayingOutro
			&& (!bInitialized || !Children.GetTypedData()[2].Anim || CanBlendOutFrom())			// vtable +300
			&& Children.GetTypedData()[2].Anim)
		{
			CanBlendTo();																	// vtable +304, result unused
		}
	}
	bInitialized = TRUE;
	UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610

	if (HuxleyPawnOwner)
	{
		if (HuxleyPawnOwner->PlayingTransitionAnimationsUpdateTime != GWorld->GetTimeSeconds())		// 0x10AD2FD0
		{
			HuxleyPawnOwner->PlayingTransitionAnimationsUpdateTime = GWorld->GetTimeSeconds();
			HuxleyPawnOwner->bPlayingTransitionAnimations = FALSE;
		}
		if (TotalWeight > 1.e-5f)
		{
			const UBOOL bTransitionWeight = (Children.GetTypedData()[0].TotalWeight > 0.f || Children.GetTypedData()[2].TotalWeight > 0.f);
			HuxleyPawnOwner->bPlayingTransitionAnimations |= bTransitionWeight;
		}
	}
}

// 0x11264C60 [UHuxleyAnimBlendByTransition vtable +316, slot 79 = UAnimNode::OnBecomeRelevant]  retn 0
//   Super (0x10D5F960), flags cleared. Without an intro child, or when the intro cannot play, the node goes straight to
//   its main child: transition flags off and SetActiveChild(1, (1 - Children[1].Weight) * ChildBlendInTime[1]) (the same
//   code as 0x11260290, inlined here).
void UHuxleyAnimBlendByTransition::OnBecomeRelevant()
{
	Super::OnBecomeRelevant();		// 0x10D5F960
	bInitialized = FALSE;
	bPlayingIntro = FALSE;
	bPlayingOutro = FALSE;
	bPlayedOutro = FALSE;
	if (!Children.GetTypedData()[0].Anim || !PlayIntro())
	{
		bPlayingIntro = FALSE;
		bPlayingOutro = FALSE;
		bPlayedOutro = FALSE;
		const FLOAT MainBlend = (FLOAT)((1.0 - Children.GetTypedData()[1].Weight) * ChildBlendInTime.GetTypedData()[1]);
		SetActiveChild(1, MainBlend);										// vtable +388
	}
}

// 0x11264CD0 [UHuxleyAnimBlendByTransition vtable +320, slot 80 = UAnimNode::OnCeaseRelevant]  retn 0
//   Super (0x10D5F990), transition flags off (bInitialized stays), intro and outro nodes stopped.
void UHuxleyAnimBlendByTransition::OnCeaseRelevant()
{
	Super::OnCeaseRelevant();		// 0x10D5F990
	bPlayingIntro = FALSE;
	bPlayingOutro = FALSE;
	bPlayedOutro = FALSE;
	StopIntroAnims();
	StopOutroAnims();
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByFall  (BlendByFallForPanthino inherits)
-----------------------------------------------------------------------------*/

// 0x11263B30 [UHuxleyAnimBlendByFall vtable +296, slot 74 = TickAnim]  retn 8
//   Drives FallState (0 Up, 1 Down, 2 PreLand, 3 Land, 4 DoubleJump, 5 DoubleJumpDown, 6, 7, 8 None; names are guesses)
//   from the owner pawn:
//    - TotalWeight <= 0: FallState 8.
//    - pawn not falling (Physics != PHYS_Falling = 2): FallState 3 (SetFallState, vtable +412).
//    - falling: from state 0/4, once child[state]'s sequence has stopped, go to 5 (state 4) or 1 (state 0); in states
//      0/4/1/5 a vertical velocity above LastFallingVelocity is a (double) jump: 0 with bIgnoreDoubleJumps, else
//      bDidDoubleJump and 4; while falling down (Velocity.Z < 0) the pawn's position PreLandTime seconds ahead
//      (Max(PreLandTime, PreLandStartUprightTime) of free fall under gravity, traced from its feet) is checked: if the
//      trace hits sooner than PreLandTime, state 2. States 3/7/8 restart: bDidDoubleJump off, state 0 (rising) or 1, and the
//      child weights jump to 1 for the new state's child, 0 for the rest. Every falling tick stores Velocity.Z in
//      LastFallingVelocity.
//   Then the Super tick (0x10D62610) unless bStopTick. The 0/4 case checks State < Children.Num() before reading the
//   child; the SingleLineCheck result is ignored (only Hit.Time is used, 1.0 when nothing was hit).
void UHuxleyAnimBlendByFall::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (TotalWeight <= 0.f)
	{
		if (FallState != 8)
		{
			SetFallState(8);
		}
	}
	else if (SkelComponent && SkelComponent->GetOwner())
	{
		APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();		// AActor vtable +720
		if (Pawn)
		{
			if (Pawn->Physics == PHYS_Falling)					// APawn +0x64, == 2
			{
				const INT State = FallState;
				const FLOAT VelocityZ = Pawn->Velocity.Z;		// +0x10C
				switch (State)
				{
				case 0:
				case 4:
					if (State < Children.Num())
					{
						UAnimNodeSequence* Seq = CastChecked<UAnimNodeSequence>(Children.GetTypedData()[State].Anim);		// 0x11263810
						if (Seq)
						{
							if (!Seq->bPlaying)
							{
								if (FallState)
								{
									SetFallState(5);
								}
								else
								{
									SetFallState(1);
								}
							}
						}
					}
					// falls into the shared 1 / 5 handling
				case 1:
				case 5:
					if (VelocityZ > LastFallingVelocity)
					{
						if (bIgnoreDoubleJumps)
						{
							SetFallState(0);
						}
						else
						{
							bDidDoubleJump = TRUE;
							SetFallState(4);
						}
					}
					if (VelocityZ < 0.f)
					{
						FCheckResult Hit(1.f);													// 0x10AEFFC0
						const FLOAT T = Max(PreLandTime, PreLandStartUprightTime);				// 0x10907990
						const FLOAT GravityZ = Pawn->GetGravityZ();								// AActor vtable +308, slot 77
						const FLOAT HalfGravityX = 0.f * 0.5f;
						const FLOAT HalfGravityY = 0.f * 0.5f;
						const FLOAT HalfGravityZ = 0.5f * GravityZ;
						const FLOAT T2 = T * T;
						const FLOAT AccelX = HalfGravityX * T2;
						const FLOAT AccelY = HalfGravityY * T2;
						const FLOAT AccelZ = T2 * HalfGravityZ;
						const FLOAT TravelX = Pawn->Velocity.X * T;
						const FLOAT TravelY = Pawn->Velocity.Y * T;
						const FLOAT TravelZ = T * Pawn->Velocity.Z;
						const FLOAT DeltaX = TravelX + AccelX;
						const FLOAT DeltaY = TravelY + AccelY;
						const FLOAT DeltaZ = TravelZ + AccelZ;
						FLOAT FeetOffset = 0.f;
						if (Pawn->CylinderComponent)											// APawn +0x35C
						{
							FeetOffset = Pawn->CylinderComponent->CollisionHeight;				// +0x1C8
						}
						const FVector Start(Pawn->Location.X + 0.f, Pawn->Location.Y + 0.f, Pawn->Location.Z + (-FeetOffset));
						const FVector Extent(0.f, 0.f, 0.f);
						const FVector End(Start.X + DeltaX, Start.Y + DeltaY, Start.Z + DeltaZ);
						GWorld->SingleLineCheck(Hit, Pawn, End, Start, 0x2086, Extent, NULL);	// 0x10B7BA00, trace flags 0x2086, result unused
						const FLOAT HitTime = Hit.Time * T;
						if (PreLandTime > HitTime)
						{
							SetFallState(2);
						}
					}
					LastFallingVelocity = VelocityZ;
					break;

				case 3:
				case 7:
				case 8:
					bDidDoubleJump = FALSE;
					if (VelocityZ >= 0.f)
					{
						SetFallState(0);
					}
					else
					{
						SetFallState(1);
					}
					for (INT ChildIndex = 0; ChildIndex < Children.Num(); ChildIndex++)
					{
						if (ChildIndex == FallState)
						{
							Children.GetTypedData()[ChildIndex].Weight = 1.f;
						}
						else
						{
							Children.GetTypedData()[ChildIndex].Weight = 0.f;
						}
					}
					LastFallingVelocity = VelocityZ;
					break;

				default:
					LastFallingVelocity = VelocityZ;
					break;
				}
			}
			else if (FallState != 3)
			{
				SetFallState(3);
			}
		}
	}

	if (!bStopTick)
	{
		UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
	}
}

#endif	// RECOMP_PENDING_DECLS
