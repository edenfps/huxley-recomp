// FP2PSocket_03.types.h - C++-only types for fp2psocket.cpp slice 03 (idx 103-130, 0x111D6230 - 0x111D8170).
// Offsets are the 32-bit retail ones. 64BIT: every pointer, vtable, SOCKET, HANDLE, CRITICAL_SECTION and std container
// below changes size; the P2P wire format does not.
//
// Merge into HuxleyNativeOnly.h later. Slices 01/02 of the same file declare the same classes: every type here is wrapped in
// RECOMP_TYPE_<Name> so the integrator can keep one copy; field names are in FP2PSocket_03.NOTES.md with their evidence.
//
// The MSVC8 std containers of the exe are 12 bytes each: {_Myproxy (checked-iterator proxy), _Myhead, _Mysize}.
//   std::list<T>    node = {_Next, _Prev, value}
//   std::map<K,V>   node = {_Left, _Parent, _Right, pair<K,V>, _Color(+20 for the ping map), _Isnil(+21)}; head's _Left = begin()
// Their member functions are compiler instantiations (generated, listed in NOTES); they are only DECLARED here.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "../ClientTcpLink/ClientTcpLink_12.types.h"
#include "FP2PSocket_01.types.h"   // FUDPSocketHelper / FP2PSocketManager / FP2PSocket / FP2PRelayServer (slice 01 owns them)

#ifndef RECOMP_TYPE_FP2PSocket03
#define RECOMP_TYPE_FP2PSocket03

// The shared state is FP2PSocketManager (slice 01, = FHuxleyP2PSharedState). Accessors for the fields this slice uses under the
// names slice 01 gave them: hSocket +0x00, RelayServers +0x10/+0x14, Unknown20 (+0x20) = tick of the last type-154 keep-alive,
// SendLock +0x24, RelayLock +0x40, P2PSocket +0x5C, Unknown60 (+0x60) = tick of the last SendPacket.
inline FP2PSocketManager* P2PManager() { return (FP2PSocketManager*)GetHuxleyP2PSharedState(); }
inline DWORD& P2PManager_LastKeepAliveTick(FP2PSocketManager* M) { return (DWORD&)M->Unknown20; }
inline DWORD& P2PManager_LastPingTick(FP2PSocketManager* M)      { return (DWORD&)M->Unknown60; }

// ---- ping bookkeeping ---------------------------------------------------------------------------------------------------
// One entry per peer that is pinged (created by AddPingClient 0x111D82D0 / P2PSocket_AddPingClient). Allocated 56 bytes.
#ifndef RECOMP_TYPE_FP2PPingClient
#define RECOMP_TYPE_FP2PPingClient
struct FP2PPingClient
{
	INT         Key;              // +0x00  peer id used on the wire
	sockaddr_in OuternalAddress;  // +0x04  public endpoint (logs spell it "OuternalAddr")
	sockaddr_in InternalAddress;  // +0x14  LAN endpoint
	INT         bCanListener;     // +0x24  0 = this peer is not pinged ("Skip send ping", op194 reports grade 4)
	BYTE        PingType;         // +0x28  0/1 -> report to the account server (op194), 2/3 -> local list, other -> logged
	BYTE        Pad29[3];
	INT         bIsMyInfo;        // +0x2C  logged only
	DWORD       LastSendTick;     // +0x30  set by SendClientPing
	INT         RelayPingsLeft;   // +0x34  >0: SendClientPing also sends a relayed (type 188) ping; SendPacket decrements it, an ack zeroes it
};
#endif

// What is sent on the wire for a client ping, UDP, NO packet header, 12 bytes (SendClientPing / ProcessUDPClientPing).
#ifndef RECOMP_TYPE_FP2PPingPacket
#define RECOMP_TYPE_FP2PPingPacket
#pragma pack(push, 1)
struct FP2PPingPacket
{
	BYTE  Ack;        // +0  0 = request, 1 = answer (the receiver flips it to 1 and echoes the 12 bytes back to the sender)
	INT   Key;        // +1  FP2PPingClient::Key
	BYTE  AddrSeq;    // +5  1 = sent to the public address, 2 = sent to the LAN address
	BYTE  PingType;   // +6
	DWORD Tick;       // +7  GetTickCount() of the sender; the answer gives the round trip
	BYTE  Marker;     // +11 always 4
};
#pragma pack(pop)
#endif

// Running average of ping grades per key (a list node value). 0x111D1B80 adds one grade.
#ifndef RECOMP_TYPE_FP2PPingInfo
#define RECOMP_TYPE_FP2PPingInfo
struct FP2PPingInfo
{
	INT Key;          // +0x00 (node +0x08)
	INT PingSum;      // +0x04
	INT PingCount;    // +0x08
	void AddPingGrade(INT PingGrade);   // 0x111D1B80 (slice 02). Grades above 3 restart the average (Sum = Grade, Count = 1)
};
struct FP2PPingInfoNode
{
	FP2PPingInfoNode* Next;
	FP2PPingInfoNode* Prev;
	FP2PPingInfo      Value;
};
struct FP2PPingInfoList            // std::list<FP2PPingInfo>
{
	DWORD             Proxy;       // +0x00
	FP2PPingInfoNode* Head;        // +0x04  sentinel
	INT               Size;        // +0x08
	FP2PPingInfoList();            // 0x111D3170 allocates the sentinel (generated)
	~FP2PPingInfoList();           // generated: clear + free the sentinel
	// 0x111D7720 (out-of-line copy) / inlined by UpdatePing: swaps Head and Size, NOT Proxy.
	void Swap(FP2PPingInfoList& Other) { Exchange(Head, Other.Head); Exchange(Size, Other.Size); }
};
#endif

#ifndef RECOMP_TYPE_FP2PPingClientMap
#define RECOMP_TYPE_FP2PPingClientMap
struct FP2PPingClientMapNode
{
	FP2PPingClientMapNode* Left;     // +0x00
	FP2PPingClientMapNode* Parent;   // +0x04
	FP2PPingClientMapNode* Right;    // +0x08
	INT                    Key;      // +0x0C
	FP2PPingClient*        Value;    // +0x10
	BYTE                   Color;    // +0x14
	BYTE                   IsNil;    // +0x15
};
struct FP2PPingClientMap           // std::map<INT, FP2PPingClient*>
{
	DWORD                  Proxy;    // +0x00
	FP2PPingClientMapNode* Head;     // +0x04
	INT                    Size;     // +0x08
	FP2PPingClientMap();             // 0x111D3430 node alloc (generated)
	~FP2PPingClientMap();            // 0x111D5BB0 (generated)
	FP2PPingClientMapNode* Begin() { return Head->Left; }
	FP2PPingClientMapNode* Find(INT Key);                           // 0x111D5980 lower_bound based; returns Head when absent (generated)
	static FP2PPingClientMapNode* Next(FP2PPingClientMapNode* N);   // 0x111CFF50 iterator ++ (generated)
};
#endif

// The sub-object at FP2PSocket + 0x50 (96 bytes). Log strings call it SendICMPPingPacketManager ("m_pFP2PSocket is NULL!!!").
// Ping interval: P2PSocketManager::Poll -> SendPacket every 1000 ms, UpdatePing every Poll.
#ifndef RECOMP_TYPE_FP2PPingManager
#define RECOMP_TYPE_FP2PPingManager
class FP2PSocket;
struct FP2PPingManager
{
	FP2PPingClientMap PingClients;        // +0x00  key -> client
	FP2PPingInfoList  SinglePingInfos;    // +0x0C  ping grades since the last UpdatePing (ping type 0/1 owner pings, op 'OwnerPingTime')
	FP2PPingInfoList  MultiplePingInfos;  // +0x18  ping type 2/3 grades, flushed every 3000 ms
	FCriticalSection  PingLock;           // +0x24  vtable +0x24, CRITICAL_SECTION +0x28 (LockPingList/UnlockPingList in ClientTcpLink_11)
	FCriticalSection  ClientsLock;        // +0x40  vtable +0x40, CRITICAL_SECTION +0x44; guards PingClients
	DWORD             LastMultiplePingTick; // +0x5C

	FP2PPingManager();                    // 0x111D6A20 (member ctors generated, then LastMultiplePingTick = 0)
	~FP2PPingManager();                   // 0x111D6380
	FP2PPingClient* GetPingClient(INT Key);                         // 0x111D6230
	void DeletePingClient(INT Key);                                 // 0x111D6130 (slice 02)
	void Clear();                                                   // 0x111D5660 (slice 02)
	void AddSinglePingTimeNoLock(INT Key, INT PingGrade);           // 0x111D6AE0
	void AddMultiplePingTime(INT Key, INT PingGrade);               // 0x111D6B00
	void AddSinglePingTime(INT Key, INT PingGrade);                 // 0x111D7B60
	static void UpdatePingInfo(FP2PPingInfoList* List, INT Key, INT PingGrade);   // 0x111D6460
	static void SendClientPing(FP2PPingClient* Client);             // 0x111D7220
	void SendPacket();                                              // 0x111D7770
	void UpdatePing();                                              // 0x111D7BD0
};
#endif

// ---- hole punching ------------------------------------------------------------------------------------------------------
#ifndef RECOMP_TYPE_FP2PHolePack
#define RECOMP_TYPE_FP2PHolePack
struct FP2PHolePack            // 48 bytes, built by 0x111D08D0
{
	INT         Key;           // +0x00
	DWORD       LastSendTick;  // +0x04
	sockaddr_in PublicAddress; // +0x08  (port +0x0A, address +0x0C)
	sockaddr_in PeerAddress;   // +0x18  (port +0x1A, address +0x1C)
	INT         PacketsLeft;   // +0x28  <1 = timed out
	DWORD       IntervalMs;    // +0x2C
};
struct FP2PHolePackNode { FP2PHolePackNode* Next; FP2PHolePackNode* Prev; FP2PHolePack* Value; };
#endif

// The sub-object at FP2PSocket + 0x18 (56 bytes): the test-hole-pack queue AND the NAT-test resend timer.
#ifndef RECOMP_TYPE_FP2PHolePackQueue
#define RECOMP_TYPE_FP2PHolePackQueue
struct FP2PHolePackQueue
{
	DWORD             Proxy;         // +0x00
	FP2PHolePackNode* Head;          // +0x04  std::list<FP2PHolePack*>
	INT               Size;          // +0x08
	FCriticalSection  Lock;          // +0x0C  vtable +0x0C, CRITICAL_SECTION +0x10
	INT               NextKey;       // +0x28  incremented by AddTestHolePack, logged as Key
	DWORD             NatTestTick;   // +0x2C  RunNatTest: time of the last type-153 send / of the arming
	INT               NatTestLeft;   // +0x30  RunNatTest arms 50; the send thread sends a type-153 packet and decrements while >0; a type-126 reply clears it
	DWORD             NatTestIntervalMs; // +0x34  RunNatTest arms 100
	void SendTestHolePunchingPackets();                        // 0x111D67C0
	void DeleteTestHolePack(INT Key);                          // 0x111D5580 (slice 02)
};
#endif

// ---- the socket -------------------------------------------------------------------------------------------------------
// FP2PSocket is slice 01's class (328 bytes). This slice's members live in the sub-objects at +0x18 (FP2PHolePackQueue, they
// declare it as BYTE HolePackQueue[0x38]) and +0x50 (FP2PPingManager, 0x60 bytes; they declare BYTE PingClients[0x6C] which also
// covers an FString at +0xB0). Member functions of FP2PSocket written here are FREE functions taking the socket first; NOTES lists
// them as the declarations the integrator should add to the class.
inline FP2PHolePackQueue& P2PSocket_HolePacks(FP2PSocket* S)  { return *(FP2PHolePackQueue*)S->HolePackQueue; }
inline FP2PPingManager&   P2PSocket_PingManager(FP2PSocket* S) { return *(FP2PPingManager*)S->PingClients; }
#ifndef _WIN64
typedef char FP2PPingManager_Size96[(sizeof(FP2PPingManager) == 0x60) ? 1 : -1];
typedef char FP2PHolePackQueue_Size56[(sizeof(FP2PHolePackQueue) == 0x38) ? 1 : -1];
#endif

// The relay map node as SendTo reads it (key = {port widened to INT, address}); layout guessed from the offsets SendTo uses.
#ifndef RECOMP_TYPE_FP2PRelayMapNode
#define RECOMP_TYPE_FP2PRelayMapNode
struct FP2PRelayMapNode
{
	void*       Left;           // +0x00
	void*       Parent;         // +0x04
	void*       Right;          // +0x08
	INT         KeyPort;        // +0x0C
	DWORD       KeyAddress;     // +0x10
	INT         Unknown14;      // +0x14
	sockaddr_in Destination;    // +0x18  SendTo uses port (+0x1A) and address (+0x1C)
};
#endif

// ---- functions of other slices / files called here (names are ours) -------------------------------------------------------
// 0x111D0A50  __thiscall on the manager: lock +0x28 (SendLock), sendto(socket, Buf, Len, 0, To, 16), unlock. Returns sendto()'s result.
INT   P2PManager_SendRaw(FP2PSocketManager* Manager, const char* Buf, INT Len, const sockaddr* To);
// 0x111D5CD0  "UDPSocketHelper::UpdateRemoteAddr" (slice 02): `From` must be a relay server; stores my public address, then 0x111D5310
UBOOL P2PManager_UpdateRemoteAddr(FP2PSocketManager* Manager, const sockaddr_in* From, INT Address, WORD Port);
// 0x111D5250  (slice 02) locks +0x40, 0x111D4140 (_GetNetworkInfo) for the result, else clears the NAT test state and stores *pPeers
UBOOL P2PManager_GetNatTestResult(FP2PSocketManager* Manager, TArray<FP2PNatTestPeer>* pPeers, BYTE* pNatType, INT* pPublicAddr,
                                  WORD* pPublicPort, INT* pLocalAddr, WORD* pLocalPort);
// 0x111D4260  UDPSocketHelper::SendP2PNetworkAddresses (ClientTcpLink_13.cpp: HuxleySendP2PNetworkAddresses)
void  HuxleySendP2PNetworkAddresses(FHuxleyP2PSharedState* pSharedState);
// 0x111D5230  recv thread entry (stdcall, one argument)
DWORD WINAPI P2PSocketRecvThreadEntry(void* pSocket);
// 0x111D5B10  std::map<{port, address}, FP2PRelayMapNode> find on socket+0x114; NULL when absent
FP2PRelayMapNode* P2PSocket_FindRelayPeer(void* pRelayMap, const void* pKey);
// 0x111D5750 (slice 02)
void  P2PSocket_RecvTestACKHolePunchingPacket(FP2PSocket* Socket, const BYTE* Packet, const sockaddr_in* From);

#endif
