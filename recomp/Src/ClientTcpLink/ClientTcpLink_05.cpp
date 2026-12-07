// ClientTcpLink_05.cpp - clienttcplink.cpp reconstruction, slice 05 (idx 472-504, 0x111148F0 - 0x11118010).
// 9 TArray::Remove instantiations (generated, listed in ClientTcpLink_05.NOTES.md), the exe's item-inventory helper
// functions (ItemStore_*), ConnectTest, the three Send variants, and the inventory packet handlers OnInsertItem ..
// OnEquipSkill. Everything here that touches the inventory goes through the player's item store:
//   UHuxleySubsystem+0x450 (m_SelectPlayer, UHuxleyPlayerWrapper*) -> +0x114 m_Item (UHuxleyItemWrapper*) -> +0x44 m_Data
//   (FPlayerItem2 = 7 x FItemInventory). NOTE the header puts m_SelectPlayer at +0x4A8; the exe uses +0x450 (see NOTES).
// Packet field letters of HuxleyUnpack seen here: 'b' = BYTE, 'd' = INT, 'm' = (void** ppOut, INT nSize): returns a
// pointer INTO the packet buffer and skips nSize bytes (no copy).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "ClientTcpLink_05.types.h"

// ---- globals used by this slice (names are ours) ----
// 0x11425670 (start-up) allocates 7 bytes: 78,1,4,4,5,40,5 (content-test rig: initialized statically, the start-up routine is not ported)
static const BYTE s_InvenSizes[7] = { 78, 1, 4, 4, 5, 40, 5 };
const BYTE* g_pInvenSizes = s_InvenSizes;       // 0x123F42D0
HANDLE      g_hSendWaitThread;   // 0x123EE674

// 0x11114xxx etc. are TArray<T>::Remove(Index, Count) instantiations: see NOTES (generated, not written here).

/*-----------------------------------------------------------------------------
	Local helpers
-----------------------------------------------------------------------------*/

// The player's item store as the exe reaches it (see the file comment). 64BIT: pointers.
static FPlayerItem2* GetPlayerItemStore(UHuxleySubsystem* pSubsystem)
{
	UHuxleyPlayerWrapper* pPlayer = *(UHuxleyPlayerWrapper**)((BYTE*)pSubsystem + 0x450);
	return &pPlayer->m_Item->m_Data;
}

static FGenericItem* InvenItems(FItemInventory& Inven)
{
	return (FGenericItem*)Inven.List.GetData();
}

// FItemInventory::Update (HuxleyItemSystem.uc structcpptext), compiled out-of-line at 0x111143D0. The generated header
// only contains it under RECOMP_STRUCTCPPTEXT, so this slice carries its own copy.
static void InventoryUpdate(FItemInventory& Inven, const FGenericItem* pItem, BYTE bCell)
{
	if( bCell >= Inven.bSize )
		return;
	FGenericItem* pList = InvenItems(Inven);
	if( 0 == pList[bCell].nItemID && 0 != pItem->nItemID )
		Inven.bCount++;
	else if( 0 != pList[bCell].nItemID && 0 == pItem->nItemID )
		Inven.bCount--;
	appMemcpy(&pList[bCell], pItem, sizeof(FGenericItem));
	pList[bCell].bInventoryIndex = Inven.bInventoryIndex;
	pList[bCell].bInventoryCell = bCell;
}

// bind-on-pickup -> bound. Inlined in every equip handler / swap in the exe.
static void ConvertBindOnPickup(FGenericItem* pItem)
{
	if( (pItem->byState & ITEMSTATE_BIND_WHEN_PICKUP) != 0 )
	{
		pItem->byState |= ITEMSTATE_BIND;
		pItem->byState &= ~ITEMSTATE_BIND_WHEN_PICKUP;
	}
}

// Swap equip-inventory cell byEquipCell with MAIN cell byMainCell, if both are valid and the main item (if any) has type
// nItemType. Inlined in OnEquipArmor/OnEquipWeapon/OnEquipSkill/OnTakeOffWeapon (and OnEquipBelt/OnTakeOffBelt with cell 0).
static void ItemStore_SwapWithMain(FPlayerItem2* pStore, BYTE byInven, BYTE byEquipCell, BYTE byMainCell, INT nItemType)
{
	FItemInventory& Main = pStore->Inventories[INVEN_MAIN];
	FItemInventory& Equip = pStore->Inventories[byInven];
	if( HuxleyItem_IsValidCell(byInven, byEquipCell)
	 && HuxleyItem_IsValidCell(INVEN_MAIN, byMainCell)
	 && byEquipCell < Equip.bSize
	 && byMainCell < Main.bSize )
	{
		FGenericItem* pMainItem = &InvenItems(Main)[byMainCell];
		UBOOL bSwap = (pMainItem->nItemID == 0);
		if( !bSwap )
		{
			ConvertBindOnPickup(pMainItem);
			bSwap = (HuxleyItem_GetItemType(pMainItem->nItemID) == nItemType);
		}
		if( bSwap )
		{
			FGenericItem Tmp;
			appMemcpy(&Tmp, &InvenItems(Equip)[byEquipCell], sizeof(FGenericItem));
			InventoryUpdate(Equip, pMainItem, byEquipCell);
			InventoryUpdate(Main, &Tmp, byMainCell);
		}
	}
}

// Swap two MAIN cells (the "relocated main cell" preface of OnTakeOffWeapon/OnTakeOffBelt).
static void ItemStore_SwapMainCells(FPlayerItem2* pStore, BYTE byCellA, BYTE byCellB)
{
	FItemInventory& Main = pStore->Inventories[INVEN_MAIN];
	if( HuxleyItem_IsValidCell(INVEN_MAIN, byCellA) && HuxleyItem_IsValidCell(INVEN_MAIN, byCellB) )
	{
		if( byCellA < Main.bSize && byCellB < Main.bSize )
		{
			FGenericItem Tmp;
			appMemcpy(&Tmp, &InvenItems(Main)[byCellA], sizeof(FGenericItem));
			InventoryUpdate(Main, &InvenItems(Main)[byCellB], byCellA);
			InventoryUpdate(Main, &Tmp, byCellB);
		}
	}
}

/*-----------------------------------------------------------------------------
	Item store helpers (free functions in the exe)
-----------------------------------------------------------------------------*/

// 0x11116400 [sub_11116400]  overwrite the cell the item names (bInventoryIndex/bInventoryCell) if it currently holds
// the same item id
UBOOL ItemStore_Replace(const FGenericItem* pItem, FPlayerItem2* pStore)
{
	BYTE byInven = pItem->bInventoryIndex;
	BYTE byCell = pItem->bInventoryCell;
	if( pItem->nItemID == 0 )
		return FALSE;
	if( !HuxleyItem_IsValidCell(byInven, byCell) )
		return FALSE;
	FItemInventory& Inven = pStore->Inventories[byInven];
	if( byCell >= Inven.bSize )
		return FALSE;
	FGenericItem* pSlot = &InvenItems(Inven)[byCell];
	if( pItem->nItemID != pSlot->nItemID )
		return FALSE;
	appMemcpy(pSlot, pItem, sizeof(FGenericItem));
	return TRUE;
}

// 0x11116470 [sub_11116470]  put the item into its (empty) cell and count it
UBOOL ItemStore_Insert(const FGenericItem* pItem, FPlayerItem2* pStore)
{
	BYTE byInven = pItem->bInventoryIndex;
	BYTE byCell = pItem->bInventoryCell;
	if( pItem->nItemID == 0 )
		return FALSE;
	if( !HuxleyItem_IsValidCell(byInven, byCell) )
		return FALSE;
	FItemInventory& Inven = pStore->Inventories[byInven];
	if( byCell >= Inven.bSize || Inven.bSize <= Inven.bCount )
		return FALSE;
	FGenericItem* pSlot = &InvenItems(Inven)[byCell];
	if( pSlot->nItemID != 0 )
		return FALSE;
	appMemcpy(pSlot, pItem, sizeof(FGenericItem));
	Inven.bCount++;
	return TRUE;
}

// 0x111164F0 [sub_111164F0]  clear a cell
UBOOL ItemStore_Remove(FPlayerItem2* pStore, BYTE byInven, BYTE byCell)
{
	if( !HuxleyItem_IsValidCell(byInven, byCell) )
		return FALSE;
	FItemInventory& Inven = pStore->Inventories[byInven];
	if( byCell >= Inven.bSize )
		return FALSE;
	if( Inven.bCount == 0 )
		return FALSE;
	FGenericItem* pSlot = &InvenItems(Inven)[byCell];
	if( pSlot->nItemID == 0 )
		return FALSE;
	pSlot->nItemID = 0;
	pSlot->nCount = 0;
	pSlot->bInventoryIndex = 0;
	pSlot->bInventoryCell = 0;
	pSlot->byState = 0;
	pSlot->nLimitTime = 0;
	pSlot->nTuneUpOptions = 0;
	pSlot->nGeneral1 = 0;
	pSlot->nGeneral2 = 0;
	pSlot->nGeneral3 = 0;
	Inven.bCount--;
	return TRUE;
}

// the item type an equip inventory accepts (used by ItemStore_Swap)
static INT ItemTypeForInventory(BYTE byInven)
{
	switch( byInven )
	{
	case INVEN_BELT:    return ITEM_TYPE_GOODS;
	case INVEN_VEHICLE: return ITEM_TYPE_VEHICLE;
	case INVEN_WEAPON:  return ITEM_TYPE_WEAPON;
	case INVEN_ARMOR:   return ITEM_TYPE_ARMOR;
	case INVEN_SKILL:   return ITEM_TYPE_SOCKETSKILL;
	}
	return -1;
}

static UBOOL IsEquipInventory(BYTE byInven)
{
	return byInven == INVEN_BELT || byInven == INVEN_VEHICLE || byInven == INVEN_WEAPON || byInven == INVEN_ARMOR || byInven == INVEN_SKILL;
}

// 0x11116560 [sub_11116560]  swap two cells. Moving between MAIN and an equip inventory requires the MAIN item to have
// the type that inventory takes (belt: goods, vehicle: vehicle, weapon: weapon, armor: armor, skill: socket skill).
UBOOL ItemStore_Swap(FPlayerItem2* pStore, BYTE byInvenA, BYTE byCellA, BYTE byInvenB, BYTE byCellB)
{
	if( !HuxleyItem_IsValidCell(byInvenA, byCellA) )
		return FALSE;
	if( !HuxleyItem_IsValidCell(byInvenB, byCellB) )
		return FALSE;
	FItemInventory& InvenA = pStore->Inventories[byInvenA];
	FItemInventory& InvenB = pStore->Inventories[byInvenB];
	if( byCellA >= InvenA.bSize || byCellB >= InvenB.bSize )
		return FALSE;

	if( byInvenA == INVEN_MAIN && IsEquipInventory(byInvenB) )
	{
		FGenericItem* pSrc = &InvenItems(InvenA)[byCellA];
		if( pSrc->nItemID != 0 )
		{
			ConvertBindOnPickup(pSrc);
			if( HuxleyItem_GetItemType(pSrc->nItemID) != ItemTypeForInventory(byInvenB) )
				return FALSE;
		}
	}
	else if( byInvenB == INVEN_MAIN && IsEquipInventory(byInvenA) )
	{
		FGenericItem* pDst = &InvenItems(InvenB)[byCellB];
		if( pDst->nItemID != 0 )
		{
			ConvertBindOnPickup(pDst);
			if( HuxleyItem_GetItemType(pDst->nItemID) != ItemTypeForInventory(byInvenA) )
				return FALSE;
		}
	}

	FGenericItem Tmp;
	appMemcpy(&Tmp, &InvenItems(InvenA)[byCellA], sizeof(FGenericItem));
	InventoryUpdate(InvenA, &InvenItems(InvenB)[byCellB], byCellA);
	InventoryUpdate(InvenB, &Tmp, byCellB);
	return TRUE;
}

// 0x111167B0 [sub_111167B0]  copy a non-empty cell out
UBOOL ItemStore_Get(FPlayerItem2* pStore, FGenericItem* pOut, BYTE byInven, BYTE byCell)
{
	if( !HuxleyItem_IsValidCell(byInven, byCell) )
		return FALSE;
	FItemInventory& Inven = pStore->Inventories[byInven];
	if( byCell >= Inven.bSize )
		return FALSE;
	FGenericItem* pSlot = &InvenItems(Inven)[byCell];
	if( pSlot->nItemID == 0 )
		return FALSE;
	appMemcpy(pOut, pSlot, sizeof(FGenericItem));
	return TRUE;
}

// 0x11116810 [sub_11116810]  reset the inventories named in nInvenMask: every cell zeroed and stamped with its
// (inventory, cell) and bCount = 0; inventories NOT in the mask get bSize = 0 and bCount = 0 (their cells are untouched).
void ItemStore_ResetInventories(FPlayerItem2* pStore, INT nInvenMask)
{
	for( INT nInven = 0; nInven < INVEN_END; nInven++ )
	{
		FItemInventory& Inven = pStore->Inventories[nInven];
		if( (nInvenMask & (1 << nInven)) != 0 )
		{
			BYTE bySize = g_pInvenSizes[nInven];
			FGenericItem* pList = InvenItems(Inven);
			for( INT nCell = 0; nCell < bySize; nCell++ )
			{
				pList[nCell].nItemID = 0;
				pList[nCell].nCount = 0;
				pList[nCell].bInventoryIndex = 0;
				pList[nCell].bInventoryCell = 0;
				pList[nCell].byState = 0;
				pList[nCell].nLimitTime = 0;
				pList[nCell].nTuneUpOptions = 0;
				pList[nCell].nGeneral1 = 0;
				pList[nCell].nGeneral2 = 0;
				pList[nCell].nGeneral3 = 0;
				pList[nCell].bInventoryIndex = (BYTE)nInven;
				pList[nCell].bInventoryCell = (BYTE)nCell;
			}
		}
		else
		{
			Inven.bSize = 0;
		}
		Inven.bCount = 0;
	}
}

// 0x111168A0 [sub_111168A0]  rebuild the store from a packet: byItems = FItemPacketHead (7 per-inventory counts) followed
// by that many 32-byte FGenericItems. nUnused is ignored (guess: the packet end).
void ItemStore_LoadFromPacket(BYTE* byItems, INT nUnused, FPlayerItem2* pStore)
{
	BYTE* byItem = byItems + 7;
	INT nCount = byItems[0] + byItems[1] + byItems[2] + byItems[3] + byItems[4] + byItems[5] + byItems[6];
	ItemStore_ResetInventories(pStore, -1);
	while( nCount > 0 )
	{
		ItemStore_Insert((const FGenericItem*)byItem, pStore);
		byItem += sizeof(FGenericItem);
		nCount--;
	}
}

// 0x11116900 [sub_11116900]  rebuild the store from a list of armor parts (guess: another player's worn armor):
// byArmor[0] = count; entries are 12 bytes apart starting at byArmor+1: { BYTE cell @+0, INT itemId @+4, INT general3 @+8 }.
// Each becomes an INVEN_ARMOR item in the given cell. The decompiler shows the entry fields at byte offsets 1/5/9 from
// byArmor (so the 12-byte entry holds 3 bytes of padding after the cell byte).
void ItemStore_LoadArmorPacket(BYTE* byArmor, INT nUnused, FPlayerItem2* pStore)
{
	FGenericItem Item;
	appMemzero(&Item, sizeof(Item));
	BYTE byCount = byArmor[0];
	ItemStore_ResetInventories(pStore, -1);
	if( byCount )
	{
		Item.bInventoryIndex = INVEN_ARMOR;
		BYTE* byEntry = byArmor + 1;
		for( INT i = 0; i < byCount; i++ )
		{
			Item.nItemID = *(INT*)(byEntry + 4);
			Item.bInventoryCell = byEntry[0];
			Item.nGeneral3 = *(INT*)(byEntry + 8);
			ItemStore_Insert(&Item, pStore);
			byEntry += 12;
		}
	}
}

/*-----------------------------------------------------------------------------
	ConnectTest
-----------------------------------------------------------------------------*/

// 0x111169A0 [sub_111169A0; log strings name it CClientTcpLink::ConnectTest]  __stdcall static. Open a TCP connection to
// IP:Port, read up to 256 bytes (the server greets on connect) and report whether both worked. Used by the server-list
// ping.
INT ClientTcpLink_ConnectTest(const TCHAR* szIP, INT nPort)
{
	INT nResult = 1;
	SOCKET Socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	check(INVALID_SOCKET != Socket);	// ClientTcpLink.cpp:515

	sockaddr_in Addr;
	appMemzero(&Addr, sizeof(Addr));
	Addr.sin_family = AF_INET;
	Addr.sin_addr.s_addr = 0;
	Addr.sin_port = 0;
	if( bind(Socket, (sockaddr*)&Addr, sizeof(Addr)) < 0 )
	{
		appErrorf(TEXT("[CClientTcpLink::ConnectTest()] Failed to bind connect socket."));	// ClientTcpLink.cpp:523
	}

	Addr.sin_family = AF_INET;
	Addr.sin_addr.s_addr = inet_addr(TCHAR_TO_ANSI(szIP));
	if( Addr.sin_addr.s_addr == INADDR_NONE )
	{
		hostent* pHost = gethostbyname(TCHAR_TO_ANSI(szIP));
		if( !pHost )
		{
			nResult = 0;
			closesocket(Socket);
			return nResult;
		}
		appMemcpy(&Addr.sin_addr, *(void**)pHost->h_addr_list, pHost->h_length);
	}
	Addr.sin_port = htons((WORD)nPort);

	if( connect(Socket, (sockaddr*)&Addr, sizeof(Addr)) == -1 )
	{
		nResult = 0;
		INT nError = WSAGetLastError();
		GWarn->Logf(TEXT("[CClientTcpLink::ConnectTest()] connect() error! (Error:%d, IP:%s, Port:%d)"), nError, szIP, nPort);
	}
	else
	{
		ANSICHAR Buffer[256];
		if( recv(Socket, Buffer, 256, 0) <= 0 )
		{
			nResult = 0;
			INT nError = WSAGetLastError();
			GWarn->Logf(TEXT("[CClientTcpLink::ConnectTest()] recv() error! (Error:%d, IP:%s, Port:%d)"), nError, szIP, nPort);
		}
	}
	closesocket(Socket);
	return nResult;
}

/*-----------------------------------------------------------------------------
	Send variants (SendArgs = CClientTcpLink::Send2 of the IDB, declared in ClientTcpLink_02.decls)
-----------------------------------------------------------------------------*/
#if RECOMP_PENDING_DECLS

// 0x11116BF0 [CClientTcpLink::Send]  vtable slot 4 (+16)
INT CClientTcpLink::Send(BYTE byType, const ANSICHAR* szFormat, ...)
{
	return SendArgs(byType, &szFormat);
}

// 0x11116C10 [sub_11116C10]  Send, then flush the send buffer (vtable slot 15 SendPendingData) if something was queued
INT SendAndFlush(CClientTcpLink* pClientTcpLink, BYTE byType, const ANSICHAR* szFormat, ...)
{
	INT nResult = pClientTcpLink->SendArgs(byType, &szFormat);
	if( nResult > 0 )
	{
		pClientTcpLink->SendPendingData();
		return nResult;
	}
	return nResult;
}

// 0x11116C40 [sub_11116C40]  Send, then block on a helper thread that pumps the link (slot 12) for one second
INT SendAndWait(CClientTcpLink* pClientTcpLink, BYTE byType, const ANSICHAR* szFormat, ...)
{
	INT nResult = pClientTcpLink->SendArgs(byType, &szFormat);
	g_hSendWaitThread = CreateThread(NULL, 0, ClientTcpLink_PumpThreadProc, pClientTcpLink, 0, NULL);
	if( g_hSendWaitThread )
	{
		WaitForSingleObject(g_hSendWaitThread, INFINITE);
		CloseHandle(g_hSendWaitThread);
		g_hSendWaitThread = NULL;
		return nResult;
	}
	GError->Logf(TEXT("Failed send thread creation!"));	// appErrorf
	return nResult;
}

#endif

/*-----------------------------------------------------------------------------
	Inventory packet handlers
-----------------------------------------------------------------------------*/

// 0x11116CC0 [server->client opcode 82]  Unpack "m"(32): one FGenericItem. Inserts it into its cell, then fires OnInsertItem.
void OnInsertItem(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FGenericItem* pItem = NULL;
	HuxleyUnpack(byData, "m", &pItem, 32);	// 64BIT: 'm' stores a pointer

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2495
	UBOOL bInserted = ItemStore_Insert(pItem, GetPlayerItemStore(pSubsystem));
	GLog->Logf(TEXT("ProcInsertItem Index(%d) Num(%d)"), pItem->nItemID, pItem->nCount);
	if( bInserted == TRUE )
	{
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:2502
		pSubsystem->eventOnInsertItem(pItem->bInventoryIndex, pItem->bInventoryCell, pItem->nItemID, pItem->nCount);
	}
}

// 0x11116E00 [server->client opcode 83]  Unpack "bbd": Inven, Cell, NewCount. No bounds check on Inven/Cell (as in the
// exe). Sets the cell's nCount, then fires OnUpdateItemNum(Inven, Cell, Old, New).
void OnUpdateItemNum(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byInven, byCell;
	INT nNewNum;
	HuxleyUnpack(byData, "bbd", &byInven, &byCell, &nNewNum);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2512
	FGenericItem* pItem = &InvenItems(GetPlayerItemStore(pSubsystem)->Inventories[byInven])[byCell];
	INT nOldNum = pItem->nCount;
	pItem->nCount = nNewNum;
	GLog->Logf(TEXT("ProcUpdateItemNum Inven(%d) Cell(%d) OldNum(%d) NewNum(%d)"), byInven, byCell, nOldNum, nNewNum);

	pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2519
	pSubsystem->eventOnUpdateItemNum(byInven, byCell, nOldNum, nNewNum);
}

// 0x11116F60 [server->client opcode 84]  Unpack "bbd": Inven, Cell, NewItemId. Sets the cell's nItemID (no count
// bookkeeping, no bounds check), then fires OnUpdateItemIndex(Inven, Cell, Old, New).
void OnUpdateItemIndex(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byInven, byCell;
	INT nNewIndex;
	HuxleyUnpack(byData, "bbd", &byInven, &byCell, &nNewIndex);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2529
	FGenericItem* pItem = &InvenItems(GetPlayerItemStore(pSubsystem)->Inventories[byInven])[byCell];
	INT nOldIndex = pItem->nItemID;
	pItem->nItemID = nNewIndex;
	GLog->Logf(TEXT("ProcUpdateItemIndex Inven(%d) Cell(%d) OldIndex(%d) NewIndex(%d)"), byInven, byCell, nOldIndex, nNewIndex);

	pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2536
	pSubsystem->eventOnUpdateItemIndex(byInven, byCell, nOldIndex, nNewIndex);
}

// 0x111170B0 [server->client opcode 218; IDB has no name, "OnUpdateItemLimitTime" is ours]  Unpack "bbd": Inven, Cell,
// NewLimitTime. Sets the cell's nLimitTime and logs it (the log text still says "ProcUpdateItemIndex"); no script event.
void OnUpdateItemLimitTime(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byInven, byCell;
	INT nNewLimitTime;
	HuxleyUnpack(byData, "bbd", &byInven, &byCell, &nNewLimitTime);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2546
	FGenericItem* pItem = &InvenItems(GetPlayerItemStore(pSubsystem)->Inventories[byInven])[byCell];
	INT nOldLimitTime = pItem->nLimitTime;
	pItem->nLimitTime = nNewLimitTime;
	GLog->Logf(TEXT("ProcUpdateItemIndex Inven(%d) Cell(%d) OldLimitTime(%d) NewLimitTime(%d)"), byInven, byCell, nOldLimitTime, nNewLimitTime);
}

// 0x11117190 [server->client opcode 67]  Unpack "b" Result; if 0: "bb" ArmorCell, MainCell. Swaps the armor cell with the
// main cell (main item must be armor or the cell empty), then fires OnEquipArmor(Result).
void OnEquipArmor(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byResult);
	if( byResult == 0 )
	{
		BYTE byArmorCell, byMainCell;
		HuxleyUnpack(byNext, "bb", &byArmorCell, &byMainCell);
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:2568
		ItemStore_SwapWithMain(GetPlayerItemStore(pSubsystem), INVEN_ARMOR, byArmorCell, byMainCell, ITEM_TYPE_ARMOR);
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2581
	pSubsystem->eventOnEquipArmor(byResult);
}

// 0x111173A0 [server->client opcode 71]  Unpack "b" Result; if 0: "bm"(32) ArmorCell, FGenericItem already addressed to
// MAIN. Removes the armor cell, inserts the item into MAIN, then fires OnTakeOffArmor(Result).
void OnTakeOffArmor(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byResult);
	GLog->Logf(TEXT("ProcTakeOffArmor (Result:%d)"), byResult);
	if( byResult == 0 )
	{
		BYTE byArmorCell;
		FGenericItem* pItem = NULL;
		HuxleyUnpack(byNext, "bm", &byArmorCell, &pItem, 32);	// 64BIT: 'm' stores a pointer
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:2607
		FPlayerItem2* pStore = GetPlayerItemStore(pSubsystem);
		ItemStore_Remove(pStore, INVEN_ARMOR, byArmorCell);
		ItemStore_Insert(pItem, GetPlayerItemStore(pSubsystem));
		GLog->Logf(TEXT("ProcTakeOffArmor ArmorCell(%d) MainCell(%d)"), byArmorCell, pItem->bInventoryCell);
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2618
	pSubsystem->eventOnTakeOffArmor(byResult);
}

// 0x11117550 [server->client opcode 69]  Unpack "b" Result; if 0: "bb" WeaponCell, MainCell. Swaps the weapon cell with the
// main cell (main item must be a weapon or the cell empty), then fires OnEquipWeapon(Result).
void OnEquipWeapon(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byResult);
	if( byResult == 0 )
	{
		BYTE byWeaponCell, byMainCell;
		HuxleyUnpack(byNext, "bb", &byWeaponCell, &byMainCell);
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:2632
		ItemStore_SwapWithMain(GetPlayerItemStore(pSubsystem), INVEN_WEAPON, byWeaponCell, byMainCell, ITEM_TYPE_WEAPON);
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2645
	pSubsystem->eventOnEquipWeapon(byResult);
}

// 0x11117760 [server->client opcode 77]  Unpack "b" Result; if 0: "bbb" Inven, CellA, CellB. Swaps the two cells inside
// that inventory. Result 31 (RESULTTYPE_ITEM_SWAP_MERGE) carries no cells (the server follows with op81/op82) and is
// reported to script as 0. Fires OnSwapItem_InSameInven(Result).
void OnSwapItem_InSameInven(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byResult);
	if( byResult == 0 )
	{
		BYTE byInven, byCellA, byCellB;
		HuxleyUnpack(byNext, "bbb", &byInven, &byCellA, &byCellB);
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:2659
		ItemStore_Swap(GetPlayerItemStore(pSubsystem), byInven, byCellA, byInven, byCellB);
	}
	if( byResult == RESULTTYPE_ITEM_SWAP_MERGE )
		byResult = 0;
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2670
	pSubsystem->eventOnSwapItem_InSameInven(byResult);
}

// 0x111178D0 [server->client opcode 72]  Unpack "b" Result; if 0: "bbb" WeaponCell, MainCell, RelocatedMainCell (0xFF =
// none). If a relocation cell is given, MAIN cells MainCell and RelocatedMainCell are swapped first; then the weapon cell
// is swapped with MainCell (empty or weapon). Fires OnTakeOffWeapon(Result).
void OnTakeOffWeapon(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byResult);
	if( byResult == 0 )
	{
		BYTE byWeaponCell, byMainCell, byRelocatedCell;
		HuxleyUnpack(byNext, "bbb", &byWeaponCell, &byMainCell, &byRelocatedCell);
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:2695
		FPlayerItem2* pStore = GetPlayerItemStore(pSubsystem);
		if( byRelocatedCell != 0xFF )
			ItemStore_SwapMainCells(pStore, byMainCell, byRelocatedCell);
		ItemStore_SwapWithMain(GetPlayerItemStore(pSubsystem), INVEN_WEAPON, byWeaponCell, byMainCell, ITEM_TYPE_WEAPON);
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2714
	pSubsystem->eventOnTakeOffWeapon(byResult);
}

// 0x11117B80 [server->client opcode 70]  Unpack "b" Result; if 0: "b" MainCell. Swaps belt cell 0 with the main cell (main
// item must be goods or the cell empty). Fires OnEquipBelt(Result).
void OnEquipBelt(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byResult);
	if( byResult == 0 )
	{
		BYTE byMainCell;
		HuxleyUnpack(byNext, "b", &byMainCell);
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:2728
		ItemStore_SwapWithMain(GetPlayerItemStore(pSubsystem), INVEN_BELT, 0, byMainCell, ITEM_TYPE_GOODS);
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2741
	pSubsystem->eventOnEquipBelt(byResult);
}

// 0x11117D80 [server->client opcode 73]  Unpack "b" Result; if 0: "bb" MainCell, RelocatedMainCell (0xFF = none). Same shape
// as OnTakeOffWeapon, with belt cell 0 (goods). Fires OnTakeOffBelt(Result).
void OnTakeOffBelt(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byResult);
	if( byResult == 0 )
	{
		BYTE byMainCell, byRelocatedCell;
		HuxleyUnpack(byNext, "bb", &byMainCell, &byRelocatedCell);
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:2755
		FPlayerItem2* pStore = GetPlayerItemStore(pSubsystem);
		if( byRelocatedCell != 0xFF )
			ItemStore_SwapMainCells(pStore, byMainCell, byRelocatedCell);
		ItemStore_SwapWithMain(GetPlayerItemStore(pSubsystem), INVEN_BELT, 0, byMainCell, ITEM_TYPE_GOODS);
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2774
	pSubsystem->eventOnTakeOffBelt(byResult);
}

// 0x11118010 [server->client opcode 74]  Unpack "b" Result; if 0: "bbm"(32) SkillCell, MainCell, FGenericItem (the armor the
// skill is socketed into). The item replaces the same-id cell it names (ItemStore_Replace), then the skill cell is
// swapped with the main cell (main item must be a socket skill or the cell empty). Fires OnEquipSkill(Result).
void OnEquipSkill(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byResult);
	GLog->Logf(TEXT("ProcEquipSkill (Result:%d)"), byResult);
	if( byResult == 0 )
	{
		BYTE bySkillCell, byMainCell;
		FGenericItem* pArmor = NULL;
		HuxleyUnpack(byNext, "bbm", &bySkillCell, &byMainCell, &pArmor, 32);	// 64BIT: 'm' stores a pointer
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:2791
		ItemStore_Replace(pArmor, GetPlayerItemStore(pSubsystem));
		ItemStore_SwapWithMain(GetPlayerItemStore(pSubsystem), INVEN_SKILL, bySkillCell, byMainCell, ITEM_TYPE_SOCKETSKILL);
		GLog->Logf(TEXT("ProcEquipSkill ArmorCell(%d) SkillCell(%d)"), pArmor->bInventoryCell, bySkillCell);
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:2807
	pSubsystem->eventOnEquipSkill(byResult);
}
