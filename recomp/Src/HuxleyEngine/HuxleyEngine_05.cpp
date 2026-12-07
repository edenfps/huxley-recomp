// HuxleyEngine_05.cpp - huxleyengine.cpp, slice 05 (idx 230-267, 0x111A7A70 - 0x111AA000): the multi-engine start-up used by the
// two dedicated commandlets, UHuxleySystemSettings presets / auto-detect, the UHuxleyAsyncNetPendingLevel state machine,
// UHuxleyGameEngine::Init and the FHuxleyAsyncNetPendingWorld ("?seamless" server side) constructor and notify callbacks.
// Every function keeps its // 0xADDR. Generated functions (operator new, IMPLEMENT_CLASS pieces, ConstructObject<T>, deleting
// destructor, trivial getters) are listed in the NOTES, not written here.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleyEngine_05.types.h"

/*-----------------------------------------------------------------------------
	Globals and routines outside this slice (names are ours unless another slice already named them)
-----------------------------------------------------------------------------*/
extern INT                       GHuxleyEngineTableEnabled;			// 0x123F04D0 (slice 04 name): the assert text is "GMultiEngine"
extern INT                       GHuxleyDummyViewport;				// 0x123F04D4 (slice 04 name): FDummyViewport / null renderer mode
extern INT                       GHuxEngineInstanceCounter;			// 0x123F04D8 number of engine instances created so far (FHuxClientContext::Index)
extern TArray<FHuxClientContext> GHuxClientContexts;				// 0x123F0724 data / 0x123F0728 num (slice 02 name)
extern FHuxleyTcpLink*           g_lpServerTcpLink;					// 0x123F...: the dedicated-server link (slice 04 / HuxleySubsystem_01)
extern FHuxleyTcpLink*           g_lpActiveTcpLink;					// 0x1239A7A0 (slice 04 / HuxleySubsystem_03 name)
extern FArray                    GHuxleyTexturePresetArray;			// 0x123F0730 data / +4 num / +8 max: 216-byte FTextureLODSettings records (slice 01 sees the data pointer as GHuxleyTexturePresets)
// PORT3240: retail 0x12399D50 is one FCompatibilityLevelInfo (40 bytes, copied whole by FEngineLoop::PreInit 0x10910923 from
// appGetCompatibilityLevel); the recomp names are its fields: +0x00 CompositeLevel, +0x10 CPUSpeedLevel, +0x14 CPUMemoryLevel,
// +0x20 GPUDeviceLevel. They were separate zero globals here, so SetPreset(5)/AutoDetectSettings always chose preset 0.
#define g_CompatibilityLevelInfo ((DWORD)GCompatibilityLevelInfo.CompositeLevel)
#define g_dwCompatibilityLevel6 ((DWORD)GCompatibilityLevelInfo.CPUSpeedLevel)
#define g_dwCompatibilityLevel7 ((DWORD)GCompatibilityLevelInfo.CPUMemoryLevel)
#define g_dwCompatibilityLevelD70 ((DWORD)GCompatibilityLevelInfo.GPUDeviceLevel)

extern void   InitPacketTypeFunctions();							// 0x11137070 (ClientTcpLink_17.cpp)
extern void   MMOPermission_CheckTimeouts(CClientTcpLink* pTcpLink);	// 0x11196500 (ClientTcpLink slice 11)
extern void   MMOPermission_LoadConfig();							// 0x11193B90 (name ours): GConfig->GetInt([MMOPermission] CheckVerifyTimeout) into 0x123F0448, logs it
// Link wave 1 call-site switches:
//  - 0x109CA310 (was HuxNetPackages_Set): sets a package name in the net-package filter map at 0x1235DEE0 (case-insensitive key);
//    3240-only engine state, defined in the private engine tree (Port3240_engine.cpp, Core) as SetNetPackageFilter.
//  - 0x10F65AF0 (was HuxTextureLODSettings_Construct) = FTextureLODSettings::Initialize(IniFilename, IniSection) (the engine's
//    own: zero + one entry per TEXTUREGROUP_*). 64BIT/PORT: the 3240 FTextureLODSettings is 216 bytes; the Gears one must be
//    ported to that size before the 216-byte stride below is valid.
//  - the exe's __cfltcvt_init call (was HuxCrtFloatConvInit) is the CRT initialising its float conversion tables; the modern CRT
//    does that itself, the call is dropped.
//  - 0x1090D8A0 (was UpdateTimeAndHandleMaxTickRate) = the engine's frame limiter, Gears name appUpdateTimaAndHandleMaxTickRate
//    (Launch). Differences (port item): the exe clamps a negative delta to 0 instead of calling appErrorf, and uses
//    GIsBenchmarking (0x123A2C04) as the fixed-step switch.
extern void   SetNetPackageFilter(const TCHAR* PackageName, INT Value);
extern void   appUpdateTimaAndHandleMaxTickRate();
extern void   HuxleyActivateSequenceObjects(USequence* Sequence);	// 0x1119A790 (slice 03 area): recursive walk, vtable +384 on every Huxley sequence object
extern FHuxleyTcpLink* HuxNewServerTcpLink();						// 0x111ABD60 on 144 bytes of GMalloc memory (CServerTcpLink, servertcplink.cpp)
extern FHuxleyPendingProgress* HxSetProgress(FMap_Mirror* Map, INT Key, const FHuxleyPendingProgress& Value);	// 0x111A1060 TMap<INT,FHuxleyPendingProgress>::Set, returns the stored record

// Source line numbers of the asserts are those of the original HuxleyEngine.cpp (check() messages in the exe).

// UnrealScript-visible resolution list of the 3240 UClient: vtable +312 (slot 78) fills a TArray of 12-byte records.
// Not named in the 490 header, so it is called through the vtable.
static void HxClientGetSupportedResolutions(UClient* Client, TArray<FHuxScreenResolution>& Out)
{
	Client->GetSupportedResolutions(*(TArray<UClient::FClientDisplayMode>*)&Out);	// slot 78, named (FHuxScreenResolution = 12 bytes)
}

// TMap<INT,FHuxleyPendingProgress>::Find, 0x11199CB0 (thiscall on the map, key passed by pointer). The pair is
// {HashNext, Key, Value[24]} = 32 bytes; returns a pointer to the Value (pair + 8).
FHuxleyPendingProgress* HxFindProgress(const FMap_Mirror& Map, INT Key)
{
	if (!Map.Hash || Map.PairNum <= 0)
	{
		return NULL;
	}
	INT Index = ((INT*)Map.Hash)[Key & (Map.HashNum - 1)];
	if (Index == -1)
	{
		return NULL;
	}
	for (;;)
	{
		INT* Pair = (INT*)((BYTE*)Map.Pairs + 32 * Index);
		if (Pair[1] == Key)
		{
			return (FHuxleyPendingProgress*)(Pair + 2);
		}
		Index = Pair[0];
		if (Index == -1)
		{
			return NULL;
		}
	}
}

// UGameEngine::GPendingNetDriver (+0x4A0 in EngineLayouts3240.txt) is missing from the 490 reference header.
#define HXE_PENDING_NET_DRIVER(Engine)	(*(UNetDriver**)((BYTE*)(Engine) + 0x4A0))

// The 3240 "is this log category suppressed" test that precedes the inlined debugf is FName::SafeSuppressed (0x10908450);
// debugf((EName)N, ...) below stands for "if (!SafeSuppressed(N)) Logf(N, ...)". 772 is NAME_DevNet in the exe's name table.
#define HXE_LOG_DEVNET		((EName)772)

/*-----------------------------------------------------------------------------
	Multi-engine start-up (UDummyClientsCommandlet / UHuxleyServerCommandlet)
-----------------------------------------------------------------------------*/

// 0x111A7AD0  static function; __cdecl with one stack argument (the context hook). Creates one more UGameEngine instance
// next to the running ones, registers it in the context table and suspends it again. Result: the new engine.
// GEngine / GWorld are restored to their previous values before returning.
static UEngine* HuxCreateEngineInstance(void* Hook)
{
	if (!GHuxleyEngineTableEnabled)
	{
		check(GHuxleyEngineTableEnabled);		// "GMultiEngine", HuxleyEngine.cpp:3930
	}
	UEngine* PreviousEngine = GEngine;			// v1
	UWorld* PreviousWorld = GWorld;				// v8
	UClass* EngineClass = UObject::StaticLoadClass(UGameEngine::StaticClass(), NULL, TEXT("engine-ini:Engine.Engine.GameEngine"), NULL, LOAD_None, NULL);	// 0x109B29B0
	check(EngineClass);							// HuxleyEngine.cpp:3936
	GEngine = ConstructObject<UEngine>(EngineClass);	// 0x109095A0
	check(GEngine);								// HuxleyEngine.cpp:3939
	UEngine* NewEngine = GEngine;

	const INT ContextIndex = GHuxClientContexts.Num();	// read before the GWorld reset; used to find the new record again
	GWorld = NULL;
	FHuxClientContext Context;
	Context.Engine = NewEngine;
	Context.World = NULL;
	Context.Index = GHuxEngineInstanceCounter++;
	Context.Hook = Hook;
	GHuxClientContexts.AddItem(Context);		// 0x111A79D0 (+ ~TMap of the temporary 0x111A4520)

	GEngine->Init();							// vtable +276+4 = +280 (slot 70, the 3240 Init)
	GHuxClientContexts(ContextIndex).Suspend();	// 0x1119F3A0 on dword_123F0724 + 36 * ContextIndex

	GEngine = PreviousEngine;
	GWorld = PreviousWorld;
	return NewEngine;
}

// 0x111A7D10  __usercall: eax = Hook, ecx = Count (Hex-Rays shows them as (a1, a2)). Not reproducible as a C++ calling
// convention; callers in this slice pass (Hook, Count). Resets the context table, creates Count engines and makes the
// first one current.
static void HuxInitMultiEngine(void* Hook, INT Count)
{
	GHuxleyEngineTableEnabled = 1;				// "GMultiEngine"
	GHuxClientContexts.Empty(0);				// 0x111A5E40
	for (INT i = 0; i < Count; i++)
	{
		HuxCreateEngineInstance(Hook);
	}
	// QUIRK: Count <= 0 would read GHuxClientContexts' null data pointer here (the commandlets assert Count > 0 first).
	GEngine = GHuxClientContexts.GetTypedData()->Engine;
	if (g_lpClientTcpLink)
	{
		check(!g_lpClientTcpLink);				// HuxleyEngine.cpp:3966
	}
	if (g_lpServerTcpLink)
	{
		check(!g_lpServerTcpLink);				// HuxleyEngine.cpp:3967
	}
}

// 0x111A7E00  UDummyClientsCommandlet vtable slot 70 (+280)
void UDummyClientsCommandlet::CreateCustomEngine()
{
	wcscat_s((TCHAR*)appCmdLine(), 0x400, TEXT(" -NULLRENDERER -NORC"));	// appCmdLine() (0x109682A0) returns the 1024-character buffer "Str"
	INT ClientCount = 1;
	Parse(appCmdLine(), TEXT("CLIENTS="), ClientCount);						// 0x10969FB0
	if (ClientCount <= 0)
	{
		check(ClientCount > 0);					// HuxleyEngine.cpp:4083
	}
	GHuxleyDummyViewport = 1;
	HuxInitMultiEngine(NULL, ClientCount);
	GWarn->Logf(TEXT("%d Clients initialized"), ClientCount);				// 0x1096BA00 on the output device 0x1239AB70
}

// 0x111A7ED0  UHuxleyServerCommandlet vtable slot 70 (+280). Unlike the clients commandlet it does NOT add the
// -NULLRENDERER -NORC switches, and it creates the dedicated-server account link and stores it as the context hook.
void UHuxleyServerCommandlet::CreateCustomEngine()
{
	INT ServerCount = 1;
	Parse(appCmdLine(), TEXT("SERVERS="), ServerCount);						// 0x10969FB0
	if (ServerCount <= 0)
	{
		check(ServerCount > 0);					// HuxleyEngine.cpp:4208
	}
	GHuxleyDummyViewport = 1;
	HuxInitMultiEngine(NULL, ServerCount);
	GWarn->Logf(TEXT("[MMO] %d BattleServers initialized."), ServerCount);
	if (g_lpServerTcpLink)
	{
		check(!g_lpServerTcpLink);				// HuxleyEngine.cpp:4215
	}
	// appMalloc(144, 8) + the CServerTcpLink constructor 0x111ABD60 (servertcplink.cpp, not in the generated headers)
	g_lpServerTcpLink = HuxNewServerTcpLink();
	HXE_VCall0(g_lpServerTcpLink, 132);			// vtable +132 (slot 33). On CClientTcpLink slot 33 is SendConnect; the server link's meaning is not decoded.
	GHuxClientContexts.GetTypedData()->Hook = g_lpServerTcpLink;		// context 0: its Tick(0) (slot 12) is called by the commandlet's main loop
}

/*-----------------------------------------------------------------------------
	UHuxleySystemSettings
-----------------------------------------------------------------------------*/

// 0x111A8670  vtable +280 (slot 70), shared by UHuxleySystemSettings and UHuxleySystemSettingsUser
// Preset 5 means "the detected level" (g_CompatibilityLevelInfo - 1); presets are clamped to 0..4.
void UHuxleySystemSettings::SetPreset(INT Preset)
{
	UHuxleyGameEngine* HuxEngine = Cast<UHuxleyGameEngine>(GEngine);	// 0x11160060
	if (HuxEngine)
	{
		INT Index = (Preset == 5) ? g_CompatibilityLevelInfo - 1 : Preset;
		if (Index >= 0)
		{
			if (Index >= 4)
			{
				Index = 4;
			}
		}
		else
		{
			Index = 0;
		}
		eventCopyPreset(HuxEngine->SystemSettingsPreset[Index]);	// FindFunctionChecked(HUXLEYGAME_CopyPreset) + ProcessEvent (vtable +244)
		eventEvaluateForUI();										// HUXLEYGAME_EvaluateForUI
		PresetsSelection.Empty();									// Num = 0, free the memory when it had any
		PresetsSelection.AddItem(Preset);							// the original Preset (5 stays 5)
	}
}

// 0x111A8770  vtable +276 (slot 69), shared by UHuxleySystemSettings and UHuxleySystemSettingsUser
// Selects preset 5, then lowers texture quality / detail / directional-light-map to what the three detected hardware
// levels allow (g_dwCompatibilityLevel7, ...D70, ...6) and copies parts of the level-D70 preset.
void UHuxleySystemSettings::AutoDetectSettings()
{
	SetPreset(5);													// vtable +280
	UHuxleyGameEngine* HuxEngine = Cast<UHuxleyGameEngine>(GEngine);	// 0x11160060
	if (HuxEngine)
	{
		UBOOL bDirectionalLightMap = EnableDirectionalLightMap;		// bit 9 of +0x88
		FLOAT TextureQualityValue = TextureQuality.GetCurrentValue();	// 0x10C32A50 on +0x8C
		FLOAT DetailModeValue = DetailMode.GetCurrentValue();			// 0x10C32A50 on +0xC8

		if ((DWORD)(g_dwCompatibilityLevel7 - 1) <= 4)
		{
			UHuxleySystemSettings* Preset = HuxEngine->SystemSettingsPreset[g_dwCompatibilityLevel7 - 1];	// +0x518 + 4 * (level - 1)
			FLOAT Value = Preset->TextureQuality.GetCurrentValue();
			if (Value < TextureQualityValue)
			{
				TextureQualityValue = Value;
			}
			if (bDirectionalLightMap > (UBOOL)Preset->EnableDirectionalLightMap)
			{
				bDirectionalLightMap = Preset->EnableDirectionalLightMap;
			}
			Value = Preset->DetailMode.GetCurrentValue();
			if (Value < DetailModeValue)
			{
				DetailModeValue = Value;
			}
		}
		if ((DWORD)(g_dwCompatibilityLevelD70 - 1) <= 4)
		{
			UHuxleySystemSettings* Preset = HuxEngine->SystemSettingsPreset[g_dwCompatibilityLevelD70 - 1];
			RenderScreenPercentage = Preset->RenderScreenPercentage;	// 5 dwords +0x74..+0x87
			ShaderModel2 = Preset->ShaderModel2;						// 0x1000
			if (bDirectionalLightMap > (UBOOL)Preset->EnableDirectionalLightMap)
			{
				bDirectionalLightMap = Preset->EnableDirectionalLightMap;
			}
			EnableDynamicShadow = Preset->EnableDynamicShadow;			// 0x2
			EnableBloom = Preset->EnableBloom;							// 0x8
			EnableDoF = Preset->EnableDoF;								// 0x40
			HDRRendering = Preset->HDRRendering;						// 0x400
			AnisoFilterLevel = Preset->AnisoFilterLevel;				// 5 dwords +0xA0..+0xB3
			LightQuality = Preset->LightQuality;						// 5 dwords +0xB4..+0xC7
			FLOAT Value = Preset->TextureQuality.GetCurrentValue();
			if (Value < TextureQualityValue)
			{
				TextureQualityValue = Value;
			}
			Value = Preset->DetailMode.GetCurrentValue();
			if (Value < DetailModeValue)
			{
				DetailModeValue = Value;
			}
		}
		if ((DWORD)(g_dwCompatibilityLevel6 - 1) <= 4)
		{
			FLOAT Value = HuxEngine->SystemSettingsPreset[g_dwCompatibilityLevel6 - 1]->DetailMode.GetCurrentValue();
			if (Value < DetailModeValue)
			{
				DetailModeValue = Value;
			}
		}
		EnableDirectionalLightMap = bDirectionalLightMap;
		TextureQuality.SetCurrentValue(TextureQualityValue > 1.0f ? TextureQualityValue : 1.0f, TRUE);	// 0x10C361C0 on +0x8C
		DetailMode.SetCurrentValue(DetailModeValue, TRUE);												// 0x10C361C0 on +0xC8
		eventEvaluateForUI();
	}
}

/*-----------------------------------------------------------------------------
	Pending-progress bookkeeping shared by the pending level and the pending world
-----------------------------------------------------------------------------*/

// 0x111A8290  cdecl(map, localUID). Rebuilds UHuxleyGameEngine::MultiplayTransitionInfo from the per-player records,
// skipping the local player: {name, progress / 100}.
// QUIRK: it walks the sparse array's whole Data (PairNum) without checking the allocation flags; a freed slot would be read
// as a record. Nothing in the exe ever removes a player from the map, so there are no holes in practice.
void HxUpdateTransitionInfo(FMap_Mirror* ProgressMap, INT LocalUID)
{
	UHuxleyGameEngine* HuxEngine = Cast<UHuxleyGameEngine>(GEngine);	// 0x11160060
	if (HuxEngine)
	{
		HuxEngine->MultiplayTransitionInfo.Empty();						// 0x1119F5D0 (+0x52C)
		for (INT Index = 0; Index >= 0 && Index < ProgressMap->PairNum; Index++)
		{
			FHuxleyPendingProgress* Entry = (FHuxleyPendingProgress*)((BYTE*)ProgressMap->Pairs + 32 * Index + 8);
			if (Entry->PID != LocalUID)
			{
				FTransitionPlayerInfo Info;
				Info.Progress = 0.f;
				HuxEngine->MultiplayTransitionInfo.AddItem(Info);			// 0x111A6A40
				FTransitionPlayerInfo& Last = HuxEngine->MultiplayTransitionInfo.Last();	// 0x111A6410 (Last(0))
				Last.PlayerName = Entry->Name;
				Last.Progress = Entry->Progress / 100.0;
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	FHuxleyAsyncNetPendingWorld
-----------------------------------------------------------------------------*/

// 0x111A83F0  (name ours) the world is up: hook it to the net driver, leave the transition and mark the object finished.
void FHuxleyAsyncNetPendingWorld::OnWorldLoaded()
{
	if (GWorld)
	{
		GWorld->NetDriver->Notify = GWorld;			// [GWorld+0xD8]->+0x5C = GWorld+0x44 (UWorld's FNetworkNotify)
	}
	Engine->TransitionType = TT_None;				// +0x310
	appUpdateTimaAndHandleMaxTickRate();		// 0x1090D8A0
	UHuxleyGameEngine* HuxEngine = Cast<UHuxleyGameEngine>(GEngine);	// 0x11160060
	if (HuxEngine)
	{
		HuxEngine->MultiplayTransitionInfo.Empty();	// 0x1119F5D0
	}
	bFinished = 1;
	debugf(TEXT("AsyncNetPendingWorld - BeginPlay at %.2f"), appSeconds());
}

// 0x111A8B90  (name ours) the map is loaded synchronously (the constructor's normal path): LoadMap the URL, tell the clients.
void FHuxleyAsyncNetPendingWorld::FinishSyncLoad()
{
	FString Error;
	HXE_PENDING_NET_DRIVER(Engine) = NetDriver;
	if (NetDriver)
	{
		NetDriver->RemoveFromRoot();				// 0x1099C180 (ObjectFlags &= ~RF_RootSet)
	}
	GCallbackEvent->Register(CALLBACK_HuxleyPreloadObject, this);		// vtable +0x20 of the callback observer; event 49 = CALLBACK_HuxleyPreloadObject (Huxley enum entry, EventCount 50)
	Engine->LoadMap(URL, NULL, Error);				// UGameEngine::LoadMap, vtable +0x19C (slot 103 on UHuxleyGameEngine = 0x111A45A0)
	GCallbackEvent->Unregister(CALLBACK_HuxleyPreloadObject, this);	// vtable +0x24
	FHuxleyPendingProgress* Entry = HxFindProgress(ProgressMap, LocalUID);	// 0x11199CB0
	if (Entry)
	{
		SendProgress(Entry, 0);						// 0x1119A870
	}
	World = GWorld;
	HXE_PENDING_NET_DRIVER(Engine) = NULL;
	Engine->TransitionType = TT_Connecting;			// 4
	bReady = 1;
	BroadcastText(TEXT("SERVERREADY"));				// 0x11198E50
	OnWorldLoaded();								// 0x111A83F0
}

// 0x111A95A0  async-load completion callback of the (dead) LoadPackageAsync branch of the constructor below: an empty function (retn).
static void HxAsyncLoadIgnored(UObject* LinkerRoot, void* CallbackUserData)
{
}

// 0x111A9600  The FURL is passed BY VALUE (the exe's 80-byte FURL: 0x10AC4ED0 copies it into the member, 0x1090E6D0 destroys the
// parameter at the end). The constructor is UWorld::Listen's server half: when this machine is (or may be) a server it builds
// the net driver from the Engine.ini NetworkDevice class and listens on the URL.
FHuxleyAsyncNetPendingWorld::FHuxleyAsyncNetPendingWorld(UHuxleyGameEngine* InEngine, FHuxURL3240 InURL)
	: NetDriver(NULL)
	, URL(InURL)
{
	Engine = InEngine;
	World = NULL;
	bFinished = 0;
	MinPlayers = 0;
	Unknown6C = 0;
	BRTWaitTimeout = 60000.0f;	// PORT3240: retail 0x111A9655 (0x476A6000 = 60000.0f, i.e. 60 s when BattleServer/BRTWaitTimeout is missing)
	bReady = 0;
	bAsyncLoad = 0;
	appMemzero(&ProgressMap, sizeof(ProgressMap));
	ProgressMap.HashNum = 8;
	UHuxleyGameEngine* HuxEngine = Cast<UHuxleyGameEngine>(GEngine);	// 0x11160060 (not InEngine)
	if (HuxEngine)
	{
		HuxEngine->MultiplayTransitionInfo.Empty();	// 0x1119F5D0
	}
	LastTickTime = appSeconds();
	LastProgressTime = LastTickTime;

	// the listen part is skipped on a plain client (no "listen", "Master" or "RemoteMasterServer" URL option)
	if (!GIsClient || URL.HasOption(TEXT("listen")) || URL.HasOption(TEXT("Master")) || URL.HasOption(TEXT("RemoteMasterServer")))	// 0x10ABD7D0
	{
		FString Error;
		MinPlayers = _wtoi(URL.GetOption(TEXT("MinPlayers="), TEXT("0")));		// 0x10ABD850
		GConfig->GetFloat(TEXT("BattleServer"), TEXT("BRTWaitTimeout"), BRTWaitTimeout, GEngineIni);	// vtable +12, millisecond value (exe: GEngineIni 0x123A2C18)
		BRTWaitTimeout = BRTWaitTimeout / 1000.0;
		UClass* NetDriverClass = UObject::StaticLoadClass(UNetDriver::StaticClass(), NULL, TEXT("engine-ini:Engine.Engine.NetworkDevice"), NULL, LOAD_None, NULL);	// 0x109B29B0
		NetDriver = (UNetDriver*)UObject::StaticConstructObject(NetDriverClass);
		if (NetDriver->InitListen(this, InURL, Error))							// vtable +0x12C; the by-value parameter, not the member copy
		{
			NetDriver->AddToRoot();												// 0x1099C170 (ObjectFlags |= RF_RootSet); not in UWorld::Listen
			static UBOOL LanPlay = ParseParam(appCmdLine(), TEXT("lanplay"));	// guard bit 0 of 0x123F0F44, value 0x123F0F40
			if (!LanPlay)
			{
				if (NetDriver->MaxInternetClientRate < NetDriver->MaxClientRate && NetDriver->MaxInternetClientRate > 2500)	// +0x88 / +0x84
				{
					NetDriver->MaxClientRate = NetDriver->MaxInternetClientRate;
				}
			}
			FHuxleyTcpLink* Link = GIsClient ? (FHuxleyTcpLink*)g_lpClientTcpLink : g_lpServerTcpLink;
			g_lpActiveTcpLink = Link;
			if (Link)
			{
				Link->Slot27();													// vtable +0x6C (empty on CClientTcpLink)
			}
			// QUIRK: no null checks on the subsystem or on SelectPlayer.
			UHuxleySubsystem* Subsystem = Cast<UHuxleySubsystem>(InEngine->OnlineSubsystem);	// 0x1119A200
			LocalUID = Subsystem->m_nUID;
			FHuxleyPendingProgress LocalRecord;
			LocalRecord.PID = LocalUID;
			LocalRecord.Name = Subsystem->m_SelectPlayer->m_stPlayer.strName;
			LocalRecord.Progress = 0.f;
			LocalRecord.Unknown14 = 0;
			HxSetProgress(&ProgressMap, LocalUID, LocalRecord);					// 0x111A1060
		}
		else
		{
			debugf(TEXT("Failed to listen: %s"), *Error);
			NetDriver = NULL;
			return;																// the load below is skipped
		}
	}

	if (bAsyncLoad)		// always 0: set in the initialiser above and never written before this test
	{
		UObject::LoadPackageAsync(URL.Map, HxAsyncLoadIgnored, this);			// 0x109D67C0 on +0x28 (URL.Map)
		HuxleyActivateSequenceObjects(GWorld->GetGameSequence());				// 0x10ACF890 / 0x1119A790
	}
	else
	{
		FinishSyncLoad();														// 0x111A8B90
	}
}

// 0x111A9BB0  FNetworkNotify slot 0
EAcceptConnection FHuxleyAsyncNetPendingWorld::NotifyAcceptingConnection()
{
	check(NetDriver);			// HuxleyEngine.cpp:2331
	if (NetDriver->ServerConnection)
	{
		// We are a client and we don't welcome incoming connections.
		debugf(HXE_LOG_DEVNET, TEXT("NotifyAcceptingConnection: Client refused"));
		return ACCEPTC_Reject;
	}
	else
	{
		debugf(HXE_LOG_DEVNET, TEXT("NotifyAcceptingConnection: Server AsyncWorld accept"));
		return ACCEPTC_Accept;
	}
}

// 0x111AA000  FNetworkNotify slot 1. The log goes to name 787 (a Huxley-added category), not 772.
void FHuxleyAsyncNetPendingWorld::NotifyAcceptedConnection(UNetConnection* Connection)
{
	check(NetDriver != NULL);							// HuxleyEngine.cpp:2356
	check(NetDriver->ServerConnection == NULL);			// HuxleyEngine.cpp:2357
	debugf((EName)787, TEXT("Open AsyncWorld %s %s"), appTimestamp(), *Connection->LowLevelGetRemoteAddress());	// vtable +284 on the connection
}

// 0x111A9CA0  FNetworkNotify slot 2
// EXE DIFFERENCE from UWorld::NotifyAcceptingChannel: a client accepts only actor channels (CHTYPE_File is refused), and the
// server's file-channel and control-channel branches have no package-map conditions.
UBOOL FHuxleyAsyncNetPendingWorld::NotifyAcceptingChannel(UChannel* Channel)
{
	check(Channel);										// HuxleyEngine.cpp:2363
	check(Channel->Connection);							// HuxleyEngine.cpp:2364
	check(Channel->Connection->Driver);					// HuxleyEngine.cpp:2365
	UNetDriver* Driver = Channel->Connection->Driver;
	if (Driver->ServerConnection)
	{
		// We are a client and the server has just opened up a new channel.
		if (Channel->ChType != CHTYPE_Actor)
		{
			debugf(HXE_LOG_DEVNET, TEXT("Client refusing unwanted channel of type %i"), (BYTE)Channel->ChType);
			return 0;
		}
		return 1;
	}
	// We are the server.
	if (Channel->ChIndex == 0 && Channel->ChType == CHTYPE_Control)
	{
		debugf(HXE_LOG_DEVNET, TEXT("NotifyAcceptingChannel Control %i server : Accepted"), 0);
		return 1;
	}
	if (Channel->ChType == CHTYPE_File)
	{
		debugf(HXE_LOG_DEVNET, TEXT("NotifyAcceptingChannel File %i server : Accepted"), Channel->ChIndex);
		return 1;
	}
	debugf(HXE_LOG_DEVNET, TEXT("NotifyAcceptingChannel %i %i server : Refused"), (BYTE)Channel->ChType, Channel->ChIndex);
	return 0;
}

// 0x111A99B0  FNetworkNotify slot 3
UWorld* FHuxleyAsyncNetPendingWorld::NotifyGetWorld()
{
	return World;
}

// 0x111A99C0  FNetworkNotify slot 5: asks the loaded world (its FNetworkNotify subobject, vtable slot 5)
UBOOL FHuxleyAsyncNetPendingWorld::NotifySendingFile(UNetConnection* Connection, FGuid GUID)
{
	if (World)
	{
		return World->NotifySendingFile(Connection, GUID);
	}
	return 0;
}

// 0x111A9B60  FNetworkNotify slot 6
void FHuxleyAsyncNetPendingWorld::NotifyReceivedFile(UNetConnection* Connection, INT PackageIndex, const TCHAR* Error, UBOOL Skipped)
{
	appErrorf(TEXT("Level received unexpected file"));	// HuxleyEngine.cpp:2542
}

// 0x111A9A10  FNetworkNotify slot 7 (stdcall on the exe side: the engine is taken from GEngine)
void FHuxleyAsyncNetPendingWorld::NotifyProgress(const TCHAR* Str1, const TCHAR* Str2, FLOAT Seconds)
{
	GEngine->SetProgress(Str1, Str2, Seconds);			// vtable +300 (slot 75)
}

// 0x111A9A40  slot 8
UNetDriver* FHuxleyAsyncNetPendingWorld::GetDriver()
{
	return NetDriver;
}

// 0x111A9A50  slot 9 (void)
void FHuxleyAsyncNetPendingWorld::SendJoin()
{
	check(!"You should never reach here");				// HuxleyEngine.cpp:2558
}

// 0x111A9AB0  slot 10
UBOOL FHuxleyAsyncNetPendingWorld::TrySkipFile()
{
	check(!"You should never reach here");				// HuxleyEngine.cpp:2563
	return 0;
}

// 0x111A9EF0  FCallbackEventDevice slot 3 (this = object + 4; both arguments are ignored). Registered as an observer of
// callback event 49 for the duration of LoadMap, so it runs while the map loads: every 0.1 s it updates the local progress
// record, broadcasts it every 2 s, pumps the net driver and the account link.
void FHuxleyAsyncNetPendingWorld::Send(ECallbackEventType InType, UObject* InObject)
{
	const DOUBLE Now = appSeconds();
	const FLOAT DeltaSeconds = (FLOAT)(Now - LastTickTime);
	if (DeltaSeconds > 0.1)
	{
		LastTickTime = Now;
		FHuxleyPendingProgress* Entry = HxFindProgress(ProgressMap, LocalUID);	// 0x11199CB0
		if (Entry)
		{
			Entry->Progress = HXE_TRANSITION_PROGRESS(Engine) * 100.0;
			if (Now - LastProgressTime > 2.0)
			{
				LastProgressTime = Now;
				SendProgress(Entry, 0);					// 0x1119A870
			}
		}
		if (NetDriver)
		{
			NetDriver->TickDispatch(DeltaSeconds);		// vtable +308
			NetDriver->TickFlush();						// vtable +304
		}
		if (GIsClient && g_lpClientTcpLink)
		{
			MMOPermission_CheckTimeouts(g_lpClientTcpLink);	// 0x11196500
			g_lpClientTcpLink->Tick(0);					// vtable +0x30
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyAsyncNetPendingLevel
-----------------------------------------------------------------------------*/

// 0x111A8490  vtable +276 (slot 69) = UPendingLevel::Tick
void UHuxleyAsyncNetPendingLevel::Tick(FLOAT DeltaTime)
{
	UNetPendingLevel::Tick(DeltaTime);					// 0x10F041F0
	SendAckProgress(FALSE);								// 0x111A6670
	if (Success)
	{
		UGameEngine* GameEngine = CastChecked<UGameEngine>(GEngine);
		UWorld* LoadedWorld = (UWorld*)ObjRef1;
		NetDriver->Notify = LoadedWorld;				// FNetworkNotify subobject of the world (+0x44), NULL when no world yet
		SendJoin();										// vtable +284 (slot 71)
		GameEngine->GPendingLevel = NULL;				// +0x388
		UHuxleyGameEngine* HuxEngine = Cast<UHuxleyGameEngine>(GEngine);	// 0x11160060
		if (HuxEngine)
		{
			HuxEngine->MultiplayTransitionInfo.Empty();	// 0x1119F5D0
		}
		debugf(TEXT("AsyncPendingLevel - BeginPlay"));
	}
}

// 0x111A8530  (name ours) the level is loaded (or needs no async load): run LoadMap with this pending level, switch the
// net driver over to the pending level's notify and send the HELLO.
void UHuxleyAsyncNetPendingLevel::FinishLevelLoad()
{
	UGameEngine* GameEngine = CastChecked<UGameEngine>(GEngine);
	LastCallbackTime = appSeconds();
	GCallbackEvent->Register(CALLBACK_HuxleyPreloadObject, this);			// FCallbackEventDevice subobject (+0xC8), vtable +0x20
	FString Error;
	GameEngine->LoadMap(URL, this, Error);							// vtable +0x19C, URL = +0x54
	NetDriver->Notify = this;										// FNetworkNotify subobject (+0xA4)
	ObjRef1 = GWorld;
	GCallbackEvent->Unregister(CALLBACK_HuxleyPreloadObject, this);		// vtable +0x24
	SendAckProgress(TRUE);											// 0x111A6670
	GameEngine->TransitionType = TT_Connecting;						// 4
	Unknown53 = 0;
	bReady = 1;
	appUpdateTimaAndHandleMaxTickRate();						// 0x1090D8A0
	UHuxleyGameEngine* HuxEngine = Cast<UHuxleyGameEngine>(GEngine);	// 0x11160060
	if (HuxEngine)
	{
		HuxEngine->MultiplayTransitionInfo.Empty();					// 0x1119F5D0
	}
	SendHello();													// 0x111A68C0
}

// 0x111A8C90  async-load completion callback (__usercall: the engine class initialisation needs edi, which carries no argument).
static void HxAsyncLevelLoaded(UObject* LevelPackage, void* CallbackUserData)
{
	UHuxleyAsyncNetPendingLevel* Pending = (UHuxleyAsyncNetPendingLevel*)CallbackUserData;
	if (Pending->Unknown53)
	{
		Pending->ObjRef0 = LevelPackage;
		Pending->Unknown53 = 0;
		Pending->ObjRef1 = FindObjectChecked<UWorld>(LevelPackage, TEXT("TheWorld"));	// PORT3240: retail 0x111A8CE1 -> StaticFindObjectChecked 0x109A3770 (fatal when missing)
		Pending->FinishLevelLoad();									// 0x111A8530
	}
}

// 0x111A8D00  (name ours) start loading the level named PackageName; the first call per pending level wins.
void UHuxleyAsyncNetPendingLevel::StartAsyncLevelLoad(const FString& PackageName)
{
	if (!Unknown53)
	{
		Unknown53 = 1;
		if (Unknown61 == 0)
		{
			FinishLevelLoad();										// load it right away (0x111A8530)
		}
		else
		{
			UGameEngine* GameEngine = CastChecked<UGameEngine>(GEngine);
			GameEngine->TransitionType = TT_Loading;				// 2
			HXE_TRANSITION_PROGRESS(GameEngine) = 0.f;
			GameEngine->RedrawViewports();							// 0x10AC03C0 (no arguments)
			UObject::LoadPackageAsync(PackageName, HxAsyncLevelLoaded, this);	// 0x109D67C0
			HuxleyActivateSequenceObjects(GWorld->GetGameSequence());			// 0x10ACF890 / 0x1119A790
		}
	}
}

// 0x111A8D80  FNetworkNotify slot 4 (this = object + 0xA4): the server's text messages while the level loads.
// Messages: PRELOAD PKG=<map>, PLAYER PID= NAME=, PROGRESS PID= PRG=, SERVERREADY; anything else goes to the base class.
void UHuxleyAsyncNetPendingLevel::NotifyReceivedText(UNetConnection* Connection, const TCHAR* Text)
{
	debugf(HXE_LOG_DEVNET, TEXT("AsyncPendingLevel received: (%.2f) %s"), appSeconds(), Text);
	if (ParseCommand(&Text, TEXT("PRELOAD")))
	{
		bNeedHello = 1;
		if (Unknown53 == 0 && ObjRef1 == NULL)
		{
			FString PackageName;
			Parse(Text, TEXT("PKG="), PackageName);					// 0x1096DA50
			URL.Map = PackageName;
			StartAsyncLevelLoad(PackageName);						// 0x111A8D00
		}
	}
	else
	{
		if (ParseCommand(&Text, TEXT("PLAYER")))
		{
			// QUIRK: the PID local is the 32-bit slot that held the Connection argument; when the text has no "PID=" the
			// connection pointer's low 32 bits become the key. 64BIT: INT conversion of a pointer.
			INT PID = (INT)(PTRINT)Connection;
			Parse(Text, TEXT("PID="), PID);
			FHuxleyPendingProgress* Entry = HxFindProgress(ProgressMap, PID);	// 0x11199CB0
			if (!Entry)
			{
				FHuxleyPendingProgress NewRecord;
				NewRecord.PID = 0;
				NewRecord.Progress = 0.f;
				NewRecord.Unknown14 = 0;
				Entry = HxSetProgress(&ProgressMap, PID, NewRecord);			// 0x111A1060
				Entry->PID = PID;
			}
			Parse(Text, TEXT("NAME="), Entry->Name);
		}
		else if (ParseCommand(&Text, TEXT("PROGRESS")))
		{
			INT PID = (INT)(PTRINT)Connection;				// same quirk as above
			Parse(Text, TEXT("PID="), PID);
			FHuxleyPendingProgress* Entry = HxFindProgress(ProgressMap, PID);
			if (Entry)
			{
				Parse(Text, TEXT("PRG="), Entry->Progress);				// 0x10969F60
			}
			HxUpdateTransitionInfo(&ProgressMap, LocalUID);			// 0x111A8290
		}
		else if (ParseCommand(&Text, TEXT("SERVERREADY")))
		{
			bServerReady = 1;
			SendHello();											// 0x111A68C0
		}
		else
		{
			UNetPendingLevel::NotifyReceivedText(Connection, Text);	// 0x10F049B0
		}
	}
	// The exe reaches this test through three paths; all of them reduce to this condition (PRELOAD that already started the load
	// has set Unknown53 or ObjRef1 by now).
	if (Unknown53 == 0 && ObjRef1 == NULL && Success)
	{
		StartAsyncLevelLoad(URL.Map);								// 0x111A8D00 with URL.Map (+0x70)
	}
	Unknown55 = Success;
	LastAckTime = appSeconds();
}

/*-----------------------------------------------------------------------------
	UHuxleyGameEngine
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111A9060  vtable +280 (slot 70) = the 3240 UEngine::Init override (slot 69 is Tick, 0x1119A980). The brief calls it "engine init".
// It runs the base UGameEngine::Init (0x10AC6420) in the middle.
void UHuxleyGameEngine::Init()
{
	// texture quality presets: [TextureLODSettings_0 .. n] sections of the ini
	for (INT PresetIndex = 0; ; PresetIndex++)
	{
		FString SectionName = FString::Printf(TEXT("TextureLODSettings_%d"), PresetIndex);	// 0x1093FF10
		TArray<FString> Section;
		if (!GConfig->GetSection(*SectionName, Section, GEngineIni))						// vtable +20; exe passes word_123A2C18 = GEngineIni
		{
			break;
		}
		// QUIRK: the array grows by one, but the record is built at index PresetIndex, not at the new last index (they are the same
		// only when the global array was empty on entry; with several engine instances in one process it is not).
		GHuxleyTexturePresetArray.Add(1, 216, DEFAULT_ALIGNMENT);											// 0x109015B0 / 0x10966550
		((FTextureLODSettings*)((BYTE*)GHuxleyTexturePresetArray.GetData() + 216 * PresetIndex))->Initialize(GEngineIni, *SectionName);	// 0x10F65AF0 (GEngineIni, exe word_123A2C18)
	}
	NumTextureQualityPreset = GHuxleyTexturePresetArray.Num();							// +0x4F4

	SystemSettings = ConstructObject<UHuxleySystemSettingsUser>(UHuxleySystemSettingsUser::StaticClass());	// 0x111A8AB0
	for (BYTE PresetIdx = 0; PresetIdx < 5; PresetIdx++)
	{
		FString PresetName = FString::Printf(TEXT("SystemSettings%d"), (INT)(char)PresetIdx);
		SystemSettingsPreset[PresetIdx] = ConstructObject<UHuxleySystemSettings>(UHuxleySystemSettings::StaticClass(), INVALID_OBJECT, FName(*PresetName, FNAME_Add, TRUE));	// 0x111A81B0
	}
	ApplySystemSettings();																// vtable +428

	TArray<FString> NetPackages;
	GConfig->GetArray(TEXT("Engine.Engine"), TEXT("NetPackages"), NetPackages, GEngineIni);	// vtable +0 (exe: GEngineIni 0x123A2C18)
	for (INT PackageIndex = 0; PackageIndex < NetPackages.Num(); PackageIndex++)
	{
		SetNetPackageFilter(*NetPackages(PackageIndex), 1);							// 0x109CA310
	}
	MMOPermission_LoadConfig();															// 0x11193B90
	InitPacketTypeFunctions();															// 0x11137070
	UGameEngine::Init();																// 0x10AC6420
	if (GIsGame && !GIsEditor && !GIsUCC)
	{
		if (!SystemSettings->ConfigSaved)												// 0x2000 at +0x88
		{
			SystemSettings->AutoDetectSettings();										// vtable +276
		}
	}
	ApplySystemSettings();																// vtable +428
	SystemSettings->SupportedResolutions.Empty();										// 0x1090BFE0 on +0x68
	if (Client)
	{
		TArray<FHuxScreenResolution> Resolutions;
		HxClientGetSupportedResolutions(Client, Resolutions);							// UClient vtable +312
		for (INT ResolutionIndex = 0; ResolutionIndex < Resolutions.Num(); ResolutionIndex++)
		{
			SystemSettings->SupportedResolutions.AddItem(FString::Printf(TEXT("%dx%d"), Resolutions(ResolutionIndex).Width, Resolutions(ResolutionIndex).Height));	// 0x10AE7C70 / 0x1090BE30
		}
	}
	GDebugToolExec = new FHuxleyDebugToolExec;											// appMalloc(16, 8)
	if (!GHuxleyEngineTableEnabled && !GIsUCCMake && !GIsEditor && GIsClient)
	{
		if (g_lpClientTcpLink)
		{
			check(!g_lpClientTcpLink);													// HuxleyEngine.cpp:3168
		}
		g_lpClientTcpLink = new CClientTcpLink;											// appMalloc(132, 8) + CClientTcpLink::CClientTcpLink
	}
}
#endif // RECOMP_PENDING_DECLS

// Third class-registration callbacks (UClass ctor arg after StaticConstructor; exe GetPrivateStaticClass 0x111A6C70 / 0x111A6D80)
// set the UCommandlet flag bits (+128): dummy clients = IsClient|LogToConsole|ShowErrorCount, server = IsServer|LogToConsole|ShowErrorCount.
void UDummyClientsCommandlet::InitializeIntrinsicPropertyValues()	// 0x11198200: bits = 0x1A
{
	IsServer = 0;
	IsClient = 1;
	IsEditor = 0;
	LogToConsole = 1;
	ShowErrorCount = 1;
}

void UHuxleyServerCommandlet::InitializeIntrinsicPropertyValues()	// 0x11198250: bits = 0x19
{
	IsServer = 1;
	IsClient = 0;
	IsEditor = 0;
	LogToConsole = 1;
	ShowErrorCount = 1;
}

template<int Ours, int Exe> struct HxEngine05SizeIs { static_assert(Ours == Exe, "class size differs from the exe"); };
template struct HxEngine05SizeIs<sizeof(UDummyClientsCommandlet), 132>;
template struct HxEngine05SizeIs<sizeof(UHuxleyServerCommandlet), 132>;
template struct HxEngine05SizeIs<sizeof(FURL), 80>;
template struct HxEngine05SizeIs<sizeof(FHuxURL3240), 80>;
template struct HxEngine05SizeIs<STRUCT_OFFSET(FHuxleyAsyncNetPendingWorld, NetDriver), 0x08>;
template struct HxEngine05SizeIs<STRUCT_OFFSET(FHuxleyAsyncNetPendingWorld, Engine), 0x5C>;
template struct HxEngine05SizeIs<STRUCT_OFFSET(FHuxleyAsyncNetPendingWorld, bFinished), 0x64>;
template struct HxEngine05SizeIs<STRUCT_OFFSET(FHuxleyAsyncNetPendingWorld, LastTickTime), 0x78>;
template struct HxEngine05SizeIs<STRUCT_OFFSET(FHuxleyAsyncNetPendingWorld, ProgressMap), 0x90>;
template struct HxEngine05SizeIs<sizeof(FHuxleyAsyncNetPendingWorld), 0xA4>;
template struct HxEngine05SizeIs<sizeof(FHuxleyDebugToolExec), 16>;
template struct HxEngine05SizeIs<sizeof(FDebugToolExec), 16>;	// PORT3240: retail base, vptr + TArray PIEFrames
