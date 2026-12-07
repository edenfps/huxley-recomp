// ClientTcpLink_05.types.h - prototypes and globals shared with other clienttcplink.cpp slices (slice 05, idx 472-504).
// The ItemStore_* functions are the exe's free item-inventory helpers (0x11116400-0x11116900); other handlers
// (OnRemoveItem, OnTrade, OnInsertBank, ...) call them under their IDB names sub_11116xxx.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyTcpLink.h"

#ifndef RECOMP_TYPE_ClientTcpLink05
#define RECOMP_TYPE_ClientTcpLink05

// Wire/inventory constants taken from HuxleyItemSystem.uc (the .uc consts are not in the generated headers).
#define ITEMSTATE_BIND                 0x01   // bound
#define ITEMSTATE_BIND_WHEN_PICKUP     0x02   // bind on pickup (becomes ITEMSTATE_BIND when used/equipped)

// 0x123F42D0: pointer to the per-inventory cell-count table (BYTE[INVEN_END]); the exe reads it as a dword that points
// at the INVENSIZE_* values. 64BIT: pointer.
extern const BYTE* g_pInvenSizes;                                           // 0x123F42D0
// 0x114256C0: inven < 7 && cell < g_pInvenSizes[inven]
UBOOL HuxleyItem_IsValidCell(BYTE byInven, BYTE byCell);                     // 0x114256C0 (name is ours)
// 0x114254C0: item id range -> EITEM_TYPE (>=800000 GOODS, >=700000 LICENSE, >=600000 VEHICLE for 608001..649001 else
// GOODS2, >=500000 GOODS, >=400000 NONE, >=300000 SOCKETSKILL, >=200000 ARMOR, >=100000 WEAPON, else NONE)
INT   HuxleyItem_GetItemType(INT nItemID);                                   // 0x114254C0 (name is ours)

// FItemInventory::Update (struct member from HuxleyItemSystem.uc structcpptext, compiled out-of-line at 0x111143D0)
// is declared by HuxleyGameClasses.h; calls here use it directly.

// --- the exe's free item-store helpers; pStore = &UHuxleyItemWrapper::m_Data ---
UBOOL ItemStore_Replace(const FGenericItem* pItem, FPlayerItem2* pStore);                              // 0x11116400
UBOOL ItemStore_Insert(const FGenericItem* pItem, FPlayerItem2* pStore);                               // 0x11116470
UBOOL ItemStore_Remove(FPlayerItem2* pStore, BYTE byInven, BYTE byCell);                               // 0x111164F0
UBOOL ItemStore_Swap(FPlayerItem2* pStore, BYTE byInvenA, BYTE byCellA, BYTE byInvenB, BYTE byCellB);  // 0x11116560
UBOOL ItemStore_Get(FPlayerItem2* pStore, FGenericItem* pOut, BYTE byInven, BYTE byCell);              // 0x111167B0
void  ItemStore_ResetInventories(FPlayerItem2* pStore, INT nInvenMask);                                // 0x11116810
void  ItemStore_LoadFromPacket(BYTE* byItems, INT nUnused, FPlayerItem2* pStore);                      // 0x111168A0
void  ItemStore_LoadArmorPacket(BYTE* byArmor, INT nUnused, FPlayerItem2* pStore);                     // 0x11116900

// Send helpers (variadic, same packing as CClientTcpLink::Send)
INT   SendAndFlush(CClientTcpLink* pClientTcpLink, BYTE byType, const ANSICHAR* szFormat, ...);        // 0x11116C10
INT   SendAndWait(CClientTcpLink* pClientTcpLink, BYTE byType, const ANSICHAR* szFormat, ...);         // 0x11116C40

extern HANDLE g_hSendWaitThread;                                            // 0x123EE674
DWORD WINAPI  ClientTcpLink_PumpThreadProc(LPVOID lpParameter);             // 0x11108940 (slice 02 range); pumps vtable slot 12 (+48) for 1000 ms

#endif
