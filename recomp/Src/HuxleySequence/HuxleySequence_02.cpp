// HuxleySequence_02.cpp -- huxleysequence.cpp, slice 02 (idx 33..140, 0x11255420..0x1125A310)
// 108 functions: 11 hand-written (Kismet actions AttachToEvent / DetachFromEvent / SetSkelControl / GetPawnProperty /
// FieldSelect / ForceLoadNPC / AppendString, the proxy's UpdateObject, two file-local helpers); the other 97 are
// compiler/macro generated (scalar deleting destructors, placement-ctor callbacks, GetPrivateStaticClass, dtor bodies) --
// see NOTES. All Kismet warnings go through KISMET_WARN (GetRootSequence()->ScriptWarnf, 0x10BAA320 + 0x10B8CD10).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

// GetEncodeInt of the AGameReplicationInfo (0x10BD7F60, UnController.cpp:2713) = nEncode / EncodeMagicNumber[emType] (GRI +0x254).
// Same macro as HuxleySubsystem_01/05; the receiver (ecx) is taken to be the GRI (WorldInfo +0x32C).
#if RECOMP_ENGINE_3240
#define HX_GET_ENCODE_INT(GRI, emType, nEncode) ((GRI)->GetEncodeInt((emType), (nEncode)))
#else
#define HX_GET_ENCODE_INT(GRI, emType, nEncode) ((nEncode) / ((INT*)((BYTE*)(GRI) + 0x254))[(emType)])
#endif

/*-----------------------------------------------------------------------------
	File-local helper: level lookup for UHuxleySeqAct_FieldSelect::LevelLoadByName
-----------------------------------------------------------------------------*/

// 0x112563E0  cdecl(ULevelStreamingKismet** OutLevel, FName StageName) -> *OutLevel.
// Returns the already-cached level if *OutLevel is set; returns *OutLevel (NULL) for NAME_None; in a PIE world the name
// becomes "UEDPIE_<name>" (GIsPlayInEditorWorld = 0x123A6440); then scans every ULevelStreamingKismet for PackageName == name.
// The scan is the iterator pair 0x111727A0 (ctor, class from 0x10ADE3A0 = ULevelStreamingKismet) / 0x11166E20 (++), both
// skipping RF_ClassDefaultObject (flag 0x200), i.e. TObjectIterator<ULevelStreamingKismet>.
static ULevelStreamingKismet* FindStreamingLevelByName(ULevelStreamingKismet*& OutLevel, FName StageName)
{
	if (OutLevel)
	{
		return OutLevel;
	}
	if (StageName == NAME_None)
	{
		return OutLevel;
	}
	if (GIsPlayInEditorWorld)
	{
		StageName = FName(*FString::Printf(TEXT("UEDPIE_%s"), *StageName.ToString()));
	}
	for (TObjectIterator<ULevelStreamingKismet> It; It; ++It)
	{
		if (It->PackageName == StageName)
		{
			OutLevel = *It;
			return OutLevel;
		}
	}
	return OutLevel;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_FieldSelect
-----------------------------------------------------------------------------*/

// 0x11256560  native final LevelLoadByName(FieldProperty LevelProperty); called from exec thunk 0x11160CB0.
// Forces the streaming level to load + become visible (blocking), tells every PlayerController, then enables every
// PlayerStart that lives in that level.
// EXE QUIRK: LevelName is the raw data pointer of the temporary FString returned by GetName(); the temporary is destroyed
// before the PlayerStart scan, so the comparison below runs against freed memory (the compiled code is identical -- the
// FString is Empty()'d and destructed before the first use).
void UHuxleySeqAct_FieldSelect::LevelLoadByName(FFieldProperty LevelProperty)
{
	ULevelStreamingKismet* Level = FindStreamingLevelByName(LevelProperty.StreamingLevel, LevelProperty.StageName);
	if (!Level)
	{
		// 0x1096B8C0 on the output device 0x1239AB70 with name index 760 (same convention as the other slices)
		GWarn->Logf((EName)760, TEXT("Failed to find Streaming level"));
		return;
	}

	// flags |= 0x38 : bShouldBeLoaded | bShouldBeVisible | bShouldBlockOnLoad
	Level->bShouldBeLoaded = TRUE;
	Level->bShouldBeVisible = TRUE;
	Level->bShouldBlockOnLoad = TRUE;

	while (!Level->bIsVisible)
	{
		GWorld->UpdateLevelStreaming(NULL);		// 0x10ADFA70(GWorld, 0)
		UObject::FlushAsyncLoading();			// 0x109D6CB0 -> 0x109D69F0(0)
	}

	// WorldInfo (0x10AD0BF0) ControllerList (+0x374) walked through NextController (+0x1D0)
	for (AController* C = GWorld->GetWorldInfo()->ControllerList; C; C = C->NextController)
	{
		APlayerController* PC = Cast<APlayerController>(C);		// 0x10AC12C0
		if (PC)
		{
			// event param block: {Level, bShouldBeLoaded (bit 3), bShouldBeVisible (bit 4), TRUE}
			PC->eventLevelStreamingStatusChanged(Level, Level->bShouldBeLoaded, Level->bShouldBeVisible, TRUE);
		}
	}

	const TCHAR* LevelName = *Level->GetName();		// EXE QUIRK: dangling after the full expression, see above

	for (FActorIterator It; It; ++It)
	{
		if (It->IsA(APlayerStart::StaticClass()))
		{
			for (UObject* Outer = It->GetOuter(); Outer; Outer = Outer->GetOuter())
			{
				if (appStricmp(*Outer->GetName(), LevelName) == 0)		// _wcsicmp
				{
					((APlayerStart*)*It)->bEnabled = TRUE;				// +0x2A0 bit 0
					break;
				}
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_AttachToEvent / UHuxleySeqAct_DetachFromEvent
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x11255420  vtable slot 87 (+348) = Activated. Like USeqAct_AttachToEvent::Activated but the events are NOT cloned: the
// linked events themselves get Originator = attachee and are registered in the attachee's GeneratedEvents.
// Unless ForcePlayerController (+0xE8 bit 0) is set, a Controller attachee is replaced by its Pawn.
void UHuxleySeqAct_AttachToEvent::Activated()
{
	TArray<UObject**> ObjVars;
	GetObjectVars(ObjVars, TEXT("Attachee"));

	TArray<AActor*> Attachees;
	for (INT Idx = 0; Idx < ObjVars.Num(); Idx++)
	{
		UObject* Obj = *ObjVars(Idx);
		if (Obj && Obj->IsA(AActor::StaticClass()))
		{
			AActor* Actor = (AActor*)Obj;
			if (!ForcePlayerController && Actor->IsA(AController::StaticClass()) && ((AController*)Actor)->Pawn != NULL)
			{
				Attachees.AddUniqueItem(((AController*)Actor)->Pawn);
			}
			else
			{
				Attachees.AddUniqueItem(Actor);
			}
		}
	}

	// EXE QUIRK: EventLinks(0) is read without a bounds check (raw data pointer, re-read every iteration).
	TArray<USequenceEvent*> Events;
	for (INT Idx = 0; Idx < EventLinks(0).LinkedEvents.Num(); Idx++)
	{
		USequenceEvent* Event = EventLinks(0).LinkedEvents(Idx);
		if (Event)
		{
			Events.AddUniqueItem(Event);
		}
	}

	if (Attachees.Num() > 0 && Events.Num() > 0)
	{
		for (INT AttachIdx = 0; AttachIdx < Attachees.Num(); AttachIdx++)
		{
			for (INT EventIdx = 0; EventIdx < Events.Num(); EventIdx++)
			{
				Events(EventIdx)->Originator = Attachees(AttachIdx);
				Attachees(AttachIdx)->GeneratedEvents.AddItem(Events(EventIdx));	// AddItem, not AddUniqueItem
			}
		}
	}
	else
	{
		if (Attachees.Num() == 0)
		{
			KISMET_WARN(TEXT("Attach to Event %s has no targets!"), *GetName());
		}
		if (Events.Num() == 0)
		{
			KISMET_WARN(TEXT("Attach to Event %s has no Events!"), *GetName());
		}
	}
}

// 0x112557D0  vtable slot 87 (+348) = Activated. Undoes AttachToEvent: Originator = NULL and the event is removed from the
// detachee's GeneratedEvents. Unlike the attach action a Controller detachee contributes BOTH the controller and its pawn.
void UHuxleySeqAct_DetachFromEvent::Activated()
{
	TArray<UObject**> ObjVars;
	GetObjectVars(ObjVars, TEXT("Detachee"));

	TArray<AActor*> Detachees;
	for (INT Idx = 0; Idx < ObjVars.Num(); Idx++)
	{
		UObject* Obj = *ObjVars(Idx);
		if (Obj && Obj->IsA(AActor::StaticClass()))
		{
			AActor* Actor = (AActor*)Obj;
			Detachees.AddUniqueItem(Actor);
			if (Actor->IsA(AController::StaticClass()) && ((AController*)Actor)->Pawn != NULL)
			{
				Detachees.AddUniqueItem(((AController*)Actor)->Pawn);
			}
		}
	}

	// EXE QUIRK: EventLinks(0) is read without a bounds check (raw data pointer, re-read every iteration).
	TArray<USequenceEvent*> Events;
	for (INT Idx = 0; Idx < EventLinks(0).LinkedEvents.Num(); Idx++)
	{
		USequenceEvent* Event = EventLinks(0).LinkedEvents(Idx);
		if (Event)
		{
			Events.AddUniqueItem(Event);
		}
	}

	if (Detachees.Num() > 0 && Events.Num() > 0)
	{
		for (INT DetachIdx = 0; DetachIdx < Detachees.Num(); DetachIdx++)
		{
			for (INT EventIdx = 0; EventIdx < Events.Num(); EventIdx++)
			{
				Events(EventIdx)->Originator = NULL;
				Detachees(DetachIdx)->GeneratedEvents.RemoveItem(Events(EventIdx));
			}
		}
	}
	else
	{
		if (Detachees.Num() == 0)
		{
			KISMET_WARN(TEXT("Detach from Event %s has no targets!"), *GetName());
		}
		if (Events.Num() == 0)
		{
			KISMET_WARN(TEXT("Detach from Event %s has no Events!"), *GetName());
		}
	}
}

#endif

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_SetSkelControl
-----------------------------------------------------------------------------*/

// 0x11255B50  native GetTargetSkelMeshes(SequenceOp Seq, out array<SkeletalMeshComponent> SkelMeshes); thiscall, retn 8.
// For every "Target" object variable of Seq: SkeletalMeshActor / KAsset -> SkeletalMeshComponent (+0x1C4), Pawn -> Mesh
// (+0x358). The mesh is appended even when it is NULL.
// EXE QUIRK: no NULL check on the variable's object (a NULL Target variable crashes); objects of any other class add nothing.
void UHuxleySeqAct_SetSkelControl::GetTargetSkelMeshes(USequenceOp* Seq, TArray<USkeletalMeshComponent*>& SkelMeshes)
{
	TArray<UObject**> ObjVars;
	Seq->GetObjectVars(ObjVars, TEXT("Target"));

	for (INT Idx = 0; Idx < ObjVars.Num(); Idx++)
	{
		UObject* Obj = *ObjVars(Idx);
		if (Obj->IsA(ASkeletalMeshActor::StaticClass()))		// class from 0x10E56260
		{
			SkelMeshes.AddItem(((ASkeletalMeshActor*)Obj)->SkeletalMeshComponent);
		}
		else if (Obj->IsA(AKAsset::StaticClass()))				// class from 0x10BE82A0
		{
			SkelMeshes.AddItem(((AKAsset*)Obj)->SkeletalMeshComponent);
		}
		else if (Obj->IsA(APawn::StaticClass()))				// class from 0x10B72FB0
		{
			SkelMeshes.AddItem(((APawn*)Obj)->Mesh);
		}
	}
}

// 0x11255D70  vtable slot 96 (+384). Same target walk as GetTargetSkelMeshes (on this action's own "Target" variables); for each mesh
// (skipped when NULL) it looks up the skel control named ControlName (+0xE8) via 0x10B5DE50 = USkeletalMeshComponent::
// FindSkelControl and appends it, when it is of ClassType (or ClassType is NULL). Controls are appended with AddItem (no unique check).
// EXE QUIRK: same missing NULL check on the variable's object.
void UHuxleySeqAct_SetSkelControl::GetTargetSkelControls(TArray<USkelControlBase*>& Controls, UClass* ClassType)
{
	TArray<UObject**> ObjVars;
	GetObjectVars(ObjVars, TEXT("Target"));

	for (INT Idx = 0; Idx < ObjVars.Num(); Idx++)
	{
		UObject* Obj = *ObjVars(Idx);
		USkeletalMeshComponent* Mesh;
		if (Obj->IsA(ASkeletalMeshActor::StaticClass()))
		{
			Mesh = ((ASkeletalMeshActor*)Obj)->SkeletalMeshComponent;
		}
		else if (Obj->IsA(AKAsset::StaticClass()))
		{
			Mesh = ((AKAsset*)Obj)->SkeletalMeshComponent;
		}
		else if (Obj->IsA(APawn::StaticClass()))
		{
			Mesh = ((APawn*)Obj)->Mesh;
		}
		else
		{
			continue;
		}

		if (Mesh)
		{
			USkelControlBase* Control = Mesh->FindSkelControl(ControlName);
			if (Control && (!ClassType || Control->IsA(ClassType)))
			{
				Controls.AddItem(Control);
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_GetPawnProperty
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x11255F80  thiscall(this = the action, const TCHAR* VarDesc, TArray<AActor*>& Out) -> Out.Num(); retn 8. Name is a guess; only
// caller is GetPawnProperty::Activated (0x11256156). Does nothing but return Out.Num() when `this` is NULL (literal check in the exe).
// For every object variable VarDesc that is not NULL / pending kill: add it, plus its Controller (when it is a Pawn, +0x1D0) or
// its Pawn (when it is a Controller, +0x1C4) if that is non-NULL and not pending kill. All adds are AddUniqueItem (0x109840D0).
INT UHuxleySeqAct_GetPawnProperty::GetPawnAndControllerTargets(const TCHAR* VarDesc, TArray<AActor*>& Out)
{
	if (this)
	{
		TArray<UObject**> ObjVars;
		GetObjectVars(ObjVars, VarDesc);
		for (INT Idx = 0; Idx < ObjVars.Num(); Idx++)
		{
			AActor* Actor = (AActor*)*ObjVars(Idx);
			if (!Actor || Actor->IsPendingKill())
			{
				continue;
			}
			Out.AddUniqueItem(Actor);

			AActor* Other;
			if (Actor->IsA(APawn::StaticClass()))
			{
				Other = ((APawn*)Actor)->Controller;
				if (!Other || Other->IsPendingKill())
				{
					continue;
				}
			}
			else if (Actor->IsA(AController::StaticClass()))
			{
				Other = ((AController*)Actor)->Pawn;
				if (!Other || Other->IsPendingKill())
				{
					continue;
				}
			}
			else
			{
				continue;
			}
			Out.AddUniqueItem(Other);
		}
	}
	return Out.Num();
}

// 0x11256100  vtable slot 87 (+348) = Activated. Sums the property named PropertyName (+0xE8) over every target pawn/controller
// and writes the sum to every "Int" variable. For Health / InnateShield with a GRI present only IntProperty values count and
// they are divided by GRI->EncodeMagicNumber[0] (0x10BD7F60); otherwise IntProperty and FloatProperty both contribute their
// RAW 32 bit pattern (EXE QUIRK: a float property is added as an integer bit pattern, not converted).
// EXE QUIRK: no `Targets(i)` NULL check beyond what the helper does; a property without an Int variable link does nothing.
void UHuxleySeqAct_GetPawnProperty::Activated()
{
	if (PropertyName != NAME_None)
	{
		TArray<AActor*> Targets;
		GetPawnAndControllerTargets(TEXT("Target"), Targets);
		if (Targets.Num() > 0)
		{
			TArray<INT*> IntVars;
			GetIntVars(IntVars, TEXT("Int"));

			INT Sum = 0;
			for (INT Idx = 0; Idx < Targets.Num(); Idx++)
			{
				AActor* Target = Targets(Idx);
				UProperty* Prop = FindField<UProperty>(Target->GetClass(), PropertyName);	// 0x10A036C0
				if (Prop)
				{
					if (PropertyName == FName(TEXT("Health")) || PropertyName == FName(TEXT("InnateShield")))
					{
						AWorldInfo* WorldInfo = GWorld->GetWorldInfo();
						if (WorldInfo->GRI)
						{
							if (IntVars.Num() > 0 && Prop->IsA(UIntProperty::StaticClass()))
							{
								Sum += HX_GET_ENCODE_INT(WorldInfo->GRI, 0, *(INT*)((BYTE*)Target + Prop->Offset));
							}
						}
						else if (IntVars.Num() > 0)
						{
							if (Prop->IsA(UIntProperty::StaticClass()) || Prop->IsA(UFloatProperty::StaticClass()))
							{
								Sum += *(INT*)((BYTE*)Target + Prop->Offset);
							}
						}
					}
					else if (IntVars.Num() > 0)
					{
						if (Prop->IsA(UIntProperty::StaticClass()) || Prop->IsA(UFloatProperty::StaticClass()))
						{
							Sum += *(INT*)((BYTE*)Target + Prop->Offset);
						}
					}
				}
			}

			for (INT Idx = 0; Idx < IntVars.Num(); Idx++)
			{
				*IntVars(Idx) = Sum;
			}
		}
	}
}

#endif

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_ForceLoadNPC
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x112572D0  vtable slot 83 (+332) = USequenceObject::CleanUp: forwards to the script event CleanUp() (HUXLEYGAME_CleanUp,
// ProcessEvent with no parameters).
void UHuxleySeqAct_ForceLoadNPC::CleanUp()
{
	eventCleanUp();
}

/*-----------------------------------------------------------------------------
	UHuxleyQuestSequenceProxy
-----------------------------------------------------------------------------*/

// 0x11256ED0  vtable slot 75 (+300) = USequenceObject::OnCreated (was declared UpdateObject, slot 79, which retail does not override -
// vtable diff 2026-11-24): ObjInstanceVersion = ObjClassVersion (this+0x48 = this+0x44),
// then calls the proxy's own NEW virtual at slot 95 (+380, 0x1125A800, slice 03 -- it rebuilds the proxy's links from
// SequenceTemplate; not named here).
void UHuxleyQuestSequenceProxy::OnCreated()
{
	ObjInstanceVersion = ObjClassVersion;
	RebuildInputLinks();		// vtable +380 (slot 95, HuxleyGap_23.cpp)
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_AppendString
-----------------------------------------------------------------------------*/

// 0x11257C60  vtable slot 87 (+348) = Activated: Target = Target + Value (FString operator+ into a temporary, then the
// self-assignment-guarded FString copy: Num/Max = Other.Num, realloc, memcpy).
void UHuxleySeqAct_AppendString::Activated()
{
	Target = Target + Value;
}

#endif
