// HuxleySubsystem_01.types.h - C++-only types used by huxleysubsystem.cpp slice 01 (no .uc source).
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

// Packed per-player backup record that PlayerBackupDataWrapper::SetData (0x111C3840) fills; the Radar/Parts/Flag
// variants (0x111C44E0 / 0x111C4540 / 0x111C4580) call it and append words. Byte layout read from the code; the
// field names are guesses from the source members (GRI = AGameReplicationInfo, PRI = AHuxleyMultiPlayerReplicationInfo).
// sizeof 19 / 31 / 23 / 31 (the 31 is the TArray element size used by 0x111C9500 and TArray::Remove 0x111C39F0).
#pragma pack(push, 1)
#ifndef RECOMP_TYPE_FPlayerBackupData
#define RECOMP_TYPE_FPlayerBackupData
struct FPlayerBackupData
{
	INT  nPID;          // +0   PRI->nPID (+0x2BC)
	BYTE Team;          // +4   the caller's byte (0x111C9500 passes *(BYTE*)(owner+870))
	WORD LevelBP;       // +5   GRI->GetEncodeInt(1, PRI->LevelBP)
	WORD Score;         // +7   (WORD)(INT)PRI->Score
	WORD RankingBP;     // +9   PRI->RankingBP (+0x36C)
	WORD Kills;         // +11  PRI->Kills (+0x234)
	WORD KillBP;        // +13  PRI->KillBP (+0x370)
	WORD Deaths;        // +15  (WORD)(INT)PRI->Deaths
	WORD DeathBP;       // +17  PRI->DeathBP (+0x374)
};                      // 19
struct FPlayerBackupDataRadar : FPlayerBackupData
{
	WORD RadarActivationCount;  // +19  PRI +0x508
	WORD RadarReleaseCount;     // +21  PRI +0x50C
	WORD RadarDefenceCount;     // +23  PRI +0x510
	WORD Extra650;              // +25  PRI +0x650 (not in the generated header)
	WORD Extra654;              // +27  PRI +0x654
	WORD Extra658;              // +29  PRI +0x658
};                              // 31
struct FPlayerBackupDataParts : FPlayerBackupData
{
	WORD PartsPickupCount;      // +19  PRI +0x520
	WORD Extra650;              // +21  PRI +0x650
};                              // 23
struct FPlayerBackupDataFlag : FPlayerBackupData
{
	WORD CaptureFlagCount;      // +19  PRI +0x514
	WORD ReturnFlagCount;       // +21  PRI +0x518
	WORD GoalFlagCount;         // +23  PRI +0x51C
	WORD Extra650;              // +25
	WORD Extra654;              // +27
	WORD Extra658;              // +29
};                              // 31
#endif
#pragma pack(pop)

// The in-game-shop manager singleton (global GIGSShopManager 0x123F1068): FIGSShopManager in HuxleySubsystem_02.types.h.
#include "HuxleySubsystem_02.types.h"
