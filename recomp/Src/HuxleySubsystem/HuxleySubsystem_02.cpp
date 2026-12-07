// HuxleySubsystem_02.cpp - huxleysubsystem.cpp reconstruction, slice 02 (functions idx 160-232 of huxleysubsystem.tags.tsv,
// 0x111C4640 - 0x111C6D00, huxleysubsystem.c lines 1892-3673).
// UHuxleySubsystem's native Send* functions, part 2: the client->server packets for quests (36-61), the shop/inventory
// messages (64-85), squads/LFS (88-101), the BRT/room/clan/friend/mail/block/cash-shop requests (106-197) and the account
// pre-login packets (6, 7, 10, 11, 12, 16), plus the shop-manager creator, the Connect forwarder and a few template
// instantiations (listed in the NOTES, not written here).
// Client->server framing: size, crc, type, payload; the pack letters of CClientTcpLink::Send mirror HuxleyUnpack:
//   b BYTE   w WORD   d INT   s NUL-terminated ANSI string   m raw bytes (pointer, then one INT length argument)
// Every message follows the same shape:  if (GIsClient && g_lpClientTcpLink && g_lpClientTcpLink->IsConnected()) Send(...).
// Natives that take a delegate parameter store it by value in the matching UHuxleySubsystem::__Delegate_<Name>__Delegate
// member FIRST (before the connection check), so the answer is routed even if nothing is sent. See the NOTES for the
// opcode / field / server table.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleySubsystem_02.types.h"

// The exe's inlined test at the top of every sender (short-circuit order kept).
#define HUXLEY_LINK_READY()   (GIsClient && g_lpClientTcpLink && g_lpClientTcpLink->IsConnected())

/*-----------------------------------------------------------------------------
	Globals and routines defined in other files.
-----------------------------------------------------------------------------*/

// 0x1239A7B4 (data) / 0x1239A7B8 (num): global FString, copied out by GetWebID (0x111CA460); filled from the command line
// by the launch parser 0x10903E90.
extern FString GHuxleyWebID;
// 0x1239A7AC: nonzero when Han reporting is on (set by the command-line parser 0x10904BA0); identity of the switch is a guess.
extern INT GHuxleyHanReportEnabled;
// 0x1239A7B0: INT sent as the last field of the Verify packet; 0x111C1690 returns it (probably GetPaymentType's value).
extern INT GHuxleyPaymentType;
// 0x123F1068: the in-game shop manager (see HuxleySubsystem_02.types.h).
FIGSShopManager* GIGSShopManager = NULL;   // 0x123F1068 (also used by slices 01 and 05)
// Han-report library import: posts "id=...&value=..." to the report server.
#include "HanSdk.h"

/*-----------------------------------------------------------------------------
	Quests (opcodes 36-61)
-----------------------------------------------------------------------------*/

// 0x111C4640  op 36 "d" nIndex.  Server QuestAcquireHandler: int quest index (agrees).
void UHuxleySubsystem::SendQuestAcquire(INT nIndex, FScriptDelegate OnQuestAcquire)
{
	__Delegate_QuestAcquire__Delegate = OnQuestAcquire;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(36, "d", nIndex);
}

// 0x111C46A0  op 37 "" (empty payload).  Also raises m_bRequestList (+0x430 bit 4) before storing the delegate.
void UHuxleySubsystem::SendQuestAcquireList(FScriptDelegate OnQuestList)
{
	m_bRequestList = TRUE;
	__Delegate_QuestAcquireList__Delegate = OnQuestList;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(37, "");
}

// 0x111C4700  op 38 "".  Same m_bRequestList side effect as SendQuestAcquireList.
void UHuxleySubsystem::SendQuestCompletionList(FScriptDelegate OnQuestList)
{
	m_bRequestList = TRUE;
	__Delegate_QuestCompletionList__Delegate = OnQuestList;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(38, "");
}

// 0x111C4760  op 44 "d" nIndex.
void UHuxleySubsystem::SendQuestRetire(INT nIndex, FScriptDelegate OnQuestRetire)
{
	__Delegate_QuestRetire__Delegate = OnQuestRetire;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(44, "d", nIndex);
}

// 0x111C47C0  op 54 "ddbbbdddddd": PID, Index, Rally, MaxRally, Complete, SquadBP, BP, QT, Killed, Spawned, PlayTime.
// Note SquadBP (the LAST script parameter) goes on the wire BEFORE nBP/nQT.
void UHuxleySubsystem::SendQuestListenRallyPoint(INT nPID, INT nIndex, BYTE byRallyPoint, BYTE byMaxRallyPoint, BYTE byComplete,
	INT nBP, INT nQT, FScriptDelegate OnQuestRallyPoint, INT NumOfKilledMonsters, INT NumOfSpawnedMonsters, INT PlayTime, INT SquadBP)
{
	__Delegate_QuestRallyPoint__Delegate = OnQuestRallyPoint;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(54, "ddbbbdddddd", nPID, nIndex, byRallyPoint, byMaxRallyPoint, byComplete, SquadBP, nBP, nQT,
			NumOfKilledMonsters, NumOfSpawnedMonsters, PlayTime);
}

// 0x111C4850  op 55 "ddbbb": PID, Index, Objective, Count, Visible (the last three are INT parameters sent as bytes).
// The "$$$$" debug line is logged AFTER the send and even when nothing was sent; bVisible is not logged.
void UHuxleySubsystem::SendQuestListenObjective(INT nPID, INT nIndex, INT nObjective, INT nCount, UBOOL bVisible, FScriptDelegate OnQuestObjective)
{
	__Delegate_QuestObjectiveComplete__Delegate = OnQuestObjective;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(55, "ddbbb", nPID, nIndex, nObjective, nCount, bVisible);
	GLog->Logf(TEXT("$$$$ nPID = %d, nIndex = %d, nObjective = %d, nCount = %d"), nPID, nIndex, nObjective, nCount);
}

// 0x111C48E0  op 45 "db": quest index, reward-item slot (INT parameter sent as a byte).
void UHuxleySubsystem::SendQuestComplete(INT nIndex, FScriptDelegate OnQuestComplete, INT nItemSlot)
{
	__Delegate_QuestComplete__Delegate = OnQuestComplete;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(45, "db", nIndex, nItemSlot);
}

// 0x111C4950  op 61 "d" nPID (the exe's format string is the wide literal L"d", whose bytes read as "d").
void UHuxleySubsystem::SendQuestListenSpawn(INT nPID, FScriptDelegate OnQuestSpawn)
{
	__Delegate_QuestSpawn__Delegate = OnQuestSpawn;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(61, "d", nPID);
}

// 0x111C49B0  = SendDiagnosticsResult(GetPlayerPID(), ErrCode); the script event GetPlayerPID is inlined (FindFunctionChecked +
// ProcessEvent through vtable slot 61).
void UHuxleySubsystem::RequestListenDiagnostics(INT ErrCode)
{
	SendDiagnosticsResult(eventGetPlayerPID(), ErrCode);
}

/*-----------------------------------------------------------------------------
	Inventory / shop messages (opcodes 64-85, 144-151)
-----------------------------------------------------------------------------*/

// 0x111C4A00  op 64 "dbd": item id, cell, count.
void UHuxleySubsystem::_SendMsgBuyItem(INT nItemID, BYTE byCell, INT nNum)
{
	GLog->Logf(TEXT("_SendMsgBuyItem: ItemIndex(%d) Cell(%d) Num(%d)"), nItemID, byCell, nNum);
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(64, "dbd", nItemID, byCell, nNum);
}

// 0x111C4A70  op 65 "bd": cell, count.
void UHuxleySubsystem::_SendMsgSellItem(BYTE byCell, INT nNum)
{
	GLog->Logf(TEXT("_SendMsgSellItem: Cell(%d) Num(%d)"), byCell, nNum);
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(65, "bd", byCell, nNum);
}

// 0x111C4AD0  op 66 "bbd": inventory, cell, count.
void UHuxleySubsystem::_SendMsgDropItem(BYTE byInven, BYTE byCell, INT nNum)
{
	GLog->Logf(TEXT("_SendMsgDropItem: Inven(%d) Cell(%d) Num(%d)"), byInven, byCell, nNum);
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(66, "bbd", byInven, byCell, nNum);
}

// 0x111C4B40  op 76 "bbbw": inventory, cell1, cell2, count (WORD on the wire).
void UHuxleySubsystem::_SendMsgSwapItem_InSameInven(BYTE byInven, BYTE byCell1, BYTE byCell2, INT nNum)
{
	GLog->Logf(TEXT("_SendMsgSwapItem_InSameInven: Inven(%d) Cell1(%d) Cell2(%d) Num(%d)"), byInven, byCell1, byCell2, nNum);
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(76, "bbbw", byInven, byCell1, byCell2, nNum);
}

// 0x111C4BB0  op 146 "bbd": main cell, bid period, sell price (price is the SECOND script parameter, last on the wire).
void UHuxleySubsystem::SendAuctionRegister(BYTE byMainCell, INT nSellPrice, BYTE byBidPeriod, FScriptDelegate OnAuctionRegister)
{
	__Delegate_AuctionRegister__Delegate = OnAuctionRegister;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(146, "bbd", byMainCell, byBidPeriod, nSellPrice);
}

// 0x111C4C20  op 144 "d" page.  Stores into the AuctionList delegate (SendAuctionList itself is in another slice).
void UHuxleySubsystem::SendAuctionListMine(INT nPage, FScriptDelegate OnAuctionList)
{
	__Delegate_AuctionList__Delegate = OnAuctionList;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(144, "d", nPage);
}

// 0x111C4C80  op 147 "d" index.
void UHuxleySubsystem::SendAuctionRegisterCancel(INT nIndex, FScriptDelegate OnAuctionRegisterCancel)
{
	__Delegate_AuctionRegisterCancel__Delegate = OnAuctionRegisterCancel;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(147, "d", nIndex);
}

// 0x111C4CE0  op 148 "db": index, category.
void UHuxleySubsystem::SendAuctionBid(INT nIndex, BYTE byCategory, FScriptDelegate OnAuctionBid)
{
	__Delegate_AuctionBid__Delegate = OnAuctionBid;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(148, "db", nIndex, byCategory);
}

// 0x111C4D50  op 151 "".
void UHuxleySubsystem::SendAuctionCheckTimeOut(FScriptDelegate OnAuctionCheckTimeout)
{
	__Delegate_AuctionCheckTimeout__Delegate = OnAuctionCheckTimeout;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(151, "");
}

/*-----------------------------------------------------------------------------
	Squads / looking-for-squad (opcodes 88-101)
-----------------------------------------------------------------------------*/

// 0x111C4DB0  op 88 "b": page (INT parameter, one byte on the wire; the server calls it page direction).
void UHuxleySubsystem::SendSquadList(INT nPage, FScriptDelegate OnSquadList)
{
	__Delegate_SquadList__Delegate = OnSquadList;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(88, "b", nPage);
}

// 0x111C4E10  op 89 "".
void UHuxleySubsystem::SendSquadMemberList(FScriptDelegate OnSquadMemberList)
{
	__Delegate_SquadMemberList__Delegate = OnSquadMemberList;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(89, "");
}

// 0x111C4E70  op 91 "d" key.
void UHuxleySubsystem::_SendSquadJoin(INT nKey, FScriptDelegate OnSquadJoin)
{
	__Delegate_SquadJoin__Delegate = OnSquadJoin;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(91, "d", nKey);
}

// 0x111C4ED0  op 92 "".
void UHuxleySubsystem::SendSquadSecession(FScriptDelegate OnSquadSecession)
{
	__Delegate_SquadSecession__Delegate = OnSquadSecession;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(92, "");
}

// 0x111C4F30  op 97 "b" page (INT parameter, one byte on the wire).
void UHuxleySubsystem::SendLFSList(INT nPage, FScriptDelegate OnLFSList)
{
	__Delegate_LFSList__Delegate = OnLFSList;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(97, "b", nPage);
}

// 0x111C4F90  op 99 "".
void UHuxleySubsystem::SendLFSSecession(FScriptDelegate OnLFSSecession)
{
	__Delegate_LFSSecession__Delegate = OnLFSSecession;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(99, "");
}

// 0x111C4FF0  op 101 "d" pid.
void UHuxleySubsystem::SendLFSPlayerInfo(INT nPID, FScriptDelegate OnLFSPlayerInfo)
{
	__Delegate_LFSPlayerInfo__Delegate = OnLFSPlayerInfo;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(101, "d", nPID);
}

/*-----------------------------------------------------------------------------
	Trade, crafting, skills, BRT, licence, rooms
-----------------------------------------------------------------------------*/

// 0x111C5050  op 78 "bd": trade sub-op 0 (ask), pid.  The script event OnTradeAskMessage(nPID) is raised FIRST (the local
// "you asked X to trade" line), inlined as FindFunctionChecked + ProcessEvent through vtable slot 61.
void UHuxleySubsystem::SendTradeAsk(INT nPID)
{
	eventOnTradeAskMessage(nPID);
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(78, "bd", 0, nPID);
}

// 0x111C50D0  op 83 "".
void UHuxleySubsystem::SendRequestCraftRecipe(FScriptDelegate OnRequestCraftRecipe)
{
	__Delegate_RequestCraftRecipe__Delegate = OnRequestCraftRecipe;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(83, "");
}

// 0x111C5130  op 75 "bb": the two skill slots (INT parameters, bytes on the wire).
void UHuxleySubsystem::SendUpdate_SkillSlot(INT nSkillSlot1, INT nSkillSlot2)
{
	GLog->Logf(TEXT("SendUpdate_SkillSlot SkillSlot1(%d) SkillSlot2(%d)"), nSkillSlot1, nSkillSlot2);
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(75, "bb", nSkillSlot1, nSkillSlot2);
}

// 0x111C5190  op 106 "m16": the four INT parameters are sent as one raw 16-byte block (= "dddd" on the wire).
void UHuxleySubsystem::SendBRTLeave(INT InAvgPing, INT InMaxPing, INT InAvgFPS, INT InMinFPS)
{
	INT Report[4];
	Report[0] = InAvgPing;
	Report[1] = InMaxPing;
	Report[2] = InAvgFPS;
	Report[3] = InMinFPS;
	GLog->Logf(TEXT("SendBRTLeave( AvgPing:%d, MaxPing:%d, AvgFPS:%d, MinFPS:%d)"), InAvgPing, InMaxPing, InAvgFPS, InMinFPS);
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(106, "m", Report, 16);
}

// 0x111C5210  op 107 "".  The log line still carries the old "Simul" name.
void UHuxleySubsystem::SendBRTForcedStart()
{
	GLog->Logf(TEXT("SendSimulForcedStart "));
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(107, "");
}

// 0x111C5260  op 115 "".  Name by position (the script declares SendBRTFinish after SendBRTForcedStart) - a guess: the
// exe sends op 115 from three places (this, SendBattleResult_Secret, and the state-checked 0x111C4470) and logs the same text.
void UHuxleySubsystem::SendBRTFinish()
{
	GLog->Logf(TEXT("C2S_SIMUL_LISTEN_FINISH"));
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(115, "");
}

// 0x111C52B0  op 85 "bd": Plus = 1 (always), licence id.
void UHuxleySubsystem::_SendMsgGetLicense(INT nItemIndex)
{
	GLog->Logf(TEXT("_SendMsgGetLicense Plus(%d) License(%d)"), 1, nItemIndex);
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(85, "bd", 1, nItemIndex);
}

// 0x111C5310  op 129 "dbwbbb": map, game type, goal score (WORD), goal time, max players, limit class.
void UHuxleySubsystem::SendChangeRoomInfo(INT nMap, BYTE byGameType, INT nGoalScore, BYTE byGoalTime, INT nMaxPlayer, INT nLimitClass)
{
	GLog->Logf(TEXT("SCLog : SendChangeRoomInfo map : %d gametype : %d goalscore : %d goaltime : %d MaxPlayer : %d LimitClass : %d"),
		nMap, byGameType, nGoalScore, byGoalTime, nMaxPlayer, nLimitClass);
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(129, "dbwbbb", nMap, byGameType, nGoalScore, byGoalTime, nMaxPlayer, nLimitClass);
}

/*-----------------------------------------------------------------------------
	Clan (opcodes 161-176), friends (137), mail (178), block list (189, 191)
-----------------------------------------------------------------------------*/

// 0x111C53A0  op 161 "".
void UHuxleySubsystem::SendClanSecede(FScriptDelegate OnClanSecede)
{
	__Delegate_ClanSecede__Delegate = OnClanSecede;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(161, "");
}

// 0x111C5400  op 163 "".
void UHuxleySubsystem::SendClanInfo(FScriptDelegate OnClanInfo)
{
	__Delegate_ClanInfo__Delegate = OnClanInfo;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(163, "");
}

// 0x111C5460  op 164 "".
void UHuxleySubsystem::SendClanMember(FScriptDelegate OnClanMember)
{
	__Delegate_ClanMember__Delegate = OnClanMember;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(164, "");
}

// 0x111C54C0  op 169 "".
void UHuxleySubsystem::SendClanMyInfo(FScriptDelegate OnClanMyInfo)
{
	__Delegate_ClanMyInfo__Delegate = OnClanMyInfo;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(169, "");
}

// 0x111C5520  op 171 "d" clan mark.
void UHuxleySubsystem::SendClanMark(INT nClanMark, FScriptDelegate OnClanMark)
{
	__Delegate_ClanMark__Delegate = OnClanMark;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(171, "d", nClanMark);
}

// 0x111C5580  op 174 "bbbbbbbbbb": ten permission bytes.
void UHuxleySubsystem::SendClanPermission(BYTE byP0, BYTE byP1, BYTE byP2, BYTE byP3, BYTE byP4, BYTE byP5, BYTE byP6, BYTE byP7,
	BYTE byP8, BYTE byP9, FScriptDelegate OnClanPermission)
{
	__Delegate_ClanPermission__Delegate = OnClanPermission;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(174, "bbbbbbbbbb", byP0, byP1, byP2, byP3, byP4, byP5, byP6, byP7, byP8, byP9);
}

// 0x111C5620  op 175 "".
void UHuxleySubsystem::SendClanPermissionInfo(FScriptDelegate OnClanPermissionInfo)
{
	__Delegate_ClanPermissionInfo__Delegate = OnClanPermissionInfo;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(175, "");
}

// 0x111C5680  op 176 "dddd": battle medal id/count, guard medal id/count.
void UHuxleySubsystem::SendClanContribution(INT nBattleMedalID, INT nBMedalCount, INT nGuardMedalID, INT nGMedalCount, FScriptDelegate OnClanContribution)
{
	__Delegate_ClanContribution__Delegate = OnClanContribution;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(176, "dddd", nBattleMedalID, nBMedalCount, nGuardMedalID, nGMedalCount);
}

// 0x111C56F0  op 137 "".
void UHuxleySubsystem::SendFriendList(FScriptDelegate OnFriendList)
{
	__Delegate_FriendList__Delegate = OnFriendList;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(137, "");
}

// 0x111C5750  op 178 "b" page (INT parameter, one byte on the wire; the server calls it page direction).
void UHuxleySubsystem::SendTransmitList(INT nPage, FScriptDelegate OnTransmitList)
{
	__Delegate_TransmitList__Delegate = OnTransmitList;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(178, "b", nPage);
}

// 0x111C57B0  op 189 "".
void UHuxleySubsystem::SendBlockPlayerList(FScriptDelegate OnBlockPlayerList)
{
	__Delegate_BlockPlayerList__Delegate = OnBlockPlayerList;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(189, "");
}

// 0x111C5810  op 191 "d" blocked player's PID.
void UHuxleySubsystem::SendBlockPlayerDelete(INT nBlockPlayerPID, FScriptDelegate OnBlockPlayerDelete)
{
	__Delegate_BlockPlayerDelete__Delegate = OnBlockPlayerDelete;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(191, "d", nBlockPlayerPID);
}

// 0x111C5870  EXE QUIRK: stores the delegate and sends NOTHING (no opcode, no connection test). The script's
// RequestQuestResult therefore never asks the server; the delegate fires only if something else raises it.
void UHuxleySubsystem::RequestQuestResult(INT QuestIndex, FScriptDelegate Callback)
{
	__Delegate_OnReceivedQuestResult__Delegate = Callback;
}

/*-----------------------------------------------------------------------------
	Cash shop (all op 197, first byte = sub-type)
-----------------------------------------------------------------------------*/

// 0x111C58A0  op 197 "b" 0 (CashInfo).
void UHuxleySubsystem::SendCashInfo(FScriptDelegate OnCashInfo)
{
	__Delegate_CashInfo__Delegate = OnCashInfo;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(197, "b", 0);
}

// 0x111C5900  op 197 "bb" 3 (QueryStorage), page.
void UHuxleySubsystem::SendQueryStorage(BYTE byNowPage, FScriptDelegate OnQueryStorage)
{
	__Delegate_QueryStorage__Delegate = OnQueryStorage;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(197, "bb", 3, byNowPage);
}

// 0x111C5970  op 197 "bdddb" 1 (Buy), package seq, product display seq, price seq, deduct-mileage flag.
void UHuxleySubsystem::SendBuyPayItem(INT nPackageSeq, INT nProductDisplaySeq, INT nPriceSeq, BYTE byDeductMileageFlag, FScriptDelegate OnBuyPayItem)
{
	__Delegate_BuyPayItem__Delegate = OnBuyPayItem;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(197, "bdddb", 1, nPackageSeq, nProductDisplaySeq, nPriceSeq, byDeductMileageFlag);
}

// 0x111C59E0  op 197 "bddb" 7 (UseItem), storage seq, storage item seq, item type.
void UHuxleySubsystem::SendUsePayItem(INT nStorageSeq, INT nStorageItemSeq, BYTE byItemType, FScriptDelegate OnUsePayItem)
{
	__Delegate_UsePayItem__Delegate = OnUsePayItem;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(197, "bddb", 7, nStorageSeq, nStorageItemSeq, byItemType);
}

// 0x111C5A50  op 197 "b" 10 (Version).
void UHuxleySubsystem::SendShopVersionInfo(FScriptDelegate OnShopVersionInfo)
{
	__Delegate_ShopVersionInfo__Delegate = OnShopVersionInfo;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(197, "b", 10);
}

// 0x111C5AB0  op 197 "b" 17 (CanIOpenInGameShop).
void UHuxleySubsystem::SendCanIOpenInGameShop(FScriptDelegate OnCanIOpenInGameShop)
{
	__Delegate_CanIOpenInGameShop__Delegate = OnCanIOpenInGameShop;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(197, "b", 17);
}

/*-----------------------------------------------------------------------------
	Shop manager creator (called by LoadShopScript, 0x111C9xxx)
-----------------------------------------------------------------------------*/

// 0x111C5B10  cdecl, 5 args.  szHost / szRemotePath are the shop server address and the remote script path (ANSI, from
// LoadShopScript's FStrings); the version triple is m_stShopVersionInfo truncated to 16 bits.  Builds
// "<appBaseDir>ShopScript" as the local download file, creates the global manager on first use and (re)initialises it for
// an HTTP download (bHttp = 1, empty user/password, 4000 ms timeout) EVERY time it is called.
// Quirks: the byte count for the ACP conversion is measured with CP_UTF8 (a path that is shorter in UTF-8 than in the ACP is
// truncated), and "ShopScript" is appended with strcpy without a length check into the 512-byte buffer.
FIGSShopManager* IGS_CreateShopManager(const ANSICHAR* szHost, const ANSICHAR* szRemotePath, SWORD nZone, SWORD nYear, SWORD nYearID)
{
	ANSICHAR szLocalFile[512];
	appMemzero(szLocalFile, sizeof(szLocalFile));
	INT nBytes = WideCharToMultiByte(CP_UTF8, 0, appBaseDir(), -1, NULL, 0, NULL, NULL);
	WideCharToMultiByte(CP_ACP, 0, appBaseDir(), -1, szLocalFile, nBytes, NULL, NULL);
	strcpy(szLocalFile + strlen(szLocalFile), "ShopScript");

	if (!GIGSShopManager)
	{
		GIGSShopManager = new FIGSShopManager();		// exe: GMalloc->Malloc(2248, 8) + 0x11953800
	}

	FIGSShopVersion Version;
	Version.nZone = (WORD)nZone;
	Version.nYear = (WORD)nYear;
	Version.nYearID = (WORD)nYearID;
	GIGSShopManager->Init(1, szHost, "", "", szRemotePath, szLocalFile, Version, 4000);
	return GIGSShopManager;
}

// 0x111C5C90  generated: element address of a TArray<INT> (Data + 4 * Index, no bounds check).
// 0x111C5CA0  generated: element address of a 20-byte-element TArray (Data + 20 * Index, no bounds check).
// 0x111C5CB0  generated: Cast<UHuxleyWordFilter>(UObject*) (IsA walk with the lazily fetched class 0x123EEBD8).
// 0x111C5D10  generated: Cast<UHuxleyProfileSettings>(UObject*) (class 0x123F118C, defined in huxleyui.cpp).
// 0x111C5EB0  generated: TArray<T>::~TArray / Empty (destructs elements through 0x111C39F0, frees, zeroes).
// 0x111C5FA0  generated: TArray<T>::Num().
// 0x111C5FB0 .. 0x111C65A0  generated: TArray<T>::Remove(Index, Count) for element sizes 16, 12, 4, 8, 16, 12.

/*-----------------------------------------------------------------------------
	Connection and account packets
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111C66D0  forwards to CClientTcpLink slot 32 (Connect, +0x80) with the string or "" when empty. `this` is not used; the
// exe does not test IsConnected here and returns whatever the link's Connect returns (script signature is void).
void UHuxleySubsystem::Connect(const FString& strIP, INT nPort)
{
	if (GIsClient && g_lpClientTcpLink)
		g_lpClientTcpLink->Connect(*strIP, nPort);
}
#endif

// 0x111C6720  Han report: when GHuxleyHanReportEnabled, posts "id=<WebID>&value=<nCode>" through HanReportSendPosLog.
void UHuxleySubsystem::SendHanReport(INT nCode)
{
	if (GHuxleyHanReportEnabled)
	{
		ANSICHAR Buffer[512];
		appMemzero(Buffer, sizeof(Buffer));
		sprintf_s(Buffer, 512, "id=%s&value=%d", TCHAR_TO_ANSI(*GHuxleyWebID), nCode);
		HanReportSendPosLog(Buffer);
	}
}

// 0x111C67F0  op 6 "ss": account id (at most 20 ANSI chars), password (at most 12) - copied truncating into 21 / 13 byte buffers.
void UHuxleySubsystem::SendNewMember(const FString& strID, const FString& strPW)
{
	ANSICHAR szID[21];
	ANSICHAR szPW[13];
	appMemzero(szID, sizeof(szID));
	strncpy_s(szID, 21, TCHAR_TO_ANSI(*strID), _TRUNCATE);
	appMemzero(szPW, sizeof(szPW));
	strncpy_s(szPW, 13, TCHAR_TO_ANSI(*strPW), _TRUNCATE);
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(6, "ss", szID, szPW);
}

// 0x111C6950  op 7 "ss": same truncation as SendNewMember (id 20, password 12 ANSI chars).
void UHuxleySubsystem::SendLogin(const FString& strID, const FString& strPWD)
{
	ANSICHAR szID[21];
	ANSICHAR szPWD[13];
	appMemzero(szID, sizeof(szID));
	strncpy_s(szID, 21, TCHAR_TO_ANSI(*strID), _TRUNCATE);
	appMemzero(szPWD, sizeof(szPWD));
	strncpy_s(szPWD, 13, TCHAR_TO_ANSI(*strPWD), _TRUNCATE);
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(7, "ss", szID, szPWD);
}

// 0x111C6AB0  op 10 "bdsd": isPC (byte), UID, the id string (NOT truncated), then the global at 0x1239A7B0.
void UHuxleySubsystem::SendVerify(UBOOL bIsPC, INT nUID, const FString& strID)
{
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(10, "bdsd", bIsPC, nUID, TCHAR_TO_ANSI(*strID), GHuxleyPaymentType);
}

// 0x111C6BB0  op 16 "".
void UHuxleySubsystem::SendPossibleCreateCamp(FScriptDelegate OnPossibleCreateCamp)
{
	__Delegate_PossibleCreateCamp__Delegate = OnPossibleCreateCamp;
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(16, "");
}

// 0x111C6C10  op 11 "sbm": character name (at most 32 ANSI chars, 33-byte buffer), species/slot index, then the raw 25-byte
// F_Custom_ appearance block (m = pointer + length).
void UHuxleySubsystem::SendPlayerCreate(const FString& strName, INT nIndex, F_Custom_ stCustom)
{
	ANSICHAR szName[33];
	appMemzero(szName, sizeof(szName));
	strncpy_s(szName, 33, TCHAR_TO_ANSI(*strName), _TRUNCATE);
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(11, "sbm", szName, nIndex, &stCustom, 25);
}

// 0x111C6D00  op 12 "ds": PID, SSN string (not truncated).
void UHuxleySubsystem::SendPlayerDelete(INT nPID, const FString& strSSN)
{
	if (HUXLEY_LINK_READY())
		g_lpClientTcpLink->Send(12, "ds", nPID, TCHAR_TO_ANSI(*strSSN));
}
