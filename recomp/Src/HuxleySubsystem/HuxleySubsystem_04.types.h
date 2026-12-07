// HuxleySubsystem_04.types.h - types/globals shared by huxleysubsystem.cpp slice 04 (functions idx 261-311).
// To be merged with the other HuxleySubsystem_NN.types.h headers later (every item is guarded, so duplicates are harmless).
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyTcpLink.h"

#ifndef RECOMP_TYPE_HuxleySubsystem04
#define RECOMP_TYPE_HuxleySubsystem04

// 0x1239A7A0 (unnamed in the IDB, dword_1239A7A0): "the active game link" = g_lpClientTcpLink on a client, g_lpServerTcpLink on a
// listen server (HuxleyEngine tick sets it). Same declaration as HuxleySubsystem_03.types.h. 64BIT: pointer.
#ifndef RECOMP_G_LPACTIVETCPLINK
#define RECOMP_G_LPACTIVETCPLINK
extern FHuxleyTcpLink* g_lpActiveTcpLink;                   // 0x1239A7A0
#endif

// Web-login strings kept by the exe as three plain FString globals (data pointer, count, max). Names are ours.
extern FString g_strWebID;                                  // 0x1239A7B4  returned by UHuxleySubsystem::GetWebID
extern FString g_strWebKey;                                 // 0x1239A7C0  filled by SetNewAuthString (GetAuthString), GetWebKey
extern FString g_strGameString;                             // 0x1239A7CC  returned by GetGameString

// 0x123EEA30 (stru_123EEA30): FString holding the build/service configuration name. It is compared (case-insensitive) with
// "Release", "ReleaseRC" and "Service" to choose the registry key. Name and meaning are a GUESS (set from appInit 0x10904BA0).
extern FString g_strBuildConfig;                            // 0x123EEA30

// Webzen launcher auth import: fills Buffer (NUL terminated ANSI string), non-zero return = failure.
#include "HanSdk.h"	// GetAuthString: HanAuthForClient.dll import (retail IAT)

#pragma pack(push, 1)
// One 31-byte per-player record of op 152 (SendBattleGameData). Base part is filled by 0x111C3840 (the exe's
// "PlayerBackupDataWrapper::SetData" log text), the mode part (wExtra) by the per-mode builders in HuxleySubsystem_04.cpp.
struct FBattleBackupPlayer
{
	INT  nPID;          // +0
	BYTE byGameType;    // +4  AHuxleyGame::BZGameType
	WORD wBase[7];      // +5  .. +18  (+5 sub_10BD7F60(1, LevelBP-ish), +7 (int)Score, +9 RankingBP, +11 word at PRI+0x234, +13 KillBP, +15 (int)Deaths, +17 DeathBP)
	WORD wExtra[6];     // +19 .. +30  mode specific counts / BPs (uninitialised when the mode does not write them)
};
#pragma pack(pop)
C_ASSERT(sizeof(FBattleBackupPlayer) == 31);

// 0x111C3840 (cdecl, slice 02): fill the base part of the record from the PRI. Logs
// "[PlayerBackupDataWrapper::SetData] GWorld or WorldInfo is NULL!!!" and leaves the record untouched when there is no world.
// Defined in HuxleySubsystem_01.cpp with slice 01's FPlayerBackupData (same first 19 bytes as FBattleBackupPlayer).
#include "HuxleySubsystem_01.types.h"
void PlayerBackupDataWrapper_SetData(FPlayerBackupData* Data, BYTE Team, AHuxleyMultiPlayerReplicationInfo* PRI);

#endif
