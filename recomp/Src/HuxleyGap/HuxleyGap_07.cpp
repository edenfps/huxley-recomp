// HuxleyGap_07.cpp - unattributed functions idx 435-518 of decomp/huxleygap.tags.tsv (0x111AD860 .. 0x111B0250,
// huxleygap.c lines 11836-13655). The tail of the Huxley AI Kismet nodes (original file: huxleyaisequence.cpp - these are
// the functions the file-assert triage could not tie to it): the per-goal-state AI actions (UpdateOp / DeActivated that watch
// one AHuxleyAI_Drone "GB_*" goal byte and fire one Kismet output link), the AI factories, the four "Hux." Kismet variable
// labels and AIDistanceCheck::CheckDistance. 84 functions: 40+ are generated (IMPLEMENT_CLASS pieces, Cast<> templates,
// deleting dtors, TArray dtors) and only listed in HuxleyGap_07.NOTES.md; the real ones are below.
//
// Every definition below needs a declaration the generated headers do not have yet (HuxleyGap_07.decls), so they are all
// inside RECOMP_PENDING_DECLS.
//
// Output-link rule used by all of them: the exe writes an impulse with a raw `OutputLinks.Data + 24 + 52*N |= 1`
// (FSeqOpOutputLink is 52 bytes in 3240, bHasImpulse is bit 0 at +24) and NEVER bounds-checks N against OutputLinks.Num().
// The same raw indexing is kept here (HuxFireOutput), and `// 64BIT:` marks it (the stride is 3240's 32-bit size).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

#if RECOMP_PENDING_DECLS

// 0x111AC3A0 / 0x111AC420 are defined by HuxleyGap_06.cpp (AHuxleyAI_Drone goal-state helpers, names theirs).
extern AHuxleyAI_Drone* HuxDrone_ClearGoalStates(AHuxleyAI_Drone* Drone);	// 0x111AC3A0, returns its argument
extern INT HuxDrone_GetGoalState(AHuxleyAI_Drone* Drone);					// 0x111AC420, first non-zero GB_* byte in the exe's order

// Raw, unchecked output-link activation as the exe does it. 64BIT: 52-byte FSeqOpOutputLink stride.
static FORCEINLINE void HuxFireOutput(USequenceOp* Op, INT LinkIndex)
{
	((FSeqOpOutputLink*)Op->OutputLinks.GetData())[LinkIndex].bHasImpulse = TRUE;	// *(Data + 24 + 52 * LinkIndex) |= 1
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAIAct_Group
-----------------------------------------------------------------------------*/

// 0x111ADFE0 [UHuxleySeqAIAct_Group vtable +344, slot 86 = USequenceOp::UpdateOp]  retn 4
//   Runs the latent base update (result discarded) and then finishes as soon as ANY output link carries an impulse.
UBOOL UHuxleySeqAIAct_Group::UpdateOp(FLOAT DeltaTime)
{
	USeqAct_Latent::UpdateOp(DeltaTime);				// 0x10B89150, result unused
	for (INT LinkIndex = 0; LinkIndex < OutputLinks.Num(); LinkIndex++)
	{
		if (OutputLinks(LinkIndex).bHasImpulse)			// *(Data + 24 + 52*i) & 1
		{
			return TRUE;
		}
	}
	return FALSE;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_LatentCancelAbleMoveToActor
-----------------------------------------------------------------------------*/

// 0x111AE050 [vtable +344, slot 86 = UpdateOp]  retn 4
//   Input 1 is the "cancel" input: while it carries no impulse the normal combat move update runs (0x10BB1140, the parent
//   UHuxleySeqAct_CombatAIMoveToActor's slot); with the impulse the script event LatentMoveCancle() is fired and
//   output 3 is activated; the op reports finished.
UBOOL UHuxleySeqAct_LatentCancelAbleMoveToActor::UpdateOp(FLOAT DeltaTime)
{
	FSeqOpInputLink* Inputs = (FSeqOpInputLink*)InputLinks.GetData();		// raw, no bounds check
	if (!Inputs[1].bHasImpulse)								// *(Data + 52) & 1
	{
		return UHuxleySeqAct_CombatAIMoveToActor::UpdateOp(DeltaTime);		// 0x10BB1140
	}
	eventLatentMoveCancle();
	HuxFireOutput(this, 3);
	return TRUE;
}

// 0x111AE0B0 [vtable +352, slot 88 = DeActivated]
//   Super (0x10B81AC0, USequenceOp::DeActivated) only while the cancel input (input 1) has no impulse.
void UHuxleySeqAct_LatentCancelAbleMoveToActor::DeActivated()
{
	FSeqOpInputLink* Inputs = (FSeqOpInputLink*)InputLinks.GetData();
	if (!Inputs[1].bHasImpulse)
	{
		UHuxleySeqAct_CombatAIMoveToActor::DeActivated();	// 0x10B81AC0
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAIThk_ExecuteWhatToDoNext
-----------------------------------------------------------------------------*/

// 0x111AE0D0 [vtable +344, slot 86 = UpdateOp]  retn 4
//   Resets the drone's goal bytes (an INLINED copy of the clear in HuxDrone_ClearGoalStates 0x111AC3A0 with a different set:
//   it also clears GB_Healing (+0x5AC) and GB_DamageReaction (+0x5AD) and does NOT clear GB_TO_Freelance (+0x5B2); QUIRK kept),
//   runs the script event Seq_DoExecuteWhatToDoNext on the drone and, when the drone is not left in a latent state, picks the
//   output link from the goal byte GB_BotAction (+0x59D) the script set. Values 5, 17, 22 and everything above 25 fire nothing.
UBOOL UHuxleySeqAIThk_ExecuteWhatToDoNext::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone)
	{
		return FALSE;
	}

	Drone->GB_BotAction = 0;
	Drone->GB_Defending = 0;
	Drone->GB_Fallback = 0;
	Drone->GB_Charging = 0;
	Drone->GB_VehicleCharging = 0;
	Drone->GB_Roaming = 0;
	Drone->GB_Hunting = 0;
	Drone->GB_RangedAttack = 0;
	Drone->GB_TacticalMove = 0;
	Drone->GB_WaitingForLanding = 0;
	Drone->GB_Retreating = 0;
	Drone->GB_StakeOut = 0;
	Drone->GB_Startled = 0;
	Drone->GB_Taunt = 0;
	Drone->GB_FollowPlayer = 0;
	Drone->GB_TO_Move = 0;
	Drone->GB_TO_Attack = 0;
	Drone->GB_TO_SeeEnemy = 0;
	Drone->GB_Healing = 0;
	Drone->GB_DamageReaction = 0;

	Drone->eventSeq_DoExecuteWhatToDoNext();

	if (Drone->GetStateFrame()->LatentAction)			// FStateFrame +0x28 (INT in 3240), StateFrame = UObject +0x18
	{
		return FALSE;
	}

	INT LinkIndex;
	switch (Drone->GB_BotAction)
	{
		case 4:		LinkIndex = 0;	break;
		case 6:		LinkIndex = 1;	break;
		case 7:		LinkIndex = 2;	break;
		case 8:		LinkIndex = 3;	break;
		case 9:		LinkIndex = 4;	break;
		case 10:	LinkIndex = 5;	break;
		case 11:	LinkIndex = 6;	break;
		case 12:	LinkIndex = 7;	break;
		case 13:	LinkIndex = 8;	break;
		case 14:	LinkIndex = 9;	break;
		case 15:	LinkIndex = 10;	break;
		case 16:	LinkIndex = 11;	break;
		case 18:	LinkIndex = 12;	break;
		case 19:	LinkIndex = 14;	break;
		case 20:	LinkIndex = 15;	break;
		case 21:	LinkIndex = 13;	break;
		case 23:	LinkIndex = 17;	break;
		case 24:	LinkIndex = 16;	break;
		case 25:	LinkIndex = 18;	break;
		default:	return FALSE;
	}
	HuxFireOutput(this, LinkIndex);
	return TRUE;
}

// 0x111AE440 [vtable +352, slot 88 = DeActivated]  - leaving the node clears the drone's goal bytes.
void UHuxleySeqAIThk_ExecuteWhatToDoNext::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

/*-----------------------------------------------------------------------------
	AI action nodes: UpdateOp watches one goal byte, DeActivated clears the goal bytes.
	Each class's goal byte is the AHuxleyAI_Drone member named in its UpdateOp.
-----------------------------------------------------------------------------*/

// ---- UHuxleySeqAIAct_Retreating (goal byte GB_Retreating +0x5A7)
// 0x111AF520 [vtable +344, slot 86]  retn 4   - logs when the goal byte is idle but another goal is active; fires output 0 on state 3.
UBOOL UHuxleySeqAIAct_Retreating::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone)
	{
		return FALSE;
	}
	INT ToDo = HuxDrone_GetGoalState(Drone);
	if (!Drone->GB_Retreating)
	{
		if (ToDo)
		{
			GLog->Logf(TEXT("UHuxleySeqAIAct_Retreating to do %d"), ToDo);		// 0x1096BA00
		}
	}
	if (Drone->GB_Retreating != 3)
	{
		return FALSE;
	}
	HuxFireOutput(this, 0);
	return TRUE;
}
// 0x111AE490 [vtable +352, slot 88]
void UHuxleySeqAIAct_Retreating::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_Fallback (GB_Fallback +0x59F)
// 0x111AF5B0 [vtable +344, slot 86]  retn 4
UBOOL UHuxleySeqAIAct_Fallback::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone)
	{
		return FALSE;
	}
	INT ToDo = HuxDrone_GetGoalState(Drone);
	if (!Drone->GB_Fallback)
	{
		if (ToDo)
		{
			GLog->Logf(TEXT("UHuxleySeqAIAct_Fallback to do %d"), ToDo);		// 0x1096BA00
		}
	}
	if (Drone->GB_Fallback != 3)
	{
		return FALSE;
	}
	HuxFireOutput(this, 0);
	return TRUE;
}
// 0x111AE4E0 [vtable +352, slot 88]
void UHuxleySeqAIAct_Fallback::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_Defending (GB_Defending +0x5A1)
// 0x111AF640 [vtable +344, slot 86]  retn 4
UBOOL UHuxleySeqAIAct_Defending::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone)
	{
		return FALSE;
	}
	INT ToDo = HuxDrone_GetGoalState(Drone);
	if (!Drone->GB_Defending)
	{
		if (ToDo)
		{
			GLog->Logf(TEXT("UHuxleySeqAIAct_Defending to do %d"), ToDo);		// 0x1096BA00
		}
	}
	if (Drone->GB_Defending != 3)
	{
		return FALSE;
	}
	HuxFireOutput(this, 0);
	return TRUE;
}
// 0x111AE530 [vtable +352, slot 88]
void UHuxleySeqAIAct_Defending::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_Charge (GB_Charging +0x59E)
// 0x111AE580 [vtable +344, slot 86]  retn 4   - no log line in this one. State -> output: 3->0, 4->1, 0x10->2, 0x11->3, 0xB->4.
UBOOL UHuxleySeqAIAct_Charge::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone)
	{
		return FALSE;
	}
	switch (Drone->GB_Charging)
	{
		case 3:		HuxFireOutput(this, 0);	return TRUE;
		case 4:		HuxFireOutput(this, 1);	return TRUE;
		case 0xB:	HuxFireOutput(this, 4);	return TRUE;
		case 0x10:	HuxFireOutput(this, 2);	return TRUE;
		case 0x11:	HuxFireOutput(this, 3);	return TRUE;
		default:	return FALSE;
	}
}
// 0x111AE680 [vtable +352, slot 88]
void UHuxleySeqAIAct_Charge::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_Hunting (GB_Hunting +0x5A0)
// 0x111AF6D0 [vtable +344, slot 86]  retn 4   - the log test here is one combined condition (idle byte && another goal active).
//   State -> output: 3->0, 0xC->1, 8->2, 9->3, 0xA->4, 0xB->5, 0x10->6.
UBOOL UHuxleySeqAIAct_Hunting::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone)
	{
		return FALSE;
	}
	INT ToDo = HuxDrone_GetGoalState(Drone);
	if (!Drone->GB_Hunting && ToDo)
	{
		GLog->Logf(TEXT("UHuxleySeqAIAct_Hunting to do %d"), ToDo);			// 0x1096BA00
	}
	switch (Drone->GB_Hunting)
	{
		case 3:		HuxFireOutput(this, 0);	return TRUE;
		case 8:		HuxFireOutput(this, 2);	return TRUE;
		case 9:		HuxFireOutput(this, 3);	return TRUE;
		case 0xA:	HuxFireOutput(this, 4);	return TRUE;
		case 0xB:	HuxFireOutput(this, 5);	return TRUE;
		case 0xC:	HuxFireOutput(this, 1);	return TRUE;
		case 0x10:	HuxFireOutput(this, 6);	return TRUE;
		default:	return FALSE;
	}
}
// 0x111AE6D0 [vtable +352, slot 88]
void UHuxleySeqAIAct_Hunting::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_TacticalMove (reads the helper's goal state, not a fixed byte)
// 0x111AE720 [vtable +344, slot 86]  retn 4   - helper state 3 -> output 0, 11 -> output 1.
UBOOL UHuxleySeqAIAct_TacticalMove::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (Drone)
	{
		INT GoalState = HuxDrone_GetGoalState(Drone);
		if (GoalState == 3)
		{
			HuxFireOutput(this, 0);
			return TRUE;
		}
		if (GoalState == 11)
		{
			HuxFireOutput(this, 1);
			return TRUE;
		}
	}
	return FALSE;
}
// 0x111AE7B0 [vtable +352, slot 88]
void UHuxleySeqAIAct_TacticalMove::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_RangeAttack (helper's goal state)
// 0x111AE800 [vtable +344, slot 86]  retn 4   - state -> output: 3->0, 11->1, 16->2, 4->3, 10->4, 15->5, 12->6.
UBOOL UHuxleySeqAIAct_RangeAttack::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone)
	{
		return FALSE;
	}
	switch (HuxDrone_GetGoalState(Drone))
	{
		case 3:		HuxFireOutput(this, 0);	return TRUE;
		case 4:		HuxFireOutput(this, 3);	return TRUE;
		case 10:	HuxFireOutput(this, 4);	return TRUE;
		case 11:	HuxFireOutput(this, 1);	return TRUE;
		case 12:	HuxFireOutput(this, 6);	return TRUE;
		case 15:	HuxFireOutput(this, 5);	return TRUE;
		case 16:	HuxFireOutput(this, 2);	return TRUE;
		default:	return FALSE;
	}
}
// 0x111AE940 [vtable +352, slot 88]
void UHuxleySeqAIAct_RangeAttack::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_WaitingForLanding (GB_WaitingForLanding +0x5A6)
// 0x111AF840 [vtable +344, slot 86]  retn 4
UBOOL UHuxleySeqAIAct_WaitingForLanding::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone)
	{
		return FALSE;
	}
	INT ToDo = HuxDrone_GetGoalState(Drone);
	if (!Drone->GB_WaitingForLanding)
	{
		if (ToDo)
		{
			GLog->Logf(TEXT("UHuxleySeqAIAct_WaitingForLanding to do %d"), ToDo);	// 0x1096BA00
		}
	}
	if (Drone->GB_WaitingForLanding != 3)
	{
		return FALSE;
	}
	HuxFireOutput(this, 0);
	return TRUE;
}
// 0x111AE990 [vtable +352, slot 88]
void UHuxleySeqAIAct_WaitingForLanding::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_Roaming (GB_Roaming +0x5A4)
// 0x111AF8D0 [vtable +344, slot 86]  retn 4   - state 3 -> output 0, 5 -> output 1.
UBOOL UHuxleySeqAIAct_Roaming::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (Drone)
	{
		INT ToDo = HuxDrone_GetGoalState(Drone);
		if (!Drone->GB_Roaming)
		{
			if (ToDo)
			{
				GLog->Logf(TEXT("UHuxleySeqAIAct_Roaming to do %d"), ToDo);		// 0x1096BA00
			}
		}
		if (Drone->GB_Roaming == 3)
		{
			HuxFireOutput(this, 0);
			return TRUE;
		}
		if (Drone->GB_Roaming == 5)
		{
			HuxFireOutput(this, 1);
			return TRUE;
		}
	}
	return FALSE;
}
// 0x111AE9E0 [vtable +352, slot 88]
void UHuxleySeqAIAct_Roaming::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_StakeOut (GB_StakeOut +0x5A8)
// 0x111AF980 [vtable +344, slot 86]  retn 4   - state 3 -> output 0, 0xB -> output 1, 4 -> output 2.
UBOOL UHuxleySeqAIAct_StakeOut::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (Drone)
	{
		INT ToDo = HuxDrone_GetGoalState(Drone);
		if (!Drone->GB_StakeOut)
		{
			if (ToDo)
			{
				GLog->Logf(TEXT("UHuxleySeqAIAct_StakeOut to do %d"), ToDo);	// 0x1096BA00
			}
		}
		switch (Drone->GB_StakeOut)
		{
			case 3:		HuxFireOutput(this, 0);	return TRUE;
			case 4:		HuxFireOutput(this, 2);	return TRUE;
			case 0xB:	HuxFireOutput(this, 1);	return TRUE;
		}
	}
	return FALSE;
}
// 0x111AEA30 [vtable +352, slot 88]
void UHuxleySeqAIAct_StakeOut::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_Startled (GB_Startled +0x5A9)
// 0x111AFA40 [vtable +344, slot 86]  retn 4
UBOOL UHuxleySeqAIAct_Startled::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone)
	{
		return FALSE;
	}
	INT ToDo = HuxDrone_GetGoalState(Drone);
	if (!Drone->GB_Startled)
	{
		if (ToDo)
		{
			GLog->Logf(TEXT("UHuxleySeqAIAct_Startled to do %d"), ToDo);		// 0x1096BA00
		}
	}
	if (Drone->GB_Startled != 3)
	{
		return FALSE;
	}
	HuxFireOutput(this, 0);
	return TRUE;
}
// 0x111AEA80 [vtable +352, slot 88]
void UHuxleySeqAIAct_Startled::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_VehicleCharging (GB_VehicleCharging +0x5A5)
// 0x111AFAD0 [vtable +344, slot 86]  retn 4   - state 3 -> output 0, 0xB -> output 1, 4 -> output 2.
UBOOL UHuxleySeqAIAct_VehicleCharging::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (Drone)
	{
		INT ToDo = HuxDrone_GetGoalState(Drone);
		if (!Drone->GB_VehicleCharging)
		{
			if (ToDo)
			{
				GLog->Logf(TEXT("UHuxleySeqAIAct_VehicleCharging to do %d"), ToDo);	// 0x1096BA00
			}
		}
		switch (Drone->GB_VehicleCharging)
		{
			case 3:		HuxFireOutput(this, 0);	return TRUE;
			case 4:		HuxFireOutput(this, 2);	return TRUE;
			case 0xB:	HuxFireOutput(this, 1);	return TRUE;
		}
	}
	return FALSE;
}
// 0x111AEAD0 [vtable +352, slot 88]
void UHuxleySeqAIAct_VehicleCharging::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_Taunt (GB_Taunt +0x5AA)
// 0x111AEB20 [vtable +344, slot 86]  retn 4   - state 3 -> output 0.
UBOOL UHuxleySeqAIAct_Taunt::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone || Drone->GB_Taunt != 3)
	{
		return FALSE;
	}
	HuxFireOutput(this, 0);
	return TRUE;
}
// 0x111AEB90 [vtable +352, slot 88]
void UHuxleySeqAIAct_Taunt::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_TeamAIAttack (GB_TO_Attack +0x5B0)
// 0x111AECB0 [vtable +344, slot 86]  retn 4   - QUIRK: fires on state 22 (0x16), every other node waits for state 3.
UBOOL UHuxleySeqAIAct_TeamAIAttack::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone || Drone->GB_TO_Attack != 22)
	{
		return FALSE;
	}
	HuxFireOutput(this, 0);
	return TRUE;
}
// 0x111AEC60 [vtable +352, slot 88]
void UHuxleySeqAIAct_TeamAIAttack::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_TeamAIFreelance (GB_TO_Freelance +0x5B2)
// 0x111AED70 [vtable +344, slot 86]  retn 4   - state 3 -> output 0.
UBOOL UHuxleySeqAIAct_TeamAIFreelance::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone || Drone->GB_TO_Freelance != 3)
	{
		return FALSE;
	}
	HuxFireOutput(this, 0);
	return TRUE;
}
// 0x111AED20 [vtable +352, slot 88]
void UHuxleySeqAIAct_TeamAIFreelance::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_TeamAIMove (GB_TO_Move +0x5AF)
// 0x111AEE30 [vtable +344, slot 86]  retn 4   - QUIRK: fires on state 22 (0x16), like TeamAIAttack.
UBOOL UHuxleySeqAIAct_TeamAIMove::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone || Drone->GB_TO_Move != 22)
	{
		return FALSE;
	}
	HuxFireOutput(this, 0);
	return TRUE;
}
// 0x111AEDE0 [vtable +352, slot 88]
void UHuxleySeqAIAct_TeamAIMove::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_TeamAISeeEnemy
// 0x111AEEA0 [vtable +352, slot 88]  (its UpdateOp 0x111AC5F0 just returns 0, defined by HuxleyGap_06)
void UHuxleySeqAIAct_TeamAISeeEnemy::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_FollowPlayer (GB_FollowPlayer +0x5AB)
// 0x111AEF40 [vtable +344, slot 86]  retn 4   - state 3 -> output 0.
UBOOL UHuxleySeqAIAct_FollowPlayer::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone || Drone->GB_FollowPlayer != 3)
	{
		return FALSE;
	}
	HuxFireOutput(this, 0);
	return TRUE;
}
// 0x111AEEF0 [vtable +352, slot 88]
void UHuxleySeqAIAct_FollowPlayer::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAct_RechargeShield (GB_Healing +0x5AC)
// 0x111AF000 [vtable +344, slot 86]  retn 4   - state 3 -> output 0.
UBOOL UHuxleySeqAct_RechargeShield::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone || Drone->GB_Healing != 3)
	{
		return FALSE;
	}
	HuxFireOutput(this, 0);
	return TRUE;
}
// 0x111AEFB0 [vtable +352, slot 88]  (note: HuxDrone_ClearGoalStates does not touch GB_Healing)
void UHuxleySeqAct_RechargeShield::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

// ---- UHuxleySeqAIAct_DamageReaction (GB_DamageReaction +0x5AD)
// 0x111AF0C0 [vtable +344, slot 86]  retn 4   - state 3 -> output 0.
UBOOL UHuxleySeqAIAct_DamageReaction::UpdateOp(FLOAT DeltaTime)
{
	AHuxleyAI_Drone* Drone = eventGetDronController();
	if (!Drone || Drone->GB_DamageReaction != 3)
	{
		return FALSE;
	}
	HuxFireOutput(this, 0);
	return TRUE;
}
// 0x111AF070 [vtable +352, slot 88]  (HuxDrone_ClearGoalStates does not touch GB_DamageReaction either)
void UHuxleySeqAIAct_DamageReaction::DeActivated()
{
	HuxDrone_ClearGoalStates(eventGetDronController());
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_AIFactory
-----------------------------------------------------------------------------*/

// 0x111AEBE0 [UHuxleySeqAct_AIFactory vtable +348, slot 87 = USequenceOp::Activated]
//   With a Factory set: input 0 starts spawning (the same fields the engine's ActorFactory start sets, plus bInitSpawn and
//   CurrentSpawnTime = GWorld time; an unlimited SpawnCount of -1 becomes 9999999), input 1 fires the script event
//   DestroyAllSquadMember. Either way CheckToggle (slot 98, +392) runs afterwards. Input links are read raw (no bounds check).
void UHuxleySeqAct_AIFactory::Activated()
{
	if (Factory)
	{
		FSeqOpInputLink* Inputs = (FSeqOpInputLink*)InputLinks.GetData();
		if (Inputs[0].bHasImpulse)								// *(Data + 12) & 1
		{
			bIsSpawning = TRUE;									// this+0xF8 bit 1
			bInitSpawn = TRUE;									// this+0x144 bit 0
			SpawnedCount = 0;									// this+0x11C
			CurrentSpawnTime = GWorld->GetTimeSeconds();		// this+0x148, 0x10AD2FD0
			if (SpawnCount == -1)								// this+0x110
			{
				SpawnCount = 9999999;
			}
		}
		else if (Inputs[1].bHasImpulse)							// *(Data + 52) & 1
		{
			eventDestroyAllSquadMember();						// 0x111AC800
		}
		CheckToggle();											// vtable +392
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyActorFactorySquadEnemy
-----------------------------------------------------------------------------*/

// 0x123F103C  a private file-scope counter (4 xrefs, all in CreateActor; zero-initialised). NOT the script variable
// SquadInfoIndex (+0xB8), which the native code never touches.
static INT GSquadEnemySpawnIndex = 0;

// 0x111AFB90 [UHuxleyActorFactorySquadEnemy vtable +276, slot 69 = UActorFactory::CreateActor]  retn 0xC
//   Round-robins through the SquadInfo members: wraps the counter when it reaches SquadInfo.Num(), lets the script event
//   GetPawnClassFromDataTable(WorldInfo, Index) load the enemy's table data, sets NewActorClass to the member's
//   CharacterClass (+0x10 of the 20-byte FSSQUADINFO) and creates the actor with UHuxleyActorFactory::CreateActor (0x1115E360).
//   QUIRKS: SquadInfo is indexed raw (an empty SquadInfo crashes on Data+16); the counter is shared by every factory instance.
AActor* UHuxleyActorFactorySquadEnemy::CreateActor(const FVector* const Location, const FRotator* const Rotation, const USeqAct_ActorFactory* const ActorFactoryData)
{
	INT Index = GSquadEnemySpawnIndex;
	if (SquadInfo.Num() == GSquadEnemySpawnIndex)
	{
		Index = 0;
		GSquadEnemySpawnIndex = 0;
	}
	eventGetPawnClassFromDataTable(GWorld->GetWorldInfo(), Index);		// 0x10AD0BF0
	NewActorClass = SquadInfo.GetTypedData()[GSquadEnemySpawnIndex++].CharacterClass;
	return UHuxleyActorFactory::CreateActor(Location, Rotation, ActorFactoryData);	// 0x1115E360
}

/*-----------------------------------------------------------------------------
	Kismet variable labels: USequenceVariable::GetValueStr (slot 92, +368), the text shown on the variable node.
-----------------------------------------------------------------------------*/

// 0x111AFE30
FString UHuxleySeqVar_AIExtFloat::GetValueStr()
{
	return FString(TEXT("Hux.Float"));
}

// 0x111AFF10
FString UHuxleySeqVar_AIExtInt::GetValueStr()
{
	return FString(TEXT("Hux.Int"));
}

// 0x111AFFF0   exe text has a space: "Hux. Ext" (kept; ExtVar below is the same)
FString UHuxleySeqVar_AIBot::GetValueStr()
{
	return FString(TEXT("Hux. Ext"));
}

// 0x111B00D0
FString UHuxleySeqVar_ExtVar::GetValueStr()
{
	return FString(TEXT("Hux. Ext"));
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_AIDistanceCheck
-----------------------------------------------------------------------------*/

// 0x111B0250 (non-virtual; declared by HuxleyAISequence_01.decls, called from its UpdateOp 0x111B26E0 and Activated 0x111B26D0)
//   Kismet "AI Bot" object variable (an AHuxleyBot, or an AHuxleyCharacter whose Controller is one), "LookAt" object variable
//   (an actor) and "Distance" float variable. Hysteresis around the distance: outside -> inside fires output 0 (and sets
//   SeenPlayer), inside -> outside fires output 1, clears SeenPlayer and clears the bot's Focus. Returns TRUE when an output
//   fired, FALSE when nothing changed or a variable is missing. Without any "AI Bot" link it logs and returns TRUE.
//   QUIRKS reproduced: "LookAt" is read without checking that the link has a variable (a missing link crashes), and the
//   bot's Pawn is dereferenced without a null check. Exactly equal distances change nothing.
UBOOL UHuxleySeqAct_AIDistanceCheck::CheckDistance()
{
	TArray<UObject**> BotVars;
	TArray<FLOAT*> DistanceVars;
	TArray<UObject**> LookAtVars;

	GetObjectVars(BotVars, TEXT("AI Bot"));								// 0x10B9EA80
	if (BotVars.Num() > 0)
	{
		AHuxleyBot* Bot = Cast<AHuxleyBot>(*BotVars(0));				// 0x111AF1A0
		GetFloatVars(DistanceVars, TEXT("Distance"));					// 0x10B90530
		if (DistanceVars.Num() > 0)
		{
			FLOAT* Distance = DistanceVars(0);
			GetObjectVars(LookAtVars, TEXT("LookAt"));
			AActor* LookAt = Cast<AActor>(*LookAtVars.GetTypedData()[0]);	// unchecked Data[0], exe quirk
			if (LookAt)
			{
				if (!Bot)
				{
					AHuxleyCharacter* BotCharacter = Cast<AHuxleyCharacter>(*BotVars(0));	// 0x11199FE0
					if (BotCharacter)
					{
						Bot = Cast<AHuxleyBot>(BotCharacter->Controller);					// APawn::Controller +0x1D0
					}
				}
				if (Bot)
				{
					FVector Offset = LookAt->Location - Bot->Pawn->Location;				// Location +0xEC, Bot->Pawn +0x1C4
					FLOAT DistanceToTarget = Offset.Size();									// 0x109F24C0
					if (SeenPlayer)
					{
						if (DistanceToTarget > *Distance)
						{
							goto TargetLeft;
						}
					}
					else
					{
						if (*Distance > DistanceToTarget)
						{
							HuxFireOutput(this, 0);
							SeenPlayer = TRUE;
							return TRUE;
						}
						if (DistanceToTarget > *Distance)
						{
TargetLeft:
							Bot->Focus = NULL;												// AController::Focus +0x200
							HuxFireOutput(this, 1);
							SeenPlayer = FALSE;
							return TRUE;
						}
					}
				}
			}
		}
		return FALSE;
	}

	if (!FName::SafeSuppressed((EName)767))							// 0x12399DD0 && flag 0x1000 test, inlined
	{
		GWarn->Logf((EName)767, TEXT("No Target AI Bot for %s"), *GetName());		// 0x1239AB70
	}
	return TRUE;
}

#endif
