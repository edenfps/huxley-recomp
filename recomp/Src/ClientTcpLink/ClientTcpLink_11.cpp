// ClientTcpLink_11.cpp - clienttcplink.cpp reconstruction, slice 11 (idx 717-743, 0x11124E70 - 0x11128120,
// clienttcplink.c lines 18745-20521).
// 27 functions: 21 server->client packet handlers (account/login, world travel, chat, battle, messages, squad application,
// LFS, trade, P2P hole punching, room list), 4 real CClientTcpLink/free functions (the start-up "can I reach the MMO
// server" test, Connect, Tick, the gateway HELLO builder) and 2 generated ones (a TArray<28-byte struct>::Empty and the
// CClientTcpLink constructor), listed in ClientTcpLink_11.NOTES.md only.
//
// HuxleyUnpack letters used here: b BYTE, w WORD, d INT, s pointer to the NUL-terminated ANSI string inside the packet,
// m (void** ppOut, INT nBytes) = pointer into the packet and skip nBytes, M (void* pDest, INT nBytes) = memcpy.
// The exe has no names for the handlers that are not in the IDB (0x11127CE0, 0x11127E50, 0x11128120); they are named
// after the log strings and the script event they fire, like the other slices.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"

// ---- globals / helpers outside this slice (names are ours) ----
extern INT          g_nPatchVersion;                // 0x1239A7A4  client patch version (slice 02)
extern INT          g_bCheckPatchVersion;           // 0x1239A7A8  guess: nonzero = compare the server's version with g_nPatchVersion (slice 02)
extern INT          g_bIsTrial;                     // 0x123991AC
extern INT          g_bForceConnect;                // 0x123991?? (the exe tests "== 1"); command-line switch that overrides the MMO address; width guessed
extern FString      g_strForceConnectIP;            // 0x123994E0  address given with the force-connect switch
extern INT          g_nForceConnectPort;            // 0x123991A4  port given with the force-connect switch (an INT; see NOTES: the exe logs it with %s)
extern INT          g_nNationCode;                  // 0x1235CF18  compared with 512 for the US service (0xF00 in the file image)
extern INT          g_nSimulJoinKey[4];             // 0x123EEA48..54  16-byte join key stored by ConnectToServer (slice 09)
extern FString      HuxleyIpToString(DWORD nIP, INT nPort);                   // 0x1093FF40  (slice 09)
extern UBOOL        IsGameNationType(FString Type);                           // 0x1111D7F0  (slice 07)
extern INT          ClientTcpLink_ConnectTest(const TCHAR* szIP, INT nPort);  // 0x111169A0  (slice 05)
extern void         HuxleyOnOwnerStartPrepare();                              // 0x111C1620  (slice 04)
// 0x1097B680 is the engine's appRequestExit (logs "appRequestExit(%i)", PostQuitMessage / ExitProcess, sets GIsRequestingExit)

// Engine-side calls (huxleyengine.cpp): thiscall on GEngine. Declared as free functions until that slice names them.
extern void HuxleyEngine_ConnectToBattleServer(UEngine* Engine, DWORD ServerIP, INT nPort, const INT* Key16);   // 0x1119CE60

// FHuxleyP2PSharedState = the "P2PSocketManager" (log strings): thiscall members from FP2PSocket.cpp / P2PSocketManager
// (other slices own them; they are only called here). The socket (state +0x5C) is the FP2PSocket.
extern void  HuxleyP2PState_CloseSocket(FHuxleyP2PSharedState* State);          // 0x111D2C40  shutdown+closesocket, logs "CloseSocket( ShutdownErrCode..."
extern void  HuxleyP2PState_InitSocket(FHuxleyP2PSharedState* State);           // 0x111D8AB0  P2PSocketManager::initSocket (reads [URL] Port)
extern void  HuxleyP2PState_Poll(FHuxleyP2PSharedState* State);                 // 0x111D8170  P2PSocketManager::Poll
extern void  HuxleyP2PSocket_Reset(FSocket* Socket);                            // 0x111D5860  (name is a guess) resets the FP2PSocket's peer state
extern void  HuxleyP2PSocket_ResumeRecvThread(FSocket* Socket, INT bResume);    // 0x111D1F70  FP2PSocket::ResumeRecvThread (log string)
extern void  HuxleyP2PSocket_ClearHoleList(FSocket* Socket);                    // 0x111D45B0  (name is a guess) empties the list at +0x114
extern void  HuxleyP2PSocket_AddTestHolePack(void* pHolePunch, sockaddr_in Peer, sockaddr_in Second, INT nStartMs, INT nStepMs);   // 0x111D5FA0 on socket+0x18, "AddTestHolePack (Key:%d)"
extern void  HuxleyP2PSocket_LockPingList(void* pPingList);                     // 0x111D0B70  EnterCriticalSection(+0x28)
extern void  HuxleyP2PSocket_UnlockPingList(void* pPingList);                   // 0x111D0B90
extern void  HuxleyP2PSocket_SetOwnerPingTime(void* pPingList, INT nKey, INT nPingGrade);   // 0x111D6AE0  inserts/updates ("INSERT/UPDATE OwnerPingTime Key(%d) PingGrade(%d)")
extern void  HuxleyP2P_DestroyRoom(INT nRoomID);                                // 0x111D62B0  stdcall -> 0x111D6130 (name is a guess)
extern void  MMOPermission_CheckTimeouts(CClientTcpLink* pTcpLink);             // 0x11196500  MMOPermission.cpp: verify-timeout sweep, runs on the listen server only

// The unnamed UGameEngine/UHuxleyGameEngine virtual in slot 104 (+0x1A0), exe 0x10ABF680: drops the pending travel data
// held by the engine. It takes no arguments; both OnLoadMap and ConnectToBattleServer call it first.
static FORCEINLINE void HuxleyEngine_CallSlot104(UEngine* pEngine)
{
	// The retail body (0x10ABF680: PendingLevel->NetDriver->ServerConnection teardown, then PendingLevel = NULL) is
	// UGameEngine::CancelPending, which is slot 101 in our engine (our slot 104 is UHuxleyGameEngine::ApplySystemSettings!): named call.
	((UGameEngine*)pEngine)->CancelPending();
}

// ---- layout facts used by raw offset (32-bit; 64BIT: all of them move) ----
#define HUXLEY_SOCKET_HOLEPUNCH_OFFSET	0x18	// FP2PSocket + 0x18: hole-punch test-pack owner (this of AddTestHolePack)
#define HUXLEY_SOCKET_PINGLIST_OFFSET	0x50	// FP2PSocket + 80: owner-ping list (critical section at +0x28 of that sub-object)
#define HUXLEY_SOCKET_PEERADDR_OFFSET	0x134	// FP2PSocket + 308: sockaddr_in of the peer ProcHoleStart installs
#define HUXLEY_P2PSTATE_NATCHECK_OFFSET	0x0C	// FHuxleyP2PSharedState + 12: nonzero once the NAT type check succeeded

static FORCEINLINE UHuxleySubsystem* GetHuxleySubsystem()
{
	return (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
}

// The guard at the top of the squad / LFS handlers: the client must be in the city (MMO_STATE_CITY == 2) and GWorld must
// have a WorldInfo. Failing either logs and drops the packet. szProc is an ANSI name passed to a wide "%s" in the exe
// (retail prints garbage for it; kept).
static UBOOL HuxleyEnterCityHandler(UHuxleySubsystem* pSubsystem, const ANSICHAR* szProc)
{
	BYTE emMMOState = pSubsystem->m_emMMOState;
	if( emMMOState != MMO_STATE_CITY )
	{
		GLog->Logf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"), (INT)emMMOState, (INT)MMO_STATE_CITY, szProc);
		return FALSE;
	}
	if( !GWorld || !GWorld->GetWorldInfo() )
	{
		GLog->Logf(TEXT("INVALID_WORLD_INFO, %s"), szProc);
		return FALSE;
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	Start-up connection test, CClientTcpLink::Connect, Tick, HELLO line
-----------------------------------------------------------------------------*/

// 0x11124F70  free function, called once from UHuxleyGameEngine (slot 99, 0x1119A8D0). Reads the MMO address from
// HuxleySubsystem's config, opens a throw-away CClientTcpLink and tests the address with ConnectTest. On failure it asks
// the player (Yes/No) whether to retry; No requests exit and returns 0.
UBOOL HuxleyTestMMOConnection()
{
	FString strIP( *GConfig->GetStr(TEXT("HuxleyGame.HuxleySubsystem"), TEXT("m_strMMOIP"), GGameIni) );
	INT nPort = _wtoi( *GConfig->GetStr(TEXT("HuxleyGame.HuxleySubsystem"), TEXT("m_nMMOPort"), GGameIni) );

	if( IsGameNationType(FString(ANSI_TO_TCHAR("USA"))) && g_nNationCode == 512 )
	{
		// the US service has its own address
		strIP = *GConfig->GetStr(TEXT("HuxleyGame.HuxleySubsystem"), TEXT("m_strServiceIP"), GGameIni);
		nPort = _wtoi( *GConfig->GetStr(TEXT("HuxleyGame.HuxleySubsystem"), TEXT("m_nServicePort"), GGameIni) );
	}
	if( g_bForceConnect == 1 )
	{
		strIP = g_strForceConnectIP;
		nPort = g_nForceConnectPort;
	}

	// The exe allocates 0x84 bytes (sizeof the real object; the header comment says 136) and runs the constructor.
	CClientTcpLink* pLink = new(appMalloc(0x84, 8)) CClientTcpLink();
	for(;;)
	{
		if( ClientTcpLink_ConnectTest(*strIP, nPort) )
			break;
		FString strFail = LocalizeError(TEXT("ConnectTestFail"), TEXT("Launch"));
		if( appMsgf(AMT_YesNo, *strFail) == ART_No )
		{
			// vtable slot 3 (+0x0C) = deleting destructor, called with flag 1
			typedef void (__thiscall *FDeletingDtor)(CClientTcpLink*, INT);
			(*(FDeletingDtor*)(*(BYTE**)pLink + 0x0C))(pLink, 1);
			appRequestExit(0);
			return FALSE;
		}
	}
	typedef void (__thiscall *FDeletingDtor)(CClientTcpLink*, INT);
	(*(FDeletingDtor*)(*(BYTE**)pLink + 0x0C))(pLink, 1);
	return TRUE;
}

#if RECOMP_PENDING_DECLS
// 0x11125280  vtable slot 32 (+0x80)  was Slot32(). Connect to the MMO server: resolve (SetServerAddress, slot 34),
// start the TCP connect (FHuxleyTcpLink::ConnectSocket, called non-virtually) and put the localised "connecting" line into the chat.
void CClientTcpLink::Connect(const TCHAR* szIP, INT nPort)
{
	FString strIP(szIP);
	if( g_bForceConnect == 1 )
	{
		// 0x111252E0: the exe prints the port, an INT, with %s (it faults reading address = port whenever -connect= is used);
		// kept as the exe has it. -connect is a developer switch; no test uses it.
		GLog->Logf(TEXT("[MMO] bForceConnect: %s:%s"), *g_strForceConnectIP, g_nForceConnectPort);
		strIP = g_strForceConnectIP;
		nPort = g_nForceConnectPort;
	}
	SetServerAddress(*strIP, nPort);										// slot 34 (+0x88)
	FHuxleyTcpLink::ConnectSocket((DWORD)m_IpAddr.Addr, m_IpAddr.Port);			// 0x109405E0, direct call
	GLog->Logf(TEXT("[MMO] Connecting... (%s:%d)"), *strIP, nPort);

	FString strFormat = Localize(TEXT("FrontUI"), TEXT("ConnectServer_Dev"), TEXT("HuxleyMMOGame"), NULL, 0);
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:591
	pSubsystem->eventAddMessage(MESSAGE_COLOR_SYSTEM, FString::Printf(*strFormat, *strIP, nPort));
}

// 0x111254A0  vtable slot 12 (+0x30)  was Slot12(). The per-pump tick (ClientTcpLink_PumpThreadProc calls it): polls the
// P2P socket manager, on the listen server runs the MMOPermission timeout sweep, then the base tick. Returns the base result.
INT CClientTcpLink::Tick(INT nTimeoutMs)
{
	HuxleyP2PState_Poll(GetHuxleyP2PSharedState());
	if( GWorld && GWorld->GetWorldInfo()->NetMode == NM_ListenServer )		// NetMode at +0x330 == 2
		MMOPermission_CheckTimeouts(this);
	return FHuxleyTcpLink::Tick(nTimeoutMs);								// 0x1093F320, direct call
}

// 0x11127BC0  vtable slot 26 (+0x68)  was Slot26(). Builds the first line of the quest/gateway text handshake:
// "HELLO P=1 VER=3 PID=<player id> KEY=<32 hex digits of the join key>" (see the gateway notes in the project memory).
FString CClientTcpLink::BuildHello()
{
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:4359
	FString strKey = ((FGuid*)g_nSimulJoinKey)->String();		// 0x1094C5D0, FGuid::String() on the join key global
	INT nPID = pSubsystem->eventGetPlayerPID();
	return FString::Printf(TEXT("HELLO P=%i VER=%i PID=%i KEY=%s"), 1, 3, nPID, *strKey);
}
#endif

/*-----------------------------------------------------------------------------
	Account / login / world travel   (server->client opcodes 0, 3, 7, 9, 19)
-----------------------------------------------------------------------------*/

// 0x111254E0 [server->client opcode 0]  "dddbbd"  (server AgentVersion: agrees)
// Same shape as OnGameVersion (opcode 1) but the client version handed to script is 18, and it also closes the P2P socket.
void OnAgentVersion(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT  nServerVersion, nFullVersion, nTrialVersion, nUnused2;
	BYTE byUnused1, byCodeNum;
	HuxleyUnpack(byData, "dddbbd", &nServerVersion, &nFullVersion, &nTrialVersion, &byUnused1, &byCodeNum, &nUnused2);

	UBOOL bVersionOk = FALSE;
	if( !g_bCheckPatchVersion )
		bVersionOk = TRUE;
	else if( g_bIsTrial )
		bVersionOk = (g_nPatchVersion == nTrialVersion);
	else
		bVersionOk = (g_nPatchVersion == nFullVersion);

	if( bVersionOk )
	{
		pClientTcpLink->m_nSendCodeNum = byCodeNum;
		pClientTcpLink->m_nRecvCodeNum = byCodeNum;
		*(INT*)pClientTcpLink->GAP_78 = 1;
		HuxleyP2PState_CloseSocket(GetHuxleyP2PSharedState());
		UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:937
		pSubsystem->eventOnAgentVersion(nServerVersion, 18);		// nClient = 18
		return;
	}

	// slot 16 (+0x40) Close(0), not the OnClose callback
#if RECOMP_PENDING_DECLS
	pClientTcpLink->Close(0);
#else
	pClientTcpLink->Close();
#endif
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:923
	pSubsystem->eventOnNotLatestVersion();
	GLog->Logf(TEXT("IsTrial:%d, PatchVersion:%d, Full:%d, Trial:%d"), g_bIsTrial, g_nPatchVersion, nFullVersion, nTrialVersion);
}

// 0x111256E0 [server->client opcode 3]  "b" = ENUM_CLOSE reason  (not in the server: it never sends opcode 3)
void OnClose(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byType;
	HuxleyUnpack(byData, "b", &byType);
	HuxleyP2PState_CloseSocket(GetHuxleyP2PSharedState());
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:1004
	pSubsystem->eventOnClose(byType);
}

// 0x111257A0 [server->client opcode 7]  "b", then only when the answer is 0 "db" = UID, Teenager  (server Login: agrees)
// A successful login also (re)initialises the P2P socket manager (reads [URL] Port from the ini).
void OnLogin(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT  nUID = 0;
	BYTE bTeenager = 0;
	BYTE byAnswer;
	BYTE* byRest = HuxleyUnpack(byData, "b", &byAnswer);
	if( byAnswer == 0 )
	{
		HuxleyUnpack(byRest, "db", &nUID, &bTeenager);
		HuxleyP2PState_InitSocket(GetHuxleyP2PSharedState());
	}
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:1067
	pSubsystem->eventOnLogin(byAnswer, nUID, bTeenager);
}

// 0x11125880 [server->client opcode 9]  "b", then only when the answer is 0 "dw" = IP, Port  (server SelectServer: agrees)
void OnSelectServer(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	BYTE* byRest = HuxleyUnpack(byData, "b", &byAnswer);
	INT  nIP = 0;
	WORD wPort = 0;
	if( byAnswer == 0 )
		HuxleyUnpack(byRest, "dw", &nIP, &wPort);

	FSocket* pSocket = GetHuxleyP2PSharedState()->ReservedSocket;
	if( pSocket )
		HuxleyP2PSocket_Reset(pSocket);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:1156
	pSubsystem->eventOnSelectServer(byAnswer, nIP, wPort);
}

// 0x11125990 [server->client opcode 19]  "bb" = map index, area index (both read SIGNED: 0xFF = -1 = INDEX_NONE)
// (server LoadMap: agrees)
void OnLoadMap(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	signed char cMapIndex, cAreaIndex;
	HuxleyUnpack(byData, "bb", &cMapIndex, &cAreaIndex);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:1467
	HuxleyEngine_CallSlot104(GEngine);
	HuxleyOnOwnerStartPrepare();
	pSubsystem->eventOnLoadMap(cMapIndex, cAreaIndex);
	GLog->Logf(TEXT("CClientTcpLink::ProcLoadMap MapIndex( %d) AreaIndex( %d)"), (INT)cMapIndex, (INT)cAreaIndex);

	// in the city or the front UI keep the P2P receive thread running
	if( pSubsystem->IsMMOState(MMO_STATE_CITY, TRUE) || pSubsystem->IsMMOState(MMO_STATE_FRONTUI, TRUE) )
	{
		FSocket* pSocket = GetHuxleyP2PSharedState()->ReservedSocket;
		if( pSocket )
			HuxleyP2PSocket_ResumeRecvThread(pSocket, 1);
	}
	// maps 9..16 and 110..116 (signed compare for the first range, unsigned byte compare for the second): the HanReport
	// "training" code 308 is sent once per run (HanRepot guards with m_arnSendHanReport[type])
	if( (cMapIndex >= 9 && cMapIndex <= 16) || (BYTE)(cMapIndex - 110) <= 6 )
		pSubsystem->HanRepot(HANREPORT_TRAINING, 308);
}

/*-----------------------------------------------------------------------------
	Chat / animation / messages   (opcodes 25, 26, 116)
-----------------------------------------------------------------------------*/

// 0x11125AE0 [server->client opcode 25]  "bsss" = chat type, from, to, message  (server Chat: agrees)
void OnChat(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byType;
	const ANSICHAR* szFrom = NULL;
	const ANSICHAR* szTo = NULL;
	const ANSICHAR* szMessage = NULL;
	HuxleyUnpack(byData, "bsss", &byType, &szFrom, &szTo, &szMessage);
	if( szFrom && szTo && szMessage )
	{
		UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:1610
		FString strMessage(ANSI_TO_TCHAR(szMessage));
		FString strTo(ANSI_TO_TCHAR(szTo));
		FString strFrom(ANSI_TO_TCHAR(szFrom));
		pSubsystem->eventOnChat(byType, strFrom, strTo, strMessage);
	}
	else
	{
		GLog->Logf(TEXT("ProcChat( Type: %i): InvalidParameter"), (INT)byType);
	}
}

// 0x11125F30 [server->client opcode 26]  "ds" = PID, animation name  (server Animation: agrees)
void OnAnimation(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	const ANSICHAR* szAnimation;
	HuxleyUnpack(byData, "ds", &nPID, &szAnimation);
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2442
	pSubsystem->eventOnAnimation(nPID, FString(ANSI_TO_TCHAR(szAnimation)));
}

// 0x11126070 [server->client opcode 116]  "b" = kind, then by kind: 0 "s"; 1 "b"; 2 and 4 "sbbbb" (text, life, R, G, B);
// 3 "b"  (server Message: agrees)
// Defaults handed to script when a field is absent: Type 0, LifeSec 5, R 0, G 0, B 255, text "".
void OnMessage(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byType = 0;
	BYTE byLifeSec = 5;
	BYTE byR = 0;
	BYTE byG = 0;
	BYTE byB = 255;
	const ANSICHAR* szText = "";		// the exe points at an empty string constant
	INT nMsg = 0;						// 'b' fills only the low byte; the exe leaves the upper bytes uninitialised (shown in the default log line)
	BYTE* byRest = HuxleyUnpack(byData, "b", &nMsg);
	switch( (signed char)nMsg )
	{
	case 0:
		HuxleyUnpack(byRest, "s", &szText);
		break;
	case 1:
		HuxleyUnpack(byRest, "b", &byType);
		break;
	case 2:
	case 4:
		HuxleyUnpack(byRest, "sbbbb", &szText, &byLifeSec, &byR, &byG, &byB);
		break;
	case 3:
		HuxleyUnpack(byRest, "b", &byType);
		break;
	default:
		{
			appMsgf(AMT_OK, TEXT("[CClientTcpLink::ProcMessage] None definition message"));
			UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:2989
			pSubsystem->eventAddMessage(MESSAGE_COLOR_SYSTEM, FString::Printf(TEXT("[SYSTEM] None definition message. (Msg:%i)"), nMsg));
			return;
		}
	}
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2993
	pSubsystem->eventOnMessage((BYTE)nMsg, byType, FString(ANSI_TO_TCHAR(szText)), byLifeSec, byR, byG, byB);
}

/*-----------------------------------------------------------------------------
	Battle / another player's info   (opcodes 17, 31)
-----------------------------------------------------------------------------*/

// 0x11125D20 [server->client opcode 31]  "b" = answer; answer 0 then "dwm" = server IP, port, 16-byte key
// (server Battle: agrees). A non-zero answer is an error for script; zero starts the connect to the battle server.
void OnBattle(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FHuxleyP2PSharedState* pState = GetHuxleyP2PSharedState();
	if( pState->ReservedSocket )
		HuxleySocketP2PFlag(pState->ReservedSocket) = 0;

	BYTE byAnswer;
	BYTE* byRest = HuxleyUnpack(byData, "b", &byAnswer);
	if( byAnswer )
	{
		UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:1667 (0x11125E4B)
		HuxleyOnOwnerStartPrepare();	// 0x111C1620 (the exe passes pSubsystem in ecx; unused)
		pSubsystem = GetHuxleySubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:1669
		pSubsystem->eventOnBattle(byAnswer);
	}
	else
	{
		INT   nServerIP;
		WORD  wPort;
		void* pKey16;
		HuxleyUnpack(byRest, "dwm", &nServerIP, &wPort, &pKey16, 16);
		GLog->Logf(TEXT("ProcBattle. (IP:%s, Port:%d)"), *HuxleyIpToString((DWORD)nServerIP, 0), (INT)wPort);
		HuxleyEngine_ConnectToBattleServer(GEngine, (DWORD)nServerIP, wPort, (const INT*)pKey16);	// 0x1119CE60
	}
}

// 0x111262B0 [server->client opcode 17]  "b" = result; result 0 then "sbdbbdw" = name, species, level, style, rank,
// clan mark, record size, and when the record size is 32 the 32-byte battle record ("M")  (server: agrees)
void OnReceivedAnotherPlayerInfo(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FAnotherPlayerInfo Info;
	appMemzero(&Info, sizeof(Info));
	BYTE byAnswer = 1;
	BYTE* byRest = HuxleyUnpack(byData, "b", &byAnswer);
	if( byAnswer == 0 )
	{
		const ANSICHAR* szName = NULL;
		WORD wRecordSize = 0;
		BYTE* byAfter = HuxleyUnpack(byRest, "sbdbbdw", &szName, &Info.PlayerSpecies, &Info.PlayerLevel, &Info.PlayerStyle,
			&Info.PlayerRank, &Info.PlayerClanMark, &wRecordSize);
		if( szName )
			Info.PlayerName = ANSI_TO_TCHAR(szName);
		if( wRecordSize == 32 )		// anything else leaves the record all-zero
			HuxleyUnpack(byAfter, "M", &Info.BattleRecord, 32);
	}
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:3041
	pSubsystem->eventOnReceivedAnotherPlayerInfo(byAnswer, Info);
}

/*-----------------------------------------------------------------------------
	Squad application (104, 105) and looking-for-squad (113, 114, 115)
-----------------------------------------------------------------------------*/

// 0x11126480 [server->client opcode 104]  "dsbwd" = PID, name, style, level, squad key  (server SquadApplication: agrees)
void OnSquadApplication(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:3394
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcSquadApplication") )
	{
		INT nPID;
		const ANSICHAR* szName = NULL;
		BYTE byStyle;
		WORD wLevel;
		INT nKey;
		HuxleyUnpack(byData, "dsbwd", &nPID, &szName, &byStyle, &wLevel, &nKey);
		pSubsystem->eventOnSquadApplication(nPID, FString(ANSI_TO_TCHAR(szName)), byStyle, wLevel, nKey);
	}
}

// 0x11126650 [server->client opcode 105]  "bss" = answer, leader name, squad name  (server SquadApplicationAnswer: agrees)
void OnSquadApplicationAnswer(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:3410
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcSquadApplicationAnswer") )
	{
		BYTE byAnswer;
		const ANSICHAR* szLeaderName = NULL;
		const ANSICHAR* szSquadName = NULL;
		HuxleyUnpack(byData, "bss", &byAnswer, &szLeaderName, &szSquadName);
		pSubsystem->eventOnSquadApplicationAnswer(byAnswer, FString(ANSI_TO_TCHAR(szLeaderName)), FString(ANSI_TO_TCHAR(szSquadName)));
	}
}

// 0x11126920 [server->client opcode 113]  "b" = answer; answer 0 then "dsbbb" = PID, name, level, COMBAT STYLE, LEVEL CLASS
// (server LFSPlayerInfo: the widths agree, but the server writes Level, LevelClass, Style - see NOTES, difference 2)
void OnLFSPlayerInfo(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:3595
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcLFSPlayerInfo") )
	{
		// The exe zeroes only the three FStrings; OtherIndex, OtherLevel, OtherCombatStyle and OtherLevelClass stay
		// uninitialised for a non-zero answer. Zeroed here (script ignores the struct on an error answer).
		FOtherInfo Info;
		appMemzero(&Info, sizeof(Info));
		BYTE byAnswer;
		BYTE* byRest = HuxleyUnpack(byData, "b", &byAnswer);
		if( byAnswer == 0 )
		{
			INT nIndex;
			const ANSICHAR* szName = NULL;
			BYTE byLevel, byCombatStyle, byLevelClass;
			HuxleyUnpack(byRest, "dsbbb", &nIndex, &szName, &byLevel, &byCombatStyle, &byLevelClass);
			Info.OtherIndex = nIndex;
			Info.OtherName = ANSI_TO_TCHAR(szName);
			Info.OtherLevel = byLevel;
			Info.OtherCombatStyle = byCombatStyle;
			Info.OtherLevelClass = byLevelClass;
		}
		pSubsystem->eventOnLFSPlayerInfo(byAnswer, Info);
	}
}

// 0x11126B50 [server->client opcode 114]  "b" = answer; answer 0 then "ds" = squad key, squad name  (server LFSInvite: agrees)
void OnLFSInvite(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:3626
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcLFSInvite") )
	{
		BYTE byAnswer;
		BYTE* byRest = HuxleyUnpack(byData, "b", &byAnswer);
		INT nSquadKey = 0;
		FString strSquadName;
		if( byAnswer == 0 )
		{
			const ANSICHAR* szSquadName;
			HuxleyUnpack(byRest, "ds", &nSquadKey, &szSquadName);
			strSquadName = ANSI_TO_TCHAR(szSquadName);
		}
		pSubsystem->eventOnLFSInvite(byAnswer, nSquadKey, strSquadName);
	}
}

// 0x11126D30 [server->client opcode 115]  "bds" = answer, PID, player name  (server LFSInviteAnswer: agrees)
void OnLFSInviteAnswer(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:3649
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcLFSInviteAnswer") )
	{
		BYTE byAnswer;
		INT nPID;
		const ANSICHAR* szName = NULL;
		HuxleyUnpack(byData, "bds", &byAnswer, &nPID, &szName);
		pSubsystem->eventOnLFSInviteAnswer(byAnswer, nPID, FString(ANSI_TO_TCHAR(szName)));
	}
}

/*-----------------------------------------------------------------------------
	P2P: owner ping list (224), hole punching (124)
-----------------------------------------------------------------------------*/

// 0x111267E0 [server->client opcode 224]  "b" = count, then count x "dd" = PID, ping grade  (server OwnerPingTime: agrees)
// Only processed in MMO_STATE_CITY (connected); needs the pre-opened FP2PSocket.
void OwnerPingTime(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:3482
	if( pSubsystem->IsMMOState(MMO_STATE_CITY, TRUE) )
	{
		FSocket* pSocket = GetHuxleyP2PSharedState()->ReservedSocket;
		if( pSocket )
		{
			void* pPingList = (BYTE*)pSocket + HUXLEY_SOCKET_PINGLIST_OFFSET;
			BYTE byCount;
			BYTE* byCursor = HuxleyUnpack(byData, "b", &byCount);
			HuxleyP2PSocket_LockPingList(pPingList);
			for( INT i = 0; i < byCount; i++ )
			{
				INT nKey, nPingGrade;
				byCursor = HuxleyUnpack(byCursor, "dd", &nKey, &nPingGrade);
				HuxleyP2PSocket_SetOwnerPingTime(pPingList, nKey, nPingGrade);
			}
			HuxleyP2PSocket_UnlockPingList(pPingList);
		}
		else
		{
			GLog->Logf(TEXT("%s [P2P] ProcOwnerPingTime::m_pFP2PSocket is NULL!!!"), appTimestamp());
		}
	}
	else
	{
		GLog->Logf(TEXT("discard OwnerPingList. MMOState( %d)"), (INT)pSubsystem->m_emMMOState);
	}
}

// 0x11127CE0 [server->client opcode 124]  "dwdw" = public IP, public port, peer IP, peer port  (server HoleStart: agrees)
// Starts hole punching toward the peer. Named after its log string (ProcHoleStart).
void ProcHoleStart(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FHuxleyP2PSharedState* pState = GetHuxleyP2PSharedState();
	if( *(INT*)((BYTE*)pState + HUXLEY_P2PSTATE_NATCHECK_OFFSET) == 0 )
	{
		GLog->Logf(TEXT("%s [P2P] cannot start holepunching because failed to the NATTypeCheck!!!"), appTimestamp());
		return;
	}
	FSocket* pSocket = GetHuxleyP2PSharedState()->ReservedSocket;
	if( !pSocket )
	{
		GLog->Logf(TEXT("%s [P2P] ProcHoleStart::m_pFP2PSocket is NULL!!!"), appTimestamp());
		return;
	}

	DWORD dwIP1 = 0, dwIP2 = 0;
	WORD  wPort1 = 0, wPort2 = 0;
	HuxleyUnpack(byData, "dwdw", &dwIP1, &wPort1, &dwIP2, &wPort2);

	// the exe round-trips the addresses through ntohl/htonl (no-op); ports go to network order
	sockaddr_in Peer;
	appMemzero(&Peer, sizeof(Peer));
	Peer.sin_family = AF_INET;
	Peer.sin_port = htons(wPort1);
	Peer.sin_addr.s_addr = dwIP1;
	sockaddr_in Second;
	appMemzero(&Second, sizeof(Second));
	Second.sin_family = AF_INET;
	Second.sin_port = htons(wPort2);
	Second.sin_addr.s_addr = dwIP2;

	*(sockaddr_in*)((BYTE*)pSocket + HUXLEY_SOCKET_PEERADDR_OFFSET) = Peer;	// +0x134 .. +0x143
	HuxleySocketP2PFlag(pSocket) = 1;											// +0x108
	HuxleyP2PSocket_AddTestHolePack((BYTE*)pSocket + HUXLEY_SOCKET_HOLEPUNCH_OFFSET, Peer, Second, 50, 100);
	HuxleyP2PSocket_ResumeRecvThread(pSocket, 1);
	HuxleyP2PSocket_ClearHoleList(pSocket);
}

/*-----------------------------------------------------------------------------
	Trade (opcode 85)
-----------------------------------------------------------------------------*/

// 0x11126EA0 [server->client opcode 85]  "b" = action, then by action (server Trade/TradeAction: agrees):
//   0 Ask "ds" (PID, name)         1 Accept "ds"                  2 Cancel "d" (PID)       3 Fail     4 Busy
//   5 AddItem "b" sub: 0 self, 1 "bM" (slot, 32-byte item), 2 AddSubItemSelf, 3 blocked, 4 restricted
//   6 SubItem "b" sub: 0 self, 1 "b" (slot), 2 AddSubItemSelf
//   7 SetMoney "d"   8 AskCompletion   9 Completion   10 CompletionCancel   11 BlockPlayer   12 CancelAsk "d"
//   13 InvenBlocked  14 AnotherPlayerInvenBlocked      (anything else is ignored)
// Cancel (2) and Fail (3) are only forwarded while a world is loaded (GWorld != NULL); the other actions always are.
void OnTrade(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAction;
	BYTE* byRest = HuxleyUnpack(byData, "b", &byAction);
	switch( byAction )
	{
	case 0:		// Ask
		{
			INT nPID;
			const ANSICHAR* szName = "";
			HuxleyUnpack(byRest, "ds", &nPID, &szName);
			UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:3694
			pSubsystem->eventOnTradeAsk(nPID, FString(ANSI_TO_TCHAR(szName)));
		}
		break;
	case 1:		// Accept
		{
			INT nPID;
			const ANSICHAR* szName = "";
			HuxleyUnpack(byRest, "ds", &nPID, &szName);
			UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:3713
			pSubsystem->eventOnTradeAccept(nPID, FString(ANSI_TO_TCHAR(szName)));
		}
		break;
	case 2:		// Cancel
		{
			INT nPID;
			HuxleyUnpack(byRest, "d", &nPID);
			if( GWorld )
			{
				UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
				check(pSubsystem);	// ClientTcpLink.cpp:3722
				pSubsystem->eventOnTradeCancel(nPID);
			}
		}
		break;
	case 3:		// Fail
		if( GWorld )
		{
			UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:3700
			pSubsystem->eventOnTradeFail();
		}
		break;
	case 4:		// Busy
		{
			UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:3705
			pSubsystem->eventOnTradeBusy();
		}
		break;
	case 5:		// AddItem
		{
			BYTE bySub;
			BYTE* byAfter = HuxleyUnpack(byRest, "b", &bySub);
			GLog->Logf(TEXT("TR_ADDITEM (%d)"), (INT)bySub);
			switch( bySub )
			{
			case 0:
				{
					UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
					check(pSubsystem);	// ClientTcpLink.cpp:3734
					pSubsystem->eventOnTradeAddItemSelf();
				}
				break;
			case 1:
				{
					FGenericItem Item;
					appMemzero(&Item, sizeof(Item));
					BYTE byIndex;
					HuxleyUnpack(byAfter, "bM", &byIndex, &Item, 32);
					UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
					check(pSubsystem);	// ClientTcpLink.cpp:3741
					pSubsystem->eventOnTradeAddItem(byIndex, Item);
				}
				break;
			case 2:
				{
					UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
					check(pSubsystem);	// ClientTcpLink.cpp:3745
					pSubsystem->eventOnTradeAddSubItemSelf();
				}
				break;
			case 3:
				{
					UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
					check(pSubsystem);	// ClientTcpLink.cpp:3749
					pSubsystem->eventOnTradeAddItemBlocked();
				}
				break;
			case 4:
				{
					UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
					check(pSubsystem);	// ClientTcpLink.cpp:3753
					pSubsystem->eventOnTradeAddItemRestricted();
				}
				break;
			}
		}
		break;
	case 6:		// SubItem
		{
			BYTE bySub;
			BYTE* byAfter = HuxleyUnpack(byRest, "b", &bySub);
			GLog->Logf(TEXT("TR_SUBITEM (%d)"), (INT)bySub);
			if( bySub == 0 )
			{
				UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
				check(pSubsystem);	// ClientTcpLink.cpp:3766
				pSubsystem->eventOnTradeSubItemSelf();
			}
			else if( bySub == 1 )
			{
				BYTE byIndex;
				HuxleyUnpack(byAfter, "b", &byIndex);
				UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
				check(pSubsystem);	// ClientTcpLink.cpp:3772
				pSubsystem->eventOnTradeSubItem(byIndex);
			}
			else if( bySub == 2 )
			{
				UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
				check(pSubsystem);	// ClientTcpLink.cpp:3776
				pSubsystem->eventOnTradeAddSubItemSelf();
			}
		}
		break;
	case 7:		// SetMoney
		{
			INT nMoney;
			HuxleyUnpack(byRest, "d", &nMoney);
			UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:3784
			pSubsystem->eventOnTradeSetMoney(nMoney);
		}
		break;
	case 8:
		{
			UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:3789
			pSubsystem->eventOnTradeAskCompletion();
		}
		break;
	case 9:
		{
			UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:3794
			pSubsystem->eventOnTradeCompletion();
		}
		break;
	case 10:
		{
			UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:3799
			pSubsystem->eventOnTradeCompletionCancel();
		}
		break;
	case 11:
		{
			UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:3804
			pSubsystem->eventOnTradeBlockPlayer();
		}
		break;
	case 12:	// CancelAsk
		{
			INT nPID;
			HuxleyUnpack(byRest, "d", &nPID);
			UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:3812
			pSubsystem->eventOnTradeCancelAsk(nPID);
		}
		break;
	case 13:
		{
			UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:3817
			pSubsystem->eventOnTradeInvenBlocked();
		}
		break;
	case 14:
		{
			UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:3822
			pSubsystem->eventOnTradeAnotherPlayerInvenBlocked();
		}
		break;
	default:
		return;
	}
}

/*-----------------------------------------------------------------------------
	Server version (207) and the simultaneous-play room list (145, 146)
-----------------------------------------------------------------------------*/

// 0x11127AE0 [server->client opcode 207]  "d" = version; prints "[SYSTEM] ServerVersion(%d)" in the chat  (server: agrees)
void ServerVersion(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nVersion;
	HuxleyUnpack(byData, "d", &nVersion);
	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:4332
	pSubsystem->eventAddMessage(MESSAGE_COLOR_SYSTEM, FString::Printf(TEXT("[SYSTEM] ServerVersion(%d)"), nVersion));
}

// 0x11127E50 [server->client opcode 145]  "bssdbbbbbbwbbbbbb". The exe's field order (named from the header members):
//   room id, room name, owner, map(d), GameType, MaxPlayers, CurrentPlayers, SapiPlayers, AlterPlayers, GoalTime,
//   GoalScore(w), IsPublic, OwnerComputerLevel, <one byte thrown away>, LimitClass, LevelAverage, OwnerPing
// (server CreateRoomBC writes GameType, GoalTime, RemainTime, GameState, MaxPlayers, CurrentPlayers, score, IsPublic,
// OwnerLevel, Sapi, Alter, LimitClass, AverageLevel: DIFFERS from the 2nd..6th and 9th..12th byte, see NOTES.)
// RemainTime and GameState are never set (0). Named after its log string (ProcMakeRoomInfo); the script event is
// OnCreateRoomBC.
void ProcMakeRoomInfo(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FSCRoomInfo Room;
	appMemzero(&Room, sizeof(Room));					// the exe memsets the whole 76 bytes, then gives strPassword an empty string

	BYTE            byRoomID = 0;
	const ANSICHAR* szRoomName = NULL;
	const ANSICHAR* szOwner = NULL;
	BYTE            byPublic = 0;
	BYTE            byThrownAway = 0;
	BYTE            byOwnerPing = 4;
	WORD            wGoalScore = 0;
	HuxleyUnpack(byData, "bssdbbbbbbwbbbbbb", &byRoomID, &szRoomName, &szOwner, &Room.nMap,
		&Room.byGameType, &Room.byMaxPlayerCount, &Room.byCurrPlayerCount, &Room.bySapiPlayerCount, &Room.byAlterPlayerCount,
		&Room.byGoalTime, &wGoalScore, &byPublic, &Room.byOwnerComputerLevel, &byThrownAway,
		&Room.byLimitClass, &Room.byLevelAverage, &byOwnerPing);
	Room.nRoomID = byRoomID;
	Room.nGoalScore = wGoalScore;						// the exe reads the WORD into the zeroed INT
	Room.strRoomName = ANSI_TO_TCHAR(szRoomName);
	Room.strOwner = ANSI_TO_TCHAR(szOwner);
	Room.bIsPublic = byPublic & 1;
	Room.nOwnerPing = byOwnerPing;
	GLog->Logf(TEXT("ProcMakeRoomInfo bPubilc(%d) byPubilc(%d)"), (INT)Room.bIsPublic, (INT)byPublic);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:4470
	pSubsystem->eventOnCreateRoomBC(Room);
}

// 0x11128120 [server->client opcode 146]  "b" = room id  (server DestroyRoomBC: agrees)
void OnDestroyRoomBC(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nRoomID = 0;
	HuxleyUnpack(byData, "b", &nRoomID);
	if( GetHuxleyP2PSharedState()->ReservedSocket )
		HuxleyP2P_DestroyRoom(nRoomID);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:4483
	pSubsystem->eventOnDestroyRoomBC(nRoomID);
}
