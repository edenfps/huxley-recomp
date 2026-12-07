// HuxleyGame_15.cpp - huxleygame.cpp reconstruction, slice 15 (functions idx 1081-1116 of huxleygame.tags.tsv,
// 0x111672E0 - 0x111694E0; decomp/huxleygame.c lines 27632-29423). See HuxleyGame_15.NOTES.md.
//
// All 36 functions are exec thunks of UHuxleySubsystem (the script natives declared in HuxleySubsystem.uc: the four
// ByteArray2* readers, network/web-id accessors and the first block of Send* requests). Each one is the usual
// P_GET_* ... P_FINISH ... call-the-native-method shape; the native implementations themselves (sub_111C41xx, sub_111C6xxx
// ... sub_111C8xxx, 0x111C4190 and up) live in a later slice. The thunks are non-virtual calls on `this` (ecx).
//
// Note on the callee ABI (see NOTES, header problem 1): in the exe the native methods take FString / TArray arguments
// by reference (the thunks pass the address of the local and destruct it afterwards); the generated headers declare them
// by value. The calls below are written against the header as it is; they behave the same for the thunk.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

/*-----------------------------------------------------------------------------
	UHuxleySubsystem
-----------------------------------------------------------------------------*/

// 0x111672E0  [UHuxleySubsystem::execByteArray2Byte]  (name from the .uc/header order: no tag; same shape as the next three,
// with a BYTE out parameter). native int ByteArray2Byte(array<byte> arData, int nIndex, out byte byResult)
// 0x11167410  native int ByteArray2Int(array<byte> arData, int nIndex, out int nResult)
// 0x11167540  native int ByteArray2Float(array<byte> arData, int nIndex, out float fResult)
// 0x11167670  native int ByteArray2String(array<byte> arData, int nIndex, out string strResult)
// 0x111677B0  native final function Connect(string strIP, int nPort)
// 0x11167880  native final function string IpAddrToString(int nIP)
// 0x11167970  native final function string GetWebID()   (callee 0x111CA460)
// 0x11167A30  native final function string GetWebKey()  (callee 0x111CA4B0)
// 0x11167AF0  native final function string GetGameString()  (callee 0x111CA500)
// 0x11167BB0  native final function SendNewMember(string strID, string strPW)  (callee 0x111C67F0)
// 0x11167C90  native final function SendLogin(string strID, string strPW)  (callee: UHuxleySubsystem::SendLogin)
// 0x11167D70  native final function SendVerify(bool bIsPC, int nUID, string strID="")  (callee 0x111C6AB0)
// 0x11167E80  native final function SendPlayerCreate(string strName, int nIndex, _Custom_ stCustom)  (callee 0x111C6C10)
// The _Custom_ local is not zero-filled like a plain struct: the thunk initialises it with the struct's own defaults
// (bytes 0-2 = 0, bytes 3-19 = 100 ('d'), bytes 20-24 = 0). F_Custom_ has no constructor in the generated header, so the
// defaults are applied here.
// 0x11167FE0  native final function SendPlayerDelete(int nPID, string strSSN)  (callee 0x111C6D00)
// 0x111680B0  native final function SendChat(EChatType eInChatType, string strTo, string strMessage)  (callee 0x111CA8D0)
// 0x111681C0  native final function SendAnimation(string strName)  (callee 0x111C6DF0)
// 0x11168260  native final function SendBattleAxisInfos(array<int> AxisIDs, delegate<Delegate_BattleAxisInfos> OnBattleAxisInfos)
// (callee 0x111C6F90)
// 0x11168340  native final function SendBattleFieldInfos(array<int> MapIDs, array<int> AxisIDs, delegate<...> OnBattleFieldInfos)
// (callee 0x111C6EE0)
// 0x11168460  native final function SendQuestInsertDropItemAtOnce(array<int> IndexList, array<int> NumList)  (callee 0x111C7310)
// 0x11168540  native final function SendAuctionList(byte byCategory, int nPage, bool bUsable, byte byGrade, string strSearch,
// delegate<Delegate_AuctionList> OnAuctionList)  (callee 0x111C73E0)
// 0x111686C0  native final function SendSquadCreate(string strName, int nOptions, delegate<Delegate_SquadCreate> OnSquadCreate)
// (callee 0x111C7500)
// 0x111687C0  native final function SendSquadSearch(string strKeyword)  (callee 0x111C7610)
// 0x11168860  native final function SendLFSJoin(string strComment, delegate<Delegate_LFSJoin> OnLFSJoin)  (callee 0x111C76F0)
// 0x11168940  native final function SendLFSSearch(string strKeyword)  (callee 0x111C7800)
// 0x111689E0  native final function SendClanCreate(string szClanName, delegate<Delegate_ClanCreate> OnClanCreate)  (callee 0x111C7E80)
// 0x11168AC0  native final function SendClanDuplicateCheck(string szClanName, delegate<...> OnClanDuplicateCheck)  (callee 0x111C7F90)
// 0x11168BA0  native final function SendClanJoin(byte byRet, string szMasterName, string szClanName, delegate<...> OnClanJoin)
// (callee 0x111C80A0)
// 0x11168CE0  native final function SendClanInvite(string szReqPlayerName, delegate<...> OnClanInvite)  (callee 0x111C8250)
// 0x11168DC0  native final function SendClanNotice(string szClanNotice, delegate<...> OnClanNotice)  (callee 0x111C8360)
// 0x11168EA0  native final function SendClanFire(string szMemberName, delegate<...> OnClanFire)  (callee 0x111C8460)
// 0x11168F80  native final function SendClanEntrust(string szMemberName, delegate<...> OnClanEntrust)  (callee 0x111C8570)
// 0x11169060  native final function SendClanAppointment(string szReqPlayerName, BYTE byGrade, delegate<...> OnClanAppointment)
// (callee 0x111C8680)
// 0x11169160  native final function SendClanAppointmentInfo(string szReqPlayerName, delegate<...> OnClanAppointmentInfo)
// (callee 0x111C87A0)
// 0x11169240  native final function SendFriendAdd(string szName, byte byRelationCode, delegate<...> OnFriendAdd)  (callee 0x111C88B0)
// 0x11169340  native final function SendFriendDel(string szName, delegate<...> OnFriendDel)  (callee 0x111C89C0)
// 0x11169420  native final function SendPresentPayItem(string strReceiverName, string strMessage, int nPackageSequence,
// int nDisplaySequence, int nPriceSequence, byte byDeductMileageFlag, delegate<...> OnPresentPayItem)  (callee 0x111C8E20)