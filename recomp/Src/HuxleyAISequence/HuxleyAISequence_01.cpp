// HuxleyAISequence_01.cpp - huxleyaisequence.cpp reconstruction, slice 01 (functions idx 1-30 of
// huxleyaisequence.tags.tsv, 0x111B22D0 - 0x111B49B0, huxleyaisequence.c lines 1-1936).
// See HuxleyAISequence_01.NOTES.md for the 30-function table.
//
// 30 functions: 21 are generated (IMPLEMENT_CLASS pieces, Cast<> templates, struct copy constructors, TArray
// instantiations, deleting destructors) and only listed in the NOTES; 9 are real source and are below:
//   UHuxleySeqAct_AIDistanceCheck::UpdateOp / Activated, UHuxleySeqAct_SquadFactory::UpdateDynamicLinks,
//   UHuxleySeqAct_AIFactory::UpdateDynamicLinks, UHuxleySeqAIAct_Group's output-link resizer,
//   UHuxleySeqAct_AIProxy::Activated and its variable-link helper, UHuxleySeqAct_AIFreezeEx::Activated and
//   UHuxleySeqAct_NPCFollowState::DeActivated (empty).
//
// Slot numbers (proven by the vtables of USequenceAction / USeqAct_Latent in vtables.tsv, and by the engine's own
// order in USequenceOp): +344 slot 86 UpdateOp, +348 slot 87 Activated, +352 slot 88 DeActivated,
// +368 slot 92 UpdateDynamicLinks. Slot 91/92 of USequenceAction are two empty virtuals (0x10B7DC20/0x10B7DC30).
//
// Cast<> instantiations of the exe used here (all generated, class checks walk the SuperStruct chain):
//   0x111B3200 Cast<UHuxleySeqVar_ExtVar>   0x111B3260 Cast<UHuxleySeqVar_AIExtInt>   0x111B32C0 Cast<UHuxleySeqVar_AIExtFloat>
//   0x10AE6FF0 Cast<USequenceOp>   0x111AF200 Cast<AHuxleyAI>   0x111AF140 Cast<AHuxleyAI_Drone>   0x11199FE0 Cast<AHuxleyCharacter>
//   0x1115FF20 Cast<AHuxleyVehicle> (inlined in 0x111B40E0, class global dword_123F1224)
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
	UHuxleySeqAct_AIDistanceCheck
-----------------------------------------------------------------------------*/

// 0x111B26E0 [UHuxleySeqAct_AIDistanceCheck vtable +344, slot 86 = USequenceOp::UpdateOp]  retn 4
//   Runs the latent base update (USeqAct_Latent::UpdateOp 0x10B89150) and DISCARDS its result; the distance test
//   decides whether the op is finished.
UBOOL UHuxleySeqAct_AIDistanceCheck::UpdateOp(FLOAT DeltaTime)
{
	USeqAct_Latent::UpdateOp(DeltaTime);				// 0x10B89150, result unused
	return CheckDistance();								// 0x111B0250
}

// 0x111B26D0 [vtable +348, slot 87 = USequenceOp::Activated]
//   USeqAct_Latent has its own Activated in 3240 (0x10BAF6E0); the 490 headers do not declare it, so this qualified
//   call resolves to USequenceAction::Activated in the compile check.
void UHuxleySeqAct_AIDistanceCheck::Activated()
{
	USeqAct_Latent::Activated();						// 0x10BAF6E0
	CheckDistance();									// 0x111B0250, result unused
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_SquadFactory
-----------------------------------------------------------------------------*/

// 0x111B2A10 [UHuxleySeqAct_SquadFactory vtable +368, slot 92 = USequenceOp::UpdateDynamicLinks]
//   Only does anything while Factory is set. SpawnCount is taken straight from the factory object (an unchecked read of
//   the UHuxleyActorFactorySquadEnemy::SquadInfo count, +0x90), the output links are resized to SpawnCount + 2 (finished/
//   aborted stay in front) with "Member N" descriptions, and a hidden "Member N" object variable link exists per member.
//   There is NO Super call, and unlike the engine's ActorFactoryEx the final clean-up loop starts at link 0.
void UHuxleySeqAct_SquadFactory::UpdateDynamicLinks()
{
	if (Factory)
	{
		SpawnCount = ((UHuxleyActorFactorySquadEnemy*)Factory)->SquadInfo.Num();		// 0x111B2A10: *(Factory + 0x90)
		INT OutputLinksDelta = OutputLinks.Num() - (SpawnCount + 2);
		if (OutputLinksDelta > 0)
		{
			OutputLinks.Remove(SpawnCount + 2, OutputLinksDelta);						// 0x10AEA870
		}
		else if (OutputLinksDelta < 0)
		{
			OutputLinks.AddZeroed(-OutputLinksDelta);									// 0x10B823D0
			for (INT Idx = 2; Idx < SpawnCount + 2; Idx++)
			{
				OutputLinks(Idx).LinkDesc = FString::Printf(TEXT("Member %d"), Idx - 1);
			}
		}

		TArray<INT> ValidLinkIndices;
		for (INT Idx = 0; Idx < SpawnCount; Idx++)
		{
			FString LinkDesc = FString::Printf(TEXT("Member %d"), Idx + 1);
			UBOOL bFoundLink = FALSE;
			for (INT VarIdx = 0; VarIdx < VariableLinks.Num() && !bFoundLink; VarIdx++)
			{
				if (VariableLinks(VarIdx).LinkDesc == LinkDesc)
				{
					ValidLinkIndices.AddItem(VarIdx);
					bFoundLink = TRUE;
				}
			}
			if (!bFoundLink)
			{
				INT VarIdx = VariableLinks.AddZeroed();
				VariableLinks(VarIdx).LinkDesc = LinkDesc;
				VariableLinks(VarIdx).ExpectedType = USeqVar_Object::StaticClass();
				VariableLinks(VarIdx).MinVars = 0;
				VariableLinks(VarIdx).MaxVars = 255;
				VariableLinks(VarIdx).bWriteable = TRUE;
				ValidLinkIndices.AddItem(VarIdx);
			}
		}

		// drop every unnamed (non-property) link that was not just matched; walks from link 0, no predefined-link skip
		for (INT Idx = 0; Idx < VariableLinks.Num(); Idx++)
		{
			if (VariableLinks(Idx).PropertyName == NAME_None && !ValidLinkIndices.ContainsItem(Idx))
			{
				VariableLinks.Remove(Idx--, 1);											// 0x10AEAB20
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_AIFactory
-----------------------------------------------------------------------------*/

// 0x111B2DD0 [UHuxleySeqAct_AIFactory vtable +368, slot 92 = USequenceOp::UpdateDynamicLinks]
//   Same job as SquadFactory's, but the count is MaxAlive (+0x128) and the link descriptions are "Spawned N".
//   SpawnCount (+0x110) is NOT written here. No Super call, no Factory test, clean-up loop from link 0.
void UHuxleySeqAct_AIFactory::UpdateDynamicLinks()
{
	INT OutputLinksDelta = OutputLinks.Num() - MaxAlive - 2;
	if (OutputLinksDelta > 0)
	{
		OutputLinks.Remove(MaxAlive + 2, OutputLinksDelta);								// 0x10AEA870
	}
	else if (OutputLinksDelta < 0)
	{
		OutputLinks.AddZeroed(2 - (OutputLinks.Num() - MaxAlive));						// 0x10902410 (FArray::Add 52, 8) + memset
		for (INT Idx = 2; Idx < MaxAlive + 2; Idx++)
		{
			OutputLinks(Idx).LinkDesc = FString::Printf(TEXT("Spawned %d"), Idx - 1);
		}
	}

	TArray<INT> ValidLinkIndices;
	for (INT Idx = 0; Idx < MaxAlive; Idx++)
	{
		FString LinkDesc = FString::Printf(TEXT("Spawned %d"), Idx + 1);
		UBOOL bFoundLink = FALSE;
		for (INT VarIdx = 0; VarIdx < VariableLinks.Num() && !bFoundLink; VarIdx++)
		{
			if (VariableLinks(VarIdx).LinkDesc == LinkDesc)
			{
				ValidLinkIndices.AddItem(VarIdx);
				bFoundLink = TRUE;
			}
		}
		if (!bFoundLink)
		{
			INT VarIdx = VariableLinks.AddZeroed();
			VariableLinks(VarIdx).LinkDesc = LinkDesc;
			VariableLinks(VarIdx).ExpectedType = USeqVar_Object::StaticClass();
			VariableLinks(VarIdx).MinVars = 0;
			VariableLinks(VarIdx).MaxVars = 255;
			VariableLinks(VarIdx).bWriteable = TRUE;
			ValidLinkIndices.AddItem(VarIdx);
		}
	}

	for (INT Idx = 0; Idx < VariableLinks.Num(); Idx++)
	{
		if (VariableLinks(Idx).PropertyName == NAME_None && !ValidLinkIndices.ContainsItem(Idx))
		{
			VariableLinks.Remove(Idx--, 1);												// 0x10AEAB20
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAIAct_Group
-----------------------------------------------------------------------------*/

// 0x111B28D0 [non-virtual; thiscall with the owner in ecx, one INT argument]
//   Resizes the output links to NumResults. The only caller is UHuxleySeqAI_FinishGroup::UpdateDynamicLinks (0x111BC200),
//   which invokes it on its parent group (the object it gets with Cast<UHuxleySeqAIAct_Group>(GroupParentSequence),
//   0x110EA290) and passes its own ResultCount. When the array has to grow, links 1..NumResults-1 (ALL of them, also the
//   old ones) are renamed "Result 2".."Result NumResults"; shrinking just removes the tail. The name is a guess.
void UHuxleySeqAIAct_Group::UpdateResultLinks(INT NumResults)
{
	INT OutputLinksDelta = OutputLinks.Num() - NumResults;
	if (OutputLinksDelta > 0)
	{
		OutputLinks.Remove(NumResults, OutputLinksDelta);								// 0x10AEA870
	}
	else if (OutputLinksDelta < 0)
	{
		OutputLinks.AddZeroed(NumResults - OutputLinks.Num());							// 0x10902410 + memset
		for (INT Idx = 1; Idx < NumResults; Idx++)
		{
			OutputLinks(Idx).LinkDesc = FString::Printf(TEXT("Result %d"), Idx + 1);
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_AIProxy
-----------------------------------------------------------------------------*/

// 0x111B3820 [UHuxleySeqAct_AIProxy vtable +348, slot 87 = USequenceOp::Activated]
//   Splices the proxy's own variables into the Kismet sequence of the AI it stands in for: every "external variable"
//   object of that AI's sequence (HuxleySeqVar_ExtVar = object, AIExtInt, AIExtFloat) that an op of the sequence links
//   to is removed from that op's variable link and replaced by the proxy's linked variables whose link description
//   equals the external variable's VariableLabel.
void UHuxleySeqAct_AIProxy::Activated()
{
	USequenceAction::Activated();														// 0x10BAF150
	if (AIProxyCharacter == NULL)
	{
		appMsgf(AMT_OK, TEXT("Useless AI Proxy sequence in Kismet. Please delete it."));	// 0x1097D8F0
		DeActivated();																	// vtable +352 (slot 88); its return is the function's return
		return;
	}

	AHuxleyAI* AI = Cast<AHuxleyAI>(AIProxyCharacter->Controller);						// 0x111AF200
	if (AI == NULL)
	{
		return;
	}
	USequence* AISequence = AI->AISequenceInstance;										// +0x2E8
	if (AISequence == NULL)
	{
		return;
	}

	for (INT ObjIdx = 0; ObjIdx < AISequence->SequenceObjects.Num(); ObjIdx++)
	{
		UObject* Obj = AISequence->SequenceObjects(ObjIdx);
		UHuxleySeqVar_ExtVar* ExtVar = Cast<UHuxleySeqVar_ExtVar>(Obj);				// 0x111B3200
		UHuxleySeqVar_AIExtInt* ExtInt = Cast<UHuxleySeqVar_AIExtInt>(Obj);			// 0x111B3260
		UHuxleySeqVar_AIExtFloat* ExtFloat = Cast<UHuxleySeqVar_AIExtFloat>(Obj);		// 0x111B32C0
		if (ExtVar == NULL && ExtInt == NULL && ExtFloat == NULL)
		{
			continue;
		}

		for (INT OpIdx = 0; OpIdx < AISequence->SequenceObjects.Num(); OpIdx++)
		{
			USequenceOp* Op = Cast<USequenceOp>(AISequence->SequenceObjects(OpIdx));	// 0x10AE6FF0
			if (Op == NULL || Op->VariableLinks.Num() <= 0)
			{
				continue;
			}

			for (INT LinkIdx = 0; LinkIdx < Op->VariableLinks.Num(); LinkIdx++)
			{
				FSeqVarLink& OpLink = Op->VariableLinks(LinkIdx);

				if (ExtVar)
				{
					USequenceVariable* Var = ExtVar;
					INT FoundIdx;
					if (OpLink.LinkedVariables.FindItem(Var, FoundIdx))
					{
						OpLink.LinkedVariables.Remove(FoundIdx, 1);						// 0x10AE6800
						for (INT ProxyIdx = 0; ProxyIdx < VariableLinks.Num(); ProxyIdx++)
						{
							FSeqVarLink& ProxyLink = VariableLinks(ProxyIdx);
							if (ProxyLink.LinkDesc == ExtVar->VariableLabel)			// _wcsicmp
							{
								for (INT VarIdx = 0; VarIdx < ProxyLink.LinkedVariables.Num(); VarIdx++)
								{
									OpLink.LinkedVariables.AddUniqueItem(ProxyLink.LinkedVariables(VarIdx));	// open-coded in the exe
								}
							}
						}
					}
				}
				else if (ExtInt)
				{
					USequenceVariable* Var = ExtInt;
					INT FoundIdx;
					if (OpLink.LinkedVariables.FindItem(Var, FoundIdx))					// 0x10B7FB90
					{
						OpLink.LinkedVariables.Remove(FoundIdx, 1);						// 0x10AE6800
						for (INT ProxyIdx = 0; ProxyIdx < VariableLinks.Num(); ProxyIdx++)
						{
							FSeqVarLink& ProxyLink = VariableLinks(ProxyIdx);
							if (ProxyLink.LinkDesc == ExtInt->VariableLabel)
							{
								// EXE QUIRK: only the FIRST linked variable of the proxy's link is copied, and it is read without a
								// bounds check (an empty LinkedVariables array dereferences a NULL Data pointer).
								OpLink.LinkedVariables.AddUniqueItem(((USequenceVariable**)ProxyLink.LinkedVariables.GetData())[0]);	// 0x10B85D40
							}
						}
					}
				}
				else
				{
					USequenceVariable* Var = ExtFloat;
					INT FoundIdx;
					if (OpLink.LinkedVariables.FindItem(Var, FoundIdx))					// 0x10B7FB90
					{
						OpLink.LinkedVariables.Remove(FoundIdx, 1);						// 0x10AE6800
						for (INT ProxyIdx = 0; ProxyIdx < VariableLinks.Num(); ProxyIdx++)
						{
							FSeqVarLink& ProxyLink = VariableLinks(ProxyIdx);
							if (ProxyLink.LinkDesc == ExtFloat->VariableLabel)
							{
								// same quirk as the AIExtInt branch
								OpLink.LinkedVariables.AddUniqueItem(((USequenceVariable**)ProxyLink.LinkedVariables.GetData())[0]);	// 0x10B85D40
							}
						}
					}
				}
			}
		}
	}
}

// 0x111B3CA0 [non-virtual; thiscall with the proxy in ecx (the decompiler also shows esi), one stack argument]
//   Adds one variable link to this proxy for every external-variable object (ExtVar / AIExtInt / AIExtFloat) found in
//   the given AI sequence: LinkDesc = the variable's VariableLabel, ExpectedType = SeqVar_Object / SeqVar_Int /
//   SeqVar_Float, MinVars 0, MaxVars 255, writeable. Not hidden (unlike the engine's AIFactory links).
//   Only caller: the editor routine 0x11A84FC0, right after it creates a new AI Proxy op for a character (the proxy is
//   its `this` and the character's AI sequence the argument). Owner and name are guesses (owner from the call site).
void UHuxleySeqAct_AIProxy::AddExternalVariableLinks(USequence* AISequence)
{
	for (INT ObjIdx = 0; ObjIdx < AISequence->SequenceObjects.Num(); ObjIdx++)
	{
		UObject* Obj = AISequence->SequenceObjects(ObjIdx);
		UHuxleySeqVar_ExtVar* ExtVar = Cast<UHuxleySeqVar_ExtVar>(Obj);				// 0x111B3200
		UHuxleySeqVar_AIExtInt* ExtInt = Cast<UHuxleySeqVar_AIExtInt>(Obj);			// 0x111B3260
		UHuxleySeqVar_AIExtFloat* ExtFloat = Cast<UHuxleySeqVar_AIExtFloat>(Obj);		// 0x111B32C0
		if (ExtVar == NULL && ExtInt == NULL && ExtFloat == NULL)
		{
			continue;
		}

		INT LinkIdx = VariableLinks.AddZeroed();										// 0x10902410 + memset 64
		FSeqVarLink& Link = VariableLinks(LinkIdx);
		Link.MinVars = 0;
		Link.MaxVars = 255;
		Link.bWriteable = TRUE;
		if (ExtVar)
		{
			Link.LinkDesc = ExtVar->VariableLabel;
			Link.ExpectedType = USeqVar_Object::StaticClass();							// dword_123DBD20
		}
		else if (ExtInt)
		{
			Link.LinkDesc = ExtInt->VariableLabel;										// 0x10B84700 (FString::operator=)
			Link.ExpectedType = USeqVar_Int::StaticClass();								// dword_123DBD14
		}
		else if (ExtFloat)
		{
			Link.LinkDesc = ExtFloat->VariableLabel;
			Link.ExpectedType = USeqVar_Float::StaticClass();							// dword_123DBD10
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_AIFreezeEx
-----------------------------------------------------------------------------*/

// Freeze/unfreeze one drone controller (inlined three times in 0x111B40E0). Input link 0 freezes, input link 1 unfreezes;
// the drone's bAutoFreeze (+0x600 bit 7) is set from the op's AutoFreeze in every case.
static void HxAIFreezeEx_Apply(UHuxleySeqAct_AIFreezeEx* Op, AHuxleyAI_Drone* Drone)
{
	if (Op->InputLinks(0).bHasImpulse)
	{
		Drone->eventAISequenceFreeze(TRUE);
	}
	else if (Op->InputLinks(1).bHasImpulse)
	{
		Drone->eventAISequenceFreeze(FALSE);
	}
	Drone->bAutoFreeze = Op->AutoFreeze;
}

// 0x111B40E0 [UHuxleySeqAct_AIFreezeEx vtable +348, slot 87 = USequenceOp::Activated]
//   For each object linked to the "AI Bot" variable link: (1) if it is a vehicle, the controller of its FIRST seat's pawn,
//   (2) then the object itself: if it is a character its controller, else the object, each as a HuxleyAI_Drone.
//   EXE QUIRKS: the seat array element 0 and its SeatPawn are used without any check, and the seat is copied by value
//   (FVehicleSeat copy constructor 0x111B3470, destructor 0x111B2240). Does not call Super::Activated.
void UHuxleySeqAct_AIFreezeEx::Activated()
{
	TArray<UObject**> ObjVars;
	GetObjectVars(ObjVars, TEXT("AI Bot"));											// 0x10B9EA80
	for (INT Idx = 0; Idx < ObjVars.Num(); Idx++)
	{
		AHuxleyVehicle* Vehicle = Cast<AHuxleyVehicle>(*ObjVars(Idx));				// 0x1115FF20 inlined
		if (Vehicle)
		{
			FVehicleSeat Seat = ((FVehicleSeat*)Vehicle->Seats.GetData())[0];			// Seats +0x67C
			AHuxleyAI_Drone* SeatDrone = Cast<AHuxleyAI_Drone>(Seat.SeatPawn->Controller);	// 0x111AF140; Controller +0x1D0
			if (SeatDrone)
			{
				HxAIFreezeEx_Apply(this, SeatDrone);
			}
		}

		UObject* Obj = *ObjVars(Idx);
		AHuxleyCharacter* Character = Cast<AHuxleyCharacter>(Obj);						// 0x11199FE0 inlined (class global dword_123F1324)
		AHuxleyAI_Drone* Drone = Character ? Cast<AHuxleyAI_Drone>(Character->Controller) : Cast<AHuxleyAI_Drone>(Obj);	// 0x111AF140
		if (Drone)
		{
			HxAIFreezeEx_Apply(this, Drone);
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_NPCFollowState
-----------------------------------------------------------------------------*/

// 0x111B4580 [vtable +352, slot 88 = USequenceOp::DeActivated] empty override (nullsub_1192): the base DeActivated, which
// activates the output links, is deliberately NOT run for this op.
void UHuxleySeqAct_NPCFollowState::DeActivated()
{
}

#endif // RECOMP_PENDING_DECLS
