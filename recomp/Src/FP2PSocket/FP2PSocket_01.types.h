// FP2PSocket_01.types.h - C++-only types for fp2psocket.cpp slice 01 (idx 1-58, 0x111D1F70 - 0x111D4140).
// Merge into HuxleyNativeOnly.h later. Offsets are the 32-bit retail ones (64BIT: every pointer/SOCKET/CRITICAL_SECTION
// member moves).
//
// What the 328-byte "FP2PSocket" turned out to be (evidence in FP2PSocket_01.NOTES.md section 3):
//   * 0x111D8AB0 P2PSocketManager::initSocket allocates 328 bytes and runs FP2PSocket's constructor 0x111D89A0(this, SOCKET, 1).
//   * The manager (FHuxleyP2PSharedState, 100 bytes, singleton 0x11121C30) is a C++ subclass of "UDPSocketHelper" (log strings
//     "UDPSocketHelper::createSocket", "::SendUDP", "::RelayClientPing", "::_GetNetworkInfo"): the helper owns the UDP SOCKET
//     (+0x00), the bind port, the NAT type, the relay-server table and two critical sections; the manager adds the FP2PSocket*
//     (+0x5C) and one more dword (+0x60).
//   * FP2PSocket itself is the peer-state / receive-thread object: it keeps a copy of the socket handle at +0x08.
// Other slices (02, 03) that need the same types must guard them with the same RECOMP_TYPE_<Name> macros.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

// ---- one entry of the UDPSocketHelper relay-server table (36 bytes) ---------------------------------------------------
// Same 36-byte shape as FP2PNatTestPeer (ClientTcpLink_12.types.h): two sockaddr_in around an INT.
//   +0x00 Address   the relay server (sin_port network order, sin_addr as received from the server)
//   +0x10 Mask      bit mask matched against the `Mask` argument of SendToRelayServers (0x111D3F60): entries whose Mask & arg == 0 are skipped
//   +0x14 Public    the address the relay server saw us at (filled by the NAT-test receive path); entry [0] is reported by _GetNetworkInfo
#ifndef RECOMP_TYPE_FP2PRelayServer
#define RECOMP_TYPE_FP2PRelayServer
struct FP2PRelayServer
{
	sockaddr_in Address;     // +0x00
	INT         Mask;        // +0x10
	sockaddr_in Public;      // +0x14
};
#endif

// ---- MSVC9 std::list header as the exe lays it out (checked iterators: proxy first) -----------------------------------
//   +0 _Myproxy   +4 _Myhead (sentinel node: Next, Prev)   +8 _Mysize
// Clear() is the std::list<T>::clear instantiation 0x111D2190 / 0x111D21E0 (two identical copies, one per element type).
#ifndef RECOMP_TYPE_FP2PStdList
#define RECOMP_TYPE_FP2PStdList
struct FP2PStdListNode
{
	FP2PStdListNode* Next;   // +0x00
	FP2PStdListNode* Prev;   // +0x04
	// element follows at +0x08
};
struct FP2PStdList
{
	void*            Proxy;  // +0x00  64BIT
	FP2PStdListNode* Head;   // +0x04  sentinel
	INT              Size;   // +0x08

	void Clear();            // 0x111D2190 / 0x111D21E0 (generated std::list::clear; written out because FP2PPingClientList::ClearLists needs it)
};
#endif

// ---- the PingClient container at FP2PSocket+0x50 (108 bytes, only its head is known here) ------------------------------
// Lock at +0x28 is what HuxleyP2PSocket_LockPingList (0x111D0B70) enters. Slices 02/03 know the rest (maps at +0x30...).
#ifndef RECOMP_TYPE_FP2PPingClientList
#define RECOMP_TYPE_FP2PPingClientList
class FP2PPingClientList
{
public:
	BYTE             Unknown00[12];    // +0x00
	FP2PStdList      ListA;            // +0x0C
	FP2PStdList      ListB;            // +0x18
	FCriticalSection Lock;             // +0x24 (vtable) / +0x28 (CRITICAL_SECTION)
	BYTE             Unknown40[0x2C];  // +0x40 .. +0x6C  (not touched by slice 01)

	void ClearLists();                 // 0x111D2AE0
};
#endif

// ---- UDPSocketHelper (92 bytes) -----------------------------------------------------------------------------------------
// Constructor 0x111D1CF0 (and 0x111D1D70 TryCreateSocket, 0x111D1BF0 socket-valid check) sit in the unattributed gap in front of
// the fp2psocket.c range; only declared here.
#ifndef RECOMP_TYPE_FUDPSocketHelper
#define RECOMP_TYPE_FUDPSocketHelper
class FUDPSocketHelper
{
public:
	SOCKET                  hSocket;        // +0x00  INVALID_SOCKET (-1) until createSocket
	WORD                    Port;           // +0x04  bind port actually used (createSocket increments it until bind works)
	WORD                    Pad06;          // +0x06
	DWORD                   LocalIP;        // +0x08  raw dword written by FSocketSubsystemWindows::GetLocalHostAddr (network order)
	INT                     NATType;        // +0x0C  0 = unknown; 1..3 = result of the NAT type check (op127 flow); read as "NATTypeChecked"
	TArray<FP2PRelayServer> RelayServers;   // +0x10 Data / +0x14 Num / +0x18 Max
	INT                     Unknown1C;      // +0x1C  zeroed by the constructor
	INT                     Unknown20;      // +0x20  zeroed by the constructor
	FCriticalSection        SendLock;       // +0x24 (vtable) / +0x28 (CRITICAL_SECTION): serialises sendto
	FCriticalSection        RelayLock;      // +0x40 (vtable) / +0x44 (CRITICAL_SECTION): guards RelayServers

	FUDPSocketHelper();                     // 0x111D1CF0 (not in this slice)
	~FUDPSocketHelper();                    // 0x111D29A0
	UBOOL TryCreateSocket(INT bReuseAddr);  // 0x111D1D70 (not in this slice) log "try to create P2PSocket( Port:%d, ReuseAddr:%d).."

	void  CloseSocketHandle();              // inlined twice in the exe (0x111D29A0, 0x111D2C40)
	void  ClearRelayServers();              // 0x111D2A60 (name ours)
	void  ResetNATInfo();                   // 0x111D2AD0 (name ours)
	void  createSocket(INT InPort);         // 0x111D3860
	INT   SendUDPNoCheckSum(sockaddr_in To, BYTE Type, const ANSICHAR* Format, ...);   // 0x111D3A10 (__cdecl, `this` is the first stack argument)
	INT   SendUDP(sockaddr_in To, BYTE Type, const ANSICHAR* Format, ...);              // 0x111D3C00
	void  RelayClientPing(INT Index, const sockaddr_in* pDestination, const void* pData12);   // 0x111D3DF0
	void  SendToRelayServers(INT Mask, BYTE Type, const ANSICHAR* Format, ...);         // 0x111D3F60 (name ours; log "SendUDP to RelayServer")
	UBOOL _GetNetworkInfo(BYTE* pNATType, DWORD* pPublicIP, WORD* pPublicPort, DWORD* pLocalIP, WORD* pLocalPort);   // 0x111D4140
};
#endif

// ---- FP2PSocket (328 bytes) ---------------------------------------------------------------------------------------------
// Slice 01 owns Resume/SuspendRecvThread and SetRelayTarget; the receive thread, hole-pack queue and PingClient code are slices
// 02/03. Members with ?? are inferred from a single use.
#ifndef RECOMP_TYPE_FP2PSocket
#define RECOMP_TYPE_FP2PSocket
class FP2PSocket
{
public:
	INT         Unknown00;             // +0x00
	INT         Unknown04;             // +0x04
	SOCKET      hSocket;               // +0x08  copy of the manager's socket; the manager sets it to -1 on CloseSocket
	HANDLE      hThreadA;              // +0x0C  ?? waited on and closed by StopRecvThread (0x111CF8A0)
	HANDLE      hThreadB;              // +0x10  ?? same
	INT         bThreadsRunning;       // +0x14  ?? StopRecvThread clears it before waiting
	BYTE        HolePackQueue[0x38];   // +0x18  hole-pack queue: Lock +0x0C, sentinel ptr +0x04, count +0x28 (relative to the queue; 0x111D54E0 / 0x111D5FA0)
	BYTE        PingClients[0x6C];     // +0x50  FP2PPingClientList
	FString     RelayAddrText;         // +0xBC  dotted text of RelayIP, written by SetRelayTarget
	INT         RelayPortCopy;         // +0xC8  copy of RelayPort, written by SetRelayTarget
	BYTE        Unknown0CC[0x34];      // +0xCC .. +0x100
	INT         RelayIP;               // +0x100 relay IP, HOST byte order (ntohl of the sockaddr)
	INT         RelayPort;             // +0x104 relay port, host byte order
	INT         P2PFlag;               // +0x108 HuxleySocketP2PFlag (set to 1 by OnPeerAddrList)
	INT         Unknown10C;            // +0x10C
	INT         MyRelayState;          // +0x110 1 when the hole punch failed and the relay is used (P2PSocket_MyRelayState)
	BYTE        RelayMap[12];          // +0x114 std::map header (proxy, head, size); cleared by 0x111D45B0
	INT         HostPID;               // +0x120 (P2PSocket_SetHostRelay)
	WORD        Unknown124;            // +0x124
	WORD        HostPort;              // +0x126 as received
	INT         HostAddr;              // +0x128 as received
	BYTE        Unknown12C[8];         // +0x12C
	sockaddr_in RelaySockAddr;         // +0x134 the relay endpoint (P2PSocket_RelaySockAddr)
	INT         bRecvResumed;          // +0x144 set by ResumeRecvThread, cleared by SuspendRecvThread; the receive loop polls it

	FP2PSocket(SOCKET InSocket, INT bFlag);   // 0x111D89A0 (slice 03)
	void StopRecvThread();                    // 0x111CF8A0 (outside fp2psocket.c range; name ours)
	void ResumeRecvThread(INT bResume);       // 0x111D1F70
	void SuspendRecvThread(INT bSuspend);     // 0x111D2030
	void SetRelayTarget(const sockaddr_in* pRelayAddr);   // 0x111D2B40
};
#endif

// ---- P2PSocketManager (100 bytes) = the object behind FHuxleyP2PSharedState (HuxleyNativeOnly.h) ---------------------------
#ifndef RECOMP_TYPE_FP2PSocketManager
#define RECOMP_TYPE_FP2PSocketManager
class FP2PSocketManager : public FUDPSocketHelper
{
public:
	FP2PSocket* P2PSocket;     // +0x5C  "m_pFP2PSocket"; FHuxleyP2PSharedState::ReservedSocket
	INT         Unknown60;     // +0x60

	FP2PSocketManager();       // 0x111D2C20
	void CloseSocket();        // 0x111D2C40 (ClientTcpLink name HuxleyP2PState_CloseSocket)
};
#endif

// ---- layout checks (32-bit) ---------------------------------------------------------------------------------------------
#ifndef _WIN64
typedef char FP2PRelayServer_Size36[(sizeof(FP2PRelayServer) == 36) ? 1 : -1];
typedef char FUDPSocketHelper_Size92[(sizeof(FUDPSocketHelper) == 92) ? 1 : -1];
typedef char FP2PSocketManager_Size100[(sizeof(FP2PSocketManager) == 100) ? 1 : -1];
typedef char FP2PSocket_Size328[(sizeof(FP2PSocket) == 328) ? 1 : -1];
typedef char FP2PPingClientList_Size108[(sizeof(FP2PPingClientList) == 0x6C) ? 1 : -1];
#endif

// ---- engine / exe functions called from slice 01 --------------------------------------------------------------------------
// 0x10940000 FSocketSubsystemWindows::GetLocalHostAddr(FOutputDevice&, FInternetIpAddr&). In the exe the second argument is
// written as ONE raw dword (the first host address, network order; `*a2 = h_addr_list[0]`), not a 16-byte SOCKADDR_IN, and the
// `this` the caller passes is a stack object (unused). The reference FInternetIpAddr is a SOCKADDR_IN, so it is declared here.
extern UBOOL FSocketSubsystemWindows_GetLocalHostAddr(FOutputDevice& Out, DWORD* pHostAddr);

// 0x123A2BF8: the global the exe tests in front of its [P2P] log lines (set to 1 by the level-check commandlet; HuxleyGame_21).

// Names other modules already call (kept): ClientTcpLink_04 / _11 / _12 / _14 / _16.
FHuxleyP2PSharedState* ConstructHuxleyP2PSharedState(void* Memory);     // 0x111D2C20
void HuxleyP2PState_CloseSocket(FHuxleyP2PSharedState* State);          // 0x111D2C40
void HuxleyP2PSocket_ResumeRecvThread(FSocket* Socket, INT bResume);    // 0x111D1F70
void FP2PSocket_SuspendRecvThread(FSocket* pSocket, INT bSuspend);      // 0x111D2030 (ClientTcpLink_14 name; ClientTcpLink_12 name is P2PSocket_SuspendRecvThread)
