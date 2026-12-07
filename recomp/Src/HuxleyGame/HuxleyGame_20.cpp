// HuxleyGame slice 20 (idx 1378-1442, 0x11175D90-0x111795B0), huxleygame.c lines 39517-41535.
// Real code: UHuxleyDataTable::AddEntry, two Duplicate natives, two UInterpTrack::UpdateTrack overrides, the engine's
// CloneSequence() + AHuxleyGame::LoadKismetSequence, UHuxleyQuestMapInfo::LoadRallyPointLevel (+ its streaming-level lookup),
// UHuxleyTcpNetDriver::TickFlush, UHuxleyP2PNetDriver::InitListen, the PostEditChange of the two battle-zone data classes and
// three tiny virtuals. Everything else here is compiler-generated (IMPLEMENT_CLASS, deleting destructors, archive templates,
// constructors) and is listed in NOTES only.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyGame_20.types.h"

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyDataTable
// ---------------------------------------------------------------------------------------------------------------------

// 0x11175D90 UHuxleyDataTable::AddEntry  vtable +304 (slot 76)  (.uc: native function AddEntry(int Index, object Data))
// Adds or overwrites the row with this EntryIndex. TableMap (this+0x70, key Index -> row slot in Table) says whether the
// row exists; a new row is a zeroed 28-byte FDataEntry appended to Table. Always marks the package dirty.
void UHuxleyDataTable::AddEntry(INT Index, UObject* Data)
{
    INT* ExistingSlot = NULL;
#if RECOMP_ENGINE_3240
    ExistingSlot = TableMap.Find(Index); // 0x10CB2150 (TMap<INT,INT>::Find; the map is the FMap_Mirror at +0x70)
#endif
    INT Slot;
    if (ExistingSlot)
    {
        Slot = *ExistingSlot;
    }
    else
    {
        Slot = Table.AddZeroed(1); // the exe grows the array by one 28-byte element and zeroes 7 DWORDs
    }

    FDataEntry& Entry = Table(Slot);
    Entry.Index = Index;
    Entry.Object = Cast<UHuxleyTableEntryData>(Data); // 0x11172BF0
    Entry.Owner = this;
#if RECOMP_ENGINE_3240
    TableMap.Set(Index, Slot); // 0x10CB3F40
#endif
    MarkPackageDirty(TRUE); // 0x109A81B0
}

// ---------------------------------------------------------------------------------------------------------------------
// Duplicate natives
// ---------------------------------------------------------------------------------------------------------------------

// 0x11175E40 UHuxleyLazyLoadObject::Duplicate  vtable +284 (slot 71)  (also UHuxleyTribeItemResource, which inherits it)
// (.uc: native function HuxleyLazyLoadObject Duplicate(object NewOuter))
// StaticDuplicateObject(this, this, NewOuter, NULL name, all flags, no class override, no archetype migration) 0x109B44A0.
UHuxleyLazyLoadObject* UHuxleyLazyLoadObject::Duplicate(UObject* NewOuter)
{
    return Cast<UHuxleyLazyLoadObject>(
        StaticDuplicateObject(this, this, NewOuter, NULL, ~(EObjectFlags)0, NULL, FALSE)); // Cast = 0x11172CA0
}

// 0x11175E70 UHuxleyTableEntryData::Duplicate  vtable +276 (slot 69)
// Shared by every table data class (UHuxleyBattleZoneData, UHuxleyQuestData, UHuxleyWeaponData, ... all list this address).
UHuxleyTableEntryData* UHuxleyTableEntryData::Duplicate(UObject* NewOuter)
{
    return Cast<UHuxleyTableEntryData>(
        StaticDuplicateObject(this, this, NewOuter, NULL, ~(EObjectFlags)0, NULL, FALSE)); // Cast = 0x11172BF0
}

// ---------------------------------------------------------------------------------------------------------------------
// UInterpTrackCaption / UInterpTrackStation   (UInterpTrack::UpdateTrack, vtable +324 = slot 81)
// ---------------------------------------------------------------------------------------------------------------------

#if RECOMP_PENDING_DECLS
// 0x11175FA0 UInterpTrackCaption::UpdateTrack  vtable +324 (slot 81)
// Runs while the matinee plays. The group's actor is the player controller; whenever the caption text active at the new
// position differs from the one at the previous position (or the matinee jumped / went backwards) the controller's
// SetCaption event is fired with the new text. The last position is remembered in the track instance.
void UInterpTrackCaption::UpdateTrack(FLOAT NewPosition, UInterpTrackInst* TrInst, UBOOL bJump)
{
    UInterpGroupInst* GrInst = CastChecked<UInterpGroupInst>(TrInst->GetOuter()); // 0x10DFDFF0
    UInterpTrackInstCaption* CapInst = CastChecked<UInterpTrackInstCaption>(TrInst); // 0x11172D00

    // 0x10DEBC90 = UInterpGroupInst::GetGroupActor (GroupActor +0x48, NULL when bDeleteMe)
    AHuxleyPlayerController* PC = Cast<AHuxleyPlayerController>(GrInst->GetGroupActor()); // 0x111600C0
    if (PC)
    {
        const FString& NewText = GetLocalizedTextAtTime(NewPosition); // 0x1116F990
        if (NewPosition <= CapInst->LastUpdatePosition || bJump
            || appStricmp(*GetLocalizedTextAtTime(CapInst->LastUpdatePosition), *NewText) != 0) // 0x1095FCB0
        {
            PC->eventSetCaption(NewText); // 0x11173430 (copies the string, then runs the script event SetCaption)
        }
    }
    CapInst->LastUpdatePosition = NewPosition;
}

// 0x11176040 UInterpTrackStation::UpdateTrack  vtable +324 (slot 81)
// Only remembers the position; the two casts keep their (fatal) type checks.
void UInterpTrackStation::UpdateTrack(FLOAT NewPosition, UInterpTrackInst* TrInst, UBOOL bJump)
{
    CastChecked<UInterpGroupInst>(TrInst->GetOuter()); // 0x10DFDFF0, result unused
    CastChecked<UInterpTrackInstStation>(TrInst)->LastUpdatePosition = NewPosition; // 0x11172F40
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// CloneSequence (engine helper, "class USequence * __cdecl CloneSequence(class USequence *,class UObject *)") and
// AHuxleyGame::LoadKismetSequence
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
// FArchiveObjectReferenceChanger (CloneSequence's local archive) is declared in recomp/Inc/HuxleyNativeOnly.h;
// its operator<< (0x11170EC0) is defined in HuxleyGame_C.cpp. Moved there at integration.
}

// 0x11176170 CloneSequence(USequence* Source, UObject* NewOuter)   (__usercall: Source in a register, NewOuter on the stack)
// Deep-copies a Kismet sequence under NewOuter. The new sequence is constructed from Source as its template (name kept),
// its SequenceObjects are emptied, then each child is copied (sub-sequences recursively, everything else by construction
// with the child as template) and appended; a map old -> new is built on the way and finally used to re-point every
// object reference inside the copy at the copies.
static USequence* CloneSequence(USequence* Source, UObject* NewOuter)
{
    // GetFName(): "<uninitialized>" when the object has no index
    const FName SourceName = Source->GetFName();
    USequence* NewSequence = Cast<USequence>(UObject::StaticConstructObject(Source->GetClass(), NewOuter, SourceName, 0, Source, GError)); // Cast = 0x10BA82E0

    TMap<UObject*, UObject*> ReplacementMap; // starts with a hash size of 8
    NewSequence->SequenceObjects.Empty();    // Num = 0, storage released (+0xD4/+0xD8/+0xDC)
    ReplacementMap.Set(Source, NewSequence); // 0x11172720

    for (INT i = 0; i < Source->SequenceObjects.Num(); i++)
    {
        USequenceObject* Child = Source->SequenceObjects(i);
        USequenceObject* NewChild;
        if (Child->IsA(USequence::StaticClass()))
        {
            NewChild = CloneSequence((USequence*)Child, NewSequence);
        }
        else
        {
            NewChild = Cast<USequenceObject>(
                UObject::StaticConstructObject(Child->GetClass(), NewSequence, Child->GetFName(), 0, Child, GError)); // Cast = 0x10EDC3B0
        }
        NewSequence->SequenceObjects.AddItem(NewChild);
        ReplacementMap.Set(Child, NewChild);
    }

    FArchiveObjectReferenceChanger Changer(&ReplacementMap, NewSequence);
    NewSequence->Serialize(Changer); // vtable +48
    return NewSequence;
}

// 0x11176490 AHuxleyGame::LoadKismetSequence  vtable +800 (slot 200)  (.uc: native function Sequence LoadKismetSequence(Sequence Sequence))
// Instances a Kismet sequence into the running level once: a repeat call for the same source returns the earlier copy
// (DynamicSequences). The copy is parented to the persistent level's game sequence, registered in its SequenceObjects and
// NestedSequences, and started right away when play has already begun.
USequence* AHuxleyGame::LoadKismetSequence(USequence* Sequence)
{
    if (GWorld == NULL)
    {
        return NULL;
    }
    ULevel* PersistentLevel = GWorld->PersistentLevel; // GWorld+0x58
    if (Sequence == NULL || PersistentLevel == NULL)
    {
        return NULL;
    }

    for (INT i = 0; i < DynamicSequences.Num(); i++)
    {
        if (DynamicSequences(i).OriginalSequence == Sequence)
        {
            return DynamicSequences(i).ClonedSequence;
        }
    }

    USequence* GameSequence = PersistentLevel->GetGameSequence(); // 0x10C79930 (GameSequences(0) or NULL; not tested)
    USequence* Clone = CloneSequence(Sequence, GameSequence);
    Clone->ParentSequence = GameSequence; // +0x4C in the exe (see NOTES: the 490 layout puts it elsewhere)
    GameSequence->SequenceObjects.AddUniqueItem(Clone); // 0x10AD82B0 (+0xD4)
    GameSequence->NestedSequences.AddUniqueItem(Clone); // 0x10AD3F20 (+0xEC)
    if (WorldInfo->bBegunPlay) // this+0xA0 -> +0x29C bit 3 (3240 AWorldInfo: bit 3 = bBegunPlay)
    {
        Clone->BeginPlay(); // vtable +0x194 (slot 101): name is a GUESS, see NOTES
    }

    FDynamicSequence* Entry = new(DynamicSequences) FDynamicSequence;
    Entry->OriginalSequence = Sequence;
    Entry->ClonedSequence = Clone;
    return Clone;
}

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyQuestMapInfo
// ---------------------------------------------------------------------------------------------------------------------

// 0x111765A0 (name is mine; static helper). Resolves the lazily bound ULevelStreamingKismet of a rally point: returns the
// stored pointer when set, otherwise finds the streaming level whose PackageName equals LevelName (in a Play-In-Editor world
// the name is first prefixed "UEDPIE_"), stores it in the slot and returns it. NAME_None gives NULL.
static ULevelStreamingKismet* FindRallyPointStreamingLevel(ULevelStreamingKismet*& StreamingLevel, FName LevelName)
{
    if (StreamingLevel)
    {
        return StreamingLevel;
    }
    if (LevelName == NAME_None)
    {
        return StreamingLevel;
    }

    FName PackageName = LevelName;
    if (GIsPlayInEditorWorld) // dword_123A6440
    {
        PackageName = FName(*FString::Printf(TEXT("UEDPIE_%s"), *LevelName.ToString()));
    }

    for (TObjectIterator<ULevelStreamingKismet> It; It; ++It) // 0x111727A0 / 0x11166E20 walk GObjObjects
    {
        if (It->PackageName == PackageName)
        {
            StreamingLevel = *It;
            break;
        }
    }
    return StreamingLevel;
}

// 0x11176720 UHuxleyQuestMapInfo::LoadRallyPointLevel  vtable +280 (slot 70)  (.uc: function bool LoadRallyPointLevel(int RallyPointIndex))
// Streams in (and makes visible, blocking) the sub-level of a rally point, tells every player controller about it, and
// enables every PlayerStart that lives in that level.
UBOOL UHuxleyQuestMapInfo::LoadRallyPointLevel(INT RallyPointIndex)
{
    if (RallyPointIndex >= RallyPoints.Num())
    {
        // 0x1096B8C0 on global 0x1239AB70 (GWarn, a guess): FFeedbackContext::Log(msg), event id 760
        GWarn->Log(*FString::Printf(TEXT("Failed to find Rally Point %d"), RallyPointIndex));
        return FALSE;
    }

    FRallyPoint& RallyPoint = RallyPoints(RallyPointIndex);
    ULevelStreamingKismet* Level = FindRallyPointStreamingLevel(RallyPoint.StreamingLevel, RallyPoint.LevelName);
    if (Level == NULL)
    {
        GWarn->Log(*FString::Printf(TEXT("Failed to find Streaming level for Rally Point %d"), RallyPointIndex));
        return FALSE;
    }

    // dword at +0x68: |= 0x38 = bShouldBeLoaded | bShouldBeVisible | bShouldBlockOnLoad
    Level->bShouldBeLoaded = TRUE;
    Level->bShouldBeVisible = TRUE;
    Level->bShouldBlockOnLoad = TRUE;
    while (!Level->bIsVisible) // bit 0 = bIsVisible
    {
        GWorld->UpdateLevelStreaming(NULL); // 0x10ADFA70
        UObject::FlushAsyncLoading();       // 0x109D6CB0 -> 0x109D69F0 ("Flushing async loaders")
    }

    // GWorld->GetWorldInfo()->ControllerList (+0x374), linked through +0x1D0 (NextController)
    for (AController* C = GWorld->GetWorldInfo()->ControllerList; C; C = C->NextController)
    {
        APlayerController* PC = Cast<APlayerController>(C); // 0x10AC12C0
        if (PC)
        {
            // 0x... generated event wrapper (FindFunctionChecked + ProcessEvent): script event LevelStreamingStatusChanged
            PC->eventLevelStreamingStatusChanged(Level, Level->bShouldBeLoaded, Level->bShouldBeVisible, TRUE);
        }
    }

    // The exe keeps a pointer to the GetName() buffer after the temporary FString is destroyed (dangling); the intent is a
    // plain name comparison, written that way here.
    const FString LevelObjectName = Level->GetName();

    for (FActorIterator It; It; ++It) // 0x10AD0490 / 0x10AD0650
    {
        if (It->IsA(APlayerStart::StaticClass()))
        {
            AActor* Actor = *It;
            for (UObject* Outer = Actor->GetOuter(); Outer; Outer = Outer->GetOuter())
            {
                if (appStricmp(*Outer->GetName(), *LevelObjectName) == 0)
                {
                    ((APlayerStart*)Actor)->bEnabled = TRUE; // dword at +0x2A0, bit 0
                    break;
                }
            }
        }
    }
    return TRUE;
}

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyTcpNetDriver / UHuxleyP2PNetDriver
// ---------------------------------------------------------------------------------------------------------------------

// 0x11176E00 UHuxleyTcpNetDriver::TickFlush  vtable +304 (slot 76), inherited by UHuxleyP2PNetDriver
// Once StatPeriod seconds have passed since StatUpdateTime, logs one "NetStat In(rate :: average :: max) Out(...)" line per
// tracked connection (rates in bytes/sec, average over the last 20 reports, max since the ring wrapped), clears the byte
// counters and logs the sum of the averages; then runs UNetDriver::TickFlush (which advances StatUpdateTime).
void UHuxleyTcpNetDriver::TickFlush()
{
    const DOUBLE Elapsed = Time - StatUpdateTime;
    if (Elapsed > (DOUBLE)StatPeriod)
    {
        const FLOAT ElapsedF = (FLOAT)Elapsed; // stored as a float in the exe, then widened again
        FLOAT TotalIn = 0.f;
        FLOAT TotalOut = 0.f;

        const FMap_Mirror& StatsMap = *(const FMap_Mirror*)&ObjectStats;   // pair array walked directly, as the exe does
        FHuxleyNetStatPair* Pairs = (FHuxleyNetStatPair*)StatsMap.Pairs; // this+348
        for (INT i = 0; i < StatsMap.PairNum; i++) // PairNum at this+352
        {
            FHuxleyNetStat& S = Pairs[i].Value;

            // receive side
            const FLOAT InRateF = (FLOAT)((DOUBLE)S.InBytes / (DOUBLE)ElapsedF);
            const INT InRate = (INT)InRateF;
            const UINT InSlot = (UINT)S.InRingIndex % 20u;
            S.InRingIndex++;
            if (InSlot == 0)
            {
                S.InMax = 0.0;
            }
            S.InSum = S.InSum - (DOUBLE)S.InRing[InSlot] + (DOUBLE)InRate;
            S.InRing[InSlot] = InRate;
            if ((DOUBLE)InRate > S.InMax)
            {
                S.InMax = (DOUBLE)InRate;
            }

            // send side
            const FLOAT OutRateF = (FLOAT)((DOUBLE)S.OutBytes / (DOUBLE)ElapsedF);
            const INT OutRate = (INT)OutRateF;
            const UINT OutSlot = (UINT)S.OutRingIndex % 20u;
            S.OutRingIndex++;
            if (OutSlot == 0)
            {
                S.OutMax = 0.0;
            }
            S.OutSum = S.OutSum - (DOUBLE)S.OutRing[OutSlot] + (DOUBLE)OutRate;
            S.OutRing[OutSlot] = OutRate;
            if ((DOUBLE)OutRate > S.OutMax)
            {
                S.OutMax = (DOUBLE)OutRate;
            }

            // event id 855 is a Huxley-added log category (not NAME_DevNet = 772)
            GLog->Logf((EName)855, TEXT("NetStat In(%i :: %5.2f :: %5.2f) Out(%i :: %5.2f :: %5.2f)"),
                (INT)(FLOAT)((DOUBLE)S.InBytes / (DOUBLE)ElapsedF), S.InSum / 20.0, S.InMax,
                (INT)(FLOAT)((DOUBLE)S.OutBytes / (DOUBLE)ElapsedF), S.OutSum / 20.0, S.OutMax);

            S.InBytes = 0;
            S.OutBytes = 0;
            TotalIn = (FLOAT)(S.InSum / 20.0 + (DOUBLE)TotalIn);
            TotalOut = (FLOAT)(S.OutSum / 20.0 + (DOUBLE)TotalOut);
        }

        if (TotalIn != 0.f || TotalOut != 0.f)
        {
            GLog->Logf((EName)855, TEXT("NetStat Total  InBytes(%5.2f) OutBytes(%5.2f)"), (DOUBLE)TotalIn, (DOUBLE)TotalOut);
        }
    }

    UTcpNetDriver::TickFlush(); // 0x10AFE780 (UNetDriver::TickFlush)
}

// 0x111770C0 UHuxleyP2PNetDriver::InitListen  vtable +300 (slot 75)
// When the client has a P2P socket reserved (shared state socket with flag 1) the host listens on THAT socket instead of
// creating a new one: the flag is cleared, the same socket options as UTcpNetDriver::InitBase are applied, no bind happens
// (the socket is already bound), and the URL is updated with the local address and port. In every other case this is
// UTcpNetDriver::InitListen (0x10951200).
UBOOL UHuxleyP2PNetDriver::InitListen(FNetworkNotify* InNotify, FURL& ListenURL, FString& Error)
{
    if (g_lpClientTcpLink == NULL
        || GetHuxleyP2PSharedState()->ReservedSocket == NULL // 0x11121C30 +0x5C
        || HuxleySocketP2PFlag(GetHuxleyP2PSharedState()->ReservedSocket) != 1)
    {
        return UTcpNetDriver::InitListen(InNotify, ListenURL, Error);
    }

    HuxleySocketP2PFlag(GetHuxleyP2PSharedState()->ReservedSocket) = 0;
    InitConnectionClass(); // vtable +280 (slot 70); result ignored
    Notify = InNotify;     // this+0x5C
    Socket = (FSocket*)GetHuxleyP2PSharedState()->ReservedSocket; // this+0x158

    debugf(TEXT("%s [P2P] Bind FSocket in InitListen.."), appTimestamp()); // 0x1097F210 = "<date> <time>"

    if (Socket == NULL)
    {
        Error = FString::Printf(TEXT("WinSock: socket failed (%i)"), GSocketSubsystem->GetLastErrorCode());
        return FALSE;
    }
    if (!GSocketSubsystem->RequiresChatDataBeSeparate() && !Socket->SetBroadcast(TRUE))
    {
        Error = FString::Printf(TEXT("%s: setsockopt SO_BROADCAST failed (%i)"), TEXT("WinSock"), GSocketSubsystem->GetLastErrorCode());
        return FALSE;
    }
    if (!Socket->SetReuseAddr(TRUE))
    {
        debugf(TEXT("setsockopt with SO_REUSEADDR failed"));
    }
    if (!Socket->SetRecvErr(TRUE))
    {
        debugf(TEXT("setsockopt with IP_RECVERR failed"));
    }

    INT RecvSize = 0x20000;
    INT SendSize = 0x20000;
    Socket->SetReceiveBufferSize(0x20000, RecvSize);
    Socket->SetSendBufferSize(0x20000, SendSize);
    debugf(NAME_Init, TEXT("%s: Socket queue %i / %i"), TEXT("WinSock"), RecvSize, SendSize);

    LocalAddr.SetIp(getlocalbindaddr(*GLog));
    LocalAddr.SetPort(0);
    Parse(appCmdLine(), TEXT("PORT="), ListenURL.Port); // 0x10969FB0
    LocalAddr.SetPort(ListenURL.Port);
    // (the exe also computes ntohs(LocalAddr.GetPort()) here and drops it)

    if (!Socket->SetNonBlocking(TRUE))
    {
        Error = FString::Printf(TEXT("%s: SetNonBlocking failed (%i)"), TEXT("WinSock"), GSocketSubsystem->GetLastErrorCode());
        return FALSE;
    }

    ListenURL.Host = LocalAddr.ToString(FALSE);
    ListenURL.Port = LocalAddr.GetPort();
    debugf(NAME_DevNet, TEXT("TcpNetDriver on port %i"), ListenURL.Port);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------------------------------
// Battle-zone data classes: slot 22 (+88) = UObject::PostEditChange(UProperty*)
// ---------------------------------------------------------------------------------------------------------------------

#if RECOMP_PENDING_DECLS
// 0x11178260 UHuxleyBattleZoneBandwidthData::PostEditChange  vtable +88 (slot 22)
// Editing the category enum refreshes the derived BattleZoneCategory; every edit re-derives the row index. The base called
// at the end is UObject's (0x1099F910), not UHuxleyTableEntryData's override at 0x1115D7C0.
void UHuxleyBattleZoneBandwidthData::PostEditChange(UProperty* PropertyThatChanged)
{
    if (PropertyThatChanged && appStricmp(*PropertyThatChanged->GetName(), TEXT("BattleZoneCategory_Editor")) == 0)
    {
        eventUpdateCategory();
    }
    eventSetDataTableEntryIndex();
    UObject::PostEditChange(PropertyThatChanged);
}

// 0x11178450 UHuxleyBattleZoneData::PostEditChange  vtable +88 (slot 22)
// Level -> Evaluate; GameType_Editor -> UpdateGameType (0x11178420); BaseBattleZoneSpecies_Editor ->
// UpdateBaseBattleZoneSpecies (0x111783F0). Then the same row-index refresh and UObject base call as above.
void UHuxleyBattleZoneData::PostEditChange(UProperty* PropertyThatChanged)
{
    if (PropertyThatChanged)
    {
        if (appStricmp(*PropertyThatChanged->GetName(), TEXT("Level")) == 0)
        {
            eventEvaluate();
        }
        else if (appStricmp(*PropertyThatChanged->GetName(), TEXT("GameType_Editor")) == 0)
        {
            eventUpdateGameType();
        }
        else if (appStricmp(*PropertyThatChanged->GetName(), TEXT("BaseBattleZoneSpecies_Editor")) == 0)
        {
            eventUpdateBaseBattleZoneSpecies();
        }
    }
    eventSetDataTableEntryIndex();
    UObject::PostEditChange(PropertyThatChanged);
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// Small virtuals
// ---------------------------------------------------------------------------------------------------------------------

#if RECOMP_PENDING_DECLS
// 0x11177DE0 AHuxleyDynamicPhysicsVolume vtable +812 (slot 203, new)  returns an FVector (hidden result pointer, retn 4)
// Origin of the brush component's bounds (component +0xD8), or the zero vector without a brush. The member read at
// this+0x1D8 is taken to be ABrush::BrushComponent and +0xD8 UPrimitiveComponent::Bounds.Origin: a GUESS (offsets only).
// The method name is mine.
FVector AHuxleyDynamicPhysicsVolume::GetBrushBoundsOrigin()
{
    FVector Result(0.f, 0.f, 0.f);
    if (BrushComponent)
    {
        Result = BrushComponent->Bounds.Origin;
    }
    return Result;
}

// 0x11178170 AHuxleyMMOAnotherPlayer vtable +872 (slot 218)  AController::WantsLedgeCheck (from the 2007 AController slot order:
// UpdatePawnRotation is slot 224, WantsLedgeCheck lands on 218). Remote players never check for ledges.
UBOOL AHuxleyMMOAnotherPlayer::WantsLedgeCheck()
{
    return FALSE;
}
#endif
