// ClientTcpLink_06.cpp - clienttcplink.cpp reconstruction, slice 06 (functions idx 505-530 of clienttcplink.tags.tsv,
// 0x11118280 - 0x1111AE40, clienttcplink.c lines 9649-11409). Server->client packet handlers for the item/skill/vehicle/
// bank/repair family (opcodes 75-88, 172/173, 217), the squad / LFS / clan answers (97, 101-109, 111, 112, 176), the
// quest-peer item and skill-slot mirrors (120-122) and the auction-register answer (164).
// Every handler has the exe signature  void OnXxx(CClientTcpLink*, BYTE* byData, BYTE* byEnd).  The wire layouts are
// read with HuxleyUnpack (0x111C1510); letters decoded from its worker 0x111C1320:
//   b BYTE   w WORD   d INT   f FLOAT   I 8 bytes   s pointer to NUL string (no copy)   S copy NUL string
//   m  pointer into the packet buffer, then one INT length argument   M  memcpy(dest, n bytes), then the length
// See ClientTcpLink_06.NOTES.md for the opcode / field table and the cross-check against the server.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"

/*-----------------------------------------------------------------------------
	Routines defined in other slices / files that these handlers call. Names are ours; each is a plain function in
	the exe. They work on the player's FPlayerItem2 (= UHuxleyPlayerWrapper::m_Item->m_Data, wrapper+0x114 -> +0x44).
-----------------------------------------------------------------------------*/

// 0x114256C0  inventory index < 7 and cell < table[index] (table = dword_123F42D0, one size byte per inventory)
UBOOL HuxleyItem_IsValidCell(BYTE bInventory, BYTE bCell);
// 0x114254C0  item class from the item id: 1 = 1xxxxx, 2 = 2xxxxx, 3 = 3xxxxx (skill items), 0 = 4xxxxx, 5 = 5xxxxx/8xxxxx,
//             4 = vehicle ids inside 6xxxxx (608001..649xxx), 6 = other 6xxxxx, 7 = 7xxxxx
INT   HuxleyItem_GetItemType(INT nItemID);
// 0x11116400  overwrite the item at (Item.bInventoryIndex, Item.bInventoryCell) when it holds the same item id
UBOOL ItemStore_Replace(const FGenericItem* pItem, FPlayerItem2* pData);
// 0x11116470  put Item into its own (inventory, cell) when that cell is empty (bCount++)
UBOOL ItemStore_Insert(const FGenericItem* pItem, FPlayerItem2* pData);
// 0x111164F0  clear (bInventory, bCell) when occupied (bCount--)
UBOOL ItemStore_Remove(FPlayerItem2* pData, BYTE bInventory, BYTE bCell);
// 0x111143D0  FItemInventory::Update (__userpurge, this in ecx): copy Item into List[bCell], fix bCount, stamp inventory/cell
void  Huxley_InventoryUpdate(FItemInventory* pInventory, const FGenericItem* pItem, BYTE bCell);
// 0x11425800 / 0x11425880  ConvertGeneric2Armor / ConvertArmor2Generic (FItemArmor is 36 bytes)
void  Huxley_ConvertGeneric2Armor(const FGenericItem* pGeneric, FItemArmor* pArmor);
void  Huxley_ConvertArmor2Generic(const FItemArmor* pArmor, FGenericItem* pGeneric);
// 0x11425AE0  armor/weapon whose durability is not 100 and whose limit time is not -1
UBOOL Huxley_IsRepairable(const FGenericItem* pItem);
// 0x11425B50  set the item's durability back to 100
void  Huxley_RepairItem(FGenericItem* pItem);

#define GET_HUXLEY_SUBSYSTEM()  ((UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem())
#define INVEN_COUNT_REPAIR_ALL   5

// The compiler inlined this in several handlers: swap List[bCellA] of A with List[bCellB] of B through FItemInventory::Update.
static void SwapInventoryItems(FItemInventory& A, BYTE bCellA, FItemInventory& B, BYTE bCellB)
{
	FGenericItem Temp = A.List.GetTypedData()[bCellA];
	Huxley_InventoryUpdate(&A, &B.List.GetTypedData()[bCellB], bCellA);
	Huxley_InventoryUpdate(&B, &Temp, bCellB);
}

// Shared tail of OnAddVehicle / OnRemoveVehicle (inlined twice in the exe): if the main-inventory cell is empty or holds
// a vehicle, swap it with vehicle slot 0.  A pending-equip state (bit 2) on a non-empty cell is first turned into bit 1.
static void SwapMainCellWithVehicleSlot(FPlayerItem2& Data, BYTE byMainCell)
{
	FItemInventory& Main = Data.Inventories[0];
	FItemInventory& Vehicle = Data.Inventories[2];
	if (HuxleyItem_IsValidCell(2, 0) && HuxleyItem_IsValidCell(0, byMainCell) && Vehicle.bSize && byMainCell < Main.bSize)
	{
		FGenericItem* pCell = &Main.List.GetTypedData()[byMainCell];
		UBOOL bSwap = (pCell->nItemID == 0);
		if (!bSwap)
		{
			if (pCell->byState & 2)
			{
				pCell->byState |= 1;
				Main.List.GetTypedData()[byMainCell].byState &= ~2;
			}
			bSwap = (HuxleyItem_GetItemType(Main.List.GetTypedData()[byMainCell].nItemID) == 4);
		}
		if (bSwap)
		{
			SwapInventoryItems(Vehicle, 0, Main, byMainCell);
		}
	}
}

/*-----------------------------------------------------------------------------
	Skills (opcodes 75, 76)
-----------------------------------------------------------------------------*/

// 0x11118280  opcode 75.  "b" Result; Result 0 or 32: "m32 b b" = armor GenericItem, skill cell, main cell.
// Result 32 updates the inventories silently (no script event); every other result raises OnTakeOffSkill.
void OnTakeOffSkill(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* pData = HuxleyUnpack(byData, "b", &byResult);
	debugf(TEXT("ProcTakeOffSkill (Result:%d)"), byResult);
	if (byResult == 0 || byResult == 32)
	{
		FGenericItem* pArmor;
		BYTE bySkillCell;
		BYTE byMainCell;
		HuxleyUnpack(pData, "mbb", &pArmor, 32, &bySkillCell, &byMainCell);

		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);                                              // ClientTcpLink.cpp:2825
		FPlayerItem2* pItem = &pSubsystem->m_SelectPlayer->m_Item->m_Data;
		ItemStore_Replace(pArmor, pItem);

		FItemInventory& Main = pItem->Inventories[0];
		FItemInventory& Skill = pItem->Inventories[6];
		if (HuxleyItem_IsValidCell(6, bySkillCell) && HuxleyItem_IsValidCell(0, byMainCell)
			&& bySkillCell < Skill.bSize && byMainCell < Main.bSize)
		{
			FGenericItem* pCell = &Main.List.GetTypedData()[byMainCell];
			UBOOL bSwap = (pCell->nItemID == 0);
			if (!bSwap)
			{
				if (pCell->byState & 2)
				{
					pCell->byState |= 1;
					Main.List.GetTypedData()[byMainCell].byState &= ~2;
				}
				bSwap = (HuxleyItem_GetItemType(Main.List.GetTypedData()[byMainCell].nItemID) == 3);   // 3 = skill item
			}
			if (bSwap)
			{
				SwapInventoryItems(Skill, bySkillCell, Main, byMainCell);
			}
		}
		// the exe logs the main cell under the "SkillCell" label
		debugf(TEXT("ProcTakeOffSkill ArmorCell(%d) SkillCell(%d)"), pArmor->bInventoryCell, byMainCell);
	}
	if (byResult != 32)
	{
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);                                              // ClientTcpLink.cpp:2837
		pSubsystem->eventOnTakeOffSkill(byResult);
	}
}

// 0x11118500  opcode 76.  "b" Result; Result 0: "b b" = the two skill-socket cells that were swapped.
// Swaps them in INVEN_SKILL (inventory 6) and in the player's nSkillSlot array, then raises OnUpdateSkillSlot.
void OnUpdateSkillSlot(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* pData = HuxleyUnpack(byData, "b", &byResult);
	debugf(TEXT("ProcUpdateSkillSlot (Result:%d)"), byResult);
	if (byResult == 0)
	{
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);                                              // ClientTcpLink.cpp:2851
		BYTE bySlot1;
		BYTE bySlot2;
		HuxleyUnpack(pData, "bb", &bySlot1, &bySlot2);

		FItemInventory& Skill = pSubsystem->m_SelectPlayer->m_Item->m_Data.Inventories[6];
		if (HuxleyItem_IsValidCell(6, bySlot1) && HuxleyItem_IsValidCell(6, bySlot2))
		{
			if (bySlot1 < Skill.bSize && bySlot2 < Skill.bSize)
			{
				SwapInventoryItems(Skill, bySlot1, Skill, bySlot2);
			}
		}

		// UHuxleyPlayerWrapper::m_stPlayer.nSkillSlot (+0x4C inside F_Player_, wrapper +0x90); only the low byte of the
		// first entry survives the swap (the exe keeps it in a BYTE temp).
		INT* pSkillSlot = (INT*)pSubsystem->m_SelectPlayer->m_stPlayer.nSkillSlot.GetTypedData();
		BYTE byTemp = (BYTE)pSkillSlot[bySlot1];
		pSkillSlot[bySlot1] = pSkillSlot[bySlot2];
		pSkillSlot[bySlot2] = byTemp;
		INT* pSlots = (INT*)pSubsystem->m_SelectPlayer->m_stPlayer.nSkillSlot.GetTypedData();
		debugf(TEXT("ProcUpdateSkillSlot SkillSlot1(%d) SkillSlot2(%d) SkillSlot(%d/%d/%d/%d/%d)"),
			bySlot1, bySlot2, pSlots[0], pSlots[1], pSlots[2], pSlots[3], pSlots[4]);
	}
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:2871
	pSubsystem->eventOnUpdateSkillSlot(byResult);
}

/*-----------------------------------------------------------------------------
	Vehicles (opcodes 172, 173) - handlers carry no IDB name; named after the script event they raise
-----------------------------------------------------------------------------*/

// 0x11118760  opcode 172.  "b" Result; Result 0: "b" = main-inventory cell of the vehicle.
void OnAddVehicle(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* pData = HuxleyUnpack(byData, "b", &byResult);
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:2889
	if (byResult == 0)
	{
		BYTE byMainCell;
		HuxleyUnpack(pData, "b", &byMainCell);
		SwapMainCellWithVehicleSlot(pSubsystem->m_SelectPlayer->m_Item->m_Data, byMainCell);
	}
	pSubsystem->eventOnAddVehicle(byResult);
}

// 0x111188F0  opcode 173.  "b" Result; Result 0: "b b" = main cell of the removed vehicle, cell the old occupant moved
// to (0xFF = none).  Swaps the two main-inventory cells when relocated, then re-runs the vehicle-slot swap.
void OnRemoveVehicle(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* pData = HuxleyUnpack(byData, "b", &byResult);
	debugf(TEXT("ProcRemoveVehicle (Result:%d)"), byResult);
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:2910
	if (byResult == 0)
	{
		BYTE byMainCell;
		BYTE byRelocatedCell;
		HuxleyUnpack(pData, "bb", &byMainCell, &byRelocatedCell);
		FPlayerItem2& Data = pSubsystem->m_SelectPlayer->m_Item->m_Data;
		if (byRelocatedCell != 0xFF)
		{
			FItemInventory& Main = Data.Inventories[0];
			if (HuxleyItem_IsValidCell(0, byMainCell) && HuxleyItem_IsValidCell(0, byRelocatedCell))
			{
				if (byMainCell < Main.bSize && byRelocatedCell < Main.bSize)
				{
					SwapInventoryItems(Main, byMainCell, Main, byRelocatedCell);
				}
			}
		}
		SwapMainCellWithVehicleSlot(pSubsystem->m_SelectPlayer->m_Item->m_Data, byMainCell);
	}
	pSubsystem->eventOnRemoveVehicle(byResult);
}

/*-----------------------------------------------------------------------------
	Item updates (opcodes 78, 79, 81, 217)
-----------------------------------------------------------------------------*/

// 0x11118B40  opcode 78, no IDB name (guess: OnUpdateItemDurability).  "b" count, then count x "m3" = {inventory, cell,
// value}.  For each occupied cell the item is converted to FItemArmor, nDurability = value, converted back and written
// with UpdateItem.  No script event.  (The server calls the third byte "State"; the exe treats it as durability.)
void OnUpdateItemDurability(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byCount;
	BYTE* pData = HuxleyUnpack(byData, "b", &byCount);
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3062
	for (INT i = 0; i < byCount; i++)
	{
		BYTE* pRecord;
		pData = HuxleyUnpack(pData, "m", &pRecord, 3);
		BYTE byInventory = pRecord[0];
		BYTE byCell = pRecord[1];
		FPlayerItem2* pItem = &pSubsystem->m_SelectPlayer->m_Item->m_Data;
		if (HuxleyItem_IsValidCell(byInventory, byCell))
		{
			FItemInventory& Inventory = pItem->Inventories[byInventory];
			if (byCell < Inventory.bSize && Inventory.List.GetTypedData()[byCell].nItemID)
			{
				FGenericItem Generic = Inventory.List.GetTypedData()[byCell];
				FItemArmor Armor;
				appMemzero(&Armor, sizeof(Armor));
				Huxley_ConvertGeneric2Armor(&Generic, &Armor);
				Armor.nDurability = pRecord[2];
				Huxley_ConvertArmor2Generic(&Armor, &Generic);
				ItemStore_Replace(&Generic, &pSubsystem->m_SelectPlayer->m_Item->m_Data);
			}
		}
	}
}

// 0x11118D30  opcode 79.  "b" Result; Result 0: "b" use type, type 1 (spray): "m32" GenericItem -> UpdateItem;
// type 2 -> OnCraftRecipe, 4 -> OnInventoryExpand, 5 -> OnBankExpand; other types do nothing.  Always raises OnUseItem.
void OnUseItem(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* pData = HuxleyUnpack(byData, "b", &byResult);
	if (byResult == 0)
	{
		BYTE byUseType;
		pData = HuxleyUnpack(pData, "b", &byUseType);
		switch (byUseType)
		{
		case 1:
		{
			FGenericItem* pItem;
			HuxleyUnpack(pData, "m", &pItem, 32);
			UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
			check(pSubsystem);                                          // ClientTcpLink.cpp:3139
			ItemStore_Replace(pItem, &pSubsystem->m_SelectPlayer->m_Item->m_Data);
			break;
		}
		case 2:
		{
			UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
			check(pSubsystem);                                          // ClientTcpLink.cpp:3165
			pSubsystem->eventOnCraftRecipe();
			break;
		}
		case 4:
		{
			UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
			check(pSubsystem);                                          // ClientTcpLink.cpp:3146
			pSubsystem->eventOnInventoryExpand();
			break;
		}
		case 5:
		{
			UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
			check(pSubsystem);                                          // ClientTcpLink.cpp:3151
			pSubsystem->eventOnBankExpand();
			break;
		}
		default:
			break;
		}
	}
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3170
	pSubsystem->eventOnUseItem(byResult);
}

// 0x11118FE0  opcode 81.  "b b" = inventory, cell.  Raises OnRemoveItem first, then clears the cell (SubItem).
void OnRemoveItem(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byInventory;
	BYTE byCell;
	HuxleyUnpack(byData, "bb", &byInventory, &byCell);
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3189
	UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem2);                                                 // ClientTcpLink.cpp:3193
	pSubsystem2->eventOnRemoveItem(byInventory, byCell);
	ItemStore_Remove(&pSubsystem->m_SelectPlayer->m_Item->m_Data, byInventory, byCell);
}

// 0x11119120  opcode 217, no IDB name (server: ItemReplacement).  "b b M32" = inventory, cell, GenericItem (copied).
// Raises OnRemoveItem(inventory, cell), then UpdateItem(item) (overwrites the same-id item at the item's own slot),
// THEN SubItem(inventory, cell).  Addressing the item's own slot therefore ends with that slot cleared.
void OnItemReplacement(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byInventory;
	BYTE byCell;
	FGenericItem Item;
	appMemzero(&Item, sizeof(Item));
	HuxleyUnpack(byData, "bbM", &byInventory, &byCell, &Item, 32);
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3211
	UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem2);                                                 // ClientTcpLink.cpp:3215
	pSubsystem2->eventOnRemoveItem(byInventory, byCell);
	ItemStore_Replace(&Item, &pSubsystem->m_SelectPlayer->m_Item->m_Data);
	ItemStore_Remove(&pSubsystem->m_SelectPlayer->m_Item->m_Data, byInventory, byCell);
}

/*-----------------------------------------------------------------------------
	Squad / LFS / Clan answers (opcodes 97, 101-103, 106-109, 111, 112, 176).
	All of them only act while Subsystem.MMOState == MMO_STATE_CITY (2) and a world with WorldInfo exists; otherwise they
	log INVALID_MMO_STATE / INVALID_WORLD_INFO and drop the packet.  (The %s arguments are narrow strings passed to a
	wide format, as in the exe.)
-----------------------------------------------------------------------------*/

// 0x111192B0  opcode 97.  "d b b" = PID, notify type, result.
void OnSquadNotify(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3236
	BYTE byMMOState = pSubsystem->m_emMMOState;
	if (byMMOState == MMO_STATE_CITY)
	{
		if (GWorld && GWorld->GetWorldInfo())
		{
			INT nPID;
			BYTE byType;
			BYTE byResult;
			HuxleyUnpack(byData, "dbb", &nPID, &byType, &byResult);
			pSubsystem->eventOnSquadNotify(nPID, byType, byResult);
		}
		else
		{
			debugf(TEXT("INVALID_WORLD_INFO, %s"), "CClientTcpLink::ProcSquadNotify");
		}
	}
	else
	{
		debugf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"),
			(INT)byMMOState, (INT)MMO_STATE_CITY, "CClientTcpLink::ProcSquadNotify");
	}
}

// 0x111193B0  opcode 101.  "b" answer.
void OnSquadCreate(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3355
	BYTE byMMOState = pSubsystem->m_emMMOState;
	if (byMMOState == MMO_STATE_CITY)
	{
		if (GWorld && GWorld->GetWorldInfo())
		{
			BYTE byAnswer;
			HuxleyUnpack(byData, "b", &byAnswer);
			pSubsystem->eventOnSquadCreate(byAnswer);
		}
		else
		{
			debugf(TEXT("INVALID_WORLD_INFO, %s"), "CClientTcpLink::ProcSquadCreate");
		}
	}
	else
	{
		debugf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"),
			(INT)byMMOState, (INT)MMO_STATE_CITY, "CClientTcpLink::ProcSquadCreate");
	}
}

// 0x111194A0  opcode 102.  "b" answer.
void OnSquadJoin(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3368
	BYTE byMMOState = pSubsystem->m_emMMOState;
	if (byMMOState == MMO_STATE_CITY)
	{
		if (GWorld && GWorld->GetWorldInfo())
		{
			BYTE byAnswer;
			HuxleyUnpack(byData, "b", &byAnswer);
			pSubsystem->eventOnSquadJoin(byAnswer);
		}
		else
		{
			debugf(TEXT("INVALID_WORLD_INFO, %s"), "CClientTcpLink::ProcSquadJoin");
		}
	}
	else
	{
		debugf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"),
			(INT)byMMOState, (INT)MMO_STATE_CITY, "CClientTcpLink::ProcSquadJoin");
	}
}

// 0x11119590  opcode 103.  "b" answer.
void OnSquadSecession(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3381
	BYTE byMMOState = pSubsystem->m_emMMOState;
	if (byMMOState == MMO_STATE_CITY)
	{
		if (GWorld && GWorld->GetWorldInfo())
		{
			BYTE byAnswer;
			HuxleyUnpack(byData, "b", &byAnswer);
			pSubsystem->eventOnSquadSecession(byAnswer);
		}
		else
		{
			debugf(TEXT("INVALID_WORLD_INFO, %s"), "CClientTcpLink::ProcSquadSecession");
		}
	}
	else
	{
		debugf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"),
			(INT)byMMOState, (INT)MMO_STATE_CITY, "CClientTcpLink::ProcSquadSecession");
	}
}

// 0x11119680  opcode 106.  "b" answer.
void OnDelegateLeaderPower(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3425
	BYTE byMMOState = pSubsystem->m_emMMOState;
	if (byMMOState == MMO_STATE_CITY)
	{
		if (GWorld && GWorld->GetWorldInfo())
		{
			BYTE byAnswer;
			HuxleyUnpack(byData, "b", &byAnswer);
			pSubsystem->eventOnDelegateLeaderPower(byAnswer);
		}
		else
		{
			debugf(TEXT("INVALID_WORLD_INFO, %s"), "CClientTcpLink::ProcDelegateLeaderPower");
		}
	}
	else
	{
		debugf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"),
			(INT)byMMOState, (INT)MMO_STATE_CITY, "CClientTcpLink::ProcDelegateLeaderPower");
	}
}

// 0x11119770  opcode 107.  "b" answer.
void OnVanSquadMember(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3438
	BYTE byMMOState = pSubsystem->m_emMMOState;
	if (byMMOState == MMO_STATE_CITY)
	{
		if (GWorld && GWorld->GetWorldInfo())
		{
			BYTE byAnswer;
			HuxleyUnpack(byData, "b", &byAnswer);
			pSubsystem->eventOnVanSquadMember(byAnswer);
		}
		else
		{
			debugf(TEXT("INVALID_WORLD_INFO, %s"), "CClientTcpLink::ProcVanSquadMember");
		}
	}
	else
	{
		debugf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"),
			(INT)byMMOState, (INT)MMO_STATE_CITY, "CClientTcpLink::ProcVanSquadMember");
	}
}

// 0x11119860  opcode 108.  "d b f f" = PID, is-leader, X, Y.
void OnSquadMoveInput(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3451
	BYTE byMMOState = pSubsystem->m_emMMOState;
	if (byMMOState == MMO_STATE_CITY)
	{
		if (GWorld && GWorld->GetWorldInfo())
		{
			INT nPID;
			BYTE byIsLeader;
			FLOAT fX;
			FLOAT fY;
			HuxleyUnpack(byData, "dbff", &nPID, &byIsLeader, &fX, &fY);
			pSubsystem->eventOnSquadMoveInput(nPID, byIsLeader, fX, fY);
		}
		else
		{
			debugf(TEXT("INVALID_WORLD_INFO, %s"), "CClientTcpLink::ProcSquadMoveInput");
		}
	}
	else
	{
		debugf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"),
			(INT)byMMOState, (INT)MMO_STATE_CITY, "CClientTcpLink::ProcSquadMoveInput");
	}
}

// 0x11119970  opcode 109.  "d b" = PID, map index.
void OnSquadMoveMap(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3466
	BYTE byMMOState = pSubsystem->m_emMMOState;
	if (byMMOState == MMO_STATE_CITY)
	{
		if (GWorld && GWorld->GetWorldInfo())
		{
			INT nPID;
			BYTE byMapIndex;
			HuxleyUnpack(byData, "db", &nPID, &byMapIndex);
			debugf(TEXT("ProcSquadMoveMap PID(%d) MapIndex(%d)"), nPID, byMapIndex);
			pSubsystem->eventOnSquadMoveMap(nPID, byMapIndex);
		}
		else
		{
			debugf(TEXT("INVALID_WORLD_INFO, %s"), "CClientTcpLink::ProcSquadMoveMap");
		}
	}
	else
	{
		debugf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"),
			(INT)byMMOState, (INT)MMO_STATE_CITY, "CClientTcpLink::ProcSquadMoveMap");
	}
}

// 0x11119A90  opcode 111.  "b" answer.
void OnLFSJoin(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3569
	BYTE byMMOState = pSubsystem->m_emMMOState;
	if (byMMOState == MMO_STATE_CITY)
	{
		if (GWorld && GWorld->GetWorldInfo())
		{
			BYTE byAnswer;
			HuxleyUnpack(byData, "b", &byAnswer);
			pSubsystem->eventOnLFSJoin(byAnswer);
		}
		else
		{
			debugf(TEXT("INVALID_WORLD_INFO, %s"), "CClientTcpLink::ProcLFSJoin");
		}
	}
	else
	{
		debugf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"),
			(INT)byMMOState, (INT)MMO_STATE_CITY, "CClientTcpLink::ProcLFSJoin");
	}
}

// 0x11119B80  opcode 112.  "b" answer.
void OnLFSSecession(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3582
	BYTE byMMOState = pSubsystem->m_emMMOState;
	if (byMMOState == MMO_STATE_CITY)
	{
		if (GWorld && GWorld->GetWorldInfo())
		{
			BYTE byAnswer;
			HuxleyUnpack(byData, "b", &byAnswer);
			pSubsystem->eventOnLFSSecession(byAnswer);
		}
		else
		{
			debugf(TEXT("INVALID_WORLD_INFO, %s"), "CClientTcpLink::ProcLFSSecession");
		}
	}
	else
	{
		debugf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"),
			(INT)byMMOState, (INT)MMO_STATE_CITY, "CClientTcpLink::ProcLFSSecession");
	}
}

// 0x1111ADA0  opcode 176, no IDB name (the log says ProcClanCreate).  "b" clan-create result.  City-state only.
void OnClanCreate(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:5338
	BYTE byMMOState = pSubsystem->m_emMMOState;
	if (byMMOState == MMO_STATE_CITY)
	{
		if (GWorld && GWorld->GetWorldInfo())
		{
			BYTE byResult;
			HuxleyUnpack(byData, "b", &byResult);
			UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
			check(pSubsystem2);                                         // ClientTcpLink.cpp:5346
			pSubsystem2->eventOnClanCreate(byResult);
		}
		else
		{
			debugf(TEXT("INVALID_WORLD_INFO, %s"), "CClientTcpLink::ProcClanCreate");
		}
	}
	else
	{
		debugf(TEXT("INVALID_MMO_STATE, Subsystem.MMOState=[ %d], YourMMOState=[ %d] at %s"),
			(INT)byMMOState, (INT)MMO_STATE_CITY, "CClientTcpLink::ProcClanCreate");
	}
}

/*-----------------------------------------------------------------------------
	Bank (opcodes 86, 87)
-----------------------------------------------------------------------------*/

// 0x11119C70  opcode 86.  "b" Result; Result 0: "b b" = main cell, bank cell.  Swaps main[mainCell] <-> bank[bankCell].
void OnInsertBank(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* pData = HuxleyUnpack(byData, "b", &byResult);
	if (byResult == 0)
	{
		BYTE byMainCell;
		BYTE byBankCell;
		HuxleyUnpack(pData, "bb", &byMainCell, &byBankCell);
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);                                              // ClientTcpLink.cpp:3841
		FPlayerItem2& Data = pSubsystem->m_SelectPlayer->m_Item->m_Data;
		if (HuxleyItem_IsValidCell(0, byMainCell) && HuxleyItem_IsValidCell(5, byBankCell)
			&& byMainCell < Data.Inventories[0].bSize)
		{
			if (byBankCell < Data.Inventories[5].bSize)
			{
				SwapInventoryItems(Data.Inventories[0], byMainCell, Data.Inventories[5], byBankCell);
			}
		}
	}
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3851
	pSubsystem->eventOnInsertBank(byResult);
}

// 0x11119E40  opcode 87.  "b" Result; Result 0: "b b" = bank cell, main cell.  Swaps bank[bankCell] <-> main[mainCell].
void OnTakeoutBank(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* pData = HuxleyUnpack(byData, "b", &byResult);
	if (byResult == 0)
	{
		BYTE byBankCell;
		BYTE byMainCell;
		HuxleyUnpack(pData, "bb", &byBankCell, &byMainCell);
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);                                              // ClientTcpLink.cpp:3866
		FPlayerItem2& Data = pSubsystem->m_SelectPlayer->m_Item->m_Data;
		if (HuxleyItem_IsValidCell(5, byBankCell) && HuxleyItem_IsValidCell(0, byMainCell)
			&& byBankCell < Data.Inventories[5].bSize && byMainCell < Data.Inventories[0].bSize)
		{
			SwapInventoryItems(Data.Inventories[5], byBankCell, Data.Inventories[0], byMainCell);
		}
	}
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3876
	pSubsystem->eventOnTakeoutBank(byResult);
}

/*-----------------------------------------------------------------------------
	Repair (opcode 88)
-----------------------------------------------------------------------------*/

// 0x1111A010  opcode 88.  "b" selector: 7 = repair everything in inventories 0-4 (OnUpdateRepair_All); 255 = repair
// inventories 1-4, i.e. all equipped gear (OnUpdateRepair_Equip); 8 = failure (OnUpdateRepair_Fail);
// anything else = an inventory index followed by "b" cell -> repair that one item (OnUpdateRepair).
void OnUpdateRepair(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE bySelector;
	BYTE* pData = HuxleyUnpack(byData, "b", &bySelector);
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:3884
	switch (bySelector)
	{
	case 7:
	{
		for (INT nInventory = 0; nInventory < INVEN_COUNT_REPAIR_ALL; nInventory++)
		{
			FItemInventory& Inventory = pSubsystem->m_SelectPlayer->m_Item->m_Data.Inventories[nInventory];
			for (INT nCell = 0; nCell < Inventory.bSize; nCell++)
			{
				FGenericItem* pItem = &Inventory.List.GetTypedData()[nCell];
				if (Huxley_IsRepairable(pItem))
				{
					Huxley_RepairItem(pItem);
				}
			}
		}
		UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem2);                                             // ClientTcpLink.cpp:3901
		pSubsystem2->eventOnUpdateRepair_All();
		return;
	}
	case 8:
	{
		UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem2);                                             // ClientTcpLink.cpp:3927
		pSubsystem2->eventOnUpdateRepair_Fail();
		return;
	}
	case 0xFF:
	{
		for (INT nInventory = 1; nInventory < INVEN_COUNT_REPAIR_ALL; nInventory++)
		{
			FItemInventory& Inventory = pSubsystem->m_SelectPlayer->m_Item->m_Data.Inventories[nInventory];
			for (INT nCell = 0; nCell < Inventory.bSize; nCell++)
			{
				FGenericItem* pItem = &Inventory.List.GetTypedData()[nCell];
				if (Huxley_IsRepairable(pItem))
				{
					Huxley_RepairItem(pItem);
				}
			}
		}
		UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem2);                                             // ClientTcpLink.cpp:3920
		pSubsystem2->eventOnUpdateRepair_Equip();
		return;
	}
	}
	BYTE byCell;
	HuxleyUnpack(pData, "b", &byCell);
	// no IsRepairable test and no range check on the selector here
	Huxley_RepairItem(&pSubsystem->m_SelectPlayer->m_Item->m_Data.Inventories[bySelector].List.GetTypedData()[byCell]);
	UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem2);                                                 // ClientTcpLink.cpp:3938
	pSubsystem2->eventOnUpdateRepair();
}

/*-----------------------------------------------------------------------------
	Quest-peer mirrors (opcodes 120-122): the replicated player's item / skill-slot data is looked up through the
	game's PRI array (WorldInfo +0x32C GRI, GRI +0x238 PRIArray in the 3240 layout).
-----------------------------------------------------------------------------*/

// 0x1111A3D0  opcode 120 (server: QuestUpdateItem).  "d m32" = PID, GenericItem.  For each PRI whose nPID matches:
// SubItem(item slot) then AddItem(item); in a quest (MMOState 4) an armor change (inventory 4) raises OnQuestUpdateSkillInfo(PID).
void OnQuestUpdateSkillInfo(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	FGenericItem* pItem;
	HuxleyUnpack(byData, "dm", &nPID, &pItem, 32);
	debugf(TEXT("[MMO] UpdateItem (PID:%d Inven:%d Cell:%d Index:%d )"), nPID, pItem->bInventoryIndex, pItem->bInventoryCell, pItem->nItemID);

	const TArray<APlayerReplicationInfo*>* pPRIArray = &GWorld->GetWorldInfo()->GRI->PRIArray;
	check(pPRIArray);                                                   // ClientTcpLink.cpp:4236
	for (INT i = 0; i < pPRIArray->Num(); i++)
	{
		AHuxleyMultiPlayerReplicationInfo* pPRI = (AHuxleyMultiPlayerReplicationInfo*)(*pPRIArray)(i);
		check(pPRI->IsA( AHuxleyMultiPlayerReplicationInfo::StaticClass()));   // ClientTcpLink.cpp:4241
		if (pPRI->nPID == nPID)
		{
			UHuxleyItemWrapper* pWrapper = pPRI->eventGetItemWrapper();
			FPlayerItem2* pData = &pWrapper->m_Data;
			ItemStore_Remove(pData, pItem->bInventoryIndex, pItem->bInventoryCell);
			if (ItemStore_Insert(pItem, pData))
			{
				debugf(TEXT("[MMO] UpdateItem Success PID:%d Inven:%d Cell:%d"), nPID, pItem->bInventoryIndex, pItem->bInventoryCell);
				UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
				check(pSubsystem);                                      // ClientTcpLink.cpp:4251
				if (pItem->bInventoryIndex == 4 && pSubsystem->m_emMMOState == MMO_STATE_QUEST)
				{
					UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
					check(pSubsystem2);                                 // ClientTcpLink.cpp:4254
					pSubsystem2->eventOnQuestUpdateSkillInfo(nPID);
				}
			}
		}
	}
}

// 0x1111A710  opcode 121 (server: QuestSubItem; the IDB name carries a _0 suffix).  "d b b" = PID, inventory, cell.
// For each matching PRI: SubItem; on success in a quest an armor change raises OnQuestUpdateSkillInfo(PID).
void OnQuestUpdateSkillInfo_0(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	BYTE byInventory;
	BYTE byCell;
	HuxleyUnpack(byData, "dbb", &nPID, &byInventory, &byCell);
	debugf(TEXT("[MMO] SubItem (PID:%d Inven:%d Cell:%d )"), nPID, byInventory, byCell);

	const TArray<APlayerReplicationInfo*>* pPRIArray = &GWorld->GetWorldInfo()->GRI->PRIArray;
	check(pPRIArray);
	for (INT i = 0; i < pPRIArray->Num(); i++)
	{
		AHuxleyMultiPlayerReplicationInfo* pPRI = (AHuxleyMultiPlayerReplicationInfo*)(*pPRIArray)(i);
		check(pPRI->IsA( AHuxleyMultiPlayerReplicationInfo::StaticClass()));   // ClientTcpLink.cpp:4276
		if (pPRI->nPID == nPID)
		{
			UHuxleyItemWrapper* pWrapper = pPRI->eventGetItemWrapper();
			if (ItemStore_Remove(&pWrapper->m_Data, byInventory, byCell))
			{
				debugf(TEXT("[MMO] SubItem Success PID:%d Inven:%d Cell:%d"), nPID, byInventory, byCell);
				UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
				check(pSubsystem);                                      // ClientTcpLink.cpp:4285
				if (byInventory == 4 && pSubsystem->m_emMMOState == MMO_STATE_QUEST)
				{
					UHuxleySubsystem* pSubsystem2 = GET_HUXLEY_SUBSYSTEM();
					check(pSubsystem2);                                 // ClientTcpLink.cpp:4288
					pSubsystem2->eventOnQuestUpdateSkillInfo(nPID);
				}
			}
		}
	}
}

// 0x1111AA30  opcode 122 (server: ListenUpdateSkillSlot).  The IDB name "GetPlayerWrapper" is wrong: the code is the
// peer skill-slot mirror (its log says ProcListen_UpdateSkilllot).  "d m5" = PID, five skill-slot bytes.
// For each matching PRI: the player wrapper's nSkillSlot[0..4] = bytes.
void GetPlayerWrapper(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	BYTE* pSkillSlot;
	HuxleyUnpack(byData, "dm", &nPID, &pSkillSlot, 5);
	debugf(TEXT("ProcListen_UpdateSkilllot (PID:%d SkillSlot:%d/%d/%d/%d/%d)"),
		nPID, pSkillSlot[0], pSkillSlot[1], pSkillSlot[2], pSkillSlot[3], pSkillSlot[4]);

	const TArray<APlayerReplicationInfo*>* pPRIArray = &GWorld->GetWorldInfo()->GRI->PRIArray;
	check(pPRIArray);
	for (INT i = 0; i < pPRIArray->Num(); i++)
	{
		AHuxleyMultiPlayerReplicationInfo* pPRI = (AHuxleyMultiPlayerReplicationInfo*)(*pPRIArray)(i);
		check(pPRI->IsA( AHuxleyMultiPlayerReplicationInfo::StaticClass()));   // ClientTcpLink.cpp:4310
		if (pPRI->nPID == nPID)
		{
			UHuxleyPlayerWrapper* pWrapper = pPRI->eventGetPlayerWrapper();
			for (INT nSlot = 0; nSlot < 5; nSlot++)
			{
				((INT*)pWrapper->m_stPlayer.nSkillSlot.GetTypedData())[nSlot] = pSkillSlot[nSlot];
				debugf(TEXT("ProcListen_UpdateSkilllot (PID:%d Pos:%d SkillSlot:%d)"),
					nPID, nSlot, ((INT*)pWrapper->m_stPlayer.nSkillSlot.GetTypedData())[nSlot]);
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	Auction (opcode 164)
-----------------------------------------------------------------------------*/

// 0x1111AC50  opcode 164, no IDB name (named after the event).  "b" answer; answer 0: "b" = main-inventory cell the
// item was listed from -> SubItem(0, cell).  Always raises OnAuctionRegister(answer).
void OnAuctionRegister(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	BYTE* pData = HuxleyUnpack(byData, "b", &byAnswer);
	if (byAnswer == 0)
	{
		BYTE byCell;
		HuxleyUnpack(pData, "b", &byCell);
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);                                              // ClientTcpLink.cpp:5152
		ItemStore_Remove(&pSubsystem->m_SelectPlayer->m_Item->m_Data, 0, byCell);
	}
	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);                                                  // ClientTcpLink.cpp:5159
	pSubsystem->eventOnAuctionRegister(byAnswer);
}
