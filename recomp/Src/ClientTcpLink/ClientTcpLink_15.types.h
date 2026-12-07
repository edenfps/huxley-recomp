// ClientTcpLink_15.types.h - C++-only types for clienttcplink.cpp slice 15 (idx 851-868, 0x11131170 - 0x11133BC0).
// Merge into HuxleyNativeOnly.h later. Offsets are the 32-bit retail ones.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"

#ifndef RECOMP_TYPE_ClientTcpLink15
#define RECOMP_TYPE_ClientTcpLink15

// MMOPermission.cpp: the record a listen-server host (and the host's own client, op155) keeps per joined player. One is built
// on the stack by OnP2PCreateSimul (op155) and by the quest/permission handlers (op42, op55, op157 - other slices). Its
// constructor is 0x11196A50, destructor 0x11196170. The members below are everything slice 15 touches; the real class has
// more behaviour (timeouts, 0x11196500 etc.) that belongs to the slice that owns 0x11196xxx.
//   +0x00  DWORD  GetTickCount() at construction
//   +0x04  INT[4] copy of the 16-byte join key
//   +0x14  F_PlayerInfo_*   heap copy (200 bytes, operator new 0x1112ADF0 + copy 0x1112F870) of the player descriptor
//   +0x18  FPlayerItem2*    heap object of 112 bytes (7 inventories x 16 bytes), ctor 0x11195190 - the player's item store
//   +0x1C  INT   SquadUID   (URL option "SquadUID=%i"); op155 passes the wire dword that the server calls RoomId
//   +0x20  INT   SquadLeader (URL option "SquadLeader=%i"); op155 passes the wire byte that the server calls Squad
//   +0x24  CGamePlayerBackupInfo*  type byte 1 = CQuestGamePlayerBackupInfo (8 bytes, ctor 0x111962F0),
//                                  type byte 2 = CBattleGamePlayerBackupInfo (12 bytes, ctor 0x11193A50), 0 = none/other -> NULL
//                                  vtable slot 2 (+8) appends its URL options, slot 3 (+12) appends its URL data
// 64BIT: every pointer and the whole layout change.
#ifndef RECOMP_TYPE_CMMOPermission
#define RECOMP_TYPE_CMMOPermission
class CGamePlayerBackupInfo;
class CMMOPermission
{
public:
	DWORD                  m_dwTick;           // +0x00
	INT                    m_Key[4];           // +0x04
	F_PlayerInfo_*         m_pPlayer;          // +0x14
	FPlayerItem2*          m_pItems;           // +0x18
	INT                    m_nSquadUID;        // +0x1C
	INT                    m_nSquadLeader;     // +0x20
	CGamePlayerBackupInfo* m_pBackup;          // +0x24

	CMMOPermission(const INT* pKey16, const F_PlayerInfo_* pPlayerInfo, INT nSquadUID, INT nSquadLeader);   // 0x11196A50
	~CMMOPermission();                                                                                      // 0x11196170
	// 0x11196CD0: reads the backup type byte at pSrc and builds m_pBackup from the following bytes; returns the pointer
	// just past what it consumed (type 0: just past the type byte).
	BYTE* ReadBackupInfo(BYTE* pSrc);
	// 0x11195340: "PID=%i", "Name=%s", "Character=%i", "Team=%i" (= Character - 1), "Level=%i", "CombatStyle=%i", "SquadUID=%i",
	// "SquadLeader=%i", then "Spectator=1" when nUserStatus == 90 or "Admin=1" when >= 100; finally m_pBackup's URL options.
	void  AppendURLOptions(FURL* pURL);
	// 0x11194450: appends the player descriptor, inventory banks 1/3/4/6 and the backup info as raw bytes to FURL::Data
	// (the 3240 FURL has an extra TArray<BYTE> Data at +0x44, helpers 0x10ABE1B0 byte / 0x10ABE1D0 dword / 0x10ABD9A0 buffer).
	void  AppendURLData(FURL* pURL);
};
#endif

// 0x1119CFD0 (huxleyengine.cpp): thiscall on GEngine. Calls slot 104 (+0x1A0), GWorld->GetWorldInfo(), 0x10B74E40, stores the
// 16-byte key in the global at 0x123EEA48, UHuxleySubsystem::SetMMOState(MMOState) and runs the console command
// "START <szURL>?RemoteMasterServer?seamless?MinPlayers=<nMinPlayers>". Sibling of ConnectToServer 0x1119D180.
// Declared as a free function until the huxleyengine.cpp slice names it.
extern void HuxleyEngine_ConnectToQuestServer(UEngine* Engine, BYTE MMOState, const ANSICHAR* szURL, const INT* pKey16, INT nMinPlayers);   // 0x1119CFD0

#endif
