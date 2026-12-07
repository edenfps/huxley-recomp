// HuxleyEngine slice 03 (idx 103-126, 0x1119FEC0-0x111A2B50+, huxleyengine.c lines 3781-6810).
// Mostly compiler-generated (scalar deleting destructors, TArray<T>::Remove(Index,Count) instantiations, TArray dtors,
// inline constructors, IMPLEMENT_CLASS pieces; all listed in NOTES only). Real source here:
//   - UHuxleyGameViewportClient::Draw (actor-name overlay, STAT GENERIC watch list, NETSTAT overlay)
//   - UHuxleyGameViewportClient::Exec (DumpSequence, ShowPrimitive/HidePrimitive, STAT GENERIC/TICK, FSET/FUNSET/FGET,
//     NETSTAT, ProcessMemory, FPSWarning, SHOW ACTORNAMES, SHOW AGGRO)
//   - UHuxleyLocalPlayer::Exec (RESOURCEMEMORYUSAGEBY report, forwarding of unknown commands to ServerAdmin)
//   - two helpers (package-registration into the engine slot, debug flag set/clear)
// This slice contains none of the three ClientTcpLink forwarders and not InitPacketTypeFunctions.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyEngine_03.types.h"
#include <psapi.h>

// ---------------------------------------------------------------------------------------------------------------------
// Globals used by this slice (defined elsewhere in the exe's static data; names are descriptive).
// ---------------------------------------------------------------------------------------------------------------------
extern UClass*             GHuxleyActorNamesClass;     // 0x123F04A0  class filter of "SHOW ACTORNAMES"; NULL = overlay off
extern UBOOL               GHuxleyActorNamesWithTag;   // 0x123F04A4  "WITHTAG": label becomes Name(Tag)
extern FString             GHuxleyActorNamesFilter;    // 0x123F0704  optional exact actor-name filter ("" = none)
extern UBOOL               GHuxleyWatchActive;         // 0x123F0700  STAT GENERIC watch overlay on
extern UBOOL               GHuxleyNetStatOverlay;      // 0x123F0488  "NETSTAT" overlay on
extern UBOOL               GHuxleyFPSWarning;          // 0x123F0494  "FPSWarning" log enabled (read by 0x1119A980)
extern FHuxleyWatchList    GHuxleyWatchList;           // 0x123F04F8
extern TMap<FString, INT>  GHuxleyFlags;               // 0x123761C8  FSET/FUNSET/FGET flags (keys upper-case); one map shared with HuxleyEngine_01.cpp (link wave 1: was GHuxleyDebugFlags)
#define GHuxleyDebugFlags GHuxleyFlags
extern INT                 GHuxleyTickLock;            // 0x123761FC  "STAT TICK LOCK"
extern INT                 GHuxleyTickLimit;           // 0x123761F8  "STAT TICK <n>"
extern INT                 GHuxleyTickStatEnabled;     // 0x123F049C  mirror of stat record 10002 +60
// 0x12370778 is the engine's GMaxTextureMipCount (RHI.h; D3D9 lowers it on small-texture GPUs) - no Huxley copy
// 0x123F0724 data / 0x123F0728 num: one process-wide array of 36-byte records, defined once as GHuxClientContexts (slice 02 name,
// HuxleyEngine_Link.cpp). Link wave 1: GHuxleyEngineSlots / GHuxleyEngineSlotCount were bare names for its Data / ArrayNum.
extern TArray<FHuxClientContext> GHuxClientContexts;
#define GHuxleyEngineSlots     ((FHuxleyEngineSlot*)GHuxClientContexts.GetData())
#define GHuxleyEngineSlotCount GHuxClientContexts.Num()

// ---------------------------------------------------------------------------------------------------------------------
// Callees outside this slice (names descriptive; addresses are the exe's).
// ---------------------------------------------------------------------------------------------------------------------
extern void   DumpSequence(USequence* MainSeq);                               // 0x10B85570 DumpSequence(%s): SequenceObjects ... (UnSequence.cpp:8282); defined in the private engine tree (Port3240_engine.cpp, Engine); link wave 1: was HuxleyDumpSequence
extern UBOOL  HuxleyFlagIsSet(const FString& Name);                           // 0x1119B970 (HuxleyEngine_01.cpp): upper-cases Name, TMap lookup (link wave 1: was HuxleyGetDebugFlag)
// 0x1095FD00 = GStatManager.GetGroup(id) (link wave 1: was HuxleyFindStatRecord); the record's +60 is FStatGroup::bShowGroup.
// 0x10964780 = FStatManager::Exec (link wave 1: was HuxleyExecStat), the generic "STAT ..." handler.
extern UObject* HuxleyCastAggroComponent(UObject* Component);                 // 0x1119A040 Cast<> of an AActor::Components entry
extern void   HuxleySortResourceRecords(FHuxleyResourceRecord* Data, INT Num);// 0x1119FBD0 (sort for the report)
// 0x10A2C290 = FUntypedBulkData::GetBulkDataSize() on the mip (link wave 1: was HuxleyGetMipBulkSize).
#define HuxleyGetMipBulkSize(Mip) (((FUntypedBulkData*)(Mip))->GetBulkDataSize())
// 0x10F65C70 = UTexture2D::GetStreamableList(): head of the engine's streamable-texture list (link wave 1: was
// HuxleyGetStreamableTextureList).
extern void   HuxleyRegisterPackageName(FHuxleyEngineSlot* Slot, const TCHAR* PackageName, UPackage* Package); // 0x1119F670 (TMap<FString,UPackage*>::Set on Slot->Packages)

// Raw virtual call helpers (x86 __thiscall). 64BIT: vtable offsets are 4-byte slots in the exe.
static inline void CallVirtualVoid(void* Object, INT VtableOffset)
{
    typedef void (__thiscall* FVoid)(void*);
    ((FVoid)(*(DWORD**)Object)[VtableOffset / 4])(Object);
}
static inline void CallVirtualBool(void* Object, INT VtableOffset, UBOOL bValue)
{
    typedef void (__thiscall* FBool)(void*, UBOOL);
    ((FBool)(*(DWORD**)Object)[VtableOffset / 4])(Object, bValue);
}
static inline INT CallVirtualInt(void* Object, INT VtableOffset)
{
    typedef INT (__thiscall* FInt)(void*);
    return ((FInt)(*(DWORD**)Object)[VtableOffset / 4])(Object);
}

// ---------------------------------------------------------------------------------------------------------------------
// Generated, one line each (see NOTES for the full table):
//   0x1119FEC0 UTextComponent scalar deleting dtor (vtbl +8), 0x1119FF50 UHuxleyLocalPlayer scalar deleting dtor (vtbl +8),
//   0x1119FEF0 ~UHuxleyLocalPlayer body, 0x111A0020 UHuxleyEditorPlayer scalar deleting dtor (vtbl +8),
//   0x111A0050/0x111A0200/0x111A03B0/0x111A1190/0x111A1340 TArray<T>::Remove(Index,Count) (element sizes 12,12,16,24,32),
//   0x111A0FD0/0x111A1630/0x111A16C0/0x111A1750 TArray<T>::Empty+free, 0x111A1060 TMap<FName,..>::Set helper,
//   0x111A14F0 TArray<20-byte struct>::operator=, 0x111A15B0/0x111A15D0 inline ctors of UHuxleySpriteComponent/UTextComponent,
//   0x111A15F0 empty UHuxleyLocalPlayer StaticConstructor, 0x111A2A50 UHuxleyLocalPlayer::GetPrivateStaticClass (IMPLEMENT_CLASS)
// ---------------------------------------------------------------------------------------------------------------------

// ---------------------------------------------------------------------------------------------------------------------
// Engine slot / package registration
// ---------------------------------------------------------------------------------------------------------------------

// 0x111A0EF0 (cdecl free function; called from 0x10ADFA70 and from UHuxleyGameEngine slot 103 0x111A45A0)
// Finds the engine slot whose Engine is GEngine and records the package in that slot's name map (key = the package's
// name). Does nothing when no slot matches.
void HuxleyEngine_RegisterLoadedPackage(UPackage* Package)
{
    for (INT SlotIndex = 0; SlotIndex < GHuxleyEngineSlotCount; SlotIndex++)
    {
        if (GHuxleyEngineSlots[SlotIndex].Engine == GEngine)
        {
            HuxleyRegisterPackageName(&GHuxleyEngineSlots[SlotIndex], *Package->GetName(), Package);
            return;
        }
    }
}

// 0x111A17E0 (cdecl free function; called twice from UHuxleyGameViewportClient::Exec)
// FSET/FUNSET: sets or clears a named debug flag. The name is upper-cased first.
static void HuxleySetDebugFlag(const FString& Name, UBOOL bSet)
{
    FString UpperName = Name.ToUpper();     // 0x1094BF00 (assumed ToUpper: result is compared case-insensitively afterwards anyway)
    if (bSet)
    {
        if (!GHuxleyDebugFlags.Find(UpperName))   // 0x1119B030
        {
            GHuxleyDebugFlags.Set(*UpperName, 1);  // 0x10976900
        }
    }
    else
    {
        GHuxleyDebugFlags.Remove(*UpperName);      // 0x10978050 removes every pair whose key matches
    }
}

#if RECOMP_PENDING_DECLS

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyGameViewportClient
// ---------------------------------------------------------------------------------------------------------------------

// 0x111A0560  vtable (FViewportClient subobject, +0x44) slot 2 +8 = UGameViewportClient::Draw(FViewport*, FCanvas*)
// Makes sure the transient "CanvasObject" exists (a UHuxleyCanvas), runs the stock draw, then adds three debug overlays:
//  1. SHOW ACTORNAMES: for every local player with a controller, builds a scene view and prints the name (optionally
//     Name(Tag)) of every actor of the chosen class (and of the chosen name) at its projected screen position.
//  2. STAT GENERIC: the property watch list, when enabled.
//  3. NETSTAT: one line per net-stat record of the UHuxleyTcpNetDriver (average and max in/out rate).
void UHuxleyGameViewportClient::Draw(FViewport* Viewport, FCanvas* Canvas)
{
    if (!StaticFindObject(UCanvas::StaticClass(), GetTransientPackage(), TEXT("CanvasObject"), FALSE))
    {
        StaticConstructObject(UHuxleyCanvas::StaticClass(), GetTransientPackage(), FName(TEXT("CanvasObject")));
    }

    UGameViewportClient::Draw(Viewport, Canvas);   // 0x10B40EB0

    if (GHuxleyActorNamesClass)
    {
        UGameEngine* GameEngine = (UGameEngine*)GEngine;
        for (INT PlayerIndex = 0; PlayerIndex < GameEngine->GamePlayers.Num(); PlayerIndex++)
        {
            ULocalPlayer* Player = GameEngine->GamePlayers(PlayerIndex);
            if (Player->Actor)     // exe tests *(Player + 0x48); see NOTES (UPlayer::Actor is really at +0x48)
            {
#if RECOMP_ENGINE_3240
                // 0x10EA8AB0: (Viewport, Scene, ShowFlags lo, hi, TimeSeconds, DeltaSeconds, RealTimeSeconds,
                //              DynamicShadowStats*, bDeferClear=0, bClearScene=1, bResolveScene=1, 1, Gamma=1.0)
                // this tree's FSceneViewFamilyContext has no DeltaSeconds / fourth flag; the stats pointer is chosen like UGameViewportClient::Draw
                FSceneViewFamilyContext ViewFamily(Viewport, GWorld->Scene, ShowFlags, GWorld->GetTimeSeconds(),
                    GWorld->GetRealTimeSeconds(), GWorld->bGatherDynamicShadowStatsSnapshot ? &GWorld->DynamicShadowStats : NULL, FALSE, TRUE, TRUE, 1.0f);
#else
                FSceneViewFamilyContext ViewFamily(Viewport, GWorld->Scene, ShowFlags, GWorld->GetTimeSeconds(), GWorld->GetRealTimeSeconds(),
                    NULL, FALSE, TRUE, TRUE, 1.0f);
#endif
                FVector ViewLocation;
                FRotator ViewRotation;
                FSceneView* View = Player->CalcSceneView(&ViewFamily, ViewLocation, ViewRotation, Viewport);   // 0x10B3BD60

                for (FActorIterator It; It; ++It)
                {
                    AActor* Actor = *It;
                    // Class filter: the actor must be of (derived from) GHuxleyActorNamesClass.
                    UBOOL bShow = Actor->IsA(GHuxleyActorNamesClass);
                    // Name filter: when set, the actor name must match it (case-insensitive).
                    if (bShow && appStricmp(*GHuxleyActorNamesFilter, TEXT("")) != 0)
                    {
                        if (appStricmp(*Actor->GetName(), *GHuxleyActorNamesFilter) != 0)
                        {
                            bShow = FALSE;
                        }
                    }
                    if (bShow)
                    {
                        FPlane ScreenPos = View->Project(Actor->Location);     // 0x10EA68E0 on the Actor+0xEC location
                        if (ScreenPos.W > 0.f && ScreenPos.X > -1.f && ScreenPos.X < 1.f && ScreenPos.Y > -1.f && ScreenPos.Y < 1.f)
                        {
                            FLOAT HalfSizeX = (FLOAT)((UINT)Viewport->GetSizeX() >> 1);   // viewport vtable +8
                            FLOAT HalfSizeY = (FLOAT)((UINT)Viewport->GetSizeY() >> 1);   // viewport vtable +12
                            INT ScreenX = (INT)(HalfSizeX + HalfSizeX * ScreenPos.X);
                            INT ScreenY = (INT)(ScreenPos.Y * -1.0 * HalfSizeY + HalfSizeY);

                            FString Label = Actor->GetName();
                            if (GHuxleyActorNamesWithTag == 1)
                            {
                                Label = FString::Printf(TEXT("%s(%s)"), *Actor->GetName(), *Actor->Tag.ToString());
                            }
                            // PORT3240: retail 0x111A0AA7: 0xFFFAFA32 (ARGB), converted through FLinearColor(FColor) (0x10A1E590)
                            FLinearColor TextColor(FColor(250, 250, 50, 255));
                            DrawShadowedString(Canvas, (FLOAT)ScreenX, (FLOAT)ScreenY, *Label, GEngine->SmallFont, TextColor);	// PORT3240: retail 0x111A0BAD -> DrawShadowedString 0x10CB8DA0
                        }
                    }
                }
                // ~FSceneViewFamilyContext (0x10EAC740) is generated
            }
        }
    }

    if (GHuxleyWatchActive)
    {
        GHuxleyWatchList.Draw(Canvas, 0, 0);       // 0x1119B9B0
    }

    if (GHuxleyNetStatOverlay)
    {
        UHuxleyTcpNetDriver* Driver = Cast<UHuxleyTcpNetDriver>(GWorld->NetDriver);   // 0x1118EC00 on GWorld+0x1F8
        if (Driver)
        {
            // The exe walks the TMap pair array directly (Data at Driver+0x15C, Num at +0x160).
            const FMap_Mirror& StatsMap = *(const FMap_Mirror*)&Driver->ObjectStats;
            FHuxleyNetStatPair* Pairs = (FHuxleyNetStatPair*)StatsMap.Pairs;
            INT Y = 40;
            for (INT i = 0; i >= 0 && i < StatsMap.PairNum; i++)
            {
                FHuxleyNetStat& S = Pairs[i].Value;

                FString KeyText = FString::Printf(TEXT("%s: "), *Pairs[i].Key->GetName());
                FLinearColor KeyColor(0.f, 1.f, 0.f, 1.f);
                INT NextX = DrawShadowedString(Canvas, 4.0f, (FLOAT)Y, *KeyText, GEngine->SmallFont, KeyColor) + 4;	// PORT3240: retail 0x111A0D5A DrawShadowedString

                FString StatText = FString::Printf(TEXT("%d (%d)/%d (%d)"),
                    (INT)(S.InSum / 20.0), (INT)S.InMax, (INT)(S.OutSum / 20.0), (INT)S.OutMax);
                FLinearColor StatColor(0.2f, 1.f, 0.f, 1.f);
                DrawShadowedString(Canvas, (FLOAT)NextX, (FLOAT)Y, *StatText, GEngine->SmallFont, StatColor);	// PORT3240: retail 0x111A0E7D DrawShadowedString

                Y += 12;
            }
        }
    }
}

// 0x111A1890  vtable (FExec subobject, +0x48) slot 0 = UGameViewportClient::Exec(const TCHAR*, FOutputDevice&)
// The stock handler runs first and its result is what falls out at the end; the Huxley commands are checked afterwards,
// so a command the stock code already understood can still be seen here (the stock result is not consulted).
UBOOL UHuxleyGameViewportClient::Exec(const TCHAR* Cmd, FOutputDevice& Ar)
{
    UBOOL Result = UGameViewportClient::Exec(Cmd, Ar);   // 0x10B3D3E0
    const TCHAR* OriginalCmd = Cmd;

    // Primitive show-flag names (34 entries, 12 bytes each in the exe: name, low dword, high dword of EShowFlags).
    struct FShowPrimitiveEntry { const TCHAR* Name; DWORD Low; DWORD High; };
    static const FShowPrimitiveEntry Primitives[34] =
    {
        { TEXT("BOUNDS"),            0x00000000, 0x00000020 },
        { TEXT("BSP"),               0x00000000, 0x00000100 },
        { TEXT("BSPSPLIT"),          0x00000080, 0x00000000 },
        { TEXT("COLLISION"),         0x00000000, 0x00000004 },
        { TEXT("CONSTRAINTS"),       0x00000000, 0x00000400 },
        { TEXT("COVER"),             0x00000000, 0x40000000 },
        { TEXT("DECALINFO"),         0x00000004, 0x00000000 },
        { TEXT("DECALS"),            0x00000002, 0x00000000 },
        { TEXT("DYNAMICSHADOWS"),    0x00000020, 0x00000000 },
        { TEXT("FOG"),               0x00000000, 0x00000800 },
        { TEXT("FOLIAGE"),           0x00000000, 0x00001000 },
        { TEXT("HITPROXIES"),        0x00000000, 0x00080000 },
        { TEXT("LEVELCOLORATION"),   0x00000400, 0x00000000 },
        { TEXT("MESHEDGES"),         0x00000000, 0x00008000 },
        { TEXT("MISSINGCOLLISION"),  0x00000001, 0x00000000 },
        { TEXT("NAVNODES"),          0x00000000, 0x02000000 },
        { TEXT("PARTICLES"),         0x00000000, 0x04000000 },
        { TEXT("PATHS"),             0x00000000, 0x00004000 },
        { TEXT("PORTALS"),           0x00000000, 0x00040000 },
        { TEXT("POSTPROCESS"),       0x00000040, 0x00000000 },
        { TEXT("SHADOWFRUSTUMS"),    0x00000000, 0x00100000 },
        { TEXT("SKELMESHES"),        0x00000000, 0x00000200 },
        { TEXT("SPRITES"),           0x00000200, 0x00000000 },
        { TEXT("STATICMESHES"),      0x00000000, 0x00000040 },
        { TEXT("TERRAIN"),           0x00000000, 0x00000080 },
        { TEXT("TERRAINPATCHES"),    0x00000000, 0x20000000 },
        { TEXT("UNLITTRANSLUCENCY"), 0x00000000, 0x00020000 },
        { TEXT("ZEROEXTENT"),        0x00020000, 0x00000000 },
        { TEXT("NONZEROEXTENT"),     0x00010000, 0x00000000 },
        { TEXT("RIGIDBODY"),         0x00040000, 0x00000000 },
        { TEXT("TERRAINCOLLISION"),  0x00400000, 0x00000000 },
        { TEXT("DEFAULT"),           50344802,   67255234   },
        { TEXT("AGGRO"),             0x10000000, 0x00000000 },
        { TEXT("STREAMABLE"),        0x10000000, 0x00000000 },
    };

    if (ParseCommand(&Cmd, TEXT("DumpSequence")))
    {
        USequence* MainSeq = GWorld->GetGameSequence(NULL);   // 0x10ACF890 (asserts OwnerLevel)
        DumpSequence(MainSeq);                                // 0x10B85570
        return TRUE;
    }

    if (!ParseCommand(&Cmd, TEXT("SHOW")))
    {
        if (ParseCommand(&Cmd, TEXT("ShowPrimitive")))
        {
            INT Index = 0;
            while (!ParseCommand(&Cmd, Primitives[Index].Name))
            {
                if (++Index >= 34)
                {
                    return Result;
                }
            }
            ShowFlags |= (QWORD)Primitives[Index].Low | ((QWORD)Primitives[Index].High << 32);
            return TRUE;
        }
        if (ParseCommand(&Cmd, TEXT("HidePrimitive")))
        {
            INT Index = 0;
            while (!ParseCommand(&Cmd, Primitives[Index].Name))
            {
                if (++Index >= 34)
                {
                    return Result;
                }
            }
            ShowFlags &= ~((QWORD)Primitives[Index].Low | ((QWORD)Primitives[Index].High << 32));
            return TRUE;
        }
        if (ParseCommand(&Cmd, TEXT("STAT")))
        {
            FString SubCommand = ParseToken(Cmd, FALSE);
            if (SubCommand == TEXT("GENERIC"))
            {
                // STAT GENERIC [CLASS=x | TAG=x | NAME=x | <objectname> | NONE] [propertyname | [category]]
                UObject* Object = NULL;
                TCHAR Token[256];
                Token[0] = 0;
                UClass* ClassToWatch = NULL;
                if (ParseObject<UClass>(Cmd, TEXT("CLASS="), ClassToWatch, ANY_PACKAGE))   // 0x1099D1A0
                {
                    // first live instance of the class
                    for (FObjectIterator It(ClassToWatch); It && !Object; ++It)
                    {
                        if (!It->IsPendingKill())     // vtable +68 (slot 17), assumed IsPendingKill
                        {
                            Object = *It;
                        }
                    }
                }
                else if (!Parse(Cmd, TEXT("TAG="), Token, 256))                              // 0x109699B0
                {
                    if (Parse(Cmd, TEXT("NAME="), Token, 256))
                    {
                        Object = StaticFindObject(UObject::StaticClass(), ANY_PACKAGE, Token, FALSE);   // 0x109A48F0
                        TCHAR Skipped[256];
                        ParseToken(Cmd, Skipped, 256, FALSE);   // skips the NAME=... token
                    }
                    else
                    {
                        if (!ParseToken(Cmd, Token, 256, FALSE))     // 0x10968060
                        {
                            // nothing given: toggle the overlay (or complain when a name was given but not found)
                            if (Token[0])
                            {
                                Ar.Logf(TEXT("Cannot find object %s"), Token);
                            }
                            else
                            {
                                GHuxleyWatchActive ^= 1;
                            }
                            return TRUE;
                        }
                        Object = StaticFindObject(UObject::StaticClass(), ANY_PACKAGE, Token, FALSE);
                        if (appStricmp(Token, TEXT("NONE")) == 0)
                        {
                            GHuxleyWatchList.Clear();               // 0x111982F0
                            return TRUE;
                        }
                    }
                    goto ResolveWatch;
                }
                else
                {
                    // TAG=: first actor whose Tag matches
                    for (FActorIterator It; It && !Object; ++It)
                    {
                        FName TagName(Token, FNAME_Add);
                        AActor* Actor = *It;
                        if (Actor->Tag == TagName)
                        {
                            Object = Actor;
                        }
                    }
                }
                {
                    TCHAR Skipped[256];
                    ParseToken(Cmd, Skipped, 256, FALSE);       // skips the CLASS=/TAG= token
                }
ResolveWatch:
                if (Object)
                {
                    TCHAR PropertyToken[256];
                    PropertyToken[0] = 0;
                    ParseToken(Cmd, PropertyToken, 256, FALSE);
                    if (PropertyToken[0] == TEXT('[') || PropertyToken[0] == 0)
                    {
                        // no property named (or "[Category]"): every property of the object's class, optionally of one category
                        TCHAR* Close = appStrchr(PropertyToken, TEXT(']'));
                        if (Close)
                        {
                            *Close = 0;
                        }
                        for (TFieldIterator<UProperty> PropIt(Object->GetClass()); PropIt; ++PropIt)   // 0x1098B840 / 0x1098A470
                        {
                            UProperty* Property = *PropIt;
                            if (!PropertyToken[0] || Property->Category == FName(&PropertyToken[1], FNAME_Add))   // +0x5C of UProperty
                            {
                                if (!GHuxleyWatchList.HasWatch(Object, Property))
                                {
                                    GHuxleyWatchList.AddWatch(Object, Property);
                                }
                            }
                        }
                        GHuxleyWatchActive = TRUE;
                        return TRUE;
                    }
                    UProperty* Property = FindField<UProperty>(Object->GetClass(), FName(PropertyToken, FNAME_Add));   // 0x109A0FF0 / 0x1119A0A0
                    if (!Property)
                    {
                        Ar.Logf(TEXT("Unrecognized property %s"), PropertyToken);
                        return TRUE;
                    }
                    if (!GHuxleyWatchList.HasWatch(Object, Property))
                    {
                        GHuxleyWatchList.AddWatch(Object, Property);
                        GHuxleyWatchActive = TRUE;
                        return TRUE;
                    }
                    GHuxleyWatchActive = TRUE;
                    return TRUE;
                }
                if (Token[0])
                {
                    Ar.Logf(TEXT("Cannot find object %s"), Token);
                }
                else
                {
                    GHuxleyWatchActive ^= 1;
                }
                return TRUE;
            }
            if (SubCommand == TEXT("TICK"))
            {
                FString Param = ParseToken(Cmd, FALSE);
                if (Param != TEXT(""))
                {
                    if (Param == TEXT("LOCK"))
                    {
                        GHuxleyTickLock = TRUE;
                    }
                    else
                    {
                        GHuxleyTickLock = FALSE;
                        GHuxleyTickLimit = appAtoi(*Param);
                    }
                    INT StatId = 10002;
                    if (!GStatManager.GetGroup(StatId)->bShowGroup)
                    {
                        GStatManager.Exec(OriginalCmd, Ar);        // enable the stat group via the generic STAT handler
                    }
                }
                INT StatId = 10002;
                GHuxleyTickStatEnabled = GStatManager.GetGroup(StatId)->bShowGroup;
                return TRUE;
            }
            // unknown STAT subcommand: fall out with the stock result
        }
        else
        {
            if (ParseCommand(&Cmd, TEXT("TRACECALLS")))
            {
                Ar.Logf(TEXT("Call tracing is only supported under debug builds."));
                return TRUE;
            }
            if (ParseCommand(&Cmd, TEXT("FSET")))
            {
                HuxleySetDebugFlag(FString(Cmd), TRUE);
                Ar.Logf(TEXT("Flag %s set."), Cmd);
                return TRUE;
            }
            if (ParseCommand(&Cmd, TEXT("FUNSET")))
            {
                HuxleySetDebugFlag(FString(Cmd), FALSE);
                Ar.Logf(TEXT("Flag %s unset."), Cmd);
                return TRUE;
            }
            if (ParseCommand(&Cmd, TEXT("FGET")))
            {
                if (HuxleyFlagIsSet(FString(Cmd)))
                {
                    Ar.Logf(TEXT("Flag %s is set"), Cmd);       // sic: no full stop here, one in the "not set" message
                }
                else
                {
                    Ar.Logf(TEXT("Flag %s is not set."), Cmd);
                }
                return TRUE;
            }
            if (ParseCommand(&Cmd, TEXT("NETSTAT")))
            {
                GHuxleyNetStatOverlay = (GHuxleyNetStatOverlay == 0);
                return TRUE;
            }
            if (ParseCommand(&Cmd, TEXT("ProcessMemory")))
            {
                // NB: unlike its neighbours this command does not return TRUE; it falls out with the stock result.
                HANDLE Process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, GetCurrentProcessId());   // 0x410
                PROCESS_MEMORY_COUNTERS MemoryCounters;
                if (GetProcessMemoryInfo(Process, &MemoryCounters, 40) == 1)
                {
                    Ar.Logf(TEXT("Process Memory Info: %d KB"), (INT)(MemoryCounters.WorkingSetSize >> 10));
                }
                CloseHandle(Process);
            }
            else if (ParseCommand(&Cmd, TEXT("FPSWarning")))
            {
                Ar.Logf(TEXT("FPS Warning log is Enabled!."));
                GHuxleyFPSWarning = TRUE;
                return TRUE;
            }
        }
        return Result;
    }

    // "SHOW ..."
    if (!ParseCommand(&Cmd, TEXT("ACTORNAMES")))
    {
        if (ParseCommand(&Cmd, TEXT("AGGRO")))
        {
            ShowFlags ^= 0x10000000;
            UBOOL bAggroOn = (ShowFlags & 0x10000000) != 0;
            for (FActorIterator It; It; ++It)
            {
                AActor* Actor = Cast<AActor>(*It);          // 0x11199FE0
                if (Actor)
                {
                    for (INT ComponentIndex = 0; ComponentIndex < Actor->Components.Num(); ComponentIndex++)
                    {
                        UObject* Component = HuxleyCastAggroComponent(Actor->Components(ComponentIndex));
                        if (Component)
                        {
                            if (bAggroOn == 1)
                            {
                                CallVirtualVoid(Component, 456);              // vtable slot 114, unnamed
                            }
                            CallVirtualBool(Component, 476, bAggroOn == 0);   // vtable slot 119, unnamed
                        }
                    }
                }
            }
        }
        return Result;
    }

    // SHOW ACTORNAMES [WITHTAG] [classname | actorname]
    GHuxleyActorNamesFilter = TEXT("");
    GHuxleyActorNamesWithTag = ParseCommand(&Cmd, TEXT("WITHTAG"));
    TCHAR NameToken[512];
    if (ParseToken(Cmd, NameToken, 512, FALSE))
    {
        GHuxleyActorNamesClass = FindObject<UClass>(ANY_PACKAGE, NameToken);   // 0x109081B0
        if (GHuxleyActorNamesClass)
        {
            return TRUE;
        }
        GHuxleyActorNamesFilter = NameToken;       // not a class: treat it as an actor name
        GHuxleyActorNamesClass = AActor::StaticClass();   // 0x10941730
        return TRUE;
    }
    if (!GHuxleyActorNamesClass)
    {
        GHuxleyActorNamesClass = AActor::StaticClass();
        return TRUE;
    }
    GHuxleyActorNamesClass = NULL;
    return TRUE;
}

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyLocalPlayer
// ---------------------------------------------------------------------------------------------------------------------

// 0x111A2B50  vtable (FExec subobject, +0x44) slot 0 = ULocalPlayer::Exec(const TCHAR*, FOutputDevice&)
// "RESOURCEMEMORYUSAGEBY <Level|Character|Vehicle|Weapon|Particle|classname> [objectname] [STREAMING|NONSTREAMING]"
// (aliases RESOURCEMEMUSAGEBY, RESMEMUSAGEBY) reports the memory of the objects referenced from the chosen roots.
// Every other command goes to ULocalPlayer::Exec (0x10B3F7B0); when that fails, a player whose replication info is an
// admin gets the raw command line forwarded through the controller's ServerAdmin event.
UBOOL UHuxleyLocalPlayer::Exec(const TCHAR* Cmd, FOutputDevice& Ar)
{
    if (ParseCommand(&Cmd, TEXT("RESOURCEMEMORYUSAGEBY")) || ParseCommand(&Cmd, TEXT("RESOURCEMEMUSAGEBY")) || ParseCommand(&Cmd, TEXT("RESMEMUSAGEBY")))
    {
        FString ResourceType = ParseToken(Cmd, FALSE);
        TArray<UClass*> IncludeClasses;     // classes whose instances are the roots of the report
        TArray<UClass*> ExcludeClasses;     // classes the reference walk does not enter
        TArray<FString> TypeNames;          // filled for "Level" and otherwise unused (its dtor is the only other touch)

        if (appStricmp(*ResourceType, TEXT("Level")) == 0)
        {
            IncludeClasses.AddItem(AStaticMeshActor::StaticClass());        // 0x10C2DA60
            IncludeClasses.AddItem(ABrush::StaticClass());                   // 0x10B23F40
            IncludeClasses.AddItem(ULightMapTexture2D::StaticClass());      // 0x10F75C00
            IncludeClasses.AddItem(UShadowMapTexture2D::StaticClass());     // 0x10F797B0
            ExcludeClasses.AddItem(UParticleSystemComponent::StaticClass());// 0x10D82130
            ExcludeClasses.AddItem(UParticleSystem::StaticClass());         // 0x10D813B0
            TypeNames.AddItem(FString(TEXT("LightMapTexture2D")));
            TypeNames.AddItem(FString(TEXT("LightMap1D")));
            TypeNames.AddItem(FString(TEXT("ShadowMapTexture2D")));
            TypeNames.AddItem(FString(TEXT("Static-mesh vertex positions")));
            TypeNames.AddItem(FString(TEXT("Static-mesh UVs")));
            TypeNames.AddItem(FString(TEXT("Static-mesh vertex tangent bases")));
        }
        else if (appStricmp(*ResourceType, TEXT("Character")) == 0)
        {
            IncludeClasses.AddItem(FindObject<UClass>(ANY_PACKAGE, TEXT("HuxleyGame.HuxleyCharacter")));   // 0x109A3620
            IncludeClasses.AddItem(UParticleSystemComponent::StaticClass());
            IncludeClasses.AddItem(UParticleSystem::StaticClass());
        }
        else if (appStricmp(*ResourceType, TEXT("Vehicle")) == 0)
        {
            IncludeClasses.AddItem(AVehicle::StaticClass());                 // 0x10A69FE0 (class "Vehicle", config Game)
            IncludeClasses.AddItem(UParticleSystemComponent::StaticClass());
            IncludeClasses.AddItem(UParticleSystem::StaticClass());
        }
        else if (appStricmp(*ResourceType, TEXT("Weapon")) == 0)
        {
            IncludeClasses.AddItem(AWeapon::StaticClass());                  // 0x1095CE50 (class "Weapon", config Game)
        }
        else if (ResourceType == TEXT("Particle"))
        {
            IncludeClasses.AddItem(UParticleSystemComponent::StaticClass()); // 0x10A513D0
        }

        // Any other word: a class name (or CLASS=...).
        if (IncludeClasses.Num() == 0)
        {
            UClass* ResourceClass = NULL;
            if (!ParseObject<UClass>(Cmd, TEXT("CLASS="), ResourceClass, ANY_PACKAGE))   // 0x10969C30
            {
                ResourceClass = FindObject<UClass>(ANY_PACKAGE, *ResourceType);           // 0x109081B0
            }
            if (ResourceClass)
            {
                IncludeClasses.AddItem(ResourceClass);
                ResourceType = ResourceClass->GetName();
            }
        }
        if (IncludeClasses.Num() <= 0)
        {
            return TRUE;
        }

        // Roots that are never walked into.
        ExcludeClasses.AddItem(UWorld::StaticClass());      // 0x10ADF6B0
        ExcludeClasses.AddItem(ULevel::StaticClass());      // 0x10C835E0
        ExcludeClasses.AddItem(UClass::StaticClass());
        ExcludeClasses.AddItem(UPackage::StaticClass());    // 0x10983470
        ExcludeClasses.AddItem(ULinker::StaticClass());
        ExcludeClasses.AddItem(AActor::StaticClass());      // 0x10B21380

        TArray<UObject*> Referenced;                        // v157: filled by the collector
        FArchiveTypedObjectReferenceCollector Collector(&Referenced, ExcludeClasses, NULL, TRUE, FALSE, FALSE, FALSE);   // 0x1119E940 (Outer, bRequireDirectOuter, ignore archetypes, recursive, ignore transient)
        for (INT ClassIndex = 0; ClassIndex < IncludeClasses.Num(); ClassIndex++)
        {
            for (FObjectIterator It(UObject::StaticClass()); It; ++It)
            {
                UObject* Candidate = *It;
                if (IncludeClasses(ClassIndex) == NULL || Candidate->IsA(IncludeClasses(ClassIndex)))
                {
                    Collector.CollectObject(Candidate, TRUE);    // 0x1119BF70
                }
            }
        }

        // Optional second word: restrict the generic part of the report to objects of this (loaded) class.
        FString FilterName = ParseToken(Cmd, FALSE);
        UObject* ClassFilter = NULL;
        if (appStricmp(*FilterName, TEXT("")) != 0)
        {
            ClassFilter = StaticLoadClass(UObject::StaticClass(), NULL, *FilterName, NULL, LOAD_None, NULL);   // PORT3240: retail 0x111A36F8 calls StaticLoadClass 0x109B29B0 (NULL for a non-class name)
        }

        TArray<FHuxleyResourceRecord> Records;
        UINT TotalUsed = 0;            // v141 (sum of UsedSize)
        UINT TotalFull = 0;            // v150 (sum of FullSize)
        INT  ResourceCount = 0;        // v151

        // Texture part: only when no filter was given or the filter is Texture2D or one of its ancestors.
        UBOOL bDoTextures = TRUE;
        if (ClassFilter)
        {
            UStruct* Walk = UTexture2D::StaticClass();
            while (Walk != ClassFilter)
            {
                Walk = Walk ? Walk->GetSuperStruct() : NULL;
                if (!Walk)
                {
                    bDoTextures = FALSE;
                    break;
                }
            }
        }
        if (bDoTextures)
        {
            UBOOL bStreamingOnly = ParseCommand(&Cmd, TEXT("STREAMING"));
            UBOOL bNonStreamingOnly = ParseCommand(&Cmd, TEXT("NONSTREAMING"));
            const TCHAR* Which = bNonStreamingOnly ? TEXT("non streaming") : (bStreamingOnly ? TEXT("streaming") : TEXT("all"));
            GLog->Logf(TEXT("Listing %s textures."), Which);

            // set of streamable textures
            TMap<UTexture2D*, UBOOL> StreamableTextures;
            for (TLinkedList<UTexture2D*>::TIterator Node(UTexture2D::GetStreamableList()); Node; Node.Next())
            {
                StreamableTextures.Set(*Node, TRUE);       // 0x10B3C810
            }

            for (FObjectIterator It(UTexture2D::StaticClass()); It; ++It)
            {
                UTexture2D* Texture = (UTexture2D*)*It;
                if (Texture->HasAnyFlags(RF_ClassDefaultObject))
                {
                    continue;
                }
                if (Referenced.FindItemIndex(Texture) == INDEX_NONE)
                {
                    continue;
                }
                UBOOL bStreamable = StreamableTextures.Find(Texture) != NULL;

                // Raw 3240 offsets: Mips +0xD0 (data) / +0xD4 (num), CachedCombinedLODBias +0xB0, ResidentMips +0xF0.
                void** Mips = *(void***)((BYTE*)Texture + 0xD0);
                INT NumMips = *(INT*)((BYTE*)Texture + 0xD4);
                INT LODBias = *(INT*)((BYTE*)Texture + 0xB0);
                INT ResidentMips = *(INT*)((BYTE*)Texture + 0xF0);

                INT FullMips = NumMips - LODBias;
                if (FullMips > GMaxTextureMipCount)       // PORT3240: retail 0x111A3952 reads GMaxTextureMipCount (0x12370778)
                {
                    FullMips = GMaxTextureMipCount;
                }
                if (FullMips <= 1)
                {
                    FullMips = 1;
                }
                INT FullDetailSize = 0;
                INT ResidentSize = 0;
                if (NumMips > 0)
                {
                    for (INT MipIndex = NumMips - FullMips; MipIndex < NumMips; MipIndex++)
                    {
                        FullDetailSize += HuxleyGetMipBulkSize(Mips[MipIndex]);
                    }
                    for (INT MipIndex = NumMips - ResidentMips; MipIndex < NumMips; MipIndex++)
                    {
                        ResidentSize += HuxleyGetMipBulkSize(Mips[MipIndex]);
                    }
                }

                // Skip the list entry when the STREAMING/NONSTREAMING filter excludes this texture; it is counted either way.
                UBOOL bSkipEntry = (!bStreamingOnly || !bStreamable) && (!bNonStreamingOnly || bStreamable) && (bStreamingOnly || bNonStreamingOnly);
                if (!bSkipEntry)
                {
                    FHuxleyResourceRecord Record;
                    Record.Name = bStreamable ? (Texture->GetPathName() + TEXT("(S)")) : Texture->GetPathName();
                    Record.Type = TEXT("Texture");
                    Record.UsedSize = ResidentSize;
                    Record.FullSize = FullDetailSize;
                    Record.Count = 0;
                    Records.AddItem(Record);
                }
                TotalUsed += ResidentSize;
                TotalFull += FullDetailSize;
                ResourceCount++;
            }
        }

        // Generic part: every referenced object of the filter class, or (no filter) static meshes, skeletal meshes, sound waves and anim sets.
        for (FObjectIterator It(UObject::StaticClass()); It; ++It)
        {
            UObject* Candidate = *It;
            if (Referenced.FindItemIndex(Candidate) == INDEX_NONE)
            {
                continue;
            }
            UBOOL bMatches;
            if (ClassFilter)
            {
                bMatches = Candidate->GetClass() && Candidate->IsA((UClass*)ClassFilter);
            }
            else
            {
                bMatches = Candidate->IsA(UStaticMesh::StaticClass())      // 0x10C2F070
                        || Candidate->IsA(USkeletalMesh::StaticClass())    // 0x10E57F40
                        || Candidate->IsA(USoundNodeWave::StaticClass())   // 0x10C53760
                        || Candidate->IsA(UAnimSet::StaticClass());        // 0x10E691C0
            }
            if (bMatches)
            {
                INT Size = Candidate->GetResourceSize();     // vtable slot 55 in both retail and ours: resource size in bytes (named)
                FHuxleyResourceRecord Record;
                Record.Name = Candidate->GetPathName();
                Record.Type = Candidate->GetClass()->GetName();
                Record.UsedSize = Size;
                Record.FullSize = Size;
                Record.Count = 0;
                Records.AddItem(Record);
                TotalUsed += Size;
                TotalFull += Size;
                ResourceCount++;
            }
        }

        HuxleySortResourceRecords((FHuxleyResourceRecord*)Records.GetData(), Records.Num());     // 0x1119FBD0

        for (INT RecordIndex = 0; RecordIndex < Records.Num(); RecordIndex++)
        {
            const FHuxleyResourceRecord& Record = Records(RecordIndex);
            if (Record.Name.Len() < 1)      // ArrayNum < 2 in the exe: an empty name
            {
                Ar.Logf(TEXT("%u max: %u KByte, %u x Unidentified %s"), (UINT)Record.UsedSize >> 10, (UINT)Record.FullSize >> 10, (UINT)Record.Count, *Record.Type);
            }
            else
            {
                Ar.Logf(TEXT("%u max: %u KByte, %u x %s %s"), (UINT)Record.UsedSize >> 10, (UINT)Record.FullSize >> 10, (UINT)Record.Count, *Record.Type, *Record.Name);
            }
        }
        Ar.Logf(TEXT("Key: <memory used> (<memory used at full detail>) KByte, <count> x <resource name>"));
        Ar.Logf(TEXT("%u resources consuming %.3fMByte of video memory (%uMByte at full detail) for %s"),
            (UINT)ResourceCount, (DOUBLE)TotalUsed * 0.0009765625 * 0.0009765625, TotalFull >> 20, *ResourceType);
        return TRUE;
    }

    if (!ULocalPlayer::Exec(Cmd, Ar))      // 0x10B3F7B0
    {
        AHuxleyPlayerController* PC = Cast<AHuxleyPlayerController>(Actor);     // 0x111600C0 on UPlayer::Actor (+0x48)
        if (!PC)
        {
            return FALSE;
        }
        if (!PC->PlayerReplicationInfo || !PC->PlayerReplicationInfo->bAdmin)   // PRI (+0x1C8 of the controller) +0x208 bit 0
        {
            return FALSE;
        }
        // 0x1119E710 = generated eventServerAdmin(string CommandLine): ProcessEvent on the controller
        FString CommandLine(Cmd);
        PC->ProcessEvent(PC->FindFunctionChecked(FName(TEXT("ServerAdmin"))), &CommandLine);
    }
    return TRUE;
}

#endif // RECOMP_PENDING_DECLS

// Layout checks against the retail exe (IDA HuxleyMMOGame_2010-06-21).
template<int Ours, int Exe> struct HxEngine03LayoutIs { static_assert(Ours == Exe, "layout differs from the exe"); };
template struct HxEngine03LayoutIs<STRUCT_OFFSET(FHuxleyWatchList, NextGroup), 0x204>;  // static init 0x11C7D3D0 (global 0x123F04F8)
template struct HxEngine03LayoutIs<sizeof(FHuxleyWatchList), 0x208>;
