// ClientTcpLink_07.cpp - clienttcplink.cpp reconstruction, slice 07 (idx 531-579, 0x1111AEF0 - 0x1111DAC0).
// 49 functions: 25 server->client packet handlers (clan, friend, transmit/mail, block list, tune-up, item state),
// 7 small build/nation helpers, and 17 generated functions (TArray::AddItem instantiations, FString thunks, struct
// methods) that are only listed in ClientTcpLink_07.NOTES.md.
// All handlers have the exe signature (CClientTcpLink*, BYTE* byData, BYTE* byEnd). The exe has no names for them; the
// ProcXxx names come from the "CClientTcpLink::ProcXxx" strings each handler logs.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"

// ---- layout facts the generated header gets wrong (see NOTES, header problems) ----
// UHuxleySubsystem::m_emMMOState is at +0x435 in the exe (header says +0x48D, same shift as slice 01/02).
#ifndef HUXLEY_SUBSYSTEM_MMOSTATE_OFFSET
#define HUXLEY_SUBSYSTEM_MMOSTATE_OFFSET 0x435
#endif
// The exe reads the selected player from subsystem+0x450 (header: m_SelectPlayer at +0x4A8; same 0x58 shift).
#define HUXLEY_SUBSYSTEM_SELECTPLAYER_OFFSET 0x450

// ---- globals used by this slice (names are ours) ----
extern FString GGameBuildType;		// 0x123EEA30  "Game Build Type : %s" (set in WinMain parsing; Release / ReleaseRC / Service ...)
extern FString GGameNationType;		// 0x123EEA3C  "Game Nation Type : %s" ("USA" ...)

// ---- helpers outside this slice (player item store = FPlayerItem2, the 7 FItemInventory banks) ----
UBOOL ItemStore_Get(FPlayerItem2* pStore, FGenericItem* pOut, BYTE byInven, BYTE byCell);	// 0x111167B0: copy the slot, fails on an empty slot
UBOOL ItemStore_Replace(const FGenericItem* pItem, FPlayerItem2* pStore);					// 0x11116400: overwrite the slot, only when the slot holds the same nItemID
UBOOL ItemStore_Insert(const FGenericItem* pItem, FPlayerItem2* pStore);					// 0x11116470: put into an empty slot, ++bCount
UBOOL ItemStore_Remove(FPlayerItem2* pStore, BYTE byInven, BYTE byCell);					// 0x111164F0: clear the slot, --bCount

/*-----------------------------------------------------------------------------
	Shared pieces (the exe has them inlined into every handler)
-----------------------------------------------------------------------------*/

// The player's item store: subsystem->m_SelectPlayer->m_Item->m_Data (+0x450, +0x114, +0x44). No null checks in the exe.
static FPlayerItem2* GetPlayerItemStore(UHuxleySubsystem* pSubsystem)
{
	UHuxleyPlayerWrapper* pPlayer = *(UHuxleyPlayerWrapper**)((BYTE*)pSubsystem + HUXLEY_SUBSYSTEM_SELECTPLAYER_OFFSET);
	return &pPlayer->m_Item->m_Data;
}

// The guard at the top of every Proc handler except ProcUpdateItemTuneUp: the client must be in the city
// (MMO_STATE_CITY == 2) and GWorld must have a WorldInfo. Failing either logs and drops the packet.
// szProc is the ANSI name; the exe passes it to a wide "%s" so retail prints garbage for it (harmless, kept).
static UBOOL HuxleyEnterCityHandler(UHuxleySubsystem* pSubsystem, const ANSICHAR* szProc)
{
	BYTE emMMOState = *((BYTE*)pSubsystem + HUXLEY_SUBSYSTEM_MMOSTATE_OFFSET);
	if( emMMOState != MMO_STATE_CITY )
	{
		GLog->Logf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"), (INT)emMMOState, (INT)MMO_STATE_CITY, szProc);
		return FALSE;
	}
	if( !GWorld || !GWorld->GetWorldInfo() )	// GWorld = dword_123DA1FC, GetWorldInfo = sub_10AD0BF0
	{
		GLog->Logf(TEXT("INVALID_WORLD_INFO, %s"), szProc);
		return FALSE;
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	Clan (server ops 177-193): the result byte is a ClanActionResult code, forwarded to script as `cpem`
-----------------------------------------------------------------------------*/

// 0x1111AEF0  op 177  "b"
void ProcClanJoin(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5352
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcClanJoin") )
	{
		BYTE byResult;
		HuxleyUnpack(byData, "b", &byResult);
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:5360
		pSubsystem->eventOnClanJoin(byResult);		// 0x1110B300
	}
}

// 0x1111B040  op 178  "b"
void ProcClanSecede(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5418
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcClanSecede") )
	{
		BYTE byResult;
		HuxleyUnpack(byData, "b", &byResult);
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:5425
		pSubsystem->eventOnClanSecede(byResult);	// 0x1110B2C0
	}
}

// 0x1111B190  op 186  "b"
void ProcClanEntrust(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5431
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcClanEntrust") )
	{
		BYTE byResult;
		HuxleyUnpack(byData, "b", &byResult);
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:5438
		pSubsystem->eventOnClanEntrust(byResult);	// 0x1110B200
	}
}

// 0x1111B2E0  op 183  "b"
void ProcClanDuplicate(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5596
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcClanDuplicate") )
	{
		BYTE byResult;
		HuxleyUnpack(byData, "b", &byResult);
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:5603
		pSubsystem->eventOnClanDuplicateCheck(byResult);	// 0x1110B340
	}
}

// 0x1111B430  op 184  "b"
void ProcClanFire(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5609
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcClanFire") )
	{
		BYTE byResult;
		HuxleyUnpack(byData, "b", &byResult);
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:5616
		pSubsystem->eventOnClanFire(byResult);		// 0x1110B240
	}
}

// 0x1111B580  op 187  "b"
void ProcClanMark(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5622
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcClanMark") )
	{
		BYTE byResult;
		HuxleyUnpack(byData, "b", &byResult);
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:5629
		pSubsystem->eventOnClanMark(byResult);		// 0x1110B1C0
	}
}

// 0x1111B6D0  op 188  "b"
void ProcClanAppointment(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5634
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcClanAppointment") )
	{
		BYTE byResult;
		HuxleyUnpack(byData, "b", &byResult);
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:5641
		pSubsystem->eventOnClanAppointment(byResult);	// 0x1110B180
	}
}

// 0x1111B820  op 189  "b", then "bbb" only when the result is 37 (APPOINT_INFO); any other result raises no event
void ProcClanAppointmentInfo(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5646
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcClanAppointmentInfo") )
	{
		BYTE byResult;
		BYTE* byCursor = HuxleyUnpack(byData, "b", &byResult);
		if( byResult == 37 )
		{
			BYTE bySubMaster, bySquadMaster, bySubSquadMaster;
			HuxleyUnpack(byCursor, "bbb", &bySubMaster, &bySquadMaster, &bySubSquadMaster);
			pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:5662
			pSubsystem->eventOnClanAppointmentInfo(byResult, bySubMaster, bySquadMaster, bySubSquadMaster);	// 0x1110B120
		}
	}
}

// 0x1111B9B0  op 190  "b"
void ProcClanPermission(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5673
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcClanPermission") )
	{
		BYTE byResult;
		HuxleyUnpack(byData, "b", &byResult);
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:5680
		pSubsystem->eventOnClanPermission(byResult);	// 0x1110B0E0
	}
}

// 0x1111BB00  op 191  "b", then 10 x "b" only when the result is 39 (PERMISSION_INFO)
void ProcClanPermissionInfo(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5685
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcClanPermissionInfo") )
	{
		BYTE byResult;
		BYTE* byCursor = HuxleyUnpack(byData, "b", &byResult);
		if( byResult == 39 )
		{
			BYTE byPermission[10];
			for( INT nPermission = 0; nPermission < 10; nPermission++ )
			{
				byCursor = HuxleyUnpack(byCursor, "b", &byPermission[nPermission]);
			}
			pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:5701
			pSubsystem->eventOnClanPermissionInfo(byResult, byPermission[0], byPermission[1], byPermission[2], byPermission[3], byPermission[4],
				byPermission[5], byPermission[6], byPermission[7], byPermission[8], byPermission[9]);	// 0x1110B040
		}
	}
}

// 0x1111BCB0  op 193  "b"
void ProcClanContribution(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5731
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcClanContribution") )
	{
		BYTE byResult;
		HuxleyUnpack(byData, "b", &byResult);
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:5738
		pSubsystem->eventOnClanContribution(byResult);	// 0x1110B000
	}
}

/*-----------------------------------------------------------------------------
	Friends (server ops 158, 159)
-----------------------------------------------------------------------------*/

// 0x1111BE00  op 158  "b"
void ProcFriendAdd(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5815
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcFriendAdd") )
	{
		BYTE byResult;
		HuxleyUnpack(byData, "b", &byResult);
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:5822
		pSubsystem->eventOnFriendAdd(byResult);		// 0x1110AFC0
	}
}

// 0x1111BF50  op 159  "b"
void ProcFriendDel(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5828
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcFriendDel") )
	{
		BYTE byResult;
		HuxleyUnpack(byData, "b", &byResult);
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:5835
		pSubsystem->eventOnFriendDel(byResult);		// 0x1110AF80
	}
}

/*-----------------------------------------------------------------------------
	Transmit (in-game mail) results (server ops 201-205)
-----------------------------------------------------------------------------*/

// 0x1111C0A0  op 201  "b"; when the result is 0: "bbb" = up to three MAIN-inventory cells of the attached items (0xFF = none)
// The sender's client removes the attachments from the MAIN inventory (inven 0), then OnTransmitSend(result) is raised
// whatever the result was.
void ProcTransmitSend(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5986
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcTransmitSend") )
	{
		BYTE byCell[3] = { 0xFF, 0xFF, 0xFF };
		BYTE byResult;
		BYTE* byCursor = HuxleyUnpack(byData, "b", &byResult);
		if( byResult == 0 )
		{
			HuxleyUnpack(byCursor, "bbb", &byCell[0], &byCell[1], &byCell[2]);
			for( INT nAttachment = 0; nAttachment < 3; nAttachment++ )
			{
				if( byCell[nAttachment] != 0xFF )
				{
					ItemStore_Remove(GetPlayerItemStore(pSubsystem), 0, byCell[nAttachment]);	// 0x111164F0, inven 0 = MAIN
				}
			}
		}
		// the exe expands the event inline (FindFunctionChecked(HUXLEYGAME_OnTransmitSend) + ProcessEvent)
		pSubsystem->eventOnTransmitSend(byResult);
	}
}

// 0x1111C230  op 202  "b"; when the result is 0: "db" = message sequence, modify type (ENUM_TRANSMIT_MODIFY)
void ProcTransmitModify(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6015
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcTransmitModify") )
	{
		INT  nMsgSeq = 0;
		BYTE emType = 0;
		BYTE byResult;
		BYTE* byCursor = HuxleyUnpack(byData, "b", &byResult);
		if( byResult == 0 )
		{
			HuxleyUnpack(byCursor, "db", &nMsgSeq, &emType);
		}
		pSubsystem->eventOnTransmitModify(byResult, nMsgSeq, emType);	// 0x1110ACC0
	}
}

// 0x1111C360  op 203  "b"; when the result is 0: "ddm" = message sequence, item sequence, 32-byte GenericItem
// The taken attachment is inserted into the player's item store at the slot (inven @+8, cell @+9) the item names itself.
void ProcTransmitGetItem(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6035
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcTransmitGetItem") )
	{
		INT nMsgSeq = 0;
		INT nItemSeq = 0;
		BYTE byResult;
		BYTE* byCursor = HuxleyUnpack(byData, "b", &byResult);
		if( byResult == 0 )
		{
			FGenericItem* pItem = NULL;	// 'm' hands back a pointer into the packet, not a copy
			HuxleyUnpack(byCursor, "ddm", &nMsgSeq, &nItemSeq, &pItem, 32);
			ItemStore_Insert(pItem, GetPlayerItemStore(pSubsystem));	// 0x11116470
			GLog->Logf(TEXT("ProcTransmitGetItem (MsgSeq:%d, ItemSeq:%d, Inven:%d, Cell:%d, Index:%d, Count:%d)"),
				nMsgSeq, nItemSeq, pItem->bInventoryIndex, pItem->bInventoryCell, pItem->nItemID, pItem->nCount);
		}
		pSubsystem->eventOnTransmitGetItem(byResult, nMsgSeq, nItemSeq);	// 0x1110AD20
	}
}

// 0x1111C4F0  op 204  "b"; when the result is 0: "d" = message sequence
void ProcTransmitGetCR(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6062
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcTransmitGetCR") )
	{
		INT nMsgSeq = 0;
		BYTE byResult;
		BYTE* byCursor = HuxleyUnpack(byData, "b", &byResult);
		if( byResult == 0 )
		{
			HuxleyUnpack(byCursor, "d", &nMsgSeq);
		}
		pSubsystem->eventOnTransmitGetCR(byResult, nMsgSeq);	// 0x1110AC70
	}
}

// 0x1111C610  op 205  "b" = ENUM_TRANSMIT_TYPE of the newly arrived mail
void ProcTransmitArrive(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6081
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcTransmitArrive") )
	{
		BYTE emType;
		HuxleyUnpack(byData, "b", &emType);
		pSubsystem->eventOnTransmitArrive(emType);	// 0x1110AC30
	}
}

/*-----------------------------------------------------------------------------
	Block list (server ops 210, 211): the byte goes straight to script, no remapping
-----------------------------------------------------------------------------*/

// 0x1111C700  op 210  "b"
void ProcBlockPlayerAdd(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6195
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcBlockPlayerAdd") )
	{
		BYTE byResult;
		HuxleyUnpack(byData, "b", &byResult);
		pSubsystem->eventOnBlockPlayerAdd(byResult);	// 0x1110AA90
	}
}

// 0x1111C7F0  op 211  "b"
void ProcBlockPlayerDelete(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6208
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcBlockPlayerDelete") )
	{
		BYTE byResult;
		HuxleyUnpack(byData, "b", &byResult);
		pSubsystem->eventOnBlockPlayerDelete(byResult);	// 0x1110AA50
	}
}

/*-----------------------------------------------------------------------------
	Item state / tune-up (server ops 212-214, 228, 229)
-----------------------------------------------------------------------------*/

// 0x1111C8E0  op 214  "bbb" = inventory, cell, new state byte. Rewrites FGenericItem.byState (+0xA) of the stored item.
void ProcUpdateItemState(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6220
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcUpdateItemState") )
	{
		BYTE byInven, byCell, byState;
		HuxleyUnpack(byData, "bbb", &byInven, &byCell, &byState);

		FPlayerItem2* pStore = GetPlayerItemStore(pSubsystem);
		FGenericItem Item;
		appMemzero(&Item, sizeof(Item));
		ItemStore_Get(pStore, &Item, byInven, byCell);		// 0x111167B0, an empty slot leaves Item zeroed
		Item.byState = byState;
		ItemStore_Replace(&Item, GetPlayerItemStore(pSubsystem));	// 0x11116400, a zeroed Item (nItemID 0) is refused
		pSubsystem->eventOnUpdatedItemState();					// 0x1110A7E0
	}
}

// 0x1111CA50  op 212  "b"; when the result is 0: "b" = tune-up option
void ProcTuneUp(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6244
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcTuneUp") )
	{
		BYTE byTuneUpOption = 0;
		BYTE byResult;
		BYTE* byCursor = HuxleyUnpack(byData, "b", &byResult);
		if( byResult == 0 )
		{
			HuxleyUnpack(byCursor, "b", &byTuneUpOption);
		}
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:6256
		pSubsystem->eventOnTuneUp(byResult, byTuneUpOption);	// 0x1110AA00
	}
}

// 0x1111CBD0  op 213  "bbd" = inventory, cell, new nTuneUpOptions. The one handler in this slice with NO state/world guard.
// Writes straight into FGenericItem.nTuneUpOptions (+0x10) of the slot, without the Update() occupancy check.
void ProcUpdateItemTuneUp(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byInven, byCell;
	INT  nNewTuneUpOptions;
	HuxleyUnpack(byData, "bbd", &byInven, &byCell, &nNewTuneUpOptions);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6267
	FGenericItem* pItem = &GetPlayerItemStore(pSubsystem)->Inventories[byInven].List.GetTypedData()[byCell];	// raw index, no bounds check in the exe
	INT nOldTuneUpOptions = pItem->nTuneUpOptions;
	pItem->nTuneUpOptions = nNewTuneUpOptions;
	GLog->Logf(TEXT("ProcUpdateItemTuneUp Inven(%d) Cell(%d) ItemID(%d) OldTuneUpOptions(%d) NewTuneUpOptions(%d)"),
		byInven, byCell, pItem->nItemID, nOldTuneUpOptions, nNewTuneUpOptions);
	pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6277
	pSubsystem->eventOnUpdateItemTuneUp(byInven, byCell, nOldTuneUpOptions, nNewTuneUpOptions);	// 0x1110A9A0
}

// 0x1111CD40  op 228  "b"; when the result is 0: "bb" = reset type, reset option. Defaults when absent: type 1, option 0.
void ProcResetTuneUp(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6449
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcResetTuneUp") )
	{
		BYTE byResetType = 1;
		BYTE byResetOption = 0;
		BYTE byResult;
		BYTE* byCursor = HuxleyUnpack(byData, "b", &byResult);
		if( byResult == 0 )
		{
			HuxleyUnpack(byCursor, "bb", &byResetType, &byResetOption);
		}
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:6462
		pSubsystem->eventOnResetTuneUp(byResult, byResetType, byResetOption);	// 0x1110A950
	}
}

// 0x1111CED0  op 229  "b"; when the result is 0 a second "b" is read and thrown away (the event gets only the first)
void ProcResetBind(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6467
	if( HuxleyEnterCityHandler(pSubsystem, "CClientTcpLink::ProcResetBind") )
	{
		BYTE byUnused;
		BYTE byResult;
		BYTE* byCursor = HuxleyUnpack(byData, "b", &byResult);
		if( byResult == 0 )
		{
			HuxleyUnpack(byCursor, "b", &byUnused);	// no matching byte on the server side (see NOTES)
		}
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:6478
		pSubsystem->eventOnRemoveItemBind(byResult);	// 0x1110A910 (script event is named OnRemoveItemBind)
	}
}

/*-----------------------------------------------------------------------------
	Build / nation type helpers (the game's own GGameBuildType / GGameNationType command-line globals)
-----------------------------------------------------------------------------*/

// 0x1111D740  GGameBuildType == Type, case-insensitive. The FString is taken by value (callee-destroyed).
UBOOL IsGameBuildType(FString Type)
{
	return appStricmp(*GGameBuildType, *Type) == 0;
}

// 0x1111D7F0  GGameNationType == Type, case-insensitive
UBOOL IsGameNationType(FString Type)
{
	return appStricmp(*GGameNationType, *Type) == 0;
}

// 0x1111D8A0
UBOOL IsNationUSA()
{
	return IsGameNationType(FString(ANSI_TO_TCHAR("USA")));
}

// 0x1111D8C0
UBOOL IsBuildRelease()
{
	return IsGameBuildType(FString(ANSI_TO_TCHAR("Release")));
}

// 0x1111D8E0
UBOOL IsBuildReleaseRC()
{
	return IsGameBuildType(FString(ANSI_TO_TCHAR("ReleaseRC")));
}

// 0x1111D900
UBOOL IsBuildService()
{
	return IsGameBuildType(FString(ANSI_TO_TCHAR("Service")));
}

// 0x1111D920  Registry key the client reads its Webzen settings from, by build type. Any other build type gets "".
const TCHAR* GetWebzenRegistryKey()
{
	if( IsGameBuildType(FString(ANSI_TO_TCHAR("Release"))) )
	{
		return TEXT("Software\\Webzen\\HuxleyTheDystopia_KR\\");
	}
	if( IsGameBuildType(FString(ANSI_TO_TCHAR("ReleaseRC"))) )
	{
		return TEXT("Software\\Webzen\\HuxleyTheDystopia_KRC\\");
	}
	if( IsGameBuildType(FString(ANSI_TO_TCHAR("Service"))) )
	{
		return TEXT("Software\\Webzen\\HuxleyTheDystopia\\");
	}
	return TEXT("");	// unk_11F3F034 = an empty wide string
}
