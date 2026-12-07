// ClientTcpLink_01.cpp - clienttcplink.cpp reconstruction, slice 01 (idx 1-249, 0x111089E0 - 0x1110B880).
// 249 functions, only 11 of them real code: six server->client packet handlers (ops 89, 98, 157, 167, 170, 171), four
// CClientTcpLink virtual hooks (slots 27-30) and CClientTcpLink::IsConnected. The other 238 are generated or trivial
// (UHuxleySubsystem event wrappers, GLog->Logf thunks, struct ctors/copies, TArray accessors, empty stubs, 164
// unreferenced "return this" stubs); they are listed in ClientTcpLink_01.NOTES.md.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"

// ---- helpers outside this slice ----
// 0x111C0920 (huxleygametcplink.cpp, ours): shared MMOPermission-body handler. Quest op55 and simulation op157 both end
// up here; nReplyOpcode is the client op it answers with via Send(nReplyOpcode, "db", pid, 1) (108 for op157).
INT HuxleyProcPermissionRegister(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd, INT nReplyOpcode);

// Offset of UHuxleySubsystem::m_emMMOState in the exe (SetMMOState 0x111C16A0 stores at +0x435).
// The generated header says +0x48D (and puts QuestMessage over +0x435) - see NOTES, header problems.
#define HUXLEY_SUBSYSTEM_MMOSTATE_OFFSET 0x435

/*-----------------------------------------------------------------------------
	Packet handlers (g_pPacketTypeFunctions[op])
-----------------------------------------------------------------------------*/

// 0x111089E0  op 98  "b"   server -> client: squad-state bitmask (SQUAD_STATE_SQUAD / SQUAD_STATE_OWNER)
void OnSquadState(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE bySquadState;
	HuxleyUnpack(byData, "b", &bySquadState);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:3254
	pSubsystem->SetSquadState(bySquadState);	// 0x111C1710: m_nSquadState (+0x538) = byte
}

// 0x11108A70  op 89  (empty) - the slot is a no-op in the client; nothing reads it (client->server op 89 is a request)
void OnPacket89_Unused(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
}

// 0x11108A80  op 157  server -> client SimulationPermissionRegister, body shared with quest op55; replies on client op 108
void OnSimulationPermissionRegister(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	HuxleyProcPermissionRegister(pClientTcpLink, byData, byEnd, 108);
}

// 0x11108B80  op 171  (empty) - client->server op 171 is ClanMark; the server->client slot is a no-op
void OnPacket171_Unused(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
}

// 0x11108B90  op 167  "bbb" + b + n * "dddddbs"   auction timeout list (same layout as op161/162 minus the trailing
// "db" of tune-up/reversion). The values are parsed and thrown away: the client never calls a script event for this
// packet (the only thing kept from the loop is the pSubsystem check on every entry).
void OnAuctionTimeoutList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byPageDirection;	// first b; the list follows only when it is 1
	BYTE byCurrentPage;		// second b (exe stores it at the +3 slot)
	BYTE byTotalPage;		// third b  (exe stores it at the +2 slot)
	BYTE* byCursor = HuxleyUnpack(byData, "bbb", &byPageDirection, &byCurrentPage, &byTotalPage);
	if( byPageDirection == 1 )
	{
		BYTE byCount;
		byCursor = HuxleyUnpack(byCursor, "b", &byCount);
		for( INT nEntry = 0; nEntry < byCount; nEntry++ )
		{
			INT   nIndex, nSellerPID, nItemID, nCount, nPrice;
			BYTE  byRemainTime;
			ANSICHAR* szSeller;	// 's' = pointer into the packet (NUL terminated), not a copy
			byCursor = HuxleyUnpack(byCursor, "dddddbs", &nIndex, &nSellerPID, &nItemID, &nCount, &nPrice, &byRemainTime, &szSeller);

			UObject* pSubsystem = UGameEngine::GetOnlineSubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:5261 (retail text "pSubsystem")
		}
	}
}

// 0x11108CA0  op 170  "b"   auction "has items waiting" flag; parsed, then only the pSubsystem check - no event
void OnAuctionCheckTimeout(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byHasItems;
	HuxleyUnpack(byData, "b", &byHasItems);
	UObject* pSubsystem = UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5333 (retail text "pSubsystem")
}

/*-----------------------------------------------------------------------------
	CClientTcpLink virtual hooks, slots 27-30 (slot 27 and 29 are empty)
-----------------------------------------------------------------------------*/

// 0x11108AA0  vtable slot 27 (+108), empty, no arguments
void CClientTcpLink::Slot27()
{
}

#if RECOMP_PENDING_DECLS
// 0x11108AB0  vtable slot 28 (+112)  was Slot28(): tells the host a joining member finished UE3 login.
// Quest state -> client op 52 "db", BRT/simulation state -> client op 109 "db" (server: QuestJoinedPlayerStateHandler /
// SimulationJoinedPlayerStateHandler). Does nothing for PID 0 or any other MMO state.
void CClientTcpLink::SendJoinedPlayerState(INT nPID)
{
	if( nPID )
	{
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:4374
		BYTE emMMOState = *((BYTE*)pSubsystem + HUXLEY_SUBSYSTEM_MMOSTATE_OFFSET);
		if( emMMOState == MMO_STATE_QUEST )
		{
			SendMemberState(52, nPID);
		}
		else if( emMMOState == MMO_STATE_BRT )
		{
			SendMemberState(109, nPID);
		}
	}
}

// 0x11109480  vtable slot 29 (+116), empty; takes one INT argument (retn 4) that nothing uses
void CClientTcpLink::Slot29(INT nUnused)
{
}

// 0x11108B60  vtable slot 30 (+120)  was Slot30(): client op 199 "d" with the quest-room PID (server: QuestRoomNoticeHandler)
void CClientTcpLink::SendQuestRoomNotice(INT nRoomPID)
{
	Send(199, "d", nRoomPID);
}
#endif

// 0x11109490  vtable slot 31 (+124)  IDB name IsConnected
UBOOL CClientTcpLink::IsConnected()
{
	return m_nState == 3 && *(INT*)GAP_78 != 0;	// GAP_78 = the "verified" flag OnGameVersion sets to 1
}
