// HuxleyGap_06.cpp - huxleygap slice 06 (functions idx 341-434 of huxleygap.tags.tsv, huxleygap.c lines 10007-11835,
// 0x1119A870 - 0x111AD750).
// Real code in this slice:
//   huxleyengine.cpp          FHuxleyAsyncNetPendingWorld::SendProgress (0x1119A870)
//   servertcplink.cpp         CServerTcpLink: Tick, ctor body, dtor, Connect, slot 33 (config/cmd-line connect), OnConnectionSuccess,
//                             OnConnectionFail and three backend packet handlers (opcode 3 BattleStart, 7 BattleLevel, 11 Occupation)
//   huxleyaisequence.cpp      two helpers of the drone AI Kismet nodes (clear / read the AHuxleyAI_Drone "GB_*" state bytes) and seven
//                             empty / constant virtual overrides of USequenceOp
// Everything else (nullsubs, IMPLEMENT_CLASS pieces, event wrappers, TArray::operator[], return-this stubs, deleting dtor) is only
// listed in HuxleyGap_06.NOTES.md. 0x111AA180 / 0x111AA240 / 0x111AA830 are already defined in HuxleyEngine_06.cpp.
// Definitions that need a declaration the generated headers do not have are inside RECOMP_PENDING_DECLS (HuxleyGap_06.decls).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "../HuxleyMisc/HuxleyMisc_01.types.h"
#include "../HuxleyEngine/HuxleyEngine_05.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// ---- routines / globals outside this slice (names are those the other slices chose) ----
extern void   MMOPermission_CheckTimeouts(CClientTcpLink* pTcpLink);		// 0x11196500 (ClientTcpLink slice 11 / MMOPermission)
extern FIpAddr HuxleyMakeIpAddr(const TCHAR* strIP, INT nPort);				// 0x1093FAF0 (ClientTcpLink_09): dotted IP or gethostbyname
// GIsRequestingExit (Core.h) is the dword at 0x123A2BF8 (see HuxleyMisc_01.cpp)

/*-----------------------------------------------------------------------------
	FHuxleyAsyncNetPendingWorld   (huxleyengine.cpp)
-----------------------------------------------------------------------------*/

// 0x1119A870  Sends "PROGRESS PID=%d PRG=%d" about one player's load progress to every client connection of the pending world's
// NetDriver except one. The second parameter is really the UNetConnection* to skip (0 = skip nobody); HuxleyEngine_05.types.h
// declares it as INT ExceptUID, which is kept so the existing callers still compile (see NOTES). The exe re-reads the NetDriver
// and the array every iteration (the Logf can close connections). Progress is truncated to an integer.
void FHuxleyAsyncNetPendingWorld::SendProgress(FHuxleyPendingProgress* Entry, INT ExceptUID)
{
	if (Entry)
	{
		UNetConnection* Except = (UNetConnection*)(PTRINT)ExceptUID;		// 64BIT: pointer passed as INT
		for (INT Index = 0; Index < NetDriver->ClientConnections.Num(); Index++)	// NetDriver +0x4C data / +0x50 num in the exe
		{
			UNetConnection* Connection = NetDriver->ClientConnections(Index);
			if (Connection != Except)
			{
				Connection->Logf(TEXT("PROGRESS PID=%d PRG=%d"), Entry->PID, (INT)Entry->Progress);		// FOutputDevice base at +0x68
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	servertcplink.cpp   CServerTcpLink members that CServerTcpLink (HuxleyMisc_01.types.h) does not name yet:
		+0x70 m_bBattleVerified  +0x74 FIpAddr m_ServerAddr  +0x7C INT m_nBattleIndex (-1 = not set)
		+0x80 FString m_strBattleIP  +0x8C INT m_nBattlePort   (sizeof 0x90; the types.h hides +0x74..+0x8F in GAP_74)
-----------------------------------------------------------------------------*/

#define SRV_INT(This, Off)			(*(INT*)((BYTE*)(This) + (Off)))
#define SRV_BATTLEVERIFIED(This)	SRV_INT(This, 0x70)
#define SRV_SERVERADDR(This)		(*(FIpAddr*)((BYTE*)(This) + 0x74))
#define SRV_BATTLEINDEX(This)		SRV_INT(This, 0x7C)
#define SRV_BATTLEIP(This)			(*(FString*)((BYTE*)(This) + 0x80))
#define SRV_BATTLEPORT(This)		SRV_INT(This, 0x8C)

// 0x111AAE60  vtable slot 12 (+48)  Tick: the listen-server permission sweep (the same one CClientTcpLink::Tick runs, the exe
// reuses the CClientTcpLink routine on this object), then the socket pump.
INT CServerTcpLink::Tick(INT nWaitTime)
{
	MMOPermission_CheckTimeouts((CClientTcpLink*)this);			// 0x11196500
	return FHuxleyTcpLink::Tick(nWaitTime);						// 0x1093F320, direct call
}

// 0x111AB9B0  destructor body (the deleting destructor 0x111ABEC0 calls it, then frees when bit 0 of the flag is set): resets the
// vtable, destroys m_strBattleIP, then runs the CHuxleyGameTcpLink destructor body 0x111C05E0 (the implicit base destructor).
CServerTcpLink::~CServerTcpLink()
{
	SRV_BATTLEIP(this).~FString();
}

// 0x111ABD60  constructor, after the CHuxleyGameTcpLink base constructor and the vtable store. Split out of the constructor
// because the class cannot carry a constructor declaration yet (see HuxleyNativeServerTcpLink below). Reproduces the order of
// the exe: zero the members, address 0.0.0.0:0, BattleIndex -1, empty BattleIP, BattlePort 0, then the three command-line options.
static void ServerTcpLink_InitMembers(CServerTcpLink* This)
{
	SRV_BATTLEVERIFIED(This) = 0;
	SRV_SERVERADDR(This) = HuxleyMakeIpAddr(TEXT("0.0.0.0"), 0);		// 0x1093FAF0
	SRV_BATTLEINDEX(This) = -1;
	// The exe constructs the member in place (the memory is fresh from appMalloc, so it holds stale bytes): an empty FString is
	// all zero. Assigning without constructing first realloc'd/freed whatever stale pointer was there (it freed a live
	// HuxleyTeamPlayerStart on the battle server -> GC crash at the first server travel).
	appMemzero(&SRV_BATTLEIP(This), sizeof(FString));
	SRV_BATTLEIP(This) = FString(TEXT(""));								// from the empty ANSI literal at 0x11F80400
	SRV_BATTLEPORT(This) = 0;
	Parse(appCmdLine(), TEXT("BattleIndex="), SRV_BATTLEINDEX(This));	// 0x10969FB0
	Parse(appCmdLine(), TEXT("BattleIP="), SRV_BATTLEIP(This));			// 0x1096DA50
	Parse(appCmdLine(), TEXT("BattlePort="), SRV_BATTLEPORT(This));
	GLog->Logf(TEXT("[MMO] BattleIndex:%d, BattleIP:%s, BattlePort:%d"), SRV_BATTLEINDEX(This), *SRV_BATTLEIP(This), SRV_BATTLEPORT(This));
}

// `new CServerTcpLink` as the exe's caller (0x111A7ED0, UHuxleyServerCommandlet::CreateCustomEngine) expands it: appMalloc(0x90, 8), and
// when that returned memory, the constructor 0x111ABD60. The caller then calls vtable slot 33 (+132). Name is the one
// HuxleyEngine_05.cpp already uses.
FHuxleyTcpLink* HuxNewServerTcpLink()
{
	void* Memory = appMalloc(sizeof(CServerTcpLink), 8);
	if (!Memory)
	{
		return NULL;
	}
	CServerTcpLink* Link = new(Memory) CServerTcpLink;
	ServerTcpLink_InitMembers(Link);
	return Link;
}

// 0x111ABA10  no xref and not in any vtable (dead code): resets the verified flag and stores the address of szIP:nPort at +0x74.
// Same shape as CClientTcpLink::SetServerAddress (slot 34) which this link does not have.
static void ServerTcpLink_SetServerAddress(CServerTcpLink* This, const TCHAR* szIP, INT nPort)
{
	SRV_BATTLEVERIFIED(This) = 0;
	SRV_SERVERADDR(This) = HuxleyMakeIpAddr(szIP, nPort);
}

// 0x111ABA50  vtable slot 33 (+132), called right after construction by CreateCustomEngine. Reads the backend address from
// DefaultEngine [BattleServer] GameIP / GamePort (a command-line "GameIP=" / "GamePort=" overrides them) and connects.
INT CServerTcpLink::Slot33()
{
	FString GameIP = GConfig->GetStr(TEXT("BattleServer"), TEXT("GameIP"), GEngineIni);			// FConfigCacheIni slot 7
	FString GamePortText = GConfig->GetStr(TEXT("BattleServer"), TEXT("GamePort"), GEngineIni);
	INT GamePort = _wtoi(*GamePortText);
	Parse(appCmdLine(), TEXT("GameIP="), GameIP);						// 0x1096DA50
	Parse(appCmdLine(), TEXT("GamePort="), GamePort);					// 0x10969FB0
	Connect(*GameIP, GamePort);											// vtable +128 (slot 32)
	return 0;															// the exe returns nothing here (void, eax is garbage); CreateCustomEngine ignores it
}

// 0x111ABB50  vtable slot 32 (+128)  Connect: remembers the address and, only when a BattleIndex was given (>= 0), opens the socket.
void CServerTcpLink::Connect(const TCHAR* szIP, INT nPort)
{
	SRV_BATTLEVERIFIED(this) = 0;
	SRV_SERVERADDR(this) = HuxleyMakeIpAddr(szIP, nPort);			// 0x1093FAF0
	if (SRV_BATTLEINDEX(this) >= 0)
	{
		FHuxleyTcpLink::ConnectSocket((DWORD)SRV_SERVERADDR(this).Addr, SRV_SERVERADDR(this).Port);		// 0x109405E0, direct call
	}
}

// 0x111ABBA0  vtable slot 21 (+84)  OnConnectionSuccess: the verify request, op 6 "bbsw" = protocol version 19, BattleIndex (low
// byte), BattleIP, BattlePort (low word). Then logs the backend address.
void CServerTcpLink::OnConnectionSuccess()
{
	Send(6, "bbsw", 19, SRV_BATTLEINDEX(this), TCHAR_TO_ANSI(*SRV_BATTLEIP(this)), SRV_BATTLEPORT(this));		// vtable +16
	GLog->Logf(TEXT("[MMO] Server Connected: %s"), *SRV_SERVERADDR(this).ToString(TRUE));			// 0x1094B3D0 = FIpAddr::ToString(TRUE) "a.b.c.d:port"
}

// 0x111ABCD0  vtable slot 22 (+88)  OnConnectionFail: a battle server without its backend has nothing to do, so it asks to exit.
void CServerTcpLink::OnConnectionFail()
{
	GIsRequestingExit = 1;
	GLog->Logf(TEXT("[MMO] Server connect failed: %s"), *SRV_SERVERADDR(this).ToString(TRUE));
}

/*-----------------------------------------------------------------------------
	servertcplink.cpp   packet handlers (table g_pServerPacketTypeFunctions, 0x123F0F4C, filled by 0x111AC320)
-----------------------------------------------------------------------------*/

// 0x111AB930  [server opcode 11]  name ours: ServerProcOccupation. "b" = species that holds the battleground (ESpeciesType); passed on
// to the game's SetOccupationSpecies event (0x111AB020, generated wrapper).
void ServerProcOccupation(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE bySpecies;
	HuxleyUnpack(byData, "b", &bySpecies);
	AWorldInfo* WorldInfo = GWorld->GetWorldInfo();			// 0x10AD0BF0 (GWorld itself is not tested)
	if (WorldInfo && WorldInfo->Game)
	{
		((AHuxleyGame*)WorldInfo->Game)->eventSetOccupationSpecies(bySpecies);		// WorldInfo +0x358
		GLog->Logf(TEXT("[BATTLE] Occupation species. (Index:%d, Species:%d)"), SRV_BATTLEINDEX(pServerTcpLink), bySpecies);
	}
	else
	{
		GWarn->Logf(TEXT("[CServerTcpLink::ProcOccupation()] pWorldInfo or pWorldInfo->Game NULL!"));	// output device global 0x1239AB70
	}
}

// 0x111ABF00  [server opcode 7]  name ours: ServerProcBattleLevel. "s" = a level URL; travels the running server there
// (WorldInfo::ServerTravel event 0x10AC4810) and logs it. The DevServer never sends opcode 7.
void ServerProcBattleLevel(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd)
{
	const ANSICHAR* szLevel = NULL;
	HuxleyUnpack(byData, "s", &szLevel);
	GWorld->GetWorldInfo()->eventServerTravel(FString(ANSI_TO_TCHAR(szLevel)));		// 0x10AD0BF0 + 0x10AC4810 (event ServerTravel, no null test)
	GLog->Logf(TEXT("[MMO] Battle level changed. (Level:%s)"), ANSI_TO_TCHAR(szLevel));
}

// 0x111AC010  [server opcode 3]  name ours: ServerProcBattleStart. "bbsbwbb" = protocol version, map index, level URL, max players,
// goal score, time limit, warm-up. With the right version (19) it builds the travel URL
//   <level>?TDM=1?MapIdx=..?MaxPlayers=..?GoalScore=..?TimeLimit=..?WarmingUp=..
// and server-travels there; the command line is first overwritten with "PORT=<BattlePort>" so the new level listens on it.
// Otherwise the link is closed.
void ServerProcBattleStart(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byVersion, byMapIndex, byMaxPlayers, byTimeLimit, byWarmingUp;
	WORD wGoalScore;
	const ANSICHAR* szLevel = NULL;
	HuxleyUnpack(byData, "bbsbwbb", &byVersion, &byMapIndex, &szLevel, &byMaxPlayers, &wGoalScore, &byTimeLimit, &byWarmingUp);
	if (byVersion == 19)
	{
		SRV_BATTLEVERIFIED(pServerTcpLink) = 1;
		// 0x1097F180 = appSprintf into the 1024-character command-line buffer ("Str", what appCmdLine() returns)
		appSprintf((TCHAR*)appCmdLine(), TEXT("PORT=%d"), SRV_BATTLEPORT(pServerTcpLink));
		FURL URL(NULL, ANSI_TO_TCHAR(szLevel), TRAVEL_Absolute);						// 0x10ABE700
		URL.AddOption(TEXT("TDM=1"));													// 0x10ABE070
		URL.AddOption(*FString::Printf(TEXT("MapIdx=%d"), (INT)byMapIndex));			// BYTE thunk 0x10A03760
		URL.AddOption(*FString::Printf(TEXT("MaxPlayers=%d"), (INT)byMaxPlayers));
		URL.AddOption(*FString::Printf(TEXT("GoalScore=%d"), (INT)wGoalScore));			// WORD thunk 0x1111D5D0
		URL.AddOption(*FString::Printf(TEXT("TimeLimit=%d"), (INT)byTimeLimit));
		URL.AddOption(*FString::Printf(TEXT("WarmingUp=%d"), (INT)byWarmingUp));
		GWorld->GetWorldInfo()->eventServerTravel(URL.String(0));						// 0x10ABE280 + 0x10AD0BF0 + 0x10AC4810
	}
	else
	{
		pServerTcpLink->Close(1);														// vtable +64
		GLog->Logf(TEXT("[MMO] Battle protocol version is different! (Server:%d, Dedicate:%d)"), (INT)byVersion, 19);
	}
}

/*-----------------------------------------------------------------------------
	huxleyaisequence.cpp   AHuxleyAI_Drone state helpers used by the AI Kismet nodes (callers 0x111AE440 - 0x111AFB11)
-----------------------------------------------------------------------------*/

// 0x111AC3A0  cdecl, returns its argument. Clears the 19 "GB_*" goal-state bytes at +0x59D..+0x5B2 except Healing, DamageReaction
// and TeamOrders (+0x5AC..+0x5AE) and SpecialMove (+0x59C), BotSquadState (+0x5B3). Name ours.
AHuxleyAI_Drone* HuxDrone_ClearGoalStates(AHuxleyAI_Drone* Drone)
{
	if (Drone)
	{
		Drone->GB_BotAction = 0;
		Drone->GB_Defending = 0;
		Drone->GB_Fallback = 0;
		Drone->GB_Charging = 0;
		Drone->GB_VehicleCharging = 0;
		Drone->GB_Roaming = 0;
		Drone->GB_Hunting = 0;
		Drone->GB_TacticalMove = 0;
		Drone->GB_RangedAttack = 0;
		Drone->GB_WaitingForLanding = 0;
		Drone->GB_Retreating = 0;
		Drone->GB_StakeOut = 0;
		Drone->GB_Startled = 0;
		Drone->GB_Taunt = 0;
		Drone->GB_FollowPlayer = 0;
		Drone->GB_TO_Move = 0;
		Drone->GB_TO_Attack = 0;
		Drone->GB_TO_SeeEnemy = 0;
		Drone->GB_TO_Freelance = 0;
	}
	return Drone;
}

// 0x111AC420  cdecl. Returns the first non-zero goal-state byte in the exe's order; 0 for a null drone. QUIRK reproduced: a non-zero
// GB_Fallback ends the search with 0 (the exe tests it with "jnz return 0" instead of returning its value). Name ours.
INT HuxDrone_GetGoalState(AHuxleyAI_Drone* Drone)
{
	if (!Drone)
	{
		return 0;
	}
	if (Drone->GB_BotAction)			{ return Drone->GB_BotAction; }
	if (Drone->GB_Defending)			{ return Drone->GB_Defending; }
	if (Drone->GB_Fallback)				{ return 0; }
	if (Drone->GB_Charging)				{ return Drone->GB_Charging; }
	if (Drone->GB_VehicleCharging)		{ return Drone->GB_VehicleCharging; }
	if (Drone->GB_Roaming)				{ return Drone->GB_Roaming; }
	if (Drone->GB_Hunting)				{ return Drone->GB_Hunting; }
	if (Drone->GB_RangedAttack)			{ return Drone->GB_RangedAttack; }
	if (Drone->GB_TacticalMove)			{ return Drone->GB_TacticalMove; }
	if (Drone->GB_WaitingForLanding)	{ return Drone->GB_WaitingForLanding; }
	if (Drone->GB_Retreating)			{ return Drone->GB_Retreating; }
	if (Drone->GB_StakeOut)				{ return Drone->GB_StakeOut; }
	if (Drone->GB_Startled)				{ return Drone->GB_Startled; }
	if (Drone->GB_Taunt)				{ return Drone->GB_Taunt; }
	if (Drone->GB_FollowPlayer)			{ return Drone->GB_FollowPlayer; }
	if (Drone->GB_TO_Move)				{ return Drone->GB_TO_Move; }
	if (Drone->GB_TO_Attack)			{ return Drone->GB_TO_Attack; }
	if (Drone->GB_TO_SeeEnemy)			{ return Drone->GB_TO_SeeEnemy; }
	if (Drone->GB_TO_Freelance)			{ return Drone->GB_TO_Freelance; }
	return 0;
}

/*-----------------------------------------------------------------------------
	huxleyaisequence.cpp   USequenceOp overrides with an empty or constant body (inline in the class bodies)
-----------------------------------------------------------------------------*/
#if RECOMP_PENDING_DECLS
// slot 88 (+352) DeActivated, empty
void UHuxleySeqAct_AIDistanceCheck::DeActivated()					{ }		// 0x111AC510
void UHuxleySeqAIAct_Rotation::DeActivated()						{ }		// 0x111AC540
void UHuxleySeqAIAct_Group::DeActivated()							{ }		// 0x111AC550
void UHuxleySeqAI_FinishGroup::DeActivated()						{ }		// 0x111AC560
// slot 87 (+348) Activated, empty
void UHuxleySeqAct_LatentCancelAbleMoveToActor::Activated()			{ }		// 0x111AC5C0
void UHuxleySeqAIThk_ExecuteWhatToDoNext::Activated()				{ }		// 0x111AC5D0
// slot 86 (+344) UpdateOp: stdcall(FLOAT), returns FALSE (the node never keeps itself active)
UBOOL UHuxleySeqAIAct_TeamAISeeEnemy::UpdateOp(FLOAT DeltaTime)		{ return 0; }	// 0x111AC5F0
#endif
