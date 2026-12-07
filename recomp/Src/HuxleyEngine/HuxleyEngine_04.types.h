// HuxleyEngine_04.types.h - C++-only types for huxleyengine.cpp slice 04 (idx 127-229, 0x111A4360 - 0x111A79D0).
// Merge into HuxleyNativeOnly.h later. Offsets are the 32-bit retail ones (64BIT: marks the pointer-size dependent ones).
// These classes are declared on top of the 490 reference engine headers, so their *compiled* layout differs from the exe
// wherever the 3240 engine differs; the exe offsets are in the comments and are what the code means.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

// Raw access to a field of an engine object whose 3240 layout is not in recomp/Inc (UNetConnection tail, UPackageMap...).
// 64BIT: the offsets are 32-bit retail ones.
// UEngine::TransitionProgress (+0x320 in EngineLayouts3240.txt) is missing from the 490 reference header.
#define HXE_TRANSITION_PROGRESS(Engine) (*(FLOAT*)((BYTE*)(Engine) + 0x320))

#ifndef HXE_AT
#define HXE_AT(Type, Obj, Off)  (*(Type*)((BYTE*)(Obj) + (Off)))
#endif

// Call a no-argument __thiscall virtual by its exe byte offset into the vtable (used where the slot has no name yet).
#ifndef RECOMP_TYPE_HXE_VCall0
#define RECOMP_TYPE_HXE_VCall0
inline void HXE_VCall0(void* Obj, INT VtblOffset)
{
	typedef void (__thiscall* PFN)(void*);
	((PFN)(*(void***)Obj)[VtblOffset / 4])(Obj);
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyEditorPlayer : UHuxleyLocalPlayer (exe class tree). Class size in the exe 488 = sizeof(UHuxleyLocalPlayer); it adds no members.
// Behaves like the reference UEditorPlayer.
// ---------------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_UHuxleyEditorPlayer
#define RECOMP_TYPE_UHuxleyEditorPlayer
class UHuxleyEditorPlayer : public UHuxleyLocalPlayer		// exe class tree: LocalPlayer > HuxleyLocalPlayer > HuxleyEditorPlayer
{
	DECLARE_CLASS(UHuxleyEditorPlayer, UHuxleyLocalPlayer, CLASS_Intrinsic, HuxleyGame)	// exe 0x111A43F0: flags 0x10000000, size 488, registered by HuxleyGame
	// FExec interface (the exe's Exec is the FExec subobject thunk: `this` there is object+0x44).
	virtual UBOOL Exec(const TCHAR* Cmd, FOutputDevice& Ar);	// 0x111A4360
};
#endif

// ---------------------------------------------------------------------------------------------------------------------
// FDummyViewport: 136-byte viewport that does nothing (HuxleyWindowsClient makes one when the dummy-viewport global
// 0x123F04D4 is set). Three vptrs in the exe: +0 FViewportFrame (10 virtuals in 3240, the reference header has 2),
// +4 FViewport (FRenderTarget part, 28 slots) and +36 FRenderResource (8 slots). Slot offsets are exe vtable offsets.
// ---------------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_FDummyViewport
#define RECOMP_TYPE_FDummyViewport
class FDummyViewport : public FViewportFrame, public FViewport
{
public:
	FDummyViewport(FViewportClient* InClient) : FViewport(InClient) {}		// 0x111A5180: FViewport::FViewport 0x10B0DCC0 then the three vptrs
	// FViewportFrame (vtable 0x11F7EF98)
	virtual FViewport* GetViewport();										// slot 0  0x111A5070
	virtual void Resize(UINT NewSizeX, UINT NewSizeY, UBOOL NewFullscreen, INT InPosX = -1, INT InPosY = -1);	// slot 1  0x111A5080
	virtual INT  FrameSlot2();												// slot 2  0x111A4FA0 returns 0
	virtual INT  FrameSlot3();												// slot 3  0x111A4FB0 returns 0
	virtual void FrameSlot4();												// slot 4  0x111A4FE0
	virtual INT  FrameSlot5(INT a1);										// slot 5  0x111A4FF0 returns 0
	virtual void FrameSlot6(INT a1, INT a2, INT a3, INT a4, INT a5);		// slot 6  0x111A5010
	virtual void FrameSlot7();												// slot 7  0x111A5020
	virtual const TCHAR* FrameSlot8();										// slot 8  0x111A5030 returns "DUMMY"
	virtual void FrameSlot9(INT a1);										// slot 9  0x111A5040
	// FViewport (vtable 0x11F7EFC4)
	virtual void* GetWindow();												// +28  0x111A4F10
	virtual UBOOL CaptureMouseInput(UBOOL Capture, UBOOL bLockMouse = TRUE);	// +32  0x111A4F20
	virtual void LockMouseToWindow(UBOOL bLock);							// +36  0x111A4F30
	virtual UBOOL KeyState(FName Key) const;								// +40  0x111A5050
	virtual UBOOL CaptureJoystickInput(UBOOL Capture);						// +44  0x111A4F40
	virtual INT GetMouseX();												// +48  0x111A4F50
	virtual INT GetMouseY();												// +52  0x111A4F60
	virtual void GetMousePos(FIntPoint& MousePosition);						// +56  0x111A4F70
	virtual void SetMouse(INT x, INT y);									// +60  0x111A4F80
	virtual UBOOL MouseHasMoved();											// +64  0x111A4F90
	virtual UBOOL IsFullscreen();											// +68  0x111A4FC0
	virtual void ProcessInput(FLOAT DeltaTime);								// +72  0x111A4FD0
	virtual void InvalidateDisplay();										// +100 0x111A5000
	virtual FViewportFrame* GetViewportFrame();								// +104 0x111A5060
};
#endif

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyWindowsClient : UWindowsClient (UClient). Exe size 376. Only the two viewport factories are in this slice.
// ---------------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_UHuxleyWindowsClient
#define RECOMP_TYPE_UHuxleyWindowsClient
#include "WinDrv.h"
extern INT GHuxleyDummyViewport;	// 0x123F04D4 (name ours): non-zero -> viewports are FDummyViewport
// Link wave 1: the class derives from the engine's UWindowsClient (WinDrv), as the exe's does (size 376). The two factories
// fall back to UWindowsClient's implementations (0x109356E0 = UWindowsClient::CreateViewportFrame, 0x10935790 =
// UWindowsClient::CreateWindowChildViewport(ViewportClient, ParentWindow, SizeX, SizeY, PosX, PosY): `new FWindowsViewport`).
class UHuxleyWindowsClient : public UWindowsClient
{
	DECLARE_CLASS(UHuxleyWindowsClient, UWindowsClient, CLASS_Transient|CLASS_Intrinsic, HuxleyGame)	// exe 0x111A5AE0: flags 0x10000008, config Engine
	virtual FViewportFrame* CreateViewportFrame(FViewportClient* ViewportClient, const TCHAR* InName, UINT SizeX, UINT SizeY, UBOOL Fullscreen = 0);	// vtable +288 0x111A5180
	// 3240 slot 73 (+292) = UClient::CreateWindowChildViewport (the earlier slice guessed a different signature).
	virtual FViewport* CreateWindowChildViewport(FViewportClient* ViewportClient, void* ParentWindow, UINT SizeX = 0, UINT SizeY = 0, INT InPosX = -1, INT InPosY = -1);	// vtable +292 0x111A5260
	// Overrides retail has (vtable diff 2026-11-24): Init slot 69 0x111978E0, Tick slot 70 0x11197900, FinishDestroy slot 11 0x11199520
	// (bodies in HuxleyGap_05.cpp).
	virtual void Init(UEngine* InEngine);
	virtual void Tick(FLOAT DeltaTime);
	virtual void FinishDestroy();
	// slot 18 (+72) 0x11197920: jmp 0x10936980 = UWindowsClient::ShutdownAfterError (vtable diff 2026-11-25)
	virtual void ShutdownAfterError();
};
#endif

// ---------------------------------------------------------------------------------------------------------------------
// Per-player progress record kept by the pending level (TMap<INT, FHuxleyPendingProgress>, 32-byte pairs
// {HashNext, Key, Value[24]}). Layout from slice 05 (same struct in HuxleyEngine_05.types.h).
// ---------------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_FHuxleyPendingProgress
#define RECOMP_TYPE_FHuxleyPendingProgress
struct FHuxleyPendingProgress
{
	INT     PID;			// +0x00
	FString Name;			// +0x04
	FLOAT   Progress;		// +0x10  integration fix (slice 05): the exe writes [Find result + 0x10] at 0x111A6752 / 0x111A9F6A
	INT     Unknown14;		// +0x14
};
#endif

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyAsyncNetPendingLevel : UNetPendingLevel, FCallbackEventDevice. Exe size 272 (0x110). FNetworkNotify vptr at
// +0xA4, FCallbackEventDevice vptr at +0xC8. NetDriver is at +0xA8 in the exe (UPendingLevel::NetDriver).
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
// FTickStat: Huxley's per-object cycle-stat registry (vtable 0x11F7FBD4, two virtuals). One FCycleStat is created lazily
// per UObject (named after it) in the licensee stat group 10002 with id 60000 + running count.
// ---------------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_FTickStat
#define RECOMP_TYPE_FTickStat
struct FHuxleyTickStatEntry		// value of the registry map: 16 bytes (the 24-byte pair adds HashNext + Key)
{
	FString     Name;			// +0x00
	FCycleStat* Stat;			// +0x0C
};
class FTickStat
{
public:
	TMap<UObject*, FHuxleyTickStatEntry> Entries;	// +0x04  20 bytes in the exe (Pairs +4, PairNum +8, Hash +0x10, HashCount +0x14)
	FStatGroup* Group;			// +0x18  group 10002, found on first use
	DWORD       Threshold;		// +0x1C  (guess) 0 = always enable
	INT         bLocked;		// +0x20  (guess) when non-zero the enable flag is left alone
	virtual FCycleStat* GetStat(UObject* Obj);								// slot 0, 0x111A74A0
	virtual void AddCycles(FCycleStat* Stat, INT Cycles);					// slot 1, 0x111A70A0
};
#endif

// ---------------------------------------------------------------------------------------------------------------------
// One 36-byte record of the engine bookkeeping table (global TArray 0x123F0724/0x123F0728, enabled by 0x123F04D0).
// {Engine key, current world, 8 bytes unknown, TMap<..> at +16}. LoadMap resets the entry of the running engine.
// ---------------------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_FHuxleyEngineRecord
#define RECOMP_TYPE_FHuxleyEngineRecord
struct FHuxleyEngineRecord
{
	UEngine*    Engine;			// +0x00  key compared with the engine / GEngine
	UObject*    World;			// +0x04  set to GWorld by LoadMap
	INT         Unknown8[2];	// +0x08
	FMap_Mirror Map;			// +0x10  TArray<20-byte> pairs + hash (emptied by LoadMap, hash freed, HashCount = 8)
};
#endif
