// HuxleyGame_14.cpp - huxleygame.cpp reconstruction, slice 14 (functions idx 1025-1080 of huxleygame.tags.tsv,
// 0x11164160 - 0x111671B0, huxleygame.c lines 25217-27631). See HuxleyGame_14.NOTES.md for the full 56-function table.
//
// 56 functions: 31 are generated (GetPrivateStaticClass pieces, TArray / TMap / sort template instantiations, deleting
// destructors) and are only listed in the NOTES; the other 25 are real source and are below, grouped by class. There is
// not one exec thunk in this slice. Definitions that need a declaration the generated headers do not have yet are inside
// RECOMP_PENDING_DECLS; the declarations are in HuxleyGame_14.decls.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyGame_14.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// Unidentified engine-local code called from this slice (not part of huxleygame.cpp). __fastcall(ecx, edx_unused, ...)
// stands in for __thiscall on a free declaration; nothing here is linked.
extern FAsyncLoadManager GLazyLoadAsyncManager;																				// 0x1235E028
// FLazyLoadAsyncLoadObject::`vftable' (3 slots: deleting dtor 0x11165310, Tick 0x1115D700, Finish 0x1115D730); defined in
// HuxleyGame_Link.cpp as an array (link wave 1: was a scalar void* whose address was taken).
extern void* FLazyLoadAsyncLoadObject_vftable[];
// 0x109D6620 = FAsyncLoadManager::QueueRead (private engine tree, Core Port3240_engine.cpp; was HxAsyncLoadManager_QueueRead).

/*-----------------------------------------------------------------------------
	AHuxleyGameReplicationInfo
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11164AC0 [AHuxleyGameReplicationInfo::FullyLoadPackage]  (called by execFullyLoadPackage 0x1116A3A0 and PostBeginPlay)
//   (IDA: __stdcall(FString*), ecx unused. .uc: native Package FullyLoadPackage(string PackageName).)
//   Loads the package (UObject::LoadPackage, 0x109AE840) and roots every object whose outer chain contains it, so the
//   garbage collector keeps the whole package alive. Returns the package (NULL when it could not be loaded).
UPackage* AHuxleyGameReplicationInfo::FullyLoadPackage(const FString& PackageName)
{
	UPackage* Package = UObject::LoadPackage(NULL, *PackageName, 0);
	if (Package)
	{
		// FObjectIterator over UObject (the exe's iterator is the retail FObjectIterator, 0x10908480 = operator++).
		for (FObjectIterator It; It; ++It)
		{
			UObject* Object = *It;
			// The walk starts at the direct Outer: the package itself is not rooted.
			for (UObject* Outer = Object->GetOuter(); Outer; Outer = Outer->GetOuter())
			{
				if (Outer == Package)
				{
					Object->AddToRoot();		// 0x1099C170: ObjectFlags |= RF_RootSet (0x4000)
					break;
				}
			}
		}
	}
	return Package;
}
#endif

// 0x11164B70 [AHuxleyGameReplicationInfo::UnloadPackage]  vtable +796 (slot 199)  (.uc: native function UnloadPackage(string PackageName))
//   Inverse of FullyLoadPackage: finds the (already loaded) package with UObject::FindPackage (0x109ADE60) and takes
//   every object in it out of the root set again (0x1099C180: ObjectFlags &= ~RF_RootSet). Does not load anything.
void AHuxleyGameReplicationInfo::UnloadPackage(const FString& PackageName)
{
	UPackage* Package = UObject::FindPackage(NULL, *PackageName);
	if (Package)
	{
		for (FObjectIterator It; It; ++It)
		{
			UObject* Object = *It;
			for (UObject* Outer = Object->GetOuter(); Outer; Outer = Outer->GetOuter())
			{
				if (Outer == Package)
				{
					Object->RemoveFromRoot();
					break;
				}
			}
		}
	}
}

#if RECOMP_PENDING_DECLS
// 0x11164C20 [AHuxleyGameReplicationInfo vtable +480, slot 120 = AActor::PostBeginPlay]
//   (slot 120 = PostBeginPlay: AActor's 59th virtual in the 490 order, TickSpecial (#50) is slot 111 -> offset 61.)
//   The Super call is 0x10B75BA0 (AGameReplicationInfo::PostBeginPlay, no arguments).
void AHuxleyGameReplicationInfo::PostBeginPlay()
{
	Super::PostBeginPlay();
	for (INT i = 0; i < PackagesToFullyLoad.Num(); i++)
	{
		FullyLoadPackage(PackagesToFullyLoad(i));
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyActorFactoryVehicle
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11164C60 [UHuxleyActorFactoryVehicle vtable +276, slot 69 = UActorFactory::CreateActor]  retn 0xC
//   Creates the vehicle through UActorFactoryVehicle (0x10E703F0), then, when the result is a AHuxleyVehicle
//   (the cast is the 0x1115FF20 helper: IsA of the class built in huxleyvehicle.cpp, size 2828), gives it the factory's
//   team and team-beacon setting. The two calls inside are the generated eventSetTeamNum (HUXLEYGAME_SetTeamNum, one BYTE
//   parameter = TeamNum at +0x70) and the bNoTeamBeacon bit copy (bit 0 of the dword at +0x74 -> vehicle +0x558).
AActor* UHuxleyActorFactoryVehicle::CreateActor(const FVector* const Location, const FRotator* const Rotation, const USeqAct_ActorFactory* const ActorFactoryData)
{
	AActor* NewActor = Super::CreateActor(Location, Rotation, ActorFactoryData);
	AHuxleyVehicle* Vehicle = Cast<AHuxleyVehicle>(NewActor);
	if (Vehicle)
	{
		Vehicle->eventSetTeamNum(TeamNum);
		Vehicle->bNoTeamBeacon = bNoTeamBeacon;
	}
	return NewActor;
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyGameStats
-----------------------------------------------------------------------------*/

// 0x11164CE0 [AHuxleyGameStats::GetMapFilename]  (called by execGetMapFilename 0x1116A2E0; .uc: native final function string GetMapFilename())
//   NOTE: AHuxleyGameStats has no class definition in the generated headers (only a forward declaration), so this is
//   written as a free function. ecx (this) is not used. Returns a copy of the FString at GWorld+0xF8 - in the 490 UWorld
//   order that is URL.Map (the current map's URL), a GUESS: the offset is unverified against the exe layout of UWorld.
FString AHuxleyGameStats_GetMapFilename()
{
	return GWorld->URL.Map;		// *(FString*)((BYTE*)GWorld + 0xF8)
}

/*-----------------------------------------------------------------------------
	UHuxleyDataTable
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11164E40 [UHuxleyDataTable vtable +48, slot 12 = UObject::Serialize]  retn 4
//   Table entries hold both an Object pointer and its ObjectName (FDataEntry +0xC / +0x14). When saving, the object
//   pointers are replaced by their names for the duration of UObject::Serialize (all entries are loaded first, vtable +280 =
//   LoadAllEntries) and restored afterwards, so the saved package never references the entry objects.
//   Ar+0x68 is read as a flag; when it is set the pointers are kept in the entries while saving. It is the dword after
//   ArPortFlags in the 490 FArchive layout (ArShouldSkipBulkData there; 0x14 = ArIsSaving matches), the 3240 meaning is unknown.
void UHuxleyDataTable::Serialize(FArchive& Ar)
{
	TArray<UHuxleyTableEntryData*> SavedObjects(Table.Num());		// ArrayNum = ArrayMax = Table.Num(), contents not initialised

	if (Ar.IsSaving())
	{
		LoadAllEntries();
		for (INT i = 0; i < Table.Num(); i++)
		{
			SavedObjects(i) = Table(i).Object;
			if (Table(i).Object)
			{
				Table(i).ObjectName = Table(i).Object->GetFName();
				if (!*(UBOOL*)((BYTE*)&Ar + 0x68))		// 64BIT: fixed FArchive offset, only changes with the pointer count before it
				{
					Table(i).Object = NULL;
				}
			}
			else
			{
				Table(i).ObjectName = FName(NAME_None);
			}
		}
	}

	UObject::Serialize(Ar);

	if (Ar.IsSaving())
	{
		for (INT i = 0; i < Table.Num(); i++)
		{
			Table(i).Object = SavedObjects(i);
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyLazyLoadObject
-----------------------------------------------------------------------------*/

// 0x11165280 [UHuxleyLazyLoadObject::AsyncLoadObject]  vtable +280 (slot 70)  (.uc: native function AsyncLoadObject())
//   Starts an asynchronous read of the object's data block from the archive it was attached to (AttachedAr), unless it is
//   already loaded or has no archive / offset. The request is a heap FLazyLoadAsyncLoadObject whose owner (+0x10) is this;
//   0x109D6620 (member of the async load manager global at 0x1235E028) queues (Request, AttachedAr, DataOffsetInFile,
//   DataSizeOnDisk, priority 0). nullsub_292(Outer?) before it is a stripped debug call.
void UHuxleyLazyLoadObject::AsyncLoadObject()
{
	if (!bLoaded && AttachedAr && DataOffsetInFile)
	{
		FLazyLoadAsyncLoadObject* Request = (FLazyLoadAsyncLoadObject*)appMalloc(sizeof(FLazyLoadAsyncLoadObject));		// GMalloc->Malloc(20, 8)
		Request->VTable = FLazyLoadAsyncLoadObject_vftable;
		Request->AsyncContext[0] = 0;
		Request->AsyncContext[1] = 0;
		Request->AsyncContext[2] = 0;
		Request->Owner = this;
		GLazyLoadAsyncManager.QueueRead((FAsyncLoadObject*)Request, AttachedAr, DataOffsetInFile, DataSizeOnDisk, 0);
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyPlayerController
-----------------------------------------------------------------------------*/

// 0x11165350 [AHuxleyPlayerController::ActivatePostProcess]  vtable +1072 (slot 268)
//   (.uc: private native function ActivatePostProcess(PostProcessChain Chain))  Inverse of DeactivatePostProcess:
//   puts the effects of Chain at the front of the local player's PlayerPostProcess chain.
void AHuxleyPlayerController::ActivatePostProcess(UPostProcessChain* Chain)
{
	ULocalPlayer* LP = Cast<ULocalPlayer>(Player);		// 0x10B14FF0
	if (LP && Chain)
	{
		UPostProcessChain* PlayerChain = LP->PlayerPostProcess;		// 3240: ULocalPlayer+0x80 (the 490 header has it at +0x88)
		if (PlayerChain)
		{
			PlayerChain->Effects.Insert(0, Chain->Effects.Num());	// 0x1090A3F0(0, Num, 4, 8)
			for (INT i = 0; i < Chain->Effects.Num(); i++)
			{
				PlayerChain->Effects(i) = Chain->Effects(i);
			}
			check(PlayerChain->Effects.Num() < 10 && "Too many PostProcesses : Did you forget calling DeactivatePostProcess()?");	// .\Src\HuxleyGame.cpp:1712
		}
	}
}

// 0x11165420 [AHuxleyPlayerController::ClientCancelPendingMapChange]  vtable +1080 (slot 270)
//   (.uc: native function ClientCancelPendingMapChange())  Forwards to UGameEngine::CancelPendingMapChange (0x10AC26A0:
//   empties LevelsToLoadForPendingMapChange / LoadedLevelsForPendingMapChange, clears bShouldCommitPendingMapChange and
//   WorldInfo's PendingMapChangeLevelNames).
void AHuxleyPlayerController::ClientCancelPendingMapChange()
{
	UGameEngine* GameEngine = CastChecked<UGameEngine>(GEngine);
	if (GameEngine)
	{
		GameEngine->CancelPendingMapChange();
	}
}

/*-----------------------------------------------------------------------------
	UInterpTrackCaption / UInterpTrackStation
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11165440 [UInterpTrackCaption vtable +332, slot 83]  retn 4 (hidden return FString*)
const FString UInterpTrackCaption::GetEdHelperClassName() const
{
	return FString(TEXT("HuxleyEd.HuxInterpTrackCaptionHelper"));
}

// 0x11165570 [UInterpTrackStation vtable +332, slot 83]  retn 4 (hidden return FString*)
const FString UInterpTrackStation::GetEdHelperClassName() const
{
	return FString(TEXT("HuxleyEd.InterpTrackStationHelper"));
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyGame
-----------------------------------------------------------------------------*/

// 0x111657B0 [AHuxleyGame::UnloadKismetSequence]  vtable +804 (slot 201)  (.uc: native function UnloadKismetSequence(Sequence Sequence))
//   (IDA: __userpurge, this in ecx, Sequence on the stack, retn 4.) Takes a dynamically loaded Kismet sequence out of the
//   level's game sequence: removes it (USequence vtable +0x180 = RemoveObject) from the first game sequence of the persistent
//   level, detaches every SequenceEvent inside it from the actor that registered it, and drops its DynamicSequences entry.
void AHuxleyGame::UnloadKismetSequence(USequence* Sequence)
{
	if (GWorld)
	{
		ULevel* Level = GWorld->PersistentLevel;		// GWorld+0x58
		if (Sequence && Level)
		{
			// 0x10C79930 = ULevel::GetGameSequence (GameSequences(0) or NULL). The exe does not test the result.
			USequence* GameSequence = Level->GetGameSequence();
			GameSequence->RemoveObject(Sequence);		// vtable +0x180

			TArray<USequenceObject*> Events;
			Sequence->FindSeqObjectsByClass(USequenceEvent::StaticClass(), Events, TRUE);		// 0x10BAC830
			for (INT i = 0; i < Events.Num(); i++)
			{
				USequenceEvent* Event = (USequenceEvent*)Events(i);
				if (Event->Originator)
				{
					Event->Originator->GeneratedEvents.RemoveItem(Event);		// Originator+0x1AC
				}
				Event->Originator = NULL;											// Event+0xD0
			}

			for (INT i = 0; i < DynamicSequences.Num(); i++)
			{
				if (DynamicSequences(i).ClonedSequence == Sequence)
				{
					DynamicSequences.Remove(i, 1);
					break;
				}
			}
		}
	}
}

// 0x111658E0 [AHuxleyGame::UnregisterActorEvent]  vtable +812 (slot 203)  (.uc: native function UnregisterActorEvent(Actor A, SequenceEvent Evt))
//   Clears the event's Originator and removes the event from the actor's GeneratedEvents (A+0x1AC).
void AHuxleyGame::UnregisterActorEvent(AActor* A, USequenceEvent* Evt)
{
	Evt->Originator = NULL;
	A->GeneratedEvents.RemoveItem(Evt);
}

// 0x11165910 [AHuxleyGame::UnloadSubLevel]  vtable +820 (slot 205)  (.uc: native function UnloadSubLevel(name Level))
//   Marks the named streaming level as neither loaded nor visible and tells every player controller about it.
void AHuxleyGame::UnloadSubLevel(FName Level)
{
	AWorldInfo* Info = GWorld->GetWorldInfo();		// 0x10AD0BF0
	INT Index = 0;
	ULevelStreaming* Streaming = NULL;
	for (; Index < Info->StreamingLevels.Num(); Index++)
	{
		Streaming = Info->StreamingLevels(Index);
		if (Streaming && Streaming->PackageName == Level)
		{
			break;
		}
	}

	if (Index >= Info->StreamingLevels.Num())
	{
		// 0x1096BA00(GLog, ...): the name is printed straight from the FName table entry (Names(Index)+16), no instance suffix.
		debugf(TEXT("Cannot find streaming level %s"), Level.GetName());
		return;
	}

	Streaming->bShouldBeLoaded = FALSE;		// flag word +0x68, bits 3 and 4 cleared (&= 0xFFFFFFE7)
	Streaming->bShouldBeVisible = FALSE;

	// Info->ControllerList is at WorldInfo+0x374 (884) in the exe.
	for (AController* C = GWorld->GetWorldInfo()->ControllerList; C; C = C->NextController)
	{
		APlayerController* PC = Cast<APlayerController>(C);
		if (PC)
		{
			debugf(TEXT("ActivateLevel %s %i %i %i"), *Streaming->PackageName.ToString(), Streaming->bShouldBeLoaded, Streaming->bShouldBeVisible, Streaming->bShouldBlockOnLoad);
			// stru_123D81E0 = ENGINE_LevelStreamingStatusChanged (the generated event, PlayerController.uc:5760)
			PC->eventLevelStreamingStatusChanged(Streaming, Streaming->bShouldBeLoaded, Streaming->bShouldBeVisible, Streaming->bShouldBlockOnLoad);
		}
	}
}

/*-----------------------------------------------------------------------------
	ALightingGroupActor
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11165B50 [ALightingGroupActor vtable +88, slot 22 = AActor::PostEditChange]
//   Editor only: multiplies the brightness of every light in the group by BrightnessRate, re-applies each light (its own
//   PostEditChange through vtable +88), then resets BrightnessRate to 1.
void ALightingGroupActor::PostEditChange(UProperty* PropertyThatChanged)
{
	Super::PostEditChange(PropertyThatChanged);
	for (INT i = 0; i < Lights.Num(); i++)
	{
		if (Lights(i))
		{
			Lights(i)->LightComponent->Brightness = BrightnessRate * Lights(i)->LightComponent->Brightness;		// LightComponent +0x1C4, Brightness +0x110
			Lights(i)->PostEditChange(NULL);
		}
	}
	BrightnessRate = 1.0f;
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyMMOAnotherPlayer: path natives (the exec thunks are 0x11169E00 / 0x11169E30 / 0x11169E70)
-----------------------------------------------------------------------------*/

// 0x11165CD0 [AHuxleyMMOAnotherPlayer::PathInit]  (.uc: native function PathInit())
//   Resets the path state: remembers the pawn's ground speed as the default speed and forgets all nodes and the target.
void AHuxleyMMOAnotherPlayer::PathInit()
{
	check(Pawn);														// .\Src\HuxleyGame.cpp:4244
	m_Path.fDefaultSpeed = Pawn->GroundSpeed;							// this+0x36C = m_Path+8, Pawn+0x260
	m_Path.Nodes.Empty();												// this+0x388
	m_Path.bTargetExist = FALSE;										// this+0x364 bit 0
}

// 0x11165D70 [AHuxleyMMOAnotherPlayer::PathGetNode]  (.uc: native function bool PathGetNode())
//   Takes the next target node from the queue received from the server. When the pawn is more than 200 uu from the last
//   target (and not falling) it gives up (returns FALSE); otherwise the first node not older than 0.5 s becomes the target
//   (every second node is skipped when more than 30 are queued, the newest is used when all are old), the nodes up to it
//   are dropped and the move state is armed. Returns TRUE when a new target was set.
UBOOL AHuxleyMMOAnotherPlayer::PathGetNode()
{
	if (m_Path.Nodes.Num() == 0)
	{
		return FALSE;
	}
	check(Pawn);														// .\Src\HuxleyGame.cpp:4282
	if (Pawn->Physics != PHYS_Falling && m_Path.bTargetExist)			// Pawn+0x64 != 2
	{
		FLOAT dX = revLocation.X - Pawn->Location.X;
		FLOAT dY = revLocation.Y - Pawn->Location.Y;
		FLOAT dZ = revLocation.Z - Pawn->Location.Z;
		FLOAT DistSq = dX * dX + dY * dY + dZ * dZ;
		if (appSqrt(DistSq) > 200.0f)
		{
			return FALSE;
		}
	}

	INT Count = m_Path.Nodes.Num();
	INT Step = (Count > 30) + 1;
	INT Chosen = 0;
	if (Count > 0)
	{
		INT i = 0;
		while (WorldInfo->TimeSeconds - m_Path.Nodes(i).fTime >= 0.5f)
		{
			i += Step;
			if (i >= Count)
			{
				break;
			}
		}
		if (i < Count)
		{
			Chosen = i;
		}
		else
		{
			Chosen = Count - 1;
		}
	}
	else
	{
		check(Count > 0);												// "nLength > 0"  .\Src\HuxleyGame.cpp:4312 (unreachable: Nodes is not empty here)
		Chosen = Count - 1;
	}

	m_Path.CTarget = m_Path.Nodes(Chosen);
	m_Path.Nodes.Remove(0, Chosen + 1);									// 0x11160F80
	revLocation.X = m_Path.CTarget.fX;									// this+0x330
	revLocation.Y = m_Path.CTarget.fY;
	revLocation.Z = m_Path.CTarget.fZ;
	revRotation.Pitch = 0;												// this+0x33C
	revRotation.Roll = 0;												// this+0x344
	m_Path.nBlockCount = 0;												// this+0x370
	revRotation.Yaw = m_Path.CTarget.nYaw;								// this+0x340
	m_Path.bTargetExist = TRUE;
	m_Path.fDistance = 10000.0f;										// this+0x368 = 0x461C4000
	return TRUE;
}

// 0x11165FF0 [AHuxleyMMOAnotherPlayer::PathMove]  (.uc: native function PathMove(float fDeltaTime))
//   Per-tick movement of the remote pawn along the received path: fetches the next node, adjusts the speed, and either
//   snaps to the target when blocked, or drives the pawn's Velocity so it reaches the target position within fDeltaTime.
void AHuxleyMMOAnotherPlayer::PathMove(FLOAT fDeltaTime)
{
	check(Pawn);														// .\Src\HuxleyGame.cpp:4417
	// this+0x180..0x188 = the three dwords at revRotation (+0x33C..0x344). That is AActor::DesiredRotation in the 490
	// order (a GUESS: the member name is not checked against the exe layout).
	DesiredRotation = revRotation;
	eventCallCheckJumpOrDuck();
	bPressedJump = FALSE;												// this+0x2D0 bit 2 (&= ~4)
	if (PathGetNode())
	{
		PathSetSpeed();
	}
	if (m_Path.bTargetExist)
	{
		FLOAT fDistance = 0.0f;
		if (PathCloseToTarget(fDistance))
		{
			if (Pawn->Physics != PHYS_Falling)
			{
				Pawn->Velocity = FVector(0.f, 0.f, 0.f);
			}
			m_Path.bTargetExist = FALSE;
		}
		else if (Pawn->Physics != PHYS_Falling)
		{
			if (PathBlocked(fDistance))
			{
				Pawn->SetLocation(revLocation);							// 0x10BB5340
				Pawn->Velocity = FVector(0.f, 0.f, 0.f);
				m_Path.bTargetExist = FALSE;
			}
			else
			{
				FVector Delta = revLocation - Pawn->Location;
				Pawn->Velocity = Delta / fDeltaTime;					// 0x10959170: Delta * (1/fDeltaTime)
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyEmitterPool
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11166230 [AHuxleyEmitterPool vtable +444, slot 111 = AActor::TickSpecial]  retn 4
//   Keeps the explosion lights that are attached to moving actors on them: each light's translation follows
//   Base->Location + RelativeLocation. Entries whose light or base is gone (or whose base is being deleted) are removed.
void AHuxleyEmitterPool::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds);		// 0x10AF24C0
	for (INT i = 0; i < RelativeExplosionLights.Num(); )
	{
		FAttachedExplosionLight& Entry = RelativeExplosionLights(i);
		if (Entry.Light && Entry.Base && !Entry.Base->bDeleteMe)
		{
			FVector NewTranslation = Entry.Base->Location + Entry.RelativeLocation;
			// UPointLightComponent::Translation at +0x1F0; the exe tests the three components separately
			// (the inlined SetTranslation) and calls 0x10BC5360 (BeginDeferredUpdateTransform) on a change.
			if (Entry.Light->Translation.X != NewTranslation.X || Entry.Light->Translation.Y != NewTranslation.Y || Entry.Light->Translation.Z != NewTranslation.Z)
			{
				Entry.Light->Translation = NewTranslation;
				Entry.Light->BeginDeferredUpdateTransform();
			}
			i++;
		}
		else
		{
			RelativeExplosionLights.Remove(i, 1);		// 0x11161B60
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyInventoryDataDescriptor
-----------------------------------------------------------------------------*/

// 0x11166340 [UHuxleyInventoryDataDescriptor::GetPropertyText]  vtable +280 (slot 70)  (.uc: native function string GetPropertyText(name PropName))
//   Returns the text form of the script property called PropName (empty when there is none). Hidden return FString*.
FString UHuxleyInventoryDataDescriptor::GetPropertyText(FName PropName)
{
	FString Result;
	for (TFieldIterator<UProperty> It(GetClass()); It; ++It)		// Class (+0x34) -> Children (+0x54), Next (+0x48); 0x10941A00 = IterateToNext
	{
		if (It->GetFName() == PropName)									// Name at +0x2C
		{
			It->ExportText(0, Result, (BYTE*)this, (BYTE*)this, this, 1);		// 0x10A07BC0; port flags 1 (PPF_Localized in the 490 enum)
			break;
		}
	}
	return Result;
}

#if RECOMP_PENDING_DECLS
// 0x11166420 [UHuxleyInventoryDataDescriptor::SetPropertyText]  vtable +276 (slot 69)  (.uc: native function SetPropertyText(name PropName, string Text))
//   Sets the script property called PropName from its text form. The exe also builds an empty FString local and destroys it
//   at the end without using it (not reproduced).
void UHuxleyInventoryDataDescriptor::SetPropertyText(FName PropName, const FString& Text)
{
	for (TFieldIterator<UProperty> It(GetClass()); It; ++It)
	{
		if (It->GetFName() == PropName)
		{
			// vtable +324 of UProperty = ImportText(Buffer, Data, PortFlags, OwnerObject, ErrorText); Data = this + Offset (+0x6C).
			It->ImportText(*Text, (BYTE*)this + It->Offset, 1, this, NULL);
			break;
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyLadderVolume
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11166540 [AHuxleyLadderVolume vtable +88, slot 22 = AActor::PostEditChange]  retn 4
//   Editor only: when the edited property is HuxleyWallDir, re-derives the wall parameters (SetWallParams, vtable +812).
void AHuxleyLadderVolume::PostEditChange(UProperty* PropertyThatChanged)
{
	UBOOL bWallDir = appStricmp(*PropertyThatChanged->GetName(), TEXT("HuxleyWallDir")) == 0;
	if (bWallDir)
	{
		SetWallParams();
	}
	Super::PostEditChange(PropertyThatChanged);		// 0x10B2F340
}
#endif

/*-----------------------------------------------------------------------------
	Pickup factories: NativePostRenderFor.  The three bodies are the same except for the enable bits and where
	MaxDrawDistance lives. A name/label is posted (script event PostRenderFor, generated wrapper 0x10B11220) only when the
	viewer looks towards the actor, the viewer is a local player (ULocalPlayer Cast 0x10B14FF0) who can see the actor
	(0x10B36CE0: ULocalPlayer member at +0x94, = GetActorVisibility(this)), and the squared distance scaled by the
	controller's LODDistanceFactor (PC+0x314) is within MaxDrawDistance squared.
-----------------------------------------------------------------------------*/

// 0x111665B0 [AHuxleyLunaritesTransporterBase vtable +324, slot 81 = AActor::NativePostRenderFor]  retn 0x20
void AHuxleyLunaritesTransporterBase::NativePostRenderFor(APlayerController* PC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir)
{
	if (bDrawTransName)
	{
		FVector ToActor = Location - CameraPosition;
		if ((CameraDir | ToActor) > 0.0f && PC)
		{
			ULocalPlayer* LP = Cast<ULocalPlayer>(PC->Player);
			if (LP && LP->GetActorVisibility(this))
			{
				FVector FromActor = CameraPosition - Location;
				FLOAT LODScaleSq = PC->LODDistanceFactor * PC->LODDistanceFactor;
				FLOAT MaxDistSq = MaxDrawDistance * MaxDrawDistance;
				if (FromActor.SizeSquared() * LODScaleSq <= MaxDistSq)
				{
					eventPostRenderFor(PC, Canvas, CameraPosition, CameraDir);
				}
			}
		}
	}
}

// 0x11166730 [AHuxleyPowerPickupFactoryBase vtable +324, slot 81 = AActor::NativePostRenderFor]  retn 0x20
//   Needs both bDrawPowerupName and bVisibleName (bits 0 and 1 of the dword at +0x304).
void AHuxleyPowerPickupFactoryBase::NativePostRenderFor(APlayerController* PC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir)
{
	if (bDrawPowerupName && bVisibleName)
	{
		FVector ToActor = Location - CameraPosition;
		if ((CameraDir | ToActor) > 0.0f && PC)
		{
			ULocalPlayer* LP = Cast<ULocalPlayer>(PC->Player);
			if (LP && LP->GetActorVisibility(this))
			{
				FVector FromActor = CameraPosition - Location;
				FLOAT LODScaleSq = PC->LODDistanceFactor * PC->LODDistanceFactor;
				FLOAT MaxDistSq = MaxDrawDistance * MaxDrawDistance;
				if (FromActor.SizeSquared() * LODScaleSq <= MaxDistSq)
				{
					eventPostRenderFor(PC, Canvas, CameraPosition, CameraDir);
				}
			}
		}
	}
}

// 0x111668A0 [AHuxleyWeaponAmmoChargerBase vtable +324, slot 81 = AActor::NativePostRenderFor]  retn 0x20
//   Gated by bDrawAmmoName (bit 1 of the dword at +0x318).
void AHuxleyWeaponAmmoChargerBase::NativePostRenderFor(APlayerController* PC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir)
{
	if (bDrawAmmoName)
	{
		FVector ToActor = Location - CameraPosition;
		if ((CameraDir | ToActor) > 0.0f && PC)
		{
			ULocalPlayer* LP = Cast<ULocalPlayer>(PC->Player);
			if (LP && LP->GetActorVisibility(this))
			{
				FVector FromActor = CameraPosition - Location;
				FLOAT LODScaleSq = PC->LODDistanceFactor * PC->LODDistanceFactor;
				FLOAT MaxDistSq = MaxDrawDistance * MaxDrawDistance;
				if (FromActor.SizeSquared() * LODScaleSq <= MaxDistSq)
				{
					eventPostRenderFor(PC, Canvas, CameraPosition, CameraDir);
				}
			}
		}
	}
}
