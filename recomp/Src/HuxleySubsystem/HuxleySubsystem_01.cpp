// HuxleySubsystem_01.cpp - huxleysubsystem.cpp reconstruction, slice 01 (idx 1-159, 0x111C1A70 - 0x111C45E0,
// huxleysubsystem.c lines 1-1891).
// Almost all real code here is the client->server packet senders: UHuxleySubsystem::SendXxx native bodies (the exec
// thunks are in HuxleyGame_NN.cpp and give each body's name: "body 0x111C...").
// Every sender is `if (GIsClient && g_lpClientTcpLink && g_lpClientTcpLink->IsConnected()) g_lpClientTcpLink->Send(op, fmt, ...)`
// (IsConnected = CClientTcpLink vtable +0x7C, Send = vtable +0x10). Pack letters mirror HuxleyUnpack: b BYTE, w WORD,
// d INT (a "b" argument is the low byte of the int that is passed). The senders do not use `this` unless noted.
// See HuxleySubsystem_01.NOTES.md.
#include <time.h>
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleySubsystem_01.types.h"

// Send only if the account link exists and is connected (the open-coded test in every sender).
#define HX_SEND(...) \
	do { if (GIsClient && g_lpClientTcpLink) { if (g_lpClientTcpLink->IsConnected()) g_lpClientTcpLink->Send(__VA_ARGS__); } } while (0)

// ---- helpers outside this slice ----
extern FHuxleyTcpLink* g_lpServerTcpLink;      // 0x123F...? (dedicated-server link; used by SendBattleRemainTime). 64BIT: pointer
extern FIGSShopManager* GIGSShopManager;     // 0x123F1068
// 0x10B74E40: called (result unused) right after GWorld->GetWorldInfo() in SendMoveMapSilent. It tests a dword in GWorld
// and, when set, releases the object it refers to and clears it. Purpose unknown.
extern UObject* sub_10B74E40();
// 0x11951FA0/0x119509C0/0x11952220 (+ dtor 0x119509D0): lookup of nProductSeq in the shop manager's item map, yielding
// the item-index string that IGS_GetItemIndex runs atoi() on. STL map/CString internals, not reconstructed here.
extern void IGSShopManager_FindItemString(FIGSShopManager* Manager, INT nProductSeq, ANSICHAR* OutString);
// 0x10BD7F60 (UnController.cpp:2713): AGameReplicationInfo::GetEncodeInt(emType, nEncode) = nEncode / EncodeMagicNumber[emType]
// (checks emType < UCONST_ENCODE_MAX = 8). Native of the script class; declared here for the 3240 engine.
#if RECOMP_ENGINE_3240
#define HX_GET_ENCODE_INT(GRI, emType, nEncode) ((GRI)->GetEncodeInt((emType), (nEncode)))
#else
#define HX_GET_ENCODE_INT(GRI, emType, nEncode) ((nEncode) / ((INT*)((BYTE*)(GRI) + 0x254))[(emType)])
#endif

/*-----------------------------------------------------------------------------
	UHuxleySubsystem - city / battle / quest senders
-----------------------------------------------------------------------------*/

// 0x111C1A70 [SendMoveMapSilent]  op 138 "bb"  (nIndex, nPosition). Server: MoveMapHandler (map byte, position byte) - agrees.
void UHuxleySubsystem::SendMoveMapSilent(INT nIndex, INT nPosition)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);		// HuxleySubsystem.cpp:466
	GWorld->GetWorldInfo();	// 0x10AD0BF0, result unused
	sub_10B74E40();
	HX_SEND(138, "bb", nIndex, nPosition);
}

// 0x111C1B30 [SendMoveMapReturn]  op 139 ""
void UHuxleySubsystem::SendMoveMapReturn()
{
	HX_SEND(139, "");
}

// 0x111C1B70 [SendVisible]  op 23 "b"
void UHuxleySubsystem::SendVisible(UBOOL bVisible)
{
	HX_SEND(23, "b", bVisible);
}

// 0x111C1BB0 [SendParameter]  op 24 "bd"  (emParameter, nValue)
void UHuxleySubsystem::SendParameter(BYTE emParameter, INT nValue)
{
	HX_SEND(24, "bd", emParameter, nValue);
}

// 0x111C1C00 [SendPosition]  op 25 "b"
void UHuxleySubsystem::SendPosition(INT nPosition)
{
	HX_SEND(25, "b", nPosition);
}

// 0x111C1C40 [SendBattleEnter]  op 27 "b"
void UHuxleySubsystem::SendBattleEnter(INT nAxis)
{
	HX_SEND(27, "b", nAxis);
}

// 0x111C1C80 [SendBattleLeave]  op 28 ""
void UHuxleySubsystem::SendBattleLeave()
{
	HX_SEND(28, "");
}

// 0x111C1CC0 [SendBattleIntrusion]  op 29 "b"
void UHuxleySubsystem::SendBattleIntrusion(INT nAxis)
{
	HX_SEND(29, "b", nAxis);
}

// 0x111C1D00 [SendBattleRemainTime]  op 12 "d" on the DEDICATED-SERVER link (g_lpServerTcpLink, Send = vtable +16), not the
// client link. Only legal when the world's NetMode is NM_DedicatedServer (HuxleySubsystem.cpp:919).
void UHuxleySubsystem::SendBattleRemainTime(INT nRemainingTime)
{
	check(NM_DedicatedServer == GWorld->GetWorldInfo()->NetMode);	// HuxleySubsystem.cpp:919
	if (g_lpServerTcpLink)
		g_lpServerTcpLink->Send(12, "d", nRemainingTime);
}

// 0x111C1D90 [SendBattleQuestCheck]  op 32 "db"  (nIndex, byDifficultyLevel)
void UHuxleySubsystem::SendBattleQuestCheck(INT nIndex, BYTE byDifficultyLevel)
{
	HX_SEND(32, "db", nIndex, byDifficultyLevel);
}

// 0x111C1DE0 [SendQuestCheck]  op 33 "db"
void UHuxleySubsystem::SendQuestCheck(INT nIndex, BYTE byDifficultyLevel)
{
	HX_SEND(33, "db", nIndex, byDifficultyLevel);
}

// 0x111C1E30 [SendQuestDecisionAnswer]  op 34 "db"
void UHuxleySubsystem::SendQuestDecisionAnswer(INT nIndex, BYTE byAnswer)
{
	HX_SEND(34, "db", nIndex, byAnswer);
}

// 0x111C1E80 [SendQuestStart]  op 119 "d"
void UHuxleySubsystem::SendQuestStart(INT nQuestIndex)
{
	HX_SEND(119, "d", nQuestIndex);
}

// 0x111C1EC0 [SendQuestCreate]  op 39 "db"
void UHuxleySubsystem::SendQuestCreate(INT nIndex, BYTE byDifficultyLevel)
{
	HX_SEND(39, "db", nIndex, byDifficultyLevel);
}

// 0x111C1F10 [SendQuestEnter]  op 40 "d"
void UHuxleySubsystem::SendQuestEnter(INT nKey)
{
	HX_SEND(40, "d", nKey);
}

// 0x111C1F50 [SendQuestLeave]  op 41 "ww"  (nZoneIndex, nAreaIndex as 16-bit; 0xFFFF = script -1)
void UHuxleySubsystem::SendQuestLeave(INT nZoneIndex, INT nAreaIndex)
{
	HX_SEND(41, "ww", nZoneIndex, nAreaIndex);
}

// 0x111C1FA0 [SendQuestShare]  op 42 "d"
void UHuxleySubsystem::SendQuestShare(INT nIndex)
{
	HX_SEND(42, "d", nIndex);
}

// 0x111C1FE0 [SendQuestShareConsent]  op 43 "dd"  (nPID, nIndex)
void UHuxleySubsystem::SendQuestShareConsent(INT nPID, INT nIndex)
{
	HX_SEND(43, "dd", nPID, nIndex);
}

// 0x111C2030 [SendQuestInsertItem]  op 46 "dd"
void UHuxleySubsystem::SendQuestInsertItem(INT nIndex, INT nNum)
{
	HX_SEND(46, "dd", nIndex, nNum);
}

// 0x111C2080 [SendQuestInsertDropItem]  op 47 "dd"
void UHuxleySubsystem::SendQuestInsertDropItem(INT nIndex, INT nNum)
{
	HX_SEND(47, "dd", nIndex, nNum);
}

// 0x111C20D0 [SendQuestReduceItem]  op 50 "dd"
void UHuxleySubsystem::SendQuestReduceItem(INT nIndex, INT nNum)
{
	HX_SEND(50, "dd", nIndex, nNum);
}

// 0x111C2120 [SendDiagnosticsResult]  QUIRK: in MMO state 3 (MMO_STATE_BATTLE) it sends op 28 (the BattleLeave packet,
// empty) instead of the diagnostics report; otherwise op 62 "db" (ClientPID, ErrCode as byte). Uses this->m_emMMOState (+0x435).
void UHuxleySubsystem::SendDiagnosticsResult(INT ClientPID, INT ErrCode)
{
	if (m_emMMOState == MMO_STATE_BATTLE)
	{
		HX_SEND(28, "");
	}
	else
	{
		HX_SEND(62, "db", ClientPID, ErrCode);
	}
}

/*-----------------------------------------------------------------------------
	Inventory / equipment senders
-----------------------------------------------------------------------------*/

// 0x111C21B0 [_SendMsgEquipBelt]  op 69 "b"  (byMainCell)
void UHuxleySubsystem::_SendMsgEquipBelt(BYTE byMainCell)
{
	HX_SEND(69, "b", byMainCell);
}

// 0x111C21F0 [_SendAlignInventory]  op 84 "" (same opcode as _SendMsgItemArrange)
void UHuxleySubsystem::_SendAlignInventory()
{
	HX_SEND(84, "");
}

// 0x111C2230 [_SendMsgEquipArmor]  op 67 "bb"
void UHuxleySubsystem::_SendMsgEquipArmor(BYTE byArmorCell, BYTE byMailCell)
{
	HX_SEND(67, "bb", byArmorCell, byMailCell);
}

// 0x111C2280 [_SendMsgEquipWeapon]  op 68 "bb"
void UHuxleySubsystem::_SendMsgEquipWeapon(BYTE WeaponCell, BYTE byMailCell)
{
	HX_SEND(68, "bb", WeaponCell, byMailCell);
}

// 0x111C22D0 [_SendMsgTakeOffBelt]  op 72 "b"
void UHuxleySubsystem::_SendMsgTakeOffBelt(BYTE byMainCell)
{
	HX_SEND(72, "b", byMainCell);
}

// 0x111C2310 [_SendMsgTakeOffArmor]  op 70 "bb"
void UHuxleySubsystem::_SendMsgTakeOffArmor(BYTE byArmorCell, BYTE byMainCell)
{
	HX_SEND(70, "bb", byArmorCell, byMainCell);
}

// 0x111C2360 [_SendMsgTakeOffWeapon]  op 71 "bb"
void UHuxleySubsystem::_SendMsgTakeOffWeapon(BYTE byWeaponCell, BYTE byMainCell)
{
	HX_SEND(71, "bb", byWeaponCell, byMainCell);
}

// 0x111C23B0 [_SendMsgEquipSkill]  op 73 "bbbb"  (armor cell, skill slot, main cell, skill cell)
void UHuxleySubsystem::_SendMsgEquipSkill(BYTE byArmorCell, BYTE bySkillSlot, BYTE byMainCell, BYTE bySkillCell)
{
	HX_SEND(73, "bbbb", byArmorCell, bySkillSlot, byMainCell, bySkillCell);
}

// 0x111C2400 [_SendMsgTakeOffSkill]  op 74 "bbbb"
void UHuxleySubsystem::_SendMsgTakeOffSkill(BYTE byArmorCell, BYTE bySkillSlot, BYTE byMainCell, BYTE bySkillCell)
{
	HX_SEND(74, "bbbb", byArmorCell, bySkillSlot, byMainCell, bySkillCell);
}

// 0x111C2450 [_SendMsgItemArrange]  op 84 ""
void UHuxleySubsystem::_SendMsgItemArrange()
{
	HX_SEND(84, "");
}

// 0x111C2490 [SendAuctionListTimeOut]  op 149 "d"  (nPage)
void UHuxleySubsystem::SendAuctionListTimeOut(INT nPage)
{
	HX_SEND(149, "d", nPage);
}

// 0x111C24D0 [SendAuctionReturnAll]  op 150 ""
void UHuxleySubsystem::SendAuctionReturnAll()
{
	HX_SEND(150, "");
}

// 0x111C2510 [_SendMsgUseItem]  op 77 "b"
void UHuxleySubsystem::_SendMsgUseItem(BYTE byMainCell)
{
	HX_SEND(77, "b", byMainCell);
}

// 0x111C2550 [SendVehicleAction_Add]  op 156 "b"
void UHuxleySubsystem::SendVehicleAction_Add(BYTE byMainCell)
{
	HX_SEND(156, "b", byMainCell);
}

// 0x111C25A0 [SendVehicleAction_Remove]  op 157 "b"
void UHuxleySubsystem::SendVehicleAction_Remove(BYTE byMainCell)
{
	HX_SEND(157, "b", byMainCell);
}

// 0x111C25F0 [SendVehicleAction_Summon]  op 158 ""
void UHuxleySubsystem::SendVehicleAction_Summon()
{
	HX_SEND(158, "");
}

// 0x111C2630 [SendResetLicense]  op 86 "b"
void UHuxleySubsystem::SendResetLicense(BYTE byMainCell)
{
	HX_SEND(86, "b", byMainCell);
}

/*-----------------------------------------------------------------------------
	Squad / LFS / transport / trade senders
-----------------------------------------------------------------------------*/

// 0x111C2670 [SendSquadNotify]  op 87 "dbb"  (nPID, byType, byResult)
void UHuxleySubsystem::SendSquadNotify(INT nPID, BYTE byType, BYTE byResult)
{
	HX_SEND(87, "dbb", nPID, byType, byResult);
}

// 0x111C26C0 [SendSquadApplicationAnswer]  op 94 "bdd"  (nAnswer as BYTE, nPID, nKey)
void UHuxleySubsystem::SendSquadApplicationAnswer(INT nAnswer, INT nPID, INT nKey)
{
	HX_SEND(94, "bdd", nAnswer, nPID, nKey);
}

// 0x111C2710 [SendDelegateLeaderPower]  op 95 "d"
void UHuxleySubsystem::SendDelegateLeaderPower(INT nPID)
{
	HX_SEND(95, "d", nPID);
}

// 0x111C2750 [SendVanSquadMember]  op 96 "d"
void UHuxleySubsystem::SendVanSquadMember(INT nPID)
{
	HX_SEND(96, "d", nPID);
}

// 0x111C2790 [_SendLFSInvite]  op 102 "d"
void UHuxleySubsystem::_SendLFSInvite(INT nPID)
{
	HX_SEND(102, "d", nPID);
}

// 0x111C27D0 [SendLFSInviteAnswer]  op 103 "db"  (nPID, nAnswer as BYTE)
void UHuxleySubsystem::SendLFSInviteAnswer(INT nPID, INT nAnswer)
{
	HX_SEND(103, "db", nPID, nAnswer);
}

// 0x111C2820 [SendTransportEnter]  op 104 "b"
void UHuxleySubsystem::SendTransportEnter(INT nIndex)
{
	HX_SEND(104, "b", nIndex);
}

// 0x111C2860 [SendTransportLeave]  op 105 ""
void UHuxleySubsystem::SendTransportLeave()
{
	HX_SEND(105, "");
}

// Trade senders: all op 78, first byte = sub-action (0 ask [not in this slice], 1 accept, 2 cancel, 5 add item, 6 sub item,
// 7 set money, 8 ask completion, 10 completion cancel, 12 cancel ask). Server: TradeHandler - agrees.
// 0x111C28A0 [SendTradeAccept]  "bd" 1, nPID
void UHuxleySubsystem::SendTradeAccept(INT nPID)
{
	HX_SEND(78, "bd", 1, nPID);
}

// 0x111C28E0 [SendTradeCancel]  "bd" 2, nPID
void UHuxleySubsystem::SendTradeCancel(INT nPID)
{
	HX_SEND(78, "bd", 2, nPID);
}

// 0x111C2920 [SendTradeAddItem]  "bbb" 5, byEmptyListCell, byAddItemMainCell
void UHuxleySubsystem::SendTradeAddItem(BYTE byEmptyListCell, BYTE byAddItemMainCell)
{
	HX_SEND(78, "bbb", 5, byEmptyListCell, byAddItemMainCell);
}

// 0x111C2970 [SendTradeSubItem]  "bb" 6, byTradeListIndex
void UHuxleySubsystem::SendTradeSubItem(BYTE byTradeListIndex)
{
	HX_SEND(78, "bb", 6, byTradeListIndex);
}

// 0x111C29B0 [SendTradeSetMoney]  "bd" 7, nMoney
void UHuxleySubsystem::SendTradeSetMoney(INT nMoney)
{
	HX_SEND(78, "bd", 7, nMoney);
}

// 0x111C29F0 [SendTradeAskCompletion]  "b" 8
void UHuxleySubsystem::SendTradeAskCompletion()
{
	HX_SEND(78, "b", 8);
}

// 0x111C2A30 [SendTradeCompletionCancel]  "b" 10
void UHuxleySubsystem::SendTradeCompletionCancel()
{
	HX_SEND(78, "b", 10);
}

// 0x111C2A70 [SendTradeCancelAsk]  "bd" 12, nPID
void UHuxleySubsystem::SendTradeCancelAsk(INT nPID)
{
	HX_SEND(78, "bd", 12, nPID);
}

// 0x111C2AB0 [SendInsertBank]  op 79 "bb"  (byMainCell, byBankCell)
void UHuxleySubsystem::SendInsertBank(BYTE byMainCell, BYTE byBankCell)
{
	HX_SEND(79, "bb", byMainCell, byBankCell);
}

// 0x111C2B00 [SendTakeoutBank]  op 80 "bb"  (byBankCell, byMainCell)
void UHuxleySubsystem::SendTakeoutBank(BYTE byBankCell, BYTE byMainCell)
{
	HX_SEND(80, "bb", byBankCell, byMainCell);
}

// 0x111C2B50 [SendCraft]  op 82 "db"  (nCraftRecipe, byMainCell)
void UHuxleySubsystem::SendCraft(INT nCraftRecipe, BYTE byMainCell)
{
	HX_SEND(82, "db", nCraftRecipe, byMainCell);
}

// 0x111C2BA0 [SendBRTEnter]   empty in the retail exe (the BRT enter packet is gone)
void UHuxleySubsystem::SendBRTEnter(INT nIndex)
{
}

// 0x111C2BB0 [SendBRTSquadEnter]   empty
void UHuxleySubsystem::SendBRTSquadEnter(INT nIndex)
{
}

// 0x111C2BC0 [SendBRTStart]   empty
void UHuxleySubsystem::SendBRTStart()
{
}

// 0x111C2BD0 [SendBRTStartCancel]   empty
void UHuxleySubsystem::SendBRTStartCancel()
{
}

// Repair: op 81. QUIRK: SendRepairItem sends (inventory, repairType, cell) - the type is moved before the cell.
// SendRepairAll/Equip use "inventory" 7. Server RepairHandler reads exactly this order - agrees.
// 0x111C2BE0 [SendRepairItem]  "bbb"
void UHuxleySubsystem::SendRepairItem(BYTE byInven, BYTE byCell, BYTE byRepairType)
{
	HX_SEND(81, "bbb", byInven, byRepairType, byCell);
}

// 0x111C2C30 [SendRepairAll]  "bb" 7, byRepairType
void UHuxleySubsystem::SendRepairAll(BYTE byRepairType)
{
	HX_SEND(81, "bb", 7, byRepairType);
}

// 0x111C2C70 [SendRepairEquip]  "bb" 7, 1 (repair type 1)
void UHuxleySubsystem::SendRepairEquip()
{
	HX_SEND(81, "bb", 7, 1);
}

// 0x111C2CB0 [SendQuestEnemydown]  op 56 "d"
void UHuxleySubsystem::SendQuestEnemydown(INT nIndex)
{
	HX_SEND(56, "d", nIndex);
}

// 0x111C2CF0 [SendDropItemGroup]  op 57 "d"
void UHuxleySubsystem::SendDropItemGroup(INT nDropItemGroup)
{
	HX_SEND(57, "d", nDropItemGroup);
}

// 0x111C2D30 [SendErrorLog]  op 117, format "bdddddd" = byte + SIX dwords, but 9 arguments are passed: nValue5/nValue6 are
// never sent (the script exposes 2 character ids + 6 values). Server ErrorLogHandler expects exactly byte + 6 ints - agrees.
void UHuxleySubsystem::SendErrorLog(BYTE byType, INT nCharGuid1, INT nCharGuid2, INT nValue1, INT nValue2, INT nValue3, INT nValue4, INT nValue5, INT nValue6)
{
	HX_SEND(117, "bdddddd", byType, nCharGuid1, nCharGuid2, nValue1, nValue2, nValue3, nValue4, nValue5, nValue6);
}

// 0x111C2DA0 [SendGotoCharMenu]  op 120 ""
void UHuxleySubsystem::SendGotoCharMenu()
{
	HX_SEND(120, "");
}

// 0x111C2DE0 [SendEndTutorial]  op 121 "d"
void UHuxleySubsystem::SendEndTutorial(INT nQuestIndex)
{
	HX_SEND(121, "d", nQuestIndex);
}

// 0x111C2E20 [SendSCChannelList]  op 122 ""
void UHuxleySubsystem::SendSCChannelList()
{
	HX_SEND(122, "");
}

// 0x111C2E60 [SendJoinChannel]  op 123 "b" - QUIRK: only byChannelID is sent; byChannelGroupID is dropped.
void UHuxleySubsystem::SendJoinChannel(BYTE byChannelGroupID, BYTE byChannelID)
{
	HX_SEND(123, "b", byChannelID);
}

// 0x111C2EA0 [SendLeaveChannel]  op 124 ""
void UHuxleySubsystem::SendLeaveChannel()
{
	HX_SEND(124, "");
}

// 0x111C2EE0 [SendLeaveRoom]  op 127 ""
void UHuxleySubsystem::SendLeaveRoom()
{
	HX_SEND(127, "");
}

// 0x111C2F20 [SendChangeSpecies]  op 133 "b"
void UHuxleySubsystem::SendChangeSpecies(BYTE bySpecies)
{
	HX_SEND(133, "b", bySpecies);
}

// 0x111C2F70 [SendChangeSquad]  op 130 "b" (the script's int nSquadID is truncated to a byte)
void UHuxleySubsystem::SendChangeSquad(INT nSquadID)
{
	HX_SEND(130, "b", nSquadID);
}

// 0x111C2FB0 [SendChangePlayerState]   empty
void UHuxleySubsystem::SendChangePlayerState(BYTE byState)
{
}

// 0x111C2FC0 [SendReady]  op 128 ""
void UHuxleySubsystem::SendReady()
{
	HX_SEND(128, "");
}

// 0x111C3000 [SendReadyCancel]  op 131 ""
void UHuxleySubsystem::SendReadyCancel()
{
	HX_SEND(131, "");
}

// 0x111C3040 [SendSimulPlayerStateBusy]  op 132 "b"
void UHuxleySubsystem::SendSimulPlayerStateBusy(BYTE byPlayerState)
{
	HX_SEND(132, "b", byPlayerState);
}

// 0x111C3090 [SendQuickJoinRoom]  op 140 ""
void UHuxleySubsystem::SendQuickJoinRoom()
{
	HX_SEND(140, "");
}

// 0x111C30D0 [SendStartMatch]  op 141 ""
void UHuxleySubsystem::SendStartMatch()
{
	HX_SEND(141, "");
}

// 0x111C3110 [SendKickOut]  op 142 "d"
void UHuxleySubsystem::SendKickOut(INT nPlayerID)
{
	HX_SEND(142, "d", nPlayerID);
}

// 0x111C3150 [SendClanNoticeInfo]  op 166 ""
void UHuxleySubsystem::SendClanNoticeInfo()
{
	HX_SEND(166, "");
}

// 0x111C3190 [SendUndoItem]  op 177 "b" (the script's int nSerial is truncated to a byte)
void UHuxleySubsystem::SendUndoItem(INT nSerial)
{
	HX_SEND(177, "b", nSerial);
}

// 0x111C31D0 [SendTransmitContent]  op 179 "d"
void UHuxleySubsystem::SendTransmitContent(INT nMsgSeq)
{
	HX_SEND(179, "d", nMsgSeq);
}

// 0x111C3210 [SendTransmitModify]  op 182 "db"  (nMsgSeq, nType as byte)
void UHuxleySubsystem::SendTransmitModify(INT nMsgSeq, INT nType)
{
	HX_SEND(182, "db", nMsgSeq, nType);
}

// 0x111C3260 [SendTransmitGetItem]  op 183 "dd"
void UHuxleySubsystem::SendTransmitGetItem(INT nMsgSeq, INT nItemSeq)
{
	HX_SEND(183, "dd", nMsgSeq, nItemSeq);
}

// 0x111C32B0 [SendTransmitGetCR]  op 184 "d"
void UHuxleySubsystem::SendTransmitGetCR(INT nMsgSeq)
{
	HX_SEND(184, "d", nMsgSeq);
}

// 0x111C32F0 [SendGiveCityMedal]  op 186 "dddd"
void UHuxleySubsystem::SendGiveCityMedal(INT nMedalIndex1, INT nMedalCount1, INT nMedalIndex2, INT nMedalCount2)
{
	HX_SEND(186, "dddd", nMedalIndex1, nMedalCount1, nMedalIndex2, nMedalCount2);
}

// 0x111C3340 [SendTuneUp]  op 192 "b"
void UHuxleySubsystem::SendTuneUp(BYTE byMainCell)
{
	HX_SEND(192, "b", byMainCell);
}

// 0x111C3390 [SendResetTuneUp]  op 198 "bbbb"
void UHuxleySubsystem::SendResetTuneUp(BYTE byUseItemCell, BYTE byDestItemCell, BYTE byResetType, BYTE byOption)
{
	HX_SEND(198, "bbbb", byUseItemCell, byDestItemCell, byResetType, byOption);
}

// 0x111C33F0 [SendResetBind]  op 201 "bb"
void UHuxleySubsystem::SendResetBind(BYTE byUseItemCell, BYTE byDestItemCell)
{
	HX_SEND(201, "bb", byUseItemCell, byDestItemCell);
}

// 0x111C3440 [SendCityWarp]  op 195 "d"
void UHuxleySubsystem::SendCityWarp(INT nPrice)
{
	HX_SEND(195, "d", nPrice);
}

// 0x111C3480 [SendUsePersonalRespawn]  op 200 ""
void UHuxleySubsystem::SendUsePersonalRespawn()
{
	HX_SEND(200, "");
}

// 0x111C34C0 [SendGaugeBarGameResult]  op 202 "dd"
void UHuxleySubsystem::SendGaugeBarGameResult(INT InBuffSetterID, INT InPlaySeconds)
{
	HX_SEND(202, "dd", InBuffSetterID, InPlaySeconds);
}

// 0x111C3510 [SendDeletePersonalBuff]  op 203 "d"
void UHuxleySubsystem::SendDeletePersonalBuff(INT InBuffID)
{
	HX_SEND(203, "d", InBuffID);
}

// 0x111C3550 [SendBuyDrink]  op 204 "d"
void UHuxleySubsystem::SendBuyDrink(INT InSetterID)
{
	HX_SEND(204, "d", InSetterID);
}

/*-----------------------------------------------------------------------------
	Buff clock and in-game-shop helpers
-----------------------------------------------------------------------------*/

// 0x111C3590 [SaveBuffUpdateSeconds]  remember the server time and the local time it arrived
void UHuxleySubsystem::SaveBuffUpdateSeconds(INT InServerTime)
{
	__time32_t Time;
	_time32(&Time);
	m_nClientSideBuffUpdateSeconds = Time;			// +0x780
	m_nServerSideBuffUpdateSeconds = InServerTime;	// +0x77C
}

// 0x111C35C0 [GetBuffUpdateSeconds]  = now + serverTime - clientTime at the last save. (The exe stores `now` in a global,
// dword 0x123F1070, before using it; behaviour is the same with a local.)
INT UHuxleySubsystem::GetBuffUpdateSeconds()
{
	__time32_t Time;
	_time32(&Time);
	return Time + m_nServerSideBuffUpdateSeconds - m_nClientSideBuffUpdateSeconds;
}

// 0x111C35F0 [IGS_DeleteShopManager]  vtable +392 (slot 98). Deletes the global shop manager and flags that the shop script
// must be downloaded again (m_bNeedShopScriptDownload = 0x400 in the bitfield at +0x430).
void UHuxleySubsystem::IGS_DeleteShopManager()
{
	if (GIGSShopManager)
	{
		delete GIGSShopManager;			// scalar deleting dtor, flag 1
		GIGSShopManager = NULL;
		m_bNeedShopScriptDownload = TRUE;	// |= 0x400
	}
}

// 0x111C3620 [IGS_GetItemIndex]  vtable +396 (slot 99). QUIRK: nPriceSeq is never used. Returns -1 until the shop manager's
// item table (+2244) exists; otherwise looks nProductSeq up and returns atoi() of the string found. PARTIAL: the lookup
// itself (STL multimap + CString, 0x11951FA0 / 0x119509C0 / 0x11952220) is behind IGSShopManager_FindItemString.
INT UHuxleySubsystem::IGS_GetItemIndex(INT nProductSeq, INT nPriceSeq)
{
	if (!GIGSShopManager->pShopScript)
		return -1;
	ANSICHAR Found[64] = {0};
	IGSShopManager_FindItemString(GIGSShopManager, nProductSeq, Found);
	return atoi(Found);
}

/*-----------------------------------------------------------------------------
	PlayerBackupDataWrapper::SetData family (free functions, __cdecl; used by the quest/battle backup code)
-----------------------------------------------------------------------------*/

// 0x111C3840  fills the common 19 bytes from a multiplayer PRI. Needs GWorld and its WorldInfo, else logs.
void PlayerBackupDataWrapper_SetData(FPlayerBackupData* Data, BYTE Team, AHuxleyMultiPlayerReplicationInfo* PRI)
{
	if (GWorld && GWorld->GetWorldInfo())
	{
		Data->Team = Team;
		Data->nPID = PRI->nPID;											// +0x2BC
		AGameReplicationInfo* GRI = GWorld->GetWorldInfo()->GRI;		// AWorldInfo +0x32C
		Data->LevelBP = (WORD)HX_GET_ENCODE_INT(GRI, 1, PRI->LevelBP);	// +0x30C
		Data->Score = (WORD)(INT)PRI->Score;							// APlayerReplicationInfo +0x1C4 (float)
		Data->RankingBP = (WORD)PRI->RankingBP;							// +0x36C
		Data->Kills = (WORD)PRI->Kills;									// +0x234
		Data->KillBP = (WORD)PRI->KillBP;								// +0x370
		Data->Deaths = (WORD)(INT)PRI->Deaths;							// +0x1C8 (float)
		Data->DeathBP = (WORD)PRI->DeathBP;								// +0x374
	}
	else
	{
		GLog->Logf(TEXT("[PlayerBackupDataWrapper::SetData] GWorld or WorldInfo is NULL!!!"));
	}
}

// Low 16 bits of an INT member at a raw byte offset of the PRI (the exe reads WORDs from the INT fields).
#define PRI_WORD(PRI, off) (*(WORD*)((BYTE*)(PRI) + (off)))

// 0x111C44E0  Radar variant: + RadarActivation/Release/Defence counts and three words at +0x650/+0x654/+0x658
void PlayerBackupDataWrapper_SetDataRadar(FPlayerBackupDataRadar* Data, BYTE Team, AHuxleyMultiPlayerReplicationInfo* PRI)
{
	PlayerBackupDataWrapper_SetData(Data, Team, PRI);
	Data->RadarActivationCount = PRI_WORD(PRI, 0x508);
	Data->RadarReleaseCount = PRI_WORD(PRI, 0x50C);
	Data->RadarDefenceCount = PRI_WORD(PRI, 0x510);
	Data->Extra650 = PRI_WORD(PRI, 0x650);
	Data->Extra654 = PRI_WORD(PRI, 0x654);
	Data->Extra658 = PRI_WORD(PRI, 0x658);
}

// 0x111C4540  Parts variant: + PartsPickupCount (+0x520) and the word at +0x650
void PlayerBackupDataWrapper_SetDataParts(FPlayerBackupDataParts* Data, BYTE Team, AHuxleyMultiPlayerReplicationInfo* PRI)
{
	PlayerBackupDataWrapper_SetData(Data, Team, PRI);
	Data->PartsPickupCount = PRI_WORD(PRI, 0x520);
	Data->Extra650 = PRI_WORD(PRI, 0x650);
}

// 0x111C4580  Flag variant: + Capture/Return/Goal flag counts and the three words at +0x650..+0x658
void PlayerBackupDataWrapper_SetDataFlag(FPlayerBackupDataFlag* Data, BYTE Team, AHuxleyMultiPlayerReplicationInfo* PRI)
{
	PlayerBackupDataWrapper_SetData(Data, Team, PRI);
	Data->CaptureFlagCount = PRI_WORD(PRI, 0x514);
	Data->ReturnFlagCount = PRI_WORD(PRI, 0x518);
	Data->GoalFlagCount = PRI_WORD(PRI, 0x51C);
	Data->Extra650 = PRI_WORD(PRI, 0x650);
	Data->Extra654 = PRI_WORD(PRI, 0x654);
	Data->Extra658 = PRI_WORD(PRI, 0x658);
}

/*-----------------------------------------------------------------------------
	ByteArray2Xxx natives: read from a TArray<BYTE> at nIndex, return the new index; on a short buffer the result is 0 and
	the index is returned unchanged (no bounds failure).
-----------------------------------------------------------------------------*/

// 0x111C4190
INT UHuxleySubsystem::ByteArray2Byte(const TArray<BYTE>& arData, INT nIndex, BYTE& byResult)
{
	byResult = 0;
	if (arData.Num() < nIndex + 1)
		return nIndex;
	byResult = arData(nIndex);
	return nIndex + 1;
}

// 0x111C41C0
INT UHuxleySubsystem::ByteArray2Int(const TArray<BYTE>& arData, INT nIndex, INT& nResult)
{
	nResult = 0;
	if (arData.Num() < nIndex + 4)
		return nIndex;
	nResult = *(INT*)((BYTE*)arData.GetData() + nIndex);
	return nIndex + 4;
}

// 0x111C41F0
INT UHuxleySubsystem::ByteArray2Float(const TArray<BYTE>& arData, INT nIndex, FLOAT& fResult)
{
	fResult = 0.0f;
	if (arData.Num() < nIndex + 4)
		return nIndex;
	fResult = *(FLOAT*)((BYTE*)arData.GetData() + nIndex);
	return nIndex + 4;
}

/*-----------------------------------------------------------------------------
	Senders that store a script delegate first
-----------------------------------------------------------------------------*/

// 0x111C4220 [SendBattleReserve]  op 26 "bb" (nAxis, bReserve); the delegate is stored first (copy of 12 bytes)
void UHuxleySubsystem::SendBattleReserve(INT nAxis, UBOOL bReserve, FScriptDelegate OnBattleReserve)
{
	__Delegate_BattleReserve__Delegate = OnBattleReserve;		// +0x7CC
	HX_SEND(26, "bb", nAxis, bReserve);
}

// Battle-record requests: all op 193 "b" with sheet 1..4 (server BattleRecordHandler accepts only 1..4 - agrees).
// 0x111C4280 [RequestSummaryBattleRecord]  sheet 1, delegate +0xC28
void UHuxleySubsystem::RequestSummaryBattleRecord(FScriptDelegate Callback)
{
	__Delegate_OnReceivedSummaryBattleRecord__Delegate = Callback;
	HX_SEND(193, "b", 1);
}

// 0x111C42E0 [RequestAdditionBattleRecord]  sheet 2, delegate +0xC34
void UHuxleySubsystem::RequestAdditionBattleRecord(FScriptDelegate Callback)
{
	__Delegate_OnReceivedAdditionBattleRecord__Delegate = Callback;
	HX_SEND(193, "b", 2);
}

// 0x111C4340 [RequestLocalBattleFieldRecord]  sheet 3, delegate +0xC40
void UHuxleySubsystem::RequestLocalBattleFieldRecord(FScriptDelegate Callback)
{
	__Delegate_OnReceivedLocalBattleFieldRecord__Delegate = Callback;
	HX_SEND(193, "b", 3);
}

// 0x111C43A0 [RequestBattleFieldRecord]  sheet 4, delegate +0xC4C
void UHuxleySubsystem::RequestBattleFieldRecord(FScriptDelegate Callback)
{
	__Delegate_OnReceivedBattleFieldRecord__Delegate = Callback;
	HX_SEND(193, "b", 4);
}

// 0x111C4400 [RequestAnotherPlayerInfo]  op 15 "db" (PID, IsSimulPlayer != 0); delegate +0xC58.
// Server PlayerInfoViewHandler accepts the optional trailing byte - agrees.
void UHuxleySubsystem::RequestAnotherPlayerInfo(INT PID, UBOOL IsSimulPlayer, FScriptDelegate Callback)
{
	__Delegate_OnReceivedAnotherPlayerInfo__Delegate = Callback;
	HX_SEND(15, "db", PID, IsSimulPlayer != 0);
}

// 0x111C4470 [SendBattleResult_Secret]  listen-server only (NetMode == NM_ListenServer): logs and sends op 115 "".
void UHuxleySubsystem::SendBattleResult_Secret()
{
	if (GWorld->GetWorldInfo()->NetMode == NM_ListenServer)
	{
		GLog->Logf(TEXT("C2S_SIMUL_LISTEN_FINISH"));
		HX_SEND(115, "");
	}
	else
	{
		GLog->Logf(TEXT("SendBattleResult_Secret Failed! Not ListenServer!"));
	}
}

// 0x111C45E0 [SendQuestPossibleList]  op 35 "". Stores the delegate in +0x85C, and sets m_bRequestList (bitfield +0x430 bit 4).
void UHuxleySubsystem::SendQuestPossibleList(FScriptDelegate OnQuestList)
{
	m_bRequestList = TRUE;
	__Delegate_QuestPossibleList__Delegate = OnQuestList;
	HX_SEND(35, "");
}
