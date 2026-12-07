// ClientTcpLink_13.cpp - clienttcplink.cpp reconstruction, slice 13 (idx 778-808, 0x1112B6A0 - 0x1112D640).
// 31 functions. Exactly one is hand-written source: OnPlayerInfo (server op 11, the login/city player block).
// The other 30 are compiler-generated (3 UHuxleySubsystem::eventOnXxx wrappers, 2 struct copy-assignments, 25
// TArray<T> operator= / Remove / destructor instantiations) and are only listed in ClientTcpLink_13.NOTES.md.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "ClientTcpLink_05.types.h"		// ItemStore_ResetInventories / ItemStore_Insert

// ---- callees outside this slice (names are ours) ----
// 0x111D4260  FP2PSocket.cpp:555 "UDPSocketHelper::SendP2PNetworkAddresses": game-thread only; walks the shared state's relay
//             container, logs each "[P2P] P2PNetworkAddr[..]" line and sends server op 196 "bm" (count, 12-byte entries).
//             __thiscall on the shared state returned by GetHuxleyP2PSharedState() (0x11121C30). No arguments.
extern void HuxleySendP2PNetworkAddresses(FHuxleyP2PSharedState* pSharedState);
// 0x10918A90  UOnlineSubsystemGameSpy member (engine side, Huxley-modified): copies the FString into LoggedInPlayerName
//             (+0xA0), stores the int into LoggedInPlayerNum (+0xBC) and logs (name 849, unless suppressed)
//             "Signing into the MMO account. (%s, %d)". __thiscall, 64BIT: none.
extern void UOnlineSubsystemGameSpy_SignIntoMMOAccount(UOnlineSubsystemGameSpy* pSubsystem, const FString* pPlayerName, INT nPlayerNum);

// UHuxleySubsystem::m_arExpirationItem is at +0x6C0 in the exe (this handler: 12-byte elements, Empty() on it; HuxleyGame
// slice 18 agrees: 12*144 = 1728). The generated header puts it at +0x680, so it is reached through the raw offset.
#define HUXLEY_SUBSYSTEM_EXPIRATIONITEM_OFFSET 0x6C0

// F_Player_(nPID, strName, nIndex, nUserStatus, nMoney, fDelRemainTime, nClanMark, nQT, byPCRoomValid) = 0x11122080, which
// zeroes the strings/arrays and calls Init 0x1111D9A0. The .uc structcpptext constructor is not compiled in (see
// RECOMP_STRUCTCPPTEXT), so this mirrors it. The exe leaves byClanRank and nMedalMaxCount uninitialised; they are zeroed here
// and both are written by OnPlayerInfo afterwards.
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
	Server op 11  OnPlayerInfo - "dsbbddmmmmm" "dd"x2 "sdb" "d" ["m"] "b" ["m"] "b" ["m"]
-----------------------------------------------------------------------------*/

// 0x1112D470  op 11
//   d  nPID                    b  byIndex (F_Player_.nIndex)     b  byStatus (nUserStatus)
//   s  name (ANSI, NUL)        d  nMoney                         d  nQT
//   m 25  F_Custom_            m 20  CHARINFO (WORD level, BYTE style/rank/job, 3 pad, INT fuel, INT nick, INT title)
//   m  8  POINTINFO (INT BP, WORD LP, 2 pad)    m 8  PLAYERPROPERTY (INT respawn, BYTE inven step, BYTE bank step, 2 pad)
//   m  5  skill slot bytes
//   dd x2 medals (ID, count)
//   s clan name, d clan mark, b clan rank
//   d nDurative, m 20*nDurative (FDurativeItem)
//   b nBuffs,    m 12*nBuffs    (FPersonalBuff)
//   b nLicenses, m  4*nLicenses (INT)
//   then 7 per-inventory count bytes followed by sum(counts) 32-byte GenericItems (read in place; no bounds checks:
//   byEnd is never looked at).
// Everything is applied to the already existing m_SelectPlayer wrapper (never null-checked) and then the script event
// OnPlayerInfo fires, the P2P addresses are re-sent and the GameSpy subsystem is told the account name.
void OnPlayerInfo(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID = 0;
	INT nMoney = 0;
	INT nQT = 0;
	BYTE byIndex = 0;
	BYTE byStatus = 0;
	const ANSICHAR* szName = NULL;
	BYTE* pCustom = NULL;
	BYTE* pCharInfo = NULL;
	BYTE* pPointInfo = NULL;
	BYTE* pPlayerProperty = NULL;
	BYTE* pSkillSlots = NULL;
	INT nMedalID[2] = { 0, 0 };
	INT nMedalCount[2] = { 0, 0 };
	const ANSICHAR* szClanName = NULL;
	INT nClanMark = 0;
	BYTE byClanRank = 0;
	INT nDurativeCount = 0;
	FDurativeItem* pDurativeItems = NULL;
	BYTE byPersonalBuffCount = 0;
	FPersonalBuff* pPersonalBuffs = NULL;
	BYTE byLicenseCount = 0;
	INT* pLicenses = NULL;

	BYTE* byCursor = HuxleyUnpack(byData, "dsbbddmmmmm", &nPID, &szName, &byIndex, &byStatus, &nMoney, &nQT,
		&pCustom, 25, &pCharInfo, 20, &pPointInfo, 8, &pPlayerProperty, 8, &pSkillSlots, 5);
	for( INT MedalIndex = 0; MedalIndex < 2; MedalIndex++ )
	{
		byCursor = HuxleyUnpack(byCursor, "dd", &nMedalID[MedalIndex], &nMedalCount[MedalIndex]);
	}
	byCursor = HuxleyUnpack(byCursor, "sdb", &szClanName, &nClanMark, &byClanRank);

	byCursor = HuxleyUnpack(byCursor, "d", &nDurativeCount);
	if( nDurativeCount )
	{
		byCursor = HuxleyUnpack(byCursor, "m", &pDurativeItems, 20 * nDurativeCount);
	}
	byCursor = HuxleyUnpack(byCursor, "b", &byPersonalBuffCount);
	if( byPersonalBuffCount )
	{
		byCursor = HuxleyUnpack(byCursor, "m", &pPersonalBuffs, 12 * byPersonalBuffCount);
	}
	byCursor = HuxleyUnpack(byCursor, "b", &byLicenseCount);
	BYTE* byItemBlock = byCursor;			// the exe keeps this in Src; it is overwritten with the cursor after the licenses
	if( byLicenseCount )
	{
		byItemBlock = HuxleyUnpack(byCursor, "m", &pLicenses, 4 * byLicenseCount);
	}

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:1292
	UHuxleyPlayerWrapper* pPlayer = pSubsystem->m_SelectPlayer;		// +0x450, no null check

	// Whole F_Player_ replaced by a freshly built one: F_Player_(nPID, name, nIndex, nUserStatus, nMoney, 0.0f, 0, nQT, 0)
	// (0x11122080 -> Init 0x1111D9A0), then the struct assign 0x1112B880. Its array members therefore end up empty.
	{
		F_Player_ stNewPlayer;
		HuxleyPlayerInit(&stNewPlayer, nPID, FString(ANSI_TO_TCHAR(szName)), byIndex, byStatus, nMoney, 0.0f, 0, nQT, 0);
		pPlayer->m_stPlayer = stNewPlayer;
	}	// 0x11122190 destroys the temporary

	// F_Custom_(LPCUSTOM) (0x11114490 -> Init 0x11109680) then a 25-byte copy into the wrapper.
	appMemcpy(&pPlayer->m_stCustom, pCustom, 25);

	// F_CharInfo_(LPCHARINFO): snLevel is a WORD on the wire, style/rank/job are BYTEs at +2/+3/+4.
	// (The exe stores the byte group as one DWORD built from a stack temp; the pad byte at +7 gets stack garbage.)
	pPlayer->m_stCharInfo.nLevel = *(WORD*)pCharInfo;
	pPlayer->m_stCharInfo.byStyle = pCharInfo[2];
	pPlayer->m_stCharInfo.byRank = pCharInfo[3];
	pPlayer->m_stCharInfo.byJob = pCharInfo[4];
	pPlayer->m_stCharInfo.nLunaritesFuel = *(INT*)(pCharInfo + 8);
	pPlayer->m_stCharInfo.nNick = *(INT*)(pCharInfo + 12);
	pPlayer->m_stCharInfo.nTitle = *(INT*)(pCharInfo + 16);

	// F_PointInfo_(LPPOINTINFO): nBP is an INT, wLP a WORD (the server writes an INT; only the low 16 bits arrive).
	pPlayer->m_stPtInfo.nBP = *(INT*)pPointInfo;
	pPlayer->m_stPtInfo.nLP = *(WORD*)(pPointInfo + 4);

	// F_PlayerProperty_(LPPLAYERPROPERTY) (bytes +6/+7 of the DWORD written are stack garbage in the exe).
	pPlayer->m_stPlayerProperty.nRespawnCount = *(INT*)pPlayerProperty;
	pPlayer->m_stPlayerProperty.byInvenExpandStep = pPlayerProperty[4];
	pPlayer->m_stPlayerProperty.byBankExpandStep = pPlayerProperty[5];

	// FString::operator=(const TCHAR*) on the clan name (skips the copy when the pointer is the same, as the engine does).
	pPlayer->m_stPlayer.strClanName = ANSI_TO_TCHAR(szClanName);
	pPlayer->m_stPlayer.byClanRank = byClanRank;
	pPlayer->m_stPlayer.nClanMark = nClanMark;

	// Timed items: the wrapper's own list (NOT F_Player_.DurativeItems, which stays empty).
	pPlayer->m_DurativeItems.Empty();
	for( UINT DurativeIndex = 0; DurativeIndex < (UINT)nDurativeCount; DurativeIndex++ )
	{
		pPlayer->m_DurativeItems.AddItem(pDurativeItems[DurativeIndex]);
	}

	// The exe empties the expiration list here (12-byte FExpirationItem). Nothing refills it in this handler.
	((TArray<FExpirationItem>*)((BYTE*)pSubsystem + HUXLEY_SUBSYSTEM_EXPIRATIONITEM_OFFSET))->Empty();

	// Personal buffs: the wrapper's own list (NOT F_Player_.PersonalBuffs).
	pPlayer->m_PersonalBuffs.Empty();
	for( BYTE BuffIndex = 0; BuffIndex < byPersonalBuffCount; BuffIndex++ )
	{
		pPlayer->m_PersonalBuffs.AddItem(pPersonalBuffs[BuffIndex]);
	}

	// debugf: the exe tests !GIsInitialized || !(Names(760)->Flags & RF_Suppress), then logs through the global at
	// 0x1239AB70 (GWarn, same guess as the other slices) with name index 760.
	if( !FName::SafeSuppressed((EName)760) )
	{
		GWarn->Logf((EName)760, TEXT("Login Player : PID(%d) Name(%s) Status(%d)"), nPID, *pPlayer->m_stPlayer.strName, (INT)byStatus);
	}

	// Skill slots: the 5 bytes widen to INTs. Licenses and medals follow. The arrays are not emptied here; the F_Player_
	// assignment above already left them empty.
	for( INT SlotIndex = 0; SlotIndex < 5; SlotIndex++ )
	{
		pPlayer->m_stPlayer.nSkillSlot.AddItem((INT)pSkillSlots[SlotIndex]);
	}
	for( BYTE LicenseIndex = 0; LicenseIndex < byLicenseCount; LicenseIndex++ )
	{
		pPlayer->m_stPlayer.nLicenseList.AddItem(pLicenses[LicenseIndex]);
	}
	for( INT MedalIndex = 0; MedalIndex < 2; MedalIndex++ )
	{
		FMedalInfo Medal;
		Medal.nMedalID = nMedalID[MedalIndex];
		Medal.nMedalCount = nMedalCount[MedalIndex];
		pPlayer->m_stPlayer.MedalList.AddItem(Medal);
	}
	pPlayer->m_stPlayer.nMedalMaxCount = 2;		// constant in the exe, not on the wire

	// Inventory: wipe all 7 inventories, then insert every GenericItem of the packet (counts first, 7 bytes).
	FPlayerItem2* pItemStore = &pPlayer->m_Item->m_Data;	// m_Item (+0x114) + 0x44
	INT nItemCount = byItemBlock[0] + byItemBlock[1] + byItemBlock[2] + byItemBlock[3] + byItemBlock[4] + byItemBlock[5] + byItemBlock[6];
	BYTE* byItem = byItemBlock + 7;
	ItemStore_ResetInventories(pItemStore, -1);			// 0x11116810
	while( nItemCount > 0 )
	{
		ItemStore_Insert((FGenericItem*)byItem, pItemStore);	// 0x11116470
		byItem += 32;
		nItemCount--;
	}

	pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:1359
	pSubsystem->eventOnPlayerInfo();	// inlined in the exe: FindFunctionChecked(HUXLEYGAME_OnPlayerInfo) + ProcessEvent (vtable +244)

	// Re-send the P2P network addresses (op 196) now that the player is known.
	HuxleySendP2PNetworkAddresses(GetHuxleyP2PSharedState());		// 0x111D4260

	UOnlineSubsystemGameSpy* pSubsystemGameSpy = (UOnlineSubsystemGameSpy*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystemGameSpy);	// ClientTcpLink.cpp:1365 (the exe asserts "pSubsystemGameSpy")
	UOnlineSubsystemGameSpy_SignIntoMMOAccount(pSubsystemGameSpy, &pPlayer->m_stPlayer.strName, 0);	// 0x10918A90
}
