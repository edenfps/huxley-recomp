// FP2PSocket_02.cpp - fp2psocket.cpp reconstruction, slice 02 (idx 59-102, 0x111D4260 - 0x111D6130, fp2psocket.c lines 1839-3620).
// 44 functions. Hand-written source: 16 (SendP2PNetworkAddresses, the receive thread, UpdateNATType, UpdateRemoteAddr, the
// test-hole-pack queue, PingClient delete/clear, RecvTestACKHolePunchingPacket, NAT-test start, relay route clear).
// The other 28 are MSVC10 std::list / std::map instantiations and iterator helpers (generated; listed in the NOTES, the few the
// code above needs are written once as templates in FP2PSocket_02.types.h).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "FP2PSocket_02.types.h"

// "%s" arguments of the log lines: the exe turns a sockaddr_in into text with FInternetIpAddr::ToString(TRUE) (0x10944550).
static FString P2PAddrText(const sockaddr_in& Address)
{
	FInternetIpAddr Ip;
	Ip.SetIp(Address.sin_addr);
	Ip.SetPort(ntohs(Address.sin_port));	// sin_port ends up as the raw WORD
	return Ip.ToString(TRUE);
}

/*-----------------------------------------------------------------------------
	UDPSocketHelper (the manager singleton): relay table, NAT type, opcode 196 / 155 senders
-----------------------------------------------------------------------------*/

// 0x111D4260  UDPSocketHelper::SendP2PNetworkAddresses  (this = the manager; no arguments)
// Reports the relay table to the account server: client opcode 196 "bm" = count BYTE, then count 12-byte records
// {relay IP, relay port (host order), my IP as that relay saw it, my port (host order)}. Only runs once per latch: the dword at
// +0x1C is exchanged with 1 and the packet is only built when it was 0 (0x111CF870 clears it again). Requires NATType != 0 and a
// logged-in player (eventGetPlayerPID != 0). Game thread only: any other thread logs and then fails the check (the exe's
// check(IsInGameThread()) after the log can only fail, since the first test already said "not the game thread").
// EXE QUIRK: the count is sent as a BYTE and the payload length is BYTE * 12, but the array has `Num` records; > 255 relay servers
// would send a truncated packet (never happens, the table holds a handful).
void HuxleySendP2PNetworkAddresses(FHuxleyP2PSharedState* pSharedState)
{
	FP2PSocketManager* Manager = (FP2PSocketManager*)pSharedState;
	if( !IsInGameThread() )
	{
		GLog->Logf(TEXT("skip to call UDPSocketHelper::SendP2PNetworkAddresses because of the caller isn't the game thread."));
		check(IsInGameThread());	// FP2PSocket.cpp:555
	}
	if( Manager->NATType == 0 )
	{
		return;
	}
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	if( !pSubsystem )
	{
		check(pSubsystem);	// FP2PSocket.cpp:564
		return;
	}
	if( pSubsystem->eventGetPlayerPID() == 0 )
	{
		return;
	}
	if( InterlockedExchange((volatile LONG*)&Manager->Unknown1C, 1) != 0 )
	{
		return;
	}

	FScopeLock ScopeLock(&Manager->RelayLock);
	INT NumServers = Manager->RelayServers.Num();
	if( NumServers <= 0 )
	{
		GLog->Logf(TEXT("%s [P2P] UDPSocketHelper::SendP2PNetworkAddresses, RelayContainer is empty"), appTimestamp());
		return;
	}

	TArray<FP2PNetworkAddrWire> Wire;
	Wire.Add(NumServers);
	for( INT Index = 0; Index < NumServers; Index++ )
	{
		FP2PRelayServer& Server = Manager->RelayServers(Index);
		FP2PNetworkAddrWire& Record = Wire(Index);
		Record.RelayAddress = Server.Address.sin_addr.s_addr;
		Record.RelayPort = ntohs(Server.Address.sin_port);
		Record.MyAddress = P2PRelayMyAddr(Server).sin_addr.s_addr;
		Record.MyPort = ntohs(P2PRelayMyAddr(Server).sin_port);
		// the exe builds MyAddr's text first, the relay's second, then logs relay before MyAddr
		FString MyText = P2PAddrText(P2PRelayMyAddr(Server));
		FString RelayText = P2PAddrText(Server.Address);
		GLog->Logf(TEXT("%s [P2P] P2PNetworkAddr[ %d], Flag=%d, Relay=%s, MyAddr=%s"),
			appTimestamp(), Index, P2PRelayFlags(Server), *RelayText, *MyText);
	}
	BYTE Count = (BYTE)Wire.Num();
	g_lpClientTcpLink->Send(196, "bm", (INT)Count, Wire.GetData(), (INT)(Count * 12));
}

// 0x111D5310  UDPSocketHelper::UpdateNATType (called with the relay lock held)
// Needs >= 2 relay servers. Returns FALSE while any server still has bit 0 of its flag word set (reply not seen yet). Once all
// replied it compares the addresses they saw: all equal -> equal to my local IP ? type 3 "PublicIP" : type 2 "Full Cone";
// different -> type 1 "Not Full Cone". The type is only decided once (NATType == 0); deciding also sends client opcode 155
// "bdwdw" = NATType, public IP, public port, local IP, local port (values from _GetNetworkInfo, whose result is ignored).
// Returns TRUE only when every entry matched entry 0 (a mismatch still sets type 1 but returns FALSE).
static UBOOL P2PManager_UpdateNATType(FP2PSocketManager* Manager)
{
	INT NumServers = Manager->RelayServers.Num();
	if( NumServers <= 1 )
	{
		GLog->Logf(TEXT("%s [P2P] UDPSocketHelper::UpdateNATType, Insufficient RelayServer. NumOfMinimumRelayServers( %d) NumOfCurrentRelayServers( %d)"),
			appTimestamp(), 2, NumServers);
		return FALSE;
	}

	INT Matched = 0;
	UBOOL bAllSame = TRUE;
	for( ; Matched < Manager->RelayServers.Num(); Matched++ )
	{
		FP2PRelayServer& First = Manager->RelayServers(0);
		FP2PRelayServer& Server = Manager->RelayServers(Matched);
		if( (P2PRelayFlags(Server) & 1) != 0 )
		{
			return FALSE;		// a relay server has not answered yet
		}
		const sockaddr_in& A = P2PRelayMyAddr(First);
		const sockaddr_in& B = P2PRelayMyAddr(Server);
		if( A.sin_addr.s_addr != B.sin_addr.s_addr || A.sin_port != B.sin_port || A.sin_family != B.sin_family )
		{
			bAllSame = FALSE;
			break;
		}
	}

	if( Manager->NATType == 0 )
	{
		if( bAllSame )
		{
			// the exe writes htonl(ntohl(x)) here; it is x
			if( Manager->LocalIP == (DWORD)P2PRelayMyAddr(Manager->RelayServers(0)).sin_addr.s_addr )
			{
				GLog->Logf(TEXT("%s [P2P] UDPSocketHelper::UpdateNATType, My NAT Type = PublicIP"), appTimestamp());
				Manager->NATType = 3;
			}
			else
			{
				GLog->Logf(TEXT("%s [P2P] UDPSocketHelper::UpdateNATType, My NAT Type = Full Cone"), appTimestamp());
				Manager->NATType = 2;
			}
		}
		else
		{
			GLog->Logf(TEXT("%s [P2P] UDPSocketHelper::UpdateNATType, My NAT Type = Not Full Cone"), appTimestamp());
			Manager->NATType = 1;
		}
		INT PublicAddress = 0;
		INT LocalAddress = 0;
		INT PublicPort = 0;		// WORD written, upper half stays 0
		INT LocalPort = 0;
		BYTE NatType = 0;
		Manager->_GetNetworkInfo(&NatType, (DWORD*)&PublicAddress, (WORD*)&PublicPort, (DWORD*)&LocalAddress, (WORD*)&LocalPort);
		g_lpClientTcpLink->Send(155, "bdwdw", (INT)NatType, PublicAddress, (INT)(WORD)PublicPort, LocalAddress, (INT)(WORD)LocalPort);
	}
	return Manager->RelayServers.Num() == Matched;
}

// 0x111D5CD0  UDPSocketHelper::UpdateRemoteAddr  (called for UDP packet type 126, the relay server's NATTypeCheck reply)
// From = the relay server that sent the reply, Address/Port = the public address it saw (packet +4 INT as received, +8 WORD,
// the port is converted with htons here). Needs >= 2 relay servers. The reply must come from one of the table entries
// (family, port and address all compared); the entry's flag word is then set to 2 and its "my address" filled in, but only if bit 0
// was still set (a repeated reply is ignored), and the NAT type is re-evaluated. Returns UpdateNATType's result.
UBOOL P2PManager_UpdateRemoteAddr(FP2PSocketManager* Manager, const sockaddr_in* From, INT Address, WORD Port)
{
	FScopeLock ScopeLock(&Manager->RelayLock);
	INT NumServers = Manager->RelayServers.Num();
	if( NumServers < 2 )
	{
		GLog->Logf(TEXT("%s [P2P] UDPSocketHelper::UpdateRemoteAddr, Insufficient RelayServer. NumOfMinimumRelayServers( %d) NumOfCurrentRelayServers( %d)"),
			appTimestamp(), 2, NumServers);
		return FALSE;
	}

	INT Index = 0;
	for( ; Index < NumServers; Index++ )
	{
		const sockaddr_in& Relay = Manager->RelayServers(Index).Address;
		if( Relay.sin_addr.s_addr == From->sin_addr.s_addr && Relay.sin_port == From->sin_port && Relay.sin_family == From->sin_family )
		{
			break;
		}
	}
	if( Index >= NumServers )
	{
		GLog->Logf(TEXT("%s UDPSocketHelper::UpdateRemoteAddr, [P2P] Received NATTypeCheck. < %s> is not RelayServerAddr."),
			appTimestamp(), *P2PAddrText(*From));
		return FALSE;
	}

	FP2PRelayServer& Server = Manager->RelayServers(Index);
	FString MyOldText = P2PAddrText(P2PRelayMyAddr(Server));
	FString RelayText = P2PAddrText(Server.Address);
	GLog->Logf((EName)861, TEXT("%s [P2P] UDPSocketHelper::UpdateRemoteAddr, Received NATTypeCheck. RelayServerAddr( %s) MyOldAddr( %s) OldFlag(%d)"),
		appTimestamp(), *RelayText, *MyOldText, P2PRelayFlags(Server));
	if( (P2PRelayFlags(Server) & 1) != 0 )
	{
		P2PRelayFlags(Server) = 2;
		P2PRelayMyAddr(Server).sin_addr.s_addr = Address;
		P2PRelayMyAddr(Server).sin_port = htons(Port);
	}
	return P2PManager_UpdateNATType(Manager);
}

// 0x111D5250  (called by the NAT-test start, FP2PSocket_RunNatTest 0x111D7070)
// Under the relay lock: if the NAT info is already known (_GetNetworkInfo succeeds, i.e. NATType 1..3) fill the outputs and return
// TRUE. Otherwise reset NATType to 0, clear the relay table and install the peer list the account server sent (op 127/NATTest);
// the type check proper then runs as the relay servers answer (UpdateRemoteAddr). The exe's array assignment is TArray<T>::operator=
// 0x111D47A0 (capacity becomes exactly the source count).
UBOOL P2PManager_GetNatTestResult(FP2PSocketManager* Manager, TArray<FP2PNatTestPeer>* pPeers, BYTE* pNatType, INT* pPublicAddr,
                                  WORD* pPublicPort, INT* pLocalAddr, WORD* pLocalPort)
{
	FScopeLock ScopeLock(&Manager->RelayLock);
	if( Manager->_GetNetworkInfo(pNatType, (DWORD*)pPublicAddr, pPublicPort, (DWORD*)pLocalAddr, pLocalPort) )
	{
		return TRUE;
	}
	Manager->NATType = 0;
	Manager->ClearRelayServers();
	Manager->RelayServers.Empty(pPeers->Num());
	for( INT Index = 0; Index < pPeers->Num(); Index++ )
	{
		FP2PRelayServer* Slot = new(Manager->RelayServers) FP2PRelayServer;
		appMemcpy(Slot, &(*pPeers)(Index), sizeof(FP2PRelayServer));	// the same 36-byte element (struct copy ctor 0x11113F70)
	}
	return FALSE;
}

// 0x111D4750  ~P2PSocketManager body: CloseSocket (0x111D2C40), then the UDPSocketHelper member destruction (0x111D29A0:
// close the handle if still open, destroy both critical sections and the relay array). The caller frees the memory.
void DestructHuxleyP2PSharedState(FHuxleyP2PSharedState* State)
{
	FP2PSocketManager* Manager = (FP2PSocketManager*)State;
	Manager->CloseSocket();
	Manager->FUDPSocketHelper::~FUDPSocketHelper();
}

/*-----------------------------------------------------------------------------
	FP2PSocket: receive thread, relay routes, ACK handling, ping clients
-----------------------------------------------------------------------------*/

// 0x111D45B0  clears the std::map<unsigned __int64, sockaddr_in> at socket+0x114 (destination -> relay endpoint, filled by
// SendTo 0x111D6BB0 / 0x111D8540). Called when a room is created/left.
void FP2PSocket_ClearRelayRoutes(FP2PSocket* Socket)
{
	FP2PRelayRouteMap& Routes = P2PSocket_RelayRoutes(Socket);
	P2PTreeClear(Routes.Head, Routes.Size);
}

// PORT3240: retail 0x111D5C30  ~std::map<unsigned __int64, sockaddr_in> of the relay route map at socket+0x114 (member destructor
// run by ~FP2PSocket 0x111D65B6): erase(begin(), end()) (0x111D4F40, whole-range = clear: 0x111D23C0 frees the tree, head links
// reset, size 0), then GMalloc->Free(head), head = NULL, size = 0.
void P2PRelayRouteMap_Destruct(FP2PRelayRouteMap* Routes)
{
	P2PTreeClear(Routes->Head, Routes->Size);
	P2P_FREE(Routes->Head);
	Routes->Head = NULL;
	Routes->Size = 0;
}

// 0x111D45F0  receive thread body: polls RecvFrom (vtable +0x28, FP2PSocket's override dispatches the packets) every 10 ms while
// the socket is "running" (+0x14) and receiving is enabled (+0x144). The received data is not looked at here. WSAEWOULDBLOCK
// (10035) is silent, everything else is logged. Stops when the +0x14 flag drops or the exe-exit global (0x123A2BF8) is set.
INT FP2PSocket_RecvThreadMain(FP2PSocket* Socket)
{
	INT BytesRead = 0;
	BYTE Buffer[577];
	appMemzero(Buffer, sizeof(Buffer));
	if( !Socket->bThreadsRunning )
	{
		return 0;
	}
	do
	{
		if( GIsRequestingExit )
		{
			break;
		}
		if( Socket->bRecvResumed )
		{
			FInternetIpAddr Source;		// the exe zeroes 16 bytes and sets family 2 before every call
			if( !((FSocket*)Socket)->RecvFrom(Buffer, 577, BytesRead, Source) )
			{
				INT Error = WSAGetLastError();
				if( Error != WSAEWOULDBLOCK )
				{
					GLog->Logf(TEXT("[P2P] RecvFrom( Err:%d, Source:%s)"), Error, *Source.ToString(TRUE));
				}
			}
		}
		Sleep(10);
	}
	while( Socket->bThreadsRunning );
	return 0;
}

// 0x111D5230  CreateThread entry (FP2PSocket_03 / 0x111D8090 starts it with the socket)
DWORD WINAPI P2PSocketRecvThreadEntry(void* pSocket)
{
	if( pSocket )
	{
		FP2PSocket_RecvThreadMain((FP2PSocket*)pSocket);
	}
	return 0;
}

// 0x111D5750  UDP packet type 1 = ACK of a test hole-punch packet. Packet+4 = the hole pack Key we sent. The first ACK tells the game
// server the punch worked (client opcode 118 "b" 1, once per socket), removes the queued test pack with that Key (stops the resends),
// and points the relay target at the sender (SetRelayTarget 0x111D2B40).
void P2PSocket_RecvTestACKHolePunchingPacket(FP2PSocket* Socket, const BYTE* Packet, const sockaddr_in* From)
{
	INT Key = 0;
	HuxleyUnpack((BYTE*)Packet + 4, "d", &Key);
	if( !P2PSocket_HolePunchOKSent(Socket) )
	{
		P2PSocket_HolePunchOKSent(Socket) = 1;
		g_lpClientTcpLink->Send(118, "b", 1);
		GLog->Logf(TEXT("%s [P2P] Send HolePunch OK to GameServer."), appTimestamp());
	}
	((FP2PHolePackQueue*)Socket->HolePackQueue)->DeleteTestHolePack(Key);
	P2PSocket_SetRelayTarget((FSocket*)Socket, From);
	GLog->Logf((EName)861, TEXT("%s [P2P] (ACK) RecvTestACKHolePunchingPacket.. addr = %s, Key = %d"),
		appTimestamp(), *P2PAddrText(*From), Key);
}

// 0x111D5860  FP2PSocket::ClearPingClients  (clients map + the two ping-info lists)
void FP2PSocket_ClearPingClients(FP2PSocket* Socket)
{
	FP2PPingManager* Pings = (FP2PPingManager*)Socket->PingClients;
	Pings->Clear();									// 0x111D5660
	((FP2PPingClientList*)Socket->PingClients)->ClearLists();	// 0x111D2AE0
}

/*-----------------------------------------------------------------------------
	FP2PPingManager (socket+0x50)
-----------------------------------------------------------------------------*/

// 0x111D5660  frees every FP2PPingClient value (plain GMalloc blocks, no destructor) and every node. Locks ClientsLock (+0x40).
void FP2PPingManager::Clear()
{
	FScopeLock ScopeLock(&ClientsLock);
	for( FP2PPingClientMapNode* Node = PingClients.Head->Left; Node != PingClients.Head; Node = P2PTreeNext(Node) )
	{
		appFree(Node->Value);
	}
	P2PTreeClear(PingClients.Head, PingClients.Size);
}

// 0x111D6130  FP2PSocket::DeletePingClient's worker. Log channel 860.
void FP2PPingManager::DeletePingClient(INT Key)
{
	FScopeLock ScopeLock(&ClientsLock);
	FP2PPingClientMapNode* Where = PingClients.Find(Key);	// 0x111D5980, Head when absent
	if( Where == PingClients.Head )
	{
		GLog->Logf((EName)860, TEXT("%s [P2P] Not found PingClient< Key:%d>"), appTimestamp(), Key);
	}
	else
	{
		appFree(Where->Value);
		P2PTreeErase(PingClients.Head, PingClients.Size, Where);	// 0x111D2CF0
		GLog->Logf((EName)860, TEXT("%s [P2P] Deleted PingClient< Key:%d>"), appTimestamp(), Key);
	}
}

/*-----------------------------------------------------------------------------
	Test hole-pack queue (socket+0x18, 56 bytes)
-----------------------------------------------------------------------------*/

// 0x111D54A0  constructor: head node, empty list, the critical section (spin 4000 = FCriticalSection's ctor), NextKey = 0 and the
// two NAT-test words (+0x30, +0x34) = 0. +0x2C is left uninitialised.
void P2PHolePackQueue_Construct(FP2PHolePackQueue* Queue)
{
	Queue->Head = P2PListNewHead<FP2PHolePackNode>();
	Queue->Size = 0;
	// Queue->Lock: FCriticalSection constructed by the compiler
	Queue->NextKey = 0;
	Queue->NatTestLeft = 0;
	Queue->NatTestIntervalMs = 0;
}

// 0x111D54E0  frees every pending pack and empties the list; also zeroes the NAT-test resend counter (+0x30). NextKey keeps counting.
void P2PHolePackQueue_Clear(void* pQueue)
{
	FP2PHolePackQueue* Queue = (FP2PHolePackQueue*)pQueue;
	FScopeLock ScopeLock(&Queue->Lock);
	Queue->NatTestLeft = 0;
	for( FP2PHolePackNode* Node = Queue->Head->Next; Node != Queue->Head; Node = Node->Next )
	{
		appFree(Node->Value);
	}
	P2PListClear(Queue->Head, Queue->Size);		// 0x111D2190
}

// 0x111D5580  removes the FIRST pack with this Key (frees it, erases its node), logging channel 860.
void FP2PHolePackQueue::DeleteTestHolePack(INT Key)
{
	FScopeLock ScopeLock(&Lock);
	for( FP2PHolePackNode* Node = Head->Next; Node != Head; Node = Node->Next )
	{
		if( Node->Value->Key == Key )
		{
			GLog->Logf((EName)860, TEXT("%s [P2P] DeleteTestHolePack. (Key:%d)"), appTimestamp(), Key);
			appFree(Node->Value);
			P2PListErase(Head, Size, Node);		// 0x111D2110
			break;
		}
	}
}

// 0x111D5F10  destructor body: Clear, the critical section (member), list clear again, free the head node.
void P2PHolePackQueue_Destruct(FP2PHolePackQueue* Queue)
{
	P2PHolePackQueue_Clear(Queue);
	// PORT3240: retail 0x111D5F36-0x111D5F4E destroys the member critical section (+0x0C vtable, DeleteCriticalSection(+0x10))
	Queue->Lock.~FCriticalSection();
	P2PListClear(Queue->Head, Queue->Size);
	appFree(Queue->Head);
	Queue->Head = NULL;
}

// 0x111D5FA0  "[P2P] AddTestHolePack. (Key:%d)": queues a pack that SendTestHolePunchingPackets (0x111D67C0) resends every IntervalMs,
// PacketsLeft times. Public/Peer are sockaddr_in by value; the exe rebuilds both as {AF_INET, port, address, zero}. The 48-byte pack
// is built by 0x111D08D0 (Key = NextKey, tick = GetTickCount(), then the fields).
// EXE QUIRK: when the public address equals this machine's own first host address it is replaced by 1.1.1.1 (0x01010101), i.e.
// two clients behind the same NAT never try the public address.
void P2PHolePackQueue_AddTestHolePack(void* pQueue, sockaddr_in Public, sockaddr_in Peer, INT nParamA, INT nParamB)
{
	FP2PHolePackQueue* Queue = (FP2PHolePackQueue*)pQueue;
	FScopeLock ScopeLock(&Queue->Lock);

	FOutputDeviceNull NullOut;
	DWORD LocalHostAddr = 0;
	FSocketSubsystemWindows_GetLocalHostAddr(NullOut, &LocalHostAddr);
	DWORD PublicAddress = Public.sin_addr.s_addr;
	if( ntohl(LocalHostAddr) == ntohl(PublicAddress) )
	{
		PublicAddress = 16843009;		// 1.1.1.1
	}

	FP2PHolePack* Pack = (FP2PHolePack*)appMalloc(48, 8);
	if( Pack )
	{
		appMemzero(Pack, sizeof(FP2PHolePack));		// 0x111D08D0
		Pack->PublicAddress.sin_family = AF_INET;
		Pack->PeerAddress.sin_family = AF_INET;
		Pack->Key = Queue->NextKey;
		Pack->LastSendTick = GetTickCount();
		Pack->PublicAddress.sin_port = Public.sin_port;
		Pack->PublicAddress.sin_addr.s_addr = PublicAddress;
		Pack->PeerAddress.sin_port = Peer.sin_port;
		Pack->PeerAddress.sin_addr.s_addr = Peer.sin_addr.s_addr;
		Pack->PacketsLeft = nParamA;
		Pack->IntervalMs = nParamB;
	}
	P2PListPushBack(Queue->Head, Queue->Size, Pack);
	GLog->Logf((EName)860, TEXT("%s [P2P] AddTestHolePack. (Key:%d)"), appTimestamp(), Queue->NextKey);
	Queue->NextKey++;
}

/*-----------------------------------------------------------------------------
	Wrappers other modules call under their own names
-----------------------------------------------------------------------------*/

void P2PSocket_ClearPingClients(FSocket* Socket)		{ FP2PSocket_ClearPingClients((FP2PSocket*)Socket); }	// 0x111D5860
void HuxleyP2PSocket_Reset(FSocket* Socket)			{ FP2PSocket_ClearPingClients((FP2PSocket*)Socket); }
void FP2PSocket_ClearPeerSockets(FSocket* pSocket)	{ FP2PSocket_ClearPingClients((FP2PSocket*)pSocket); }
void HuxleyP2PSocket_ClearHoleList(FSocket* Socket)	{ FP2PSocket_ClearRelayRoutes((FP2PSocket*)Socket); }	// 0x111D45B0
void FP2PSocket_ClearRelayMap(FSocket* pSocket)		{ FP2PSocket_ClearRelayRoutes((FP2PSocket*)pSocket); }
void FP2PSocket_ClearPeerTable(FSocket* pSocket)		{ P2PHolePackQueue_Clear(((FP2PSocket*)pSocket)->HolePackQueue); }	// 0x111D54E0 on socket+0x18
void HuxleyP2PSocket_AddTestHolePack(void* pHolePunch, sockaddr_in Peer, sockaddr_in Second, INT nStartMs, INT nStepMs)
{
	P2PHolePackQueue_AddTestHolePack(pHolePunch, Peer, Second, nStartMs, nStepMs);							// 0x111D5FA0
}
