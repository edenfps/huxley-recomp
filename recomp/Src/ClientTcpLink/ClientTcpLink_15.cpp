// ClientTcpLink_15.cpp - clienttcplink.cpp reconstruction, slice 15 (idx 851-868, 0x11131170 - 0x11133BC0).
// 18 functions: 5 server->client packet handlers (ops 12, 130, 132, 155, 200), 12 generated UHuxleySubsystem::eventOnXxx
// wrappers and one generated TArray<F_PlayerInfo_>::operator=. Only the five handlers are source; the 13 generated
// functions are listed in ClientTcpLink_15.NOTES.md.
// The exe has no names for four of the handlers (IDB: OnCreatePlayer only). Names: OnP2PCreateSimul (log "[P2P] Create
// Simul.", sibling of slice 09's OnP2PJoinSimul), ProcJoinSimulRoom (the server's JoinRoom.cs calls it that),
// ProcSimulRoomList and ProcTransmitContent (their own log strings).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "ClientTcpLink_05.types.h"
#include "ClientTcpLink_12.types.h"
#include "../MMOPermission/MMOPermission_01.types.h"	// authoritative CMMOPermission (the stand-in below is then skipped by its guard)
#include "ClientTcpLink_15.types.h"

#define GET_HUXLEY_SUBSYSTEM()  ((UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem())

// _Player_.nUserStatus values (HuxleyPlayerWrapper.uc consts; not in the generated header). 1 and 90 are proven by the exe
// (the F_Player_ ctor call passes 1; op155 forces 90 when its trailing flag byte is set; 0x11195340 emits "Spectator=1" at 90).
#define HX_USERSTATUS_NORMAL     1
#define HX_USERSTATUS_SPECTATOR  90

// ---- stand-ins for generated struct constructors (the header only has them under RECOMP_STRUCTCPPTEXT) ----

// 0x1112ADF0: F_PlayerInfo_::F_PlayerInfo_() = F_Player_() (Init(0, "", -1, USERSTATUS_NORMAL, 0, 0, 0, 0)), F_Custom_() (the
// 100/100/0/... defaults), F_CharInfo_(), F_PointInfo_(), F_PlayerProperty_() (all zero).
static void HuxleyConstructPlayerInfo(F_PlayerInfo_& Info)
{
	appMemzero(&Info, sizeof(Info));
	Info.stPlayer.nIndex = -1;
	Info.stPlayer.nUserStatus = HX_USERSTATUS_NORMAL;
	static const BYTE DefaultCustom[25] = { 0,0,0, 100,100,0, 100,100,100,100, 100,100,100, 100,100, 100,100, 100,100,100,0, 0,0,0,0 };
	appMemcpy(&Info.stCustom, DefaultCustom, sizeof(Info.stCustom));
}

// 0x11122080: F_Player_::F_Player_(nPID, strName, nIndex, nUserStatus, nMoney, fDelRemainTime, nClanMark, nQT, byPCRoomValid)
// = Init(): the nine assignments listed in HuxleyPlayerWrapper.uc. The rest of the struct is left as constructed (empty arrays,
// empty clan name; byClanRank / nMedalMaxCount are not initialised by the exe, we zero them).
static void HuxleyConstructPlayer(F_Player_& Player, INT nPID, const FString& strName, INT nIndex, INT nUserStatus, INT nMoney,
	FLOAT fDelRemainTime, INT nClanMark, INT nQT, BYTE byPCRoomValid)
{
	appMemzero(&Player, sizeof(Player));
	Player.nPID = nPID;
	Player.strName = strName;
	Player.nIndex = nIndex;
	Player.nUserStatus = nUserStatus;
	Player.nMoney = nMoney;
	Player.fDelRemainTime = fDelRemainTime;
	Player.nClanMark = nClanMark;
	Player.nQT = nQT;
	Player.byPCRoomValid = byPCRoomValid;
}

/*-----------------------------------------------------------------------------
	OnCreatePlayer - server opcode 12 (IDB name)
-----------------------------------------------------------------------------*/

// 0x111326E0 [server->client opcode 12]  "b" Answer; if 0: "dsbdwbbdmm" = PID, Name, Index, Money, Level (WORD), Style, Rank, QT,
// 25-byte custom block, five 12-byte armor records (cell byte + 3 pad, item id, General3).
// Server CreatePlayer: agrees. Builds the _PlayerInfo_ the script event receives. With a non-zero Answer the descriptor is a
// default-constructed one. Exe quirks: Level is sign-extended from the WORD; Index 0xFF becomes -1 (SHIBYTE); stCharInfo.byJob,
// nLunaritesFuel, nNick and nTitle are copied from uninitialised stack (we use 0); the packed pad byte of every armor
// FGenericItem (offset 11) is uninitialised stack too (we use 0). None of those reach the server.
void OnCreatePlayer(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer = 0;
	BYTE* pData = HuxleyUnpack(byData, "b", &byAnswer);

	F_PlayerInfo_ Info;
	HuxleyConstructPlayerInfo(Info);

	if( byAnswer == 0 )
	{
		INT   nPID = 0;
		const ANSICHAR* szName = "";
		BYTE  byIndex = 0xFF;
		INT   nMoney = 0;
		SWORD swLevel = 0;
		BYTE  byStyle = 0, byRank = 0;
		INT   nQT = 0;
		const BYTE* pCustom = NULL;
		const BYTE* pArmor = NULL;
		HuxleyUnpack(pData, "dsbdwbbdmm", &nPID, &szName, &byIndex, &nMoney, &swLevel, &byStyle, &byRank, &nQT,
			&pCustom, (INT)25, &pArmor, (INT)60);

		F_Player_ Player;
		HuxleyConstructPlayer(Player, nPID, FString(ANSI_TO_TCHAR(szName)), (INT)(SBYTE)byIndex, HX_USERSTATUS_NORMAL, nMoney,
			0.0f, 0, nQT, 0);
		Info.stPlayer = Player;

		appMemcpy(&Info.stCustom, pCustom, sizeof(F_Custom_));	// F_Custom_(LPCUSTOM) then a 25-byte copy; the wire block has the same layout
		Info.stCharInfo.nLevel = (INT)swLevel;
		Info.stCharInfo.byStyle = byStyle;
		Info.stCharInfo.byRank = byRank;
		Info.stCharInfo.byJob = 0;				// uninitialised stack in the exe
		Info.stCharInfo.nLunaritesFuel = 0;		// uninitialised stack in the exe
		Info.stCharInfo.nNick = 0;				// uninitialised stack in the exe
		Info.stCharInfo.nTitle = 0;				// uninitialised stack in the exe

		for( INT i = 0; i < 60; i += 12 )
		{
			FGenericItem Item;
			appMemzero(&Item, sizeof(Item));
			Item.nItemID = *(const INT*)(pArmor + i + 4);
			Item.bInventoryIndex = 4;			// the equipped-armor bank
			Item.bInventoryCell = pArmor[i];
			Item.nGeneral3 = *(const INT*)(pArmor + i + 8);
			Info.stPlayer.ArmorList.AddItem(Item);
		}
	}

	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:1415
	pSubsystem->eventOnCreatePlayer((INT)byAnswer, Info);	// 0x11132340
}

/*-----------------------------------------------------------------------------
	Simulation Center (skirmish) room traffic - server opcodes 130, 132, 155
-----------------------------------------------------------------------------*/

// 0x11133140 [server->client opcode 130, log name ProcSimulRoomList]  "b" Result; if 0: "b" ListType, then by type:
//   0xFE / 0xFF  no room body -> OnJoinChannel(0, (signed char)ListType, empty)
//   0            one room row "bssdbbbbbbbbbbbb" -> OnJoinChannel(0, 0, [room])
//   1            "list delete" - logged as unsupported, no event
//   other        ignored
// A non-zero Result raises OnJoinChannel(Result, -2, empty).
// Server JoinChannel (op130): agrees for Result != 0 and for the 0xFE empty marker; the exe's type-0 room row is never sent
// by the server (the room list arrives through op145 CreateRoomBC instead).
void ProcSimulRoomList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	TArray<FSCRoomInfo> Rooms;
	BYTE byResult = 0;
	BYTE* pData = HuxleyUnpack(byData, "b", &byResult);
	GLog->Logf(TEXT("ProcSimulRoomList Result(%d)"), (INT)byResult);

	if( byResult )
	{
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);	// ClientTcpLink.cpp:4983
		pSubsystem->eventOnJoinChannel(byResult, -2, Rooms);	// 0x11132500
	}
	else
	{
		BYTE byListType = 0;
		pData = HuxleyUnpack(pData, "b", &byListType);
		switch( byListType )
		{
		case 0xFE:
		case 0xFF:
			{
				UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
				check(pSubsystem);	// ClientTcpLink.cpp:4994
				pSubsystem->eventOnJoinChannel(0, (INT)(SBYTE)byListType, Rooms);
			}
			break;
		case 0:
			{
				FSCRoomInfo Room;
				appMemzero(&Room, sizeof(Room));
				Room.strPassword = TEXT("");

				BYTE  byRoomID = 0;
				const ANSICHAR* szRoomName = NULL;
				const ANSICHAR* szOwner = NULL;
				INT   nMap = 0;
				BYTE  byGameType = 0, byMaxPlayers = 0, byCurrPlayers = 0, bySapiPlayers = 0, byAlterPlayers = 0, byGameState = 0;
				BYTE  byIsPublic = 0, byOwnerComputerLevel = 0;
				BYTE  byUnused = 0;			// 13th field: parsed into BYTE2 of a local and never read again
				BYTE  byLimitClass = 0, byLevelAverage = 0;
				BYTE  byOwnerPing = 4;		// the exe pre-sets the word at (+1) to 4; the parse overwrites it
				HuxleyUnpack(pData, "bssdbbbbbbbbbbbb", &byRoomID, &szRoomName, &szOwner, &nMap, &byGameType, &byMaxPlayers,
					&byCurrPlayers, &bySapiPlayers, &byAlterPlayers, &byGameState, &byIsPublic, &byOwnerComputerLevel,
					&byUnused, &byLimitClass, &byLevelAverage, &byOwnerPing);

				Room.nRoomID = byRoomID;
				Room.strRoomName = ANSI_TO_TCHAR(szRoomName);
				Room.strOwner = ANSI_TO_TCHAR(szOwner);
				Room.nMap = nMap;
				Room.byGameType = byGameType;
				Room.byMaxPlayerCount = byMaxPlayers;
				Room.byCurrPlayerCount = byCurrPlayers;
				Room.bySapiPlayerCount = bySapiPlayers;
				Room.byAlterPlayerCount = byAlterPlayers;
				Room.byGameState = byGameState;
				Room.bIsPublic = byIsPublic & 1;
				Room.byOwnerComputerLevel = byOwnerComputerLevel;
				Room.byLimitClass = byLimitClass;
				Room.byLevelAverage = byLevelAverage;
				Room.nOwnerPing = byOwnerPing;
				Rooms.AddItem(Room);

				UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
				check(pSubsystem);	// ClientTcpLink.cpp:5034
				pSubsystem->eventOnJoinChannel(0, (INT)(SBYTE)byListType, Rooms);
			}
			break;
		case 1:
			GLog->Logf(TEXT("ProcSimulRoomList. Not support list delete type!"));
			break;
		default:
			break;
		}
	}
}

// 0x11132A40 [server->client opcode 132, name ProcJoinSimulRoom]
//   "bbb" = Result, PlayerCount, ChoiceTribe
//   Result != 0: OnJoinRoom(Result, zeroed room, empty players)
//   Result == 0: "bssdbbbwbbbb" room (ID, Name, Owner, Map, GameType, MaxPlayers, GoalTime, GoalScore(WORD), IsPublic,
//                RemainTime, GameState, LimitClass), then PlayerCount x "dsbbbbbbbbdwdwbd" = PID, Name, Level, Style, Rank,
//                SquadID, Species, State, FullConn, Spectator, PublicIP, PublicPort, PrivateIP, PrivatePort, IsMyInfo, ClanMark
//                -> OnJoinRoom(0, room, players)
// Side effects (result 0 only): the P2P socket's PingClient list is cleared first (GetHuxleyP2PSharedState()->ReservedSocket),
// then a PingClient (type 1, keyed by PID) is added for the player whose name equals the room's owner name (case-insensitive)
// unless that PID is the local player. The socket may be NULL (no PingClient calls then).
// Server JoinRoom: agrees (field order, widths, the trailing room/clan fields). The server's third "header" byte lands in
// bChoiceTribe, the byte before ClanMark is IsMyInfo (we send 0), FullConn doubles as the PingClient's CanListener flag.
void ProcJoinSimulRoom(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT  nResult = 0;
	INT  nPlayerCount = 0;
	BYTE byChoiceTribe = 0;
	BYTE* pData = HuxleyUnpack(byData, "bbb", &nResult, &nPlayerCount, &byChoiceTribe);

	TArray<FSCPlayerInfo> Players;
	FSCRoomInfo RoomInfo;
	appMemzero(&RoomInfo, sizeof(RoomInfo));

	if( nResult )
	{
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);	// ClientTcpLink.cpp:4692
		pSubsystem->eventOnJoinRoom((BYTE)nResult, RoomInfo, Players);	// 0x11132410
	}
	else
	{
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);	// ClientTcpLink.cpp:4696

		FSocket* Socket = GetHuxleyP2PSharedState()->ReservedSocket;
		if( Socket )
		{
			P2PSocket_ClearPingClients(Socket);	// 0x111D5860
		}

		BYTE  byIsPublic = 0;
		const ANSICHAR* szRoomName = NULL;
		const ANSICHAR* szOwner = NULL;
		INT   nMap = 0;
		BYTE  byGameType = 0, byMaxPlayers = 0, byGoalTime = 0;
		WORD  wGoalScore = 0;
		BYTE  byRemainTime = 0, byGameState = 0, byLimitClass = 0;
		INT   nRoomID = 0;
		pData = HuxleyUnpack(pData, "bssdbbbwbbbb", &nRoomID, &szRoomName, &szOwner, &nMap, &byGameType, &byMaxPlayers,
			&byGoalTime, &wGoalScore, &byIsPublic, &byRemainTime, &byGameState, &byLimitClass);
		RoomInfo.nRoomID = nRoomID & 0xFF;		// 'b' into a zeroed INT
		RoomInfo.strRoomName = ANSI_TO_TCHAR(szRoomName);
		RoomInfo.strOwner = ANSI_TO_TCHAR(szOwner);
		RoomInfo.nMap = nMap;
		RoomInfo.byGameType = byGameType;
		RoomInfo.byMaxPlayerCount = byMaxPlayers;
		RoomInfo.byGoalTime = byGoalTime;
		RoomInfo.nGoalScore = wGoalScore;
		RoomInfo.bIsPublic = byIsPublic & 1;
		RoomInfo.byRemainTime = byRemainTime;
		RoomInfo.byGameState = byGameState;
		RoomInfo.byLimitClass = byLimitClass;
		RoomInfo.bChoiceTribe = byChoiceTribe & 1;

		INT nFullConn = 4;
		BYTE bySpectator = 0;
		INT nPublicIP = 0, nPrivateIP = 0;
		WORD wPublicPort = 0, wPrivatePort = 0;
		INT nIsMyInfo = 0;
		for( INT nPlayer = 0; nPlayer < nPlayerCount; nPlayer++ )
		{
			FSCPlayerInfo Player;
			appMemzero(&Player, sizeof(Player));
			const ANSICHAR* szPlayerName = NULL;
			BYTE byLevel = 0, byStyle = 0, byRank = 0, bySquadID = 0, bySpecies = 0, byState = 0;
			pData = HuxleyUnpack(pData, "dsbbbbbbbbdwdwbd", &Player.nPlayerID, &szPlayerName, &byLevel, &byStyle, &byRank,
				&bySquadID, &bySpecies, &byState, &nFullConn, &bySpectator, &nPublicIP, &wPublicPort, &nPrivateIP,
				&wPrivatePort, &nIsMyInfo, &Player.nClanMark);
			Player.nLevel = byLevel;
			Player.byStyle = byStyle;
			Player.byRank = byRank;
			Player.nSquadID = bySquadID;
			Player.bySpecies = bySpecies;
			Player.byState = byState;
			Player.byFullConn = (BYTE)nFullConn;
			Player.bSpectator = bySpectator & 1;
			Player.strName = ANSI_TO_TCHAR(szPlayerName);

			if( pSubsystem->eventGetPlayerPID() != Player.nPlayerID )
			{
				if( appStricmp(*Player.strName, *RoomInfo.strOwner) == 0 && Socket )
				{
					P2PSocket_AddPingClient(Socket, Player.nPlayerID, nPublicIP, wPublicPort, nPrivateIP, wPrivatePort,
						(BYTE)nFullConn, 1, nIsMyInfo);	// 0x111D8990, PingType 1
				}
			}
			Players.AddItem(Player);
		}
		pSubsystem->eventOnJoinRoom(0, RoomInfo, Players);
	}
}

// 0x11131170 [server->client opcode 155, name OnP2PCreateSimul]
//   "smbbwwbwwwdbdsbbdmmmmsbm" = Map, 16-byte key, MinPlayers (signed char), GameType, TimeLimit (WORD), GoalScore (WORD),
//   SecretRoom, three WORD scores (TeamScore0, TeamScore1, RemainingTime), then the shared room-info block (the same one op42
//   uses): RoomId/SquadUID (d), Squad/SquadLeader (b), PID, Name, Character, UserStatus, Money, 25-byte custom, 20-byte
//   char info, 8-byte points, 5 skill slots, ClanName, spectator flag (b, non-zero forces nUserStatus = 90), 8-byte property;
//   then "d"+20*n durative items, "b"+12*n personal buffs, "b"+4*n licenses, "b" byPCRoomValid, then the permission backup
//   block read by CMMOPermission::ReadBackupInfo (type byte, record), 7 BYTE per-inventory counts and sum(counts) x 32-byte items.
// Behaviour: a listen-server host asks to create its Simulation Center match. Builds the host's own permission record, stores the
// map URL (with the permission's options and data) in UHuxleyGameEngine::m_cURLData, builds the real travel URL
// ("SimulBattle=1", game-type options, TimeLimit, GoalScore, MinNetPlayers, SecretRoom, BackupTeamScore0/1, BackupRemainTime) and
// starts it as MMO state 5 (BRT) via the engine, then reports HanRepot(HANREPORT_BATTLESTART, 312).
// Server SimulationCreateMatch: format agrees. Findings: (1) the exe reads byPCRoomValid BEFORE the backup type byte, but
// SimulationPlayerState.WritePermissionBody writes backup-type/record first and a fixed 0 after it, so a restored host with
// BattleBackup (type 2 + 31 bytes) is mis-parsed (PCRoomValid = 2, type byte = first record byte); with no backup the two bytes
// are 0,0 and it works. (2) The BackupTeamScore options are printed through a signed-short Printf thunk (0x1111D630), so a score
// or remaining time above 32767 would print negative. (3) MinPlayers is a signed char all the way (also into StartSimulHost).
void OnP2PCreateSimul(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	const ANSICHAR* szMap = NULL;
	const INT* pKey16 = NULL;
	char  cMinPlayers = 0;
	BYTE  byGameType = 0;
	WORD  wTimeLimit = 0, wGoalScore = 0;
	BYTE  bySecretRoom = 0;
	WORD  wTeamScore0 = 0, wTeamScore1 = 0, wRemainTime = 0;
	INT   nRoomID = 0;
	char  cSquad = 0;
	INT   nPID = 0;
	const ANSICHAR* szName = NULL;
	BYTE  byCharacter = 0;
	BYTE  byUserStatus = 0;
	INT   nMoney = 0;
	const BYTE* pCustom = NULL;
	const BYTE* pCharInfo = NULL;
	const BYTE* pPoints = NULL;
	const BYTE* pSkillSlots = NULL;
	const ANSICHAR* szClanName = NULL;
	BYTE  bySpectator = 0;
	const BYTE* pProperty = NULL;

	BYTE* pData = HuxleyUnpack(byData, "smbbwwbwwwdbdsbbdmmmmsbm", &szMap, &pKey16, (INT)16, &cMinPlayers, &byGameType,
		&wTimeLimit, &wGoalScore, &bySecretRoom, &wTeamScore0, &wTeamScore1, &wRemainTime, &nRoomID, &cSquad, &nPID, &szName,
		&byCharacter, &byUserStatus, &nMoney, &pCustom, (INT)25, &pCharInfo, (INT)20, &pPoints, (INT)8, &pSkillSlots, (INT)5,
		&szClanName, &bySpectator, &pProperty, (INT)8);

	INT nDurativeCount = 0;
	pData = HuxleyUnpack(pData, "d", &nDurativeCount);
	const FDurativeItem* pDurative = NULL;
	if( nDurativeCount )
		pData = HuxleyUnpack(pData, "m", &pDurative, 20 * nDurativeCount);
	BYTE byBuffCount = 0;
	pData = HuxleyUnpack(pData, "b", &byBuffCount);
	const FPersonalBuff* pBuffs = NULL;
	if( byBuffCount )
		pData = HuxleyUnpack(pData, "m", &pBuffs, 12 * (INT)byBuffCount);
	BYTE byLicenseCount = 0;
	pData = HuxleyUnpack(pData, "b", &byLicenseCount);
	const INT* pLicenses = NULL;
	if( byLicenseCount )
		pData = HuxleyUnpack(pData, "m", &pLicenses, 4 * (INT)byLicenseCount);
	BYTE byPCRoomValid = 0;
	pData = HuxleyUnpack(pData, "b", &byPCRoomValid);

	GLog->Logf(TEXT("%s [P2P] Create Simul."), appTimestamp());

	// ---- the host's own player descriptor ----
	F_PlayerInfo_ Info;
	HuxleyConstructPlayerInfo(Info);
	{
		F_Player_ Player;
		HuxleyConstructPlayer(Player, nPID, FString(ANSI_TO_TCHAR(szName)), (INT)byCharacter, (INT)byUserStatus, 0, 0.0f, 0, 0, 0);
		Info.stPlayer = Player;
	}
	Info.stPlayer.strClanName = ANSI_TO_TCHAR(szClanName);
	Info.stPlayer.nMoney = nMoney;
	Info.stPlayer.nQT = 0;
	appMemcpy(&Info.stCustom, pCustom, sizeof(F_Custom_));
	Info.stCharInfo.nLevel = (INT)*(const SWORD*)pCharInfo;
	Info.stCharInfo.byStyle = pCharInfo[2];
	Info.stCharInfo.byRank = pCharInfo[3];
	Info.stCharInfo.byJob = pCharInfo[4];
	Info.stCharInfo.nLunaritesFuel = *(const INT*)(pCharInfo + 8);
	Info.stCharInfo.nNick = *(const INT*)(pCharInfo + 12);
	Info.stCharInfo.nTitle = *(const INT*)(pCharInfo + 16);
	Info.stPtInfo.nBP = *(const INT*)pPoints;
	Info.stPtInfo.nLP = (INT)*(const WORD*)(pPoints + 4);
	Info.stPlayerProperty.nRespawnCount = *(const INT*)pProperty;
	Info.stPlayerProperty.byInvenExpandStep = pProperty[4];
	Info.stPlayerProperty.byBankExpandStep = pProperty[5];
	Info.stPlayer.byPCRoomValid = byPCRoomValid;
	if( bySpectator )
		Info.stPlayer.nUserStatus = HX_USERSTATUS_SPECTATOR;
	for( INT i = 0; i < 5; i++ )
		Info.stPlayer.nSkillSlot.AddItem((INT)pSkillSlots[i]);
	if( nDurativeCount )
	{
		INT i = 0;
		do
		{
			Info.stPlayer.DurativeItems.AddItem(pDurative[i]);
			i++;
		}
		while( nDurativeCount > i );
	}
	for( INT i = 0; i < (INT)byBuffCount; i++ )
		Info.stPlayer.PersonalBuffs.AddItem(pBuffs[i]);
	for( INT i = 0; i < (INT)byLicenseCount; i++ )
		Info.stPlayer.nLicenseList.AddItem(pLicenses[i]);

	// ---- the host's permission record: descriptor copy, backup info, inventory ----
	CMMOPermission Permission(pKey16, &Info, nRoomID, (INT)cSquad);
	BYTE* pCounts = Permission.ReadBackupInfo(pData);
	INT nItems = (INT)pCounts[0] + pCounts[1] + pCounts[2] + pCounts[3] + pCounts[4] + pCounts[5] + pCounts[6];
	const BYTE* pItem = pCounts + 7;
	ItemStore_ResetInventories(Permission.m_pItems, -1);
	while( nItems > 0 )
	{
		ItemStore_Insert((const FGenericItem*)pItem, Permission.m_pItems);
		pItem += sizeof(FGenericItem);
		nItems--;
	}

	// ---- URL kept by the engine (LastURL-like blob read back by the permission checks) ----
	UHuxleyGameEngine* pEngine = (UHuxleyGameEngine*)GEngine;
	pEngine->m_cURLData = FURL(NULL, ANSI_TO_TCHAR(szMap), TRAVEL_Absolute);
	Permission.AppendURLOptions(&pEngine->m_cURLData);	// 0x11195340
	Permission.AppendURLData(&pEngine->m_cURLData);		// 0x11194450

	// ---- the travel URL ----
	FURL SimulURL(NULL, ANSI_TO_TCHAR(szMap), TRAVEL_Absolute);
	SimulURL.AddOption(TEXT("SimulBattle=1"));
	switch( byGameType )
	{
	case 1:  SimulURL.AddOption(TEXT("TDM=1")); break;
	case 6:  SimulURL.AddOption(TEXT("TDM=1?ExcessiveDamage=1")); break;
	case 7:  SimulURL.AddOption(TEXT("ExcessiveDamage=1")); break;
	case 8:  SimulURL.AddOption(TEXT("TDM=1?ExcessiveDamage=1?ExcessiveSpeed=1")); break;
	case 9:  SimulURL.AddOption(TEXT("ExcessiveDamage=1?ExcessiveSpeed=1")); break;
	case 10: SimulURL.AddOption(TEXT("Macbeth=1")); break;
	default: break;
	}
	SimulURL.AddOption(*FString::Printf(TEXT("TimeLimit=%d"), (INT)wTimeLimit));			// 0x1111D5D0, WORD thunk
	SimulURL.AddOption(*FString::Printf(TEXT("GoalScore=%d"), (INT)wGoalScore));			// 0x1111D5D0
	SimulURL.AddOption(*FString::Printf(TEXT("MinNetPlayers=%d"), (INT)cMinPlayers));		// 0x1111D600, signed char thunk
	SimulURL.AddOption(*FString::Printf(TEXT("SecretRoom=%d"), (INT)bySecretRoom));			// 0x10A03760, BYTE thunk
	SimulURL.AddOption(*FString::Printf(TEXT("BackupTeamScore0=%d"), (INT)(SWORD)wTeamScore0));	// 0x1111D630, signed short thunk
	SimulURL.AddOption(*FString::Printf(TEXT("BackupTeamScore1=%d"), (INT)(SWORD)wTeamScore1));
	SimulURL.AddOption(*FString::Printf(TEXT("BackupRemainTime=%d"), (INT)(SWORD)wRemainTime));

	FString strURL = SimulURL.String(0);	// 0x10ABE280
	HuxleyEngine_ConnectToQuestServer(GEngine, MMO_STATE_BRT, TCHAR_TO_ANSI(*strURL), pKey16, (INT)cMinPlayers);	// 0x1119CFD0

	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:4181
	pSubsystem->HanRepot(HANREPORT_BATTLESTART, 312);
}

/*-----------------------------------------------------------------------------
	Mail
-----------------------------------------------------------------------------*/

// 0x11133520 [server->client opcode 200, log name ProcTransmitContent]
// Guard: MMOState must be CITY (2) and GWorld must have a WorldInfo, else the packet is dropped with the usual
// INVALID_MMO_STATE / INVALID_WORLD_INFO log lines (the "%s" gets an ANSI string, so retail prints garbage there).
// "dbsdssdddddddddd" = Serial, Type, From, SenderPID, Title, Content, CR, then three (Seq, ItemID, Count) triples; only the
// triples with Count > 0 become FTransmitContentItemInfo entries. -> OnTransmitContent(FTransmitContentInfo).
// Server TransmitContent: agrees.
void ProcTransmitContent(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// ClientTcpLink.cpp:5946
	if( pSubsystem->m_emMMOState != MMO_STATE_CITY )
	{
		GLog->Logf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"), (INT)pSubsystem->m_emMMOState,
			(INT)MMO_STATE_CITY, "CClientTcpLink::ProcTransmitContent");
		return;
	}
	if( !GWorld || !GWorld->GetWorldInfo() )
	{
		GLog->Logf(TEXT("INVALID_WORLD_INFO, %s"), "CClientTcpLink::ProcTransmitContent");
		return;
	}

	INT   nSerial = 0;
	BYTE  byType = 0;
	const ANSICHAR* szFrom = NULL;
	INT   nSenderPID = 0;
	const ANSICHAR* szTitle = NULL;
	const ANSICHAR* szContent = NULL;
	INT   nCR = 0;
	INT   Triples[9];
	HuxleyUnpack(byData, "dbsdssdddddddddd", &nSerial, &byType, &szFrom, &nSenderPID, &szTitle, &szContent, &nCR,
		&Triples[0], &Triples[1], &Triples[2], &Triples[3], &Triples[4], &Triples[5], &Triples[6], &Triples[7], &Triples[8]);

	FTransmitContentInfo Info;
	appMemzero(&Info, sizeof(Info));
	Info.dwSerial = nSerial;
	Info.byType = byType;
	Info.pszFrom = ANSI_TO_TCHAR(szFrom);
	Info.nPID = nSenderPID;
	Info.strTitle = ANSI_TO_TCHAR(szTitle);
	Info.strContent = ANSI_TO_TCHAR(szContent);
	Info.nCR = nCR;
	for( INT i = 0; i < 3; i++ )
	{
		if( Triples[i * 3 + 2] > 0 )
		{
			FTransmitContentItemInfo Item;
			Item.nSeq = Triples[i * 3];
			Item.nIndex = Triples[i * 3 + 1];
			Item.nCount = Triples[i * 3 + 2];
			Info.arItems.AddItem(Item);
		}
	}
	pSubsystem->eventOnTransmitContent(Info);	// 0x111321B0
}
