// ClientTcpLink_14.cpp - clienttcplink.cpp reconstruction, slice 14 (idx 809-850, 0x1112DD90 - 0x111305D0..0x11131170).
// 42 functions: 15 server->client packet handlers (OnAddPlayer, the battle/quest/license/craft/channel list handlers and the
// big OnQuestCreate) and 27 compiler-generated functions (struct copy/assign, event-parm dtor, TArray operator= / destructors)
// that are only listed in ClientTcpLink_14.NOTES.md.
// All handlers have the exe signature (CClientTcpLink*, BYTE* byData, BYTE* byEnd); none of them ever looks at byEnd except
// OnAddPlayer (hands it to the armor reader). The exe has no names for sub_1112F380; it is called OnSCChannelList here
// (event name HUXLEYGAME_OnSCChannelList).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "ClientTcpLink_05.types.h"		// ItemStore_ResetInventories / ItemStore_Insert / ItemStore_LoadArmorPacket
#include "../MMOPermission/MMOPermission_01.types.h"	// authoritative CMMOPermission (the stand-in below is then skipped by its guard)
#include "ClientTcpLink_14.types.h"		// FHuxleyQuestInfoExe, CMMOPermission

// ---- callees outside this slice (names are ours) ----
// 0x1119CFD0 (huxleyengine.cpp) __thiscall on GEngine: runs the UE3 console command "START <map>?RemoteMasterServer?seamless?
//   MinPlayers=<n>" after resetting the world and storing the 16-byte key in the globals 0x123EEA48..54 and setting the
//   subsystem MMO state. Sibling of HuxleyEngine_ConnectToServer (0x1119D180, "START <ip>?seamless").
extern void HuxleyEngine_ConnectToQuestServer(UEngine* Engine, BYTE MMOState, const ANSICHAR* szHostAddr, const INT* Key16, INT nMinPlayers);
// FP2PSocket.cpp members, __thiscall on the reserved P2P socket (HuxleySocketP2PFlag: socket+0x108 = +264).
extern void FP2PSocket_ClearPeerTable(FSocket* pSocket);		// 0x111D54E0, called with this = socket+0x18: clears a std::list + array at +24
extern void FP2PSocket_ClearPeerSockets(FSocket* pSocket);		// 0x111D5860: clears the sub-object at +0x50 (a std::list/map and two lists)
extern void FP2PSocket_ClearRelayMap(FSocket* pSocket);			// 0x111D45B0: clears the std::map at +0x114 (+276)
extern void FP2PSocket_SuspendRecvThread(FSocket* pSocket, INT bSuspend);	// 0x111D2030 logs "[P2P] SuspendRecvThread( %d)"; zeroes dword +0x144 (+324); FP2PSocket.cpp:1530 IsInGameThread()

// UHuxleySubsystem::m_stQuest is at +0x474 in the exe (the generated header agrees, but types it as the 52-byte F_QuestInfo_;
// the real one is FHuxleyQuestInfoExe, 116 bytes - see ClientTcpLink_14.types.h). 64BIT: 32-bit layout offset.
#define HUXLEY_SUBSYSTEM_QUEST_OFFSET 0x474

// F_Player_(nPID, strName, nIndex, nUserStatus, nMoney, fDelRemainTime, nClanMark, nQT, byPCRoomValid) = 0x11122080, which
// zeroes the strings/arrays and calls Init 0x1111D9A0. The .uc structcpptext constructor is not compiled in (see
// RECOMP_STRUCTCPPTEXT), so this mirrors it (same helper as ClientTcpLink_13). The exe leaves byClanRank and nMedalMaxCount
// uninitialised; they are zeroed here and neither is read before the struct is thrown away or overwritten.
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
	Server op 20  OnAddPlayer - "dsbMmmbbddsb" + armor preview
-----------------------------------------------------------------------------*/

// 0x1112DD90  op 20
//   d nPID    s name    b index    M[25] -> wrapper.m_stCustom (raw copy straight into the wrapper)
//   m[12] position (3 FLOAT)    m[12] rotation (3 INT: pitch, yaw, roll)
//   b start spot (sign-extended: 0xFF = -1)
//   b -> wrapper.m_stCharInfo.byRank      (the server calls this byte "Style")
//   d -> wrapper.m_stCharInfo.nNick       (the server calls this INT "Level")
//   d vehicle index    s clan name    b user status
//   then the armor preview, read by ItemStore_LoadArmorPacket (b count + count 12-byte records).
// A fresh UHuxleyPlayerWrapper is built for every packet, the script event OnAddPlayer receives it and decides what to do with it.
void OnAddPlayer(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	// ConstructObject<UHuxleyPlayerWrapper>(...) with a checked cast (Casts.h:37 "Cast of %s to %s failed") and then
	// ProcessEvent(Init). The class pointer is dword_123F107C, filled on first use by 0x111D9D90 (StaticClass()).
	UHuxleyPlayerWrapper* pPlayer = CastChecked<UHuxleyPlayerWrapper>(UObject::StaticConstructObject(UHuxleyPlayerWrapper::StaticClass(), UObject::GetTransientPackage()));	// 0x11121D80
	pPlayer->eventInit();

	INT nPID = 0;
	const ANSICHAR* szName = NULL;
	BYTE byIndex = 0;
	BYTE* pPosition = NULL;
	BYTE* pRotation = NULL;
	BYTE bySpot = 0;
	INT nVehicleIndex = 0;
	const ANSICHAR* szClanName = NULL;
	BYTE byUserStatus = 0;

	BYTE* byCursor = HuxleyUnpack(byData, "dsbMmmbbddsb", &nPID, &szName, &byIndex, &pPlayer->m_stCustom, 25, &pPosition, 12, &pRotation, 12,
		&bySpot, &pPlayer->m_stCharInfo.byRank, &pPlayer->m_stCharInfo.nNick, &nVehicleIndex, &szClanName, &byUserStatus);

	// F_Player_(nPID, name, (char)byIndex, byUserStatus, 0, 0.0f, 0, 0, 0) (0x11122080) then the struct assign 0x1112B880.
	// nIndex is the byte sign-extended (SLOBYTE in the exe), nothing else is taken from the wire.
	{
		F_Player_ stNewPlayer;
		HuxleyPlayerInit(&stNewPlayer, nPID, FString(ANSI_TO_TCHAR(szName)), (INT)(SBYTE)byIndex, (INT)byUserStatus, 0, 0.0f, 0, 0, 0);
		pPlayer->m_stPlayer = stNewPlayer;
	}	// 0x11122190 destroys the temporary

	// FString::operator=(const TCHAR*) on m_stPlayer.strClanName (wrapper +0x54)
	pPlayer->m_stPlayer.strClanName = ANSI_TO_TCHAR(szClanName);

	// armor preview into the wrapper's own item store (wrapper.m_Item (+0x114) -> +0x44 m_Data)
	ItemStore_LoadArmorPacket(byCursor, (INT)(byEnd - byCursor), &pPlayer->m_Item->m_Data);	// 0x11116900

	FVector vecLocation;
	FRotator rotRotation;
	appMemcpy(&vecLocation, pPosition, 12);
	appMemcpy(&rotRotation, pRotation, 12);
	GLog->Logf(TEXT("ProcAddPlayer PID(%i) X(%f) Y(%f)"), nPID, vecLocation.X, vecLocation.Y);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:1534
	pSubsystem->eventOnAddPlayer(pPlayer, vecLocation, rotRotation, (INT)(SBYTE)bySpot, nVehicleIndex);	// 0x1110D240
}

/*-----------------------------------------------------------------------------
	Server ops 32 / 33  Battle axis and battlefield lists
-----------------------------------------------------------------------------*/

// 0x1112E0B0  op 32  "b" count, then per entry "bbbbbdb": axis, map, battle, sapi players, alter players, wait minutes (INT), reserve status.
// No count -> no event at all. The wait is split into hours and minutes by hand.
void OnBattleAxisInfos(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byCount = 0;
	BYTE* byCursor = HuxleyUnpack(byData, "b", &byCount);
	if( byCount )
	{
		TArray<F_BattleAxisInfo_> BattleAxisInfos;
		F_BattleAxisInfo_ Info;
		appMemzero(&Info, sizeof(Info));	// the exe's stack copy is not cleared: the bits above Battle and the 3 bytes above ReserveStatus keep stack garbage
		for( INT AxisIndex = 0; AxisIndex < byCount; AxisIndex++ )
		{
			BYTE byAxis, byMap, byBattle, bySapiPlayers, byAlterPlayers, byReserveStatus;
			INT nWaitMinutes;
			byCursor = HuxleyUnpack(byCursor, "bbbbbdb", &byAxis, &byMap, &byBattle, &bySapiPlayers, &byAlterPlayers, &nWaitMinutes, &byReserveStatus);
			Info.AxisID = byAxis;
			Info.MapID = byMap;
			Info.Battle = byBattle & 1;
			Info.SapiPlayerCount = bySapiPlayers;
			Info.AlterPlayerCount = byAlterPlayers;
			Info.EstimatedWaitHour = (nWaitMinutes > 0) ? nWaitMinutes / 60 : 0;
			Info.EstimatedWaitMin = nWaitMinutes % 60;		// also taken for nWaitMinutes <= 0 (C remainder, so negative minutes stay negative)
			Info.ReserveStatus = byReserveStatus;
			BattleAxisInfos.AddItem(Info);
		}
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:1707
		pSubsystem->eventOnBattleAxisInfos(0, BattleAxisInfos);		// 0x1112B6A0
	}
}

// 0x1112E2C0  op 33  "b" count, then per entry "bbbbbbbbb": map, status, sapi occupy, sapi attack, alter attack, battle time,
// next battle time, sapi players, alter players. SapiOccupy is set only when its byte == 1; the two attack flags take bit 0.
void OnBattleFieldInfos(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byCount = 0;
	BYTE* byCursor = HuxleyUnpack(byData, "b", &byCount);
	if( byCount )
	{
		TArray<F_BattleFieldInfo_> BattleFieldInfos;
		F_BattleFieldInfo_ Info;
		appMemzero(&Info, sizeof(Info));	// exe: only the touched members are written; Reward (+0x1C) is set to 0 once before the loop
		for( INT FieldIndex = 0; FieldIndex < byCount; FieldIndex++ )
		{
			BYTE byMap, byStatus, bySapiOccupy, bySapiAttack, byAlterAttack, byBattleTime, byNextBattleTime, bySapiPlayers, byAlterPlayers;
			byCursor = HuxleyUnpack(byCursor, "bbbbbbbbb", &byMap, &byStatus, &bySapiOccupy, &bySapiAttack, &byAlterAttack,
				&byBattleTime, &byNextBattleTime, &bySapiPlayers, &byAlterPlayers);
			Info.MapID = byMap;
			Info.Status = byStatus;
			Info.SapiOccupy = (bySapiOccupy == 1);
			Info.SapiAttack = bySapiAttack & 1;
			Info.AlterAttack = byAlterAttack & 1;
			Info.BattleTime = byBattleTime;
			Info.NextBattleTime = byNextBattleTime;
			Info.SapiPlayerCount = bySapiPlayers;
			Info.AlterPlayerCount = byAlterPlayers;
			BattleFieldInfos.AddItem(Info);
		}
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:1749
		pSubsystem->eventOnBattleFieldInfos(0, BattleFieldInfos);	// 0x1112B740
	}
}

/*-----------------------------------------------------------------------------
	Server ops 220 / 221  Quest squad answers
-----------------------------------------------------------------------------*/

// 0x1112E4C0  op 220  "b" count, then per entry "ddb": PID, quest index, answer (BYTE, stored as INT).
// Both handlers keep only the QUEST INDEX OF THE LAST ENTRY (the same variable is overwritten each time) and pass it with the list.
// QUIRK: OnQuestCheckAnswers raises the event even for count 0; the quest index is then an uninitialised stack INT in the exe
// (zeroed here). OnSquadDecisionAnswers below raises it only for count > 0.
void OnQuestCheckAnswers(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byCount = 0;
	INT nQuestIndex = 0;
	BYTE* byCursor = HuxleyUnpack(byData, "b", &byCount);
	TArray<F_MemberCheckInfo_> Answers;
	if( byCount )
	{
		BYTE byIndex = 0;
		do
		{
			INT nPID;
			BYTE byAnswer;
			byCursor = HuxleyUnpack(byCursor, "ddb", &nPID, &nQuestIndex, &byAnswer);
			F_MemberCheckInfo_ Member;
			Member.nPID = nPID;
			Member.nAnswer = byAnswer;
			Answers.AddItem(Member);
		}
		while( byCount > ++byIndex );
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:1818
	pSubsystem->eventOnQuestCheckAnswers(nQuestIndex, Answers);		// 0x1112B300
}

// 0x1112E640  op 221  same wire format as op 220; no event when the count is 0.
void OnSquadDecisionAnswers(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byCount = 0;
	BYTE* byCursor = HuxleyUnpack(byData, "b", &byCount);
	if( byCount )
	{
		INT nQuestIndex = 0;
		BYTE byIndex = 0;
		TArray<F_MemberCheckInfo_> Answers;
		do
		{
			INT nPID;
			BYTE byAnswer;
			byCursor = HuxleyUnpack(byCursor, "ddb", &nPID, &nQuestIndex, &byAnswer);
			F_MemberCheckInfo_ Member;
			Member.nPID = nPID;
			Member.nAnswer = byAnswer;
			Answers.AddItem(Member);
		}
		while( byCount > ++byIndex );
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:1844
		pSubsystem->eventOnSquadDecisionAnswers(nQuestIndex, Answers);	// 0x1112B260
	}
}

/*-----------------------------------------------------------------------------
	Server ops 35 / 36 / 38 / 39  Quest lists
-----------------------------------------------------------------------------*/

// 0x1112E7C0  op 35  "w" count, then count x "d" quest index -> OnQuestPossibleList. The event is raised for count 0 as well.
void OnQuestPossibleList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	WORD wCount = 0;
	BYTE* byCursor = HuxleyUnpack(byData, "w", &wCount);
	TArray<INT> QuestList;
	for( UINT QuestIndex = 0; wCount > QuestIndex; QuestIndex++ )
	{
		INT nQuest;
		byCursor = HuxleyUnpack(byCursor, "d", &nQuest);
		QuestList.AddItem(nQuest);
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:1861
	pSubsystem->eventOnQuestPossibleList(QuestList);	// 0x1112B550
}

// 0x1112E900  op 36  identical format and code shape -> OnServerSideQuestPossibleList
void OnServerSideQuestPossibleList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	WORD wCount = 0;
	BYTE* byCursor = HuxleyUnpack(byData, "w", &wCount);
	TArray<INT> QuestList;
	for( UINT QuestIndex = 0; wCount > QuestIndex; QuestIndex++ )
	{
		INT nQuest;
		byCursor = HuxleyUnpack(byCursor, "d", &nQuest);
		QuestList.AddItem(nQuest);
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:1877
	pSubsystem->eventOnServerSideQuestPossibleList(QuestList);	// 0x1112B4C0
}

// 0x1112EA40  op 38  "w" count, then per quest "dbbbm"(24): index, rally point, max rally point, complete, 8 x (count, complete, visible) BYTE
// triples. Each triple widens to F_QuestObjectiveInfo_ { INT, INT, INT }.
// QUIRK: the F_AcquiredQuestInfo_ built on the stack leaves byCompletedObjectiveCount (+7) and QuestData (+0x68, a UObject
// pointer) unwritten, so the script receives whatever the stack held there (zeroed here).
void OnQuestAcquireList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	WORD wCount = 0;
	BYTE* byCursor = HuxleyUnpack(byData, "w", &wCount);
	TArray<F_AcquiredQuestInfo_> QuestList;
	F_AcquiredQuestInfo_ Quest;
	appMemzero(&Quest, sizeof(Quest));
	for( UINT QuestIndex = 0; wCount > QuestIndex; QuestIndex++ )
	{
		BYTE* pObjectives = NULL;
		byCursor = HuxleyUnpack(byCursor, "dbbbm", &Quest.nIndex, &Quest.byRallyPoint, &Quest.byMaxRallyPoint, &Quest.byComplete, &pObjectives, 24);
		for( INT ObjectiveIndex = 0; ObjectiveIndex < 8; ObjectiveIndex++ )
		{
			Quest.Objectives[ObjectiveIndex].nCompletedCount = pObjectives[ObjectiveIndex * 3];
			Quest.Objectives[ObjectiveIndex].nComplete = pObjectives[ObjectiveIndex * 3 + 1];
			Quest.Objectives[ObjectiveIndex].bVisible = pObjectives[ObjectiveIndex * 3 + 2];
		}
		QuestList.AddItem(Quest);
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:1944
	pSubsystem->eventOnQuestAcquireList(QuestList);		// 0x1112B430
}

// 0x1112EBF0  op 39  "w" count, count x "d" -> OnQuestCompletionList
void OnQuestCompletionList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	WORD wCount = 0;
	BYTE* byCursor = HuxleyUnpack(byData, "w", &wCount);
	TArray<INT> QuestList;
	for( UINT QuestIndex = 0; wCount > QuestIndex; QuestIndex++ )
	{
		INT nQuest;
		byCursor = HuxleyUnpack(byCursor, "d", &nQuest);
		QuestList.AddItem(nQuest);
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:1960
	pSubsystem->eventOnQuestCompletionList(QuestList);	// 0x1112B3A0
}

/*-----------------------------------------------------------------------------
	Server ops 51 / 62  Quest loot and result
-----------------------------------------------------------------------------*/

// 0x1112ED30  op 51  "bd": result, item kind count; then count x "m"(8): item index, number (two INT lists for the event).
// The exe passes the wide literal L"m" as the format of the per-item read (bytes 'm', 0), which works by accident.
void OnInsertDropItem_AtOnce_Quest(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult = 0;
	INT nItemKind = 0;
	TArray<INT> IndexList;
	TArray<INT> NumList;
	BYTE* byCursor = HuxleyUnpack(byData, "bd", &byResult, &nItemKind);
	GLog->Logf(TEXT("ProcQuestInsertDropItemAtOnce ItemKind(%d)"), nItemKind);
	if( nItemKind > 0 )
	{
		INT ItemIndex = 0;
		do
		{
			INT* pItem = NULL;
			byCursor = HuxleyUnpack(byCursor, "m", &pItem, 8);
			IndexList.AddItem(pItem[0]);
			NumList.AddItem(pItem[1]);
			GLog->Logf(TEXT("ProcQuestInsertDropItemAtOnce Index(%d) Num(%d)"), pItem[0], pItem[1]);
			ItemIndex++;
		}
		while( ItemIndex < nItemKind );
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2298
	pSubsystem->eventOnInsertDropItem_AtOnce_Quest(byResult, IndexList, NumList);	// 0x1112B5E0
}

// 0x1112EF30  op 62  "bb": quest rank, item count (BYTE); then one "m"(8*count) of {item id, quantity} pairs -> OnReceivedQuestResult.
void OnReceivedQuestResult(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byQuestRank = 0;
	BYTE byCount = 0;
	TArray<FBunchOfItems> Items;
	BYTE* byCursor = HuxleyUnpack(byData, "bb", &byQuestRank, &byCount);
	if( byCount )
	{
		FBunchOfItems* pItems = NULL;
		HuxleyUnpack(byCursor, "m", &pItems, 8 * byCount);
		for( BYTE ItemIndex = 0; byCount > ItemIndex; ItemIndex++ )
		{
			Items.AddItem(pItems[ItemIndex]);
		}
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2428
	pSubsystem->eventOnReceivedQuestResult(byQuestRank, Items);	// 0x1112B090
}

/*-----------------------------------------------------------------------------
	Server ops 96 / 92  License reset and craft recipes
-----------------------------------------------------------------------------*/

// 0x1112F0B0  op 96  "b" result; only when result == 0: "wb" license points (WORD), license count; then "m"(4*count) license ids.
// With a non-zero result the log and the event carry LP 0, count 0 and an empty list.
void OnResetLicense(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult = 0;
	WORD wLicensePoints = 0;
	BYTE byCount = 0;
	TArray<INT> NewLicenseList;
	BYTE* byCursor = HuxleyUnpack(byData, "b", &byResult);
	if( !byResult )
	{
		byCursor = HuxleyUnpack(byCursor, "wb", &wLicensePoints, &byCount);
		if( byCount )
		{
			INT* pLicenses = NULL;
			HuxleyUnpack(byCursor, "m", &pLicenses, 4 * byCount);
			NewLicenseList.Add(byCount);		// FArray::Add(Count, 4, 8) 0x10902410 (UnTemplate.h:502 check(Count>=0))
			appMemcpy(NewLicenseList.GetData(), pLicenses, 4 * byCount);
		}
	}
	GLog->Logf(TEXT("ProcResetLicense Result(%d) LP(%d) Count(%d)"), (INT)byResult, (INT)wLicensePoints, (INT)byCount);
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:3118
	pSubsystem->eventOnResetLicense(byResult, wLicensePoints, NewLicenseList);	// 0x1112B130
}

// 0x1112F240  op 92  "w" count, count x "d" recipe id -> OnRequestCraftRecipe.
// The count is compared as a SIGNED 16-bit value here (unlike the quest lists above): counts >= 0x8000 read nothing.
void OnRequestCraftRecipe(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	SWORD swCount = 0;
	BYTE* byCursor = HuxleyUnpack(byData, "w", &swCount);
	TArray<INT> LearnedCraftRecipes;
	for( INT RecipeIndex = 0; RecipeIndex < swCount; RecipeIndex++ )
	{
		INT nRecipe;
		byCursor = HuxleyUnpack(byCursor, "d", &nRecipe);
		LearnedCraftRecipes.AddItem(nRecipe);
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:3969
	pSubsystem->eventOnRequestCraftRecipe(LearnedCraftRecipes);		// 0x1112B1D0
}

/*-----------------------------------------------------------------------------
	Server op 129  OnSCChannelList
-----------------------------------------------------------------------------*/

// 0x1112F380  op 129  "b" count, then count x "m"(8): region, group, id, 1 pad byte, player count (INT) -> OnSCChannelList(0, list)
// (the byAnswer parameter is the constant 0). A new channel list means the old P2P socket's peer data is stale: if the shared
// P2P state holds a reserved socket, its peer sub-object (+0x50) is cleared first.
// Every entry is logged on the EName 860 channel with the 0x1097F210 timestamp (appTimestamp()).
void OnSCChannelList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	if( GetHuxleyP2PSharedState()->ReservedSocket )		// 0x11121C30 +0x5C
	{
		FP2PSocket_ClearPeerSockets(GetHuxleyP2PSharedState()->ReservedSocket);		// 0x111D5860
	}
	BYTE byCount = 0;
	BYTE* byCursor = HuxleyUnpack(byData, "b", &byCount);
	TArray<FSCChannelInfo> Channels;
	if( byCount )
	{
		BYTE byIndex = 0;
		do
		{
			FSCChannelInfo* pChannel = NULL;
			byCursor = HuxleyUnpack(byCursor, "m", &pChannel, 8);
			Channels.AddItem(*pChannel);
			GLog->Logf((EName)860, TEXT("%s Added Channel...Region( %d) ID( %d) PlayerCount( %d) GroupID( %d)"), appTimestamp(),
				(INT)pChannel->byRegionCode, (INT)pChannel->byChannelID, pChannel->nPlayerCount, (INT)pChannel->byChannelGroupID);
		}
		while( byCount > ++byIndex );
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:4645
	pSubsystem->eventOnSCChannelList(0, Channels);		// 0x1112B7E0
}

/*-----------------------------------------------------------------------------
	Server op 42  OnQuestCreate - "you host this quest"
-----------------------------------------------------------------------------*/

// 0x111305D0  op 42
//   b Answer. != 0: OnQuestCreate(Answer) to script and stop.
//   b Type    s HostAddr (map package, ANSI)    m[16] connection key    b MinPlayers (sign-extended later)    b Difficulty
//   Type == 1 only:  b flag (-> m_stQuest.nRallyPoint), b member count, per member "dm"(24): PID + 8 BYTE pairs
//   fixed block "dbdsbbdmmmmsbm": d SquadUID, b SquadLeader, d PID, s name, b Character (-> nIndex), b UserStatus, d money,
//       m[25] F_Custom_, m[20] CHARINFO, m[8] POINTINFO, m[5] skill slots, s clan name, b "force spectator" (nUserStatus := 90), m[8] PLAYERPROPERTY
//   d countR + m[20*countR] FDurativeItem,  b countS + m[12*countS] FPersonalBuff,  b countT + m[4*countT] license ids,
//   b byPCRoomValid, then the travel inventory: 7 BYTE per-inventory counts + sum(counts) 32-byte GenericItems.
//   For every Type except 4 a "kind" byte (+ optional backup object) sits between byPCRoomValid and the 7 counts, read by
//   CMMOPermission::ReadBackupInfo; Type 4 (P2P host) has no such byte and starts the counts right after byPCRoomValid.
// Result: a CMMOPermission is built, the player/inventory go into it, GEngine->m_cURLData becomes the travel URL (host map
// + the permission options + "Difficulty=%d") and UHuxleyGameEngine "START <map>?RemoteMasterServer?seamless?MinPlayers=%d" runs.
void OnQuestCreate(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer = 0;
	BYTE* byCursor = HuxleyUnpack(byData, "b", &byAnswer);
	if( byAnswer != 0 )
	{
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:1973
		pSubsystem->eventOnQuestCreate(byAnswer);		// inlined wrapper: FindFunctionChecked(HUXLEYGAME_OnQuestCreate) + ProcessEvent
		return;
	}

	BYTE byType = 0;
	const ANSICHAR* szHostAddr = NULL;
	BYTE* pConnectionKey = NULL;
	BYTE byMinPlayers = 0;
	BYTE byDifficulty = 0;		// QUIRK: the exe reads the byte through an uninitialised INT slot when it prints "Difficulty=%d" below
	byCursor = HuxleyUnpack(byCursor, "bsmbb", &byType, &szHostAddr, &pConnectionKey, 16, &byMinPlayers, &byDifficulty);
	GLog->Logf(TEXT("[ Djaakpig] QuestDifficultyLevel( %d)"), (INT)byDifficulty);		// the exe's text, verbatim (0x11F2E3B0)

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2008

	if( byType == 1 )
	{
		// Member block: m_stQuest.nRallyPoint and one F_ObjectiveInfo_ per member. 8 (count, complete) BYTE pairs are read from the 24
		// wire bytes with a stride of 2, so only the first 16 bytes are used (the op 38 triple layout is NOT honoured here).
		// The arrays are appended to, never cleared, and the member index is not bounds checked (the static array holds 4).
		BYTE byMemberFlag = 0;
		BYTE byMemberCount = 0;
		byCursor = HuxleyUnpack(byCursor, "bb", &byMemberFlag, &byMemberCount);
		FHuxleyQuestInfoExe* pQuest = (FHuxleyQuestInfoExe*)((BYTE*)pSubsystem + HUXLEY_SUBSYSTEM_QUEST_OFFSET);	// 64BIT
		pQuest->nRallyPoint = byMemberFlag;
		for( INT MemberIndex = 0; MemberIndex < byMemberCount; MemberIndex++ )
		{
			INT nMemberPID = 0;
			BYTE* pObjectives = NULL;
			byCursor = HuxleyUnpack(byCursor, "dm", &nMemberPID, &pObjectives, 24);
			F_QuestInfo_::F_ObjectiveInfo_& Objective = pQuest->arstObjective[MemberIndex];
			Objective.nPID = nMemberPID;
			for( INT PairIndex = 0; PairIndex < 8; PairIndex++ )
			{
				Objective.arnCount.AddItem((INT)pObjectives[PairIndex * 2]);
				Objective.arbComplete.AddItem((BITFIELD)pObjectives[PairIndex * 2 + 1]);	// stored as the raw byte, not normalised to 0/1
			}
		}
	}

	INT nSquadUID = 0;
	BYTE bySquadLeader = 0;
	INT nPlayerPID = 0;
	const ANSICHAR* szPlayerName = NULL;
	BYTE byCharacter = 0;
	BYTE byUserStatus = 0;
	INT nMoney = 0;
	BYTE* pCustom = NULL;
	BYTE* pCharInfo = NULL;
	BYTE* pPointInfo = NULL;
	BYTE* pSkillSlots = NULL;
	const ANSICHAR* szClanName = NULL;
	BYTE byForceSpectator = 0;
	BYTE* pPlayerProperty = NULL;
	byCursor = HuxleyUnpack(byCursor, "dbdsbbdmmmmsbm", &nSquadUID, &bySquadLeader, &nPlayerPID, &szPlayerName, &byCharacter, &byUserStatus, &nMoney,
		&pCustom, 25, &pCharInfo, 20, &pPointInfo, 8, &pSkillSlots, 5, &szClanName, &byForceSpectator, &pPlayerProperty, 8);

	INT nDurativeCount = 0;
	FDurativeItem* pDurativeItems = NULL;
	byCursor = HuxleyUnpack(byCursor, "d", &nDurativeCount);
	if( nDurativeCount )
	{
		byCursor = HuxleyUnpack(byCursor, "m", &pDurativeItems, 20 * nDurativeCount);
	}
	BYTE byBuffCount = 0;
	FPersonalBuff* pPersonalBuffs = NULL;
	byCursor = HuxleyUnpack(byCursor, "b", &byBuffCount);
	if( byBuffCount )
	{
		byCursor = HuxleyUnpack(byCursor, "m", &pPersonalBuffs, 12 * byBuffCount);
	}
	BYTE byLicenseCount = 0;
	INT* pLicenses = NULL;
	byCursor = HuxleyUnpack(byCursor, "b", &byLicenseCount);
	if( byLicenseCount )
	{
		byCursor = HuxleyUnpack(byCursor, "m", &pLicenses, 4 * byLicenseCount);
	}
	BYTE byPCRoomValid = 0;
	BYTE* byAfterFixedPart = HuxleyUnpack(byCursor, "b", &byPCRoomValid);	// the exe keeps this in Src

	// The player descriptor the quest instance will be started with. F_PlayerInfo_() = 0x1112ADF0.
	F_PlayerInfo_ stPlayerInfo;
	{
		// F_Player_(nPID, name, nIndex = Character, nUserStatus, 0, 0.0f, 0, 0, 0) (0x11122080), then the struct assign 0x1112B880
		F_Player_ stNewPlayer;
		HuxleyPlayerInit(&stNewPlayer, nPlayerPID, FString(ANSI_TO_TCHAR(szPlayerName)), byCharacter, byUserStatus, 0, 0.0f, 0, 0, 0);
		stPlayerInfo.stPlayer = stNewPlayer;
	}	// 0x11122190 destroys the temporary
	stPlayerInfo.stPlayer.nMoney = nMoney;
	stPlayerInfo.stPlayer.nQT = 0;
	stPlayerInfo.stPlayer.strClanName = ANSI_TO_TCHAR(szClanName);		// FString::operator=(const TCHAR*)

	// F_Custom_(LPCUSTOM) (0x11114490 -> Init 0x11109680) then a 25-byte copy.
	appMemcpy(&stPlayerInfo.stCustom, pCustom, 25);

	// F_CharInfo_(LPCHARINFO): snLevel is a WORD on the wire, style/rank/job BYTEs at +2/+3/+4, the INTs at +8/+12/+16.
	// (The exe stores the byte group as one DWORD built from a stack temp; the pad byte at +7 gets stack garbage.)
	stPlayerInfo.stCharInfo.nLevel = *(WORD*)pCharInfo;
	stPlayerInfo.stCharInfo.byStyle = pCharInfo[2];
	stPlayerInfo.stCharInfo.byRank = pCharInfo[3];
	stPlayerInfo.stCharInfo.byJob = pCharInfo[4];
	stPlayerInfo.stCharInfo.nLunaritesFuel = *(INT*)(pCharInfo + 8);
	stPlayerInfo.stCharInfo.nNick = *(INT*)(pCharInfo + 12);
	stPlayerInfo.stCharInfo.nTitle = *(INT*)(pCharInfo + 16);

	// F_PointInfo_(LPPOINTINFO): nBP INT, wLP WORD (the server writes an INT; only the low 16 bits arrive)
	stPlayerInfo.stPtInfo.nBP = *(INT*)pPointInfo;
	stPlayerInfo.stPtInfo.nLP = *(WORD*)(pPointInfo + 4);

	// F_PlayerProperty_(LPPLAYERPROPERTY): respawn INT, inventory/bank expand steps BYTE (pad bytes +6/+7 are stack garbage in the exe)
	stPlayerInfo.stPlayerProperty.nRespawnCount = *(INT*)pPlayerProperty;
	stPlayerInfo.stPlayerProperty.byInvenExpandStep = pPlayerProperty[4];
	stPlayerInfo.stPlayerProperty.byBankExpandStep = pPlayerProperty[5];

	stPlayerInfo.stPlayer.byPCRoomValid = byPCRoomValid;
	if( byForceSpectator )
	{
		stPlayerInfo.stPlayer.nUserStatus = 90;		// USERSTATUS spectator
	}
	for( INT SlotIndex = 0; SlotIndex < 5; SlotIndex++ )
	{
		stPlayerInfo.stPlayer.nSkillSlot.AddItem((INT)pSkillSlots[SlotIndex]);
	}
	for( INT DurativeIndex = 0; nDurativeCount > DurativeIndex; DurativeIndex++ )
	{
		stPlayerInfo.stPlayer.DurativeItems.AddItem(pDurativeItems[DurativeIndex]);
	}
	for( BYTE BuffIndex = 0; byBuffCount > BuffIndex; BuffIndex++ )
	{
		stPlayerInfo.stPlayer.PersonalBuffs.AddItem(pPersonalBuffs[BuffIndex]);
	}
	for( BYTE LicenseIndex = 0; byLicenseCount > LicenseIndex; LicenseIndex++ )
	{
		stPlayerInfo.stPlayer.nLicenseList.AddItem(pLicenses[LicenseIndex]);
	}

	CMMOPermission Permission((const INT*)pConnectionKey, &stPlayerInfo, nSquadUID, bySquadLeader);		// 0x11196A50

	BYTE* byItemBlock;
	if( byType == 4 )
	{
		// P2P host. HanRepot(0, 307) is sent before the socket is even looked at.
		pSubsystem->HanRepot(0, 307);		// 0x111CA680
		FSocket* pSocket = GetHuxleyP2PSharedState()->ReservedSocket;		// 0x11121C30 +0x5C
		if( !pSocket )
		{
			GLog->Logf(TEXT("%s [P2P] ProcQuestCreate::m_pFP2PSocket is NULL!!"), appTimestamp());
			return;		// destroys Permission (0x11196170) and stPlayerInfo; no travel
		}
		HuxleySocketP2PFlag(pSocket) = 1;		// socket+0x108: marks it as "armed for the quest host"
		FP2PSocket_ClearPeerTable(pSocket);		// 0x111D54E0 (this = socket+0x18)
		FP2PSocket_ClearPeerSockets(pSocket);	// 0x111D5860
		FP2PSocket_ClearRelayMap(pSocket);		// 0x111D45B0
		FP2PSocket_SuspendRecvThread(pSocket, 1);	// 0x111D2030
		if( Port3240_IsLunarite() )
		{
			// LUNARITE: native quest backup on P2P hosts - the host also runs the backup parser, so it reads the normal
			// 32-byte items as retail (full supply stacks, per-slot wear). The server sends the backup block (01 00 00 00
			// before the item counts) when QUEST_P2P_BACKUP_PATCH=1. (live patch: docs/CLIENT_CHANGES.md "Native quest
			// backup", jmp 0x11130F68 -> 0x11130E99, retail site 0x11130F68)
			byItemBlock = Permission.ReadBackupInfo(byAfterFixedPart);	// 0x11196CD0
		}
		else
		{
			byItemBlock = byAfterFixedPart;
		}
	}
	else
	{
		byItemBlock = Permission.ReadBackupInfo(byAfterFixedPart);	// 0x11196CD0
	}

	// travel inventory: 7 per-inventory counts, then that many 32-byte GenericItems, inserted by their own (inventory, cell)
	FPlayerItem2* pItemStore = Permission.m_pItem;
	INT nItemCount = byItemBlock[0] + byItemBlock[1] + byItemBlock[2] + byItemBlock[3] + byItemBlock[4] + byItemBlock[5] + byItemBlock[6];
	BYTE* byItem = byItemBlock + 7;
	ItemStore_ResetInventories(pItemStore, -1);		// 0x11116810
	while( nItemCount > 0 )
	{
		ItemStore_Insert((FGenericItem*)byItem, pItemStore);	// 0x11116470
		byItem += 32;
		nItemCount--;
	}

	// Travel URL: GEngine->m_cURLData (UHuxleyGameEngine +0x4A4) = FURL(NULL, HostAddr, TRAVEL_Absolute), then the permission's
	// options and data, then "Difficulty=%d".
	UHuxleyGameEngine* pEngine = (UHuxleyGameEngine*)GEngine;
	pEngine->m_cURLData = FURL(NULL, ANSI_TO_TCHAR(szHostAddr), TRAVEL_Absolute);		// 0x10ABE700 + FURL::operator= 0x1094D1C0
	Permission.AddPlayerOptions(&pEngine->m_cURLData);		// 0x11195340
	Permission.AddPlayerData(&pEngine->m_cURLData);			// 0x11194450
	// QUIRK: the exe prints the whole INT slot the byte was written into (upper 24 bits uninitialised stack in retail); the byte is the intent.
	pEngine->m_cURLData.AddOption(*FString::Printf(TEXT("Difficulty=%d"), (INT)byDifficulty));	// 0x10A03760 + FURL::AddOption 0x10ABE070

	// ConnectToQuestServer(MMO_STATE_QUEST, HostAddr, key, (signed char)MinPlayers)
	HuxleyEngine_ConnectToQuestServer(GEngine, MMO_STATE_QUEST, szHostAddr, (const INT*)pConnectionKey, (INT)(SBYTE)byMinPlayers);	// 0x1119CFD0
}
