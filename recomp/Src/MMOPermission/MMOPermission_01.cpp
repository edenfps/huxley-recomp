// MMOPermission_01.cpp - mmopermission.cpp reconstruction, the whole file (60 functions, 0x11193760 - 0x11197200, idx 1-60).
// The join-permission records a listen-server / quest / simulation host keeps for players that are about to join, the two tables
// they live in, the timeout sweep, and the three backup-info classes (IPlayerBackupInfo, CQuestGamePlayerBackupInfo,
// CBattleGamePlayerBackupInfo) that ride along with a permission. The check() lines quote the exe's own MMOPermission.cpp line numbers.
// Template instantiations (the two tables' Add/Set/Remove, TArray/TIndirectArray helpers), struct copy/assign (FPlayerItem2,
// FItemInventory) and trivial ctors/dtors are generated and listed in MMOPermission_01.NOTES.md; the table template is spelled out in
// the .types.h because the callers need its exact behaviour.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "MMOPermission_01.types.h"

/*-----------------------------------------------------------------------------
	Globals (all BSS; names ours except GMMOPermissions, kept from HuxleyEngine_06)
-----------------------------------------------------------------------------*/
INT                                GMMOCheckVerifyTimeout;			// 0x123F0448
TMMOPermissionMap<INT>             GMMOPermissions;					// 0x123F044C
TMMOPermissionMap<UNetConnection*> GMMOConnectionPermissions;		// 0x123F0468

// UNetConnection fields as the exe lays them out (3240 UNetConnection is not in EngineLayouts3240.txt): +0x4F7C = player id, 0 until HELLO is accepted.   64BIT
#define HX_CONN_PID(Connection)	(*(INT*)((BYTE*)(Connection) + 0x4F7C))

/*-----------------------------------------------------------------------------
	FURL helpers. The 3240 FURL (80 bytes) has an extra TArray<BYTE> Data at +0x44 that the 490 FURL lacks; the exe appends to it through
	three FURL members: 0x10ABE1B0 (BYTE), 0x10ABE1D0 (INT), 0x10ABD9A0 (buffer) = FArray::Add(Count, ElemSize 1, align 8) + store.
	FURL::AddOption is 0x10ABE070 ("Key=Value" replaces an existing option with the same key).
-----------------------------------------------------------------------------*/
#if RECOMP_ENGINE_3240
static void HxUrlDataBytes(FURL* pURL, const void* pSrc, INT nBytes)	// 0x10ABD9A0 (and, for 1 and 4 bytes, 0x10ABE1B0 / 0x10ABE1D0)
{
	INT Index = pURL->Data.Add(nBytes);
	appMemcpy((BYTE*)pURL->Data.GetData() + Index, pSrc, nBytes);
}
static void HxUrlDataByte(FURL* pURL, BYTE Value) { HxUrlDataBytes(pURL, &Value, 1); }	// 0x10ABE1B0
static void HxUrlDataInt(FURL* pURL, INT Value)   { HxUrlDataBytes(pURL, &Value, 4); }	// 0x10ABE1D0
#else
static void HxUrlDataBytes(FURL*, const void*, INT) {}	// 490 FURL has no Data member (RECOMP_ENGINE_3240 off)
static void HxUrlDataByte(FURL*, BYTE) {}
static void HxUrlDataInt(FURL*, INT) {}
#endif

// FString::Printf + FURL::AddOption, repeated about forty times in the exe (the temporary FString is destroyed after each).
static void HxAddIntOption(FURL* pURL, const TCHAR* Format, INT Value)
{
	pURL->AddOption(*FString::Printf(Format, Value));
}

/*-----------------------------------------------------------------------------
	CBattleGamePlayerBackupInfo   (kind 2, 12 bytes, wire: kind byte then the raw 31-byte record)
-----------------------------------------------------------------------------*/

// 0x11193A50  ctor (the IPlayerBackupInfo ctor 0x111937D0 runs first). *ppSrc is the packet cursor; it moves past the 31 bytes.
CBattleGamePlayerBackupInfo::CBattleGamePlayerBackupInfo(BYTE** ppSrc)
{
	m_byUnknown4 = 0;
	m_pBackupData = NULL;
	m_pBackupData = (FBattleBackupData*)appMalloc(sizeof(FBattleBackupData), 8);			// 31 bytes
	BYTE* pRecord = NULL;
	*ppSrc = HuxleyUnpack(*ppSrc, "m", &pRecord, (INT)sizeof(FBattleBackupData));			// 0x111C1510 "m": pointer into the packet, skips 31
	if (pRecord == NULL)
	{
		GLog->Logf(TEXT("[MMOPermission] Invalid SimulGameDataBackupPacket."));				// logs, then copies from NULL anyway (never happens: "m" never gives NULL)
	}
	appMemcpy(m_pBackupData, pRecord, sizeof(FBattleBackupData));
}

// 0x11194800  (not in the decomp; read from the disassembly) deleting dtor: frees the record, then ~IPlayerBackupInfo.
CBattleGamePlayerBackupInfo::~CBattleGamePlayerBackupInfo()
{
	if (m_pBackupData)
	{
		appFree(m_pBackupData);
		m_pBackupData = NULL;
	}
}

// 0x111937E0  slot 1
void CBattleGamePlayerBackupInfo::Assign(const IPlayerBackupInfo* pOther)
{
	check(pOther);												// MMOPermission.cpp:323  "pOther"
	const CBattleGamePlayerBackupInfo* pSrc = (const CBattleGamePlayerBackupInfo*)pOther;	// no kind check
	check(pSrc->m_pBackupData);									// MMOPermission.cpp:326  "pSrc->m_pBackupData" (this->m_pBackupData is not checked)
	appMemcpy(m_pBackupData, pSrc->m_pBackupData, sizeof(FBattleBackupData));
}

// 0x111938B0  slot 3: nothing is appended to FURL::Data for a battle backup (its values travel as URL options only).
void CBattleGamePlayerBackupInfo::AddURLData(FURL* pURL)
{
}

// 0x111956A0  slot 2: "Backup...=%i" options for HuxleyBattleGame.Login (HuxleyBattleGame.uc:273-279 reads the first seven; the
// game-type-specific ones are read by the Radar / PartsPickup / CTF game classes).
void CBattleGamePlayerBackupInfo::AddURLOptions(FURL* pURL)
{
	const FBattleBackupData* pData = m_pBackupData;
	if (pData->byGameType == 0)
	{
		GLog->Logf(TEXT("[MMOPermission] Invalid SimulBattle GameType."));
		return;
	}
	HxAddIntOption(pURL, TEXT("BackupLevelBP=%i"),    pData->wBackupLevelBP);
	HxAddIntOption(pURL, TEXT("BackupLevelScore=%i"), pData->wBackupLevelScore);
	HxAddIntOption(pURL, TEXT("BackupRankingBP=%i"),  pData->wBackupRankingBP);
	HxAddIntOption(pURL, TEXT("BackupKillCount=%i"),  pData->wBackupKillCount);
	HxAddIntOption(pURL, TEXT("BackupKillBP=%i"),     pData->wBackupKillBP);
	HxAddIntOption(pURL, TEXT("BackupDeathCount=%i"), pData->wBackupDeathCount);
	HxAddIntOption(pURL, TEXT("BackupDeathBP=%i"),    pData->wBackupDeathBP);
	switch (pData->byGameType)
	{
	case 2:		// radar domination
		HxAddIntOption(pURL, TEXT("BackupRadarActivationCount=%i"), pData->wGame[0]);
		HxAddIntOption(pURL, TEXT("BackupRadarReleaseCount=%i"),    pData->wGame[1]);
		HxAddIntOption(pURL, TEXT("BackupRadarDefenceCount=%i"),    pData->wGame[2]);
		HxAddIntOption(pURL, TEXT("BackupRadarDomBP=%i"),           pData->wGame[3]);
		HxAddIntOption(pURL, TEXT("BackupRadarReleaseBP=%i"),       pData->wGame[4]);
		HxAddIntOption(pURL, TEXT("BackupRadarDefenceBP=%i"),       pData->wGame[5]);
		break;
	case 3:		// parts pickup
		HxAddIntOption(pURL, TEXT("BackupPartsPickupCount=%i"), pData->wGame[0]);
		HxAddIntOption(pURL, TEXT("BackupPartsPickupBP=%i"),    pData->wGame[1]);
		break;
	case 4:		// capture the flag
		HxAddIntOption(pURL, TEXT("BackupCaptureFlagCount=%i"), pData->wGame[0]);
		HxAddIntOption(pURL, TEXT("BackupReturnFlagCount=%i"),  pData->wGame[1]);
		HxAddIntOption(pURL, TEXT("BackupGoalFlagCount=%i"),    pData->wGame[2]);
		HxAddIntOption(pURL, TEXT("BackupCaptureFlagBP=%i"),    pData->wGame[3]);
		HxAddIntOption(pURL, TEXT("BackupReturnFlagBP=%i"),     pData->wGame[4]);
		HxAddIntOption(pURL, TEXT("BackupGoalFlagBP=%i"),       pData->wGame[5]);
		break;
	default:	// game type 1 (and anything above 4): the common seven only
		break;
	}
}

/*-----------------------------------------------------------------------------
	CQuestGamePlayerBackupInfo   (kind 1, 8 bytes, wire: kind byte, WORD BackupLevelBP, BYTE count, count x (item id, quantity))
-----------------------------------------------------------------------------*/

// 0x111962F0  ctor
CQuestGamePlayerBackupInfo::CQuestGamePlayerBackupInfo(BYTE** ppSrc)
{
	m_pBackupData = new FQuestBackupData;						// 20 bytes via GMalloc, five zeroed dwords
	SWORD wLevelBP = 0;
	BYTE  byCount = 0;
	*ppSrc = HuxleyUnpack(*ppSrc, "wb", &wLevelBP, &byCount);
	m_pBackupData->BackupLevelBP = (INT)wLevelBP;				// movsx: a WORD above 32767 becomes negative
	if (byCount == 0)
	{
		return;
	}
	do
	{
		BYTE* pPair = NULL;
		*ppSrc = HuxleyUnpack(*ppSrc, "m", &pPair, 8);			// pointer into the packet
		FQuestBackupItem* pItem = (FQuestBackupItem*)pPair;
		m_pBackupData->Items.AddItem(*pItem);					// 0x111963C9..: grow (0x10966550 + 0x109015B0), copy the 8 bytes
	}
	while (--byCount != 0);
}

// 0x11196440 (body, not in the decomp) + 0x11196DE0 (slot 0 deleting wrapper; the decompiler named the body std::ios_base::~ios_base)
CQuestGamePlayerBackupInfo::~CQuestGamePlayerBackupInfo()
{
	if (m_pBackupData)
	{
		m_pBackupData->Items.Empty();							// 0x11194CB0: Remove(0, Num) then free Data
		delete m_pBackupData;									// GMalloc->Free
		m_pBackupData = NULL;
	}
}

// 0x11197200  slot 1
void CQuestGamePlayerBackupInfo::Assign(const IPlayerBackupInfo* pOther)
{
	check(pOther);												// MMOPermission.cpp:406  "pOther"
	const CQuestGamePlayerBackupInfo* pSrc = (const CQuestGamePlayerBackupInfo*)pOther;	// no kind check
	check(pSrc->m_pBackupData);									// MMOPermission.cpp:409  "pSrc->m_pBackupData"
	m_pBackupData->Unknown0      = pSrc->m_pBackupData->Unknown0;
	m_pBackupData->BackupLevelBP = pSrc->m_pBackupData->BackupLevelBP;
	m_pBackupData->Items         = pSrc->m_pBackupData->Items;	// 0x11196070 TArray<8-byte>::operator=
}

// 0x11194D40  slot 2
void CQuestGamePlayerBackupInfo::AddURLOptions(FURL* pURL)
{
	HxAddIntOption(pURL, TEXT("BackupLevelBP=%i"), m_pBackupData->BackupLevelBP);
}

// 0x11193B50  slot 3: item count (INT) then the raw (id, quantity) pairs. HuxleyQuestGame.ParsePlayerBackupData reads exactly this:
// the "first dword of the stream is the quest-item count".
void CQuestGamePlayerBackupInfo::AddURLData(FURL* pURL)
{
	HxUrlDataInt(pURL, m_pBackupData->Items.Num());
	if (m_pBackupData->Items.Num() > 0)
	{
		HxUrlDataBytes(pURL, m_pBackupData->Items.GetData(), 8 * m_pBackupData->Items.Num());
	}
}

/*-----------------------------------------------------------------------------
	CMMOPermission
-----------------------------------------------------------------------------*/

// 0x11196A50  ctor. Op 42 / op 155 build it on the stack, op 55 / op 157 on the heap.
CMMOPermission::CMMOPermission(const INT* pKey16, const F_PlayerInfo_* pPlayerInfo, INT nSquadUID, INT nSquadLeader)
{
	m_dwTick = GetTickCount();
	if (m_Key != pKey16)										// the exe tests this+1 == key (a caller passing the object's own key)
	{
		m_Key[0] = pKey16[0];
		m_Key[1] = pKey16[1];
		m_Key[2] = pKey16[2];
		m_Key[3] = pKey16[3];
	}
	m_pPlayer = new F_PlayerInfo_;								// 200 bytes, ctor 0x1112ADF0
	m_pPlayerItem = new FPlayerItem2;							// 112 bytes, ctor 0x11195190 (7 FItemInventory + FPlayerItem2::Alloc hook)
	*m_pPlayer = *pPlayerInfo;									// 0x1112F870 F_PlayerInfo_::operator=
	m_nSquadLeader = nSquadLeader;
	m_nSquadUID = nSquadUID;
	m_pBackup = NULL;
}

// 0x11196170  dtor. Frees what it owns but leaves the pointers dangling; the caller frees the object itself (stack objects: nothing).
CMMOPermission::~CMMOPermission()
{
	check(m_pPlayer);											// MMOPermission.cpp:70  "m_pPlayer"  (asserts before the null test below)
	if (m_pPlayer)
	{
		delete m_pPlayer;										// 0x11122190 ~F_Player_ (the other members are plain) + GMalloc->Free
	}
	check(m_pPlayerItem);										// MMOPermission.cpp:73  "m_pPlayerItem"
	if (m_pPlayerItem)
	{
		delete m_pPlayerItem;									// 0x111951F0 ~FPlayerItem2 (Dealloc hook + 7 FItemInventory) + Free
	}
	if (m_pBackup)
	{
		delete m_pBackup;										// virtual deleting dtor, flag 1
		m_pBackup = NULL;
	}
}

// 0x11193760  inline accessor
F_PlayerInfo_* CMMOPermission::GetPlayer()
{
	check(m_pPlayer);											// MMOPermission.cpp:254  "m_pPlayer"
	return m_pPlayer;
}

// 0x11196B60  member-wise copy (operator= forwards here, 0x11196C90 / 0x11196CB0). Quirks: m_dwTick restarts from GetTickCount();
// a backup is copied only when THIS already has one (none is created) and then Assign asserts pOther->m_pBackup.
void CMMOPermission::Assign(const CMMOPermission* pOther)
{
	m_dwTick = GetTickCount();
	m_Key[0] = pOther->m_Key[0];
	m_Key[1] = pOther->m_Key[1];
	m_Key[2] = pOther->m_Key[2];
	m_Key[3] = pOther->m_Key[3];
	if (m_pPlayer == NULL)
	{
		m_pPlayer = new F_PlayerInfo_;
	}
	*m_pPlayer = *pOther->m_pPlayer;							// 0x1112F870
	if (m_pPlayerItem == NULL)
	{
		m_pPlayerItem = new FPlayerItem2;
	}
	*m_pPlayerItem = *pOther->m_pPlayerItem;					// 0x11196290 FPlayerItem2::operator= (7 x list copy 0x111236C0 + bCount/bSize/bInventoryIndex)
	m_nSquadUID = pOther->m_nSquadUID;
	m_nSquadLeader = pOther->m_nSquadLeader;
	if (m_pBackup)
	{
		m_pBackup->Assign(pOther->m_pBackup);
	}
}

// 0x11196CD0  Reads the kind byte of the backup record that follows byPCRoomValid in ops 42 / 55 / 155 / 157 and builds m_pBackup.
// Returns the cursor after what it consumed. Kind 0: nothing (m_pBackup left as it was). Kind 1: quest backup. Kind 2: battle backup.
// Any other kind: m_pBackup = NULL (a previous backup would leak) and the cursor stays after the kind byte.
BYTE* CMMOPermission::ReadBackupInfo(BYTE* pSrc)
{
	BYTE byKind = 0;
	pSrc = HuxleyUnpack(pSrc, "b", &byKind);
	if (byKind == 0)
	{
		return pSrc;
	}
	if (byKind == 1)
	{
		m_pBackup = new CQuestGamePlayerBackupInfo(&pSrc);		// 8 bytes, ctor 0x111962F0
		return pSrc;
	}
	if (byKind != 2)
	{
		m_pBackup = NULL;
		return pSrc;
	}
	m_pBackup = new CBattleGamePlayerBackupInfo(&pSrc);			// 12 bytes, ctor 0x11193A50
	return pSrc;
}

// 0x11195340  The player options of the travel URL (the host's GameInfo::Login / the quest game parse them: PID, Name, Character, Team,
// Level, CombatStyle, SquadUID, SquadLeader, Spectator, Admin). Quirk: Name is inserted verbatim, no URL escaping.
void CMMOPermission::AddURLOptions(FURL* pURL)
{
	check(m_pPlayer);											// MMOPermission.cpp:120  "m_pPlayer"
	F_PlayerInfo_* pPlayer = m_pPlayer;
	HxAddIntOption(pURL, TEXT("PID=%i"), pPlayer->stPlayer.nPID);
	pURL->AddOption(*FString::Printf(TEXT("Name=%s"), *pPlayer->stPlayer.strName));
	HxAddIntOption(pURL, TEXT("Character=%i"), pPlayer->stPlayer.nIndex);
	HxAddIntOption(pURL, TEXT("Team=%i"), pPlayer->stPlayer.nIndex - 1);	// team = character - 1
	HxAddIntOption(pURL, TEXT("Level=%i"), pPlayer->stCharInfo.nLevel);
	HxAddIntOption(pURL, TEXT("CombatStyle=%i"), (INT)pPlayer->stCharInfo.byStyle);
	HxAddIntOption(pURL, TEXT("SquadUID=%i"), m_nSquadUID);
	HxAddIntOption(pURL, TEXT("SquadLeader=%i"), m_nSquadLeader);
	INT nUserStatus = pPlayer->stPlayer.nUserStatus;
	if (nUserStatus == 90)
	{
		pURL->AddOption(TEXT("Spectator=1"));
	}
	else if (nUserStatus >= 100)
	{
		pURL->AddOption(TEXT("Admin=1"));
	}
	if (m_pBackup)
	{
		m_pBackup->AddURLOptions(pURL);							// slot 2
	}
}

// 0x11194450  The binary half: the descriptor fields the player's Login needs, appended to FURL::Data in this exact order
// (the quest/battle game's PostData parser reads them back in the same order; the wire order of ops 42 / 55 / 157 is the same):
//   25 custom bytes, money, level, rank, BP, respawn count, 5 skill slots, durative items, personal buffs, licences, PCRoomValid,
//   [backup data], then the item lists of inventories 1, 3, 4, 6 (belt, weapon, armor, skill) as raw 32-byte FGenericItem records.
// Quirks: the five skill slots are read straight from nSkillSlot's data pointer without looking at its Num; the PersonalBuff record
// skips byCanBeCumulated (+6); the item counts are NOT written here (the Login side reads the lists from the backup/inventory it
// already has), only the records.
void CMMOPermission::AddURLData(FURL* pURL)
{
	check(m_pPlayer);											// MMOPermission.cpp:147  "m_pPlayer"
	F_PlayerInfo_* pPlayer = m_pPlayer;
	const BYTE* pCustom = (const BYTE*)&pPlayer->stCustom;
	for (INT i = 0; i < 25; i++)								// bytes 136..160 of the descriptor, one call each
	{
		HxUrlDataByte(pURL, pCustom[i]);
	}
	HxUrlDataInt(pURL, pPlayer->stPlayer.nMoney);
	HxUrlDataInt(pURL, pPlayer->stCharInfo.nLevel);
	HxUrlDataByte(pURL, pPlayer->stCharInfo.byRank);
	HxUrlDataInt(pURL, pPlayer->stPtInfo.nBP);
	HxUrlDataInt(pURL, pPlayer->stPlayerProperty.nRespawnCount);
	for (INT i = 0; i < 5; i++)
	{
		HxUrlDataInt(pURL, ((const INT*)pPlayer->stPlayer.nSkillSlot.GetData())[i]);
	}
	HxUrlDataInt(pURL, pPlayer->stPlayer.DurativeItems.Num());
	for (INT i = 0; i < pPlayer->stPlayer.DurativeItems.Num(); i++)
	{
		const FDurativeItem& Item = pPlayer->stPlayer.DurativeItems(i);
		HxUrlDataInt(pURL, Item.nItemID);
		HxUrlDataInt(pURL, Item.nOptionValue);
		HxUrlDataInt(pURL, Item.nExpirationDate);
		HxUrlDataByte(pURL, Item.byCityItemGroup);
	}
	HxUrlDataInt(pURL, pPlayer->stPlayer.PersonalBuffs.Num());
	for (INT i = 0; i < pPlayer->stPlayer.PersonalBuffs.Num(); i++)
	{
		const FPersonalBuff& Buff = pPlayer->stPlayer.PersonalBuffs(i);
		HxUrlDataInt(pURL, Buff.nID);
		HxUrlDataByte(pURL, Buff.byGroup);
		HxUrlDataByte(pURL, Buff.byModifierType);
		HxUrlDataByte(pURL, Buff.byLevel);						// +7; +6 byCanBeCumulated is skipped
		HxUrlDataInt(pURL, Buff.nExpirationDate);
	}
	HxUrlDataInt(pURL, pPlayer->stPlayer.nLicenseList.Num());
	for (INT i = 0; i < pPlayer->stPlayer.nLicenseList.Num(); i++)
	{
		HxUrlDataInt(pURL, pPlayer->stPlayer.nLicenseList(i));
	}
	HxUrlDataByte(pURL, pPlayer->stPlayer.byPCRoomValid);
	if (m_pBackup)
	{
		m_pBackup->AddURLData(pURL);							// slot 3
	}
	for (INT Inven = 0; Inven < INVEN_END; Inven++)
	{
		if ((1 << Inven) & ((1 << INVEN_BELT) | (1 << INVEN_WEAPON) | (1 << INVEN_ARMOR) | (1 << INVEN_SKILL)))	// mask 0x5A
		{
			const TArray<FGenericItem>& List = m_pPlayerItem->Inventories[Inven].List;
			HxUrlDataBytes(pURL, List.GetData(), 32 * List.Num());
		}
	}
}

/*-----------------------------------------------------------------------------
	The tables: free functions. Names ours except MMOPermission_CheckTimeouts / MMOPermission_LoadConfig / MMOPermission_Verify,
	which earlier slices already use.
-----------------------------------------------------------------------------*/

// 0x11193B90  Run once from UHuxleyGameEngine::Init (HuxleyEngine_05). No default is applied: the global is BSS (0), so without the
// key every permission times out at the first sweep that is a millisecond later. The shipped DefaultEngine.ini has 30000.
void MMOPermission_LoadConfig()
{
	GConfig->GetInt(TEXT("MMOPermission"), TEXT("CheckVerifyTimeout"), GMMOCheckVerifyTimeout, GEngineIni);	// FConfigCacheIni slot 4; filename global 0x123A2C18 (see NOTES: GEngineIni?)
	GLog->Logf(TEXT("[MMOPermission] CheckVerifyTimeout:%d"), GMMOCheckVerifyTimeout);
}

// 0x11196500  Called from CClientTcpLink::Tick (0x111254A0, slot 12) and UHuxleyGameEngine's tick (0x111A9EF0 / 0x111AAE64):
// drops every pending permission whose HELLO did not arrive within CheckVerifyTimeout ms and tells the master (op 199 d=PID through
// pTcpLink slot 30, the header's SendQuestRoomNotice; the use here suggests "verify failed" - name unverified).
void MMOPermission_CheckTimeouts(CClientTcpLink* pTcpLink)
{
	check(pTcpLink);											// MMOPermission.cpp:465  "pTcpLink"
	TMMOPermissionMap<INT>::FIterator It(GMMOPermissions);
	INT Index = It.Index;
	while (Index >= 0 && Index < GMMOPermissions.Pairs.Num())
	{
		CMMOPermission* pPermission = GMMOPermissions.Pairs(Index).Value;		// no null test
		if (GetTickCount() - pPermission->m_dwTick > (DWORD)GMMOCheckVerifyTimeout)	// unsigned compare (jbe)
		{
			pTcpLink->SendQuestRoomNotice(GMMOPermissions.Pairs(Index).Key);		// vtable +0x78
			GLog->Logf(TEXT("[MMOPermission] Permission verify timeout! (PID:%d)"), GMMOPermissions.Pairs(Index).Key);
			INT RemovedIndex = Index--;
			GMMOPermissions.RemoveAt(RemovedIndex);				// 0x11193ED0
			delete pPermission;									// 0x11196170 + GMalloc->Free
		}
		do { ++Index; } while (Index < GMMOPermissions.Pairs.Num() && GMMOPermissions.Pairs(Index).bFree);
	}
}

// 0x11196640  Called by the op 55 / op 157 handler (0x111C0920) before it inserts a fresh permission for the same PID: frees an old one.
void MMOPermission_RemoveVerify(INT PID)
{
	TMMOPermissionMap<INT>::FPair* pPair = GMMOPermissions.FindPair(PID);
	if (pPair)
	{
		CMMOPermission* pPermission = pPair->Value;
		if (pPermission)
		{
			delete pPermission;
			GMMOPermissions.Remove(PID);						// 0x11193BD0
			GLog->Logf(TEXT("[MMOPermission] Duplicate verify remove! (PID:%d)"), PID);	// logged only when something was freed
		}
	}
}

// 0x111966C0  Called from the world's player login on the host (0x10ADCA80): the connection's verified permission is written into
// the player's URL (options, then data) and consumed.
void MMOPermission_ApplyToURL(UNetConnection* Connection, FURL* pURL)
{
	TMMOPermissionMap<UNetConnection*>::FPair* pPair = GMMOConnectionPermissions.FindPair(Connection);
	if (pPair)
	{
		CMMOPermission* pPermission = pPair->Value;
		if (pPermission)
		{
			pPermission->AddURLOptions(pURL);					// 0x11195340
			pPermission->AddURLData(pURL);						// 0x11194450
			delete pPermission;
			GMMOConnectionPermissions.Remove(Connection);		// 0x11193C70
		}
	}
}

// 0x11196750  Called on connection teardown (0x10B45DC0): drop the connection's permission if the login never consumed it.
void MMOPermission_RemoveConnection(UNetConnection* Connection)
{
	TMMOPermissionMap<UNetConnection*>::FPair* pPair = GMMOConnectionPermissions.FindPair(Connection);
	if (pPair)
	{
		CMMOPermission* pPermission = pPair->Value;
		if (pPermission)
		{
			delete pPermission;
			GMMOConnectionPermissions.Remove(Connection);
		}
	}
}

// 0x11196E50  Destroy every permission in both tables and reset both tables to their empty state (called from 0x11197860, a static
// shutdown routine).
void MMOPermission_Shutdown()
{
	for (TMMOPermissionMap<INT>::FIterator It(GMMOPermissions); It; ++It)
	{
		CMMOPermission* pPermission = It->Value;
		if (pPermission)
		{
			delete pPermission;
		}
	}
	GMMOPermissions.EmptyAll();									// 0x11194A10 + FreeList / HashCount / Hash / Count = 0
	for (TMMOPermissionMap<UNetConnection*>::FIterator It(GMMOConnectionPermissions); It; ++It)
	{
		CMMOPermission* pPermission = It->Value;
		if (pPermission)
		{
			delete pPermission;
		}
	}
	GMMOConnectionPermissions.EmptyAll();						// 0x11194B00 + resets
}

// 0x11196FD0  Op 55 / op 157 handler: register the pending permission under the PID. An existing entry's value is replaced WITHOUT
// being freed (the handler calls MMOPermission_RemoveVerify first).
void MMOPermission_InsertVerify(INT PID, CMMOPermission* pVerify)
{
	check(pVerify);												// MMOPermission.cpp:486  "pVerify"
	GMMOPermissions.Set(PID, pVerify);							// 0x111967D0
	GLog->Logf(TEXT("[MMOPermission] Insert verify. (PID:%d)"), PID);
}

// 0x11197060  The host's HELLO check (FHuxleyAsyncNetPendingWorld::NotifyReceivedText 0x111AA240 and 0x10ADCA80): is there a pending
// permission for PID and does the HELLO's KEY= match its 16-byte key? On success the PID goes into the connection, the permission moves
// to the connection table and leaves the PID table. On a key mismatch the pending entry is REMOVED from the table but not freed (leak)
// and the log line is "[MMOPermission] ..." (HuxleyEngine_06's comment says "[MMO]"). Returns 1 / 0.
UBOOL MMOPermission_Verify(INT PID, const FGuid* Key, UNetConnection* Connection)
{
	TMMOPermissionMap<INT>::FPair* pPair = GMMOPermissions.FindPair(PID);
	if (pPair == NULL)
	{
		return 0;
	}
	CMMOPermission* pPermission = pPair->Value;
	if (pPermission == NULL)
	{
		return 0;
	}
	const FGuid* pServerKey = (const FGuid*)pPermission->m_Key;
	if ((Key->A ^ pServerKey->A) | (Key->B ^ pServerKey->B) | (Key->C ^ pServerKey->C) | (Key->D ^ pServerKey->D))
	{
		FString ClientKey = Key->String();						// 0x1094C5D0
		FString ServerKey = pServerKey->String();
		GLog->Logf(TEXT("[MMOPermission] Different verify key! (Server:%s, Client:%s)"), *ServerKey, *ClientKey);
		GMMOPermissions.Remove(PID);
		return 0;
	}
	HX_CONN_PID(Connection) = PID;								// UNetConnection +0x4F7C
	GMMOConnectionPermissions.Set(Connection, pPermission);		// 0x111968F0
	GMMOPermissions.Remove(PID);								// 0x11193BD0
	return 1;
}
