// ClientTcpLink_12.types.h - C++-only helper types and prototypes for clienttcplink.cpp slice 12 (idx 744-777).
// Merge into HuxleyNativeOnly.h later. Offsets are the 32-bit retail ones.
//
// The P2P handlers in this slice talk to FP2PSocket (fp2psocket.cpp, a different file of the exe, reachable through
// FHuxleyP2PSharedState::ReservedSocket, "m_pFP2PSocket" in the exe's log strings) and to its sub-objects. Those classes
// are not reconstructed yet, so the calls are declared here as free functions whose FIRST argument is the exe's `this`
// (all of them are __thiscall in the exe). The function names are ours, taken from the exe's log strings where there is one.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"

#ifndef RECOMP_TYPE_ClientTcpLink12
#define RECOMP_TYPE_ClientTcpLink12

// ---- elements of the NAT-test list (36 bytes) -------------------------------------------------------------------
// Built inline by OnNATTest: two sockaddr_in around an INT. This is the 36-byte struct whose converting constructor is
// 0x11113F70 (slice 04 notes) and whose TArray operator= are 0x111D3080 / 0x111D47A0. Family fields are forced to AF_INET.
#ifndef RECOMP_TYPE_FP2PNatTestPeer
#define RECOMP_TYPE_FP2PNatTestPeer
struct FP2PNatTestPeer
{
	sockaddr_in Address;     // +0x00  AF_INET, sin_port = htons(wire port), sin_addr = wire address as-is
	INT         Flag;        // +0x10  always 1 here
	sockaddr_in Local;       // +0x14  AF_INET, port 0, address 0 (filled in later by the socket code)
};
#endif

// ---- accessors for FP2PSocket fields the handlers touch (offsets are 32-bit exe offsets; 64BIT: all of them move) ----
// +0x018  the "test hole pack" queue object (this of 0x111D54E0 / 0x111D5FA0)
inline void* P2PSocket_HolePackQueue(FSocket* Socket) { return (BYTE*)Socket + 0x18; }
// +0x108  P2P flag, set to 1 by OnPeerAddrList (already declared as HuxleySocketP2PFlag in HuxleyNativeOnly.h)
// +0x110  "MyRelayState": 1 when the hole punch failed and the relay is used (HoleResult.Result == 0), logged as MyRelayState
inline INT&   P2PSocket_MyRelayState(FSocket* Socket) { return *(INT*)((BYTE*)Socket + 0x110); }
// +0x134  the relay sockaddr_in that 0x111D2B40 copies into the socket's connect target
inline sockaddr_in* P2PSocket_RelaySockAddr(FSocket* Socket) { return (sockaddr_in*)((BYTE*)Socket + 0x134); }
// FHuxleyP2PSharedState (= "P2PSocketManager"): the dword at +0x0C is nonzero once the NAT type check succeeded
inline INT&   P2PState_NATTypeChecked(FHuxleyP2PSharedState* State) { return *(INT*)((BYTE*)State + 0x0C); }

// ---- fp2psocket.cpp members (names are ours; the thiscall `this` is the first argument) ----
// 0x111D2030  FP2PSocket::SuspendRecvThread(INT bSuspend) - logs "[P2P] SuspendRecvThread( %d)" (via the exe's name table), clears [+0x144]
void  P2PSocket_SuspendRecvThread(FSocket* Socket, INT bSuspend);
// 0x111D2B40  copies the sockaddr_in into the socket's relay target (+0x100 IP host order, +0x104 port, +0xBC/0xC8 text, via ntohl/ntohs/inet_ntoa)
void  P2PSocket_SetRelayTarget(FSocket* Socket, const sockaddr_in* pRelayAddr);
// 0x111D5860  clears the PingClient list at +0x50 (two calls 0x111D5660, 0x111D2AE0)
void  P2PSocket_ClearPingClients(FSocket* Socket);
// 0x111D62B0  FP2PSocket::DeletePingClient(INT Key) -> 0x111D6130 on this+0x50 ("Deleted PingClient< Key:%d>" / "Not found PingClient<...>")
void  P2PSocket_DeletePingClient(FSocket* Socket, INT nKey);
// 0x111D8990  FP2PSocket::AddPingClient -> 0x111D82D0 on this+0x50 ("Added PingClient< Key:%d, OuternalAddr:%s, InternalAddr:%s, CanListener:%d, PingType:%d, IsMyInfo:%d>")
void  P2PSocket_AddPingClient(FSocket* Socket, INT nKey, INT nOuternalIP, WORD wOuternalPort, INT nInternalIP, WORD wInternalPort,
                              BYTE byCanListener, INT nPingType, INT bIsMyInfo);
// 0x111D7070  runs a NAT test over the peer list: sends op155 "bdwdw" when a result is ready, else re-arms the retry timer (+0x44 tick, +0x48 = 50, +0x4C = 100)
void  P2PSocket_RunNatTest(FSocket* Socket, TArray<FP2PNatTestPeer>* pPeers);
// 0x111CF8F0  stores the host's relay endpoint: [+0x120] = HostPID, [+0x128] = address (as received), [+0x126] = port WORD (as received)
void  P2PSocket_SetHostRelay(FSocket* Socket, INT nHostPID, INT nAddress, WORD wPort);

// ---- sub-object at FP2PSocket + 0x18 (this of 0x111D54E0 / 0x111D5FA0) ----
// 0x111D54E0  frees every pending test hole pack (locks the list at +0x0C, GMalloc->Free each node)
void  P2PHolePackQueue_Clear(void* pQueue);
// 0x111D5FA0  "[P2P] AddTestHolePack. (Key:%d)": queues a pair of endpoints. Both sockaddr_in are passed BY VALUE (4 dwords each).
void  P2PHolePackQueue_AddTestHolePack(void* pQueue, sockaddr_in Public, sockaddr_in Peer, INT nParamA, INT nParamB);

// ---- P2PSocketManager (the shared state) ----
// 0x111D8AB0  P2PSocketManager::initSocket() - reads [URL]Port from the engine ini, creates the FP2PSocket (328 bytes) in +0x5C; returns 1
UBOOL P2PSocketManager_InitSocket(FHuxleyP2PSharedState* State);

// 0x111C1620  free function (ecx = subsystem is set by OnNATTest but ignored): GWorld->GetWorldInfo(); then 0x10B74E40()
void  HuxleyOnOwnerStartPrepare();

#endif
