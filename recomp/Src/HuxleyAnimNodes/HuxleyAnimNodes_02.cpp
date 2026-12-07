// HuxleyAnimNodes_02.cpp - uhuxleyanimnodes.cpp reconstruction, slice 02 (functions idx 124-171 of
// uhuxleyanimnodes.tags.tsv, 0x1125DBB0 - 0x11260320, uhuxleyanimnodes.c lines 1857-3606).
// See HuxleyAnimNodes_02.NOTES.md for the 48-function table.
//
// 48 functions: 16 are generated (IMPLEMENT_CLASS pieces, trivial returns) and only listed in the NOTES; 32 are real
// source and are below. The unnamed virtuals are declared in HuxleyAnimNodes_02.decls, so the definitions sit inside
// RECOMP_PENDING_DECLS (UHuxleyAnimNodeSequenceEx::PlayAnim is already declared by the generated header).
//
// UAnimNode virtual slots seen here (numbers proven by the exe's own calls, names from the reference declaration order;
// same table as slice 01): 74 TickAnim, 75 CanBlendOutFrom, 76 CanBlendTo, 78 GetBoneAtoms, 89 HandleSliderMove,
// 93 OnChildAnimEnd, 95 OnRemoveChild, 97 SetActiveChild (BlendList) / OnAnimEnd (AnimNodeSequence), 99 GetAim /
// SetActiveChildEx, 100 PostAimProcessing. USkelControlBase slot 69 = TickSkelControl. AActor slot 121 = setPhysics,
// slot 180 = GetAPawn. The exe is built with /fp:fast (rsqrtss normalisation, x87 mixed precision); the float
// expression order below follows the decompile, last-bit differences from the original are possible.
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
// (AActor vtable +720, slot 180). Several exe functions skip the null checks; those spots say so. UActorComponent::Owner
// is protected in the reference header, so the code reads it through GetOwner().

// 0x11262080/0x1125E630 use UAnimNodeSequence::bLooping(bit 2)/bCauseActorAnimEnd(4)/bCauseActorAnimPlay(8) by mask.

// Generated here (not written, see NOTES): InitializePrivateStaticClass 0x1125DBB0 (FootPlacement), 0x1125DD60
// (AnimNodeSkelCtrl), 0x1125DFE0 (BlendByWeaponEquip); HasUniqueStaticConfigName / HasParentClassChanged pieces
// 0x1125DCC0/0x1125DCD0 0x1125DE70/0x1125DE80 0x1125DF50 0x1125E0F0/0x1125E100 0x1125E280 0x1125E290 0x1125E5B0
// 0x1125E5C0 0x1125E620 0x11260320.

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_FootPlacement
-----------------------------------------------------------------------------*/

// 0x1125DD10 [UHuxleySkelControl_FootPlacement vtable +276, slot 69 = USkelControlBase::TickSkelControl]  retn 8
//   The foot control only does its "up adjustment only" mode while the pawn is NOT crouched (bit 2 of the control's
//   flags dword = bOnlyEnableForUpAdjustment := !pawn.bIsCrouched, bit 3 of APawn +0x1E4). SkelComp and Owner are not
//   null-checked for the first dereference; the pawn returned by GetAPawn is not null-checked either. Super 0x10B51360.
void UHuxleySkelControl_FootPlacement::TickSkelControl(FLOAT DeltaSeconds, USkeletalMeshComponent* SkelComp)
{
	AActor* OwnerActor = SkelComp->GetOwner();
	if (OwnerActor)
	{
		bOnlyEnableForUpAdjustment = !OwnerActor->GetAPawn()->bIsCrouched;
	}
	USkelControlBase::TickSkelControl(DeltaSeconds, SkelComp);		// 0x10B51360
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimNodeSkelCtrl
-----------------------------------------------------------------------------*/

// 0x1125DEC0 [UHuxleyAnimNodeSkelCtrl vtable +296, slot 74 = TickAnim]  retn 8
//   After the blend-base tick (0x10D61B20) every skeletal control in CtrlSkelBase gets ControlStrength = TotalWeight and
//   every one in CtrlSkelBaseNeg gets 1 - TotalWeight (ControlStrength = USkelControlBase +0x50).
void UHuxleyAnimNodeSkelCtrl::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	UAnimNodeBlendBase::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D61B20
	for (INT i = 0; i < CtrlSkelBase.Num(); i++)
	{
		if (CtrlSkelBase(i))
		{
			CtrlSkelBase(i)->ControlStrength = TotalWeight;
		}
	}
	for (INT i = 0; i < CtrlSkelBaseNeg.Num(); i++)
	{
		if (CtrlSkelBaseNeg(i))
		{
			CtrlSkelBaseNeg(i)->ControlStrength = 1.0f - TotalWeight;
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByWeaponGrip
-----------------------------------------------------------------------------*/

// 0x1125DF60 [UHuxleyAnimBlendByWeaponGrip vtable +296, slot 74 = TickAnim]  retn 8
//   While visible (TotalWeight > 0) and the owner is an AHuxleyCharacter: child = the character's WeaponGripType
//   (+0x9DC) through SetActiveChildEx (+396, slot 99) with PlayType 1 and ReCreateContext FALSE. The tail is
//   UHuxleyAnimBlendBase::TickAnim (0x1125ADC0) inlined: UAnimNodeBlendList::TickAnim (0x10D62610) unless bStopTick.
void UHuxleyAnimBlendByWeaponGrip::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (TotalWeight > 0.f)
	{
		if (SkelComponent && SkelComponent->GetOwner())
		{
			APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();
			if (Pawn && Pawn->IsA(AHuxleyCharacter::StaticClass()))
			{
				SetActiveChildEx(((AHuxleyCharacter*)Pawn)->WeaponGripType, 1, FALSE);
			}
		}
	}
	Super::TickAnim(DeltaSeconds, TotalWeight);		// UHuxleyAnimBlendBase::TickAnim, inlined
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByWeaponEquip / ByDamage / BySquadMsg  (the three TickAnims are the same code)
-----------------------------------------------------------------------------*/

// 0x1125E140 [UHuxleyAnimBlendByWeaponEquip vtable +296, slot 74 = TickAnim]  retn 8
//   Linear blend of the children's weights towards TargetWeight over BlendTimeToGo, then UAnimNodeBlendBase::TickAnim
//   (0x10D61B20; UAnimNodeBlendMultiBone has no TickAnim of its own). FAnimBlendChild stride 64, Weight at +12.
void UHuxleyAnimBlendByWeaponEquip::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	check(Children.Num() == TargetWeight.Num());		// UHuxleyAnimNodes.cpp line 2165
	if (BlendTimeToGo > 0.f)
	{
		if (DeltaSeconds < BlendTimeToGo)
		{
			for (INT i = 0; i < Children.Num(); i++)
			{
				FLOAT Step = TargetWeight(i) - Children(i).Weight;
				Children(i).Weight = Step / BlendTimeToGo * DeltaSeconds + Children(i).Weight;
			}
			BlendTimeToGo -= DeltaSeconds;
		}
		else
		{
			BlendTimeToGo = 0.f;
			for (INT i = 0; i < Children.Num(); i++)
			{
				Children(i).Weight = TargetWeight(i);
			}
		}
	}
	UAnimNodeBlendBase::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D61B20
}

// 0x1125E2A0 [UHuxleyAnimBlendByDamage vtable +296, slot 74 = TickAnim]  retn 8   identical to the WeaponEquip one
void UHuxleyAnimBlendByDamage::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	check(Children.Num() == TargetWeight.Num());		// UHuxleyAnimNodes.cpp line 2301
	if (BlendTimeToGo > 0.f)
	{
		if (DeltaSeconds < BlendTimeToGo)
		{
			for (INT i = 0; i < Children.Num(); i++)
			{
				FLOAT Step = TargetWeight(i) - Children(i).Weight;
				Children(i).Weight = Step / BlendTimeToGo * DeltaSeconds + Children(i).Weight;
			}
			BlendTimeToGo -= DeltaSeconds;
		}
		else
		{
			BlendTimeToGo = 0.f;
			for (INT i = 0; i < Children.Num(); i++)
			{
				Children(i).Weight = TargetWeight(i);
			}
		}
	}
	UAnimNodeBlendBase::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D61B20
}

// 0x1125E3E0 [UHuxleyAnimBlendBySquadMsg vtable +296, slot 74 = TickAnim]  retn 8   identical to the WeaponEquip one
void UHuxleyAnimBlendBySquadMsg::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	check(Children.Num() == TargetWeight.Num());		// UHuxleyAnimNodes.cpp line 2352
	if (BlendTimeToGo > 0.f)
	{
		if (DeltaSeconds < BlendTimeToGo)
		{
			for (INT i = 0; i < Children.Num(); i++)
			{
				FLOAT Step = TargetWeight(i) - Children(i).Weight;
				Children(i).Weight = Step / BlendTimeToGo * DeltaSeconds + Children(i).Weight;
			}
			BlendTimeToGo -= DeltaSeconds;
		}
		else
		{
			BlendTimeToGo = 0.f;
			for (INT i = 0; i < Children.Num(); i++)
			{
				Children(i).Weight = TargetWeight(i);
			}
		}
	}
	UAnimNodeBlendBase::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D61B20
}

// 0x1125E520 [UHuxleyAnimBlendBySquadMsg vtable +380, slot 95 = UAnimNodeBlendBase::OnRemoveChild]  retn 4
//   Super (0x10D5FAF0: calls RenameChildConnectors, vtable +384), then drops one TargetWeight entry. EXE QUIRK: the
//   index passed is TargetWeight.Num() (asm: push 1; push [this+0xF0]; lea ecx,[this+0xEC]), i.e. one past the end, so
//   the Remove (0x10901DB0) trips its own check(Index+Count<=ArrayNum). Only an editor path (children are removed
//   in the AnimTreeEditor); reproduced as is.
void UHuxleyAnimBlendBySquadMsg::OnRemoveChild(INT ChildNum)
{
	Super::OnRemoveChild(ChildNum);		// 0x10D5FAF0
	TargetWeight.Remove(TargetWeight.Num(), 1);		// 0x10901DB0 (ChildNum is not used)
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByGroundDodge / UHuxleyAnimBlendByHitArea
-----------------------------------------------------------------------------*/

// 0x1125E550 [UHuxleyAnimBlendByGroundDodge vtable +312, slot 78 = UAnimNode::GetBoneAtoms]  retn 0x10
//   Super (0x10D73430). While child 0 is the active one and child 1 has any weight, the root bone's translation X and Z
//   (FBoneAtom +16 / +24; Y stays) are zeroed, which cancels the dodge animation's root motion on the ground plane.
//   (Children.Data is read without the bounds check, the second child must exist.)
void UHuxleyAnimBlendByGroundDodge::GetBoneAtoms(TArray<FBoneAtom>& Atoms, const TArray<BYTE>& DesiredBones, FBoneAtom& RootMotionDelta, INT& bHasRootMotion)
{
	Super::GetBoneAtoms(Atoms, DesiredBones, RootMotionDelta, bHasRootMotion);		// 0x10D73430
	if (ActiveChildIndex == 0)
	{
		if (Children(1).Weight > ZERO_ANIMWEIGHT_THRESH)
		{
			Atoms(0).Translation.X = 0.f;
			Atoms(0).Translation.Z = 0.f;
		}
	}
}

// 0x1125E5D0 [UHuxleyAnimBlendByHitArea vtable +296, slot 74 = TickAnim]  retn 8
//   Leftover of a removed feature: for a pawn owner the exe only calls AHuxleyCharacter::StaticClass (0x1114A940, the
//   lazy class init; the IsA(0x109069F0) around it was optimised away, no body). Then the shared tail (UHuxleyAnimBlendBase
//   ::TickAnim inlined: UAnimNodeBlendList::TickAnim 0x10D62610 unless bStopTick).
void UHuxleyAnimBlendByHitArea::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (SkelComponent && SkelComponent->GetOwner())
	{
		APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();
		if (Pawn)
		{
			Pawn->IsA(AHuxleyCharacter::StaticClass());		// result unused in the exe
		}
	}
	Super::TickAnim(DeltaSeconds, TotalWeight);		// UHuxleyAnimBlendBase::TickAnim, inlined
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimNodeSequenceEx
-----------------------------------------------------------------------------*/

// 0x1125E630 [UHuxleyAnimNodeSequenceEx, non-virtual (name is a guess); only caller is TickAnim 0x11262080]  retn 8
//   MoveDelta = DeltaSeconds * AnimSeq->RateScale * Rate (what this tick advances the animation by), DeltaSeconds as
//   passed to TickAnim. When the advance runs past AnimSeq->SequenceLength (+0x58) and the node loops it replays the
//   UAnimNodeSequence::OnAnimEnd notification (virtual +388, slot 97) with PlayedTime = DeltaSeconds - ExcessTime,
//   when bCauseActorAnimEnd, and fires the script event OnAnimPlay (0x1125B790) when bCauseActorAnimPlay.
void UHuxleyAnimNodeSequenceEx::CheckLoopEvents(FLOAT MoveDelta, FLOAT DeltaSeconds)
{
	if (AnimSeq)
	{
		if (MoveDelta != 0.f && DeltaSeconds != 0.f)
		{
			FLOAT NewTime = CurrentTime + MoveDelta;
			FLOAT SeqLength = AnimSeq->SequenceLength;
			if (NewTime > SeqLength)
			{
				FLOAT Excess = NewTime - SeqLength;
				FLOAT AnimPerSecond = MoveDelta / DeltaSeconds;
				FLOAT ExcessTime = Excess / AnimPerSecond;
				if (bLooping)
				{
					if (bCauseActorAnimEnd)
					{
						OnAnimEnd(DeltaSeconds - ExcessTime, ExcessTime);		// vtable +388, slot 97
					}
					if (bCauseActorAnimPlay)
					{
						eventOnAnimPlay();		// 0x1125B790 generated wrapper
					}
				}
			}
		}
	}
}

#endif

// 0x1125E700 [UHuxleyAnimNodeSequenceEx vtable +276, slot 69 = UAnimNode::PlayAnim]  retn 0xC
//   Super (0x10E5E4C0 = UAnimNodeSequence::PlayAnim), then raises the script event OnAnimPlay (FindFunctionChecked
//   HUXLEYGAME_OnAnimPlay + ProcessEvent, inline here).
void UHuxleyAnimNodeSequenceEx::PlayAnim(UBOOL bLoop, FLOAT InRate, FLOAT StartTime)
{
	Super::PlayAnim(bLoop, InRate, StartTime);		// 0x10E5E4C0
	eventOnAnimPlay();
}

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleyAnim_BlendAnimsByDirection (UHuxleyAnim_BlendAnimsByDirection_SixWay inherits TickAnim)
-----------------------------------------------------------------------------*/

// 0x1125E750 [UHuxleyAnim_BlendAnimsByDirection vtable +296, slot 74 = TickAnim; shared by SixWay]  retn 8
//   Works out the angle between the owner's facing and its horizontal motion (whichever of Velocity and the mesh's
//   RootMotionVelocity, XY only, is longer), signed by the side of the right vector, into DirAngle (-PI..PI), feeds it to
//   the weight calculation (virtual +396, slot 99, new) and then ticks UAnimNodeSequence (0x10E600B0).
//   SkelComponent is dereferenced for the owner without a check (the later "SkelComponent ?" is the compiler's null
//   test for &SkelComponent->RootMotionVelocity, +0x3B0). When the owner is NULL or the motion is ~0 the previous
//   DirAngle stays and is fed again. Safe-normalises are inline (== 1.0 shortcut, SMALL_NUMBER 1e-8, rsqrt).
void UHuxleyAnim_BlendAnimsByDirection::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (TotalWeight <= ZERO_ANIMWEIGHT_THRESH)
	{
		Super::TickAnim(DeltaSeconds, TotalWeight);		// 0x10E600B0
		return;
	}
	AActor* OwnerActor = SkelComponent->GetOwner();
	if (OwnerActor)
	{
		FVector Vel = OwnerActor->Velocity;					// +0x104
		FVector RootVel = SkelComponent ? SkelComponent->RootMotionVelocity : FVector(0.f, 0.f, 0.f);
		FLOAT VelSize2D = appSqrt(Vel.Y * Vel.Y + Vel.X * Vel.X);
		FLOAT RootSize2D = appSqrt(RootVel.Y * RootVel.Y + RootVel.X * RootVel.X);
		const FVector& Chosen = (VelSize2D < RootSize2D) ? RootVel : Vel;
		FVector Move2D(Chosen.X, Chosen.Y, 0.f);
		if (!Move2D.IsNearlyZero(KINDA_SMALL_NUMBER))		// 0x10A39090
		{
			FVector MoveDir = Move2D.SafeNormal();
			FVector Forward = OwnerActor->Rotation.Vector().SafeNormal();		// Rotation = AActor +0xF8, Vector 0x10A1D7C0
			FVector Right = (Forward ^ FVector(0.f, 0.f, 1.f)).SafeNormal();
			DirAngle = (FLOAT)acos(Clamp<FLOAT>(Forward | MoveDir, -1.f, 1.f));		// Clamp 0x10957360
			if ((Right | MoveDir) < 0.f)
			{
				DirAngle = DirAngle * -1.f;
			}
		}
	}
	UpdateBlendWeights(DeltaSeconds, DirAngle);		// vtable +396, slot 99 (name is a guess)
	Super::TickAnim(DeltaSeconds, TotalWeight);		// 0x10E600B0
}

// 0x1125EC80 [UHuxleyAnim_BlendAnimsByDirection vtable +396, slot 99, new (name is a guess)]  retn 8
//   Four animations (Anims 0..3, FAnimBlendInfo stride 28, Weight at +24) laid out around the circle: 0 forward, 1 (always
//   0 up to the back arc), 2 / 3 the two sides (positive angle = 2), 1 = the "turn around" blend. The raw target weights
//   are then either taken as they are (first call, bInterpolateWeights is set) or eased with FInterpTo (0x10A1D0C0) at
//   BlendSpeed; the biggest weight is corrected so that the four sum to exactly 1, and each must stay >= 0.
//   Angle thresholds are double constants: 1.6208 (= PI/2 + 0.05), 2.3062 (= PI*0.7340...), PI/2.
void UHuxleyAnim_BlendAnimsByDirection::UpdateBlendWeights(FLOAT DeltaSeconds, FLOAT Angle)
{
	FLOAT AbsAngle = (FLOAT)fabs(Angle);
	FLOAT Weight0;		// forward
	FLOAT Weight1;		// back
	FLOAT Weight2;		// side, positive angle
	FLOAT Weight3;		// side, negative angle
	if (AbsAngle < 1.620796327539955)
	{
		Weight1 = 0.f;
		Weight0 = (FLOAT)(1.0 - AbsAngle / 1.570796326794897);
		if (Weight0 >= 0.f)
		{
			if (Weight0 > 1.f)
			{
				Weight0 = 1.f;
			}
		}
		else
		{
			Weight0 = 0.f;
		}
		FLOAT Rest = (FLOAT)(1.0 - Weight0);
		if (Angle > 0.f)
		{
			Weight2 = Rest;
			Weight3 = 0.f;
		}
		else
		{
			Weight3 = Rest;
			Weight2 = 0.f;
		}
	}
	else
	{
		UBOOL bBackArc = AbsAngle > 2.306194489447287;
		Weight0 = 0.f;
		DOUBLE Turn = AbsAngle / 1.570796326794897;
		Weight1 = bBackArc ? (FLOAT)(Turn - 1.0) : (FLOAT)(2.0 - Turn);
		if (Weight1 >= 0.f)
		{
			if (Weight1 > 1.f)
			{
				Weight1 = 1.f;
			}
		}
		else
		{
			Weight1 = 0.f;
		}
		FLOAT Rest = (FLOAT)(1.0 - Weight1);
		if (Angle <= 0.f)
		{
			if (bBackArc)
			{
				Weight2 = Rest;
				Weight3 = 0.f;
			}
			else
			{
				Weight3 = Rest;
				Weight2 = 0.f;
			}
		}
		else if (!bBackArc)
		{
			Weight2 = Rest;
			Weight3 = 0.f;
		}
		else
		{
			Weight3 = Rest;
			Weight2 = 0.f;
		}
	}

	if (bInterpolateWeights)
	{
		Anims(0).Weight = FInterpTo(Anims(0).Weight, Weight0, DeltaSeconds, BlendSpeed);		// 0x10A1D0C0
		Anims(1).Weight = FInterpTo(Anims(1).Weight, Weight1, DeltaSeconds, BlendSpeed);
		Anims(2).Weight = FInterpTo(Anims(2).Weight, Weight2, DeltaSeconds, BlendSpeed);
		Anims(3).Weight = FInterpTo(Anims(3).Weight, Weight3, DeltaSeconds, BlendSpeed);
		INT MaxIndex = 0;
		FLOAT MaxWeight = 0.f;
		FLOAT WeightSum = 0.f;
		for (INT i = 0; i < Anims.Num(); i++)
		{
			FLOAT W = Anims(i).Weight;
			WeightSum = W + WeightSum;
			if (W > MaxWeight)
			{
				MaxWeight = Anims(i).Weight;
				MaxIndex = i;
			}
		}
		Anims(MaxIndex).Weight = 1.0f - (WeightSum - Anims(MaxIndex).Weight);
		check(Anims(0).Weight >= 0.f);		// UHuxleyAnimNodes.cpp line 2804
		check(Anims(1).Weight >= 0.f);		// line 2805
		check(Anims(2).Weight >= 0.f);		// line 2806
		check(Anims(3).Weight >= 0.f);		// line 2807
	}
	else
	{
		bInterpolateWeights = TRUE;
		Anims(0).Weight = Weight0;
		Anims(1).Weight = Weight1;
		Anims(2).Weight = Weight2;
		Anims(3).Weight = Weight3;
	}
}

// 0x1125F0B0 [UHuxleyAnim_BlendAnimsByDirection_SixWay vtable +396, slot 99 override]  retn 8
//   Six animations: 0 forward, 1 back, 2/3 the diagonal-forward pair (positive angle = 2), 4/5 the diagonal-back pair
//   (positive angle = 4). Differences from the four-way one: the side weight in the front arc is derived from the
//   UNCLAMPED forward weight (1 - raw, raw can be -0.032 at the arc edge), the back arc uses 2*(Turn - 0.5) clamped, and
//   the back-arc weight goes to the back pair (Anims 4/5) or the forward pair depending on the side. Anims 4/5
//   start at 0 (they stay 0 in the front arc).
void UHuxleyAnim_BlendAnimsByDirection_SixWay::UpdateBlendWeights(FLOAT DeltaSeconds, FLOAT Angle)
{
	FLOAT AbsAngle = (FLOAT)fabs(Angle);
	FLOAT Weight0;
	FLOAT Weight1;
	FLOAT Weight2;
	FLOAT Weight3;
	FLOAT Weight4 = 0.f;
	FLOAT Weight5 = 0.f;
	if (AbsAngle < 1.620796327539955)
	{
		Weight1 = 0.f;
		FLOAT Raw0 = (FLOAT)(1.0 - AbsAngle / 1.570796326794897);
		FLOAT Rest = (FLOAT)(1.0 - Raw0);
		if (Angle <= 0.f)
		{
			Weight3 = Rest;
			Weight2 = 0.f;
		}
		else
		{
			Weight2 = Rest;
			Weight3 = 0.f;
		}
		Weight0 = Raw0;
		if (Raw0 >= 0.f)
		{
			if (Raw0 > 1.f)
			{
				Weight0 = 1.f;
			}
		}
		else
		{
			Weight0 = 0.f;
		}
	}
	else
	{
		UBOOL bBackArc = AbsAngle > 2.306194489447287;
		Weight0 = 0.f;
		DOUBLE Turn = AbsAngle / 1.570796326794897;
		FLOAT Phase = bBackArc ? (FLOAT)(Turn - 1.0) : (FLOAT)(2.0 - Turn);
		FLOAT Scaled = (FLOAT)(2.0 * (FLOAT)(Phase - 0.5));
		if (Scaled < 0.f)
		{
			Scaled = 0.f;
		}
		else if (Scaled > 1.f)
		{
			Scaled = 1.f;
		}
		FLOAT Rest = (FLOAT)(1.0 - Scaled);
		Weight1 = Scaled;
		if (Angle <= 0.f)
		{
			Weight2 = 0.f;
			if (bBackArc)
			{
				Weight5 = Rest;
				Weight3 = 0.f;
			}
			else
			{
				Weight3 = Rest;
				Weight5 = Scaled;
				Weight1 = 0.f;
			}
		}
		else
		{
			Weight3 = 0.f;
			if (bBackArc)
			{
				Weight4 = Rest;
				Weight2 = 0.f;
			}
			else
			{
				Weight2 = Rest;
				Weight4 = Scaled;
				Weight1 = 0.f;
			}
		}
	}

	if (bInterpolateWeights)
	{
		Anims(0).Weight = FInterpTo(Anims(0).Weight, Weight0, DeltaSeconds, BlendSpeed);		// 0x10A1D0C0
		Anims(1).Weight = FInterpTo(Anims(1).Weight, Weight1, DeltaSeconds, BlendSpeed);
		Anims(2).Weight = FInterpTo(Anims(2).Weight, Weight2, DeltaSeconds, BlendSpeed);
		Anims(3).Weight = FInterpTo(Anims(3).Weight, Weight3, DeltaSeconds, BlendSpeed);
		Anims(4).Weight = FInterpTo(Anims(4).Weight, Weight4, DeltaSeconds, BlendSpeed);
		Anims(5).Weight = FInterpTo(Anims(5).Weight, Weight5, DeltaSeconds, BlendSpeed);
		INT MaxIndex = 0;
		FLOAT MaxWeight = 0.f;
		FLOAT WeightSum = 0.f;
		for (INT i = 0; i < Anims.Num(); i++)
		{
			FLOAT W = Anims(i).Weight;
			WeightSum = W + WeightSum;
			if (W > MaxWeight)
			{
				MaxWeight = Anims(i).Weight;
				MaxIndex = i;
			}
		}
		Anims(MaxIndex).Weight = 1.0f - (WeightSum - Anims(MaxIndex).Weight);
		check(Anims(0).Weight >= 0.f);		// UHuxleyAnimNodes.cpp line 2955
		check(Anims(1).Weight >= 0.f);		// line 2956
		check(Anims(2).Weight >= 0.f);		// line 2957
		check(Anims(3).Weight >= 0.f);		// line 2958
		check(Anims(4).Weight >= 0.f);		// line 2959
		check(Anims(5).Weight >= 0.f);		// line 2960
	}
	else
	{
		bInterpolateWeights = TRUE;
		Anims(0).Weight = Weight0;
		Anims(1).Weight = Weight1;
		Anims(2).Weight = Weight2;
		Anims(3).Weight = Weight3;
		Anims(4).Weight = Weight4;
		Anims(5).Weight = Weight5;
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByFiringHand
-----------------------------------------------------------------------------*/

// 0x1125F680 [UHuxleyAnimBlendByFiringHand vtable +392, slot 98 = HandleAnimEnd (name from HuxleyAnimNodes_01.decls)]  retn 4
//   Called from OnChildAnimEnd (0x1125AF80). Only acts when bIsAnimEnd is set and mesh, owner and pawn exist; the Child
//   argument is not used. Selects the child from the pawn's weapon's FiringArms (AHuxleyWeapon +0x2F2: 0 / 1 / 2, other
//   values keep the child) with SetActiveChild(Child, 0.1f), then clears bIsAnimEnd. bIsAnimEnd is only cleared when the
//   mesh and owner exist (even if there is no pawn); the weapon is not checked for class (it is an AHuxleyWeapon).
void UHuxleyAnimBlendByFiringHand::HandleAnimEnd(UAnimNodeSequence* Child)
{
	if (SkelComponent)
	{
		if (SkelComponent->GetOwner())
		{
			if (bIsAnimEnd)
			{
				APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();
				if (Pawn)
				{
					AHuxleyWeapon* HuxleyWeapon = (AHuxleyWeapon*)Pawn->Weapon;		// APawn +0x38C
					if (HuxleyWeapon)
					{
						switch (HuxleyWeapon->FiringArms)
						{
						case 0:
							SetActiveChild(0, 0.1f);
							break;
						case 1:
							SetActiveChild(1, 0.1f);
							break;
						case 2:
							SetActiveChild(2, 0.1f);
							break;
						}
					}
				}
				bIsAnimEnd = FALSE;
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnim_TurnInPlace / UHuxleyAnim_TurnInPlace_Rotator
-----------------------------------------------------------------------------*/

// 0x1125F710 [UHuxleyAnim_TurnInPlace, non-virtual (name is a guess); callers: TickAnim 0x112644F0 twice]  retn 0
//   First PlayerNodes entry (+0x11C) that exists and has an AnimSeq (UAnimNodeSequence +0xD4), else NULL.
UHuxleyAnim_TurnInPlace_Player* UHuxleyAnim_TurnInPlace::GetFirstValidPlayerNode()
{
	for (INT i = 0; i < PlayerNodes.Num(); i++)
	{
		if (PlayerNodes(i) && PlayerNodes(i)->AnimSeq)
		{
			return PlayerNodes(i);
		}
	}
	return NULL;
}

// 0x1125F750 [UHuxleyAnim_TurnInPlace vtable +312, slot 78 = UAnimNode::GetBoneAtoms]  retn 0x10
//   Cache hit (UAnimNode::GetCachedResults 0x10D6BB60) returns at once. Otherwise UAnimNodeBlendBase::GetBoneAtoms
//   (0x10D73430), then (if there are AimOffset nodes) RelativeOffset = YawOffset * NodeTotalWeight / 16384 is pushed
//   into every OffsetNodes entry's TurnInPlaceOffset (the exe unrolls this loop four times), and the result is saved
//   (SaveCachedResults 0x10D6BC20, with the INT value of bHasRootMotion).
void UHuxleyAnim_TurnInPlace::GetBoneAtoms(TArray<FBoneAtom>& Atoms, const TArray<BYTE>& DesiredBones, FBoneAtom& RootMotionDelta, INT& bHasRootMotion)
{
	if (GetCachedResults(Atoms, RootMotionDelta, bHasRootMotion))		// 0x10D6BB60
	{
		return;
	}
	UAnimNodeBlendBase::GetBoneAtoms(Atoms, DesiredBones, RootMotionDelta, bHasRootMotion);		// 0x10D73430
	if (OffsetNodes.Num() > 0)
	{
		RelativeOffset = (FLOAT)((DOUBLE)YawOffset * NodeTotalWeight * 0.00006103515625);
		for (INT i = 0; i < OffsetNodes.Num(); i++)
		{
			if (OffsetNodes(i))
			{
				OffsetNodes(i)->TurnInPlaceOffset = RelativeOffset;		// UHuxleyAnim_AimOffset +0x17C
			}
		}
	}
	SaveCachedResults(Atoms, RootMotionDelta, bHasRootMotion);		// 0x10D6BC20
}

// 0x1125F870 [UHuxleyAnim_TurnInPlace vtable +356, slot 89 = UAnimNode::HandleSliderMove]  retn 0xC
//   The slider (0..1, 0.5 = no turn) sets YawOffset to +-65536 (one full turn each way) with the value rounded up.
void UHuxleyAnim_TurnInPlace::HandleSliderMove(INT SliderIndex, INT ValueIndex, FLOAT NewSliderValue)
{
	check(0 == SliderIndex && 0 == ValueIndex);		// UHuxleyAnimNodes.cpp line 3410
	check(Children.Num() == 2);						// line 3411
	FLOAT Scaled = (FLOAT)((NewSliderValue - 0.5 + NewSliderValue - 0.5) * 65536.0);
	YawOffset = (INT)(FLOAT)ceil(Scaled);
}

// 0x1125F980 [UHuxleyAnim_TurnInPlace_Rotator vtable +312, slot 78 = UAnimNode::GetBoneAtoms]  retn 0x10
//   Cache hit returns. Otherwise Super (0x10D73430); then, if the TurnInPlace node (TurnInPlaceNode +0xCC) has a
//   YawOffset, the integer yaw Y = ceil(TurnInPlace.NodeTotalWeight / NodeTotalWeight * TurnInPlace.YawOffset) (when
//   non-zero) is applied to the root bone: Atoms(0).Rotation = RotOriginQuat^-1 * Quat(0,-Y,0) * (RotOriginQuat *
//   Atoms(0).Rotation), normalised, where RotOriginQuat is the skeletal mesh's RotOrigin (USkeletalMesh +0x78) as a
//   quaternion. FQuat operator* is 0x109F2C20 (this*Other), FQuat(FMatrix) 0x10A1A730, FRotationMatrix 0x10957170,
//   FRotator::Quaternion 0x10A1D7F0, FQuat::Normalize 0x10A076D0. Result is saved with SaveCachedResults.
void UHuxleyAnim_TurnInPlace_Rotator::GetBoneAtoms(TArray<FBoneAtom>& Atoms, const TArray<BYTE>& DesiredBones, FBoneAtom& RootMotionDelta, INT& bHasRootMotion)
{
	if (GetCachedResults(Atoms, RootMotionDelta, bHasRootMotion))		// 0x10D6BB60
	{
		return;
	}
	Super::GetBoneAtoms(Atoms, DesiredBones, RootMotionDelta, bHasRootMotion);		// 0x10D73430
	if (TurnInPlaceNode)
	{
		if (TurnInPlaceNode->YawOffset != 0)
		{
			FLOAT Ratio = TurnInPlaceNode->NodeTotalWeight / NodeTotalWeight;
			FLOAT Scaled = Ratio * (FLOAT)TurnInPlaceNode->YawOffset;
			INT Yaw = (INT)(FLOAT)ceil(Scaled);
			if (Yaw != 0)
			{
				FMatrix OriginMatrix = FRotationMatrix(SkelComponent->SkeletalMesh->RotOrigin);
				FQuat OriginQuat(OriginMatrix);
				FQuat RootQuat = OriginQuat * Atoms(0).Rotation;
				FQuat YawQuat = FRotator(0, -Yaw, 0).Quaternion();
				FQuat Turned = YawQuat * RootQuat;
				FQuat OriginInverse(-OriginQuat.X, -OriginQuat.Y, -OriginQuat.Z, OriginQuat.W);
				Atoms(0).Rotation = OriginInverse * Turned;
				Atoms(0).Rotation.Normalize();
			}
		}
	}
	SaveCachedResults(Atoms, RootMotionDelta, bHasRootMotion);		// 0x10D6BC20
}

/*-----------------------------------------------------------------------------
	UHuxleyAnim_AimOffset
-----------------------------------------------------------------------------*/

// 0x1125FB30 [UHuxleyAnim_AimOffset vtable +300, slot 75 = UAnimNode::CanBlendOutFrom]  retn 0
//   TRUE when there is no first child, else whatever the first child's CanBlendOutFrom says (normalised to 0/1).
UBOOL UHuxleyAnim_AimOffset::CanBlendOutFrom()
{
	UAnimNode* FirstChild = Children(0).Anim;		// Children.Data[0], no bounds check
	if (!FirstChild)
	{
		return TRUE;
	}
	if (FirstChild->CanBlendOutFrom())
	{
		return TRUE;
	}
	return FALSE;
}

// 0x1125FB60 [UHuxleyAnim_AimOffset vtable +304, slot 76 = UAnimNode::CanBlendTo]  retn 0   same, with CanBlendTo
UBOOL UHuxleyAnim_AimOffset::CanBlendTo()
{
	UAnimNode* FirstChild = Children(0).Anim;
	if (!FirstChild)
	{
		return TRUE;
	}
	if (FirstChild->CanBlendTo())
	{
		return TRUE;
	}
	return FALSE;
}

// 0x1125FB90 [UHuxleyAnim_AimOffset vtable +396, slot 99 = UAnimNodeAimOffset::GetAim]  retn 4 (hidden return pointer)
//   With a pawn the aim is the pawn's 2D aim percentage (raw dword copy into Aim as well); without one it is
//   TurnInPlaceOffset + Aim.X, Aim.Y. Either way the returned X is then AimYawModifier * X + TurnInPlaceOffset.
//   HEADER PROBLEM: the exe reads PawnOwner +0x778 / +0x77C; the header puts AHuxleyCharacter::AimOffsetPct (the script
//   var meant for this) at +0x76C and PartLoadInfo at +0x774 (see NOTES). Raw offsets are used to match the exe.
FVector2D UHuxleyAnim_AimOffset::GetAim()
{
	FVector2D Result;
	if (PawnOwner)
	{
		const FLOAT* PawnAim = (const FLOAT*)((BYTE*)PawnOwner + 0x778);
		Result.X = PawnAim[0];
		Result.Y = PawnAim[1];
		Aim.X = PawnAim[0];
		Aim.Y = PawnAim[1];
	}
	else
	{
		Result.X = TurnInPlaceOffset + Aim.X;
		Result.Y = Aim.Y;
	}
	FLOAT Scaled = AimYawModifier * Result.X;
	Result.X = Scaled + TurnInPlaceOffset;
	return Result;
}

// 0x1125FC00 [UHuxleyAnim_AimOffset vtable +400, slot 100 = UAnimNodeAimOffset::PostAimProcessing]  retn 4
//   Smooths sudden horizontal aim jumps: when the new X differs from the last one by more than 1.0 (and the node was not
//   just made relevant, and a pawn exists) bInterpolating starts; while set, X is eased towards the new value with
//   FInterpTo (0x10A1D0C0) at InterpSpeed using the world delta (GWorld->GetDeltaSeconds, 0x10AD2FF0) and the easing
//   stops once the eased value is within 0.0001 of the previous LastAimX (it is compared with the pre-update LastAimX,
//   as in the exe). LastAimX always ends up as the (possibly eased) X.
void UHuxleyAnim_AimOffset::PostAimProcessing(FVector2D& AimOffsetPct)
{
	if (!bJustBecameRelevant && PawnOwner)
	{
		if (LastAimX != 0.f)
		{
			FLOAT AimDelta = AimOffsetPct.X - LastAimX;
			AimDelta = (FLOAT)fabs(AimDelta);
			if (AimDelta > 1.0)
			{
				bInterpolating = TRUE;
			}
		}
		if (bInterpolating)
		{
			FLOAT DeltaTime = GWorld->GetDeltaSeconds();
			AimOffsetPct.X = FInterpTo(LastAimX, AimOffsetPct.X, DeltaTime, InterpSpeed);
			FLOAT Moved = AimOffsetPct.X - LastAimX;
			Moved = (FLOAT)fabs(Moved);
			if (Moved <= 0.0001)
			{
				bInterpolating = FALSE;
			}
		}
	}
	LastAimX = AimOffsetPct.X;
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendList and the nodes derived from UHuxleyAnimBaseBlendNode
-----------------------------------------------------------------------------*/

// 0x1125FCE0 [UHuxleyAnimBlendList vtable +356, slot 89 = UAnimNode::HandleSliderMove; shared by BaseBlendNode, PhysicsEx,
//   PubliusBaseBlendNode, PubliusCeilingFall, PubliusJump, BlendByTransition]  retn 0xC
//   The slider (0..1) picks the child: index = (Children.Num() - 1) * value truncated; a change goes through
//   SetActiveChild (+388, slot 97) with the child's ChildBlendInTime (0 when the list is shorter).
void UHuxleyAnimBlendList::HandleSliderMove(INT SliderIndex, INT ValueIndex, FLOAT NewSliderValue)
{
	check(0 == SliderIndex && 0 == ValueIndex);		// UHuxleyAnimNodes.cpp line 3663
	SliderPosition = NewSliderValue;
	INT NewIndex = (INT)((FLOAT)(Children.Num() - 1) * NewSliderValue);
	if (ActiveChildIndex != NewIndex)
	{
		FLOAT BlendInTime = 0.f;
		if (NewIndex < ChildBlendInTime.Num())
		{
			BlendInTime = ChildBlendInTime(NewIndex);
		}
		SetActiveChild(NewIndex, BlendInTime);
	}
}

// 0x1125FDC0 [UHuxleyAnimBaseBlendNode vtable +296, slot 74 = TickAnim]  retn 8
//   While visible: in the editor preview (no pawn, GIsEditor && !GIsGame) the child follows SliderPosition, otherwise
//   child 0; a change goes through SetActiveChild with the child's ChildBlendInTime once bInitialized (0 the first time).
//   Always sets bInitialized, then UAnimNodeBlendList::TickAnim (0x10D62610).
void UHuxleyAnimBaseBlendNode::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (TotalWeight > ZERO_ANIMWEIGHT_THRESH)
	{
		INT NewIndex = 0;
		if (!HuxleyPawnOwner && GIsEditor && !GIsGame)
		{
			NewIndex = (INT)((FLOAT)(Children.Num() - 1) * SliderPosition);
		}
		if (ActiveChildIndex != NewIndex)
		{
			FLOAT BlendInTime = 0.f;
			if (bInitialized && NewIndex < ChildBlendInTime.Num())
			{
				BlendInTime = ChildBlendInTime(NewIndex);
			}
			SetActiveChild(NewIndex, BlendInTime);
		}
		bInitialized = TRUE;
	}
	UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
}

// 0x1125FE80 [UHuxleyAnimPubliusBaseBlendNode vtable +296, slot 74 = TickAnim]  retn 8
//   Child 2 while the pawn walks on walls/ceilings (Physics byte AActor +0x64 == 8 = PHYS_Spider), else child 0 (editor
//   preview: slider position). The change test uses ActiveChildIndex != -1 (not bInitialized) for the blend-in lookup.
//   The shared tail of the Publius family follows (UAnimNodeBlendList::TickAnim 0x10D62610).
void UHuxleyAnimPubliusBaseBlendNode::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	INT NewIndex = 0;
	if (HuxleyPawnOwner)
	{
		if (HuxleyPawnOwner->Physics == PHYS_Spider)
		{
			NewIndex = 2;
		}
	}
	else if (GIsEditor && !GIsGame)
	{
		NewIndex = (INT)((FLOAT)(Children.Num() - 1) * SliderPosition);
	}
	if (ActiveChildIndex != NewIndex)
	{
		FLOAT BlendInTime = 0.f;
		if (ActiveChildIndex != -1 && NewIndex < ChildBlendInTime.Num())
		{
			BlendInTime = ChildBlendInTime(NewIndex);
		}
		SetActiveChild(NewIndex, BlendInTime);
	}
	UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
}

// 0x1125FF40 [UHuxleyAnimPubliusCeilingFall vtable +296, slot 74 = TickAnim]  retn 8
//   Child 1 while the (Publius) pawn is NOT on the ceiling (bIsCeiling, AHuxleyMMOCharacter_PubliusBase +0xDCC bit 0),
//   child 0 on it. The owner is read as that class without a class check.
void UHuxleyAnimPubliusCeilingFall::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	INT NewIndex = 0;
	if (HuxleyPawnOwner)
	{
		NewIndex = !((AHuxleyMMOCharacter_PubliusBase*)HuxleyPawnOwner)->bIsCeiling;
	}
	else if (GIsEditor && !GIsGame)
	{
		NewIndex = (INT)((FLOAT)(Children.Num() - 1) * SliderPosition);
	}
	if (ActiveChildIndex != NewIndex)
	{
		FLOAT BlendInTime = 0.f;
		if (ActiveChildIndex != -1 && NewIndex < ChildBlendInTime.Num())
		{
			BlendInTime = ChildBlendInTime(NewIndex);
		}
		SetActiveChild(NewIndex, BlendInTime);
	}
	UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
}

// 0x11260000 [UHuxleyAnimBlendByPhysicsEx vtable +296, slot 74 = TickAnim]  retn 8
//   Child = the pawn's Physics byte (AActor +0x64) directly (editor preview: slider position); same tail.
void UHuxleyAnimBlendByPhysicsEx::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	INT NewIndex = 0;
	if (HuxleyPawnOwner)
	{
		NewIndex = HuxleyPawnOwner->Physics;
	}
	else if (GIsEditor && !GIsGame)
	{
		NewIndex = (INT)((FLOAT)(Children.Num() - 1) * SliderPosition);
	}
	if (ActiveChildIndex != NewIndex)
	{
		FLOAT BlendInTime = 0.f;
		if (ActiveChildIndex != -1 && NewIndex < ChildBlendInTime.Num())
		{
			BlendInTime = ChildBlendInTime(NewIndex);
		}
		SetActiveChild(NewIndex, BlendInTime);
	}
	UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimPubliusJump
-----------------------------------------------------------------------------*/

// 0x112600B0 [UHuxleyAnimPubliusJump vtable +296, slot 74 = TickAnim]  retn 8
//   JumpState (BYTE +0xFC): 0/3 idle, 1 rising/leaving, 2 falling. When invisible (TotalWeight <= 0) the state parks at
//   3. For a visible node with a pawn: while Physics == PHYS_Falling (2) the state advances 0/3 -> 1 -> 2 (SetJumpState,
//   virtual +392, slot 98) remembering the pawn's vertical velocity (Velocity.Z, AActor +0x10C) in LastFallingVelocity;
//   in state 2 it makes the pawn stick: setPhysics(PHYS_Spider, NULL, (0,0,1)) (AActor vtable +484, slot 121; the pawn's
//   override is 0x1122E8B0), and the velocity is remembered either way. Any other physics moves to state 2.
//   Then the shared tail (UAnimNodeBlendList::TickAnim 0x10D62610). The pawn is read as an AHuxleyPawn owner.
void UHuxleyAnimPubliusJump::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (TotalWeight <= 0.f)
	{
		if (JumpState != 3)
		{
			SetJumpState(3);
		}
	}
	else if (HuxleyPawnOwner)
	{
		if (HuxleyPawnOwner->Physics == PHYS_Falling)
		{
			FLOAT FallingVelocity = HuxleyPawnOwner->Velocity.Z;
			switch (JumpState)
			{
			case 0:
			case 3:
				SetJumpState(1);
				LastFallingVelocity = FallingVelocity;
				break;
			case 1:
				SetJumpState(2);
				LastFallingVelocity = FallingVelocity;
				break;
			case 2:
				HuxleyPawnOwner->setPhysics(PHYS_Spider, NULL, FVector(0.f, 0.f, 1.f));		// slot 121
				LastFallingVelocity = FallingVelocity;
				break;
			default:
				LastFallingVelocity = FallingVelocity;
				break;
			}
		}
		else if (JumpState != 2)
		{
			SetJumpState(2);
		}
	}
	UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
}

// 0x11260230 [UHuxleyAnimPubliusJump vtable +392, slot 98, new (name is a guess)]  retn 4
//   Enter a jump state; every state but 3 also switches the blend list's active child to it (SetActiveChild, with the
//   child's ChildBlendInTime when ActiveChildIndex is not -1 and the state is inside the list, else 0).
void UHuxleyAnimPubliusJump::SetJumpState(BYTE NewState)
{
	if (JumpState != NewState)
	{
		JumpState = NewState;
		if (NewState != 3)
		{
			FLOAT BlendInTime = 0.f;
			if (ActiveChildIndex != -1 && NewState < ChildBlendInTime.Num())
			{
				BlendInTime = ChildBlendInTime(NewState);
			}
			SetActiveChild(NewState, BlendInTime);
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByTransition / UHuxleyAnimBlendByFallForPanthino
-----------------------------------------------------------------------------*/

// 0x11260290 [UHuxleyAnimBlendByTransition, non-virtual (name is a guess); callers: OnChildAnimEnd 0x112634A0 after the
//   intro ended, TickAnim 0x112635D0]  retn 0
//   Leaves the intro/outro bookkeeping (clears bPlayingIntro/bPlayingOutro/bPlayedOutro, mask 0xFFFFFFF1) and blends to
//   child 1 over the rest of the time: (1 - Children(1).Weight) * ChildBlendInTime(1). Children / ChildBlendInTime
//   are indexed without bounds checks.
void UHuxleyAnimBlendByTransition::ResumeMainChild()
{
	bPlayingIntro = FALSE;
	bPlayingOutro = FALSE;
	bPlayedOutro = FALSE;
	FLOAT BlendTime = (1.0f - Children(1).Weight) * ChildBlendInTime(1);
	SetActiveChild(1, BlendTime);		// vtable +388, slot 97
}

// 0x112602D0 [UHuxleyAnimBlendByFallForPanthino vtable +372, slot 93 = UAnimNodeBlendBase::OnChildAnimEnd]  retn 0xC
//   Same logic as UHuxleyAnimBlendByFall::OnChildAnimEnd (0x1125D3F0) but its Super call goes straight to
//   UAnimNodeBlendBase (0x10D61C20) and not through the ByFall override: when bDodgeFall (bit 1 of +0xFC) is set, the fall
//   state (BYTE +0x110) is 0 and the ended animation is child 0's, move to fall state 1 (SetFallState, vtable +412).
void UHuxleyAnimBlendByFallForPanthino::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	UAnimNodeBlendBase::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
	if (bDodgeFall && FallState == 0)
	{
		if (Child == Children(0).Anim)
		{
			SetFallState(1);		// slot 103, declared in HuxleyAnimNodes_01.decls
		}
	}
}

#endif
