// HuxleyEngine_04.cpp - huxleyengine.cpp reconstruction, slice 04 (idx 127-229, 0x111A4360 - 0x111A79D0..0x111A79EC).
// 103 functions: 1 UHuxleyEditorPlayer::Exec, UHuxleyGameEngine::LoadMap (the Huxley master-server / quest-client hookup),
// the 24 FDummyViewport stubs + the two UHuxleyWindowsClient viewport factories, the UHuxleyAsyncNetPendingLevel pieces
// (constructor, Serialize, SendHello, ack/progress throttle), FTickStat (per-object cycle stats), and ~60 compiler-generated
// functions (class registration, deleting dtors, template instantiations) that are only listed in HuxleyEngine_04.NOTES.md.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleyEngine_04.types.h"
#include "HuxleyEngine_02.types.h"	// FHuxClientContext

// ---- callees / globals outside this slice (names are ours) ----
extern FHuxleyTcpLink* g_lpServerTcpLink;			// HuxleySubsystem_01.cpp (dedicated-server link)
extern FHuxleyTcpLink* g_lpActiveTcpLink;			// 0x1239A7A0 (HuxleySubsystem_03.cpp names it); LoadMap rewrites it
extern INT GHuxleyDummyViewport;					// 0x123F04D4
extern INT GHuxleyEngineTableEnabled;				// 0x123F04D0 (name ours): engine bookkeeping table is active
extern TArray<FHuxClientContext> GHuxClientContexts;	// 0x123F0724 data / 0x123F0728 count, 36-byte records (slice 02 name; link wave 1: GHuxleyEngineTable is the same array)
#define GHuxleyEngineTable (*(TArray<FHuxleyEngineRecord>*)&GHuxClientContexts)
extern UBOOL GInitShadersOnDemand;					// PORT3240: retail 0x123D9514 is the engine's GInitShadersOnDemand (ShaderManager.cpp, read by FShader::BeginInit): set for CITY- maps, or by -InitShadersOnDemand
// 0x12399DD0 = FName::GInitialized and 0x123C0E60 = FName::Names' data: the +0xC10 slot is Names(772) (the DevNet log name), whose flag
// word (+8) bit 0x1000 is FName::SafeSuppressed. Link wave 1: the two bare names (GHuxleyLogFilterActive / GHuxleyLogSettings) are gone.
extern INT GHuxleyNetVersion;						// 0x1235D7FC "VER="
extern INT GHuxleyMinNetVersion;					// 0x1235D804 "MINVER="
struct FHxEngineRecordPair20 { INT HashNext; FString Key; INT Value; };	// 20-byte pair of the record's TMap<FString,..>
extern void HuxleyEngine_RegisterLoadedPackage(UPackage* Package);	// 0x111A0EF0, HuxleyEngine_03.cpp (link wave 1: was HuxleyEngine_RecordPackage)
// 0x109D5160 = FAsyncLoadManager::ReleaseFinishedRequests on GLazyLoadAsyncManager (0x1235E028); both live in the private engine
// tree (Port3240_engine.cpp, Core). Link wave 1: was HuxleyAsyncIO_ReleaseFinishedRequests(&GHuxleyAsyncIOManager).
// 0x1119FA20: TArray<20-byte pair>::Empty on a TMap<FString,..>'s pair array (link wave 1: was HuxleyEngineRecordPairs_Empty)

// The 3240 inlined "is this log category enabled" test used before the verbose Logf calls (0x12399DD0 && mask & 0x1000).
static UBOOL HxeVerboseLogEnabled()
{
	return !FName::SafeSuppressed((EName)772);
}

/*-----------------------------------------------------------------------------
	UHuxleyEditorPlayer
-----------------------------------------------------------------------------*/

// 0x111A4360  FExec::Exec thunk target (`this` there is the FExec subobject, object+0x44). Same as the reference UEditorPlayer.
UBOOL UHuxleyEditorPlayer::Exec(const TCHAR* Cmd, FOutputDevice& Ar)
{
	if (ParseCommand(&Cmd, TEXT("CloseEditorViewport"))		// 0x1096A1D0
	||	ParseCommand(&Cmd, TEXT("Exit"))
	||	ParseCommand(&Cmd, TEXT("Quit")))
	{
		// vtable +72 of the FViewportClient subobject (ViewportClient+68), argument = ViewportClient->Viewport (exe +76).
		ViewportClient->CloseRequested(ViewportClient->Viewport);
		return TRUE;
	}
	return UHuxleyLocalPlayer::Exec(Cmd, Ar) != 0;		// PORT3240: retail 0x111A43BB falls through to UHuxleyLocalPlayer::Exec 0x111A2B50
}

/*-----------------------------------------------------------------------------
	FDummyViewport (vtables 0x11F7EF98 / 0x11F7EFC4 / 0x11F7EF74). All stubs return 0 / do nothing.
-----------------------------------------------------------------------------*/

FViewport* FDummyViewport::GetViewport()						{ return this; }		// 0x111A5070 (FViewportFrame slot 0: this ? this+4 : 0)
void FDummyViewport::Resize(UINT, UINT, UBOOL, INT, INT)		{}						// 0x111A5080
INT  FDummyViewport::FrameSlot2()								{ return 0; }			// 0x111A4FA0
INT  FDummyViewport::FrameSlot3()								{ return 0; }			// 0x111A4FB0
void FDummyViewport::FrameSlot4()								{}						// 0x111A4FE0
INT  FDummyViewport::FrameSlot5(INT)							{ return 0; }			// 0x111A4FF0
void FDummyViewport::FrameSlot6(INT, INT, INT, INT, INT)		{}						// 0x111A5010
void FDummyViewport::FrameSlot7()								{}						// 0x111A5020
const TCHAR* FDummyViewport::FrameSlot8()						{ return TEXT("DUMMY"); }	// 0x111A5030
void FDummyViewport::FrameSlot9(INT)							{}						// 0x111A5040
void* FDummyViewport::GetWindow()								{ return NULL; }		// 0x111A4F10
UBOOL FDummyViewport::CaptureMouseInput(UBOOL, UBOOL)			{ return FALSE; }		// 0x111A4F20
void FDummyViewport::LockMouseToWindow(UBOOL)					{}						// 0x111A4F30
UBOOL FDummyViewport::KeyState(FName) const						{ return FALSE; }		// 0x111A5050
UBOOL FDummyViewport::CaptureJoystickInput(UBOOL)				{ return FALSE; }		// 0x111A4F40
INT  FDummyViewport::GetMouseX()								{ return 0; }			// 0x111A4F50
INT  FDummyViewport::GetMouseY()								{ return 0; }			// 0x111A4F60
void FDummyViewport::GetMousePos(FIntPoint&)					{}						// 0x111A4F70
void FDummyViewport::SetMouse(INT, INT)							{}						// 0x111A4F80
UBOOL FDummyViewport::MouseHasMoved()							{ return FALSE; }		// 0x111A4F90
UBOOL FDummyViewport::IsFullscreen()							{ return FALSE; }		// 0x111A4FC0
void FDummyViewport::ProcessInput(FLOAT)						{}						// 0x111A4FD0
void FDummyViewport::InvalidateDisplay()						{}						// 0x111A5000
FViewportFrame* FDummyViewport::GetViewportFrame()				{ return NULL; }		// 0x111A5060 (returns 0, not `this`: reproduced)

/*-----------------------------------------------------------------------------
	UHuxleyWindowsClient
-----------------------------------------------------------------------------*/

// 0x111A5180  vtable +288
IMPLEMENT_CLASS(UHuxleyWindowsClient);	// registered by AutoInitializeRegistrantsHuxleyGame (intrinsic, no script class)

FViewportFrame* UHuxleyWindowsClient::CreateViewportFrame(FViewportClient* ViewportClient, const TCHAR* InName, UINT SizeX, UINT SizeY, UBOOL Fullscreen)
{
	if (!GHuxleyDummyViewport)
		return UWindowsClient::CreateViewportFrame(ViewportClient, InName, SizeX, SizeY, Fullscreen);	// 0x109356E0
	return new FDummyViewport(ViewportClient);		// 136 bytes; the FViewportFrame subobject is at +0
}

// 0x111A5260  vtable +292. Returns the FViewport subobject (FDummyViewport + 4).
FViewport* UHuxleyWindowsClient::CreateWindowChildViewport(FViewportClient* ViewportClient, void* ParentWindow, UINT SizeX, UINT SizeY, INT InPosX, INT InPosY)
{
	if (!GHuxleyDummyViewport)
		return UWindowsClient::CreateWindowChildViewport(ViewportClient, ParentWindow, SizeX, SizeY, InPosX, InPosY);	// 0x10935790
	return (FViewport*)new FDummyViewport(ViewportClient);
}

/*-----------------------------------------------------------------------------
	UHuxleyGameEngine
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111A60B0  vtable +400 (slot 100): address of the 20-byte native-only block at +0x538 (ExtraBlock, declared by HuxleyEngine_04.decls).
void* UHuxleyGameEngine::GetExtraBlock()	{ return ExtraBlock; }
// 0x111A60C0  vtable +404 (slot 101): the dword at +0x548 (ExtraBlock + 16).
INT UHuxleyGameEngine::GetExtraValue()		{ return *(INT*)(ExtraBlock + 16); }
static_assert(sizeof(UHuxleyGameEngine) == 1356 && offsetof(UHuxleyGameEngine, ExtraBlock) == 0x538, "retail UHuxleyGameEngine is 0x54C bytes (GetPrivateStaticClass 0x111A773D)");

// 0x111A45A0  vtable +412 (slot 103). UGameEngine::LoadMap wrapped with the Huxley master-server hookup:
//  - on a quest client (Pending travel with no local client, or a "Listen" URL) the pending level's server connection is
//    detached and kept (URL gets "RemoteMasterServer");
//  - "Master" / "RemoteMasterServer" URLs open a listen socket on the new world and wait for the game/quest peer;
//  - afterwards the saved server connection becomes the first client connection of the new world's driver.
UBOOL UHuxleyGameEngine::LoadMap(const FURL& URL, UPendingLevel* Pending, FString& Error)
{
	FURL NewURL(URL);		// 0x10AC4ED0 (the exe copy lives on the stack and is what UGameEngine::LoadMap receives)

	GLog->Logf(TEXT("GodbrushStep: ForceCollectGarbage"));
	GLazyLoadAsyncManager.ReleaseFinishedRequests();	// 0x109D5160
	UObject::CollectGarbage(GIsEditor ? (EObjectFlags)0x4080000 : RF_Native, TRUE);	// 0x109DB7C0(0, flags, 1); 0x4080000 = RF_Native|RF_Standalone

	// The exe also scans the engine bookkeeping table here (GIsServer && 0x123F04D0) and adds the found index into an
	// uninitialised stack slot that is never read: dead code, not reproduced.

	// Keep OldLastLevels only if its first level is the map being loaded.
	if (OldLastLevels.Num() > 0)
	{
		UBOOL bClear = TRUE;
		if (OldLastLevels(0))
		{
			// sub_109A5550 = GetOutermost
			if (appStricmp(*OldLastLevels(0)->GetOutermost()->GetName(), *URL.Map) == 0)
			{
				bClear = FALSE;
			}
		}
		if (bClear)
		{
			OldLastLevels.Empty();
		}
	}

	UPendingLevel* LocalPending = Pending;		// handed on to UGameEngine::LoadMap
	UNetConnection* ServerConn = NULL;
	UObject* PackageMap = NULL;
	if (Pending && (!Client || URL.HasOption(TEXT("Listen"))))	// 0x10ABD7D0
	{
		if (Pending != GPendingLevel)
		{
			appFailAssert("Pending == GPendingLevel", ".\\Src\\HuxleyEngine.cpp", 3610);
		}
		ServerConn = Pending->NetDriver->ServerConnection;
		PackageMap = Pending->GetDriver()->ServerConnection->PackageMap;	// vtable +280 = GetDriver, connection +0xC4
		HXE_VCall0(PackageMap, 0x128);		// unnamed PackageMap virtual (slot 74); called again after GPendingLevel is swapped below
		LocalPending = NULL;
		NewURL.AddOption(TEXT("RemoteMasterServer"));	// 0x10ABE070
	}

	// Move queued travel options into the URL and clear them.
	if (m_cURLData.Op.Num() > 0)
	{
		for (INT i = 0; i < m_cURLData.Op.Num(); i++)	// 0x109746C0 = TArray<FString>::AppendArray
		{
			new(NewURL.Op) FString(m_cURLData.Op(i));
		}
		m_cURLData.Op.Empty();							// 0x1090BFE0(0)
	}

	UHuxleySubsystem* Subsystem = Cast<UHuxleySubsystem>(OnlineSubsystem);	// 0x1119A200
	if (Subsystem)
	{
		Subsystem->eventClearGame();
	}

	if (GIsGame && !GIsEditor)
	{
		FString CityPrefix(TEXT("CITY-"));
		if (appStrnicmp(*NewURL.Map, *CityPrefix, CityPrefix.Len()) == 0)
		{
			GInitShadersOnDemand = 1;		// PORT3240: retail 0x111A4894
			bUseTextureStreaming = TRUE;		// the exe sets bit 3 of the dword at +0x198
		}
		else
		{
			GInitShadersOnDemand = 0;		// PORT3240: retail 0x111A48A7
			bUseTextureStreaming = FALSE;
		}
		if (ParseParam(appCmdLine(), TEXT("InitShadersOnDemand")))	// 0x109682A0 / 0x10969AA0
		{
			GInitShadersOnDemand = 1;		// PORT3240: retail 0x111A48CF
		}
	}

	UBOOL bResult = UGameEngine::LoadMap(NewURL, LocalPending, Error);	// 0x10AC8910

	// Deliver the travel blob (FURL::Data, +0x44 in the exe's 80-byte FURL) to the game as PostData(PC, data).
	if (bResult && m_cURLData.Data.Num() > 0)
	{
		ULocalPlayer* LP = GEngine->GamePlayers(0);
		if (!LP || !LP->Actor)	// UPlayer::Actor (exe +0x48)
		{
			appFailAssert("LP && LP->Actor", ".\\Src\\HuxleyEngine.cpp", 3758);
		}
#if RECOMP_ENGINE_3240
		GWorld->GetGameInfo()->eventPostData(LP->Actor, m_cURLData.Data);	// 0x10B78D50
#endif
		m_cURLData.Data.Empty();
	}

	if (URL.HasOption(TEXT("Master")) || URL.HasOption(TEXT("RemoteMasterServer")))
	{
		GLog->Logf(URL.HasOption(TEXT("Master")) ? TEXT("MasterServer: Waiting for game server...") : TEXT("RemoteMasterServer: Waiting for quest client..."));
		FString ListenError;
		if (!GWorld->Listen(URL, ListenError))	// 0x10ADDF00 (UWorld::Listen, FURL by value)
		{
			appErrorf(*LocalizeError(TEXT("ServerListen"), TEXT("Engine")), *ListenError);	// 0x10972D40; HuxleyEngine.cpp:3777
		}
	}

	// Pick the account/game link the rest of the engine talks to (NetMode 2 = listen server -> client link, 1 -> server link).
	g_lpActiveTcpLink = NULL;
	if (GWorld)
	{
		const BYTE NetMode = GWorld->GetWorldInfo()->NetMode;	// +0x330
		if (NetMode == NM_ListenServer)
			g_lpActiveTcpLink = g_lpClientTcpLink;
		else if (NetMode == NM_DedicatedServer)
			g_lpActiveTcpLink = g_lpServerTcpLink;
		if (g_lpActiveTcpLink)
		{
			g_lpActiveTcpLink->Slot27();		// FHuxleyTcpLink vtable +0x6C (empty in the base and in CClientTcpLink)
		}
	}

	// Adopt the server connection that was detached from the pending level as the master connection of the new world.
	if (ServerConn)
	{
		HXE_VCall0(GPendingLevel, 0x11C);		// old GPendingLevel, slot 71 (unnamed)
		if (!Pending)
		{
			appFailAssert("Pending", ".\\Src\\HuxleyEngine.cpp", 3809);
		}
		GPendingLevel = Pending;
		HXE_VCall0(PackageMap, 0x128);

		FString SpawnError;
		FURL MasterURL(NULL, *ServerConn->RequestURL, TRAVEL_Absolute);	// 0x10ABE700 (source text = connection +0xEC)
		MasterURL.AddOption(TEXT("MasterServer"));
		ServerConn->Actor = GWorld->SpawnPlayActor(ServerConn, ROLE_AutonomousProxy, MasterURL, SpawnError);	// 0x10B78F90, role 2
		ServerConn->Driver->AddToRoot();		// 0x1099C170 on the old driver (+0x6C), RF_RootSet
		GWorld->NetDriver->ClientConnections.AddItem(ServerConn);
		GWorld->NetDriver->ServerConnection = NULL;
		ServerConn->Driver = GWorld->NetDriver;
		ServerConn->State = USOCK_Open;
		HXE_AT(FName, ServerConn, 0x4F24) = GWorld->GetOutermost()->GetFName();	// 3240 UNetConnection tail member, 8 bytes
		GLog->Logf(TEXT("Connected to MasterServer"));
	}

	// OldLastLevels = LastLevels; LastLevels.Empty();
	OldLastLevels = LastLevels;			// 0x11172840
	LastLevels.Empty();

	if (GHuxleyEngineTableEnabled)
	{
		for (INT i = 0; i < GHuxleyEngineTable.Num(); i++)
		{
			if (GHuxleyEngineTable(i).Engine == (UEngine*)this)
			{
				FHuxleyEngineRecord& Rec = GHuxleyEngineTable(i);
				UObject* WorldOuter = GWorld->GetOuter();
				Rec.World = GWorld;
				((TArray<FHxEngineRecordPair20>*)&Rec.Map)->Empty(0);		// 0x1119FA20: the pair array of the record's TMap<FString,..> (FStrings destructed, no slack)
				void* OldHash = Rec.Map.Hash;
				Rec.Map.HashNum = 8;
				appFree(OldHash);
				Rec.Map.Hash = NULL;
				HuxleyEngine_RegisterLoadedPackage((UPackage*)WorldOuter);	// 0x111A0EF0 (looks the record up again through GEngine)
				break;
			}
		}
	}
	return bResult;
}

#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleyAsyncNetPendingLevel
-----------------------------------------------------------------------------*/

// 0x111A6B40
UHuxleyAsyncNetPendingLevel::UHuxleyAsyncNetPendingLevel(const FURL& InURL)
:	UNetPendingLevel(InURL)		// 0x10F047A0 (base) + FCallbackEventDevice vptr, then the vptrs of this class
{
	ObjRef0 = NULL;				// +0xCC
	ObjRef1 = NULL;
	Unknown53 = 0;
	bServerReady = 0;
	Unknown55 = 0;
	bReady = 0;
	bNeedHello = 0;
	LastAckTime = 0.f;
	Unknown61 = 0;
	// +0xE8 (LastCallbackTime) is not written by the exe's constructor (the object memory is zeroed by StaticConstructObject).
	appMemzero(&ProgressMap, sizeof(ProgressMap));
	ProgressMap.HashNum = 8;	// +0x10C
	UGameEngine* GameEngine = CastChecked<UGameEngine>(GEngine);
	UHuxleySubsystem* Subsystem = Cast<UHuxleySubsystem>(GameEngine->OnlineSubsystem);	// 0x1119A200
	HXE_TRANSITION_PROGRESS(GameEngine) = 0.f;		// UEngine +0x320
	// QUIRK: no null check, the exe reads m_nUID (+0x42C) straight from the cast result.
	LocalUID = Subsystem->m_nUID;
}

// 0x111A6560  vtable +48
void UHuxleyAsyncNetPendingLevel::Serialize(FArchive& Ar)
{
	UNetPendingLevel::Serialize(Ar);		// 0x10F03F60
	if (!Ar.IsLoading() && !Ar.IsSaving())	// reference collector pass
	{
		Ar << ObjRef0;
		Ar << ObjRef1;
	}
}

// 0x111A68C0  Retried until the server connection exists; sends the account-link HELLO text once.
void UHuxleyAsyncNetPendingLevel::SendHello()
{
	if (HxeVerboseLogEnabled())
	{
		GLog->Logf((EName)772, TEXT("SendHello check : bNeedHello:%d  bReady:%d  bServerReady:%d"), bNeedHello, bReady, bServerReady);
	}
	if (bReady && bServerReady && bNeedHello)
	{
		// connection +0xE0 non-zero means the HELLO has already gone out
		if (!NetDriver || !HXE_AT(INT, NetDriver->ServerConnection, 0xE0))
		{
			UNetConnection* Conn = NetDriver->ServerConnection;
			if (GIsClient && g_lpClientTcpLink && g_lpClientTcpLink->IsConnected())	// slot 31
			{
				FString Hello = g_lpClientTcpLink->BuildHello();		// slot 26: "HELLO P=%i VER=%i PID=%i KEY=%s"
				// QUIRK: the exe passes the finished text as the *format* string of Logf.
				Conn->Logf(*Hello);
			}
			else
			{
				Conn->Logf(TEXT("HELLO P=%i REVISION=0 MINVER=%i VER=%i"), 1, GHuxleyMinNetVersion, GHuxleyNetVersion);
			}
			Conn->FlushNet();			// vtable +308
			bNeedHello = 0;
		}
	}
}

// Looks `Key` up in ProgressMap (TMap<INT, FHuxleyPendingProgress>, 32-byte pairs {HashNext, Key, Value[24]}); 0x11199CB0.
static FHuxleyPendingProgress* HxeFindProgress(const FMap_Mirror& Map, INT Key)
{
	if (!Map.Hash || Map.PairNum <= 0)
		return NULL;
	INT Index = ((INT*)Map.Hash)[Key & (Map.HashNum - 1)];
	if (Index == -1)
		return NULL;
	for (;;)
	{
		INT* Pair = (INT*)((BYTE*)Map.Pairs + 32 * Index);
		if (Pair[1] == Key)
			return (FHuxleyPendingProgress*)(Pair + 2);
		Index = Pair[0];
		if (Index == -1)
			return NULL;
	}
}

// 0x111A6670  Tells the server how far this client's map load is, at most every 2 seconds unless forced.
// (the exe bumps a global QueryPerformanceCounter call counter, qword 0x123A6470, with every appSeconds())
void UHuxleyAsyncNetPendingLevel::SendAckProgress(UBOOL bForce)
{
	if (bForce || appSeconds() - (DOUBLE)LastAckTime > 2.0)
	{
		const FLOAT Progress = HXE_TRANSITION_PROGRESS(GEngine) * 100.0;		// UEngine +0x320
		NetDriver->ServerConnection->Logf(TEXT("ACK PRG=%d"), (INT)Progress);
		LastAckTime = (FLOAT)appSeconds();
		NetDriver->ServerConnection->FlushNet();						// vtable +308
		FHuxleyPendingProgress* Entry = HxeFindProgress(ProgressMap, LocalUID);
		if (Entry)
		{
			Entry->Progress = Progress;
		}
	}
}

// 0x111A6760  FCallbackEventDevice vtable (this = object+0xC8). Which Send overload is not known (two dword arguments, unused).
void UHuxleyAsyncNetPendingLevel::Send(ECallbackEventType InType, UObject* InObject)
{
	const DOUBLE Now = appSeconds();
	const FLOAT Delta = (FLOAT)(Now - LastCallbackTime);
	if (Delta > 0.1000000014901161)
	{
		LastCallbackTime = Now;
		if (NetDriver)
		{
			NetDriver->TickDispatch(Delta);		// vtable +0x134
			NetDriver->TickFlush();				// vtable +0x130
		}
		SendAckProgress(FALSE);
	}
}

/*-----------------------------------------------------------------------------
	FTickStat
-----------------------------------------------------------------------------*/

// 0x111A74A0  vtable slot 0. Lazily creates one cycle stat per object in licensee group 10002, id 60000 + entry count.
// Entries map layout: Pairs +4 (24-byte pairs {HashNext, Key, FString Name, FCycleStat* Stat}), HashCount at +0x14.
FCycleStat* FTickStat::GetStat(UObject* Obj)
{
	if (!Group)
	{
		Group = GStatManager.GetGroup(10002);	// 0x1095FD00 (TMap<DWORD, FStatGroup*>::FindRef on 0x1239A964)
	}
	FHuxleyTickStatEntry* Found = Entries.Find(Obj);	// 0x111A7110
	if (Found)
	{
		return Found->Stat;
	}
	FHuxleyTickStatEntry Blank;
	Blank.Stat = NULL;
	FHuxleyTickStatEntry& Entry = Entries.Set(Obj, Blank);		// 0x111A73D0 (adds, rehashes when it grows)
	Entry.Name = Obj->GetName();
	// QUIRK: the FStatFactory is a stack object that links itself into the global factory list (0x1239A938) and is never
	// unlinked, so the list is left pointing at dead stack.
	FStatFactory Factory(*Entry.Name, 60000 + Entries.Num(), 10002, (EStatType)0);	// 0x1095EE80; id = STAT_LicenseeFirstStat + count
	FCycleStat* Stat = Factory.CreateStat((FCycleStat*)NULL);	// 0x109019C0: new FCycleStat (368 bytes, this thread)
	Entry.Stat = Stat;
	Group->CanonicalCycleStats.Set(Stat->StatId, Stat);		// 0x10903DF0 on Group+8
	return Stat;
}

// 0x111A70A0  vtable slot 1.  (Stat is an FCycleStat: +312 cycles, +316 call count, +8 enabled flag, +196 DOUBLE)
void FTickStat::AddCycles(FCycleStat* Stat, INT Cycles)
{
	InterlockedIncrement((LONG*)((BYTE*)Stat + 316));
	InterlockedExchangeAdd((LONG*)((BYTE*)Stat + 312), Cycles);
	if (!bLocked)
	{
		*(INT*)((BYTE*)Stat + 8) = !Threshold || (DOUBLE)Threshold <= *(DOUBLE*)((BYTE*)Stat + 196) / 20.0;
	}
}

// exe GetPrivateStaticClass 0x111A43F0: sizeof(UHuxleyEditorPlayer) = 488
template<int Ours, int Exe> struct HxEditorPlayerSizeIs { static_assert(Ours == Exe, "UHuxleyEditorPlayer size differs from the exe"); };
template struct HxEditorPlayerSizeIs<sizeof(UHuxleyEditorPlayer), 488>;

// Retail class sizes (UClass::UClass InSize pushed by GetPrivateStaticClass; ctor addresses from Work/coverage/vtdiff_tools/retail_vt2.json)
static_assert( sizeof(UHuxleyWindowsClient) == 376, "UHuxleyWindowsClient: retail size 376 (ctor 0x111A5900)" );

// Layout checks against the retail exe (IDA HuxleyMMOGame_2010-06-21).
template<int Ours, int Exe> struct HxEngine04LayoutIs { static_assert(Ours == Exe, "layout differs from the exe"); };
template struct HxEngine04LayoutIs<sizeof(FDummyViewport), 136>;  // 0x111A5180: operator new(136), vptrs at +0, +4, +0x24
