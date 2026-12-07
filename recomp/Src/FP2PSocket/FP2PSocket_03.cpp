// FP2PSocket_03.cpp - fp2psocket.cpp reconstruction, slice 03 (idx 103-130, 0x111D6230 - 0x111D8170,
// recomp/decomp/fp2psocket.c lines 3621-5245).
//
// What is in here: the ping-client bookkeeping of the sub-object at FP2PSocket+0x50 (SendICMPPingPacketManager in the exe's
// log strings), the UDP client ping (send, answer, grading), the test hole-punch sender, the NAT-test resend timer, the send
// thread, the control-packet dispatcher (types 0 / 1 / 126), FP2PSocket::SendTo and P2PSocketManager::Poll.
//
// UDP wire facts (also in FP2PSocket_03.NOTES.md): control packets are [WORD size][BYTE 0][BYTE type][fields]; type 0 =
// test hole punch "db"(key, 0), 1 = its ack, 126 = NAT type check answer (+4 DWORD public address, +8 WORD port), 153/154 = relay
// keep-alives, 187 = game packet through a relay, 188 = client ping through a relay. Client pings are a bare 12-byte packet.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "FP2PSocket_03.types.h"

#define GET_HUXLEY_SUBSYSTEM()  ((UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem())

// 0x123A2BF8 (see ClientTcpLink_13.cpp); the exe tests it as "engine is shutting down" in the send thread and to silence logs
// (declared in FP2PSocket_01.types.h)

// The exe's thread guard, repeated verbatim before every game-thread-only entry: log, then check() (which only fails in the exe's
// debug build / reports through the assert hook).
#define P2P_GAME_THREAD_ONLY(FuncName)	\
	if( !IsInGameThread() )	\
	{	\
		GLog->Logf(TEXT("skip to call ") TEXT(FuncName) TEXT(" because of the caller isn't the game thread."));	\
		check(IsInGameThread());	\
	}

// The exe prints a sockaddr_in with FInternetIpAddr::ToString(TRUE) (0x10944550, ecx = the sockaddr; FInternetIpAddr starts
// with the SOCKADDR_IN).
static FString P2PAddrToString(const sockaddr_in* Addr)
{
	return ((const FInternetIpAddr*)Addr)->ToString(TRUE);
}

/*-----------------------------------------------------------------------------
	FP2PPingManager
-----------------------------------------------------------------------------*/

// 0x111D6A20  member constructors (map node 0x111D3430 with IsNil = 1, two list sentinels 0x111D3170, two critical sections with
// spin count 0xFA0) run first, then the tick is cleared
FP2PPingManager::FP2PPingManager()
	: LastMultiplePingTick(0)
{
}

// 0x111D6380  the body is only Clear(); then the exe's member destructors run in reverse order (ClientsLock, PingLock -> the
// FCriticalSection -> FSynchronize vtable dance, MultiplePingInfos, SinglePingInfos, PingClients)
FP2PPingManager::~FP2PPingManager()
{
	Clear();	// 0x111D5660
}

// 0x111D6230
FP2PPingClient* FP2PPingManager::GetPingClient(INT Key)
{
	FScopeLock ScopeLock(&ClientsLock);	// 0x109018D0
	FP2PPingClientMapNode* Node = PingClients.Find(Key);
	if( Node == PingClients.Head )
	{
		return NULL;
	}
	return Node->Value;
}

// 0x111D6460  static helper (stack arguments, retn 0xC). Called with PingLock held (or by AddSinglePingTimeNoLock's caller).
void FP2PPingManager::UpdatePingInfo(FP2PPingInfoList* List, INT Key, INT PingGrade)
{
	FP2PPingInfoNode* Node = List->Head->Next;
	while( Node != List->Head && Node->Value.Key != Key )
	{
		Node = Node->Next;
	}

	if( Node == List->Head )
	{
		// std::list::push_back (0x111D3340 _Buynode, 0x111D2590 size check): a fresh entry {Key, Grade, 1}
		FP2PPingInfo Info;
		Info.Key = Key;
		Info.PingSum = PingGrade;
		Info.PingCount = 1;
		FP2PPingInfoNode* NewNode = (FP2PPingInfoNode*)appMalloc(sizeof(FP2PPingInfoNode));
		NewNode->Value = Info;
		NewNode->Next = List->Head;
		NewNode->Prev = List->Head->Prev;
		List->Head->Prev = NewNode;
		NewNode->Prev->Next = NewNode;
		List->Size++;
		GLog->Logf((EName)860, TEXT("%s INSERT OwnerPingTime Key(%d) PingGrade(%d)"), appTimestamp(), Key, PingGrade);
	}
	else
	{
		Node->Value.AddPingGrade(PingGrade);	// 0x111D1B80
		GLog->Logf((EName)860, TEXT("%s UPDATE OwnerPingTime Key(%d) PingGrade(%d)"), appTimestamp(), Key, PingGrade);
	}
}

// 0x111D6AE0  no locking: the caller (OnOwnerPingTime handler) already holds PingLock through LockPingList (0x111D0B70)
void FP2PPingManager::AddSinglePingTimeNoLock(INT Key, INT PingGrade)
{
	UpdatePingInfo(&SinglePingInfos, Key, PingGrade);
}

// 0x111D6B00  ping type 2/3 answers
void FP2PPingManager::AddMultiplePingTime(INT Key, INT PingGrade)
{
	FScopeLock ScopeLock(&PingLock);
	UpdatePingInfo(&MultiplePingInfos, Key, PingGrade);
}

// 0x111D7B60  (the exe's out-of-order twin of AddMultiplePingTime; works on the single list)
void FP2PPingManager::AddSinglePingTime(INT Key, INT PingGrade)
{
	FScopeLock ScopeLock(&PingLock);
	UpdatePingInfo(&SinglePingInfos, Key, PingGrade);
}

// 0x111D7220  one ping round for one client. Stack argument (retn 4).
//   1. the 12-byte packet is sent to the public address (AddrSeq 1)
//   2. if RelayPingsLeft, the same bytes go to relay server 0 wrapped in type 188 "dwm" (destination address, port, data)
//   3. if the LAN address differs from the public one, AddrSeq becomes 2 and it is sent there too
void FP2PPingManager::SendClientPing(FP2PPingClient* Client)
{
	FP2PPingPacket Packet;
	DWORD TickCount = GetTickCount();
	Client->LastSendTick = TickCount;
	Packet.Ack = 0;
	Packet.Key = Client->Key;
	Packet.PingType = Client->PingType;
	Packet.Tick = TickCount;
	Packet.Marker = 4;
	Packet.AddrSeq = 1;

	FP2PSocketManager* State = P2PManager();
	P2PManager_SendRaw(State, (const char*)&Packet, 12, (const sockaddr*)&Client->OuternalAddress);	// inlined 0x111D0A50 in the exe

	if( Client->RelayPingsLeft )
	{
		FP2PSocketManager* RelayState = P2PManager();
		FScopeLock ScopeLock(&RelayState->RelayLock);
		INT NumRelays = RelayState->RelayServers.Num();
		if( NumRelays > 0 )
		{
			FP2PRelayServer* Relay = &RelayState->RelayServers(0);
			sockaddr_in RelayTo;
			appMemzero(&RelayTo, sizeof(RelayTo));
			RelayTo.sin_family = AF_INET;
			RelayTo.sin_addr = Relay->Address.sin_addr;
			RelayTo.sin_port = Relay->Address.sin_port;
			INT Sent = RelayState->SendUDP(RelayTo, 188, "dwm",
				Client->OuternalAddress.sin_addr.s_addr, (INT)Client->OuternalAddress.sin_port, &Packet, 12);
			GLog->Logf((EName)860, TEXT("%s [P2P] SendClientPing to RelayServer( %s).. Destination( %s) SentBytes( %d)"),
				appTimestamp(), *P2PAddrToString(&Relay->Address), *P2PAddrToString(&Client->OuternalAddress), Sent);
		}
		else
		{
			GLog->Logf(TEXT("%s [P2P] UDPSocketHelper::RelayClientPing, Out of bound. Index( %d) / NumOfRelayServers( %d)"),
				appTimestamp(), 0, NumRelays);
		}
	}

	if( Client->OuternalAddress.sin_addr.s_addr == Client->InternalAddress.sin_addr.s_addr
	 && Client->OuternalAddress.sin_port == Client->InternalAddress.sin_port
	 && Client->OuternalAddress.sin_family == Client->InternalAddress.sin_family )
	{
		GLog->Logf((EName)860, TEXT("%s [P2P] SendClientUDPPing< 1>... Ack( %d) Key( %d) LastAddrSeq( %d) Addr( %s) PingType( %d) Tick( %d)"),
			appTimestamp(), (INT)Packet.Ack, Packet.Key, (INT)Packet.AddrSeq, *P2PAddrToString(&Client->OuternalAddress),
			(INT)Packet.PingType, Packet.Tick);
	}
	else
	{
		Packet.AddrSeq = 2;
		P2PManager_SendRaw(P2PManager(), (const char*)&Packet, 12, (const sockaddr*)&Client->InternalAddress);
		GLog->Logf((EName)860, TEXT("%s [P2P] SendClientUDPPing< 2>... Ack( %d) Key( %d) LastAddrSeq( %d) Addr( %s) PingType( %d) Tick( %d)"),
			appTimestamp(), (INT)Packet.Ack, Packet.Key, (INT)Packet.AddrSeq, *P2PAddrToString(&Client->InternalAddress),
			(INT)Packet.PingType, Packet.Tick);
	}
}

// 0x111D7770  P2PSocketManager::Poll calls it once a second. Pings every client that can listen and reports grade 4 to the
// account server for those that cannot.
void FP2PPingManager::SendPacket()
{
	P2P_GAME_THREAD_ONLY("SendICMPPingPacketManager::SendPacket");	// FP2PSocket.cpp:911

	FP2PSocket* Socket = P2PManager()->P2PSocket;
	if( !Socket )
	{
		GLog->Logf(TEXT("%s [P2P] SendICMPPingPacketManager::SendPacket(), m_pFP2PSocket is NULL!!!"), appTimestamp());
		return;
	}

	UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
	check(pSubsystem);	// FP2PSocket.cpp:922
	if( pSubsystem->IsMMOState(MMO_STATE_CITY, TRUE) || pSubsystem->IsMMOState(MMO_STATE_FRONTUI, TRUE) )
	{
		FScopeLock ScopeLock(&ClientsLock);
		if( !Socket->bRecvResumed && PingClients.Size )
		{
			Socket->ResumeRecvThread(1);
		}
		INT NumClients = PingClients.Size;
		GLog->Logf(TEXT("%s [P2P] (%d) Begin PingCheck... (Count:%d)"), appTimestamp(), (INT)GetCurrentThreadId(), NumClients);
		DWORD TickCount = GetTickCount();
		for( FP2PPingClientMapNode* Node = PingClients.Begin(); Node != PingClients.Head; Node = FP2PPingClientMap::Next(Node) )
		{
			FP2PPingClient* Client = Node->Value;
			if( Client->bCanListener )
			{
				SendClientPing(Client);
				if( Client->RelayPingsLeft )
				{
					Client->RelayPingsLeft--;
				}
				GLog->Logf((EName)860, TEXT("%s [P2P] Sent ping to client< Key:%d, OuternalAddr:%s, InternalAddr:%s, CanListener:%d, PingType:%d, IsMyInfo:%d>"),
					appTimestamp(), Client->Key, *P2PAddrToString(&Client->OuternalAddress), *P2PAddrToString(&Client->InternalAddress),
					Client->bCanListener, (INT)Client->PingType, Client->bIsMyInfo);
			}
			else
			{
				g_lpClientTcpLink->Send(194, "bd", (INT)Client->PingType, 4);	// client op194: PingType, grade 4 ("not measurable")
				GLog->Logf((EName)860, TEXT("%s [P2P] Skip send ping to client< Key:%d, OuternalAddr:%s, InternalAddr:%s, CanListener:%d, PingType:%d, IsMyInfo:%d>"),
					appTimestamp(), Client->Key, *P2PAddrToString(&Client->OuternalAddress), *P2PAddrToString(&Client->InternalAddress),
					Client->bCanListener, (INT)Client->PingType, Client->bIsMyInfo);
			}
		}
		DWORD ElapsedMs = GetTickCount() - TickCount;
		GLog->Logf(TEXT("%s [P2P] (%d) End PingCheck. (%d msec)"), appTimestamp(), (INT)GetCurrentThreadId(), (INT)ElapsedMs);
	}
}

// 0x111D7BD0  called every Poll. Moves the collected grades out under PingLock (the multiple list only every 3000 ms) and tells the
// script (OnUpdatePingTime) the rounded average per key. (Hex-Rays' __usercall prototype with 14 arguments is a mis-decode of the
// temporaries' unwind; the function takes no arguments.)
void FP2PPingManager::UpdatePing()
{
	P2P_GAME_THREAD_ONLY("SendICMPPingPacketManager::UpdatePing");	// FP2PSocket.cpp:1010

	DWORD TickCount = GetTickCount();
	UBOOL bFlushMultiple = (DWORD)(TickCount - LastMultiplePingTick) >= 3000;

	FP2PPingInfoList MultipleTemp;
	FP2PPingInfoList SingleTemp;
	{
		FScopeLock ScopeLock(&PingLock);
		if( bFlushMultiple )
		{
			LastMultiplePingTick = TickCount;
			MultipleTemp.Swap(MultiplePingInfos);
		}
		SingleTemp.Swap(SinglePingInfos);
	}

	for( FP2PPingInfoNode* Node = MultipleTemp.Head->Next; Node != MultipleTemp.Head; Node = Node->Next )
	{
		INT Average = Node->Value.PingCount <= 0 ? 4 : (INT)((DOUBLE)Node->Value.PingSum / (DOUBLE)Node->Value.PingCount + 0.5);
		GLog->Logf((EName)860, TEXT("%s [P2P] Updated MultiplePingInfo< Key:%d, PingAverage:%d>"), appTimestamp(), Node->Value.Key, Average);
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);	// FP2PSocket.cpp:1043
		pSubsystem->eventOnUpdatePingTime(Node->Value.Key, Average);
	}
	for( FP2PPingInfoNode* Node = SingleTemp.Head->Next; Node != SingleTemp.Head; Node = Node->Next )
	{
		INT Average = Node->Value.PingCount <= 0 ? 4 : (INT)((DOUBLE)Node->Value.PingSum / (DOUBLE)Node->Value.PingCount + 0.5);
		GLog->Logf((EName)860, TEXT("%s [P2P] Updated SinglePingInfo< Key:%d, PingAverage:%d>"), appTimestamp(), Node->Value.Key, Average);
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		check(pSubsystem);	// FP2PSocket.cpp:1053
		pSubsystem->eventOnUpdatePingTime(Node->Value.Key, Average);
	}
	// ~FP2PPingInfoList (generated) frees both temporaries
}

/*-----------------------------------------------------------------------------
	FP2PHolePackQueue
-----------------------------------------------------------------------------*/

// 0x111D67C0  send thread, every 100 ms. Each pack sends the type-0 test packet "db"(Key, 0) to both of its endpoints (no
// checksum) every IntervalMs until PacketsLeft hits 0; then it is logged as timed out and the pack deleted (loop stops).
void FP2PHolePackQueue::SendTestHolePunchingPackets()
{
	FScopeLock ScopeLock(&Lock);
	DWORD TickCount = GetTickCount();
	for( FP2PHolePackNode* Node = Head->Next; Node != Head; Node = Node->Next )
	{
		FP2PHolePack* Pack = Node->Value;
		if( Pack->PacketsLeft < 1 )
		{
			GLog->Logf(TEXT("%s [P2P] SendTestHolePunchingPacket : TimeOut : key = %d"), appTimestamp(), Pack->Key);
			DeleteTestHolePack(Pack->Key);	// 0x111D5580, frees the pack and erases the node
			break;
		}
		if( Pack->IntervalMs < (DWORD)(TickCount - Pack->LastSendTick) )
		{
			sockaddr_in To;
			appMemzero(&To, sizeof(To));
			To.sin_family = AF_INET;
			To.sin_addr.s_addr = Pack->PublicAddress.sin_addr.s_addr;
			To.sin_port = Pack->PublicAddress.sin_port;
			P2PManager()->SendUDPNoCheckSum(To, 0, "db", Pack->Key, 0);
			GLog->Logf(TEXT("%s [P2P] SendTestHolePunchingPacket : targetaddr1 = %s, key = %d"),	// 0x111D68B3 / 0x111D6943: plain Logf (Log)
				appTimestamp(), *P2PAddrToString(&To), Pack->Key);

			appMemzero(&To, sizeof(To));
			To.sin_family = AF_INET;
			To.sin_addr.s_addr = Pack->PeerAddress.sin_addr.s_addr;
			To.sin_port = Pack->PeerAddress.sin_port;
			P2PManager()->SendUDPNoCheckSum(To, 0, "db", Pack->Key, 0);
			GLog->Logf(TEXT("%s [P2P] SendTestHolePunchingPacket : targetaddr2 = %s, key = %d"),	// 0x111D68B3 / 0x111D6943: plain Logf (Log)
				appTimestamp(), *P2PAddrToString(&To), Pack->Key);

			Pack->PacketsLeft--;
			Pack->LastSendTick = TickCount;
		}
	}
}

/*-----------------------------------------------------------------------------
	FP2PSocket
-----------------------------------------------------------------------------*/

// 0x111D6580  non-deleting destructor body: vtable chain FP2PSocket -> FSocketWin (0x10943520 = ~FSocketWin) -> FSocket. Between
// them the members are destroyed in reverse order: RelayMap (0x111D5C30), the FURL at +0xB0 (0x1090E6D0), PingManager
// (0x111D6380), HolePacks (0x111D5F10).
// Before any of that it calls 0x111CF8A0 (no arguments, slice 01; purpose unknown, probably the "P2P socket released" hook).
// Slice 01 names 0x111CF8A0 StopRecvThread (waits for / closes the two thread handles), so that is the first thing the dtor does.
void P2PHolePackQueue_Destruct(FP2PHolePackQueue* Queue);	// 0x111D5F10, FP2PSocket_02.cpp
struct FP2PRelayRouteMap;
void P2PRelayRouteMap_Destruct(FP2PRelayRouteMap* Routes);	// 0x111D5C30, FP2PSocket_02.cpp
void FP2PSocket_Destruct(FP2PSocket* Socket)
{
	Socket->StopRecvThread();	// 0x111D65AB
	// PORT3240: retail 0x111D65B0-0x111D65E0 member destructors in reverse declaration order:
	//   +0x114 relay route map (0x111D5C30), +0xB0 FURL (0x1090E6D0), +0x50 ping manager (0x111D6380), +0x18 hole-pack queue (0x111D5F10)
	P2PRelayRouteMap_Destruct((FP2PRelayRouteMap*)Socket->RelayMap);
	((FURL*)((BYTE*)Socket + 0xB0))->~FURL();
	P2PSocket_PingManager(Socket).~FP2PPingManager();
	P2PHolePackQueue_Destruct(&P2PSocket_HolePacks(Socket));
}

// 0x111D62B0  (ClientTcpLink_12.types.h: P2PSocket_DeletePingClient) logs "Deleted PingClient< Key:%d>" / "Not found PingClient< Key:%d>"
void FP2PSocket_DeletePingClient(FP2PSocket* Socket, INT Key)
{
	P2PSocket_PingManager(Socket).DeletePingClient(Key);	// 0x111D6130
}

// 0x111D6BB0  vtable slot 8 = FSocket::SendTo. Returns whether every byte of Src was accounted for.
//  - MyRelayState != 0: always through the relay: type 187 "dbdm"(Size, 0, HostPID, data) sent to the host relay endpoint
//  - else if To is in the relay peer map (+0x114): type 187 "dbdwm"(Size, 1, address, port, data) to the mapped endpoint
//  - else direct: Src + one trailing 0x02 byte, plain sendto() with no header
// The returned byte counts subtract the packet's own fields (9 / 11 / 1) from what the helper reports.
UBOOL FP2PSocket_SendTo(FP2PSocket* Socket, const BYTE* Src, INT Size, INT& BytesSent, const FInternetIpAddr& To)
{
	const sockaddr_in* Dest = (const sockaddr_in*)&To;
	INT Sent;

	if( Socket->MyRelayState != 0 )
	{
		sockaddr_in Relay;
		appMemzero(&Relay, sizeof(Relay));
		Relay.sin_family = AF_INET;
		Relay.sin_addr.s_addr = Socket->HostAddr;
		Relay.sin_port = Socket->HostPort;
		Sent = P2PManager()->SendUDP(Relay, 187, "dbdm", Size, 0, Socket->HostPID, Src, Size) - 9;
		BytesSent = Sent;
		return Size == BytesSent;
	}

	// std::map<{port, address}, ...>::find (0x111D5B10); key = { (INT)Dest port, Dest address }
	FP2PRelayMapNode* Found = NULL;
	{
		struct { INT Port; DWORD Address; } Key = { (INT)Dest->sin_port, Dest->sin_addr.s_addr };
		Found = P2PSocket_FindRelayPeer(Socket->RelayMap, &Key);
	}
	if( Found )
	{
		sockaddr_in Relay;
		appMemzero(&Relay, sizeof(Relay));
		Relay.sin_family = AF_INET;
		Relay.sin_addr.s_addr = Found->Destination.sin_addr.s_addr;
		Relay.sin_port = Found->Destination.sin_port;
		Sent = P2PManager()->SendUDP(Relay, 187, "dbdwm", Size, 1, Dest->sin_addr.s_addr, (INT)Dest->sin_port, Src, Size) - 11;
		BytesSent = Sent;
		return Size == BytesSent;
	}

	// QUIRK: 580-byte buffer, zeroed for 577 bytes, no check of Size: a packet over 579 bytes overruns the stack buffer
	BYTE Buf[580];
	appMemzero(Buf, 577);
	appMemcpy(Buf, Src, Size);
	Buf[Size] = 2;
	BytesSent = P2PManager_SendRaw(P2PManager(), (const char*)Buf, Size + 1, (const sockaddr*)Dest) - 1;
	GLog->Logf((EName)861, TEXT("%s [P2P] SendGamePacket to Destination( %s).. BytesSent( %d)"),
		appTimestamp(), *P2PAddrToString(Dest), BytesSent);
	return Size == BytesSent;
}

// 0x111D6E10  = the type-126 branch of ProcessControlPacket, as a separate method. The NAT type check answer: payload +4 is my
// public address, +8 my public port. If UpdateRemoteAddr accepts it the NAT-test resend counter is cleared.
void FP2PSocket_OnNATTypeCheckReply(FP2PSocket* Socket, const BYTE* Packet, const sockaddr_in* From)
{
	if( P2PManager_UpdateRemoteAddr(P2PManager(), From, *(INT*)(Packet + 4), *(WORD*)(Packet + 8)) )
	{
		P2PSocket_HolePacks(Socket).NatTestLeft = 0;
	}
}

// 0x111D6E50  one raw 12-byte client ping (FP2PPingPacket) arrived from To
//  Ack == 0: it is a request - set Ack to 1 and echo the 12 bytes to the sender
//  Ack != 0: answer to ours - grade the round trip (<40 ms 3, <70 ms 2, <100 ms 1, else 0) and report it
void FP2PSocket_ProcessUDPClientPing(FP2PSocket* Socket, BYTE* Buf, const sockaddr_in* To)
{
	FP2PPingManager& PingManager = P2PSocket_PingManager(Socket);
	FP2PPingPacket* Packet = (FP2PPingPacket*)Buf;
	GLog->Logf((EName)860, TEXT("%s [P2P] ProcessUDPClientPing... Ack( %d) Key( %d) AddrSeq( %d) Addr( %s) PingType( %d) Tick( %d)"),
		appTimestamp(), (INT)Packet->Ack, Packet->Key, (INT)Packet->AddrSeq, *P2PAddrToString(To), (INT)Packet->PingType, Packet->Tick);

	if( Packet->Ack )
	{
		FP2PPingClient* Client = PingManager.GetPingClient(Packet->Key);
		if( Client )
		{
			Client->RelayPingsLeft = 0;
			INT RoundTrip = GetTickCount() - Packet->Tick;
			BYTE PingGrade;
			if( RoundTrip >= 40 )
			{
				if( RoundTrip >= 70 )
					PingGrade = RoundTrip < 100;
				else
					PingGrade = 2;
			}
			else
			{
				PingGrade = 3;
			}
			switch( Packet->PingType )
			{
			case 0:
			case 1:
				g_lpClientTcpLink->Send(194, "bd", (INT)Packet->PingType, (INT)PingGrade);
				break;
			case 2:
			case 3:
				PingManager.AddMultiplePingTime(Packet->Key, PingGrade);
				break;
			default:
				GLog->Logf(TEXT("[PING] UnkonwnPingType( Key:%d, PingType:%d)"), Packet->Key, (INT)Packet->PingType);	// sic
				break;
			}
		}
		else
		{
			GLog->Logf(TEXT(" %s [PING] Not found PingClient( Key:%d, PingType:%d)"), appTimestamp(), Packet->Key, (INT)Packet->PingType);
		}
	}
	else
	{
		Packet->Ack = 1;
		P2PManager_SendRaw(P2PManager(), (const char*)Buf, 12, (const sockaddr*)To);	// inlined 0x111D0A50
	}
}

// 0x111D7070  ClientTcpLink_12.types.h: P2PSocket_RunNatTest. If the NAT test has a result send client op155 "bdwdw"
// (NatType, public address, public port, local address, local port); otherwise arm the type-153 resend timer (50 sends every
// 100 ms, driven by the send thread) and make sure the recv thread runs.
void FP2PSocket_RunNatTest(FP2PSocket* Socket, TArray<FP2PNatTestPeer>* pPeers)
{
	FP2PHolePackQueue& HolePacks = P2PSocket_HolePacks(Socket);
	BYTE  NatType;
	INT   PublicAddress;
	WORD  PublicPort;
	INT   LocalAddress;
	WORD  LocalPort;
	if( P2PManager_GetNatTestResult(P2PManager(), pPeers, &NatType, &PublicAddress, &PublicPort, &LocalAddress, &LocalPort) )
	{
		g_lpClientTcpLink->Send(155, "bdwdw", (INT)NatType, PublicAddress, (INT)PublicPort, LocalAddress, (INT)LocalPort);
	}
	else
	{
		{
			FScopeLock ScopeLock(&HolePacks.Lock);
			HolePacks.NatTestTick = GetTickCount();
			HolePacks.NatTestLeft = 50;
			HolePacks.NatTestIntervalMs = 100;
		}
		Socket->ResumeRecvThread(1);
	}
}

// 0x111D7120  type 0 (test hole punch) arrived: answer with type 1 "db"(Key, 0) to the sender. Stack arguments, no this.
void FP2PSocket_RecvTestHolePunchingPacket(const BYTE* Packet, const sockaddr_in* From)
{
	INT Key = 0;
	HuxleyUnpack((BYTE*)Packet + 4, "d", &Key);

	sockaddr_in To;
	appMemzero(&To, sizeof(To));
	To.sin_family = AF_INET;
	To.sin_addr.s_addr = From->sin_addr.s_addr;
	To.sin_port = From->sin_port;
	P2PManager()->SendUDPNoCheckSum(To, 1, "db", Key, 0);
	GLog->Logf((EName)861, TEXT("%s [P2P] RecvTestHolePunchingPacket.. addr = %s, key = %d"), appTimestamp(), *P2PAddrToString(From), Key);
}

// 0x111D75B0  the send thread. Every 100 ms: relay keep-alive type 154 to servers with flag 2 every 5 s; while NatTestLeft > 0 a
// type-153 to servers with flag 1 every NatTestIntervalMs; then the test hole-punch packets. Exits when bThreadsRunning clears.
INT FP2PSocket_SendThreadProc(FP2PSocket* Socket)
{
	FP2PHolePackQueue& HolePacks = P2PSocket_HolePacks(Socket);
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
		FP2PSocketManager* State = P2PManager();
		if( GetTickCount() - P2PManager_LastKeepAliveTick(State) > 5000 )
		{
			State->SendToRelayServers(2, 154, "");
			P2PManager_LastKeepAliveTick(State) = GetTickCount();
		}
		if( HolePacks.NatTestLeft > 0 )
		{
			DWORD LastTick = HolePacks.NatTestTick;
			DWORD Interval = HolePacks.NatTestIntervalMs;
			DWORD TickCount = GetTickCount();
			if( Interval < TickCount - LastTick )
			{
				P2PManager()->SendToRelayServers(1, 153, "");
				HolePacks.NatTestLeft--;
				HolePacks.NatTestTick = TickCount;
			}
		}
		HolePacks.SendTestHolePunchingPackets();
		Sleep(100);
	}
	while( Socket->bThreadsRunning );
	return 0;
}

// 0x111D7750  CreateThread entry
DWORD WINAPI FP2PSocket_SendThreadEntry(void* pSocket)
{
	if( pSocket )
	{
		return FP2PSocket_SendThreadProc((FP2PSocket*)pSocket);
	}
	return 0;
}

// 0x111D8090
void FP2PSocket_CreateThreads(FP2PSocket* Socket)
{
	Socket->bThreadsRunning = 1;
	Socket->hThreadA = CreateThread(0, 0, (LPTHREAD_START_ROUTINE)FP2PSocket_SendThreadEntry, Socket, 0, 0);
	GLog->Logf(TEXT("%s [P2P] createSendThread"), appTimestamp());
	Socket->hThreadB = CreateThread(0, 0, (LPTHREAD_START_ROUTINE)P2PSocketRecvThreadEntry, Socket, 0, 0);	// 0x111D5230
	GLog->Logf(TEXT("%s [P2P] createRecvThread"), appTimestamp());
}

// 0x111D8100  dispatch on the control packet type (byte +3 of the datagram): 0 = test hole punch, 1 = its ack, 126 = NAT type
// check answer. Other types are ignored here. (Hex-Rays shows Packet/From as one 8-byte SCAgentVersion argument.)
void FP2PSocket_ProcessControlPacket(FP2PSocket* Socket, const BYTE* Packet, const sockaddr_in* From)
{
	switch( Packet[3] )
	{
	case 0:
		FP2PSocket_RecvTestHolePunchingPacket(Packet, From);
		break;
	case 1:
		P2PSocket_RecvTestACKHolePunchingPacket(Socket, Packet, From);
		break;
	case 126:
		if( P2PManager_UpdateRemoteAddr(P2PManager(), From, *(INT*)(Packet + 4), *(WORD*)(Packet + 8)) )	// the exe repeats 0x111D6E10 inline
		{
			P2PSocket_HolePacks(Socket).NatTestLeft = 0;
		}
		break;
	}
}

/*-----------------------------------------------------------------------------
	P2PSocketManager::Poll
-----------------------------------------------------------------------------*/

// 0x111D8170  called from CClientTcpLink::Tick (ClientTcpLink_11.cpp: HuxleyP2PState_Poll). Game thread only. Hex-Rays cannot
// decompile it (the epilogue pops through a check() path); logic read from the disassembly.
void HuxleyP2PState_Poll(FHuxleyP2PSharedState* SharedState)
{
	FP2PSocketManager* State = (FP2PSocketManager*)SharedState;
	P2P_GAME_THREAD_ONLY("P2PSocketManager::Poll");	// FP2PSocket.cpp:1818
	if( GWorld && GWorld->GetNetMode() != NM_DedicatedServer )
	{
		UHuxleySubsystem* pSubsystem = GET_HUXLEY_SUBSYSTEM();
		if( !pSubsystem )
		{
			check(pSubsystem);	// FP2PSocket.cpp:1826; the exe returns after the failed check
			return;
		}
		FP2PSocket* Socket = State->P2PSocket;
		if( pSubsystem->IsConnected() && Socket )	// 0x111C1660
		{
			if( pSubsystem->IsMMOState(MMO_STATE_CITY, TRUE) || pSubsystem->IsMMOState(MMO_STATE_FRONTUI, TRUE) )
			{
				HuxleySendP2PNetworkAddresses(SharedState);	// 0x111D4260
				P2PSocket_PingManager(Socket).UpdatePing();
			}
			DWORD TickCount = GetTickCount();
			if( TickCount - P2PManager_LastPingTick(State) > 1000 )
			{
				P2PSocket_PingManager(Socket).SendPacket();
				P2PManager_LastPingTick(State) = TickCount;
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	Names other modules already call (ClientTcpLink_11.cpp / ClientTcpLink_12.types.h)
-----------------------------------------------------------------------------*/

void P2PSocket_DeletePingClient(FSocket* Socket, INT nKey)						// 0x111D62B0
{
	FP2PSocket_DeletePingClient((FP2PSocket*)Socket, nKey);
}

void P2PSocket_RunNatTest(FSocket* Socket, TArray<FP2PNatTestPeer>* pPeers)		// 0x111D7070
{
	FP2PSocket_RunNatTest((FP2PSocket*)Socket, pPeers);
}

void HuxleyP2PSocket_SetOwnerPingTime(void* pPingList, INT nKey, INT nPingGrade)	// 0x111D6AE0, pPingList = socket + 0x50
{
	((FP2PPingManager*)pPingList)->AddSinglePingTimeNoLock(nKey, nPingGrade);
}

void HuxleyP2P_DestroyRoom(INT nRoomID)											// 0x111D62B0, ecx = the pre-opened socket
{
	// QUIRK (call site): OnDestroyRoomBC passes the room id as the PingClient key
	FP2PSocket_DeletePingClient(P2PManager()->P2PSocket, nRoomID);
}
