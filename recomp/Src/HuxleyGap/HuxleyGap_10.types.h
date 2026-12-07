// HuxleyGap_10.types.h - declarations for HuxleyGap_10.cpp (huxleygap.tags.tsv idx 694-788, 0x111D0E00 - 0x111DA230).
// Only externs for exe routines that are NOT written here (generated std::map/std::list instantiations, item-format converters of
// the 0x114254xx-0x11425Dxx range) and the free-function forms of members that FP2PSocket_0x.types.h did not declare.
// No new data type is introduced; every type used is declared by FP2PSocket_01/02/03.types.h or HuxleyGameClasses.h.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "../FP2PSocket/FP2PSocket_03.types.h"
#include "../FP2PSocket/FP2PSocket_02.types.h"
#include "../FP2PSocket/FP2PSocket_01.types.h"

#ifndef RECOMP_TYPE_HuxleyGap10
#define RECOMP_TYPE_HuxleyGap10

// ---- generated std::map instantiations the P2P code calls (not written; MSVC9 std::map<K,V>::insert(pair)) ---------------------
// 0x111D58C0  std::map<INT, FP2PPingClient*>::insert(pair<INT, FP2PPingClient*>)  (the exe passes {Key, Client} by address)
void P2PPingClientMap_Insert(FP2PPingClientMap* Map, INT Key, FP2PPingClient* Client);
// 0x111D5A30  std::map<unsigned __int64, sockaddr_in>::insert(pair): value = a sockaddr_in {AF_INET, port, addr} (pair ctor 0x111D28E0
//             forces the family to 2 and clears sin_zero); key = port (low dword, zero extended) | address << 32
void P2PRelayRouteMap_Insert(FP2PRelayRouteMap* Map, QWORD Key, const sockaddr_in& Value);

// ---- free-function forms of fp2psocket members (names ours) ----------------------------------------------------------------
// 0x111D82D0  FP2PPingManager::AddPingClient (this = socket + 0x50). 0x111D8990 (P2PSocket_AddPingClient) forwards here.
void  FP2PPingManager_AddPingClient(FP2PPingManager* Manager, INT Key, INT OuternalIP, WORD OuternalPort, INT InternalIP, WORD InternalPort,
                                    INT bCanListener, BYTE PingType, INT bIsMyInfo);
// 0x111D8480  FP2PSocket::initState
void  FP2PSocket_InitState(FP2PSocket* Socket);
// 0x111D8540  FP2PSocket vtable slot 10 (+40) = FSocket::RecvFrom (the exe's FSocket vtable for this class: slot 8 SendTo, slot 10 RecvFrom)
UBOOL FP2PSocket_RecvFrom(FP2PSocket* Socket, BYTE* Data, INT BufferSize, INT& BytesRead, FInternetIpAddr& Source);
// 0x111D1BF0  getsockopt(SO_TYPE) == ExpectedType, with the exe's log line and error whitelist
UBOOL P2PSocket_IsSocketOfType(SOCKET Socket, INT ExpectedType);
// 0x111D1EC0 / 0x111D1F10  linear search of the relay-server table for an address (names ours)
UBOOL FUDPSocketHelper_HasRelayServer(const FUDPSocketHelper* Helper, const sockaddr_in* Address);
UBOOL FUDPSocketHelper_HasRelayServerAddr(const FUDPSocketHelper* Helper, DWORD Address, WORD HostPort);
// 0x111D8AB0  P2PSocketManager::initSocket; ClientTcpLink_11 calls it as HuxleyP2PState_InitSocket (void), ClientTcpLink_12 as
//             P2PSocketManager_InitSocket (UBOOL); both are defined in the .cpp
UBOOL P2PSocketManager_InitSocket(FHuxleyP2PSharedState* State);
void  HuxleyP2PState_InitSocket(FHuxleyP2PSharedState* State);
// 0x111D8990  (ClientTcpLink_12.types.h declares it with these exact types)
void  P2PSocket_AddPingClient(FSocket* Socket, INT nKey, INT nOuternalIP, WORD wOuternalPort, INT nInternalIP, WORD wInternalPort,
                              BYTE byCanListener, INT nPingType, INT bIsMyInfo);
// 0x111D9F90 / 0x111D9FA0  FP2PPingClient field setters (+0x30 / +0x34); no callers (inlined everywhere), owner is a guess
INT   FP2PPingClient_SetLastSendTick(FP2PPingClient* Client, INT Tick);
INT   FP2PPingClient_SetRelayPingsLeft(FP2PPingClient* Client, INT Count);

// ---- item routines of the 0x114254xx-0x11425Dxx range (outside the slice; names from ClientTcpLink_06.cpp where they exist) -------
UBOOL Huxley_IsRepairable(const FGenericItem* pItem);                                         // 0x11425AE0
void  Huxley_ConvertGeneric2Armor(const FGenericItem* pGeneric, FItemArmor* pArmor);          // 0x11425800
void  Huxley_ConvertArmor2Generic(const FItemArmor* pArmor, FGenericItem* pGeneric);          // 0x11425880
UBOOL Huxley_UpdateItem(const FGenericItem* pItem, FPlayerItem2* pData);                      // 0x11116400
UBOOL Huxley_AddItem(const FGenericItem* pItem, FPlayerItem2* pData);                         // 0x11116470
void  Huxley_ConvertGeneric2Weapon(const FGenericItem* pGeneric, FItemWeapon* pWeapon);       // 0x11425740 (name ours)
void  Huxley_ConvertWeapon2Generic(const FItemWeapon* pWeapon, FGenericItem* pGeneric);       // 0x114257A0 (name ours)
INT   Huxley_GetItemDurability(const FGenericItem* pItem);                                    // 0x11425CE0 (name ours)
void  Huxley_Generic2Goods(const FGenericItem* pGeneric, FItemGoods* pGoods);                 // 0x11425900 (name ours; Goods.nAmount = Generic.nGeneral1)
void  Huxley_Goods2Generic(const FItemGoods* pGoods, FGenericItem* pGeneric);                 // 0x11425950 (name ours)

// 0x111D9410  index of the first cell of inventory bInventory that holds nItemID with nGeneral1 (= amount - 1) < nMaxAmountField,
//             -1 when none; if pOutGoods is given the cell is also converted into it (name ours)
INT   ItemSystemHelper_FindGoodsStack(FPlayerItem2* pStore, BYTE bInventory, INT nItemID, INT nMaxAmountField, FItemGoods* pOutGoods);
// 0x111D9490  stack nAmount goods into an existing stack (room left up to nMaxAcc) or a new cell; returns the cell or -1
//             (HuxleyMisc_01.cpp calls it under exactly this name)
INT   ItemSystemHelper_AddGoods(FPlayerItem2* pStore, BYTE bInventory, INT nItemID, INT nAmount, INT nMaxAcc);
// 0x111D9310  builds {nItemID, nCount = 10, bInventoryIndex, bInventoryCell} and inserts it into pStore (no callers; name ours)
INT   HuxleyItem_AddDefaultItem(BYTE bInventory, BYTE bCell, INT nItemID, FPlayerItem2* pStore);

#endif
