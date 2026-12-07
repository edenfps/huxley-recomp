// HuxleyAnimNodes_06.cpp - uhuxleyanimnodes.cpp reconstruction, slice 06 (functions idx 412-481 of
// uhuxleyanimnodes.tags.tsv, 0x1126AA10 - 0x1126DB10, uhuxleyanimnodes.c lines 10854-13383).
// See HuxleyAnimNodes_06.NOTES.md for the 70-function table.
//
// 70 functions: 57 are generated (IMPLEMENT_CLASS pieces, deleting destructors, inline constructors, Cast<T> /
// GetArchetype<T> templates) and only listed in the NOTES; 13 are real source and are below. The unnamed virtuals are
// declared in HuxleyAnimNodes_06.decls, so the definitions sit inside RECOMP_PENDING_DECLS.
//
// UAnimNode virtual slots used here (named from the reference declaration order, slot numbers proven by the exe's own
// calls): 71 InitAnim, 74 TickAnim, 75 CanBlendOutFrom, 93 OnChildAnimEnd, 96 RenameChildConnectors (UAnimNodeBlendBase:
// 93 OnChildAnimEnd, 94 OnAddChild, 95 OnRemoveChild, 96 RenameChildConnectors), 97 SetActiveChild, 99 SetActiveChildEx,
// 103 CalcDirection. UAnimNodeSequence: 69 PlayAnim (+276), 70 StopAnim (+280), 81 SetAnim (+324).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// Owner of an anim node's mesh: SkelComponent (UAnimNode +0x44) -> Owner (UActorComponent +0x54) -> GetAPawn()
// (AActor vtable +720, slot 180). Several exe functions skip the null checks; those spots say so.

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	OnChildAnimEnd of the three MultiBone based nodes (SquadMsg, WeaponEquip, MTankReload): identical bodies
-----------------------------------------------------------------------------*/

// 0x1126BAE0 [UHuxleyAnimBlendBySquadMsg vtable +372, slot 93 = OnChildAnimEnd]  retn 0xC
//   Super (0x10D61C20 = UAnimNodeBlendBase::OnChildAnimEnd), then tell script through the event OnAnimSequenceEnd
//   (generated eventOnAnimSequenceEnd: FindFunctionChecked + ProcessEvent through vtable +244, no parameters).
void UHuxleyAnimBlendBySquadMsg::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
	eventOnAnimSequenceEnd();
}

// 0x1126BC10 [UHuxleyAnimBlendByWeaponEquip vtable +372, slot 93 = OnChildAnimEnd]  retn 0xC
//   Same body as SquadMsg's.
void UHuxleyAnimBlendByWeaponEquip::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
	eventOnAnimSequenceEnd();
}

// 0x1126BD40 [UHuxleyAnimBlendForMTankReload vtable +372, slot 93 = OnChildAnimEnd]  retn 0xC
//   Same body as SquadMsg's.
void UHuxleyAnimBlendForMTankReload::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
	eventOnAnimSequenceEnd();
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByDirection  (BlendByDirectionLadder overrides the slot itself; BlendByDodge too)
-----------------------------------------------------------------------------*/

// 0x1126C8A0 [UHuxleyAnimBlendByDirection vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   Without weight the node forgets its direction (FBDir_None = 4). Otherwise:
//   - bAdjustRateByVelocity: for a Pawn owner (class check against APawn 0x10B72FB0; no GetAPawn here, the owner itself
//     is used) every UHuxleyAnimNodeSequence child gets Rate = Clamp(|Velocity| / (speed factor * GroundSpeed), 0, 100)
//     where the factor is CrouchedPct (bIsCrouched, bit 8 of +0x1E4), else WalkingPct (bIsWalking, bit 2), else none.
//     The division is x87: the two floats are multiplied exactly (double), divided, rounded to float once.
//   - the new direction comes from CalcDirection (slot 103) and is also stored in the owner's AHuxleyCharacter
//     LastRunDir. QUIRK/HEADER: the exe writes that byte at AHuxleyCharacter +0x98D (2445); the generated header places
//     LastRunDir at +0x981. SkelComponent is dereferenced without a null test here.
//   - the first direction after FBDir_None switches with blend time 0, later changes with the script event
//     GetBlendTime (generated eventGetBlendTime, not the native virtual). LastDirection is stored either way.
//   Super (0x10D62610 = UAnimNodeBlendList::TickAnim) runs unless bStopTick.
void UHuxleyAnimBlendByDirection::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (TotalWeight <= 0.f)
	{
		LastDirection = FBDir_None;
	}
	else
	{
		if (bAdjustRateByVelocity)
		{
			if (SkelComponent)
			{
				AActor* OwnerActor = SkelComponent->GetOwner();
				if (OwnerActor)
				{
					if (OwnerActor->IsA(APawn::StaticClass()))		// 0x109069F0 on APawn::StaticClass 0x10958680
					{
						APawn* OwnerPawn = (APawn*)OwnerActor;
						FLOAT Speed = OwnerPawn->Velocity.Size();		// 0x109F24C0
						FLOAT RateScale;
						if (OwnerPawn->bIsCrouched)
						{
							RateScale = (FLOAT)((DOUBLE)Speed / ((DOUBLE)OwnerPawn->CrouchedPct * (DOUBLE)OwnerPawn->GroundSpeed));
						}
						else if (OwnerPawn->bIsWalking)
						{
							RateScale = (FLOAT)((DOUBLE)Speed / ((DOUBLE)OwnerPawn->WalkingPct * (DOUBLE)OwnerPawn->GroundSpeed));
						}
						else
						{
							RateScale = (FLOAT)((DOUBLE)Speed / (DOUBLE)OwnerPawn->GroundSpeed);
						}
						FLOAT ChildRate = Clamp<FLOAT>(RateScale, 0.f, 100.f);		// 0x10957360

						for (INT ChildIndex = 0; ChildIndex < Children.Num(); ChildIndex++)
						{
							UHuxleyAnimNodeSequence* Sequence = Cast<UHuxleyAnimNodeSequence>(Children(ChildIndex).Anim);		// 0x111E5650
							if (Sequence)
							{
								Sequence->Rate = ChildRate;
							}
						}
					}
				}
			}
		}

		INT NewDirection = CalcDirection();		// slot 103 (+412)
		AHuxleyCharacter* Character = Cast<AHuxleyCharacter>(SkelComponent->GetOwner());		// 0x11199FE0
		if (Character)
		{
			// HEADER: LastRunDir is at +0x981 in HuxleyGameClasses.h, the exe uses +0x98D.
			// 64BIT: raw 32-bit retail offset; use the member once the header layout is corrected.
			*((BYTE*)Character + 0x98D) = (BYTE)NewDirection;
		}

		if (NewDirection != LastDirection)
		{
			if (LastDirection == FBDir_None)
			{
				SetActiveChild(NewDirection, 0.f);		// slot 97 (+388)
			}
			else
			{
				FLOAT NewBlendTime = eventGetBlendTime(NewDirection, FALSE);
				SetActiveChild(NewDirection, NewBlendTime);
			}
		}
		LastDirection = (BYTE)NewDirection;
	}

	if (!bStopTick)
	{
		UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByDriving
-----------------------------------------------------------------------------*/

// 0x1126CAB0 [UHuxleyAnimBlendByDriving vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   Child 1 is the "driving pose". When the pawn's DrivenVehicle (APawn +0x368) resolves to an AHuxleyVehicle (directly,
//   or through the AHuxleyWeaponPawn seat pawn's MyVehicle/MySeatIndex) the node, on entering or changing vehicle,
//   sets child 1's animation to the vehicle's DrivingAnim and blends it in (target 1.0, time 0) when that seat is
//   visible and DrivingAnim is not None, else blends it out. Leaving the vehicle stops the pose and blends out.
//   QUIRKS reproduced: (1) on the way out StopAnim only runs when DrivenVehicle is *still* an AHuxleyVehicle (it is
//   normally NULL there, so it practically never runs); (2) the in-branch child is cast to UAnimNodeSequence, the
//   out-branch one to UHuxleyAnimNodeSequence; (3) PlayAnim(TRUE, 1.0, 1.0) passes StartTime 1.0; (4) Children.Data[1]
//   and Seats.Data[SeatIndex] are used without bounds checks. Super is UAnimNodeBlend::TickAnim (0x10D61D10),
//   always called; SetBlendTarget is 0x10D61DF0.
void UHuxleyAnimBlendByDriving::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (SkelComponent && SkelComponent->GetOwner())
	{
		APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();		// AActor vtable +720
		if (Pawn)
		{
			AVehicle* Driven = Pawn->DrivenVehicle;				// APawn +0x368
			AHuxleyVehicle* Vehicle = NULL;
			INT SeatIndex = 0;
			if (Driven)
			{
				if (Cast<AHuxleyWeaponPawn>(Driven))			// 0x1121D3F0
				{
					Vehicle = Cast<AHuxleyWeaponPawn>(Driven)->MyVehicle;		// +0x558
					SeatIndex = Cast<AHuxleyWeaponPawn>(Driven)->MySeatIndex;	// +0x55C
				}
				else
				{
					Vehicle = Cast<AHuxleyVehicle>(Driven);		// 0x1115FF20
					SeatIndex = 0;
				}
			}

			if (Driven && Vehicle)
			{
				if (!bLastPawnDriving || LastVehicle != Pawn->DrivenVehicle)
				{
					UAnimNodeSequence* Sequence = Cast<UAnimNodeSequence>(Children(1).Anim);		// 0x10D64480
					if (Sequence
						&& Vehicle->Seats(SeatIndex).bSeatVisible								// FVehicleSeat 348 bytes, +0xDC bit 0
						&& Vehicle->DrivingAnim != NAME_None)									// AHuxleyVehicle +0x800, 0x1093A030 = FName !=
					{
						Sequence->SetAnim(Vehicle->DrivingAnim);			// vtable +324
						Sequence->PlayAnim(TRUE, 1.f, 1.f);				// vtable +276
						SetBlendTarget(1.f, 0.f);							// 0x10D61DF0
					}
					else
					{
						SetBlendTarget(0.f, 0.f);
					}
				}
				bLastPawnDriving = TRUE;
				LastVehicle = Pawn->DrivenVehicle;
			}
			else
			{
				if (bLastPawnDriving)
				{
					UHuxleyAnimNodeSequence* Sequence = Cast<UHuxleyAnimNodeSequence>(Children(1).Anim);		// 0x111E5650
					AHuxleyVehicle* DrivenHuxleyVehicle = Cast<AHuxleyVehicle>(Pawn->DrivenVehicle);
					if (Sequence && DrivenHuxleyVehicle)
					{
						Sequence->StopAnim();								// vtable +280
					}
				}
				SetBlendTarget(0.f, 0.f);
				bLastPawnDriving = FALSE;
				LastVehicle = NULL;
			}
		}
	}

	UAnimNodeBlend::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D61D10
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendBase  (declared in the generated header: Reset vtable +404 slot 101, PlayChildrenAnim +408 slot 102)
-----------------------------------------------------------------------------*/

#endif // RECOMP_PENDING_DECLS

// 0x1126CCA0 [UHuxleyAnimBlendBase::Reset, vtable +404 (slot 101); shared by BlendByDirection(+Ladder, Dodge), ByEvent,
//   ByFall(+Panthino), ByGroundDodge, ByHitArea, ByHitDir, ByIdle(+InCity), ByLastRunDir, ByPhysics, ByPosture, ByTackle,
//   ByWeaponGrip, ForDeathAni, ForLadder, StopByMoving]  retn 0
//   Forwards to the active child when that child is itself a UHuxleyAnimBlendBase (cast helper 0x1126B8C0); other
//   child types are ignored. Children.Data[ActiveChildIndex] is read without a bounds check.
void UHuxleyAnimBlendBase::Reset()
{
	UHuxleyAnimBlendBase* ActiveChild = Cast<UHuxleyAnimBlendBase>(Children(ActiveChildIndex).Anim);		// 0x1126B8C0
	if (ActiveChild)
	{
		ActiveChild->Reset();		// vtable +404
	}
}

// 0x1126CCD0 [UHuxleyAnimBlendBase::PlayChildrenAnim, vtable +408 (slot 102); same sharing as Reset]  retn 4
//   PLAY_None (0) does nothing. Otherwise the active child is asked to do the same when it is a UHuxleyAnimBlendBase;
//   when it is a plain sequence node (0x10D64480) that is not playing it is started at rate 1.0, looping as it was
//   set, from time 0 (PLAY_Restart) or from its CurrentTime (PLAY_Continue = 2), and remembered as ActiveAnimSeq.
//   ActiveAnimSeq is only set in that sequence branch (even when the node was already playing).
void UHuxleyAnimBlendBase::PlayChildrenAnim(BYTE PlayType)
{
	if (PlayType)
	{
		UHuxleyAnimBlendBase* ActiveChild = Cast<UHuxleyAnimBlendBase>(Children(ActiveChildIndex).Anim);	// 0x1126B8C0
		if (ActiveChild)
		{
			ActiveChild->PlayChildrenAnim(PlayType);		// vtable +408
		}
		else
		{
			UAnimNodeSequence* Sequence = Cast<UAnimNodeSequence>(Children(ActiveChildIndex).Anim);		// 0x10D64480
			if (Sequence)
			{
				FLOAT StartTime = 0.f;
				if (PlayType == PLAY_Continue)
				{
					StartTime = Sequence->CurrentTime;		// UAnimNodeSequence +0xCC
				}
				if (!Sequence->bPlaying)
				{
					Sequence->PlayAnim(Sequence->bLooping, 1.f, StartTime);		// vtable +276
				}
				ActiveAnimSeq = Sequence;		// +0xE4
			}
		}
	}
}

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByGroundDodge
-----------------------------------------------------------------------------*/

// 0x1126CD90 [UHuxleyAnimBlendByGroundDodge vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   For HuxleyCharacter pawns (class check 0x109069F0 against AHuxleyCharacter::StaticClass 0x1114A940): while
//   bGroundDodging (AHuxleyCharacter +0x688 bit 12) child 1 is active, otherwise child 0, through SetActiveChildEx
//   (+396, slot 99) with PlayType PLAY_None and no context re-creation. When switching to child 1 from another child,
//   child 1 (if it is a UHuxleyAnimBlendBase, cast 0x1126B8C0) first gets its script event Reset (generated eventReset,
//   0x1125B400). Children.Data[1] is read unchecked. Super = UAnimNodeBlendList::TickAnim (0x10D62610) unless bStopTick.
void UHuxleyAnimBlendByGroundDodge::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (SkelComponent)
	{
		AActor* OwnerActor = SkelComponent->GetOwner();
		if (OwnerActor)
		{
			APawn* Pawn = OwnerActor->GetAPawn();		// AActor vtable +720
			if (Pawn)
			{
				if (Pawn->IsA(AHuxleyCharacter::StaticClass()))
				{
					if (((AHuxleyCharacter*)Pawn)->bGroundDodging)
					{
						if (ActiveChildIndex != 1)
						{
							UHuxleyAnimBlendBase* Child = Cast<UHuxleyAnimBlendBase>(Children(1).Anim);		// 0x1126B8C0
							if (Child)
							{
								Child->eventReset();		// 0x1125B400
							}
						}
						SetActiveChildEx(1, PLAY_None, FALSE);		// vtable +396
					}
					else
					{
						SetActiveChildEx(0, PLAY_None, FALSE);
					}
				}
			}
		}
	}

	if (!bStopTick)
	{
		UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnim_TurnInPlace_Rotator
-----------------------------------------------------------------------------*/

// 0x1126CE50 [UHuxleyAnim_TurnInPlace_Rotator vtable +284, slot 71 = UAnimNode::InitAnim]  retn 8
//   Super (0x10D66FA0 = UAnimNodeBlendBase::InitAnim), then finds the first UHuxleyAnim_TurnInPlace node of the tree
//   (UAnimNode::GetNodesByClass 0x10D66C70 on this node, Cast through the HuxleyGame class 0x11268580) and keeps it in
//   TurnInPlaceNode (+0xCC). The search runs over the whole array only while no node has been accepted.
void UHuxleyAnim_TurnInPlace_Rotator::InitAnim(USkeletalMeshComponent* meshComp, UAnimNodeBlendBase* Parent)
{
	Super::InitAnim(meshComp, Parent);		// 0x10D66FA0
	TurnInPlaceNode = NULL;

	TArray<UAnimNode*> TurnInPlaceNodes;
	GetNodesByClass(TurnInPlaceNodes, UHuxleyAnim_TurnInPlace::StaticClass());		// 0x10D66C70
	for (INT NodeIndex = 0; NodeIndex < TurnInPlaceNodes.Num(); NodeIndex++)
	{
		UAnimNode* Node = TurnInPlaceNodes(NodeIndex);
		UHuxleyAnim_TurnInPlace* TurnInPlace = NULL;
		if (Node)
		{
			TurnInPlace = Cast<UHuxleyAnim_TurnInPlace>(Node);		// inlined IsA walk against global 0x123F14F8
		}
		TurnInPlaceNode = TurnInPlace;
		if (TurnInPlaceNode)
		{
			break;
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByFall  (BlendByFallForPanthino inherits the slot)
-----------------------------------------------------------------------------*/

// 0x1126D350 [UHuxleyAnimBlendByFall vtable +384, slot 96 = UAnimNodeBlendBase::RenameChildConnectors (editor hook that
//   renames the child pins); shared by FallForPanthino]  retn 0
//   Copies every child's name from the node's archetype (ObjectArchetype +0x40 cast to UHuxleyAnimBlendByFall by
//   0x1126CF70). The exe neither checks the archetype for NULL nor that it has as many children (QUIRK: a NULL or
//   shorter archetype crashes / reads past its Children).
void UHuxleyAnimBlendByFall::RenameChildConnectors()
{
	UHuxleyAnimBlendByFall* Archetype = GetArchetype<UHuxleyAnimBlendByFall>();		// 0x1126CF70
	for (INT ChildIndex = 0; ChildIndex < Children.Num(); ChildIndex++)
	{
		Children(ChildIndex).Name = Archetype->Children(ChildIndex).Name;
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByDodge
-----------------------------------------------------------------------------*/

// 0x1126D3A0 [UHuxleyAnimBlendByDodge vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8  (Hex-Rays shows __userpurge
//   with spurious edi/esi arguments; the disassembly is plain thiscall)
//   Dodge in the air. While the node has weight (> 0.0001, double constant 0x11CC89B0) and the owning pawn is falling
//   (Physics == 2) and no dodge animation is chosen yet (CurrentDodge == 0): when the horizontal speed squared exceeds
//   the square of 1.25 * GroundSpeed ((G + 1.5 G) * 0.5, rounded to float first) the direction is taken from
//   CalcDirection (slot 103), the four children of child 1 (a UHuxleyAnimBlendByFall, cast 0x1126CFD0) get their
//   animation names DodgeAnims[Direction * 4 + i] (SetAnim, vtable +324), CurrentDodge = Direction + 1 and child 1
//   becomes active with its script GetBlendTime. Without weight (<= 0.0001) a chosen dodge is cleared: child 0
//   becomes active (blend time from the script event GetBlendTime(0)) and CurrentDodge = 0.
//   QUIRK: the tail that would reset to child 0 while the node still has weight is unreachable (both of its guards
//   repeat "TotalWeight > 0.0001"); it is kept below as in the exe. The Super call (0x10D62610 =
//   UAnimNodeBlendList::TickAnim) is unconditional here (no bStopTick test). Velocity squared is (Y*Y + X*X) in x87
//   extended precision rounded to float once; the comparison is against the exact double square of the float threshold.
void UHuxleyAnimBlendByDodge::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (TotalWeight > 0.0001)
	{
		if (SkelComponent == NULL || SkelComponent->GetOwner() == NULL)
		{
			UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
			return;
		}

		APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();		// AActor vtable +720
		if (Pawn && Pawn->Physics == 2)								// PHYS_Falling
		{
			if (TotalWeight > 0.f && CurrentDodge == 0)
			{
				FLOAT Threshold = (FLOAT)(((DOUBLE)Pawn->GroundSpeed + 1.5 * (DOUBLE)Pawn->GroundSpeed) * 0.5);
				FLOAT SpeedSquared = (FLOAT)((DOUBLE)Pawn->Velocity.Y * (DOUBLE)Pawn->Velocity.Y
					+ (DOUBLE)Pawn->Velocity.X * (DOUBLE)Pawn->Velocity.X);
				if ((DOUBLE)SpeedSquared > (DOUBLE)Threshold * (DOUBLE)Threshold)
				{
					INT Direction = CalcDirection();		// slot 103 (+412)
					UHuxleyAnimBlendByFall* FallNode = Cast<UHuxleyAnimBlendByFall>(Children(1).Anim);		// 0x1126CFD0
					if (FallNode)
					{
						// DodgeAnims is FName[16]: four names per direction (index unchecked, Direction is 0..3)
						const FName* DirectionAnims = &DodgeAnims[Direction * 4];
						for (INT ChildIndex = 0; ChildIndex < 4; ChildIndex++)
						{
							FallNode->Children(ChildIndex).Anim->SetAnim(DirectionAnims[ChildIndex]);		// vtable +324, no null test
						}
					}
					CurrentDodge = (BYTE)(Direction + 1);
					FLOAT NewBlendTime = eventGetBlendTime(1, FALSE);		// 0x1125B430
					SetActiveChild(1, NewBlendTime);							// slot 97 (+388)
				}
				UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);
				return;
			}
			if (TotalWeight > 0.0001 || CurrentDodge == 0)
			{
				UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);
				return;
			}
		}
		else if (TotalWeight > 0.0001)
		{
			UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);
			return;
		}

		// Unreachable in the exe (see above).
		FLOAT ResetBlendTime = eventGetBlendTime(0, FALSE);
		SetActiveChild(0, ResetBlendTime);
		CurrentDodge = 0;
		UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);
		return;
	}

	if (CurrentDodge)
	{
		FLOAT ClearBlendTime = eventGetBlendTime(0, FALSE);		// FindFunctionChecked + ProcessEvent inlined here
		SetActiveChild(0, ClearBlendTime);
		CurrentDodge = 0;
	}
	UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByTransition
-----------------------------------------------------------------------------*/

// 0x1126D810 [UHuxleyAnimBlendByTransition::PlayOutro, name is a guess; not virtual, called by CanBlendOutFrom]  retn 0
//   Clears bPlayingIntro, bPlayingOutro and bPlayedOutro (mask ~0xE of the byte at +0xF8). With child 2 (the outro
//   child) present: every UAnimNodeSequence under it (GetAnimSeqNodes 0x10D66D70, name filter NAME_None) is played once
//   at its own rate from time 0, bPlayingOutro is set, and the node two levels above the sequence, if it is a
//   UHuxleyAnimPubliusCeilingFall, gets ToggleCeiling (vtable +392). When something played, child 2 is activated with
//   blend time (1 - child 2's Weight) * ChildBlendInTime[2] (x87: double math, one rounding to float) and TRUE is
//   returned. QUIRK: ParentNodes.Data[0] of the sequence and of its parent are dereferenced unchecked (the IsA walk
//   reads the grandparent's Class without a NULL test).
UBOOL UHuxleyAnimBlendByTransition::PlayOutro()
{
	bPlayingIntro = FALSE;
	bPlayingOutro = FALSE;
	bPlayedOutro = FALSE;

	if (Children(2).Anim)
	{
		TArray<UAnimNodeSequence*> Sequences;
		Children(2).Anim->GetAnimSeqNodes(Sequences);		// 0x10D66D70, second argument FName() = NAME_None
		for (INT SequenceIndex = 0; SequenceIndex < Sequences.Num(); SequenceIndex++)
		{
			Sequences(SequenceIndex)->PlayAnim(FALSE, Sequences(SequenceIndex)->Rate, 0.f);		// vtable +276
			bPlayingOutro = TRUE;

			UAnimNodeBlendBase* GrandParent = Sequences(SequenceIndex)->ParentNodes(0)->ParentNodes(0);
			UHuxleyAnimPubliusCeilingFall* CeilingFall = NULL;
			if (GrandParent->IsA(UHuxleyAnimPubliusCeilingFall::StaticClass()))		// inlined cast, global 0x123F1528
			{
				CeilingFall = (UHuxleyAnimPubliusCeilingFall*)GrandParent;
			}
			if (CeilingFall)
			{
				CeilingFall->ToggleCeiling();		// vtable +392
			}
		}

		if (bPlayingOutro)
		{
			SetActiveChild(2, (FLOAT)((1.0 - (DOUBLE)Children(2).Weight) * (DOUBLE)ChildBlendInTime(2)));		// slot 97 (+388)
			return TRUE;
		}
	}
	return FALSE;
}

// 0x1126D9C0 [UHuxleyAnimBlendByTransition vtable +300, slot 75 = UAnimNode::CanBlendOutFrom]  retn 0
//   TRUE once the outro has played; FALSE while the intro plays. Not yet in the outro: TRUE when there is no child 2,
//   otherwise the outro is started and the node may be blended out only if that did not start anything. In the
//   outro: TRUE when the first sequence under child 2 has less than 0.15 s left (SequenceLength - CurrentTime, float
//   constant 0x11D6D820), FALSE otherwise (also without child 2 or without any sequence).
UBOOL UHuxleyAnimBlendByTransition::CanBlendOutFrom()
{
	if (bPlayedOutro)
	{
		return TRUE;
	}
	if (bPlayingIntro)
	{
		return FALSE;
	}
	if (!bPlayingOutro)
	{
		if (Children(2).Anim == NULL)
		{
			return TRUE;
		}
		return PlayOutro() == FALSE;
	}

	if (Children(2).Anim)
	{
		TArray<UAnimNodeSequence*> Sequences;
		Children(2).Anim->GetAnimSeqNodes(Sequences);		// 0x10D66D70
		if (Sequences.Num() > 0)
		{
			UAnimNodeSequence* Sequence = Sequences(0);
			if (Sequence && Sequence->AnimSeq)		// +0xD4
			{
				FLOAT TimeLeft = Sequence->AnimSeq->SequenceLength - Sequence->CurrentTime;		// +0x58 - +0xCC
				if (TimeLeft < 0.15f)
				{
					return TRUE;
				}
			}
		}
	}
	return FALSE;
}

#endif // RECOMP_PENDING_DECLS
