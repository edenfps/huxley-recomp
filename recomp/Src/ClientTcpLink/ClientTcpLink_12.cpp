// ClientTcpLink_12.cpp - clienttcplink.cpp reconstruction, slice 12 (idx 744-777, 0x11128200 - 0x1112B5E0,
// clienttcplink.c lines 20522-22283).
// 21 functions are server->client packet handlers (the dispatch table is filled by sub_11137070; the opcode of each is in
// its comment): the P2P / room-simulation family (opcodes 123-139, 147, 206), the clan answers (179, 180, 182, 185, 192,
// 194, 215), the chat-block / listener notices (198, 222) and the medal parameter (208).
// The other 13 are generated (TArray<FSCRoomInfo>::AddItem, two F_PlayerInfo_ constructors, ten
// UHuxleySubsystem::eventOnXxx wrappers) and are only listed in ClientTcpLink_12.NOTES.md.
//
// HuxleyUnpack (0x111C1510) letters: b BYTE, w WORD, d INT, f FLOAT, I 8 bytes, S copy string, s pointer to the NUL string
// in the packet, m (ppOut, n) pointer + skip, M (dest, n) memcpy. It returns the pointer behind the last field.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "ClientTcpLink_12.types.h"

#define GET_HUXLEY_SUBSYSTEM()  ((UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem())

// Every clan handler starts with the same two guards (the exe inlines them): the packet is dropped unless the MMO state is
// MMO_STATE_CITY and a world with WorldInfo exists. The %s arguments are narrow strings passed to a wide format, as in the exe.
#define CLAN_GUARD_STATE(pSub, szName) \
	BYTE byMMOState = (pSub)->m_emMMOState; \
	if( byMMOState != MMO_STATE_CITY ) \
	{ \
		debugf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"), (INT)byMMOState, (INT)MMO_STATE_CITY, szName); \
		return; \
	} \
	if( !(GWorld && GWorld->GetWorldInfo()) ) \
	{ \
		debugf(TEXT("INVALID_WORLD_INFO, %s"), szName); \
		return; \
	}

/*-----------------------------------------------------------------------------
	P2P hole punching (opcodes 123, 125, 127, 128, 206)
	The state object is GetHuxleyP2PSharedState() (0x11121C30); its ReservedSocket (+0x5C) is the FP2PSocket the logs call
	m_pFP2PSocket.
-----------------------------------------------------------------------------*/

// 0x11128200 [server->client opcode 125, log name ProcHoleResult]  "bb" = Result, Playable
// Result 0 means the hole punch failed and the relay is used; Result 0 with Playable 0 is a connect error, anything else
// resumes the receive thread.
void OnHoleResult(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	if( !g_lpClientTcpLink )
	{
		return;
	}
	if( !P2PState_NATTypeChecked(GetHuxleyP2PSharedState()) )
	{
		GLog->Logf(TEXT("%s [P2P] cannot start p2pgame because failed to the NATTypeCheck!!!"), appTimestamp());
		return;
	}
	FSocket* Socket = GetHuxleyP2PSharedState()->ReservedSocket;
	if( !Socket )
	{
		GLog->Logf(TEXT("%s [P2P] ProcHoleResult::m_pFP2PSocket is NULL!!!"), appTimestamp());
		return;
	}

	INT nResult = 0;
	INT nPlayable = 0;
	HuxleyUnpack(byData, "bb", &nResult, &nPlayable);
	P2PSocket_MyRelayState(Socket) = (nResult == 0);
	if( P2PSocket_MyRelayState(Socket) )
	{
		P2PSocket_SetRelayTarget(Socket, P2PSocket_RelaySockAddr(Socket));
	}
	GLog->Logf(TEXT("%s [P2P] Received HoleResult. Result=%d, Playable=%d, MyRelayState=%d"),
		appTimestamp(), nResult, nPlayable, P2PSocket_MyRelayState(Socket));
	P2PHolePackQueue_Clear(P2PSocket_HolePackQueue(Socket));
	P2PSocket_ClearPingClients(Socket);
	if( nResult == 0 && nPlayable == 0 )
	{
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);	// ClientTcpLink.cpp:4523
		pSubsystem->eventOnConnectError();
	}
	else
	{
		P2PSocket_SuspendRecvThread(Socket, 1);
	}
}

// 0x11128380 [server->client opcode 123, log name ProcNATTypeResult]  "b" = Result (0 = failed -> OnConnectError)
void OnNATTypeResult(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	if( !g_lpClientTcpLink )
	{
		return;
	}
	FSocket* Socket = GetHuxleyP2PSharedState()->ReservedSocket;
	if( !Socket )
	{
		GLog->Logf(TEXT("%s [P2P] ProcNATTypeResult::m_pFP2PSocket is NULL!!!"), appTimestamp());
		return;
	}

	BYTE byResult = 0;
	HuxleyUnpack(byData, "b", &byResult);
	GLog->Logf(TEXT("%s [P2P] Received NATTypeResult. Result=%d"), appTimestamp(), (INT)byResult);
	P2PHolePackQueue_Clear(P2PSocket_HolePackQueue(Socket));
	P2PSocket_ClearPingClients(Socket);
	if( !byResult )
	{
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);	// ClientTcpLink.cpp:4555
		pSubsystem->eventOnConnectError();
	}
}

// 0x11128480 [server->client opcode 127, log name ProcNATTest]  "b" count, then count x "dw" = IP (network order as sent),
// port (host order WORD, htons'd here). Re-creates the P2P socket (initSocket) and starts the NAT test against the list.
// The loop is a do/while: it runs for count 1..255 and not at all for count 0.
void OnNATTest(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:4580
	HuxleyOnOwnerStartPrepare();
	P2PSocketManager_InitSocket(GetHuxleyP2PSharedState());

	FSocket* Socket = GetHuxleyP2PSharedState()->ReservedSocket;
	if( !Socket )
	{
		GLog->Logf(TEXT("%s [P2P] ProcNATTest::m_pFP2PSocket is NULL!!!"), appTimestamp());
		return;
	}

	TArray<FP2PNatTestPeer> Peers;
	BYTE byCount = 0;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byCount);
	if( byCount > 0 )
	{
		INT  nAddress = 0;
		WORD wPort = 0;
		BYTE byIndex = 0;
		do
		{
			byNext = HuxleyUnpack(byNext, "dw", &nAddress, &wPort);
			WORD wNetPort = htons(wPort);
			INT  nElement = Peers.Add(1);
			FP2PNatTestPeer& Peer = Peers(nElement);
			appMemzero(&Peer, sizeof(Peer));
			Peer.Address.sin_family = AF_INET;
			Peer.Address.sin_addr.s_addr = nAddress;
			Peer.Address.sin_port = wNetPort;
			Peer.Flag = 1;
			Peer.Local.sin_family = AF_INET;
			Peer.Local.sin_port = 0;
			Peer.Local.sin_addr.s_addr = 0;
			byIndex++;
		}
		while( byCount > byIndex );
	}
	P2PSocket_RunNatTest(Socket, &Peers);
}

// 0x11128F80 [server->client opcode 128, log name ProcPeerAddrList]  "dwdw" = IP1, port1, IP2, port2.
// Ports go through htons, IPs through htonl(ntohl()) (a no-op): both end up in network order. The first pair is the local
// side, the second the peer (both are only handed to AddTestHolePack with the constants 50 and 100).
void OnPeerAddrList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FSocket* Socket = GetHuxleyP2PSharedState()->ReservedSocket;
	if( !Socket )
	{
		GLog->Logf(TEXT("%s [P2P] ProcPeerAddrList::m_pFP2PSocket is NULL!!!"), appTimestamp());
		return;
	}

	DWORD dwAddress1 = 0;
	INT   nPort1 = 0;
	DWORD dwAddress2 = 0;
	INT   nPort2 = 0;
	HuxleyUnpack(byData, "dwdw", &dwAddress1, &nPort1, &dwAddress2, &nPort2);
	DWORD dwIP1 = htonl(ntohl(dwAddress1));
	WORD  wNetPort1 = htons((WORD)nPort1);
	DWORD dwIP2 = htonl(ntohl(dwAddress2));
	WORD  wNetPort2 = htons((WORD)nPort2);

	sockaddr_in Public;
	appMemzero(&Public, sizeof(Public));
	Public.sin_family = AF_INET;
	Public.sin_port = wNetPort1;
	Public.sin_addr.s_addr = dwIP1;
	sockaddr_in Peer;
	appMemzero(&Peer, sizeof(Peer));
	Peer.sin_family = AF_INET;
	Peer.sin_port = wNetPort2;
	Peer.sin_addr.s_addr = dwIP2;

	HuxleySocketP2PFlag(Socket) = 1;
	P2PHolePackQueue_AddTestHolePack(P2PSocket_HolePackQueue(Socket), Public, Peer, 50, 100);
}

// 0x1112A720 [server->client opcode 206, log name ProcSetRelayInfo]  "ddw" = HostPID, relay IP, relay port (both exactly as
// received: the server sends the port already byte-swapped, the client does no conversion).
void OnSetRelayInfo(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FSocket* Socket = GetHuxleyP2PSharedState()->ReservedSocket;
	if( !Socket )
	{
		GLog->Logf(TEXT("%s [P2P] ProcSetRelayInfo::m_pFP2PSocket is NULL!!!"), appTimestamp());
		return;
	}

	INT   nHostPID = 0;
	INT   nAddress = 0;
	INT   nPort = 0;
	HuxleyUnpack(byData, "ddw", &nHostPID, &nAddress, &nPort);

	FInternetIpAddr RelayAddr;
	in_addr Ip;
	Ip.s_addr = nAddress;
	RelayAddr.SetIp(Ip);
	RelayAddr.SetPort(ntohs((WORD)nPort));	// sin_port ends up as the raw WORD
	GLog->Logf(TEXT("%s [P2P] Received RelayAddress( HostPID:%d, %s), HasFSocket=%d"),
		appTimestamp(), nHostPID, *RelayAddr.ToString(TRUE), (INT)Socket);	// 64BIT: the exe prints the pointer with %d
	P2PSocket_SetHostRelay(Socket, nHostPID, nAddress, (WORD)nPort);
}

/*-----------------------------------------------------------------------------
	Simultaneous-play (SimulRoom) membership (opcodes 131, 133, 136, 137, 139, 147)
-----------------------------------------------------------------------------*/

// 0x111286C0 [server->client opcode 131]  "bbbbbd" = Answer, RoomID, Species, FullConn (default 4), Spectator, AgentToken
// (the last dword is parsed and dropped). The ping-client list is cleared first when the P2P socket exists.
void OnCreateRoom(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT   nAnswer = 0;
	INT   nRoomID = 0;
	INT   nSpecies = 0;
	BYTE  byFullConn = 4;
	INT   bSpectator = 0;
	INT   nAgentToken = 0;

	FSocket* Socket = GetHuxleyP2PSharedState()->ReservedSocket;
	if( Socket )
	{
		P2PSocket_ClearPingClients(Socket);
	}
	HuxleyUnpack(byData, "bbbbbd", &nAnswer, &nRoomID, &nSpecies, &byFullConn, &bSpectator, &nAgentToken);

	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:4676
	pSubsystem->eventOnCreateRoom((BYTE)nAnswer, nRoomID, (BYTE)nSpecies, byFullConn, bSpectator);
}

// 0x111287B0 [server->client opcode 136]  "dsbbbbbbbbbd" = PID, Name, Level, Style, Rank, SquadID, Species, State, FullConn,
// RoomID, Spectator, ClanMark -> OnJoinPlayerBC(RoomID, SCPlayerInfo). (SquadLeader stays 0.)
void OnJoinPlayerBCRoom(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FSCPlayerInfo Player;
	appMemzero(&Player, sizeof(Player));
	const ANSICHAR* szName = NULL;
	BYTE byLevel = 0, byStyle = 0, byRank = 0, bySquadID = 0, bySpecies = 0, byState = 0, byFullConn = 0, bySpectator = 0;
	INT  nRoomID = 0;

	HuxleyUnpack(byData, "dsbbbbbbbbbd", &Player.nPlayerID, &szName, &byLevel, &byStyle, &byRank, &bySquadID, &bySpecies,
		&byState, &byFullConn, &nRoomID, &bySpectator, &Player.nClanMark);
	Player.nLevel = byLevel;
	Player.byStyle = byStyle;
	Player.byRank = byRank;
	Player.nSquadID = bySquadID;
	Player.bySpecies = bySpecies;
	Player.byState = byState;
	Player.byFullConn = byFullConn;
	Player.bSpectator = bySpectator & 1;
	Player.strName = ANSI_TO_TCHAR(szName);

	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:4802
	pSubsystem->eventOnJoinPlayerBC(nRoomID, Player);
}

// 0x11128960 [server->client opcode 137, log name ProcNewOwnerBC (the NULL-socket log says ProcSetRelayInfo, a copy/paste in the exe)]
// "bddsbbbdwdw" = PingType, RoomID, PID, OwnerName, ComputerLevel, PingGrade (default 4), CanListener, OuternalIP, OuternalPort,
// InternalIP, InternalPort -> OnNewOwnerBC(RoomID, Name, Level, PingGrade). Then the old PingClients for RoomID and PID are dropped
// and, depending on PingType, one new PingClient is added: type 1 keyed by PID (skipped when it is the local player), type 2 keyed
// by RoomID, any other type adds nothing.
void OnNewOwnerBC(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE  byPingType = 0;
	INT   nRoomID = 0;
	INT   nPID = 0;
	const ANSICHAR* szOwner = NULL;
	BYTE  byOwnerComputerLevel = 0;
	BYTE  byPingGrade = 4;
	BYTE  byCanListener = 0;
	INT   nOuternalIP = 0;
	WORD  wOuternalPort = 0;
	INT   nInternalIP = 0;
	WORD  wInternalPort = 0;

	HuxleyUnpack(byData, "bddsbbbdwdw", &byPingType, &nRoomID, &nPID, &szOwner, &byOwnerComputerLevel, &byPingGrade,
		&byCanListener, &nOuternalIP, &wOuternalPort, &nInternalIP, &wInternalPort);
	FString strOwner = ANSI_TO_TCHAR(szOwner);

	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:4825
	pSubsystem->eventOnNewOwnerBC(nRoomID, strOwner, byOwnerComputerLevel, byPingGrade);

	FSocket* Socket = GetHuxleyP2PSharedState()->ReservedSocket;
	if( Socket )
	{
		P2PSocket_DeletePingClient(Socket, nRoomID);
		P2PSocket_DeletePingClient(Socket, nPID);
		UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem2);	// ClientTcpLink.cpp:4837
		if( byPingType == 1 )
		{
			if( pSubsystem2->eventGetPlayerPID() != nPID )
			{
				P2PSocket_AddPingClient(Socket, nPID, nOuternalIP, wOuternalPort, nInternalIP, wInternalPort, byCanListener, 1, 0);
			}
		}
		else if( byPingType == 2 )
		{
			P2PSocket_AddPingClient(Socket, nRoomID, nOuternalIP, wOuternalPort, nInternalIP, wInternalPort, byCanListener, 2, 0);
		}
		GLog->Logf((EName)860, TEXT("%s [P2P] PingType=%d, nRoomID=%d, nPID=%d, CanListener=%d, OuternalIP=%d, OuternalPort=%d, InternalIP=%d, InternalPort=%d"),
			appTimestamp(), (INT)byPingType, nRoomID, nPID, (INT)byCanListener, nOuternalIP, (INT)wOuternalPort, nInternalIP, (INT)wInternalPort);
	}
	else
	{
		GLog->Logf(TEXT("%s [P2P] ProcSetRelayInfo::m_pFP2PSocket is NULL!!!"), appTimestamp());
	}
}

// 0x11128C90 [server->client opcode 139]  "bdbbwbb" = RoomID, Map, GameType, GoalTime, GoalScore (WORD), MaxPlayers, LimitClass
// -> OnChangeRoomInfoBC(SCRoomInfo). RemainTime is set equal to GoalTime; every other field stays 0.
void OnChangeRoomInfoBC(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FSCRoomInfo RoomInfo;
	appMemzero(&RoomInfo, sizeof(RoomInfo));
	BYTE byRoomID = 0, byGameType = 0, byGoalTime = 0, byMaxPlayerCount = 0, byLimitClass = 0;
	INT  nMap = 0;
	WORD wGoalScore = 0;

	HuxleyUnpack(byData, "bdbbwbb", &byRoomID, &nMap, &byGameType, &byGoalTime, &wGoalScore, &byMaxPlayerCount, &byLimitClass);
	RoomInfo.nRoomID = byRoomID;
	RoomInfo.nMap = nMap;
	RoomInfo.byGameType = byGameType;
	RoomInfo.byGoalTime = byGoalTime;
	RoomInfo.byRemainTime = RoomInfo.byGoalTime;
	RoomInfo.nGoalScore = wGoalScore;
	RoomInfo.byMaxPlayerCount = byMaxPlayerCount;
	RoomInfo.byLimitClass = byLimitClass;

	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:4865
	pSubsystem->eventOnChangeRoomInfoBC(RoomInfo);
}

// 0x11128DA0 [server->client opcode 133]  "db" = PlayerID, RoomID -> the ping client of that player is deleted, then
// OnLeavePlayerBC(RoomID, PlayerID). (Slice 04's OnLeavePlayerBC is opcode 148.)
void OnLeavePlayerBCRoom(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPlayerID = 0;
	INT nRoomID = 0;
	HuxleyUnpack(byData, "db", &nPlayerID, &nRoomID);

	FSocket* Socket = GetHuxleyP2PSharedState()->ReservedSocket;
	if( Socket )
	{
		P2PSocket_DeletePingClient(Socket, nPlayerID);
	}
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:4905
	pSubsystem->eventOnLeavePlayerBC(nRoomID, nPlayerID);
}

// 0x11128E90 [server->client opcode 147]  "b" = RoomID only -> OnJoinPlayerBC(RoomID, SCPlayerInfo).
// EXE QUIRK: nothing else in the packet is read and the SCPlayerInfo is a bare stack local: only strName is initialised
// (empty); PlayerID, Level, Style, ... are whatever was on the stack. The server appends a full player body that is ignored.
void OnJoinPlayerBCChannel(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nRoomID = 0;
	FSCPlayerInfo Player;	// QUIRK: uninitialised except strName (the exe zeroes only the FString)
	HuxleyUnpack(byData, "b", &nRoomID);

	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:5050
	pSubsystem->eventOnJoinPlayerBC(nRoomID, Player);
}

/*-----------------------------------------------------------------------------
	Clan (opcodes 179, 180, 182, 185, 192, 194, 215). All but 215 act only in MMO_STATE_CITY with a world.
-----------------------------------------------------------------------------*/

// 0x11129080 [server->client opcode 179, log name ProcClanInvite]  "b" Result, then
//   7: "ss" = MasterName, ClanName -> OnClanInvite(7, MasterName, ClanName) when BOTH strings are non-empty
//   9 / 52 / 50: "s" = player name -> chat-box system message "<name><localized text>": ClanMsgInviteCancel / ClanMsgInvalidTribe / ClanMsg[50]
//   anything else: OnClanInvite(Result, "", "")
void OnClanInvite(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:5366
	CLAN_GUARD_STATE(pSubsystem, "CClientTcpLink::ProcClanInvite");

	BYTE byResult = 0;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byResult);
	if( byResult == 7 )
	{
		const ANSICHAR* szMasterName = NULL;
		const ANSICHAR* szClanName = NULL;
		HuxleyUnpack(byNext, "ss", &szMasterName, &szClanName);
		if( strcmp(szMasterName, "") && strcmp(szClanName, "") )
		{
			UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
			check(pSubsystem2);	// ClientTcpLink.cpp:5382
			FString strClanName = ANSI_TO_TCHAR(szClanName);
			FString strMasterName = ANSI_TO_TCHAR(szMasterName);
			pSubsystem2->eventOnClanInvite(byResult, strMasterName, strClanName);
		}
		return;
	}

	const TCHAR* szKey = NULL;
	INT nCheckLine = 0;
	switch( byResult )
	{
	case 9:		szKey = TEXT("ClanMsgInviteCancel");	nCheckLine = 5392;	break;
	case 0x34:	szKey = TEXT("ClanMsgInvalidTribe");	nCheckLine = 5399;	break;	// 52
	case 0x32:	szKey = TEXT("ClanMsg[50]");			nCheckLine = 5406;	break;	// 50
	default:
		{
			UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
			check(pSubsystem2);	// ClientTcpLink.cpp:5410
			FString strMasterName = ANSI_TO_TCHAR("");
			FString strClanName = ANSI_TO_TCHAR("");
			pSubsystem2->eventOnClanInvite(byResult, strMasterName, strClanName);
			return;
		}
	}

	const ANSICHAR* szPlayerName = NULL;
	HuxleyUnpack(byNext, "s", &szPlayerName);
	FString strMessage = FString::Printf(TEXT("%s"), ANSI_TO_TCHAR(szPlayerName));
	strMessage += *Localize(TEXT("HuxleyPCMMOHUD"), szKey, TEXT("HuxleyMMOGame"));
	UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem2);	// ClientTcpLink.cpp:5392 / 5399 / 5406 (one check per case, see nCheckLine)
	pSubsystem2->eventAddMessage(MESSAGE_COLOR_SYSTEM, strMessage);
}

// 0x11129770 [server->client opcode 185, log name ProcClanMyInfo]  "sbd" = ClanName, Grade, ClanMark -> OnClanMyInfo(ClanMyInfo)
// (MemberRanking and MemberMedalPoint stay 0)
void OnClanMyInfo(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:5444
	CLAN_GUARD_STATE(pSubsystem, "CClientTcpLink::ProcClanMyInfo");

	const ANSICHAR* szClanName = NULL;
	BYTE byGrade = 0;
	INT  nClanMark = 0;
	HuxleyUnpack(byData, "sbd", &szClanName, &byGrade, &nClanMark);

	FClanMyInfo MyInfo;
	appMemzero(&MyInfo, sizeof(MyInfo));
	MyInfo.szClanName = ANSI_TO_TCHAR(szClanName);
	MyInfo.byGrade = byGrade;
	MyInfo.nClanMark = nClanMark;

	UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem2);	// ClientTcpLink.cpp:5460
	pSubsystem2->eventOnClanMyInfo(MyInfo);
}

// 0x111299B0 [server->client opcode 180, log name ProcClanInfo]  "b" Result; Result 16 carries
// "sssddb" = ClanName, ClanNotice, ClanMasterName, Mark, Contribution, Level -> OnClanInfo(16, ClanInfo); any other Result
// fires OnClanInfo(Result, all-zero ClanInfo). (War/Win/Drawn/Lose/Rank are never filled.)
void OnClanInfo(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:5467
	CLAN_GUARD_STATE(pSubsystem, "CClientTcpLink::ProcClanInfo");

	BYTE byResult = 0;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byResult);
	if( byResult == 16 )
	{
		const ANSICHAR* szClanName = NULL;
		const ANSICHAR* szClanNotice = NULL;
		const ANSICHAR* szClanMasterName = NULL;
		INT  nMark = 0;
		INT  nContribution = 0;
		BYTE byLevel = 0;
		HuxleyUnpack(byNext, "sssddb", &szClanName, &szClanNotice, &szClanMasterName, &nMark, &nContribution, &byLevel);

		FClanInfo Info;
		appMemzero(&Info, sizeof(Info));
		Info.ClanMasterName = ANSI_TO_TCHAR(szClanMasterName);
		Info.ClanName = ANSI_TO_TCHAR(szClanName);
		Info.ClanNotice = ANSI_TO_TCHAR(szClanNotice);
		Info.nMark = nMark;
		Info.nContribution = nContribution;
		Info.byLevel = byLevel;

		UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem2);	// ClientTcpLink.cpp:5496
		pSubsystem2->eventOnClanInfo(byResult, Info);
	}
	else
	{
		FClanInfo Info;
		appMemzero(&Info, sizeof(Info));
		UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem2);	// ClientTcpLink.cpp:5501
		pSubsystem2->eventOnClanInfo(byResult, Info);
	}
}

// 0x11129D60 [server->client opcode 182, log name ProcClanNotice]  "b" Result; Result 19 carries "s" = notice, posted as a
// CHAT_TYPE_CLAN_RECV chat line (from = localized ClanMsgNoticeChanged). OnClanNotice(Result) always follows.
void OnClanNotice(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:5572
	CLAN_GUARD_STATE(pSubsystem, "CClientTcpLink::ProcClanNotice");

	BYTE byResult = 0;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byResult);
	if( byResult == 19 )
	{
		const ANSICHAR* szNotice = NULL;
		HuxleyUnpack(byNext, "s", &szNotice);
		FString strFrom = Localize(TEXT("HuxleyPCMMOHUD"), TEXT("ClanMsgNoticeChanged"), TEXT("HuxleyMMOGame"));
		UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem2);	// ClientTcpLink.cpp:5587
		FString strNotice = ANSI_TO_TCHAR(szNotice);
		FString strTo = ANSI_TO_TCHAR("");
		pSubsystem2->eventOnChat(CHAT_TYPE_CLAN_RECV, strFrom, strTo, strNotice);
	}
	UHuxleySubsystem* pSubsystem3 = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem3);	// ClientTcpLink.cpp:5590
	pSubsystem3->eventOnClanNotice(byResult);
}

// 0x1112A040 [server->client opcode 192, log name ProcClanEntry]  "s" = member name -> clan chat line
// "<name><localized ClanMsgEntry>" from the localized ClanMsgInform (CHAT_TYPE_CLAN_RECV).
void OnClanEntry(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:5713
	CLAN_GUARD_STATE(pSubsystem, "CClientTcpLink::ProcClanEntry");

	const ANSICHAR* szMemberName = NULL;
	HuxleyUnpack(byData, "s", &szMemberName);
	FString strMessage = FString::Printf(TEXT("%s"), ANSI_TO_TCHAR(szMemberName));
	strMessage += *Localize(TEXT("HuxleyPCMMOHUD"), TEXT("ClanMsgEntry"), TEXT("HuxleyMMOGame"));
	FString strFrom = Localize(TEXT("HuxleyPCMMOHUD"), TEXT("ClanMsgInform"), TEXT("HuxleyMMOGame"));
	UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem2);	// ClientTcpLink.cpp:5725
	FString strTo = ANSI_TO_TCHAR("");
	pSubsystem2->eventOnChat(CHAT_TYPE_CLAN_RECV, strFrom, strTo, strMessage);
}

// 0x1112A330 [server->client opcode 194, log name ProcClanChoiceVeteran]  "b" = message index: 46 -> OnMessage(DIALOGBOX, 15),
// anything else -> OnMessage(DIALOGBOX, 16). EXE QUIRK: the localized text (ClanMsg[46] / ClanMsg[47]) is looked up and then
// thrown away; the dialog gets an empty string (the script picks SubSystemMessage[nType] for nMsg 1, so nothing is lost).
void OnClanChoiceVeteran(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:5743
	CLAN_GUARD_STATE(pSubsystem, "CClientTcpLink::ProcClanChoiceVeteran");

	BYTE byMessageIndex = 0;
	HuxleyUnpack(byData, "b", &byMessageIndex);
	if( byMessageIndex == 46 )
	{
		FString strUnused = Localize(TEXT("HuxleyPCMMOHUD"), TEXT("ClanMsg[46]"), TEXT("HuxleyMMOGame"));
		UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem2);	// ClientTcpLink.cpp:5753
		FString strMessage = ANSI_TO_TCHAR("");
		pSubsystem2->eventOnMessage(1, 15, strMessage, 5, 0, 0, 255);
	}
	else
	{
		FString strUnused = Localize(TEXT("HuxleyPCMMOHUD"), TEXT("ClanMsg[47]"), TEXT("HuxleyMMOGame"));
		UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem2);	// ClientTcpLink.cpp:5758
		FString strMessage = ANSI_TO_TCHAR("");
		pSubsystem2->eventOnMessage(1, 16, strMessage, 5, 255, 0, 0);
	}
}

// 0x1112A850 [server->client opcode 215]  "dsb" = PID, ClanName, ClanRank -> OnUpdateClanHeadLine. No state/world guard.
void OnUpdateClanHeadLine(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT  nPID = 0;
	const ANSICHAR* szClanName = NULL;
	INT  nClanRank = 0;
	HuxleyUnpack(byData, "dsb", &nPID, &szClanName, &nClanRank);

	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:6123
	FString strClanName = ANSI_TO_TCHAR(szClanName);
	pSubsystem->eventOnUpdateClanHeadLine(nPID, strClanName, nClanRank);
}

/*-----------------------------------------------------------------------------
	Notices and the medal parameter (opcodes 198, 208, 222)
-----------------------------------------------------------------------------*/

// 0x1112A610 [server->client opcode 198]  no fields: shows the localized HuxleyMultiHUDBase.ChatBlockMessage as a notice.
void OnChatBlocked(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FString strMessage = Localize(TEXT("HuxleyMultiHUDBase"), TEXT("ChatBlockMessage"), TEXT("HuxleyGame"));
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:5897
	pSubsystem->eventOnMessage(2, 8000, strMessage, 5, 255, 0, 0);
}

// 0x1112A950 [server->client opcode 208]  "b" = success. Success: "dd" = MedalID, Count -> OnParameter(PARAMETER_MEDAL, MedalID,
// Count) then OnUpdatePlayerparameter(); failure: OnMessage(DIALOGBOX, 9, "") (a medal-donate error dialog).
void OnMedalParameterUpdate(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE  bySuccess = 0;
	BYTE* byNext = HuxleyUnpack(byData, "b", &bySuccess);
	if( bySuccess )
	{
		INT nMedalID = 0;
		INT nCount = 0;
		HuxleyUnpack(byNext, "dd", &nMedalID, &nCount);
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);	// ClientTcpLink.cpp:6138
		pSubsystem->eventOnParameter(PARAMETER_MEDAL, nMedalID, nCount);
		UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem2);	// ClientTcpLink.cpp:6139
		pSubsystem2->eventOnUpdatePlayerparameter();
	}
	else
	{
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);	// ClientTcpLink.cpp:6143
		FString strMessage = ANSI_TO_TCHAR("");
		pSubsystem->eventOnMessage(1, 9, strMessage, 5, 0, 0, 255);
	}
}

// 0x1112AB70 [server->client opcode 222]  "s" = text -> notice "<text><localized HuxleyPCMMOHUD.ListenerMsg>" (nMsg NOTICE, red)
void OnListenerNotice(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	const ANSICHAR* szText = NULL;
	HuxleyUnpack(byData, "s", &szText);
	FString strMessage = FString::Printf(TEXT("%s"), ANSI_TO_TCHAR(szText));
	strMessage += *Localize(TEXT("HuxleyPCMMOHUD"), TEXT("ListenerMsg"), TEXT("HuxleyMMOGame"));
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:6348
	pSubsystem->eventOnMessage(2, 8000, strMessage, 5, 255, 0, 0);
}
