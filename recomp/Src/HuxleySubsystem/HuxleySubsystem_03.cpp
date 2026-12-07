// HuxleySubsystem_03.cpp - huxleysubsystem.cpp reconstruction, slice 03 (functions idx 233-260 of huxleysubsystem.tags.tsv,
// 0x111C6DF0 - 0x111C8E20, huxleysubsystem.c lines 3674-5501). The native bodies behind the client->server "Send*"
// script natives: animation, battle field/axis info, battle/listen item use, quest game data, auctions, squads, LFS, rooms,
// clans, friends, mail, block list and pay-item gifts.
//
// Wire format of every sender here: CClientTcpLink::Send(BYTE type, "format", ...) (0x11116BF0). The pack letters mirror
// HuxleyUnpack's: b BYTE (an int argument is truncated to its low byte), w WORD (low 16 bits), d INT, s NUL-terminated
// string (char*), m pointer followed by an INT byte count.  See HuxleySubsystem_03.NOTES.md for the per-opcode table and the
// cross-check against the server.
//
// Strings go through the same path everywhere: FString -> TCHAR_TO_ANSI (0x109029D0 = FTCHARToANSI) -> strncpy_s(buffer,
// size, ansi, _TRUNCATE) into a zeroed fixed buffer, so the wire string is cut at size-1 ANSI bytes.
//
// The script natives that take a delegate keep it in a subsystem member before sending (the answer packet handler raises
// it later): `__Delegate_<Name>__Delegate = On<Name>;`.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleySubsystem_03.types.h"

// The header misplaces some members between +0x454 and +0x6C0 (the 64 bytes of padding sit in the wrong place); use raw offsets
// for those. Offsets proven by the exe: see NOTES "Subsystem offsets".
#define SUBSYS_AT(T, off) (*(T*)((BYTE*)this + (off)))
#define SUBSYS_QUESTGAMEBACKUPDATE_OFF 0x640   // m_QuestGameBackupData (header says +0x600)

// "GIsClient && g_lpClientTcpLink && g_lpClientTcpLink->IsConnected()" -- the guard every account-link sender uses.
#define CLIENT_LINK_READY() (GIsClient && g_lpClientTcpLink && g_lpClientTcpLink->IsConnected())

// FTCHARToANSI + strncpy_s(Dest, DestSize, Ansi, _TRUNCATE), as the exe inlines it at every call site.
static FORCEINLINE void CopyAnsiTruncate(ANSICHAR* Dest, SIZE_T DestSize, const TCHAR* Src)
{
	strncpy_s(Dest, DestSize, TCHAR_TO_ANSI(Src), _TRUNCATE);
}

/*-----------------------------------------------------------------------------
	UHuxleySubsystem
-----------------------------------------------------------------------------*/

// 0x111C6DF0  (called from execSendAnimation, 0x111681C0)  opcode 22 "s": animation name (no truncation buffer: the whole
// converted string is sent).
void UHuxleySubsystem::SendAnimation(const FString& strName)
{
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(22, "s", TCHAR_TO_ANSI(*strName));
	}
}

// 0x111C6EE0  (execSendBattleFieldInfos, 0x11168340)  opcode 31 "bm": count, then count 2-byte records {AxisID, MapID}
// (low byte = AxisIDs[i], high byte = MapIDs[i]; ints are truncated to bytes). count = min(MapIDs.Num, AxisIDs.Num).
// The delegate is stored first, before anything is checked.
void UHuxleySubsystem::SendBattleFieldInfos(const TArray<INT>& MapIDs, const TArray<INT>& AxisIDs, FScriptDelegate OnBattleFieldInfos)
{
	__Delegate_BattleFieldInfos__Delegate = OnBattleFieldInfos;            // +0x7B4

	INT Count = MapIDs.Num();
	if (Count > AxisIDs.Num())
		Count = AxisIDs.Num();
	BYTE* Records = (BYTE*)appAlloca(2 * Count);
	for (INT i = 0; i < Count; i++)
	{
		Records[2 * i]     = (BYTE)AxisIDs.GetTypedData()[i];
		Records[2 * i + 1] = (BYTE)MapIDs.GetTypedData()[i];
	}
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(31, "bm", Count, Records, 2 * Count);
	}
}

// 0x111C6F90  (execSendBattleAxisInfos, 0x11168260)  opcode 30 "bm": count, then count axis-id bytes.
void UHuxleySubsystem::SendBattleAxisInfos(const TArray<INT>& AxisIDs, FScriptDelegate OnBattleAxisInfos)
{
	__Delegate_BattleAxisInfos__Delegate = OnBattleAxisInfos;              // +0x7C0

	INT Count = AxisIDs.Num();
	BYTE* Axes = (BYTE*)appAlloca(Count);
	for (INT i = 0; i < Count; i++)
	{
		Axes[i] = (BYTE)AxisIDs.GetTypedData()[i];
	}
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(30, "bm", Count, Axes, Count);
	}
}

// 0x111C7020  (called from execSendBattleUseItem, 0x11144FC0)  Battle-instance item use. For every PRI whose nPID matches:
// look up its item wrapper, then reduce the stack at (byInven, byCell): more in the stack than nNum -> subtract; exactly nNum ->
// remove the item; fewer -> nothing. Then forward to the server link (op 4 "dbbd") when this is the server.
// EXE QUIRKS (reproduced): (1) no bounds check on byInven/byCell; (2) the DeleteItem log has five %d for four arguments, the
// fifth prints stack garbage; (3) the server-link Send has no IsConnected check.
void UHuxleySubsystem::SendBattleUseItem(INT nPID, BYTE byInven, BYTE byCell, INT nNum)
{
	const TArray<APlayerReplicationInfo*>* pPRIArray = &GWorld->GetWorldInfo()->GRI->PRIArray;
	check(pPRIArray);                                                   // HuxleySubsystem.cpp:883
	for (INT i = 0; i < pPRIArray->Num(); i++)
	{
		AHuxleyMultiPlayerReplicationInfo* pPRI = (AHuxleyMultiPlayerReplicationInfo*)(*pPRIArray)(i);
		check(pPRI->IsA( AHuxleyMultiPlayerReplicationInfo::StaticClass()));   // HuxleySubsystem.cpp:888
		if (pPRI->nPID == nPID)
		{
			UHuxleyItemWrapper* pWrapper = pPRI->eventGetItemWrapper();
			FGenericItem& Item = pWrapper->m_Data.Inventories[byInven].List.GetTypedData()[byCell];
			INT nOld = Item.nCount;
			if (nOld > nNum)
			{
				debugf(TEXT("SendBattleUseItem PID: (%d) Inven: (%d) Cell: (%d) Num: (%d) Minus: (%d)"), nPID, byInven, byCell, nOld, nNum);
				Item.nCount -= nNum;
			}
			else if (nOld == nNum)
			{
				debugf(TEXT("SendBattleUseItem DeleteItem PID: (%d) Inven: (%d) Cell: (%d) Num: (%d) Old: (%d)"), nPID, byInven, byCell, nNum);   // 4 args for 5 %d, as shipped
				ItemStore_Remove(&pWrapper->m_Data, byInven, byCell);
			}
		}
	}
	if (g_lpServerTcpLink)
	{
		g_lpServerTcpLink->Send(4, "dbbd", nPID, byInven, byCell, nNum);
	}
	debugf(TEXT("SendBattleUseItem PID: (%d) Inven: (%d) Cell: (%d) nNum: (%d) "), nPID, byInven, byCell, nNum);
}

// 0x111C7290  (vtable +380, slot 95; IDB name UHuxleySubsystem::SendQuestGameData)  opcode 152 "bbdwbm", one packet per
// entry of m_QuestGameBackupData.PlayerDataArray: index, total, nPID, nLevelBP (WORD), item count (BYTE), item array
// (FItemObject {ID, Quantity}, 8 bytes each).
// EXE QUIRKS (reproduced): sent on the *active* link g_lpActiveTcpLink (0x1239A7A0) with no null / IsConnected check; the
// item count is a BYTE but the byte length is 8*Num, so more than 255 items would disagree. The member is read at +0x640
// (the header places m_QuestGameBackupData at +0x600).
void UHuxleySubsystem::SendQuestGameData()
{
	TArray<F_QuestGamePlayerBackupData_>& Players = SUBSYS_AT(F_QuestGameBackupData_, SUBSYS_QUESTGAMEBACKUPDATE_OFF).PlayerDataArray;
	INT Total = Players.Num();
	for (INT i = 0; i < Total; i++)
	{
		F_QuestGamePlayerBackupData_& Player = Players.GetTypedData()[i];
		g_lpActiveTcpLink->Send(152, "bbdwbm", i, Total, Player.nPID, Player.nLevelBP, Player.ItemDataArray.Num(),
			Player.ItemDataArray.GetTypedData(), 8 * Player.ItemDataArray.Num());
	}
}

// 0x111C7310  (execSendQuestInsertDropItemAtOnce, 0x11168460)  opcode 48 "dm": count, then count {ItemIndex, Num} INT pairs.
// EXE BUG (reproduced): the pairs go into a 200-INT stack buffer with no clamp, so IndexList longer than 100 overruns the
// stack; NumList is read with IndexList's count, never checked.
void UHuxleySubsystem::SendQuestInsertDropItemAtOnce(const TArray<INT>& IndexList, const TArray<INT>& NumList)
{
	INT Pairs[200];
	debugf(TEXT("SendQuestInsertDropItemAtOnce: ItemNum(%d)"), IndexList.Num());
	for (INT i = 0; i < IndexList.Num(); i++)
	{
		debugf(TEXT("SendQuestInsertDropItemAtOnce: ItemIndex(%d) Num(%d)"), IndexList.GetTypedData()[i], NumList.GetTypedData()[i]);
		Pairs[2 * i]     = IndexList.GetTypedData()[i];
		Pairs[2 * i + 1] = NumList.GetTypedData()[i];
	}
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(48, "dm", IndexList.Num(), Pairs, 8 * IndexList.Num());
	}
}

// 0x111C73E0  (execSendAuctionList, 0x11168540)  opcode 143 "bbbbs": category, page (the script INT is cut to a byte),
// usable, grade, search text (20 ANSI bytes max).
void UHuxleySubsystem::SendAuctionList(BYTE byCategory, INT nPage, UBOOL bUsable, BYTE byGrade, const FString& strSearch, FScriptDelegate OnAuctionList)
{
	__Delegate_AuctionList__Delegate = OnAuctionList;                      // +0xB68

	ANSICHAR Search[21];
	appMemzero(Search, sizeof(Search));
	CopyAnsiTruncate(Search, 21, *strSearch);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(143, "bbbbs", byCategory, nPage, bUsable, byGrade, Search);
	}
}

// 0x111C7500  (execSendSquadCreate, 0x111686C0)  opcode 90 "sd": squad name (32 bytes max), options.
void UHuxleySubsystem::SendSquadCreate(const FString& strName, INT nOptions, FScriptDelegate OnSquadCreate)
{
	__Delegate_SquadCreate__Delegate = OnSquadCreate;                      // +0x8EC

	ANSICHAR Name[33];
	appMemzero(Name, sizeof(Name));
	CopyAnsiTruncate(Name, 33, *strName);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(90, "sd", Name, nOptions);
	}
}

// 0x111C7610  (execSendSquadSearch, 0x111687C0)  opcode 93 "s": keyword (32 bytes max).
void UHuxleySubsystem::SendSquadSearch(const FString& strKeyword)
{
	ANSICHAR Keyword[33];
	appMemzero(Keyword, sizeof(Keyword));
	CopyAnsiTruncate(Keyword, 33, *strKeyword);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(93, "s", Keyword);
	}
}

// 0x111C76F0  (execSendLFSJoin, 0x11168860)  opcode 98 "s": comment (40 bytes max).
void UHuxleySubsystem::SendLFSJoin(const FString& strComment, FScriptDelegate OnLFSJoin)
{
	__Delegate_LFSJoin__Delegate = OnLFSJoin;                              // +0x928

	ANSICHAR Comment[41];
	appMemzero(Comment, sizeof(Comment));
	CopyAnsiTruncate(Comment, 41, *strComment);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(98, "s", Comment);
	}
}

// 0x111C7800  (execSendLFSSearch, 0x11168940)  opcode 100 "s": keyword (32 bytes max).
void UHuxleySubsystem::SendLFSSearch(const FString& strKeyword)
{
	ANSICHAR Keyword[33];
	appMemzero(Keyword, sizeof(Keyword));
	CopyAnsiTruncate(Keyword, 33, *strKeyword);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(100, "s", Keyword);
	}
}

// 0x111C78E0  (execSendListen_ReduceItem, 0x11149240)  Quest-peer item use: same local stack reduction as SendBattleUseItem
// (HuxleySubsystem.cpp:2139/2144 asserts), then opcode 116 "dbbd": nPID, inventory, cell, nNum.
// EXE QUIRKS (reproduced): no bounds check on byInven/byCell; the DeleteItem log has five %d for four arguments.
void UHuxleySubsystem::SendListen_ReduceItem(INT nPID, BYTE byInven, BYTE byCell, INT nNum)
{
	const TArray<APlayerReplicationInfo*>* pPRIArray = &GWorld->GetWorldInfo()->GRI->PRIArray;
	check(pPRIArray);                                                   // HuxleySubsystem.cpp:2139
	for (INT i = 0; i < pPRIArray->Num(); i++)
	{
		AHuxleyMultiPlayerReplicationInfo* pPRI = (AHuxleyMultiPlayerReplicationInfo*)(*pPRIArray)(i);
		check(pPRI->IsA( AHuxleyMultiPlayerReplicationInfo::StaticClass()));   // HuxleySubsystem.cpp:2144
		if (pPRI->nPID == nPID)
		{
			UHuxleyItemWrapper* pWrapper = pPRI->eventGetItemWrapper();
			FGenericItem& Item = pWrapper->m_Data.Inventories[byInven].List.GetTypedData()[byCell];
			INT nOld = Item.nCount;
			if (nOld > nNum)
			{
				debugf(TEXT("SendListen_ReduceItem PID: (%d) Inven: (%d) Cell: (%d) Num: (%d) Minus: (%d)"), nPID, byInven, byCell, nOld, nNum);
				Item.nCount -= nNum;
			}
			else if (nOld == nNum)
			{
				debugf(TEXT("SendListen_ReduceItem DeleteItem PID: (%d) Inven: (%d) Cell: (%d) Num: (%d) Old: (%d)"), nPID, byInven, byCell, nNum);   // 4 args for 5 %d, as shipped
				ItemStore_Remove(&pWrapper->m_Data, byInven, byCell);
			}
		}
	}
	debugf(TEXT("C2S_LISTEN_REDUCEITEM PID(%d) Inven(%d) Cell(%d) Num(%d)"), nPID, byInven, byCell, nNum);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(116, "dbbd", nPID, byInven, byCell, nNum);
	}
}

// 0x111C7B60  (execSendCreateRoom, 0x11169A70)  opcode 125 "sbdbbwbbs": room name (60 bytes max), max players, map,
// game type, goal time, goal score (WORD), IsPublic (1 when the password is empty), limit level (BYTE), password
// (24 bytes max).
void UHuxleySubsystem::SendCreateRoom(const FString& strRoomName, const FString& strPassword, INT nMap, BYTE byGameType, BYTE byGoalTime, INT nGoalScore, BYTE byMaxPlayerCount, INT nLimitLevel)
{
	debugf(TEXT("SCLog : SendCreateRoom roomname : %s password : %s map : %d gametype : %d goaltime : %d goalscore : %d maxplayercount : %d"),
		*strRoomName, *strPassword, nMap, byGameType, byGoalTime, nGoalScore, byMaxPlayerCount);

	ANSICHAR RoomName[64];
	appMemzero(RoomName, 61);
	CopyAnsiTruncate(RoomName, 61, *strRoomName);

	ANSICHAR Password[25];
	appMemzero(Password, sizeof(Password));
	CopyAnsiTruncate(Password, 25, *strPassword);

	UBOOL bIsPublic = strPassword.Len() == 0;
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(125, "sbdbbwbbs", RoomName, byMaxPlayerCount, nMap, byGameType, byGoalTime, nGoalScore, bIsPublic, nLimitLevel, Password);
	}
}

// 0x111C7D70  (execSendJoinRoom, 0x11169C40)  opcode 126 "bs": room id (the script INT is cut to a byte), password (24 bytes max).
void UHuxleySubsystem::SendJoinRoom(INT nRoomID, const FString& strPassword)
{
	debugf(TEXT("SCLog : SendJoinRoom roomid : %d password : %s"), nRoomID, *strPassword);

	ANSICHAR Password[25];
	appMemzero(Password, sizeof(Password));
	CopyAnsiTruncate(Password, 25, *strPassword);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(126, "bs", nRoomID, Password);
	}
}

// 0x111C7E80  (execSendClanCreate, 0x111689E0)  opcode 159 "s": clan name (40 bytes max). The exe passes the format as
// (char*)L"s", the same bytes as "s".
void UHuxleySubsystem::SendClanCreate(const FString& szClanName, FScriptDelegate OnClanCreate)
{
	__Delegate_ClanCreate__Delegate = OnClanCreate;                        // +0x9D0

	ANSICHAR ClanName[41];
	appMemzero(ClanName, sizeof(ClanName));
	CopyAnsiTruncate(ClanName, 41, *szClanName);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(159, "s", ClanName);
	}
}

// 0x111C7F90  (execSendClanDuplicateCheck, 0x11168AC0)  opcode 167 "s": clan name (40 bytes max); format again L"s".
void UHuxleySubsystem::SendClanDuplicateCheck(const FString& szClanName, FScriptDelegate OnClanDuplicateCheck)
{
	__Delegate_ClanDuplicateCheck__Delegate = OnClanDuplicateCheck;        // +0xA00

	ANSICHAR ClanName[41];
	appMemzero(ClanName, sizeof(ClanName));
	CopyAnsiTruncate(ClanName, 41, *szClanName);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(167, "s", ClanName);
	}
}

// 0x111C80A0  (execSendClanJoin, 0x11168BA0)  opcode 160 "bss": answer byte, master name (32 bytes max), clan name (40 max).
void UHuxleySubsystem::SendClanJoin(BYTE byRet, const FString& szMasterName, const FString& szClanName, FScriptDelegate OnClanJoin)
{
	__Delegate_ClanJoin__Delegate = OnClanJoin;                            // +0xA0C

	ANSICHAR MasterName[33];
	appMemzero(MasterName, sizeof(MasterName));
	CopyAnsiTruncate(MasterName, 33, *szMasterName);

	ANSICHAR ClanName[41];
	appMemzero(ClanName, sizeof(ClanName));
	CopyAnsiTruncate(ClanName, 41, *szClanName);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(160, "bss", byRet, MasterName, ClanName);
	}
}

// 0x111C8250  (execSendClanInvite, 0x11168CE0)  opcode 162 "s": player name (40 bytes max).
void UHuxleySubsystem::SendClanInvite(const FString& szReqPlayerName, FScriptDelegate OnClanInvite)
{
	__Delegate_ClanInvite__Delegate = OnClanInvite;                        // +0x9F4

	ANSICHAR PlayerName[41];
	appMemzero(PlayerName, sizeof(PlayerName));
	CopyAnsiTruncate(PlayerName, 41, *szReqPlayerName);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(162, "s", PlayerName);
	}
}

// 0x111C8360  (execSendClanNotice, 0x11168DC0)  opcode 165 "s": notice text (60 bytes max; the buffer is 64 but only 61 are
// zeroed and strncpy_s is told 61).
void UHuxleySubsystem::SendClanNotice(const FString& szClanNotice, FScriptDelegate OnClanNotice)
{
	__Delegate_ClanNotice__Delegate = OnClanNotice;                        // +0xA24

	ANSICHAR Notice[64];
	appMemzero(Notice, 61);
	CopyAnsiTruncate(Notice, 61, *szClanNotice);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(165, "s", Notice);
	}
}

// 0x111C8460  (execSendClanFire, 0x11168EA0)  opcode 168 "s": member name (40 bytes max).
void UHuxleySubsystem::SendClanFire(const FString& szMemberName, FScriptDelegate OnClanFire)
{
	__Delegate_ClanFire__Delegate = OnClanFire;                            // +0xA30

	ANSICHAR MemberName[41];
	appMemzero(MemberName, sizeof(MemberName));
	CopyAnsiTruncate(MemberName, 41, *szMemberName);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(168, "s", MemberName);
	}
}

// 0x111C8570  (execSendClanEntrust, 0x11168F80)  opcode 170 "s": member name (40 bytes max).
void UHuxleySubsystem::SendClanEntrust(const FString& szMemberName, FScriptDelegate OnClanEntrust)
{
	__Delegate_ClanEntrust__Delegate = OnClanEntrust;                      // +0xA48

	ANSICHAR MemberName[41];
	appMemzero(MemberName, sizeof(MemberName));
	CopyAnsiTruncate(MemberName, 41, *szMemberName);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(170, "s", MemberName);
	}
}

// 0x111C8680  (execSendClanAppointment, 0x11169060)  opcode 172 "sb": player name (40 bytes max), grade.
void UHuxleySubsystem::SendClanAppointment(const FString& szReqPlayerName, BYTE byGrade, FScriptDelegate OnClanAppointment)
{
	__Delegate_ClanAppointment__Delegate = OnClanAppointment;              // +0xA60

	ANSICHAR PlayerName[41];
	appMemzero(PlayerName, sizeof(PlayerName));
	CopyAnsiTruncate(PlayerName, 41, *szReqPlayerName);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(172, "sb", PlayerName, byGrade);
	}
}

// 0x111C87A0  (execSendClanAppointmentInfo, 0x11169160)  opcode 173 "s": player name (40 bytes max).
void UHuxleySubsystem::SendClanAppointmentInfo(const FString& szReqPlayerName, FScriptDelegate OnClanAppointmentInfo)
{
	__Delegate_ClanAppointmentInfo__Delegate = OnClanAppointmentInfo;      // +0xA6C

	ANSICHAR PlayerName[41];
	appMemzero(PlayerName, sizeof(PlayerName));
	CopyAnsiTruncate(PlayerName, 41, *szReqPlayerName);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(173, "s", PlayerName);
	}
}

// 0x111C88B0  (execSendFriendAdd, 0x11169240)  opcode 135 "sb": friend name (32 bytes max), relation code.
void UHuxleySubsystem::SendFriendAdd(const FString& szName, BYTE byRelationCode, FScriptDelegate OnFriendAdd)
{
	__Delegate_FriendAdd__Delegate = OnFriendAdd;                          // +0xAB4

	ANSICHAR Name[33];
	appMemzero(Name, sizeof(Name));
	CopyAnsiTruncate(Name, 33, *szName);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(135, "sb", Name, byRelationCode);
	}
}

// 0x111C89C0  (execSendFriendDel, 0x11169340)  opcode 136 "s": friend name (32 bytes max).
void UHuxleySubsystem::SendFriendDel(const FString& szName, FScriptDelegate OnFriendDel)
{
	__Delegate_FriendDel__Delegate = OnFriendDel;                          // +0xAC0

	ANSICHAR Name[33];
	appMemzero(Name, sizeof(Name));
	CopyAnsiTruncate(Name, 33, *szName);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(136, "s", Name);
	}
}

// 0x111C8AD0  (execSendTransmitSend, 0x111695E0 -- the only caller; its IDB name is just sub_)  opcode 180 "dsssdbbb":
// sender PID, recipient (32 bytes max), title (30 max), content (200 max), CR (money), three item cells.
// No delegate and no member store. The three cell INTs are cut to bytes.
void UHuxleySubsystem::SendTransmitSend(INT nPID, const FString& strToName, const FString& strTitle, const FString& strContent, INT nCR, INT nCell1, INT nCell2, INT nCell3)
{
	ANSICHAR ToName[33];
	appMemzero(ToName, sizeof(ToName));
	CopyAnsiTruncate(ToName, 33, *strToName);

	ANSICHAR Title[31];
	appMemzero(Title, sizeof(Title));
	CopyAnsiTruncate(Title, 31, *strTitle);

	ANSICHAR Content[201];
	appMemzero(Content, sizeof(Content));
	CopyAnsiTruncate(Content, 201, *strContent);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(180, "dsssdbbb", nPID, ToName, Title, Content, nCR, nCell1, nCell2, nCell3);
	}
}

// 0x111C8D10  (execSendBlockPlayerAdd, 0x11169990)  opcode 190 "s": player name (32 bytes max).
void UHuxleySubsystem::SendBlockPlayerAdd(const FString& strBlockPlayerName, FScriptDelegate OnBlockPlayerAdd)
{
	__Delegate_BlockPlayerAdd__Delegate = OnBlockPlayerAdd;                // +0xC10

	ANSICHAR Name[33];
	appMemzero(Name, sizeof(Name));
	CopyAnsiTruncate(Name, 33, *strBlockPlayerName);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(190, "s", Name);
	}
}

// 0x111C8E20  (execSendPresentPayItem, 0x11169420)  opcode 197 "bssdddb": sub-type constant 2 (present), receiver name
// (32 bytes max), message (200 max), package / display / price sequence, deduct-mileage flag.
void UHuxleySubsystem::SendPresentPayItem(const FString& strReceiverName, const FString& strMessage, INT nPackageSequence, INT nDisplaySequence, INT nPriceSequence, BYTE byDeductMileageFlag, FScriptDelegate OnPresentPayItem)
{
	__Delegate_PresentPayItem__Delegate = OnPresentPayItem;                // +0xAFC

	ANSICHAR Receiver[33];
	appMemzero(Receiver, sizeof(Receiver));
	CopyAnsiTruncate(Receiver, 33, *strReceiverName);

	ANSICHAR Message[201];
	appMemzero(Message, sizeof(Message));
	CopyAnsiTruncate(Message, 201, *strMessage);
	if (CLIENT_LINK_READY())
	{
		g_lpClientTcpLink->Send(197, "bssdddb", 2, Receiver, Message, nPackageSequence, nDisplaySequence, nPriceSequence, byDeductMileageFlag);
	}
}
