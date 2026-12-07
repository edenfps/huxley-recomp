// ClientTcpLink_16.cpp - clienttcplink.cpp reconstruction, slice 16 (functions idx 869-884 of clienttcplink.tags.tsv,
// 0x11133C70 - 0x11136440, clienttcplink.c lines 28419-30373: the end of the file).
// 4 generated UHuxleySubsystem::eventOnXxx wrappers (listed in NOTES, not written here) and 12 server->client packet
// handlers: the server / player / squad / squad-member / LFS lists (opcodes 8, 10, 99, 100, 110), the two auction lists
// (161, 162), the clan member / friend / transmit (mail) / block lists (181, 160, 199, 209) and the pay-item (cash shop)
// answer (227).  Every handler has the exe signature  void OnXxx(CClientTcpLink*, BYTE* byData, BYTE* byEnd);  byEnd is
// never read (no bounds checks anywhere).
// HuxleyUnpack letters: b BYTE  w WORD  d INT  f FLOAT  s pointer to the NUL string inside the packet (no copy)
//                       m pointer into the packet, then an INT length argument
// See ClientTcpLink_16.NOTES.md for the opcode / field table and the cross-check against the server.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"

/*-----------------------------------------------------------------------------
	Functions defined in other slices / files that these handlers call (names are ours / from slices 11 and 12,
	each is a __thiscall member in the exe; the `this` is the first argument).
-----------------------------------------------------------------------------*/

// 0x111CF870  InterlockedExchange(&State + 0x1C, 0) on the shared P2P state (name is a guess: clears a pending flag)
extern void HuxleyP2PState_ClearPendingFlag(FHuxleyP2PSharedState* State);
// 0x111D1F70  FP2PSocket::ResumeRecvThread (log string "[P2P] ResumeRecvThread( %d)", FP2PSocket.cpp:1512)
extern void HuxleyP2PSocket_ResumeRecvThread(FSocket* Socket, INT bResume);
// 0x111D5860  clears the PingClient list at socket+0x50 (slice 12 name)
extern void P2PSocket_ClearPingClients(FSocket* Socket);
// 0x111D8990  FP2PSocket::AddPingClient -> 0x111D82D0 on socket+0x50 (slice 12 name). The exe passes the key as a pointer-typed
// first parameter (wchar_t*); here it is an INT.
extern void P2PSocket_AddPingClient(FSocket* Socket, INT nKey, INT nOuternalIP, WORD wOuternalPort, INT nInternalIP,
	WORD wInternalPort, BYTE byCanListener, INT nPingType, INT bIsMyInfo);

#define GET_HUXLEY_SUBSYSTEM_CHECKED(Var, Line)	\
	UHuxleySubsystem* Var = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem(); \
	check(Var);		/* ClientTcpLink.cpp:Line */

// The guard at the top of the list handlers (identical to slice 07): the client must be in the city
// (MMO_STATE_CITY == 2) and GWorld (= dword_123DA1FC) must have a WorldInfo (0x10AD0BF0). Failing either logs and drops the
// packet.  szProc is the ANSI name; the exe hands it to a wide "%s" so retail prints garbage for it (harmless, kept).
static UBOOL HuxleyEnterCityHandler(UHuxleySubsystem* pSubsystem, const ANSICHAR* szProc)
{
	BYTE emMMOState = pSubsystem->m_emMMOState;		// +0x435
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

// F_Player_(nPID, strName, nIndex, nUserStatus, nMoney, fDelRemainTime, nClanMark, nQT, byPCRoomValid) = 0x11122080 (-> Init
// 0x1111D9A0). The .uc structcpptext constructor is not compiled in, so this mirrors it (same helper as slice 13). The exe leaves
// byClanRank and nMedalMaxCount uninitialised; they are zeroed here (OnPlayerList never reads them).
static void HuxleyPlayerInit(F_Player_* pPlayer, INT nPID, const FString& strName, INT nIndex, INT nUserStatus, INT nMoney,
	FLOAT fDelRemainTime, INT nClanMark, INT nQT, BYTE byPCRoomValid)
{
	appMemzero(pPlayer, sizeof(F_Player_));
	pPlayer->nPID = nPID;
	pPlayer->strName = *strName;		// FString::operator=(const TCHAR*)
	pPlayer->nIndex = nIndex;
	pPlayer->nUserStatus = nUserStatus;
	pPlayer->nMoney = nMoney;
	pPlayer->fDelRemainTime = fDelRemainTime;
	pPlayer->nClanMark = nClanMark;
	pPlayer->nQT = nQT;
	pPlayer->byPCRoomValid = byPCRoomValid;
}

/*-----------------------------------------------------------------------------
	Generated functions in this slice (not written here; see NOTES):
	0x11133C70  UHuxleySubsystem::eventOnSquadMemberList(const TArray<FSquadMemberInfo>&)
	0x11133D00  UHuxleySubsystem::eventOnSquadList(INT nPageDir, INT nCurPage, INT nTotPage, const TArray<FSquadInfo>&)
	0x11133DB0  UHuxleySubsystem::eventOnPlayerList(const TArray<F_PlayerInfo_>&)
	0x11133E40  UHuxleySubsystem::eventOnServerList(const TArray<F_GameServer_>&)
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	Server list (opcode 8)
-----------------------------------------------------------------------------*/

// 0x11133ED0  opcode 8 "b" count, then count x "wdsbb" = server id, IP (4 raw bytes), name, load percent, camp.
// For every server a ping client is registered on the pre-opened P2P socket: key = server id, address = IP : the INI value
// [HuxleyGame.HuxleySubsystem] m_nServerPingPort (the port is used for both the outer and the inner address), CanListener 1,
// PingType 3.  No state / world check and no check(pSubsystem) before the loop.
void OnServerList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FSocket* pSocket = GetHuxleyP2PSharedState()->ReservedSocket;		// state+0x5C, read before the INI lookup
	FString strPingPort = GConfig->GetStr(TEXT("HuxleyGame.HuxleySubsystem"), TEXT("m_nServerPingPort"), GGameIni);	// GGameIni = 0x123A5418 (the HuxleySubsystem keys live in HuxleyMMOGame.ini; 0x123A2C18 is GEngineIni)
	INT nPingPort = _wtoi(*strPingPort);

	BYTE byCount;
	BYTE* pData = HuxleyUnpack(byData, "b", &byCount);

	TArray<F_GameServer_> Servers;
	FString strName;
	for( INT i = 0; i < byCount; i++ )
	{
		WORD nServer;
		INT nIP;
		const ANSICHAR* szName;
		BYTE nPercet;
		BYTE nCamp;
		pData = HuxleyUnpack(pData, "wdsbb", &nServer, &nIP, &szName, &nPercet, &nCamp);

		strName = ANSI_TO_TCHAR(szName);
		F_GameServer_ Server;
		Server.nServer = nServer;
		Server.nIP = nIP;
		Server.strName = *strName;
		Server.nPercent = nPercet;
		Server.nCamp = nCamp;
		Servers.AddItem(Server);

		if( pSocket )
		{
			P2PSocket_AddPingClient(pSocket, nServer, nIP, (WORD)nPingPort, nIP, (WORD)nPingPort, 1, 3, 0);
		}
	}

	GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem, 1110)
	pSubsystem->eventOnServerList(Servers);
}

/*-----------------------------------------------------------------------------
	Player list (opcode 10) - the character-select list
-----------------------------------------------------------------------------*/

// 0x11134240  opcode 10  "bbbdb" = PCRoom flag, PCRoom valid, PCRoom restriction type, PCRoom rest time (INT), character count;
// then count x "dsbwbbbmm" = PID, name, byIndex (species TypeIndex), WORD level, style, rank, deletion minutes remaining,
// m25 appearance (F_Custom_), m160 armor preview (5 x 32-byte FGenericItem).
// Side effects before parsing: m_SelectPlayer->m_stPlayer.nPID = 0 (+0x450 -> +0x44, when the wrapper exists); the shared
// P2P state's pending flag is cleared; the P2P receive thread is resumed.  No state / world guard.
// QUIRK (retail bug, kept): the 7th byte of the character block (job) and the INT fields nLunaritesFuel / nNick / nTitle of the
// F_CharInfo_ are never read from the packet; the exe copies them from uninitialised stack slots.  They are left
// uninitialised here on purpose (the select screen does not use them).  The server cannot influence them.
void OnPlayerList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem, 1166)
	if( pSubsystem->m_SelectPlayer )
	{
		pSubsystem->m_SelectPlayer->m_stPlayer.nPID = 0;
	}
	HuxleyP2PState_ClearPendingFlag(GetHuxleyP2PSharedState());
	FSocket* pSocket = GetHuxleyP2PSharedState()->ReservedSocket;
	if( pSocket )
	{
		HuxleyP2PSocket_ResumeRecvThread(pSocket, 1);
	}

	BYTE byPCRoom, byPCRoomValid, byPCRoomRestType, byCount;
	INT nPCRoomRestTime;
	BYTE* pData = HuxleyUnpack(byData, "bbbdb", &byPCRoom, &byPCRoomValid, &byPCRoomRestType, &nPCRoomRestTime, &byCount);
	pSubsystem->eventOnPCRoomInfo(byPCRoom, byPCRoomValid, byPCRoomRestType, nPCRoomRestTime);	// 0x1110D440

	F_PlayerInfo_ Info;					// 0x1112ADF0: default-constructed once, reused for every character
	appMemzero(&Info, sizeof(F_PlayerInfo_));
	Info.stPlayerProperty.byInvenExpandStep = 1;
	Info.stPlayerProperty.byBankExpandStep = 1;
	TArray<F_PlayerInfo_> Players;
	for( INT i = 0; i < byCount; i++ )
	{
		INT nPID;
		const ANSICHAR* szName;
		BYTE byIndex;
		WORD wLevel;
		BYTE byStyle;
		BYTE byRank;
		BYTE byDelRemain;
		BYTE* pCustom;
		BYTE* pArmor;
		pData = HuxleyUnpack(pData, "dsbwbbbmm", &nPID, &szName, &byIndex, &wLevel, &byStyle, &byRank, &byDelRemain,
			&pCustom, 25, &pArmor, 160);

		// stPlayer = F_Player_(nPID, name, byIndex, USERSTATUS_NORMAL(1), 0, (FLOAT)byDelRemain, 0, 0, 0)  (0x11122080, assign 0x1112B880)
		{
			F_Player_ stNewPlayer;
			HuxleyPlayerInit(&stNewPlayer, nPID, FString(ANSI_TO_TCHAR(szName)), byIndex, 1, 0, (FLOAT)byDelRemain, 0, 0, 0);
			Info.stPlayer = stNewPlayer;
		}	// 0x11122190 destroys the temporary

		// stCustom = F_Custom_(LPCUSTOM): 25-byte copy
		appMemcpy(&Info.stCustom, pCustom, 25);

		// stCharInfo = { nLevel (sign-extended WORD), byStyle, byRank, byJob (uninitialised), fuel, nick, title (uninitialised) }
		BYTE byJobUninitialised;
		INT nLunaritesFuelUninitialised, nNickUninitialised, nTitleUninitialised;
		Info.stCharInfo.nLevel = (INT)(SHORT)wLevel;
		Info.stCharInfo.byStyle = byStyle;
		Info.stCharInfo.byRank = byRank;
		Info.stCharInfo.byJob = byJobUninitialised;
		Info.stCharInfo.nLunaritesFuel = nLunaritesFuelUninitialised;
		Info.stCharInfo.nNick = nNickUninitialised;
		Info.stCharInfo.nTitle = nTitleUninitialised;

		// the five armor preview items are appended to the player's ArmorList (the fresh F_Player_ above has an empty one)
		for( INT nOffset = 0; nOffset < 160; nOffset += 32 )
		{
			Info.stPlayer.ArmorList.AddItem(*(FGenericItem*)(pArmor + nOffset));
		}

		Players.AddItem(Info);			// 0x1112D3D0 copy
	}

	pSubsystem->eventOnPlayerList(Players);
}

/*-----------------------------------------------------------------------------
	Squad list (opcode 99) and squad member list (opcode 100)
-----------------------------------------------------------------------------*/

// 0x11134650  opcode 99  "bbb" = page direction, current page, total pages; only when the direction byte == 1: "b" count,
// then count x "dsb" = squad key, name, member count.  Any other direction raises OnSquadList with an empty array.
void OnSquadList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem, 3259)
	if( !HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcSquadList") )
	{
		return;
	}

	TArray<FSquadInfo> Squads;
	BYTE byPageDir, byCurPage, byTotPage;
	BYTE* pData = HuxleyUnpack(byData, "bbb", &byPageDir, &byCurPage, &byTotPage);
	if( byPageDir == 1 )
	{
		BYTE byCount;
		pData = HuxleyUnpack(pData, "b", &byCount);
		FSquadInfo Info;
		appMemzero(&Info, sizeof(FSquadInfo));		// the exe zeroes one local and reuses it
		for( INT i = 0; i < byCount; i++ )
		{
			INT nKey;
			const ANSICHAR* szName;
			BYTE byMemberNum;
			pData = HuxleyUnpack(pData, "dsb", &nKey, &szName, &byMemberNum);
			Info.SquadIndex = nKey;
			Info.SquadName = ANSI_TO_TCHAR(szName);
			Info.SquadMemberNum = byMemberNum;
			Squads.AddItem(Info);
		}
		pSubsystem->eventOnSquadList(byPageDir, byCurPage, byTotPage, Squads);
	}
	else
	{
		pSubsystem->eventOnSquadList(byPageDir, byCurPage, byTotPage, Squads);
	}
}

// 0x11134910  opcode 100  (IDB name "GetPlayerPID"; the real name is CClientTcpLink::ProcSquadMemberList - the IDB name was
// taken from the HUXLEYGAME_GetPlayerPID event this handler calls).
// Needs the pre-opened P2P socket (otherwise it logs "[P2P] ProcSquadMemberList::m_pFP2PSocket is NULL!!!" and drops the packet,
// even an empty list); no MMO-state / world guard.  Clears the socket's ping clients, then "b" count and count x
// "sdbbswbbbdwdwd" = squad name, PID, rank, style, name, WORD level, is-leader, species TypeIndex, map index, leader public IP,
// public port, private IP, private port, ping.  Fills FSquadMemberInfo; for every row whose is-leader byte is non-zero and whose
// PID is not our own (event GetPlayerPID) a ping client for the leader is registered (CanListener 1, PingType 0).
// Then OnSquadMemberList with all rows.
void GetPlayerPID(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FSocket* pSocket = GetHuxleyP2PSharedState()->ReservedSocket;
	if( !pSocket )
	{
		GLog->Logf(TEXT("%s [P2P] ProcSquadMemberList::m_pFP2PSocket is NULL!!!"), appTimestamp());	// 0x1097F210 builds the time stamp
		return;
	}

	P2PSocket_ClearPingClients(pSocket);
	BYTE byCount = 0;
	BYTE* pData = HuxleyUnpack(byData, "b", &byCount);
	FSquadMemberInfo Info;
	appMemzero(&Info, sizeof(FSquadMemberInfo));		// zeroed once, reused for every member (only the fields below change)
	TArray<FSquadMemberInfo> Members;

	GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem, 3323)
	for( BYTE byIndex = 0; byIndex < byCount; byIndex++ )
	{
		const ANSICHAR* szSquadName;
		const ANSICHAR* szName;
		WORD wLevel;
		BYTE byIsLeader;
		INT nPublicIP;
		WORD wPublicPort;
		INT nPrivateIP;
		WORD wPrivatePort;
		BYTE byRank;
		pData = HuxleyUnpack(pData, "sdbbswbbbdwdwd", &szSquadName, &Info.SquadMemberPID, &byRank, &Info.SquadMemberStyle,
			&szName, &wLevel, &byIsLeader, &Info.SquadMemberIndex, &Info.SquadMemberMapIndex,
			&nPublicIP, &wPublicPort, &nPrivateIP, &wPrivatePort, &Info.SquadMemberOwnerPing);

		Info.SquadName = ANSI_TO_TCHAR(szSquadName);
		Info.SquadMemberTribe = Info.SquadMemberIndex / 5 + 1;		// species TypeIndex 1/6/11/16 -> ETribeType 1..4
		Info.SquadMemberRank = byRank;
		Info.SquadMemberName = ANSI_TO_TCHAR(szName);
		Info.SquadMemberLevel = (INT)(SHORT)wLevel;
		Info.SquadMemberIsLeader = byIsLeader & 1;
		Info.SquadMemberHasLeaderLicense = 1;				// not on the wire: forced on (OR 2 at +0x50)
		Members.AddItem(Info);

		INT nOwnPID = pSubsystem->eventGetPlayerPID();
		if( nOwnPID != Info.SquadMemberPID )
		{
			if( byIsLeader )					// raw byte, not masked
			{
				P2PSocket_AddPingClient(pSocket, Info.SquadMemberPID, nPublicIP, wPublicPort, nPrivateIP, wPrivatePort, 1, 0, 0);
			}
		}
	}

	pSubsystem->eventOnSquadMemberList(Members);
}

/*-----------------------------------------------------------------------------
	Looking-for-squad list (opcode 110)
-----------------------------------------------------------------------------*/

// 0x11134D60  opcode 110  "bbb" = page direction, current page, total pages; only when the direction byte == 1: "b" count, then
// count x "dsbbb" = PID, name, level (read and DROPPED: no FLFSInfo field), level class, combat style.
void OnLFSList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem, 3527)
	if( !HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcLFSList") )
	{
		return;
	}

	TArray<FLFSInfo> Entries;
	BYTE byPageDir, byCurPage, byTotPage;
	BYTE* pData = HuxleyUnpack(byData, "bbb", &byPageDir, &byCurPage, &byTotPage);
	if( byPageDir == 1 )
	{
		BYTE byCount;
		pData = HuxleyUnpack(pData, "b", &byCount);
		FLFSInfo Info;
		appMemzero(&Info, sizeof(FLFSInfo));
		for( INT i = 0; i < byCount; i++ )
		{
			INT nPID;
			const ANSICHAR* szName;
			BYTE byLevel;
			BYTE byLevelClass;
			BYTE byCombatStyle;
			pData = HuxleyUnpack(pData, "dsbbb", &nPID, &szName, &byLevel, &byLevelClass, &byCombatStyle);
			Info.LFSIndex = nPID;
			Info.LFSName = ANSI_TO_TCHAR(szName);
			Info.LFSCombatStyle = byCombatStyle;
			Info.LFSLevelClass = byLevelClass;
			Entries.AddItem(Info);
		}
		pSubsystem->eventOnLFSList(byPageDir, byCurPage, byTotPage, Entries);
	}
	else
	{
		pSubsystem->eventOnLFSList(byPageDir, byCurPage, byTotPage, Entries);
	}
}

/*-----------------------------------------------------------------------------
	Auction lists (opcodes 161 and 162)
-----------------------------------------------------------------------------*/

// ProcAuctionList (161) and ProcAuctionMyList (162) are two identical exe functions except for the check(pSubsystem) line
// number (5198 / 5236).  "bbb" = page direction, current page, total pages; only when the direction byte == 1:
// "b" count, then count x "dddddbsdb" = auction index, seller PID, item id, count, price, remaining time, seller name, tune-up,
// item state ("Reversion").  OnAuctionList is ALWAYS raised, and its byAnswer argument is the constant 0 (the direction byte is
// only used for the == 1 test; no state / world guard).

// 0x11135030  opcode 161
void ProcAuctionList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byPageDir, byCurPage, byTotPage;
	BYTE* pData = HuxleyUnpack(byData, "bbb", &byPageDir, &byCurPage, &byTotPage);
	TArray<FAuctionItemInfo> Items;
	if( byPageDir == 1 )
	{
		BYTE byCount;
		pData = HuxleyUnpack(pData, "b", &byCount);
		for( INT i = 0; i < byCount; i++ )
		{
			FAuctionItemInfo Item;
			appMemzero(&Item, sizeof(FAuctionItemInfo));
			INT nAuctionIndex, nSellerID, nItemID, nCount, nPrice, nTuneUp;
			BYTE byRemainTime, byReversion;
			const ANSICHAR* szSeller;
			pData = HuxleyUnpack(pData, "dddddbsdb", &nAuctionIndex, &nSellerID, &nItemID, &nCount, &nPrice, &byRemainTime,
				&szSeller, &nTuneUp, &byReversion);
			Item.AuctionIndex = nAuctionIndex;
			Item.SellerID = nSellerID;
			Item.ItemId = nItemID;
			Item.Count = nCount;
			Item.TuneUp = nTuneUp;
			Item.Price = nPrice;
			Item.Seller = ANSI_TO_TCHAR(szSeller);
			Item.RemainTime = byRemainTime;
			Item.Reversion = byReversion;
			Items.AddItem(Item);
		}
	}
	GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem, 5198)
	pSubsystem->eventOnAuctionList(0, byCurPage, byTotPage, Items);	// 0x11133870
}

// 0x11135330  opcode 162  (same body as 161, check line 5236)
void ProcAuctionMyList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byPageDir, byCurPage, byTotPage;
	BYTE* pData = HuxleyUnpack(byData, "bbb", &byPageDir, &byCurPage, &byTotPage);
	TArray<FAuctionItemInfo> Items;
	if( byPageDir == 1 )
	{
		BYTE byCount;
		pData = HuxleyUnpack(pData, "b", &byCount);
		for( INT i = 0; i < byCount; i++ )
		{
			FAuctionItemInfo Item;
			appMemzero(&Item, sizeof(FAuctionItemInfo));
			INT nAuctionIndex, nSellerID, nItemID, nCount, nPrice, nTuneUp;
			BYTE byRemainTime, byReversion;
			const ANSICHAR* szSeller;
			pData = HuxleyUnpack(pData, "dddddbsdb", &nAuctionIndex, &nSellerID, &nItemID, &nCount, &nPrice, &byRemainTime,
				&szSeller, &nTuneUp, &byReversion);
			Item.AuctionIndex = nAuctionIndex;
			Item.SellerID = nSellerID;
			Item.ItemId = nItemID;
			Item.Count = nCount;
			Item.TuneUp = nTuneUp;
			Item.Price = nPrice;
			Item.Seller = ANSI_TO_TCHAR(szSeller);
			Item.RemainTime = byRemainTime;
			Item.Reversion = byReversion;
			Items.AddItem(Item);
		}
	}
	GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem, 5236)
	pSubsystem->eventOnAuctionList(0, byCurPage, byTotPage, Items);	// 0x11133870
}

/*-----------------------------------------------------------------------------
	Clan / friend / transmit / block lists (opcodes 181, 160, 199, 209)
-----------------------------------------------------------------------------*/

// 0x11135630  opcode 181  "b" result; only result 13 carries data: "b" count, then count x "dsbbbbbbdbbd" = PID, name, level, tribe,
// style, grade, login, map state, map index (INT!), veteran, ranking, medal point.  Every result raises OnClanMember(result, list)
// (empty list unless 13).
void ProcClanMember(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem, 5510)
	if( !HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcClanMember") )
	{
		return;
	}

	BYTE byResult;
	BYTE* pData = HuxleyUnpack(byData, "b", &byResult);
	TArray<FClanMemberInfo> Members;
	if( byResult == 13 )
	{
		BYTE byCount = 0;
		pData = HuxleyUnpack(pData, "b", &byCount);
		for( INT i = 0; i < byCount; i++ )
		{
			INT nPID;
			const ANSICHAR* szName;
			BYTE byLevel, byTribe, byStyle, byGrade, byLogin, byMapState, byVeteran, byRanking;
			INT nMapIndex;
			INT nMedalPoint;
			pData = HuxleyUnpack(pData, "dsbbbbbbdbbd", &nPID, &szName, &byLevel, &byTribe, &byStyle, &byGrade, &byLogin,
				&byMapState, &nMapIndex, &byVeteran, &byRanking, &nMedalPoint);

			FClanMemberInfo Info;
			appMemzero(&Info, sizeof(FClanMemberInfo));
			Info.MemberPID = nPID;
			Info.MemberName = ANSI_TO_TCHAR(szName);
			Info.MemberGrade = byGrade;
			Info.MemberLevel = byLevel;
			Info.MemberStyle = byStyle;
			Info.MemberTribe = byTribe;
			Info.MemberVeteran = byVeteran;
			Info.MemberLogin = byLogin;
			Info.MemberMapState = byMapState;
			Info.MemberMapIndex = (BYTE)nMapIndex;
			Info.MemberRanking = byRanking;
			Info.MemberMedalPoint = nMedalPoint;
			Members.AddItem(Info);
		}
		GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem2, 5561)
		pSubsystem2->eventOnClanMember(byResult, Members);
	}
	else
	{
		GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem2, 5566)
		pSubsystem2->eventOnClanMember(byResult, Members);
	}
}

// 0x11135A70  opcode 160  "b" result; only result 5 carries data: "b" count, then count x "bdsbbbb" = login, PID, name, level,
// style, species, relation code.  Every result raises OnFriendList(result, list).
void ProcFriendList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem, 5765)
	if( !HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcFriendList") )
	{
		return;
	}

	BYTE byResult;
	BYTE* pData = HuxleyUnpack(byData, "b", &byResult);
	TArray<FFriendMemberInfo> Members;
	if( byResult == 5 )
	{
		BYTE byCount = 0;
		pData = HuxleyUnpack(pData, "b", &byCount);
		for( INT i = 0; i < byCount; i++ )
		{
			BYTE byLogin;
			INT nPID;
			const ANSICHAR* szName;
			BYTE byLevel, byStyle, bySpecies, byRelation;
			pData = HuxleyUnpack(pData, "bdsbbbb", &byLogin, &nPID, &szName, &byLevel, &byStyle, &bySpecies, &byRelation);

			FFriendMemberInfo Info;
			appMemzero(&Info, sizeof(FFriendMemberInfo));
			Info.MemberPID = nPID;
			Info.MemberName = ANSI_TO_TCHAR(szName);
			Info.MemberLevel = byLevel;
			Info.MemberLogin = byLogin;
			Info.MemberStyle = byStyle;
			Info.MemberSpecies = bySpecies;
			Info.MemberRelationCode = byRelation;
			Members.AddItem(Info);
		}
		GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem2, 5803)
		pSubsystem2->eventOnFriendList(byResult, Members);
	}
	else
	{
		GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem2, 5808)
		pSubsystem2->eventOnFriendList(byResult, Members);
	}
}

// 0x11135E50  opcode 199  "bbbb" = page direction, current page, total pages, entry count (always present); the entries are only
// parsed when the direction byte is NON-ZERO (not "== 1" as in the squad / LFS lists): count x "dbssb" = serial, type, from,
// title, read flag.  Always raises OnTransmitList(direction, page, pages, list).
void ProcTransmitList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem, 5904)
	if( !HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcTransmitList") )
	{
		return;
	}

	TArray<FTransmitInfo> Entries;
	BYTE byPageDir, byCurPage, byTotPage, byCount;
	BYTE* pData = HuxleyUnpack(byData, "bbbb", &byPageDir, &byCurPage, &byTotPage, &byCount);
	if( byPageDir )
	{
		FTransmitInfo Info;
		appMemzero(&Info, sizeof(FTransmitInfo));		// zeroed once, reused for every entry
		for( INT i = 0; i < byCount; i++ )
		{
			INT nSerial;
			BYTE byType;
			const ANSICHAR* szFrom;
			const ANSICHAR* szTitle;
			BYTE byRead;
			pData = HuxleyUnpack(pData, "dbssb", &nSerial, &byType, &szFrom, &szTitle, &byRead);
			Info.dwSerial = nSerial;
			Info.byType = byType;
			Info.strFrom = ANSI_TO_TCHAR(szFrom);
			Info.strTitle = ANSI_TO_TCHAR(szTitle);
			Info.bRead = byRead & 1;
			Entries.AddItem(Info);
		}
	}
	pSubsystem->eventOnTransmitList(byPageDir, byCurPage, byTotPage, Entries);
}

// 0x111361A0  opcode 209  "b" result; only result 0 carries data: "b" count, then count x "dsbbb" = PID, name, level, style, tribe.
// Every result raises OnBlockPlayerList(result, list).
void ProcBlockPlayerList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem, 6152)
	if( !HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcBlockPlayerList") )
	{
		return;
	}

	BYTE byResult;
	BYTE* pData = HuxleyUnpack(byData, "b", &byResult);
	TArray<F_BlockPlayerInfo_> Players;
	if( byResult == 0 )
	{
		BYTE byCount;
		pData = HuxleyUnpack(pData, "b", &byCount);
		for( INT i = 0; i < byCount; i++ )
		{
			INT nPID;
			const ANSICHAR* szName;
			BYTE byLevel, byStyle, byTribe;
			pData = HuxleyUnpack(pData, "dsbbb", &nPID, &szName, &byLevel, &byStyle, &byTribe);

			F_BlockPlayerInfo_ Info;
			appMemzero(&Info, sizeof(F_BlockPlayerInfo_));
			Info.nPID = nPID;
			Info.strName = ANSI_TO_TCHAR(szName);
			Info.byLevel = byLevel;
			Info.byStyle = byStyle;
			Info.byTribe = byTribe;
			Players.AddItem(Info);
		}
	}
	pSubsystem->eventOnBlockPlayerList(byResult, Players);
}

/*-----------------------------------------------------------------------------
	Pay item / cash shop (opcode 227)
-----------------------------------------------------------------------------*/

// 0x11136440  opcode 227  "bb" = request type (PayItemRequest), result code ("piem"); the rest depends on the request:
//   type 0  (CashInfo)      result 7  : "d" cash            -> OnCashInfo(result, cash);          other results -> OnCashInfo(result, 0)
//   type 1  (Buy)           result 11 : "d" products left   -> OnBuyPayItem(result, left);         other results -> (result, 0)
//   type 2  (Present)       result 28 : "dd" limited cash, products left -> OnPresentPayItem(result, "", limited, left)
//                           result 29 : "s" sender name     -> OnPresentPayItem(result, name, 0, 0)
//                           other     : nothing more        -> OnPresentPayItem(result, "", 0, 0)
//   type 3  (QueryStorage)  result 13 : "bbbd" row count, page, total pages, total count, then rows "ssdddddfbb" -> OnQueryStorage
//                           other     : empty list           -> OnQueryStorage(result, 0, 0, 0, {})
//   type 7  (UseItem)       result 18 : "ddddb" item id, product seq, storage seq, storage item seq, property count, then
//                           count x "dd" property seq, value -> OnUsePayItem(result, F_STUsePayItemRet_); other -> empty struct
//   type 10 (Version)       result 32 : "ddd" zone, year, year id -> OnShopVersionInfo(result, F_ShopVersionInfo_); other: no event
//   type 17 (CanIOpenShop)  result 33 : OnCanIOpenInGameShop(result); other: no event
//   any other type: ignored.
// Only processed in MMO_STATE_CITY with a WorldInfo.
void ProcPayItem(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	GET_HUXLEY_SUBSYSTEM_CHECKED(pSubsystem, 6484)
	if( !HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcPayItem") )
	{
		return;
	}

	BYTE byType;
	BYTE byPiem;
	BYTE* pData = HuxleyUnpack(byData, "bb", &byType, &byPiem);
	switch( byType )
	{
	case 0:
		if( byPiem == 7 )
		{
			INT nCash;
			HuxleyUnpack(pData, "d", &nCash);
			GET_HUXLEY_SUBSYSTEM_CHECKED(pSub, 6498)
			pSub->eventOnCashInfo(byPiem, nCash);			// 0x1110B4B0
		}
		else
		{
			GET_HUXLEY_SUBSYSTEM_CHECKED(pSub, 6502)
			pSub->eventOnCashInfo(byPiem, 0);
		}
		return;
	case 1:
		if( byPiem == 11 )
		{
			INT nLeftProductCount;
			HuxleyUnpack(pData, "d", &nLeftProductCount);
			GET_HUXLEY_SUBSYSTEM_CHECKED(pSub, 6511)
			pSub->eventOnBuyPayItem(byPiem, nLeftProductCount);	// 0x1110B460
		}
		else
		{
			GET_HUXLEY_SUBSYSTEM_CHECKED(pSub, 6515)
			pSub->eventOnBuyPayItem(byPiem, 0);
		}
		return;
	case 2:
		if( byPiem == 28 )
		{
			INT nLimitedCash, nLeftProductCount;
			HuxleyUnpack(pData, "dd", &nLimitedCash, &nLeftProductCount);
			FString szSenderName(ANSI_TO_TCHAR(""));
			GET_HUXLEY_SUBSYSTEM_CHECKED(pSub, 6527)
			pSub->eventOnPresentPayItem(byPiem, szSenderName, nLimitedCash, nLeftProductCount);	// 0x111227C0
		}
		else if( byPiem == 29 )
		{
			const ANSICHAR* szSender;
			HuxleyUnpack(pData, "s", &szSender);
			FString szSenderName(ANSI_TO_TCHAR(szSender));
			GET_HUXLEY_SUBSYSTEM_CHECKED(pSub, 6536)
			pSub->eventOnPresentPayItem(byPiem, szSenderName, 0, 0);
		}
		else
		{
			FString szSenderName(ANSI_TO_TCHAR(""));
			GET_HUXLEY_SUBSYSTEM_CHECKED(pSub, 6542)
			pSub->eventOnPresentPayItem(byPiem, szSenderName, 0, 0);
		}
		return;
	case 3:
		if( byPiem == 13 )
		{
			BYTE byCount = 0;
			BYTE byNowPage = 0;
			BYTE byTotalPage = 0;
			INT nTotalCount = 0;
			pData = HuxleyUnpack(pData, "bbbd", &byCount, &byNowPage, &byTotalPage, &nTotalCount);
			TArray<F_STStorage_> Storage;
			// QUIRK: the two trailing 'b' fields are unpacked into INT locals whose upper 3 bytes are never written in the exe; the
			// Query Storage log line below prints those whole INTs. On retail's stack those bytes are zero (it logs "... 0 67" for
			// RelationType 0 / ItemType 67), so they start at 0 here. The stored struct fields only take the low byte.
			INT nRelationType = 0;
			INT nItemType = 0;
			for( INT i = 0; i < byCount; i++ )
			{
				const ANSICHAR* szCashName;
				const ANSICHAR* szSendAccountID;
				INT nSeq, nItemSeq, nGroupCode, nShareFlag, nProductSeq;
				FLOAT fCashPoint;
				pData = HuxleyUnpack(pData, "ssdddddfbb", &szCashName, &szSendAccountID, &nSeq, &nItemSeq, &nGroupCode,
					&nShareFlag, &nProductSeq, &fCashPoint, (BYTE*)&nRelationType, (BYTE*)&nItemType);

				F_STStorage_ Row;
				appMemzero(&Row, sizeof(F_STStorage_));		// 0x1111DC00
				Row.nSeq = nSeq;
				Row.nItemSeq = nItemSeq;
				Row.nGroupCode = nGroupCode;
				Row.nShareFlag = nShareFlag;
				Row.nProductSeq = nProductSeq;
				Row.fCashPoint = fCashPoint;
				Row.strCashName = ANSI_TO_TCHAR(szCashName);
				Row.strSendAccountID = ANSI_TO_TCHAR(szSendAccountID);
				Row.byItemType = (BYTE)nItemType;
				Row.byRelationType = (BYTE)nRelationType;
				GLog->Logf(TEXT("Query Storage : %s %s %d %d %d %d %d %d %d %d "), ANSI_TO_TCHAR(szCashName), ANSI_TO_TCHAR(szSendAccountID),
					nSeq, nItemSeq, nGroupCode, nShareFlag, nProductSeq, (INT)fCashPoint, nRelationType, nItemType);	// 0x11109310
				Storage.AddItem(Row);
			}
			GET_HUXLEY_SUBSYSTEM_CHECKED(pSub, 6597)
			pSub->eventOnQueryStorage(byPiem, byNowPage, byTotalPage, nTotalCount, Storage);		// 0x11133B10
		}
		else
		{
			TArray<F_STStorage_> Storage;
			GET_HUXLEY_SUBSYSTEM_CHECKED(pSub, 6604)
			pSub->eventOnQueryStorage(byPiem, 0, 0, 0, Storage);
		}
		return;
	case 7:
		if( byPiem == 18 )
		{
			F_STUsePayItemRet_ Ret;
			appMemzero(&Ret, sizeof(F_STUsePayItemRet_));
			BYTE byCount = 0;
			pData = HuxleyUnpack(pData, "ddddb", &Ret.nItemID, &Ret.nProductSeq, &Ret.nStorageSeq, &Ret.nStorageItemSeq, &byCount);
			for( INT i = 0; i < byCount; i++ )
			{
				F_STItemProperty_ Property;
				pData = HuxleyUnpack(pData, "dd", &Property.nPropertySeq, &Property.nValue);
				Ret.arItemProperty.AddItem(Property);
			}
			GET_HUXLEY_SUBSYSTEM_CHECKED(pSub, 6648)
			pSub->eventOnUsePayItem(byPiem, Ret);			// 0x11132260 (struct passed by value)
		}
		else
		{
			F_STUsePayItemRet_ Ret;
			appMemzero(&Ret, sizeof(F_STUsePayItemRet_));
			GET_HUXLEY_SUBSYSTEM_CHECKED(pSub, 6653)
			pSub->eventOnUsePayItem(byPiem, Ret);
		}
		return;
	case 10:
		if( byPiem == 32 )
		{
			F_ShopVersionInfo_ Version;
			HuxleyUnpack(pData, "ddd", &Version.nZone, &Version.nYear, &Version.nYearID);
			GET_HUXLEY_SUBSYSTEM_CHECKED(pSub, 6672)
			pSub->eventOnShopVersionInfo(byPiem, Version);		// 0x1110B400
		}
		return;
	case 17:
		if( byPiem == 33 )
		{
			GET_HUXLEY_SUBSYSTEM_CHECKED(pSub, 6679)
			pSub->eventOnCanIOpenInGameShop(byPiem);		// 0x1110B3C0
		}
		return;
	default:
		return;
	}
}
