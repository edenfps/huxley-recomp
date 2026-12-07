// HuxleySubsystem_03.types.h - globals shared by huxleysubsystem.cpp slice 03 (functions idx 233-260).
// To be merged with the other HuxleySubsystem_NN.types.h headers later.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyTcpLink.h"

#ifndef RECOMP_TYPE_HuxleySubsystem03
#define RECOMP_TYPE_HuxleySubsystem03

// 0x123F0F48 (IDB name g_lpServerTcpLink): the CServerTcpLink a listen/dedicated server holds. The exe only calls vtable
// slot 4 (Send) on it here, so it is typed as the base class that declares Send. 64BIT: pointer.
#ifndef RECOMP_G_LPSERVERTCPLINK
#define RECOMP_G_LPSERVERTCPLINK
extern FHuxleyTcpLink* g_lpServerTcpLink;                   // 0x123F0F48
#endif

// 0x1239A7A0 (unnamed in the IDB, dword_1239A7A0): "the active game link". HuxleyEngine (0x111A45A0, 0x111A4B76) resets it
// to 0 every tick, then sets it to g_lpClientTcpLink when WorldInfo NetMode (+0x330) == 2 (client) or to g_lpServerTcpLink
// when NetMode == 1 (listen server), and calls its vtable slot 27 (+0x6C). Name is ours. 64BIT: pointer.
#ifndef RECOMP_G_LPACTIVETCPLINK
#define RECOMP_G_LPACTIVETCPLINK
extern FHuxleyTcpLink* g_lpActiveTcpLink;                   // 0x1239A7A0
#endif

// 0x111164F0  clear (byInven, byCell) in the item store when occupied (defined in ClientTcpLink_05.cpp).
UBOOL ItemStore_Remove(FPlayerItem2* pStore, BYTE byInven, BYTE byCell);

#endif
