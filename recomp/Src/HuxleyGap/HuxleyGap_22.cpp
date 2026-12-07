// HuxleyGap_22.cpp - unattributed functions idx 1806-1888 of decomp/huxleygap.tags.tsv (0x1124F770 .. 0x11251C00,
// huxleygap.c lines 40072-41825). Original source file of all real code: huxleysequence.cpp (the Huxley Kismet nodes).
//
// 77 of the 83 functions are the IMPLEMENT_CLASS pieces of the Huxley Kismet classes (InitializePrivateStaticClass, slot 0
// HasUniqueStaticConfigName, slot 1 HasParentClassChanged); they are generated and only listed in HuxleyGap_22.NOTES.md.
// The six real functions are below: QuestNPCUsed::ManualRegEvent / Activated, MMONPC::GetObjectRef, NPCUsed::RegisterEvent and
// the CameraActivity UpdateOp / Activated pair. All of them need a declaration the generated header lacks (HuxleyGap_22.decls),
// so they sit inside RECOMP_PENDING_DECLS.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleySeqEvent_QuestNPCUsed
-----------------------------------------------------------------------------*/

// 0x11250EE0  vtable +408 (slot 102, new; the native thunk is 0x11154EC0)  (.uc: native bool ManualRegEvent(Actor Org))
// Registers the event against an NPC supplied by the caller instead of asking the script: stores it as Originator, runs the
// engine registration (direct call to USequenceEvent::RegisterEvent 0x10BAE260, NOT virtual) and tells the script (event Registered).
UBOOL UHuxleySeqEvent_QuestNPCUsed::ManualRegEvent(AActor* Org)
{
	Originator = Org;
	UBOOL bResult = USeqEvent_Used::RegisterEvent();		// 0x10BAE260 (USequenceEvent::RegisterEvent)
	eventRegistered();
	return bResult;
}

// 0x11250F30  vtable +348 (slot 87) = USequenceOp::Activated
// Calls an empty base Activated (nullsub_503; USeqEvent_Used / USequenceEvent add nothing here) and, when the event has an
// Originator, runs the script event ToggleQuestNPC.
void UHuxleySeqEvent_QuestNPCUsed::Activated()
{
	USeqEvent_Used::Activated();							// nullsub_503, empty
	if (Originator != NULL)
	{
		eventToggleQuestNPC();
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqVar_MMONPC
-----------------------------------------------------------------------------*/

// 0x112517C0  vtable +364 (slot 91) = USequenceVariable::GetObjectRef
// Runs the script event GetTargetNPC and DISCARDS its return value (the exe passes a zeroed local as the result buffer);
// whatever the script wants to publish has to go through ObjValue itself. Returns &ObjValue (this+0x94). The Idx argument is unused.
UObject** UHuxleySeqVar_MMONPC::GetObjectRef(INT Idx)
{
	eventGetTargetNPC();
	return &ObjValue;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqEvent_NPCUsed
-----------------------------------------------------------------------------*/

// 0x11251830  vtable +392 (slot 98) = USequenceEvent::RegisterEvent
// Same shape as QuestNPCUsed::RegisterEvent (0x11253FE0) but the originator comes from the class's own virtual GetOriginator
// (slot 102, +408): the exe calls vtable[+0x198] and stores the result at Originator (+0xD0) with no logging and no
// GeneratedEvents registration here (GetOriginator does the lookup).
UBOOL UHuxleySeqEvent_NPCUsed::RegisterEvent()
{
	Originator = GetOriginator();
	UBOOL bResult = USeqEvent_Used::RegisterEvent();		// 0x10BAE260 (USequenceEvent::RegisterEvent)
	eventRegistered();
	return bResult;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_CameraActivity
-----------------------------------------------------------------------------*/

// 0x112519E0  vtable +348 (slot 87) = USequenceOp::Activated
// Input 0 starts the timer (RemainingTime = Duration), input 1 stops it (RemainingTime = 0). EXE QUIRK: reads InputLinks raw,
// with no bounds check against InputLinks.Num() (element stride 40, bHasImpulse = bit 0 at +12). 64BIT: stride is 3240's 32-bit size.
// Then stamps LastUpdateTime and chains to USeqAct_Latent::Activated (0x10BAF6E0, not declared in the 490 headers).
void UHuxleySeqAct_CameraActivity::Activated()
{
	FSeqOpInputLink* Links = (FSeqOpInputLink*)InputLinks.GetData();
	if (Links[0].bHasImpulse)
	{
		RemainingTime = Duration;
	}
	else if (Links[1].bHasImpulse)
	{
		RemainingTime = 0.f;
	}
	LastUpdateTime = GWorld->GetWorldInfo()->TimeSeconds;	// WorldInfo +0x2D8
	USeqAct_Latent::Activated();							// 0x10BAF6E0
}

// 0x11251A30  vtable +344 (slot 86) = USequenceOp::UpdateOp  retn 4
// Counts RemainingTime down by the frame time (not on a frame where LastUpdateTime == TimeSeconds, i.e. the activation frame;
// the decrement is done in double and stored as float). While time is left it runs USeqAct_Latent::UpdateOp (0x10B89150) and
// returns its result. At zero it raises output link 0 (unchecked raw index, honouring bDisabled / bDisabledPIE the way the
// inlined FSeqOpOutputLink activation does), fires the script event StopCapture and finishes the latent op (returns TRUE).
UBOOL UHuxleySeqAct_CameraActivity::UpdateOp(FLOAT DeltaTime)
{
	if (GWorld->GetWorldInfo()->TimeSeconds == LastUpdateTime ||
		((RemainingTime = (FLOAT)((DOUBLE)RemainingTime - (DOUBLE)DeltaTime)) > 0.f))
	{
		return USeqAct_Latent::UpdateOp(DeltaTime);			// 0x10B89150
	}

	FSeqOpOutputLink* Link = (FSeqOpOutputLink*)OutputLinks.GetData();	// 64BIT: 52-byte stride, element 0 unchecked
	if (!Link->bDisabled && (!Link->bDisabledPIE || !GIsEditor))
	{
		Link->bHasImpulse = TRUE;
	}
	eventStopCapture();
	return TRUE;
}

#endif // RECOMP_PENDING_DECLS
