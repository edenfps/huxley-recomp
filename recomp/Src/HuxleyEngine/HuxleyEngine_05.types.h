// HuxleyEngine_05.types.h - C++-only types for huxleyengine.cpp slice 05 (idx 230-267, 0x111A7A70 - 0x111AA000).
// Merge into HuxleyNativeOnly.h later. Offsets are the 32-bit retail ones (64BIT: marks the pointer-size dependent ones).
// Several types here are also needed by slices 02 and 04; they carry the same RECOMP_TYPE_ guard as there so the first
// definition wins. Where this file's definition is MORE COMPLETE or DIFFERS from the other slice, that is said at the type
// (see NOTES, "Header problems / merge notes").
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"

// Raw access to a field of an engine object whose 3240 layout is not in recomp/Inc (same macro as slice 04).
#ifndef HXE_AT
#define HXE_AT(Type, Obj, Off)  (*(Type*)((BYTE*)(Obj) + (Off)))
#endif

// UEngine::TransitionProgress (+0x320 in EngineLayouts3240.txt) is missing from the 490 reference header (same macro as slice 04).
#ifndef HXE_TRANSITION_PROGRESS
#define HXE_TRANSITION_PROGRESS(Engine) (*(FLOAT*)((BYTE*)(Engine) + 0x320))
#endif

// Call a no-argument __thiscall virtual by its exe byte offset into the vtable (same helper as slice 04).
#ifndef RECOMP_TYPE_HXE_VCall0
#define RECOMP_TYPE_HXE_VCall0
inline void HXE_VCall0(void* Obj, INT VtblOffset)
{
	typedef void (__thiscall* PFN)(void*);
	((PFN)(*(void***)Obj)[VtblOffset / 4])(Obj);
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// FURL as the 3240 exe lays it out: the 2007 FURL (Protocol, Host, Port, Map, Op, Portal, Valid = 0x44 bytes) plus
// TArray<BYTE> Data at +0x44 (sizeof 80). The exe's FURL copy constructor (0x10AC4ED0) also copies Data.
// ---------------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_FHuxURL3240
#define RECOMP_TYPE_FHuxURL3240
// The private 3240 engine tree's FURL already has Data at +0x44 (sizeof 80): deriving again doubled Data (92 bytes) and moved
// every FHuxleyAsyncNetPendingWorld member after URL by 12, so Tick's +0x64 "finished" read never saw OnWorldLoaded's write
// (the pending world was never deleted and kept ticking a net driver the city LoadMap had freed -> crash after a quest).
typedef FURL FHuxURL3240;
#endif

// ---------------------------------------------------------------------------------------------------------------------
// One 36-byte record of the process-wide engine/context table (TArray at 0x123F0724 data / 0x123F0728 num). Same layout and
// guard as slice 02's FHuxClientContext. Slice 05 resolves the "Hook": it is the link whose Tick(0) (vtable slot 12) the
// multi-client main loop calls each frame; for the BattleServer commandlet it is g_lpServerTcpLink (0x111A7ED0).
// ---------------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_FHuxClientContext
#define RECOMP_TYPE_FHuxClientContext
struct FHuxClientContext
{
	UEngine*     Engine;      // +0   -> GEngine
	UWorld*      World;       // +4   -> GWorld (0x123DA1FC)
	INT          Index;       // +8   used in "TransLevel_%d_%s"
	void*        Hook;        // +12  FHuxleyTcpLink*: Tick(0) is called each tick (slice 05: g_lpServerTcpLink for BattleServers)
	TMap<FString,UObject*> Objects;   // +16  (20 bytes in the exe's TMap) original name -> object

	void MakeCurrent();       // 0x1119F2A0
	void Suspend();           // 0x1119F3A0
};
#endif

// Commandlets: the two Huxley commandlets add a no-argument virtual at slot 70 (+280) that UCommandlet leaves empty
// (0x10986BB0, nullsub). Name is a guess (it appends command-line switches and creates the engine instances before Main).
#ifndef RECOMP_TYPE_UDummyClientsCommandlet
#define RECOMP_TYPE_UDummyClientsCommandlet
class UDummyClientsCommandlet : public UCommandlet      // slot 69 (+276) Main -> 0x1119F550, slot 70 (+280) -> 0x111A7E00
{
public:
	virtual INT Main(const FString& Params);
	virtual void CreateCustomEngine();		// slot 70, 0x111A7E00 (slice 05)
	void InitializeIntrinsicPropertyValues();	// 0x11198200 (third registration callback)
	DECLARE_CLASS(UDummyClientsCommandlet, UCommandlet, CLASS_Transient|CLASS_Intrinsic, HuxleyGame)	// exe flags 0x10000008, size 132
};
#endif

#ifndef RECOMP_TYPE_UHuxleyServerCommandlet
#define RECOMP_TYPE_UHuxleyServerCommandlet
class UHuxleyServerCommandlet : public UCommandlet      // slot 69 (+276) Main -> 0x1119F560, slot 70 (+280) -> 0x111A7ED0
{
public:
	virtual INT Main(const FString& Params);
	virtual void CreateCustomEngine();		// slot 70, 0x111A7ED0 (slice 05)
	void InitializeIntrinsicPropertyValues();	// 0x11198250 (third registration callback)
	DECLARE_CLASS(UHuxleyServerCommandlet, UCommandlet, CLASS_Transient|CLASS_Intrinsic, HuxleyGame)	// exe flags 0x10000008, size 132
};
#endif

// ---------------------------------------------------------------------------------------------------------------------
// Per-player record of the pending level / pending world (TMap<INT, FHuxleyPendingProgress>, pair = {HashNext, Key, Value}
// = 32 bytes). Slice 05 reads the layout from the exe: Find (0x11199CB0) returns pair+8 = this record, and
//   +0x00 PID      (written from the PLAYER message, = Key)
//   +0x04 Name     FString (NAME= of the PLAYER message; = SelectPlayer->m_stPlayer.strName for the local player)
//   +0x10 Progress FLOAT   (PRG= of the PROGRESS message; local player: TransitionProgress * 100)
//   +0x14 Unknown
// Evidence: 0x111A9F6A `fstp dword [ecx+10h]` (ecx = Find result), 0x111A673C..0x111A6752 (SendAckProgress, slice 04, also +0x10),
// 0x1119A8AF "PROGRESS PID=%d PRG=%d" reads (value) and (int)*(FLOAT*)(value+16).
// SLICE 04 DISAGREES: its FHuxleyPendingProgress puts Progress at +0x08. +0x10 is right (see NOTES).
// ---------------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_FHuxleyPendingProgress
#define RECOMP_TYPE_FHuxleyPendingProgress
struct FHuxleyPendingProgress
{
	INT     PID;			// +0x00
	FString Name;			// +0x04
	FLOAT   Progress;		// +0x10
	INT     Unknown14;		// +0x14
};
#endif

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyAsyncNetPendingLevel : UNetPendingLevel, FCallbackEventDevice. Same layout as slice 04's declaration (exe size
// 272, FNetworkNotify vptr +0xA4, FCallbackEventDevice vptr +0xC8, NetDriver +0xA8). Slice 05 adds the members it defines.
// Meaning of the members as slice 05 uses them (names kept from slice 04):
//   ObjRef0 +0xCC  the loaded level package (LinkerRoot of the async load)
//   ObjRef1 +0xD0  the loaded UWorld ("TheWorld" in ObjRef0; GWorld after LoadMap)
//   Unknown53 +0xD4  bLoadingMap: set when the level load starts, cleared when it finishes
//   bServerReady +0xD8, Unknown55 +0xDC (copy of Success after a text message), bReady +0xE0, bNeedHello +0xE4 (set by PRELOAD)
//   Unknown61 +0xF4  non-zero = load the level through LoadPackageAsync, zero = LoadMap immediately (never set in this file)
// ---------------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_UHuxleyAsyncNetPendingLevel
#define RECOMP_TYPE_UHuxleyAsyncNetPendingLevel
class UHuxleyAsyncNetPendingLevel : public UNetPendingLevel, public FCallbackEventDevice
{
	DECLARE_CLASS(UHuxleyAsyncNetPendingLevel, UNetPendingLevel, 0, Engine)
	NO_DEFAULT_CONSTRUCTOR(UHuxleyAsyncNetPendingLevel)
public:
	UObject* ObjRef0;			// +0xCC  serialized as an object reference when Ar is neither loading nor saving (GC reference pass)
	UObject* ObjRef1;			// +0xD0
	INT      Unknown53;			// +0xD4
	INT      bServerReady;		// +0xD8  (name from the SendHello log string)
	INT      Unknown55;			// +0xDC
	INT      bReady;			// +0xE0
	INT      bNeedHello;		// +0xE4
	DOUBLE   LastCallbackTime;	// +0xE8  FCallbackEventDevice::Send throttle
	FLOAT    LastAckTime;		// +0xF0  appSeconds() of the last "ACK PRG"
	INT      Unknown61;			// +0xF4
	INT      LocalUID;			// +0xF8  copy of UHuxleySubsystem::m_nUID (+0x42C), the key into ProgressMap
	FMap_Mirror ProgressMap;	// +0xFC  TMap<INT, FHuxleyPendingProgress> (Pairs/Num/Max/Hash/HashCount = 0xFC..0x10F, HashCount starts at 8)

	UHuxleyAsyncNetPendingLevel(const FURL& InURL);							// 0x111A6B40
	void SendHello();														// 0x111A68C0
	void SendAckProgress(UBOOL bForce);										// 0x111A6670
	virtual void Serialize(FArchive& Ar);									// 0x111A6560 (vtable +48)
	virtual void Send(ECallbackEventType InType, UObject* InObject);		// FCallbackEventDevice overload, 0x111A6760 (slot 3 of the +0xC8 vtable)
	// ---- slice 05 ----
	virtual void Tick(FLOAT DeltaTime);										// slot 69 (+276), 0x111A8490 (UPendingLevel::Tick override)
	virtual void NotifyReceivedText(UNetConnection* Connection, const TCHAR* Text);	// FNetworkNotify slot 4, 0x111A8D80 (this = object+0xA4)
	void FinishLevelLoad();													// 0x111A8530 (name ours): the level is loaded, LoadMap it and say hello
	void StartAsyncLevelLoad(const FString& PackageName);					// 0x111A8D00 (name ours)
};
#endif

// ---------------------------------------------------------------------------------------------------------------------
// FHuxleyAsyncNetPendingWorld : FNetworkNotify, FCallbackEventDevice. sizeof 164 (0xA4). Built by UHuxleyGameEngine::Browse
// (0x111AA830, not in any slice) for "?seamless" URLs; GAsyncNetPendingWorld (0x123F04C4) points at it. Two vptrs (+0 and +4).
// The +0 vtable is 11 slots: the 8 FNetworkNotify slots, then GetDriver, SendJoin, TrySkipFile (the UPendingLevel
// interface without Tick). The +4 vtable is FCallbackEventDevice's 8 slots: deleting destructor (0x111A9B40, this-4),
// the rest are the empty defaults except slot 3 = Send(Type, UObject*) (0x111A9EF0), used here as a per-frame tick.
// Not in this slice (unattributed in assign.tsv, but they belong to this class): the destructor 0x111AA180,
// NotifyReceivedText 0x111AA240 (slot 4), Browse 0x111AA830.
// ---------------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_FHuxleyAsyncNetPendingWorld
#define RECOMP_TYPE_FHuxleyAsyncNetPendingWorld
#pragma pack(push, 4)
class FHuxleyAsyncNetPendingWorld : public FNetworkNotify, public FCallbackEventDevice
{
public:
	~FHuxleyAsyncNetPendingWorld();				// 0x111AA180 (HuxleyEngine_06): frees the progress map, destroys the URL
	UNetDriver*         NetDriver;			// +0x08
	FHuxURL3240         URL;				// +0x0C  (80 bytes in the exe: ends at +0x5C)
	UHuxleyGameEngine*  Engine;				// +0x5C
	UWorld*             World;				// +0x60  NotifyGetWorld result, GWorld once the map is loaded
	INT                 bFinished;			// +0x64  set by OnWorldLoaded; UHuxleyGameEngine::Tick deletes the object when it is set
	INT                 MinPlayers;			// +0x68  "MinPlayers=" URL option (listen/server only)
	INT                 Unknown6C;			// +0x6C  zero-initialised, never used in this file
	FLOAT               BRTWaitTimeout;		// +0x70  seconds; default 50000.0 (exe), ini [BattleServer] BRTWaitTimeout / 1000 when listening
	INT                 bReady;				// +0x74  set to 1 by FinishSyncLoad
	DOUBLE              LastTickTime;		// +0x78  appSeconds(): 0.1 s throttle of the Send() tick
	DOUBLE              LastProgressTime;	// +0x80  appSeconds(): 2 s throttle of the progress broadcast
	INT                 LocalUID;			// +0x88  UHuxleySubsystem::m_nUID
	INT                 bAsyncLoad;			// +0x8C  zero-initialised and never set: the LoadPackageAsync branch of the constructor is dead
	FMap_Mirror         ProgressMap;		// +0x90  TMap<INT, FHuxleyPendingProgress>: Pairs/Num/Max/Hash/HashCount (HashCount starts at 8)

	FHuxleyAsyncNetPendingWorld(UHuxleyGameEngine* InEngine, FHuxURL3240 InURL);	// 0x111A9600 (the FURL is passed by value, destroyed by the callee)

	void OnWorldLoaded();						// 0x111A83F0 (name ours: "BeginPlay" log)
	void FinishSyncLoad();						// 0x111A8B90 (name ours)
	void BroadcastText(const TCHAR* Text);		// 0x11198E50 (outside this slice): Logf(Text) + flush on every client connection of NetDriver
	void SendProgress(FHuxleyPendingProgress* Entry, INT ExceptUID);	// 0x1119A870 (outside this slice): "PROGRESS PID=%d PRG=%d" to every connection but ExceptUID

	// FNetworkNotify (slots 0..7 of the +0 vtable)
	virtual EAcceptConnection NotifyAcceptingConnection();							// 0x111A9BB0
	virtual void NotifyAcceptedConnection(UNetConnection* Connection);				// 0x111AA000
	virtual UBOOL NotifyAcceptingChannel(UChannel* Channel);						// 0x111A9CA0
	virtual UWorld* NotifyGetWorld();												// 0x111A99B0
	virtual void NotifyReceivedText(UNetConnection* Connection, const TCHAR* Text);	// 0x111AA240 (outside this slice)
	virtual UBOOL NotifySendingFile(UNetConnection* Connection, FGuid GUID);		// 0x111A99C0
	virtual void NotifyReceivedFile(UNetConnection* Connection, INT PackageIndex, const TCHAR* Error, UBOOL Skipped);	// 0x111A9B60
	virtual void NotifyProgress(const TCHAR* Str1, const TCHAR* Str2, FLOAT Seconds);	// 0x111A9A10
	// slots 8..10
	virtual UNetDriver* GetDriver();												// 0x111A9A40
	virtual void SendJoin();														// 0x111A9A50 (check(0))
	virtual UBOOL TrySkipFile();													// 0x111A9AB0 (check(0))
	// FCallbackEventDevice (slot 3 of the +4 vtable)
	virtual void Send(ECallbackEventType InType, UObject* InObject);				// 0x111A9EF0 (this = object+4)
};
#pragma pack(pop)
#endif

// ---------------------------------------------------------------------------------------------------------------------
// FHuxleyDebugToolExec : FDebugToolExec, vtable 0x11F7E004, one slot (Exec, 0x110DF140, huxleyed.cpp), sizeof 16.
// PORT3240: retail derives from the engine FDebugToolExec (UnrealEd DebugToolExec.h: vptr + TArray PIEFrames = the three
// dwords the inlined constructor in 0x111A9060 zeroes); Exec calls FDebugToolExec::EditObject (0x1142F990) and falls through
// to FDebugToolExec::Exec (0x1142FAB0).
// ---------------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_FHuxleyDebugToolExec
#define RECOMP_TYPE_FHuxleyDebugToolExec
#ifndef RECOMP_INCLUDED_DebugToolExec_h		// DebugToolExec.h has no include guard
#define RECOMP_INCLUDED_DebugToolExec_h
#include "DebugToolExec.h"
#endif
class FHuxleyDebugToolExec : public FDebugToolExec
{
public:
	virtual UBOOL Exec(const TCHAR* Cmd, FOutputDevice& Ar);	// 0x110DF140
};
#endif

// One entry of UClient's supported-resolution list (12 bytes; only Width and Height are read by this slice).
#ifndef RECOMP_TYPE_FHuxScreenResolution
#define RECOMP_TYPE_FHuxScreenResolution
struct FHuxScreenResolution
{
	INT Width;			// +0
	INT Height;			// +4
	INT Unknown8;		// +8 (refresh rate? not read)
};
#endif
