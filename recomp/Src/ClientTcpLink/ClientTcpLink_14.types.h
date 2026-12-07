// ClientTcpLink_14.types.h - C++-only types for clienttcplink.cpp slice 14 (idx 809-850).
// Merge into HuxleyNativeOnly.h later. Offsets are the 32-bit retail ones (64BIT: marks the pointer-size dependent ones).
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

// The exe's F_QuestInfo_ (UHuxleySubsystem::m_stQuest, subsystem +0x474). The generated header declares it as
// { INT nRallyPoint; TArray<F_ObjectiveInfo_> arstObjective[4]; } = 52 bytes, but UnrealScript's
// `var array<_ObjectiveInfo_> arstObjective[4]` is a STATIC array of four F_ObjectiveInfo_ (HuxleyMultiPlayerControllerBase.uc:915-921 and
// HuxleyQuestGame.uc:284 index it as arstObjective[i].nPID). OnQuestCreate (0x111305D0) writes the PID of member k at
// subsystem+0x478+28*k, so the real struct is 4 + 4*28 = 116 bytes and everything declared after m_stQuest in the generated
// header sits 0x40 too low (ClientTcpLink_13 sees the same shift: m_arExpirationItem is +0x6C0 in the exe, +0x680 in the header).
#ifndef RECOMP_TYPE_FHuxleyQuestInfoExe
#define RECOMP_TYPE_FHuxleyQuestInfoExe
struct FHuxleyQuestInfoExe
{
	INT              nRallyPoint;           // +0x00
	F_QuestInfo_::F_ObjectiveInfo_ arstObjective[4];      // +0x04, 28 bytes each: nPID, arnCount (TArray<INT>), arbComplete (TArray<BITFIELD>)
};
#endif

// CMMOPermission: C++-only class of MMOPermission.cpp (the name is ours; the exe has no symbol, the file name comes from the
// check() strings in 0x11195340 / 0x11194450). 40 bytes. OnQuestCreate builds one per quest travel: it holds the player
// descriptor (F_PlayerInfo_), the travel inventory (FPlayerItem2) and the 16-byte connection key, and writes them into the
// travel URL as options ("PID=%i", "Name=%s", "Character=%i", "Team=%i", "Level=%i", "CombatStyle=%i", "SquadUID=%i",
// "SquadLeader=%i", "Spectator=1" when nUserStatus == 90, "Admin=1" when >= 100) plus a binary serialisation of the
// descriptor (0x11194450). The member functions live in MMOPermission.cpp, outside this file.
// ReadBackupInfo reads one kind byte and, for kind 1 or 2, a small packet object that it keeps in m_pBackup
// (the server calls kind 1 "CQuestGamePlayerBackupInfo"); the object has virtual slot +8 = add its URL options and +12 = serialise.
#ifndef RECOMP_TYPE_CMMOPermission
#define RECOMP_TYPE_CMMOPermission
class CMMOBackupInfo;   // 8-byte (kind 1, 0x111962F0) or 12-byte (kind 2, 0x11193A50) object; layout not needed here
class CMMOPermission
{
public:
	DWORD            m_dwTickCount;         // +0x00  GetTickCount() at construction
	INT              m_Key[4];              // +0x04  the 16 connection-data bytes from the packet
	F_PlayerInfo_*   m_pPlayer;             // +0x14  new F_PlayerInfo_ (200 bytes, 0x1112ADF0), assigned from the caller's copy   64BIT
	FPlayerItem2*    m_pItem;               // +0x18  new FPlayerItem2 (112 bytes, 0x11195190)                                     64BIT
	INT              m_nSquadUID;           // +0x1C  "SquadUID=%i"
	INT              m_nSquadLeader;        // +0x20  "SquadLeader=%i"
	CMMOBackupInfo*  m_pBackup;             // +0x24  NULL unless ReadBackupInfo found kind 1 or 2                                  64BIT

	CMMOPermission(const INT* Key16, const F_PlayerInfo_* pInfo, INT nSquadUID, INT nSquadLeader);   // 0x11196A50
	~CMMOPermission();                                                                              // 0x11196170
	BYTE* ReadBackupInfo(BYTE* Src);                                                                // 0x11196CD0 reads kind byte [+ object], returns the cursor
	void  AddPlayerOptions(FURL* pURL);                                                             // 0x11195340 (guess: a2 is the URL)
	void  AddPlayerData(FURL* pURL);                                                                // 0x11194450 (a2 only reaches the backup object)
};
#endif
