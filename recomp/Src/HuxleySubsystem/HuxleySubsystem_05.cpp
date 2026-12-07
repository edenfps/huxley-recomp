// HuxleySubsystem_05.cpp - huxleysubsystem.cpp reconstruction, slice 05 (functions idx 312-342 of huxleysubsystem.tags.tsv,
// 0x111CBAA0 - 0x111CF640, huxleysubsystem.c lines 7508-10101).
// Contents: the three per-player result senders (SendBattleResult op 3/114, SendQuestResult and SendPlayerQuestResult op 60),
// the GameSpy-style profile reader ReadProfileSettings (vtable slot 96), the in-game-shop script loader LoadShopScript, and the
// compiler-generated constructor/destructor/class-registration pieces of UHuxleySubsystem (listed in NOTES, not written).
// See HuxleySubsystem_05.NOTES.md for the function table, the wire layouts and the cross-check against the server.
//
// Pack letters (CClientTcpLink::Send, mirror HuxleyUnpack): b BYTE, w WORD, d INT, s string, m pointer + INT byte count.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleySubsystem_03.types.h"      // g_lpServerTcpLink
#include "HuxleySubsystem_05.types.h"

// The account link exists and is connected (open-coded at every sender).
#define CLIENT_LINK_READY() (GIsClient && g_lpClientTcpLink && g_lpClientTcpLink->IsConnected())

// 0x10BD7F60 (UnController.cpp:2713) AGameReplicationInfo::GetEncodeInt(emType, nEncode) = nEncode / EncodeMagicNumber[emType]
// (GRI +0x254). The disassembly passes the receiver in ecx; Hex-Rays lost it. Slice 01 treats it as the GRI, and so do we (guess).
#if RECOMP_ENGINE_3240
#define HX_GET_ENCODE_INT(GRI, emType, nEncode) ((GRI)->GetEncodeInt((emType), (nEncode)))
#else
#define HX_GET_ENCODE_INT(GRI, emType, nEncode) ((nEncode) / ((INT*)((BYTE*)(GRI) + 0x254))[(emType)])
#endif

// ---- helpers outside this slice -------------------------------------------------------------------------------------
extern FIGSShopManager* GIGSShopManager;                                  // 0x123F1068 (declared in slice 02)
// 0x111C5B10 (slice 02): creates / re-initialises the shop download manager.
extern FIGSShopManager* IGS_CreateShopManager(const ANSICHAR* szHost, const ANSICHAR* szRemotePath, SWORD nZone, SWORD nYear, SWORD nYearID);
// 0x111F8290 is UHuxleyProfileSettings::RefreshFromProfileSettings (HuxleyUI_10.cpp); the call below uses the member.

/*-----------------------------------------------------------------------------
	Profile file
-----------------------------------------------------------------------------*/

// 0x111CAD40 (helper)  "<game config dir>UserProfile": 0x10974410 appends "Config\\" to the game directory (0x109743E0),
// 0x111CAD40 appends "UserProfile".
static FString GetProfileFilename()
{
	return appGameConfigDir() + TEXT("UserProfile");
}

// 0x111CBAA0  Does the profile file exist and count as a file?  GetFileAttributesW != INVALID_FILE_ATTRIBUTES and
// !(attr & FILE_ATTRIBUTE_DEVICE) || !(attr & FILE_ATTRIBUTE_DIRECTORY).
// EXE QUIRK (reproduced): a directory named UserProfile still counts as existing unless it is also flagged as a device.
static UBOOL ProfileFileExists()
{
	FString Path = GetProfileFilename();
	DWORD Attributes = GetFileAttributesW(*Path);
	return Attributes != INVALID_FILE_ATTRIBUTES
		&& ((Attributes & FILE_ATTRIBUTE_DEVICE) == 0 || (Attributes & FILE_ATTRIBUTE_DIRECTORY) == 0);
}

/*-----------------------------------------------------------------------------
	Per-player result blocks (inlined three times in the exe: SendBattleResult, SendQuestResult, SendPlayerQuestResult)
-----------------------------------------------------------------------------*/

// Fills the 27-byte durability block (4 weapons then 5 armors, 3 bytes each) and the 12-byte weapon-use block (4 x
// {category, kills}) of one PRI. Logs exactly what the exe logs. bLogIndex selects the battle variant of the "WeaponUseData"
// log line (it prints the weapon index too; the quest senders' line does not).
// Durability is the low byte of FGenericItem.nGeneral3 (item byte +28) of the weapon (inventory 3) / armor (inventory 4) cells.
// EXE QUIRKS (reproduced): no bounds check on the 4 / 5 cells; the kill WORD is read from KillList[i] without checking
// KillList.Num(); the "== -1" branch after the index search is dead (i < Num guarantees a hit).
static void BuildResultDurabilityAndWeaponUse(AHuxleyMultiPlayerReplicationInfo* pPRI, UHuxleyItemWrapper* pWrapper,
	FResultDurability* Durability /*9*/, FResultWeaponUse* WeaponUse /*4*/, UBOOL bLogIndex)
{
	TArray<INT> WeaponKillList = pPRI->eventGetWeaponKillList();            // 0x111CBB20
	TArray<INT> WeaponIndexList = pPRI->eventGetWeaponIndexList();          // 0x111CBBC0
	FItemInventory& Weapons = pWrapper->m_Data.Inventories[3];
	FItemInventory& Armors = pWrapper->m_Data.Inventories[4];

	for (INT i = 0; i < 4; i++)
	{
		BYTE Dura = (BYTE)Weapons.List.GetTypedData()[i].nGeneral3;
		Durability[i].Inven = 3;
		Durability[i].Cell = (BYTE)i;
		Durability[i].Durability = Dura;
		debugf(TEXT("WeaponDura PID: (%i) Inven: (%i) Cell: (%i) Dura: (%i) "), pPRI->nPID, 3, i, Dura);
		if (i >= WeaponIndexList.Num())
		{
			WeaponUse[i].Category = 0;
			WeaponUse[i].Kills = 0;
			debugf(TEXT("i <WeaponIndexList.Num() PID: (%i) byCategory: (%i) Kill: (%i)"), pPRI->nPID, 0, 0);
		}
		else
		{
			INT WeaponIndex = WeaponIndexList(i);
			INT Found = WeaponIndexList.FindItemIndex(WeaponIndex);
			if (Found == INDEX_NONE)
			{
				WeaponUse[i].Category = 0;
				WeaponUse[i].Kills = 0;
				debugf(TEXT("WeaponUseData INDEXNONE PID: (%i) byCategory: (%i) Kill: (%i)"), pPRI->nPID, 0, 0);
			}
			else
			{
				WeaponUse[i].Category = (BYTE)(WeaponIndex % 1000 / 100);
				WeaponUse[i].Kills = (WORD)WeaponKillList.GetTypedData()[i];
				if (bLogIndex)
					debugf(TEXT("WeaponUseData PID: (%i) Index:(%i) byCategory: (%i) Kill: (%i)"), pPRI->nPID, WeaponIndex, WeaponUse[i].Category, WeaponUse[i].Kills);
				else
					debugf(TEXT("WeaponUseData PID: (%i) byCategory: (%i) Kill: (%i)"), pPRI->nPID, WeaponUse[i].Category, WeaponUse[i].Kills);
			}
		}
	}
	for (INT i = 0; i < 5; i++)
	{
		BYTE Dura = (BYTE)Armors.List.GetTypedData()[i].nGeneral3;
		Durability[4 + i].Inven = 4;
		Durability[4 + i].Cell = (BYTE)i;
		Durability[4 + i].Durability = Dura;
		debugf(TEXT("ArmorDura PID: (%d) Inven: (%d) Cell: (%d) Dura: (%d) "), pPRI->nPID, 4, i, Dura);
	}
}

// Sum of the assist points plus heals / of the objective counters; the two numbers that fill FResultSummary.AssistSum/ObjectiveSum.
static INT ResultAssistSum(const AHuxleyMultiPlayerReplicationInfo* pPRI)
{
	return pPRI->PlayerAssistantPoints.LeaderPoint + pPRI->PlayerAssistantPoints.MedicPoint + pPRI->PlayerAssistantPoints.RepairPoint
		+ pPRI->EventHealingCount + pPRI->PlayerAssistantPoints.HackingPoint;
}
static INT ResultObjectiveSum(const AHuxleyMultiPlayerReplicationInfo* pPRI)
{
	return pPRI->RadarActivationCount + pPRI->RadarReleaseCount + pPRI->RadarDefenceCount + pPRI->CaptureFlagCount
		+ pPRI->ReturnFlagCount + pPRI->PartsPickupCount + pPRI->GoalFlagCount;
}

// The 104-byte detail block, identical in all three senders: 26 INTs.
static void BuildResultDetail(const AHuxleyMultiPlayerReplicationInfo* pPRI, FResultDetail& Detail)
{
	INT* v = Detail.Value;
	v[0]  = pPRI->PlayerAssistantPoints.LeaderPoint;      // 0x4F8
	v[1]  = pPRI->EventHealingCount;                      // 0x408
	v[2]  = pPRI->PlayerAssistantPoints.MedicPoint;       // 0x4FC
	v[3]  = pPRI->PlayerAssistantPoints.HackingPoint;     // 0x500
	v[4]  = pPRI->PlayerAssistantPoints.RepairPoint;      // 0x504
	v[5]  = pPRI->RadarReleaseCount;                      // 0x50C
	v[6]  = pPRI->RadarActivationCount;                   // 0x508
	v[7]  = pPRI->RadarDefenceCount;                      // 0x510
	v[8]  = pPRI->CaptureFlagCount;                       // 0x514
	v[9]  = pPRI->GoalFlagCount;                          // 0x51C
	v[10] = pPRI->ReturnFlagCount;                        // 0x518
	v[11] = pPRI->PartsPickupCount;                       // 0x520
	for (INT i = 0; i < 7; i++)
	{
		v[12 + i] = pPRI->MySpreeRecord[i];               // 0x524..
		v[19 + i] = pPRI->MyMultiKillRecord[i];           // 0x540..
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySubsystem - result senders
-----------------------------------------------------------------------------*/

// 0x111CBE10  (native SendBattleResult; log "void UHuxleySubsystem::SendBattleResult()")  End-of-match report.
// 1. GRI check (HuxleySubsystem.cpp:676). NetMode 1 (dedicated server): op 0 "bb" {GRI.WinSpecies, GRI.DominatingVictory} on
//    g_lpServerTcpLink (only a null check). NetMode 2 (listen server): logs "C2S_SIMUL_LISTEN_FINISH" and sends op 115 "" on
//    the account link.
// 2. For every PRI with nPID != 0 (HuxleySubsystem.cpp:690/709 checks): MyBattleHostQT = 0; on a listen server, the host's own
//    PRI gets a 3.5% QT bonus; durability / weapon-use blocks; summary and detail blocks; then op 3 (dedicated, on the server
//    link) or op 114 (listen, account link, only when connected) "dbbmmmm": nPID, PRI->BattleRank (+0x2B0), 9 (record count),
//    27-byte durability, 12-byte weapon use, 48-byte summary, 104-byte detail.
// EXE QUIRKS (reproduced): (1) the host QT log passes a float to %d (promoted to double: prints garbage); (2) the
// "BattleResult<1>" log passes Deaths as a float to %i, which shifts the HeadShot/Heal arguments by one slot; (3) GameType is
// read through Game without a null check; (4) when the item wrapper is missing the zeroed blocks are still sent (the quest
// senders send nothing in that case); (5) the summary's PlayTime field is a bit copy of the INT BattlePlayTime.
void UHuxleySubsystem::SendBattleResult()
{
	debugf(TEXT("void UHuxleySubsystem::SendBattleResult()"));
	AHuxleyGameReplicationInfo* pGRI = (AHuxleyGameReplicationInfo*)GWorld->GetWorldInfo()->GRI;
	check(pGRI);                                                        // HuxleySubsystem.cpp:676
	if (GWorld->GetWorldInfo()->NetMode == NM_DedicatedServer)
	{
		if (g_lpServerTcpLink)
		{
			INT nDominatingVictory = pGRI->eventDominatingVictory();    // 0x111C3DC0
			BYTE bySpecies = pGRI->eventWinSpecies();                   // 0x111C3E00
			g_lpServerTcpLink->Send(0, "bb", bySpecies, nDominatingVictory);
		}
	}
	else if (GWorld->GetWorldInfo()->NetMode == NM_ListenServer)
	{
		debugf(TEXT("C2S_SIMUL_LISTEN_FINISH"));
		if (CLIENT_LINK_READY())
		{
			g_lpClientTcpLink->Send(115, "");
		}
	}

	TArray<APlayerReplicationInfo*>* pPRIArray = &pGRI->PRIArray;
	check(pPRIArray);                                                   // HuxleySubsystem.cpp:690

	FResultDurability Durability[9];
	FResultWeaponUse WeaponUse[4];
	FResultSummary Summary;
	FResultDetail Detail;
	appMemzero(Durability, sizeof(Durability));
	appMemzero(WeaponUse, sizeof(WeaponUse));
	appMemzero(&Summary, sizeof(Summary));
	appMemzero(&Detail, sizeof(Detail));

	for (INT i = 0; i < pPRIArray->Num(); i++)
	{
		AHuxleyMultiPlayerReplicationInfo* pPRI = (AHuxleyMultiPlayerReplicationInfo*)(*pPRIArray)(i);
		check(pPRI->IsA( AHuxleyMultiPlayerReplicationInfo::StaticClass()));   // HuxleySubsystem.cpp:709
		if (pPRI->nPID == 0)
			continue;

		pPRI->MyBattleHostQT = 0.0f;
		if (GWorld->GetWorldInfo()->NetMode == NM_ListenServer)
		{
			INT nMyPID = eventGetPlayerPID();
			if (nMyPID == pPRI->nPID)
			{
				INT nQT = pPRI->QT;
				FLOAT fHostQT = (FLOAT)(35 * nQT / 1000);
				pPRI->MyBattleHostQT = fHostQT;
				debugf(TEXT("[GameTest] QT : %d + HostQT : %d"), nQT, fHostQT);          // float through %d, as shipped
				pPRI->QT = (INT)((FLOAT)pPRI->QT + pPRI->MyBattleHostQT);
			}
		}

		UHuxleyItemWrapper* pWrapper = pPRI->eventGetItemWrapper();
		if (pWrapper)
		{
			BuildResultDurabilityAndWeaponUse(pPRI, pWrapper, Durability, WeaponUse, TRUE);
		}

		BYTE byGameType = ((AHuxleyGame*)GWorld->GetWorldInfo()->Game)->BZGameType;       // Game +0x366
		FLOAT fDeaths = pPRI->Deaths;
		debugf(TEXT("BattleResult<1> [BP] PID: (%i) BP: (%i) Lunar: (%i) GameType(%i) IsWinner(%i), Kills(%i) Deaths(%i) HeadShot(%i) Heal(%i)"),
			pPRI->nPID, HX_GET_ENCODE_INT(pGRI, 1, pPRI->LevelBP), pPRI->LunarOreAmount, byGameType, pPRI->bIsWinTeam ? 1 : 0,
			pPRI->Kills, fDeaths, pPRI->EventHeadShotCount, pPRI->EventHealingCount);

		Summary.nPID = pPRI->nPID;
		Summary.GameType = byGameType;
		Summary.bWinner = pPRI->bIsWinTeam ? 1 : 0;
		Summary.Kills = pPRI->Kills;
		Summary.Deaths = (INT)pPRI->Deaths;
		Summary.AssistSum = ResultAssistSum(pPRI);
		Summary.ObjectiveSum = ResultObjectiveSum(pPRI);
		Summary.PlayTime = pPRI->BattlePlayTime;
		Summary.LevelBP = HX_GET_ENCODE_INT(pGRI, 1, pPRI->LevelBP);
		Summary.Lunarites = pPRI->LunarOreAmount;
		Summary.HeadShots = pPRI->EventHeadShotCount;
		Summary.Heals = pPRI->EventHealingCount;
		Summary.QT = (WORD)pPRI->QT;
		BuildResultDetail(pPRI, Detail);

		if (GWorld->GetWorldInfo()->NetMode == NM_DedicatedServer)
		{
			if (g_lpServerTcpLink)
				g_lpServerTcpLink->Send(3, "dbbmmmm", pPRI->nPID, pPRI->BattleRank, 9, Durability, 27, WeaponUse, 12, &Summary, 48, &Detail, 104);
		}
		else if (GWorld->GetWorldInfo()->NetMode == NM_ListenServer && CLIENT_LINK_READY())
		{
			g_lpClientTcpLink->Send(114, "dbbmmmm", pPRI->nPID, pPRI->BattleRank, 9, Durability, 27, WeaponUse, 12, &Summary, 48, &Detail, 104);
		}
	}
}

// Shared by the two quest senders: the summary block of SendQuestResult / SendPlayerQuestResult (op 60). Same layout as the battle
// one, except: GameType is the constant 11, Kills is PRI->EnemyKills (+0x4F4, not the engine Kills), LevelBP is the raw member
// (not GetEncodeInt-ed) and there is no host-QT adjustment.
static void BuildQuestResultSummary(const AHuxleyMultiPlayerReplicationInfo* pPRI, FResultSummary& Summary)
{
	Summary.nPID = pPRI->nPID;
	Summary.GameType = 11;
	Summary.bWinner = pPRI->bIsWinTeam ? 1 : 0;
	Summary.Kills = pPRI->EnemyKills;
	Summary.Deaths = (INT)pPRI->Deaths;
	Summary.AssistSum = ResultAssistSum(pPRI);
	Summary.ObjectiveSum = ResultObjectiveSum(pPRI);
	Summary.PlayTime = pPRI->BattlePlayTime;
	Summary.LevelBP = pPRI->LevelBP;
	Summary.Lunarites = pPRI->LunarOreAmount;
	Summary.HeadShots = pPRI->EventHeadShotCount;
	Summary.Heals = pPRI->EventHealingCount;
	Summary.QT = (WORD)pPRI->QT;
}

// 0x111CC880  (IDB name UHuxleySubsystem::SendQuestResult; log "void UHuxleySubsystem::SendQuestResult()")  Quest end report for
// every PRI with nPID != 0 that has an item wrapper: op 60 "dbmmmm" {nPID, 9, durability 27, weapon use 12, summary 48, detail 104}
// on the account link when connected. The array check precedes the log line. Nothing is sent for a PRI without a wrapper.
void UHuxleySubsystem::SendQuestResult()
{
	TArray<APlayerReplicationInfo*>* pPRIArray = &GWorld->GetWorldInfo()->GRI->PRIArray;
	check(pPRIArray);                                                   // HuxleySubsystem.cpp:1257
	debugf(TEXT("void UHuxleySubsystem::SendQuestResult()"));

	FResultDurability Durability[9];
	FResultWeaponUse WeaponUse[4];
	FResultSummary Summary;
	FResultDetail Detail;
	appMemzero(Durability, sizeof(Durability));
	appMemzero(WeaponUse, sizeof(WeaponUse));
	appMemzero(&Summary, sizeof(Summary));
	appMemzero(&Detail, sizeof(Detail));

	for (INT i = 0; i < pPRIArray->Num(); i++)
	{
		AHuxleyMultiPlayerReplicationInfo* pPRI = (AHuxleyMultiPlayerReplicationInfo*)(*pPRIArray)(i);
		check(pPRI->IsA( AHuxleyMultiPlayerReplicationInfo::StaticClass()));   // HuxleySubsystem.cpp:1275
		if (pPRI->nPID == 0)
			continue;
		UHuxleyItemWrapper* pWrapper = pPRI->eventGetItemWrapper();
		if (pWrapper)
		{
			BuildResultDurabilityAndWeaponUse(pPRI, pWrapper, Durability, WeaponUse, FALSE);
			BuildQuestResultSummary(pPRI, Summary);
			BuildResultDetail(pPRI, Detail);
			if (CLIENT_LINK_READY())
			{
				g_lpClientTcpLink->Send(60, "dbmmmm", pPRI->nPID, 9, Durability, 27, WeaponUse, 12, &Summary, 48, &Detail, 104);
			}
		}
	}
}

// 0x111CCF40  (log "void UHuxleySubsystem::SendPlayerQuestResult()"; exec thunk takes int nPID; `this` is not used)  Same as
// SendQuestResult but for the single PRI whose nPID equals the argument (the first match; a zero argument matches nothing).
// The IsA check uses AHuxleyQuestPlayerReplicationInfo (HuxleySubsystem.cpp:1417) although the fields read are the multi-PRI ones.
void UHuxleySubsystem::SendPlayerQuestResult(INT nPID)
{
	TArray<APlayerReplicationInfo*>* pPRIArray = &GWorld->GetWorldInfo()->GRI->PRIArray;
	check(pPRIArray);                                                   // HuxleySubsystem.cpp:1399
	debugf(TEXT("void UHuxleySubsystem::SendPlayerQuestResult()"));

	FResultDurability Durability[9];
	FResultWeaponUse WeaponUse[4];
	FResultSummary Summary;
	FResultDetail Detail;
	appMemzero(Durability, sizeof(Durability));
	appMemzero(WeaponUse, sizeof(WeaponUse));
	appMemzero(&Summary, sizeof(Summary));
	appMemzero(&Detail, sizeof(Detail));

	for (INT i = 0; i < pPRIArray->Num(); i++)
	{
		AHuxleyMultiPlayerReplicationInfo* pPRI = (AHuxleyMultiPlayerReplicationInfo*)(*pPRIArray)(i);
		check(pPRI->IsA( AHuxleyQuestPlayerReplicationInfo::StaticClass()));   // HuxleySubsystem.cpp:1417
		if (nPID && nPID == pPRI->nPID)
		{
			UHuxleyItemWrapper* pWrapper = pPRI->eventGetItemWrapper();
			if (pWrapper)
			{
				BuildResultDurabilityAndWeaponUse(pPRI, pWrapper, Durability, WeaponUse, FALSE);
				BuildQuestResultSummary(pPRI, Summary);
				BuildResultDetail(pPRI, Detail);
				if (CLIENT_LINK_READY())
				{
					g_lpClientTcpLink->Send(60, "dbmmmm", pPRI->nPID, 9, Durability, 27, WeaponUse, 12, &Summary, 48, &Detail, 104);
				}
			}
			break;
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySubsystem - profile settings (vtable slot 96, +384; overrides UOnlineSubsystemGameSpy::ReadProfileSettings)
-----------------------------------------------------------------------------*/

// 0x111CD600  Reads the player's profile file into ProfileSettings (synchronously) and keeps it as CachedProfile.
// The log names are NAME_Error (789, the first two messages) and NAME_DevOnline (849), each behind the engine's per-name
// suppression test; E_FAIL = 0x80004005. Result 997 (ERROR_IO_PENDING) can never occur here (dead comparisons kept).
// EXE QUIRKS (reproduced):
//  - ProfileSettings == NULL with no cached profile logs the error and then falls into the common exit that writes
//    CachedProfile->AsyncState: a null dereference (write to address 0x84).
//  - the "read already in progress" path still resets AsyncState to 0 at the common exit.
//  - a corrupt file sets defaults but reports success; the version check only runs when the file decoded.
//  - the file is read with the digital signature required (FProfileSettingsReader(TRUE, ...)).
UBOOL UHuxleySubsystem::ReadProfileSettings(BYTE LocalUserNum, UOnlineProfileSettings* ProfileSettings)
{
	DWORD Result = 0x80004005;                         // E_FAIL
	if (CachedProfile)
	{
		if (CachedProfile->AsyncState == OPAS_Read)
		{
			GLog->Logf((EName)789, TEXT("Profile read for player (%d) is already in progress"), LocalUserNum);
		}
		else
		{
			GLog->Logf((EName)849, TEXT("Using cached profile data instead of reading"));
			if (CachedProfile != ProfileSettings)
			{
				ProfileSettings->ProfileSettings = CachedProfile->ProfileSettings;       // 0x111CB230: element-wise copy
			}
			Result = 0;
		}
		goto ResetAsyncState;
	}
	if (!ProfileSettings)
	{
		GLog->Logf((EName)789, TEXT("Can't specify a null profile settings object"));
		goto ResetAsyncState;                          // CachedProfile is NULL here: crashes (see quirks)
	}
	CachedProfile = ProfileSettings;
	if (!ProfileFileExists())
	{
		GLog->Logf((EName)849, TEXT("Profile for %s doesn't exist, using defaults"), *LoggedInPlayerName);
		CachedProfile->SetToDefaults();                // vtable +340 (slot 85)
		Result = 0;
		goto ResetAsyncState;
	}
	CachedProfile->AsyncState = OPAS_Read;
	CachedProfile->ProfileSettings.Empty();            // 0x10D28A30(0)
	{
		TArray<BYTE> FileData;
		FString Path = GetProfileFilename();
		if (appLoadFileToArray(FileData, *Path, GFileManager))
		{
			FProfileSettingsReader Reader(TRUE, FileData.GetTypedData(), FileData.Num());   // 0x111C3BB0 / 0x111CB5B0
			if (Reader.SerializeFromBuffer(CachedProfile->ProfileSettings))
			{
				INT nVersion = CachedProfile->GetVersionNumber();            // vtable +352 (slot 88)
				INT nFileVersion = CachedProfile->VersionNumber;
				if (nFileVersion != nVersion)
				{
					GLog->Logf((EName)849, TEXT("Detected profile version mismatch (%d != %d), setting to defaults"), nFileVersion, nVersion);
					CachedProfile->SetToDefaults();
				}
				CachedProfile->AsyncState = 0;
			}
			else
			{
				GLog->Logf((EName)849, TEXT("Profile data for %s was corrupt, using defaults"), *LoggedInPlayerName);
				CachedProfile->SetToDefaults();
			}
			Result = 0;
		}
	}
	if (Result != 0)
	{
		if (Result == 997)
			goto Finished;
		GLog->Logf((EName)849, TEXT("Unable to read the profile for %s, using defaults"), *LoggedInPlayerName);
		CachedProfile->SetToDefaults();
		CachedProfile->AsyncState = 0;
	}
	if (Result != 997)
	{
ResetAsyncState:
		CachedProfile->AsyncState = 0;
	}
Finished:
	UHuxleyProfileSettings* pHuxleyProfile = Cast<UHuxleyProfileSettings>(ProfileSettings);      // 0x111C5D10
	if (pHuxleyProfile)
	{
		pHuxleyProfile->RefreshFromProfileSettings();                                          // 0x111F8290
	}
	return Result == 0 || Result == 997;
}

/*-----------------------------------------------------------------------------
	UHuxleySubsystem - in-game shop script
-----------------------------------------------------------------------------*/

// 0x111CE110  native LoadShopScript(out GCoinShopCategories, out GCoinShop_SubCategories, out GCoinShop_Packages,
//                                   out PointShopCategories, out PointShop_SubCategories, out PointShop_Packages) -> bool
// 1. If m_bNeedShopScriptDownload: (re)create the shop manager (0x111C5B10) with m_strShopServerIP / m_strShopRemortPath and the
//    version triple; fetch the script (0x119533B0); on failure log "File Download fail: ", delete the manager (vtable slot 98)
//    and return FALSE; on success clear the flag.
// 2. Walk the parsed script (manager+2244): every root category (bRoot) is logged ("CategorySeq: %d (%s)"); the category ids it
//    lists are looked up and appended to the Categories array, the ids each of those lists to the SubCategories array, and the
//    package ids of each sub category become FIGS_Package entries. A root whose ProductDisplaySeq is 228 fills the three GCoin
//    arrays, every other root the three Point arrays.
// Package fill: ProductDisplaySeq = the sub category's seq; Description has '#' replaced by newline; PriceSeqList = the package's
// price-seq vector copied verbatim; ProductSeqList = for each product seq, atoi of the Value text of every matching product,
// duplicates dropped.
// EXE QUIRKS (reproduced): the manager pointer is dereferenced (+2244) without a null test when the flag is clear; a failed
// category / package lookup is ignored and the default-constructed CShopCategory (uninitialised name/seq) is used; the
// Categories' own CategoryList/PackageList members are never filled (the exe zeroes them and copies them as is).
UBOOL UHuxleySubsystem::LoadShopScript(TArray<FIGS_Category>& __GCoinShopCategories, TArray<FIGS_Category>& __GCoinShop_SubCategories,
	TArray<FIGS_Package>& __GCoinShop_Packages, TArray<FIGS_Category>& __PointShopCategories,
	TArray<FIGS_Category>& __PointShop_SubCategories, TArray<FIGS_Package>& __PointShop_Packages)
{
	if (m_bNeedShopScriptDownload)
	{
		FIGSShopManager* pManager = IGS_CreateShopManager(TCHAR_TO_ANSI(*m_strShopServerIP), TCHAR_TO_ANSI(*m_strShopRemortPath),
			(SWORD)m_stShopVersionInfo.nZone, (SWORD)m_stShopVersionInfo.nYear, (SWORD)m_stShopVersionInfo.nYearID);
		if (!pManager)
			return FALSE;
		FShopDownloadResult Download;
		IGSShopManager_GetScript(GIGSShopManager, &Download, (BYTE)m_bNeedShopScriptDownload);
		if (!ShopDownloadResult_IsOk(&Download))
		{
			debugf(TEXT("File Download fail: "));
			IGS_DeleteShopManager();                   // vtable +392 (slot 98)
			return FALSE;
		}
		m_bNeedShopScriptDownload = FALSE;
	}

	CShopScript* pScript = (CShopScript*)GIGSShopManager->pShopScript;
	if (!pScript)
		return FALSE;

	CShopCategory Root;
	pScript->Categories->BeginCategories();
	while (pScript->Categories->NextCategory(&Root))
	{
		if (!Root.bRoot)
			continue;
		debugf(TEXT("CategorySeq: %d (%s)"), Root.ProductDisplaySeq, ANSI_TO_TCHAR(Root.Name));

		Root.BeginCategoryList();
		INT nChildSeq = 0;
		while (Root.NextCategory(&nChildSeq))
		{
			UBOOL bGCoin = (Root.ProductDisplaySeq == 228);

			CShopCategory Child;
			pScript->Categories->FindCategory(nChildSeq, &Child);            // result ignored
			{
				FIGS_Category Category;
				appMemzero(&Category, sizeof(Category));
				Category.ProductDisplaySeq = Child.ProductDisplaySeq;
				Category.CategroyName = ANSI_TO_TCHAR(Child.Name);
				Category.EventFlag = Child.EventFlag;
				Category.OpenFlag = Child.OpenFlag;
				Category.ParentProductDisplaySeq = Child.ParentProductDisplaySeq;
				Category.DisplayOrder = Child.DisplayOrder;
				Category.Root = Child.bRoot;
				(bGCoin ? __GCoinShopCategories : __PointShopCategories).AddItem(Category);
			}

			Child.BeginCategoryList();
			INT nSubSeq = 0;
			while (Child.NextCategory(&nSubSeq))
			{
				CShopCategory Sub;
				pScript->Categories->FindCategory(nSubSeq, &Sub);            // result ignored
				{
					FIGS_Category SubCategory;
					appMemzero(&SubCategory, sizeof(SubCategory));
					SubCategory.ProductDisplaySeq = Sub.ProductDisplaySeq;
					SubCategory.CategroyName = ANSI_TO_TCHAR(Sub.Name);
					SubCategory.EventFlag = Sub.EventFlag;
					SubCategory.OpenFlag = Sub.OpenFlag;
					SubCategory.ParentProductDisplaySeq = Sub.ParentProductDisplaySeq;
					SubCategory.DisplayOrder = Sub.DisplayOrder;
					SubCategory.Root = Sub.bRoot;
					(bGCoin ? __GCoinShop_SubCategories : __PointShop_SubCategories).AddItem(SubCategory);
				}

				Sub.BeginPackageList();
				INT nPackageSeq = 0;
				while (Sub.NextPackage(&nPackageSeq))
				{
					CShopPackage Source;
					pScript->Packages->FindPackage(nPackageSeq, &Source);    // result ignored

					FIGS_Package Package;
					appMemzero(&Package, sizeof(Package));
					Package.ProductDisplaySeq = Sub.ProductDisplaySeq;
					Package.ViewOrder = Source.ViewOrder;
					Package.PackageProductSeq = Source.PackageProductSeq;
					Package.PackageProductName = ANSI_TO_TCHAR(Source.PackageProductName);
					Package.PackageProductType = Source.PackageProductType;
					Package.Price = Source.Price;
					{
						FString Description = ANSI_TO_TCHAR(Source.Description);
						Package.Description = Description.Replace(TEXT("#"), TEXT("\n"));   // 0x10970540
					}
					Package.Caution = ANSI_TO_TCHAR(Source.Caution);
					Package.SalesFlag = Source.SalesFlag;
					Package.GiftFlag = Source.GiftFlag;
					Package.CapsuleFlag = Source.CapsuleFlag;
					Package.CapsuleCount = Source.CapsuleCount;
					Package.ProductCashName = ANSI_TO_TCHAR(Source.ProductCashName);
					Package.PricUnitName = ANSI_TO_TCHAR(Source.PricUnitName);
					Package.DeleteFlag = Source.DeleteFlag;
					Package.EventFlag = Source.EventFlag;
					Package.ProductAmount = Source.ProductAmount;
					Package.InGamePackageID = ANSI_TO_TCHAR(Source.InGamePackageID);
					Package.ProductCashSeq = Source.ProductCashSeq;
					Package.PriceCount = Source.PriceCount;
					Package.DeductMileageFlag = Source.DeductMileageFlag & 1;
					Package.LeftCount = Source.LeftCount;

					Source.BeginPriceSeqList();
					INT nPriceSeq = -1;
					while (Source.NextPriceSeq(&nPriceSeq))
					{
						Package.PriceSeqList.AddItem(nPriceSeq);
					}

					Source.BeginProductSeqList();
					INT nProductSeq = 0;
					while (Source.NextProductSeq(&nProductSeq))
					{
						CShopProduct Product;
						pScript->Products->BeginProducts(nProductSeq);
						while (pScript->Products->NextProduct(&Product))
						{
							Package.ProductSeqList.AddUniqueItem(atoi(Product.Value));
						}
					}

					(bGCoin ? __GCoinShop_Packages : __PointShop_Packages).AddItem(Package);
				}
			}
		}
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	Generated / not written as source (see NOTES for the table)
-----------------------------------------------------------------------------*/
// 0x111CBB10, 0x111CDD90/A0/B0, 0x111CE030/40/50/60, 0x111CE100, 0x111CF210, 0x111CF220  trivial-return-this (empty ctors/dtors
//   of structs with no members to run).
// 0x111CBB20 / 0x111CBBC0  generated event wrappers AHuxleyMultiPlayerReplicationInfo::eventGetWeaponKillList / eventGetWeaponIndexList.
// 0x111CBC60  TArray<F_Message_>::Remove(Index, Count) (24-byte element, destructs strMsg at +8).
// 0x111CDA00  FIGS_Category copy constructor (60 bytes); 0x111CDAC0  FIGS_Package copy constructor (160 bytes).
// 0x111CDD00  TArray<F_Message_>::~TArray; 0x111CDDC0  TArray<F_QuestGamePlayerBackupData_>::Remove (20-byte element, 0x11194CB0 dtor);
//   0x111CE070  TArray<F_QuestGamePlayerBackupData_>::~TArray.
// 0x111CF230  UHuxleySubsystem::UHuxleySubsystem() (implicit ctor: UOnlineSubsystem ctor, both vtables, F_ObjectiveInfo_[4] at +0x478,
//   zeroes +0x6D4..+0x6F8 of CurrentSimulRoomInfo).
// 0x111CF2D0  FTickableObject-side deleting-destructor thunk; 0x111CF2E0  UHuxleySubsystem::~UHuxleySubsystem (member destructors);
//   0x111CF600  scalar deleting destructor (vtable slot 2, +8).
// 0x111CF630  UHuxleySubsystem::InternalConstructor; 0x111CF640  IMPLEMENT_CLASS(UHuxleySubsystem) class registration
//   (UClass 388 bytes, size 3196, align 4, name "HuxleySubsystem", config "Game", flags 0x0408408400004000).
