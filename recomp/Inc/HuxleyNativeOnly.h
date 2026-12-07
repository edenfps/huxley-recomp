// Huxley C++ types that have no UnrealScript source (so recomp/tools/uc2h.py cannot generate them).
// Merged by hand from the slices' HuxleyGame_NN.types.h (2026-11-17); each entry says where its evidence comes from.
// Offsets are the 32-bit retail ones (64BIT: marks pointer-size dependent ones).
#pragma once
#include "HuxleyGameClasses.h"

/*-----------------------------------------------------------------------------
	Net drivers and channel (slices 01, 11, 17, 18, 20, 23, 26)
-----------------------------------------------------------------------------*/

// Per-key traffic statistics kept by UHuxleyTcpNetDriver::TickFlush (0x11176E00); 208 bytes, 4-byte packing (the
// DOUBLEs sit at +0x5C/+0xC0). Layout read from TickFlush's arithmetic (slice 20). Its constructor 0x1116C950 zero-fills
// it (slice 17); UHuxleyActorChannel adds received/sent byte counts to the first two INTs (0x1118EF10/0x1118EFA0, slices
// 18/26). Field names are descriptive guesses.
#pragma pack(push, 4)
struct FHuxleyNetStat
{
    INT    InBytes;          // +0x00  received since the last report (reset by TickFlush)
    INT    OutBytes;         // +0x04  sent since the last report
    INT    InRing[20];       // +0x08  last 20 receive rates (bytes/s)
    INT    InRingIndex;      // +0x58
    DOUBLE InSum;            // +0x5C
    DOUBLE InMax;            // +0x64
    INT    OutRing[20];      // +0x6C
    INT    OutRingIndex;     // +0xBC
    DOUBLE OutSum;           // +0xC0
    DOUBLE OutMax;           // +0xC8
    FHuxleyNetStat() { appMemzero(this, sizeof(*this)); }   // 0x1116C950
};
// TMap pair as laid out in this engine build: HashNext, Key, Value (216 bytes)
struct FHuxleyNetStatPair { INT HashNext; UObject* Key; FHuxleyNetStat Value; };   // 64BIT: Key is a pointer
#pragma pack(pop)
typedef FHuxleyNetStat FHuxleyNetObjectStats;     // slice 18/23/26 name
typedef FHuxleyNetStat FHuxleyZeroedRecord208;    // slice 17 name

// UHuxleyTcpNetDriver : UTcpNetDriver, vtable 0x11F769FC. Overrides slots 12 (Serialize, 0x111715B0), 60
// (AddReferencedObjects, 0x111714D0) and 76 (TickFlush, 0x11176E00). Map at +0x15C keyed by UObject*: Serialize and
// AddReferencedObjects hand the keys to the garbage collector as object references (slice 18). The 2007 UTcpNetDriver layout does not reach +0x15C, so until the 3240 engine headers exist
// the member is declared as a TMap for the code and its offset is documented, not enforced. 64BIT: offset 0x15C.
#define RECOMP_TYPE_UHuxleyTcpNetDriver
class UHuxleyTcpNetDriver : public UTcpNetDriver
{
public:
    typedef UTcpNetDriver Super;
    TMap<UObject*, FHuxleyNetStat> ObjectStats;    // +0x15C (64BIT)
    virtual void Serialize(FArchive& Ar);                                   // slot 12 +48  -> 0x111715B0
    virtual void AddReferencedObjects(TArray<UObject*>& ObjectArray);       // slot 60 +240 -> 0x111714D0
    virtual void TickFlush();                                               // slot 76 +304 -> 0x11176E00
    DECLARE_CLASS(UHuxleyTcpNetDriver, UTcpNetDriver, CLASS_Intrinsic, HuxleyGame)   // exe flags 0x10000000
};

// UHuxleyP2PNetDriver : UHuxleyTcpNetDriver, vtable 0x11F76B6C (shares TickFlush/Serialize with the TCP driver).
// Socket at +0x158 is UTcpNetDriver::Socket (FSocket*), not a flag (slice 23).
#define RECOMP_TYPE_UHuxleyP2PNetDriver
class UHuxleyP2PNetDriver : public UHuxleyTcpNetDriver
{
public:
    typedef UHuxleyTcpNetDriver Super;
    virtual UBOOL InitConnect(FNetworkNotify* InNotify, const FURL& ConnectURL, FString& Error);   // slot 74 +296 -> 0x11184C50
    virtual UBOOL InitListen(FNetworkNotify* InNotify, FURL& ListenURL, FString& Error);           // slot 75 +300 -> 0x111770C0
    virtual void LowLevelDestroy();                                                                // slot 71 +284 -> 0x1115E970 (slice 11)
    virtual void TickDispatch(FLOAT DeltaTime);                                                    // slot 77 +308 -> 0x11142210 (slice 01)
    // slot 71 LowLevelDestroy and slot 77 TickDispatch(FLOAT) come through HuxleyGame_01/11 .decls
    DECLARE_CLASS(UHuxleyP2PNetDriver, UHuxleyTcpNetDriver, CLASS_Intrinsic, HuxleyGame)   // exe flags 0x10000000
};

// UHuxleyActorChannel : UActorChannel, sizeof 248 (exe registration 0x11180560). Adds per-key byte counting.
#define RECOMP_TYPE_UHuxleyActorChannel
class UHuxleyActorChannel : public UActorChannel
{
public:
    typedef UActorChannel Super;
    virtual void ReceivedBunch(FInBunch& Bunch);            // slot 73 +292 -> 0x1118EF10
    virtual INT SendBunch(FOutBunch* Bunch, UBOOL Merge);   // slot 76 +304 -> 0x1118EFA0 (name is a guess)
    void InitializeIntrinsicPropertyValues();               // third registration callback 0x111421E0 (slice 01)
    DECLARE_CLASS(UHuxleyActorChannel, UActorChannel, CLASS_Intrinsic, HuxleyGame)   // sizeof 0xF8 in the exe
};

// Process-wide P2P state (0x11121C30, function-local static). Only the pre-opened peer socket is known (slice 20).
// 64BIT: offsets 92 and 264 are 32-bit layout offsets.
#define RECOMP_TYPE_FHuxleyP2PSharedState
struct FHuxleyP2PSharedState
{
    BYTE     Unknown0[92];
    FSocket* ReservedSocket;   // +0x5C
};
FHuxleyP2PSharedState* GetHuxleyP2PSharedState();   // 0x11121C30 (name is a guess)
class CClientTcpLink;                               // HuxleyTcpLink.h
extern CClientTcpLink* g_lpClientTcpLink;           // 0x123EE670, the account TCP link
inline INT& HuxleySocketP2PFlag(FSocket* Socket) { return *(INT*)((BYTE*)Socket + 264); }   // 64BIT: +264

/*-----------------------------------------------------------------------------
	Async loading (slices 11, 14)
-----------------------------------------------------------------------------*/

// FLazyLoadAsyncLoadObject: 20-byte heap object from UHuxleyLazyLoadObject::AsyncLoadObject (0x11165280); its base vtable
// is FAsyncLoadObject's (deleting destructor 0x11165310). Slice 11 documents the vtable entries.
#define RECOMP_TYPE_FLazyLoadAsyncLoadObject
struct FLazyLoadAsyncLoadObject
{
    void*    VTable;            // +0x00  64BIT
    INT      AsyncContext[3];   // +0x04  zeroed by the constructor
    UObject* Owner;             // +0x10  the UHuxleyLazyLoadObject being loaded
};
// FLazyLoadData: the lazyload{} property payload, an FUntypedBulkData subclass (sizeof 0x34, Owner at +0x30; link wave 1).
// vtable: slot 0 deleting dtor, slot 1 GetElementSize (0x11141940, returns 0), slot 2 SerializeElement (0x11141980, check(0)),
// slot 4 DetachFromArchive (0x11141950; virtual in 3240, non-virtual in the 2007 FUntypedBulkData, so the engine port must make
// the base's virtual before this class overrides it). Members are defined in HuxleyGap_04.cpp (RECOMP_FLAZYLOADDATA_AS_BULKDATA)
// and HuxleyGame_01.cpp.
#define RECOMP_TYPE_FLazyLoadData
class FLazyLoadData : public FUntypedBulkData
{
public:
    UObject* Owner;                                                             // +0x30
    FLazyLoadData(UObject* InOwner);                                            // 0x11141920 (HxLazyLoadData_Construct)
    virtual INT GetElementSize() const;                                         // slot 1 +4
    virtual void SerializeElement(FArchive& Ar, void* Data, INT ElementIndex);  // slot 2 +8 -> 0x11141980, check(0) at HuxleyGame.cpp:1419
    virtual void DetachFromArchive(FArchive* Ar, UBOOL bEnsureBulkDataIsLoaded);// slot 4 +16 -> 0x11141950
};

// Global at 0x1235E028 (GLazyLoadAsyncManager) that queues archive reads for UHuxleyLazyLoadObject::AsyncLoadObject and
// releases finished requests; defined in the private engine tree (Core Port3240_engine.cpp), which owns the real layout. Only
// the two member functions the game code calls are declared here (non-virtual, so no layout is needed); the request type is the
// engine's FAsyncLoadObject, of which FLazyLoadAsyncLoadObject above is the Huxley subclass.
#define RECOMP_TYPE_FAsyncLoadManager
struct FAsyncLoadObject;
struct FAsyncLoadManager
{
    void QueueRead(FAsyncLoadObject* Request, void* Archive, INT Offset, INT Size, INT Priority);   // 0x109D6620
    UBOOL ReleaseFinishedRequests();                                                                // 0x109D5160
    void BeginBatch();                                                                              // 0x109D01D0 (defined by the engine: Port3240_engine.cpp)
    void EndBatch();                                                                                // 0x109D01E0
    void SetPriority(FAsyncLoadObject* Request, INT Priority);                                      // 0x109D0150
};
extern FAsyncLoadManager GLazyLoadAsyncManager;                                                    // 0x1235E028

/*-----------------------------------------------------------------------------
	Commandlets (slices 09, 21, 22) — UCommandlet::Main is slot 69 (+276)
-----------------------------------------------------------------------------*/

#define RECOMP_TYPE_UHuxleyLevelCheckCommandlet
class UHuxleyLevelCheckCommandlet : public UCommandlet      // IMPLEMENT_CLASS HuxleyGame.cpp:296
{ public: virtual INT Main(const FString& Params); DECLARE_CLASS(UHuxleyLevelCheckCommandlet, UCommandlet, CLASS_Transient, HuxleyGame) };      // -> 0x1117C200

#define RECOMP_TYPE_UHuxleyReplaceActorCommandlet
class UHuxleyReplaceActorCommandlet : public UCommandlet    // IMPLEMENT_CLASS HuxleyGame.cpp:345
{ public: virtual INT Main(const FString& Params); DECLARE_CLASS(UHuxleyReplaceActorCommandlet, UCommandlet, CLASS_Transient, HuxleyGame) };      // -> 0x1117C550

#define RECOMP_TYPE_UHuxleyPkgInfoCommandlet
class UHuxleyPkgInfoCommandlet : public UCommandlet         // the exe's own copy of the engine PkgInfo commandlet
{ public: virtual INT Main(const FString& Params); void InitializeIntrinsicPropertyValues(); DECLARE_CLASS(UHuxleyPkgInfoCommandlet, UCommandlet, CLASS_Transient|CLASS_Intrinsic, HuxleyGame) };      // -> 0x1117E7E0

// Engine routines the 2007 headers don't declare usably (names are guesses; slice 21)
UPackage* Huxley_ResolveLoadedMapPackage(UPackage* LoadedPackage);   // 0x10AE7CA0
void      Huxley_LinkMapPackage(UPackage* Package);                  // 0x109AD360

/*-----------------------------------------------------------------------------
	Engine-local classes the compiler placed in huxleygame.cpp (slices 20, C)
-----------------------------------------------------------------------------*/

// Local class of the engine's CloneSequence() (vtable 0x11F63324). Exe offsets: FArchive base is 0x74 bytes in 3240.
#define RECOMP_TYPE_FArchiveObjectReferenceChanger
class FArchiveObjectReferenceChanger : public FArchive
{
public:
    TMap<UObject*, UObject*>* ReplacementMap;     // +0x74 (64BIT)
    UObject*                  SearchOuter;        // +0x78
    TArray<UObject*>          SerializedObjects;  // +0x7C
    FArchiveObjectReferenceChanger(TMap<UObject*, UObject*>* InMap, UObject* InSearchOuter)   // slice 20
        : ReplacementMap(InMap), SearchOuter(InSearchOuter) {}
    virtual FArchive& operator<<(UObject*& Obj);  // vtable +24 -> 0x11170EC0 (HuxleyGame_C.cpp)
};

/*-----------------------------------------------------------------------------
	noexport script classes (R1: the 3240 make headers do not emit classes declared `noexport`)
-----------------------------------------------------------------------------*/

// DrawHuxleyMonsterAggroRadiusComponent.uc is `native noexport` (no members of its own): its class definition has to be
// hand-written. Slots from decomp/vtables.tsv (RTTI vtable of the exe): 88 UpdateBounds 0x1124A650, 114 CreateSceneProxy
// 0x1124A170 (creates FDrawMonsterAggroAreaSceneProxy, HuxleyGap_20.types.h); slots 0/1/2 are dtor/Destroy/Serialize overrides.
#define RECOMP_TYPE_UDrawHuxleyMonsterAggroRadiusComponent
class UDrawHuxleyMonsterAggroRadiusComponent : public UDrawSphereComponent
{
public:
    virtual FPrimitiveSceneProxy* CreateSceneProxy();   // slot 114 +456 0x1124A170 (UPrimitiveComponent override)
    virtual void UpdateBounds();                        // slot 88 +352 0x1124A650 (same body as UDrawSphereComponent)
    DECLARE_CLASS(UDrawHuxleyMonsterAggroRadiusComponent, UDrawSphereComponent, 0, HuxleyGame)
    NO_DEFAULT_CONSTRUCTOR(UDrawHuxleyMonsterAggroRadiusComponent)
};

// Key display names (exe TMap<FName,FString> 0x12361C48, filled at the end of UEngine::Init 0x10A90DA0: every input key name maps to
// itself, then overridden by the UInput default object's localized KeyInfos[].KeyText - Engine.int [Input]). Read through 0x10A87320
// (FindRef; empty string for a name that is not a key) by the key-binding captions and the GameOptions.ControlSettings fields.
// Recomp: built lazily on first use (HuxleyUI_12.cpp) instead of in UEngine::Init; same contents.
FString HxGetKeyDisplayName(FName Key);
