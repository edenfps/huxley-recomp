// HuxleyGap_23.cpp - unattributed functions idx 1889-1948 of decomp/huxleygap.tags.tsv (0x11251C10 .. 0x1126E770,
// huxleygap.c lines 41826-43623). The tails of huxleysequence.cpp (Kismet nodes: PlayMovie, IsMoviePlaying, StartAnimation,
// MMOPlayer variable, Kill / QuestAccept / NPCUsed events, OpenTradeMenu, QuestSequenceProxy), two huxleyanimnodes.cpp
// leftovers (BlendAnimsByDirection, TurnInPlace) and the autotest.cpp pieces (UUnitTestCase, two commandlet static
// constructors). Of 60 functions about half are compiler-generated (IMPLEMENT_CLASS pieces, Cast<> templates, deleting dtors,
// event wrappers); they are only listed in HuxleyGap_23.NOTES.md.
//
// Everything that needs a declaration the generated headers do not have yet (HuxleyGap_23.decls) is inside
// RECOMP_PENDING_DECLS.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// Raw, unchecked output-link impulse as the exe does it. 64BIT: 52-byte FSeqOpOutputLink stride, bHasImpulse = bit 0 at +24.
static FORCEINLINE void HuxSetOutputImpulse(USequenceOp* Op, INT LinkIndex, UBOOL bImpulse)
{
	((FSeqOpOutputLink*)Op->OutputLinks.GetData())[LinkIndex].bHasImpulse = bImpulse;
}

// The exe empties the node arrays with "ArrayNum = 0" (3240 TArray::Reset): the memory is kept. Remove(0, Num) does the same.
template<class T>
static FORCEINLINE void HuxReset(TArray<T>& Array)
{
	if (Array.Num() > 0)
	{
		Array.Remove(0, Array.Num());
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqCond_IsMoviePlaying   (huxleysequence.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x11251DB0 [vtable +348, slot 87 = USequenceOp::Activated]  retn 0
//   Fires output 0 while the full screen movie player reports a movie playing, output 1 otherwise (also when there is no
//   player). The movie name argument is NULL (any movie). The output index is not bounds checked (raw OutputLinks.Data).
//   GFullScreenMovie = global 0x123994F8; the exe calls it through vtable +40, which is GameThreadIsMoviePlaying in the
//   reference declaration order (FTickableObject/FViewportClient bases first) - the call at +36 below is IsMovieFinished.
void UHuxleySeqCond_IsMoviePlaying::Activated()
{
	if (GFullScreenMovie && GFullScreenMovie->GameThreadIsMoviePlaying(NULL))		// vtable +40
	{
		HuxSetOutputImpulse(this, 0, TRUE);		// *(Data + 24) |= 1
	}
	else
	{
		HuxSetOutputImpulse(this, 1, TRUE);		// *(Data + 76) |= 1
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_PlayMovie   (huxleysequence.cpp)
-----------------------------------------------------------------------------*/

// 0x11252760 [vtable +348, slot 87 = Activated]  retn 0
//   Starts the movie (movie mode 0, StartFrame 0), then runs the latent base Activated (0x10BAF6E0) and clears bAborted
//   (USeqAct_Latent +0xF4 bit 0). The name passed is the FName's table string (name entry + 16), ignoring Number.
void UHuxleySeqAct_PlayMovie::Activated()
{
	if (GFullScreenMovie)
	{
		GFullScreenMovie->GameThreadPlayMovie((EMovieMode)0, *MovieName.ToString(), 0);		// vtable +24; ToString adds "_N" when Number != 0 (the exe ignores Number)
	}
	USeqAct_Latent::Activated();		// 0x10BAF6E0
	bAborted = FALSE;
}

// 0x112527A0 [vtable +344, slot 86 = UpdateOp]  retn 4
//   Done when the movie player says that movie is finished; without a player it reports bAborted. The float argument is unused.
UBOOL UHuxleySeqAct_PlayMovie::UpdateOp(FLOAT DeltaTime)
{
	if (GFullScreenMovie)
	{
		return GFullScreenMovie->GameThreadIsMovieFinished(*MovieName.ToString());		// vtable +36
	}
	return bAborted;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_StartAnimation   (huxleysequence.cpp)
-----------------------------------------------------------------------------*/

// 0x112520B0 [vtable +352, slot 88 = USequenceOp::DeActivated]  retn 0
//   Runs the base DeActivated (0x10B81AC0 = USeqAct_Latent::DeActivated: output link 1 when aborted and Num>1, else link 0,
//   then clears bAborted) only for a non-latent node (bLatent clear, +0x110 bit 0), then always raises the
//   script event SetPawnPhsicsFalling (sic, the script's spelling; generated wrapper, FindFunctionChecked + ProcessEvent).
void UHuxleySeqAct_StartAnimation::DeActivated()
{
	if (!bLatent)
	{
		USeqAct_Latent::DeActivated();		// PORT3240: retail 0x112520BD -> 0x10B81AC0 is USeqAct_Latent::DeActivated (was USequenceOp::DeActivated)
	}
	eventSetPawnPhsicsFalling();
}

/*-----------------------------------------------------------------------------
	UHuxleySeqVar_MMOPlayer   (huxleysequence.cpp)
-----------------------------------------------------------------------------*/

// 0x112520F0 [vtable +380, slot 95 = USequenceVariable::PopulateValue (op member -> variable)]  retn 0Ch
//   An int property (or an array of ints, first element) feeds PID (+0xAC); anything else goes to the base (0x10B9F340).
void UHuxleySeqVar_MMOPlayer::PopulateValue(USequenceOp* Op, UProperty* Property, FSeqVarLink& VarLink)
{
	if (Op && Property)
	{
		if (Property->IsA(UIntProperty::StaticClass()))		// 0x10A0B0D0 = UIntProperty class
		{
			PID = *(INT*)((BYTE*)Op + Property->Offset);
		}
		else if (Property->IsA(UArrayProperty::StaticClass()) &&		// 0x109689F0
			((UArrayProperty*)Property)->Inner->IsA(UIntProperty::StaticClass()))		// 0x1094B5F0
		{
			FArray* Array = (FArray*)((BYTE*)Op + Property->Offset);
			if (Array->Num() > 0)
			{
				PID = *(INT*)Array->GetData();
			}
		}
		else
		{
			Super::PopulateValue(Op, Property, VarLink);		// 0x10B9F340
		}
	}
}

// 0x112527E0 [vtable +376, slot 94 = PublishValue (variable -> op member)]  retn 0Ch
//   Writes GetPID() (virtual +392, evaluated first) into an int property, or replaces an int array by a one-element array;
//   other property types go to the base (0x10B9EFA0).
void UHuxleySeqVar_MMOPlayer::PublishValue(USequenceOp* Op, UProperty* Property, FSeqVarLink& VarLink)
{
	if (Op && Property)
	{
		INT Value = GetPID();		// vtable +392
		if (Property->IsA(UIntProperty::StaticClass()))
		{
			*(INT*)((BYTE*)Op + Property->Offset) = Value;
		}
		else if (Property->IsA(UArrayProperty::StaticClass()) &&
			((UArrayProperty*)Property)->Inner->IsA(UIntProperty::StaticClass()))
		{
			FArray* Array = (FArray*)((BYTE*)Op + Property->Offset);
			const INT ElementSize = ((UArrayProperty*)Property)->Inner->ElementSize;		// +0x50
			Array->Empty(ElementSize, 8, 1);		// 0x109024B0 (alignment 8, slack 1)
			Array->AddZeroed(1, ElementSize, 8);		// 0x1091A6F0
			*(INT*)Array->GetData() = Value;
		}
		else
		{
			Super::PublishValue(Op, Property, VarLink);		// 0x10B9EFA0
		}
	}
}

// 0x112528C0 [vtable +392, slot 98, new = GetPID (declared in HuxleyGame_08.decls; thunk 0x11154FF0)]  retn 0
//   Resolves the object reference first (GetObjectRef(0), vtable +364, result unused). While PID is 0 it is looked up from the
//   referenced player controller's replication info (AHuxleyMultiPlayerReplicationInfo.nPID +0x2BC) and cached.
INT UHuxleySeqVar_MMOPlayer::GetPID()
{
	GetObjectRef(0);		// vtable +364 (slot 91), result discarded
	if (PID)
	{
		return PID;
	}
	APlayerController* PC = Cast<APlayerController>(ObjValue);		// 0x10AC12C0, ObjValue = USeqVar_Object +0x94
	if (!PC)
	{
		return PID;
	}
	AHuxleyMultiPlayerReplicationInfo* PRI = Cast<AHuxleyMultiPlayerReplicationInfo>(PC->PlayerReplicationInfo);		// 0x112522E0
	if (!PRI)
	{
		return PID;
	}
	PID = PRI->nPID;
	return PID;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqEvent_QuestAccept   (huxleysequence.cpp)
-----------------------------------------------------------------------------*/

// 0x112521B0 [vtable +404, slot 101, NEW: a 4-argument CheckActivate, see the .decls note]  retn 10h
//   Base CheckActivate (0x10BAE840, bPushTop = 0), then, for an enabled event that really fired for an instigator, output 0
//   carries bQuestAccept and output 1 the opposite (only bit 0 of each link's flag word is touched, no bounds check).
UBOOL UHuxleySeqEvent_QuestAccept::CheckActivate(AActor* InOriginator, AActor* InInstigator, UBOOL bTest, TArray<INT>* ActivateIndices)
{
	UBOOL bResult = USequenceEvent::CheckActivate(InOriginator, InInstigator, bTest, ActivateIndices, FALSE);		// 0x10BAE840
	if (bResult && bEnabled && !bTest && InInstigator)
	{
		HuxSetOutputImpulse(this, 0, bQuestAccept);
		HuxSetOutputImpulse(this, 1, !bQuestAccept);
	}
	return bResult;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqEvent_Kill   (huxleysequence.cpp)
-----------------------------------------------------------------------------*/

// 0x112525A0 [vtable +404, slot 101, NEW 4-argument CheckActivate]  retn 10h
//   After the base CheckActivate (0x10BAE840): the originator (Cast<APawn> 0x10B5B0F0) is written into every "Victim" object
//   variable; the instigator's controller (Cast<AController> 0x10B811A0) gives the killer: the script event
//   GetKillerPawnFromPRI(controller's PlayerReplicationInfo), else the controller's own Pawn, written into every "Killer"
//   variable (NULL when neither). EXE QUIRK kept: a non-controller instigator crashes here (the Cast result is used unchecked).
UBOOL UHuxleySeqEvent_Kill::CheckActivate(AActor* InOriginator, AActor* InInstigator, UBOOL bTest, TArray<INT>* ActivateIndices)
{
	UBOOL bResult = USequenceEvent::CheckActivate(InOriginator, InInstigator, bTest, ActivateIndices, FALSE);		// 0x10BAE840
	if (bResult && bEnabled && !bTest)
	{
		APawn* Victim = Cast<APawn>(InOriginator);
		if (Victim)
		{
			TArray<UObject**> VictimVars;
			GetObjectVars(VictimVars, TEXT("Victim"));		// 0x10B9EA80
			for (INT VarIndex = 0; VarIndex < VictimVars.Num(); VarIndex++)
			{
				*VictimVars(VarIndex) = Victim;
			}
		}
		if (InInstigator)
		{
			AController* Controller = Cast<AController>(InInstigator);
			APawn* Killer = eventGetKillerPawnFromPRI(Controller->PlayerReplicationInfo);		// 0x1124F090 generated wrapper; +0x1C8
			if (!Killer)
			{
				Killer = Controller->Pawn;		// +0x1C4
			}
			TArray<UObject**> KillerVars;
			GetObjectVars(KillerVars, TEXT("Killer"));
			for (INT VarIndex = 0; VarIndex < KillerVars.Num(); VarIndex++)
			{
				*KillerVars(VarIndex) = Killer;
			}
		}
	}
	return bResult;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqEvent_NPCUsed   (huxleysequence.cpp)
-----------------------------------------------------------------------------*/

// 0x11252700 [vtable +332, slot 83 = USequenceObject::CleanUp]  retn 0
//   Unhooks the event from its originator actor (Originator->GeneratedEvents.RemoveItem, 0x10B85B30), raises the script
//   event CleanUp() and forgets the originator. Does not call Super::CleanUp.
void UHuxleySeqEvent_NPCUsed::CleanUp()
{
	if (Originator)
	{
		Originator->GeneratedEvents.RemoveItem(this);		// 0x10B85B30; AActor +0x1AC
	}
	eventCleanUp();
	Originator = NULL;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_OpenTradeMenu   (huxleysequence.cpp)
-----------------------------------------------------------------------------*/

// 0x11252220 [vtable +344, slot 86 = UpdateOp]  retn 4
//   While any input carries an impulse the latent base Activated (0x10BAF6E0) runs (once per call), then the latent base
//   UpdateOp (0x10B89150) decides whether the node is finished.
UBOOL UHuxleySeqAct_OpenTradeMenu::UpdateOp(FLOAT DeltaTime)
{
	for (INT LinkIndex = 0; LinkIndex < InputLinks.Num(); LinkIndex++)
	{
		if (InputLinks(LinkIndex).bHasImpulse)		// raw Data + 12 + 40*i
		{
			USeqAct_Latent::Activated();		// 0x10BAF6E0
			break;
		}
	}
	return USeqAct_Latent::UpdateOp(DeltaTime);		// 0x10B89150
}

/*-----------------------------------------------------------------------------
	UHuxleyQuestSequenceProxy   (huxleysequence.cpp)
-----------------------------------------------------------------------------*/

// 0x1125A800 [vtable +380, slot 95, NEW (name is a guess); called from UpdateObject 0x11256ED0]  retn 0
//   Keeps the proxy's input links in step with the quest events inside SequenceTemplate:
//   1. every UHuxleySeqEvent_QuestEvent of the template (non-recursive search) gets an input link whose LinkDesc is the event's
//      name (an existing link with the same name, compared case-insensitively, is only rewritten; otherwise a zeroed link is
//      appended), and the name is remembered;
//   2. every input link whose LinkDesc is not among the remembered names is removed, and in the proxy's parent sequence all
//      output-link references to this proxy are repaired (references to the removed input dropped, higher input indices
//      decremented).
//   Step 1 only runs while SequenceTemplate is set; step 2 always runs. The exe takes the found objects as
//   UHuxleySeqEvent_QuestEvent without a Cast (unchecked).
void UHuxleyQuestSequenceProxy::RebuildInputLinks()
{
	TArray<FString> TemplateNames;
	TArray<USequenceObject*> Events;
	if (SequenceTemplate)
	{
		SequenceTemplate->FindSeqObjectsByClass(UHuxleySeqEvent_QuestEvent::StaticClass(), Events, FALSE);		// 0x10BAC830, class getter 0x11258C10
		for (INT EventIndex = 0; EventIndex < Events.Num(); EventIndex++)
		{
			UHuxleySeqEvent_QuestEvent* QuestEvent = (UHuxleySeqEvent_QuestEvent*)Events(EventIndex);
			INT LinkIndex = 0;
			for (; LinkIndex < InputLinks.Num(); LinkIndex++)
			{
				if (appStricmp(*InputLinks(LinkIndex).LinkDesc, *QuestEvent->EventName.ToString()) == 0)		// _wcsicmp; FName::ToString 0x10996120
				{
					break;
				}
			}
			if (LinkIndex < InputLinks.Num())
			{
				InputLinks(LinkIndex).LinkDesc = QuestEvent->EventName.ToString();
			}
			else
			{
				LinkIndex = InputLinks.AddZeroed();		// stride 40 (FSeqOpInputLink); the exe zeroes the 10 dwords by hand
				InputLinks(LinkIndex).LinkDesc = QuestEvent->EventName.ToString();
				InputLinks(LinkIndex).LinkedOp = NULL;		// +24, redundant
			}
			TemplateNames.AddItem(QuestEvent->EventName.ToString());		// 0x1090BE30
		}
	}

	USequence* ParentSequence = Cast<USequence>(GetOuter());		// 0x10BA82E0 (Outer +0x28)
	for (INT LinkIndex = 0; LinkIndex < InputLinks.Num(); LinkIndex++)
	{
		INT NameIndex = 0;
		if (!TemplateNames.FindItem(InputLinks(LinkIndex).LinkDesc, NameIndex))		// 0x109609F0, case-insensitive compare
		{
			InputLinks.Remove(LinkIndex, 1);		// 0x10B8D400
			if (ParentSequence)
			{
				for (INT ObjectIndex = 0; ObjectIndex < ParentSequence->SequenceObjects.Num(); ObjectIndex++)		// +0xD4
				{
					USequenceOp* Op = Cast<USequenceOp>(ParentSequence->SequenceObjects(ObjectIndex));		// class getter 0x10B98D00
					if (Op)
					{
						for (INT OutputIndex = 0; OutputIndex < Op->OutputLinks.Num(); OutputIndex++)		// +0x9C, stride 52
						{
							TArray<FSeqOpOutputInputLink>& Links = Op->OutputLinks(OutputIndex).Links;
							for (INT RefIndex = 0; RefIndex < Links.Num(); RefIndex++)		// stride 8
							{
								if (Links(RefIndex).LinkedOp == this)
								{
									if (Links(RefIndex).InputLinkIdx == LinkIndex)
									{
										Links.Remove(RefIndex, 1);		// 0x10AE66C0
										RefIndex--;
									}
									else if (Links(RefIndex).InputLinkIdx > LinkIndex)
									{
										Links(RefIndex).InputLinkIdx--;
									}
								}
							}
						}
					}
				}
			}
			LinkIndex--;		// the next link slid into this index
		}
	}
}

#endif	// RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendBySquadMsg   (huxleyanimnodes.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x1125ADF0 [vtable +384, slot 96 = UAnimNodeBlendBase::RenameChildConnectors]  empty (a nullsub; the squad message blend
// keeps its own child names).
void UHuxleyAnimBlendBySquadMsg::RenameChildConnectors()
{
}

/*-----------------------------------------------------------------------------
	UHuxleyAnim_BlendAnimsByDirection   (huxleyanimnodes.cpp)
-----------------------------------------------------------------------------*/

// 0x1125AE00 [vtable +316, slot 79 = UAnimNode::OnBecomeRelevant; SixWay inherits]  retn 0
//   Base (0x10D5F960), then bInterpolateWeights (+0x114 bit 0) is cleared so the blend weights snap on the next update.
void UHuxleyAnim_BlendAnimsByDirection::OnBecomeRelevant()
{
	Super::OnBecomeRelevant();		// 0x10D5F960
	bInterpolateWeights = FALSE;
}

/*-----------------------------------------------------------------------------
	UHuxleyAnim_TurnInPlace   (huxleyanimnodes.cpp)
-----------------------------------------------------------------------------*/

// 0x1126DC70 [vtable +284, slot 71 = UAnimNode::InitAnim]  retn 8 (first parameter in ecx, as usual; Hex-Rays shows odd usercall)
//   Base (0x10D66FA0 = UAnimNodeBlendBase::InitAnim), YawOffset = 0, then - once (bInitialized, +0xD8 bit 0) - caches the
//   mesh owner as HuxleyPawnOwner (Cast<AHuxleyPawn> 0x111BE440), collects the UHuxleyAnim_TurnInPlace_Player nodes below
//   this node into PlayerNodes (getter 0x11268780, Cast 0x1126B920) and every UHuxleyAnim_AimOffset node of the mesh's whole
//   anim tree into OffsetNodes (getter 0x1126DB10). Both arrays are emptied without freeing first. meshComp->Animations is
//   used unchecked (+0x1E4).
void UHuxleyAnim_TurnInPlace::InitAnim(USkeletalMeshComponent* meshComp, UAnimNodeBlendBase* Parent)
{
	Super::InitAnim(meshComp, Parent);		// 0x10D66FA0
	YawOffset = 0;
	if (!bInitialized)
	{
		if (HuxleyPawnOwner != meshComp->GetOwner())
		{
			HuxleyPawnOwner = Cast<AHuxleyPawn>(meshComp->GetOwner());		// NULL stays NULL
		}

		HuxReset(PlayerNodes);
		TArray<UAnimNode*> Nodes;
		GetNodesByClass(Nodes, UHuxleyAnim_TurnInPlace_Player::StaticClass());		// 0x10D66C70
		for (INT NodeIndex = 0; NodeIndex < Nodes.Num(); NodeIndex++)
		{
			UHuxleyAnim_TurnInPlace_Player* PlayerNode = Cast<UHuxleyAnim_TurnInPlace_Player>(Nodes(NodeIndex));
			if (PlayerNode)
			{
				PlayerNodes.AddItem(PlayerNode);
			}
		}

		HuxReset(OffsetNodes);
		HuxReset(Nodes);
		meshComp->Animations->GetNodesByClass(Nodes, UHuxleyAnim_AimOffset::StaticClass());
		for (INT NodeIndex = 0; NodeIndex < Nodes.Num(); NodeIndex++)
		{
			UHuxleyAnim_AimOffset* OffsetNode = Cast<UHuxleyAnim_AimOffset>(Nodes(NodeIndex));
			if (OffsetNode)
			{
				OffsetNodes.AddItem(OffsetNode);
			}
		}
		bInitialized = TRUE;
	}
}

#endif	// RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UUnitTestCase / commandlets   (autotest.cpp)
-----------------------------------------------------------------------------*/

// 0x1126DEE0 [UUnitTestCase vtable +284, slot 71 = GetWorldInfo (declared in the header)]  retn 0
//   GWorld (global 0x123DA1FC)->GetWorldInfo() (0x10AD0BF0).
AWorldInfo* UUnitTestCase::GetWorldInfo()
{
	return GWorld->GetWorldInfo();
}

// 0x1126DEF0 / 0x1126DF00 / 0x1126DF10 [UUnitTestCase vtable +300 / +304 / +308 = ClickButton / DblClickButton / EnterText]
// retn 10h each: empty stubs in the retail build (the UI automation hooks are not implemented). Shared by UTestMovieTexture.
void UUnitTestCase::ClickButton(FName ButtonName, FName SceneName)
{
}

void UUnitTestCase::DblClickButton(FName ButtonName, FName SceneName)
{
}

void UUnitTestCase::EnterText(FName EditBoxName, FName SceneName)
{
}

// 0x1126E620 [UUnitTestCase vtable +288, slot 72 = GetPlayerController (declared in the header)]  retn 4
//   GamePlayers(PlayerIndex)->Actor of the game engine (virtual GetGameEngine, vtable +280). Only the upper bound is checked:
//   a negative index (the script default -1) reads before the array (EXE QUIRK kept).
APlayerController* UUnitTestCase::GetPlayerController(INT PlayerIndex)
{
	UGameEngine* Engine = GetGameEngine();		// vtable +280, 0x1126EB50
	if (PlayerIndex >= Engine->GamePlayers.Num())		// UEngine +0x2A0
	{
		return NULL;
	}
	return Engine->GamePlayers(PlayerIndex)->Actor;		// UPlayer +0x48
}

// 0x1126E1B0 / 0x1126E1E0: the "constructor" argument of the UClass registration (IMPLEMENT_CLASS in .\Src\AutoTest.cpp:3
// and :252) of UAutoTestCommandlet (size 172) and UUnitTestCommandlet (size 176). Neither class has a header, so they are free
// functions on the object (a UCommandlet): they set IsServer, IsClient and ShowErrorCount, clear IsEditor and LogToConsole
// (flag word +0x80 = (flags & ~0xC) | 0x13) and zero an 8-byte member at +0xA4 whose purpose is not known.
void UAutoTestCommandlet_StaticConstructor(UCommandlet* This)		// 0x1126E1B0
{
	This->IsServer = TRUE;
	This->IsClient = TRUE;
	This->IsEditor = FALSE;
	This->LogToConsole = FALSE;
	This->ShowErrorCount = TRUE;
	*(DOUBLE*)((BYTE*)This + 164) = 0.0;		// 64BIT: raw offset
}

void UUnitTestCommandlet_StaticConstructor(UCommandlet* This)		// 0x1126E1E0
{
	This->IsServer = TRUE;
	This->IsClient = TRUE;
	This->IsEditor = FALSE;
	This->LogToConsole = FALSE;
	This->ShowErrorCount = TRUE;
	*(DOUBLE*)((BYTE*)This + 164) = 0.0;		// 64BIT: raw offset
}
