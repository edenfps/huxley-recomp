// HuxleyAnimNodes_01.cpp - uhuxleyanimnodes.cpp reconstruction, slice 01 (functions idx 1-123 of
// uhuxleyanimnodes.tags.tsv, 0x1125AE50 - 0x1125DA70, uhuxleyanimnodes.c lines 1-1856).
// See HuxleyAnimNodes_01.NOTES.md for the 123-function table.
//
// 123 functions: 102 are generated (IMPLEMENT_CLASS pieces, event wrappers, struct/array helpers, trivial returns) and
// only listed in the NOTES; 21 are real source and are below. The unnamed virtuals are declared in
// HuxleyAnimNodes_01.decls, so the definitions sit inside RECOMP_PENDING_DECLS.
//
// The UAnimNode virtual slots seen here were named from the reference declaration order (slot numbers proven by the
// exe's own calls): 74 TickAnim, 75 CanBlendOutFrom, 76 CanBlendTo, 79 OnBecomeRelevant, 86 GetNumSliders,
// 88 GetSliderPosition, 89 HandleSliderMove, 93 OnChildAnimEnd, 97 SetActiveChild.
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
	UHuxleyAnim_BlendAnimsByDirection (UHuxleyAnim_BlendAnimsByDirection_SixWay inherits both)
-----------------------------------------------------------------------------*/

// 0x1125AE50 [UHuxleyAnim_BlendAnimsByDirection vtable +352, slot 88 = UAnimNode::GetSliderPosition]  retn 8
//   One 1D slider: DirAngle (-PI..PI) mapped to 0..1. The constant is the float PI widened to double, the arithmetic is
//   done in double (x87) and rounded to float on return.
FLOAT UHuxleyAnim_BlendAnimsByDirection::GetSliderPosition(INT SliderIndex, INT ValueIndex)
{
	check(0 == SliderIndex && 0 == ValueIndex);		// UHuxleyAnimNodes.cpp line 2967
	return (FLOAT)(DirAngle / 3.141592741012573 * 0.5 + 0.5);
}

// 0x1125AEE0 [UHuxleyAnim_BlendAnimsByDirection vtable +356, slot 89 = UAnimNode::HandleSliderMove]  retn 0xC
//   Inverse of the above: DirAngle = (value - 0.5) * 2PI (2PI is float 6.2831855 widened, double arithmetic).
void UHuxleyAnim_BlendAnimsByDirection::HandleSliderMove(INT SliderIndex, INT ValueIndex, FLOAT NewSliderValue)
{
	check(0 == SliderIndex && 0 == ValueIndex);		// UHuxleyAnimNodes.cpp line 2974
	DirAngle = (FLOAT)((NewSliderValue - 0.5) * 6.283185482025146);
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByFiringHand
-----------------------------------------------------------------------------*/

// 0x1125AF80 [UHuxleyAnimBlendByFiringHand vtable +372, slot 93 = UAnimNodeBlendBase::OnChildAnimEnd]  retn 0xC
//   Super (0x10D61C20), then flag the end of the firing animation and let the class's own virtual (+392, slot 98,
//   new; body 0x1125F680, another slice) react to the child.
void UHuxleyAnimBlendByFiringHand::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
	bIsAnimEnd = TRUE;
	HandleAnimEnd(Child);										// slot 98, name is a guess
}

/*-----------------------------------------------------------------------------
	UHuxleyAnim_TurnInPlace
-----------------------------------------------------------------------------*/

// 0x1125AFC0 [UHuxleyAnim_TurnInPlace vtable +300, slot 75 = UAnimNode::CanBlendOutFrom]  retn 0
//   A node that is (almost) fully relevant and is both delaying its blend-out and playing a turn transition refuses to
//   be blended out. 1e-5 is the float constant 0.0000099999997.
UBOOL UHuxleyAnim_TurnInPlace::CanBlendOutFrom()
{
	if (NodeTotalWeight > 1.e-5f)
	{
		if (bDelayBlendOutToPlayAnim && bPlayingTurnTransition)
		{
			return FALSE;
		}
	}
	return TRUE;
}

// 0x1125AFF0 [UHuxleyAnim_TurnInPlace vtable +352, slot 88 = GetSliderPosition]  retn 8
//   YawOffset (INT, 65536 per turn) mapped around 0.5: 7.62939453125e-6 = 1/131072. Double arithmetic, float result.
FLOAT UHuxleyAnim_TurnInPlace::GetSliderPosition(INT SliderIndex, INT ValueIndex)
{
	check(0 == SliderIndex && 0 == ValueIndex);		// UHuxleyAnimNodes.cpp line 3403
	return (FLOAT)((DOUBLE)YawOffset * 0.00000762939453125 + 0.5);
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendList  (the base of the Huxley "Base/Publius/Physics Ex" blend nodes; many classes share this slot)
-----------------------------------------------------------------------------*/

// 0x1125B080 [UHuxleyAnimBlendList vtable +352, slot 88 = GetSliderPosition; shared by UHuxleyAnimBaseBlendNode,
//   BlendByPhysicsEx, PubliusBaseBlendNode, PubliusCeilingFall, PubliusJump, BlendByTransition ...]  retn 8
FLOAT UHuxleyAnimBlendList::GetSliderPosition(INT SliderIndex, INT ValueIndex)
{
	check(0 == SliderIndex && 0 == ValueIndex);		// UHuxleyAnimNodes.cpp line 3657
	return SliderPosition;
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBaseBlendNode
-----------------------------------------------------------------------------*/

// 0x1125B100 [UHuxleyAnimBaseBlendNode vtable +316, slot 79 = UAnimNode::OnBecomeRelevant; shared by BlendByPhysicsEx,
//   PubliusBaseBlendNode, PubliusCeilingFall, PubliusJump]  retn 0
//   Super (0x10D5F960), then forget the cached owner so the node re-initialises on its next update.
void UHuxleyAnimBaseBlendNode::OnBecomeRelevant()
{
	Super::OnBecomeRelevant();		// 0x10D5F960
	bInitialized = FALSE;
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimPubliusCeilingFall
-----------------------------------------------------------------------------*/

// 0x1125B120 [UHuxleyAnimPubliusCeilingFall vtable +392, slot 98, new (name is a guess)]  retn 0
//   Flips bIsCeiling (AHuxleyMMOCharacter_PubliusBase +0xDCC bit 0) on the owning pawn and returns TRUE. The exe does
//   not check the pawn's class: HuxleyPawnOwner is used as a PubliusBase as it stands.
UBOOL UHuxleyAnimPubliusCeilingFall::ToggleCeiling()
{
	if (HuxleyPawnOwner)
	{
		AHuxleyMMOCharacter_PubliusBase* Publius = (AHuxleyMMOCharacter_PubliusBase*)HuxleyPawnOwner;
		Publius->bIsCeiling = !Publius->bIsCeiling;
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimPubliusJump
-----------------------------------------------------------------------------*/

// 0x1125B150 [UHuxleyAnimPubliusJump vtable +372, slot 93 = OnChildAnimEnd]  retn 0xC
//   Deliberately empty: does not even call Super.
void UHuxleyAnimPubliusJump::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByTransition
-----------------------------------------------------------------------------*/

// 0x1125B160 [UHuxleyAnimBlendByTransition vtable +304, slot 76 = UAnimNode::CanBlendTo]  retn 0
//   Accepts a blend-in once the outro has played (bPlayedOutro = bit 3 of the byte at +0xF8) or while the node is
//   not relevant (weight <= 1e-5).
UBOOL UHuxleyAnimBlendByTransition::CanBlendTo()
{
	return bPlayedOutro || NodeTotalWeight <= 1.e-5f;
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByPhysics
-----------------------------------------------------------------------------*/

// 0x1125D300 [UHuxleyAnimBlendByPhysics vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   Picks the child from the pawn's movement mode (PhysicsMap, one entry per EPhysics, unchecked index: Physics is a
//   BYTE and the table has 12 entries). A change of mode starts PendingTimeToGo: 0 when the new child is not 0 or the
//   timer had not run down past -0.5, else LandBlendDelay. When the timer is <= 0 the pending child is activated
//   with its GetBlendTime. The class's own bStopTick (inherited bit at +0xF8) skips the Super tick.
//   GetBlendTime is called as the plain virtual (+392); the Super is UAnimNodeBlendList::TickAnim (0x10D62610).
void UHuxleyAnimBlendByPhysics::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (SkelComponent && SkelComponent->GetOwner())
	{
		PendingTimeToGo -= DeltaSeconds;

		APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();		// AActor vtable +720
		if (Pawn)
		{
			INT NewPhysics = Pawn->Physics;					// APawn/AActor +0x64, BYTE
			if (LastPhysics != NewPhysics)
			{
				PendingChildIndex = PhysicsMap[NewPhysics];
				if (PendingChildIndex < 0)
				{
					PendingChildIndex = 0;
				}
				if (PendingChildIndex != 0 || PendingTimeToGo >= -0.5f)
				{
					PendingTimeToGo = 0.f;
				}
				else
				{
					PendingTimeToGo = LandBlendDelay;
				}
			}
			LastPhysics = NewPhysics;
		}

		if (PendingTimeToGo <= 0.f)
		{
			if (ActiveChildIndex != PendingChildIndex)
			{
				FLOAT NewBlendTime = GetBlendTime(PendingChildIndex, FALSE);		// vtable +392
				SetActiveChild(PendingChildIndex, NewBlendTime);					// vtable +388, slot 97
			}
		}
	}

	if (!bStopTick)
	{
		UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByFall  (BlendByFallForPanthino inherits both)
-----------------------------------------------------------------------------*/

// 0x1125D3F0 [UHuxleyAnimBlendByFall vtable +372, slot 93 = OnChildAnimEnd]  retn 0xC
//   Super (0x10D61C20). A dodge-fall that is still in its first state (FBT_Up) moves on to state 1 (FBT_Down) when
//   the animation that ended is child 0's. Children.Data[0] is read without a bounds check.
void UHuxleyAnimBlendByFall::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
	if (bDodgeFall && FallState == FBT_Up)
	{
		if (Child == Children(0).Anim)
		{
			SetFallState(1);		// slot 103 (+412)
		}
	}
}

// 0x1125D440 [UHuxleyAnimBlendByFall vtable +412, slot 103, new (name is a guess); also used by FallForPanthino]  retn 4
//   Stores the new state and (unless FBT_None = 8) activates the child of the same index. The blend time is fetched
//   through the script event GetBlendTime (generated eventGetBlendTime: FindFunctionChecked + ProcessEvent), not the
//   native virtual, and then SetActiveChild (+388) is called.
void UHuxleyAnimBlendByFall::SetFallState(BYTE NewState)
{
	if (FallState != NewState)
	{
		FallState = NewState;
		if (NewState != 8)			// FBT_None
		{
			FLOAT NewBlendTime = eventGetBlendTime(NewState, FALSE);
			SetActiveChild(NewState, NewBlendTime);			// vtable +388, slot 97
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByPosture
-----------------------------------------------------------------------------*/

// 0x1125D4C0 [UHuxleyAnimBlendByPosture vtable +296, slot 74 = TickAnim]  retn 8
//   Child 2 = walking and not crouched, child 1 = crouched (walking or not), child 0 = anything else. Flags are the
//   APawn bit field at +0x1E4 (bit 1 bIsWalking, bit 3 bIsCrouched). SetActiveChild is called with blend time 0, only
//   when the active child differs. Owner/pawn are checked; the Super is UAnimNodeBlendList::TickAnim (0x10D62610),
//   skipped when bStopTick is set.
void UHuxleyAnimBlendByPosture::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (SkelComponent && SkelComponent->GetOwner())
	{
		APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();
		if (Pawn)
		{
			if (Pawn->bIsWalking)
			{
				if (!Pawn->bIsCrouched)
				{
					if (ActiveChildIndex != 2)
					{
						SetActiveChild(2, 0.f);
					}
				}
				else if (ActiveChildIndex != 1)
				{
					SetActiveChild(1, 0.f);
				}
			}
			else if (Pawn->bIsCrouched)
			{
				if (ActiveChildIndex != 1)
				{
					SetActiveChild(1, 0.f);
				}
			}
			else if (ActiveChildIndex != 0)
			{
				SetActiveChild(0, 0.f);
			}
		}
	}

	if (!bStopTick)
	{
		UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByDirection  (BlendByDirectionLadder and BlendByDodge inherit the slot)
-----------------------------------------------------------------------------*/

// 0x1125D560 [UHuxleyAnimBlendByDirection vtable +412, slot 103, new (name is a guess)]  retn 0
//   Direction of the pawn's horizontal velocity relative to its facing, as EBlendDirTypes: 0 Forward, 1 Back, 2 Left,
//   3 Right. 0 when there is no owner/pawn or the horizontal velocity is nearly zero (tolerance 1e-4 after the
//   in-place Normalize(1e-8), which leaves a near-zero vector alone). Forward when the dot product with the facing X
//   axis is > 0.82, Back when < -0.82; otherwise Left/Right from the sign of the dot product with the Y axis (<= 0
//   is Left). The dot products are float sums built in the exe's order, (X*a + Y*b) + Z*c with c = 0.
INT UHuxleyAnimBlendByDirection::CalcDirection()
{
	if (SkelComponent == NULL || SkelComponent->GetOwner() == NULL)
	{
		return 0;
	}
	APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();
	if (Pawn == NULL)
	{
		return 0;
	}

	FVector Dir(Pawn->Velocity.X, Pawn->Velocity.Y, 0.f);
	Dir.Normalize(1.e-8f);					// 0x10A196F0, in place (the decompile loses its `this`)
	if (Dir.IsNearlyZero(0.0001f))			// 0x10A39090: all three |components| < 1e-4
	{
		return 0;
	}

	FRotationMatrix RotMat(Pawn->Rotation);	// 0x10957170 on Pawn +0xF8
	FLOAT ForwardDot = (RotMat.M[0][0] * Dir.X + RotMat.M[0][1] * Dir.Y) + RotMat.M[0][2] * Dir.Z;
	if (ForwardDot > 0.82f)
	{
		return 0;
	}
	if (ForwardDot < -0.82f)
	{
		return 1;
	}
	FLOAT RightDot = (Dir.X * RotMat.M[1][0] + Dir.Y * RotMat.M[1][1]) + Dir.Z * RotMat.M[1][2];
	if (RightDot <= 0.f)
	{
		return 2;
	}
	return 3;
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendByIdle / UHuxleyAnimBlendByIdleInCity
-----------------------------------------------------------------------------*/

// 0x1125D6A0 [UHuxleyAnimBlendByIdle vtable +296, slot 74 = TickAnim; shared by IdleInCity]  retn 8
//   Only for HuxleyCharacter owners (class check 0x109069F0 against AHuxleyCharacter::StaticClass 0x1114A940): child 2
//   when IsMoving() (slot 103) else child 0, through SetActiveChildEx (+396, slot 99) with PlayType 1 (PLAY_Restart)
//   and ReCreateContext FALSE. Owner/pawn null checks as in the other ticks; Super = UAnimNodeBlendList::TickAnim,
//   skipped when bStopTick is set. (Hex-Rays shows this function as __userpurge; the disassembly is plain thiscall.)
void UHuxleyAnimBlendByIdle::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (SkelComponent && SkelComponent->GetOwner())
	{
		APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();
		if (Pawn && Pawn->IsA(AHuxleyCharacter::StaticClass()))
		{
			SetActiveChildEx(IsMoving() ? 2 : 0, 1, FALSE);
		}
	}

	if (!bStopTick)
	{
		UAnimNodeBlendList::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
	}
}

// 0x1125D720 [UHuxleyAnimBlendByIdle vtable +412, slot 103, new (name is a guess)]  retn 0
//   TRUE when both the acceleration and the velocity of the pawn are non-zero (sizes via appSqrt of the float sum of
//   squares, summed as (Y*Y + X*X) + Z*Z). SkelComponent and Owner are NOT null-checked here; a missing pawn gives FALSE.
UBOOL UHuxleyAnimBlendByIdle::IsMoving()
{
	APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();
	if (Pawn == NULL)
	{
		return FALSE;
	}
	FLOAT AccelSquared = (Pawn->Acceleration.Y * Pawn->Acceleration.Y + Pawn->Acceleration.X * Pawn->Acceleration.X)
		+ Pawn->Acceleration.Z * Pawn->Acceleration.Z;
	FLOAT AccelSize = appSqrt(AccelSquared);
	if (AccelSize != 0.f)
	{
		FLOAT VelocitySquared = (Pawn->Velocity.Y * Pawn->Velocity.Y + Pawn->Velocity.X * Pawn->Velocity.X)
			+ Pawn->Velocity.Z * Pawn->Velocity.Z;
		FLOAT VelocitySize = appSqrt(VelocitySquared);
		if (VelocitySize != 0.f)
		{
			return TRUE;
		}
	}
	return FALSE;
}

// 0x1125D7E0 [UHuxleyAnimBlendByIdleInCity vtable +412, slot 103 override]  retn 0
//   City version: only the velocity matters. SkelComponent and Owner are not null-checked; the pawn result is only
//   tested for NULL.
UBOOL UHuxleyAnimBlendByIdleInCity::IsMoving()
{
	APawn* Pawn = SkelComponent->GetOwner()->GetAPawn();
	if (Pawn == NULL)
	{
		return FALSE;
	}
	FLOAT VelocitySquared = (Pawn->Velocity.Y * Pawn->Velocity.Y + Pawn->Velocity.X * Pawn->Velocity.X)
		+ Pawn->Velocity.Z * Pawn->Velocity.Z;
	FLOAT VelocitySize = appSqrt(VelocitySquared);
	return VelocitySize != 0.f;
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendMat
-----------------------------------------------------------------------------*/

// 0x1125D8A0 [UHuxleyAnimBlendMat vtable +372, slot 93 = OnChildAnimEnd]  retn 0xC
//   Super (0x10D61C20); a non-looping mat node then stops its blend through the script event StopBlendAnim with its
//   own BlendTime (generated eventStopBlendAnim: ProcessEvent through vtable +244).
void UHuxleyAnimBlendMat::OnChildAnimEnd(UAnimNodeSequence* Child, FLOAT PlayedTime, FLOAT ExcessTime)
{
	Super::OnChildAnimEnd(Child, PlayedTime, ExcessTime);		// 0x10D61C20
	if (!bLooping)
	{
		eventStopBlendAnim(BlendTime);
	}
}

#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendBase  (declared in the generated header: native GetBlendTime, vtable +392, slot 98)
-----------------------------------------------------------------------------*/

// 0x1125D850 [UHuxleyAnimBlendBase::GetBlendTime, vtable +392 (slot 98); shared by BlendByDirection(+Ladder, Dodge),
//   BlendByEvent, BlendByFall(+Panthino), BlendByGroundDodge, ... everything derived from UHuxleyAnimBlendBase]
//   retn 8. Per-child override from ChildBlendTimes when the index is in range and the entry is not exactly 0, else the
//   node's BlendTime (also when bGetDefault is set).
FLOAT UHuxleyAnimBlendBase::GetBlendTime(INT ChildIndex, UBOOL bGetDefault)
{
	if (bGetDefault)
	{
		return BlendTime;
	}
	if (ChildIndex < 0 || ChildIndex >= ChildBlendTimes.Num())
	{
		return BlendTime;
	}
	if (ChildBlendTimes(ChildIndex) == 0.f)
	{
		return BlendTime;
	}
	return ChildBlendTimes(ChildIndex);
}

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendForMTankReload
-----------------------------------------------------------------------------*/

// 0x1125DA70 [UHuxleyAnimBlendForMTankReload vtable +296, slot 74 = UAnimNode::TickAnim]  retn 8
//   Linear blend of every child's Weight toward TargetWeight over BlendTimeToGo. Each step moves the weight by
//   (Target - Weight) / TimeToGo * DeltaSeconds; the last step (DeltaSeconds >= TimeToGo) snaps to Target and clears
//   the timer. Arithmetic mix follows the x87 code: the difference is rounded to float first, the rest is
//   double-wide until the store. Super is UAnimNodeBlendBase::TickAnim (0x10D61B20; BlendMultiBone does not override).
void UHuxleyAnimBlendForMTankReload::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	check(Children.Num() == TargetWeight.Num());		// UHuxleyAnimNodes.cpp line 2062

	if (BlendTimeToGo > 0.f)
	{
		if (DeltaSeconds < BlendTimeToGo)
		{
			for (INT ChildIndex = 0; ChildIndex < Children.Num(); ChildIndex++)
			{
				FLOAT* Weight = &Children(ChildIndex).Weight;		// element stride 64, Weight at +12
				FLOAT Difference = TargetWeight(ChildIndex) - *Weight;
				*Weight = Difference / BlendTimeToGo * DeltaSeconds + *Weight;
			}
			BlendTimeToGo = BlendTimeToGo - DeltaSeconds;
		}
		else
		{
			BlendTimeToGo = 0.f;
			for (INT ChildIndex = 0; ChildIndex < Children.Num(); ChildIndex++)
			{
				Children(ChildIndex).Weight = TargetWeight(ChildIndex);
			}
		}
	}

	Super::TickAnim(DeltaSeconds, TotalWeight);			// 0x10D61B20
}

#endif // RECOMP_PENDING_DECLS
