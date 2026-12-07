// HuxleyGap_10.cpp -- slice 10 of the unattributed functions in Huxley's code range (huxleygap.tags.tsv idx 694-788,
// 0x111D0E00 - 0x111DA230, 95 functions). See HuxleyGap_10.NOTES.md for the full table.
//
// What is here:
//   * 0x111D0E00-0x111D1AF0  std::list / std::map / std::allocator instantiations that the linker placed in front of fp2psocket.cpp
//     (rotations, iterators, max_size, allocate<12/20/24/48>, pair ctors, no-op stubs): generated, listed in NOTES, not written.
//   * the rest of fp2psocket.cpp that the file-assert triage missed: FP2PPingInfo::AddPingGrade, the UDPSocketHelper constructor and
//     socket creation, FP2PSocket's constructor / initState / RecvFrom, AddPingClient, P2PSocketManager::initSocket.
//   * the UHuxleyItemSystemHelper / UHuxleyItemSystem bodies that HuxleyGame_07/08 call (converters, bit masks, tune-ups, byte-stream
//     reader), the goods-stacking helpers AddGoods (0x111D9490, called by AddGoodsItem) and FindGoodsStack.
//   * the tiny UHuxleyUIWidgetList / UHuxleyUIComp_ListPresenterWidgets / UHuxleyUIBarGraph overrides (huxleyui.cpp neighbours).
//
// Definitions that need a declaration the generated headers do not have are inside RECOMP_PENDING_DECLS (HuxleyGap_10.decls).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleyGap_10.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif

// fp2psocket.cpp routines defined in FP2PSocket_03.cpp
extern void FP2PSocket_CreateThreads(FP2PSocket* Socket);																// 0x111D8090
extern void FP2PSocket_ProcessControlPacket(FP2PSocket* Socket, const BYTE* Packet, const sockaddr_in* From);			// 0x111D8100
extern void FP2PSocket_ProcessUDPClientPing(FP2PSocket* Socket, BYTE* Buf, const sockaddr_in* To);						// 0x111D6E50

// The exe prints a sockaddr_in with FInternetIpAddr::ToString(TRUE) (0x10944550, ecx = the sockaddr).
static FString Gap10AddrToString(const sockaddr_in* Addr)
{
	return ((const FInternetIpAddr*)Addr)->ToString(TRUE);
}

/*-----------------------------------------------------------------------------
	FP2PPingInfo  (fp2psocket.cpp)
-----------------------------------------------------------------------------*/

// 0x111D1B80  Adds one ping grade to the running average. A grade above 3 (or an empty record) restarts the average with this grade.
// If the sum or the count would overflow an INT the average is collapsed to two samples (0x111D1B80 keeps the old count in a local:
// the new sum is Grade + OldSum / OldCount, the count becomes 2; with a non-positive old count the sum is Grade + 4).
void FP2PPingInfo::AddPingGrade(INT PingGrade)
{
	if( PingGrade <= 3 && PingCount != 0 )
	{
		INT OldSum = PingSum;
		INT OldCount = PingCount;
		if( OldSum + PingGrade < 0 || OldCount + 1 < 0 )
		{
			if( OldCount <= 0 )
			{
				PingSum = PingGrade + 4;
				PingCount = 2;
			}
			else
			{
				PingCount = 2;
				PingSum = PingGrade + OldSum / OldCount;
			}
		}
		else
		{
			PingCount = OldCount + 1;
			PingSum = OldSum + PingGrade;
		}
	}
	else
	{
		PingSum = PingGrade;
		PingCount = 1;
	}
}

/*-----------------------------------------------------------------------------
	UDPSocketHelper  (fp2psocket.cpp; FUDPSocketHelper in FP2PSocket_01.types.h)
-----------------------------------------------------------------------------*/

// 0x111D1BF0  Is Socket a socket of type ExpectedType (SOCK_DGRAM = 2 in every caller)? getsockopt(SO_TYPE); when the call fails the
// error is logged and a fixed list of WSA errors (WSAEBADF 10009 is NOT in it) answers "no"; every other error falls through to
// comparing the (unwritten, still INVALID_SOCKET) value, i.e. "no" unless ExpectedType == -1.
UBOOL P2PSocket_IsSocketOfType(SOCKET Socket, INT ExpectedType)
{
	if( Socket == INVALID_SOCKET )
	{
		return 0;
	}
	SOCKET Type = INVALID_SOCKET;
	INT OptLen = 4;
	if( getsockopt(Socket, SOL_SOCKET, SO_TYPE, (char*)&Type, &OptLen) != -1 )
	{
		return ExpectedType == (INT)Type;
	}
	INT Error = WSAGetLastError();
	GLog->Logf(TEXT("%s The socket( %d) type( %d) is not equal to %d..Err:%d"), appTimestamp(), (INT)Socket, (INT)Type, ExpectedType, Error);
	switch( Error )
	{
	case 10014:		// WSAEFAULT
	case 10022:		// WSAEINVAL
	case 10036:		// WSAEINPROGRESS
	case 10038:		// WSAENOTSOCK
	case 10042:		// WSAENOPROTOOPT
	case 10050:		// WSAENETDOWN
	case 10052:		// WSAENETRESET
	case 10057:		// WSAENOTCONN
	case 10093:		// WSANOTINITIALISED
		return 0;
	default:
		return ExpectedType == (INT)Type;
	}
}

// 0x111D1CF0  constructor. The two FCriticalSection members (vtable + InitializeCriticalSection + spin count 0xFA0, once at +0x24 and
// once at +0x40) and the empty relay-server array are built by the member constructors; the body only clears the fields.
// Pad06 (+0x06) is not written by the exe.
FUDPSocketHelper::FUDPSocketHelper()
{
	hSocket = INVALID_SOCKET;
	Port = 0;
	NATType = 0;
	Unknown1C = 0;
	Unknown20 = 0;
	LocalIP = 0;
}

// 0x111D1D70  Creates the UDP socket and binds it to INADDR_ANY:Port. QUIRK: on every failure path the socket is closed but hSocket
// keeps the closed handle (it is only -1 when socket() itself failed); createSocket (0x111D3860) relies on the return value.
UBOOL FUDPSocketHelper::TryCreateSocket(INT bReuseAddr)
{
	GLog->Logf(TEXT("try to create P2PSocket( Port:%d, ReuseAddr:%d).."), (INT)Port, bReuseAddr);
	hSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if( hSocket == INVALID_SOCKET )
	{
		return 0;
	}
	INT OptVal = bReuseAddr;
	if( setsockopt(hSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&OptVal, sizeof(OptVal)) == -1 )
	{
		GLog->Logf(TEXT("%s [P2P] Failed to set SetReuseOption.."), appTimestamp());
		closesocket(hSocket);
		return 0;
	}
	sockaddr_in Name;
	appMemzero(&Name, sizeof(Name));		// the exe leaves sin_zero unwritten
	Name.sin_family = AF_INET;
	Name.sin_addr.s_addr = htonl(0);
	Name.sin_port = htons(Port);
	if( bind(hSocket, (const sockaddr*)&Name, sizeof(Name)) != -1 )
	{
		return 1;
	}
	GLog->Logf(TEXT("%s [P2P] Socket Bind Error( Port:%d, ReuseAddr:%d).."), appTimestamp(), (INT)Port, bReuseAddr);
	closesocket(hSocket);
	return 0;
}

// 0x111D1EC0  Is Address (family, port, address compared; sin_zero ignored) already in the relay-server table? (name ours)
UBOOL FUDPSocketHelper_HasRelayServer(const FUDPSocketHelper* Helper, const sockaddr_in* Address)
{
	for( INT Index = 0; Index < Helper->RelayServers.Num(); Index++ )
	{
		const sockaddr_in& Server = Helper->RelayServers(Index).Address;
		if( Server.sin_addr.s_addr == Address->sin_addr.s_addr && Server.sin_port == Address->sin_port && Server.sin_family == Address->sin_family )
		{
			return 1;
		}
	}
	return 0;
}

// 0x111D1F10  The same search for (Address, HostPort): builds an AF_INET sockaddr with htons(HostPort) first. No callers in the exe
// (the only reference is the unattributed 0x111D1F70 area). (name ours)
UBOOL FUDPSocketHelper_HasRelayServerAddr(const FUDPSocketHelper* Helper, DWORD Address, WORD HostPort)
{
	sockaddr_in Key;
	appMemzero(&Key, sizeof(Key));
	Key.sin_family = AF_INET;
	Key.sin_addr.s_addr = Address;
	Key.sin_port = htons(HostPort);
	return FUDPSocketHelper_HasRelayServer(Helper, &Key);
}

/*-----------------------------------------------------------------------------
	FP2PSocket / FP2PPingManager  (fp2psocket.cpp)
-----------------------------------------------------------------------------*/

// 0x111D82D0  FP2PPingManager::AddPingClient. Registers a peer to ping unless the key is already present; the new client is
// built in place of 0x111D0840 (FP2PPingClient constructor, listed in NOTES as a gap function of slice 09 - reproduced here so that
// this file does not depend on its name). SendPacket runs under the same clients lock (a recursive FCriticalSection).
// QUIRK: an allocation failure is not handled (the exe dereferences the NULL client).
static FP2PPingClient* Gap10ConstructPingClient(void* Memory, INT Key, DWORD OuternalIP, WORD OuternalPort, DWORD InternalIP, WORD InternalPort,
                                                INT bCanListener, BYTE PingType, INT bIsMyInfo)
{
	FP2PPingClient* Client = (FP2PPingClient*)Memory;
	Client->Key = Key;
	appMemzero(&Client->OuternalAddress, sizeof(sockaddr_in));
	Client->OuternalAddress.sin_family = AF_INET;
	appMemzero(&Client->InternalAddress, sizeof(sockaddr_in));
	Client->InternalAddress.sin_family = AF_INET;
	Client->PingType = PingType;			// Pad29 is not written
	Client->bCanListener = bCanListener;
	Client->bIsMyInfo = bIsMyInfo;
	Client->LastSendTick = 0;
	Client->RelayPingsLeft = (PingType != 3) ? 20 : 0;		// type 3 = account-server ping: no relayed pings
	Client->OuternalAddress.sin_addr.s_addr = OuternalIP;
	Client->OuternalAddress.sin_port = htons(OuternalPort);
	Client->InternalAddress.sin_port = htons(InternalPort);
	Client->InternalAddress.sin_addr.s_addr = InternalIP;
	return Client;
}

void FP2PPingManager_AddPingClient(FP2PPingManager* Manager, INT Key, INT OuternalIP, WORD OuternalPort, INT InternalIP, WORD InternalPort,
                                   INT bCanListener, BYTE PingType, INT bIsMyInfo)
{
	FScopeLock ScopeLock(&Manager->ClientsLock);	// 0x109018D0
	if( Manager->PingClients.Find(Key) == Manager->PingClients.Head )	// 0x111D5980
	{
		void* Memory = appMalloc(sizeof(FP2PPingClient), 8);	// 56 bytes
		FP2PPingClient* Client = Gap10ConstructPingClient(Memory, Key, (DWORD)OuternalIP, OuternalPort, (DWORD)InternalIP, InternalPort,
		                                                  bCanListener, PingType, bIsMyInfo);	// 0x111D0840
		P2PPingClientMap_Insert(&Manager->PingClients, Client->Key, Client);	// 0x111D58C0
		FString InternalText = Gap10AddrToString(&Client->InternalAddress);
		FString OuternalText = Gap10AddrToString(&Client->OuternalAddress);
		GLog->Logf((EName)860, TEXT("%s [P2P] Added PingClient< Key:%d, OuternalAddr:%s, InternalAddr:%s, CanListener:%d, PingType:%d, IsMyInfo:%d>"),
			appTimestamp(), Client->Key, *OuternalText, *InternalText, Client->bCanListener, (INT)Client->PingType, Client->bIsMyInfo);
		Manager->SendPacket();	// 0x111D7770
	}
}

// 0x111D8480  FP2PSocket::initState: forgets the threads, relay target, host relay and relay routes and starts the send and receive
// threads again. The thread handles are cleared, not closed (the caller has stopped the threads and closed them before).
void FP2PSocket_InitState(FP2PSocket* Socket)
{
	Socket->hThreadA = 0;
	Socket->hThreadB = 0;
	Socket->bThreadsRunning = 0;
	Socket->RelayIP = 0;
	Socket->RelayPort = 0;
	Socket->P2PFlag = 0;
	Socket->Unknown10C = 0;
	Socket->MyRelayState = 0;
	Socket->HostPID = 0;
	FP2PRelayRouteMap& Routes = P2PSocket_RelayRoutes(Socket);
	P2PTreeFreeSubtree(Routes.Head->Parent);		// 0x111D23C0
	Routes.Head->Parent = Routes.Head;
	Routes.Size = 0;
	Routes.Head->Left = Routes.Head;
	Routes.Head->Right = Routes.Head;
	*(DWORD*)&Socket->Unknown124 = 0;		// Unknown124 + HostPort, one dword store
	Socket->HostAddr = 0;
	appMemzero(Socket->Unknown12C, sizeof(Socket->Unknown12C));
	if( !GIsRequestingExit )
	{
		GLog->Logf(TEXT("[P2P] SuspendRecvThread( %d)"), 0);
	}
	Socket->bRecvResumed = 0;
	FP2PSocket_CreateThreads(Socket);		// 0x111D8090
	GLog->Logf(TEXT("%s [P2P] FP2PSocket::initState()"), appTimestamp());
}

// 0x111D89A0  FP2PSocket constructor (328 bytes). The exe stores &FP2PSocket::vftable (0x11FA15EC) at +0; the generated header
// models +0 as Unknown00. Sub-objects at +0x18 (hole-pack queue) and +0x50 (ping manager) are built in place because the header
// declares them as raw byte arrays. The FURL at +0xB0 overlays the tail of the ping-manager array, RelayAddrText (+0xBC, = FURL.Host)
// and the dwords up to +0xF4. QUIRK: HolePackQueue.NatTestTick (+0x2C) and the list proxy (+0x18) are not initialised.
// The exe's FP2PSocket derives from FSocketWin (vtable 0x11FA15EC): slot 0 deleting destructor 0x111D6B70, slot 8 SendTo 0x111D6BB0,
// slot 10 RecvFrom 0x111D8540, every other slot FSocketWin's. The header models the class without C++ bases, so the vtable comes from
// this shim (same layout: +0 vptr, +4 SocketType, +8 SOCKET) and the constructor stores it at +0. Callers use it as an FSocket*
// (the receive thread's RecvFrom, the net driver's SendTo); with +0 left at 0 the receive thread crashed (null vtable read +0x28).
UBOOL FP2PSocket_SendTo(FP2PSocket* Socket, const BYTE* Src, INT Size, INT& BytesSent, const FInternetIpAddr& To);	// FP2PSocket_03.cpp
void  FP2PSocket_Destruct(FP2PSocket* Socket);	// FP2PSocket_03.cpp
class FP2PSocketVTableShim : public FSocketWin
{
public:
	FP2PSocketVTableShim() : FSocketWin(INVALID_SOCKET, SOCKTYPE_Datagram) {}
	virtual ~FP2PSocketVTableShim()
	{
		FP2PSocket_Destruct((FP2PSocket*)this);		// 0x111D6580, then ~FSocketWin (closes +8) like the exe
	}
	virtual UBOOL SendTo(const BYTE* Data, INT Count, INT& BytesSent, const FInternetIpAddr& Destination)
	{
		return FP2PSocket_SendTo((FP2PSocket*)this, Data, Count, BytesSent, Destination);
	}
	virtual UBOOL RecvFrom(BYTE* Data, INT BufferSize, INT& BytesRead, FInternetIpAddr& Source)
	{
		return FP2PSocket_RecvFrom((FP2PSocket*)this, Data, BufferSize, BytesRead, Source);
	}
};

static INT P2PSocketVTable()
{
	// a never-freed prototype, so no static destructor runs a P2P teardown on it at exit
	static INT VTable = *(INT*)new FP2PSocketVTableShim();
	return VTable;
}

FP2PSocket::FP2PSocket(SOCKET InSocket, INT bFlag)
{
	Unknown04 = bFlag;
	hSocket = InSocket;
	Unknown00 = P2PSocketVTable();		// exe: &FP2PSocket::vftable (FP2PSocketVTableShim above)
	FP2PHolePackQueue& HolePacks = P2PSocket_HolePacks(this);
	HolePacks.Head = P2PListNewHead<FP2PHolePackNode>();		// 0x111D3130
	HolePacks.Size = 0;
	new(&HolePacks.Lock) FCriticalSection();		// vtable at +0x24, InitializeCriticalSection(+0x28), spin count 0xFA0
	HolePacks.NextKey = 0;
	HolePacks.NatTestLeft = 0;
	HolePacks.NatTestIntervalMs = 0;
	new(&P2PSocket_PingManager(this)) FP2PPingManager();		// 0x111D6A20
	new((BYTE*)this + 0xB0) FURL(NULL);
	FP2PRelayRouteMap& Routes = P2PSocket_RelayRoutes(this);
	{
		// 0x111D3750: a 48-byte head node, IsNil = 1, all three links pointing at itself
		FP2PRelayRouteNode* Head = (FP2PRelayRouteNode*)appMalloc(sizeof(FP2PRelayRouteNode), 8);
		if( Head )
		{
			Head->Left = NULL;
			Head->Parent = NULL;
			Head->Right = NULL;
			Head->Color = 1;
			Head->IsNil = 0;
		}
		Routes.Head = Head;
		Head->IsNil = 1;
		Head->Parent = Head;
		Head->Left = Head;
		Head->Right = Head;
	}
	Routes.Size = 0;
	appMemzero(&RelaySockAddr, sizeof(RelaySockAddr));
	RelaySockAddr.sin_family = AF_INET;
	FP2PSocket_InitState(this);
}

// 0x111D8540  FSocket::RecvFrom of the P2P socket (vtable slot 10): one datagram from the manager's UDP socket, decoded by its LAST
// byte (the packet type the sender appended; see SendTo / SendUDP):
//   0 hole-punch control packet [..,type at +3]  -> FP2PSocket_ProcessControlPacket, reports "no data" (WSAEWOULDBLOCK)
//   1 game packet through a relay: payload + {address, port} of the real sender + 1 byte -> Source is replaced by that sender and the
//     route {sender -> relay} is remembered (unless MyRelayState is set)
//   2 direct game packet: payload + 1 byte
//   3 relay keep-alive: answered with a type-154 packet, reports "no data"
//   4 client ping, exactly 12 bytes -> ProcessUDPClientPing, reports "no data"
//   5 client ping through a relay: {address, port} + 12 bytes (19 on the wire) -> ProcessUDPClientPing with the embedded sender
//   other: whole datagram is payload
// QUIRKS: the datagram is received into a 584-byte buffer of which 583 bytes are cleared; recvfrom is asked for BufferSize + 7 bytes and
// the payload is copied to Data with no limit, so a default/type-0 datagram can write up to 7 bytes past BufferSize. A zero-length
// datagram reads Buf[-1]. The "TypeSize" printed by the relayed-ping error is 18 while the check is for 19. The lock held around
// recvfrom is the manager's SendLock (+0x28).
UBOOL FP2PSocket_RecvFrom(FP2PSocket* Socket, BYTE* Data, INT BufferSize, INT& BytesRead, FInternetIpAddr& Source)
{
	BYTE Buf[584];
	appMemzero(Buf, 583);
	FP2PSocketManager* Manager = P2PManager();
	INT FromLen = 16;
	sockaddr_in* From = (sockaddr_in*)&Source;
	Manager->SendLock.Lock();
	INT Received = recvfrom(Manager->hSocket, (char*)Buf, BufferSize + 7, 0, (sockaddr*)From, &FromLen);
	Manager->SendLock.Unlock();
	BytesRead = Received;
	if( Received < 0 )
	{
		return 0;
	}
	switch( (&Buf[0])[Received - 1] )
	{
	case 0:
		appMemcpy(Data, Buf, Received);
		GLog->Logf((EName)861, TEXT("%s [P2P] Recv HOLEPUNCH_PACK.. Type:%d, SrcAddr:%s"), appTimestamp(), (INT)Buf[3], *Gap10AddrToString(From));
		FP2PSocket_ProcessControlPacket(Socket, Buf, From);		// 0x111D8100
		WSASetLastError(WSAEWOULDBLOCK);
		return 0;
	case 1:
		{
			BytesRead = Received - 7;
			appMemcpy(Data, Buf, BytesRead);
			sockaddr_in RelayAddress = *From;		// 0x1093E8D0 copy (FInternetIpAddr copy constructor)
			DWORD SenderAddress = *(DWORD*)&Buf[BytesRead];
			WORD SenderPort = *(WORD*)&Buf[BytesRead + 4];
			From->sin_addr.s_addr = SenderAddress;
			From->sin_port = SenderPort;
			if( !Socket->MyRelayState )
			{
				struct { INT Port; DWORD Address; } Key = { (INT)SenderPort, SenderAddress };
				if( !P2PSocket_FindRelayPeer(Socket->RelayMap, &Key) )		// 0x111D5B10; the exe compares the iterator with end()
				{
					sockaddr_in Route;
					appMemzero(&Route, sizeof(Route));
					Route.sin_family = AF_INET;		// pair ctor 0x111D28E0 forces 2, port and address come from the relay
					Route.sin_port = RelayAddress.sin_port;
					Route.sin_addr.s_addr = RelayAddress.sin_addr.s_addr;
					P2PRelayRouteMap_Insert(&P2PSocket_RelayRoutes(Socket), ((QWORD)SenderAddress << 32) | (DWORD)SenderPort, Route);	// 0x111D5A30
				}
			}
			return 1;
		}
	case 2:
		BytesRead = Received - 1;
		appMemcpy(Data, Buf, BytesRead);
		return 1;
	case 3:
		BytesRead = 0;
		GLog->Logf((EName)860, TEXT("%s [P2P] RecvUDPKeepAlive... RelayServerAddr( %s)"), appTimestamp(), *Gap10AddrToString(From));
		Manager = P2PManager();
		Manager->SendUDP(*From, 154, "");		// 0x111D3C00; format string 0x11F9E85E is empty
		WSASetLastError(WSAEWOULDBLOCK);
		return 0;
	case 4:
		if( Received == 12 )
		{
			FP2PSocket_ProcessUDPClientPing(Socket, Buf, From);		// 0x111D6E50
		}
		else
		{
			GLog->Logf(TEXT("%s [P2P] UDPClientPacketSize Error( Source:%s, TypeSize:%d, ReadBytes:%d)"), appTimestamp(), *Gap10AddrToString(From), 12, BytesRead);
		}
		BytesRead = 0;
		WSASetLastError(WSAEWOULDBLOCK);
		return 0;
	case 5:
		if( Received == 19 )
		{
			From->sin_addr.s_addr = *(DWORD*)Buf;
			From->sin_port = *(WORD*)&Buf[4];
			FP2PSocket_ProcessUDPClientPing(Socket, &Buf[6], From);		// 0x111D6E50
		}
		else
		{
			GLog->Logf(TEXT("%s [P2P] RelayUDPClientPacketSize Error( Source:%s, TypeSize:%d, ReadBytes:%d)"), appTimestamp(), *Gap10AddrToString(From), 18, BytesRead);
		}
		BytesRead = 0;
		WSASetLastError(WSAEWOULDBLOCK);
		return 0;
	default:
		appMemcpy(Data, Buf, Received);
		return 1;
	}
}

// 0x111D8990  FP2PSocket::AddPingClient: forwards to the ping manager at +0x50. The exe passes bCanListener as a full dword and
// PingType as a char. (Name from ClientTcpLink_12.types.h.)
void P2PSocket_AddPingClient(FSocket* Socket, INT nKey, INT nOuternalIP, WORD wOuternalPort, INT nInternalIP, WORD wInternalPort,
                             BYTE byCanListener, INT nPingType, INT bIsMyInfo)
{
	FP2PPingManager_AddPingClient(&P2PSocket_PingManager((FP2PSocket*)Socket), nKey, nOuternalIP, wOuternalPort, nInternalIP, wInternalPort,
	                              byCanListener, (BYTE)nPingType, bIsMyInfo);		// 0x111D82D0
}

// 0x111D8AB0  P2PSocketManager::initSocket: reads [URL] Port from the engine ini, (re)creates the UDP socket and builds or resets the
// FP2PSocket. An existing FP2PSocket is stopped first; if either socket handle is no longer a datagram socket the manager's socket is
// created again and handed to the FP2PSocket. Always returns 1. QUIRK: the exe pushes one stray argument (ebx) to StopRecvThread.
UBOOL P2PSocketManager_InitSocket(FHuxleyP2PSharedState* SharedState)
{
	FP2PSocketManager* Manager = (FP2PSocketManager*)SharedState;
	INT Port = 0;
	GConfig->GetInt(TEXT("URL"), TEXT("Port"), Port, GEngineIni);
	GLog->Logf(TEXT("%s [P2P] Begin of P2PSocketManager::initSocket( Port:%d)"), appTimestamp(), Port);
	if( Manager->P2PSocket )
	{
		Manager->P2PSocket->StopRecvThread();		// 0x111CF8A0
		UBOOL bManagerSocketOK = P2PSocket_IsSocketOfType(Manager->hSocket, SOCK_DGRAM);
		UBOOL bP2PSocketOK = P2PSocket_IsSocketOfType(Manager->P2PSocket->hSocket, SOCK_DGRAM);
		if( !bManagerSocketOK || !bP2PSocketOK )
		{
			GLog->Logf(TEXT("%s [P2P] Socket handle is not valid. ( Manager.Socket:%d, FP2PSocket.Socket:%d)"), appTimestamp(), bManagerSocketOK, bP2PSocketOK);
			Manager->createSocket(Port);		// 0x111D3860
			Manager->P2PSocket->hSocket = Manager->hSocket;
		}
		FP2PSocket_InitState(Manager->P2PSocket);		// 0x111D8480
	}
	else
	{
		Manager->createSocket(Port);
		void* Memory = appMalloc(sizeof(FP2PSocket), 8);		// 328 bytes
		Manager->P2PSocket = Memory ? new(Memory) FP2PSocket(Manager->hSocket, 1) : NULL;
	}
	sockaddr_in Local;
	appMemzero(&Local, sizeof(Local));
	Local.sin_family = AF_INET;
	Local.sin_port = htons(Manager->Port);
	Local.sin_addr.s_addr = Manager->LocalIP;
	GLog->Logf(TEXT("%s [P2P] End of P2PSocketManager::initSocket( %s)"), appTimestamp(), *Gap10AddrToString(&Local));
	return 1;
}

// 0x111D8AB0 as ClientTcpLink_11.cpp calls it
void HuxleyP2PState_InitSocket(FHuxleyP2PSharedState* State)
{
	P2PSocketManager_InitSocket(State);
}

// 0x111D9F90 / 0x111D9FA0  one-field setters for the dwords at +0x30 / +0x34 (the FP2PPingClient LastSendTick / RelayPingsLeft slots);
// stdcall thiscall, return the value stored. Unreferenced - owner and meaning are a guess.
INT FP2PPingClient_SetLastSendTick(FP2PPingClient* Client, INT Tick)
{
	Client->LastSendTick = Tick;
	return Tick;
}

INT FP2PPingClient_SetRelayPingsLeft(FP2PPingClient* Client, INT Count)
{
	Client->RelayPingsLeft = Count;
	return Count;
}

/*-----------------------------------------------------------------------------
	UHuxleyItemSystem / UHuxleyItemSystemHelper  (huxleygame.cpp)
-----------------------------------------------------------------------------*/

// 0x111D8D70  [UHuxleyItemSystem::GetTuneUp] one 4-bit nibble of the tune-up word. The shift count is a byte multiplied by 4 and masked
// to 5 bits by the CPU (positions >= 8 wrap).
INT UHuxleyItemSystem::GetTuneUp(INT TuneUps, INT Pos)
{
	return (TuneUps >> ((4 * Pos) & 0x1F)) & 0xF;
}

// 0x111D8CA0  durability not 100 and limit time not -1 on an armor/weapon (0x11425AE0), as a byte
UBOOL UHuxleyItemSystemHelper::IsRepairable(FGenericItem& Item)
{
	return (BYTE)Huxley_IsRepairable(&Item);
}

// 0x111D8CC0
void UHuxleyItemSystemHelper::ConvertGeneric2Armor(FGenericItem Generic, FItemArmor& Armor)
{
	Huxley_ConvertGeneric2Armor(&Generic, &Armor);		// 0x11425800
}

// 0x111D8CE0
void UHuxleyItemSystemHelper::ConvertGeneric2Weapon(FGenericItem Generic, FItemWeapon& Weapon)
{
	Huxley_ConvertGeneric2Weapon(&Generic, &Weapon);		// 0x11425740
}

// 0x111D8D00  non-virtual (HuxleyGame_08.decls)
void UHuxleyItemSystemHelper::ConvertWeapon2Generic(FItemWeapon Weapon, FGenericItem& Generic)
{
	Huxley_ConvertWeapon2Generic(&Weapon, &Generic);	// 0x114257A0
}

// 0x111D8D20  non-virtual (HuxleyGame_08.decls)
void UHuxleyItemSystemHelper::ConvertArmor2Generic(FItemArmor Armor, FGenericItem& Generic)
{
	Huxley_ConvertArmor2Generic(&Armor, &Generic);		// 0x11425880
}

// 0x111D8D40  the "battle" inventory bit mask: bits 1, 3, 4 and 6 (inventories 1, 3, 4, 6)
INT UHuxleyItemSystemHelper::GetInvenBitMaskBattle()
{
	return 90;
}

// 0x111D8D50  the "MMO other" inventory bit mask: bit 4
INT UHuxleyItemSystemHelper::GetInvenBitMaskMMOOther()
{
	return 16;
}

// 0x111D8D60
INT UHuxleyItemSystemHelper::GetItemDurability(FGenericItem Item)
{
	return Huxley_GetItemDurability(&Item);		// 0x11425CE0
}

// 0x111D92B0  reads one 32-byte FGenericItem from the byte array at nOffset and advances nOffset. thiscall, Data/nOffset/Item by pointer.
UBOOL UHuxleyItemSystemHelper::ByteStream2GenericItem(const TArray<BYTE>& Data, INT& nOffset, FGenericItem& Item)
{
	if( Data.Num() < nOffset + 32 )
	{
		return 0;
	}
	appMemcpy(&Item, (const BYTE*)Data.GetData() + nOffset, 32);
	nOffset += 32;
	return 1;
}

// 0x111D9310  free function, no callers. Builds {nItemID, nCount = 10 (0xA), inventory, cell} and runs 0x11116470 on it.
INT HuxleyItem_AddDefaultItem(BYTE bInventory, BYTE bCell, INT nItemID, FPlayerItem2* pStore)
{
	FGenericItem Item;
	appMemzero(&Item, sizeof(Item));
	Item.nItemID = nItemID;
	Item.nCount = 10;
	Item.bInventoryIndex = bInventory;
	Item.bInventoryCell = bCell;
	return Huxley_AddItem(&Item, pStore);
}

// 0x111D9410  Look for a stack of nItemID that can still take more: the first cell of the inventory whose nGeneral1 (the stored amount
// minus one) is below nMaxAmountField. The scan trusts bSize (it does not use List.Num()). When pOutGoods is given the cell is converted to it.
INT ItemSystemHelper_FindGoodsStack(FPlayerItem2* pStore, BYTE bInventory, INT nItemID, INT nMaxAmountField, FItemGoods* pOutGoods)
{
	if( bInventory >= 7 || !nItemID )
	{
		return -1;
	}
	FItemInventory& Inventory = pStore->Inventories[bInventory];
	INT Size = Inventory.bSize;
	if( !Size )
	{
		return -1;
	}
	FGenericItem* Cells = Inventory.List.GetTypedData();
	INT Index = 0;
	while( nItemID != Cells[Index].nItemID || Cells[Index].nGeneral1 >= nMaxAmountField )
	{
		if( ++Index >= Size )
		{
			return -1;
		}
	}
	if( pOutGoods )
	{
		Huxley_Generic2Goods(&Cells[Index], pOutGoods);		// 0x11425900
	}
	return Index;
}

// 0x111D9490  Add nAmount of a goods item (nMaxAcc = the stack limit). With room in an existing stack the amount is added there
// (0x11116400 rewrites the cell), otherwise the first empty cell of the inventory gets a new stack with nGeneral1 = nAmount - 1.
// Returns the cell, -1 when the amount is out of range or there is no room. A full-size request (nAmount == nMaxAcc) never joins a stack.
INT ItemSystemHelper_AddGoods(FPlayerItem2* pStore, BYTE bInventory, INT nItemID, INT nAmount, INT nMaxAcc)
{
	if( nAmount < 1 || nAmount > nMaxAcc )
	{
		return -1;
	}
	FItemGoods Goods;
	appMemzero(&Goods, sizeof(Goods));
	INT Cell;
	if( nMaxAcc == nAmount || (Cell = ItemSystemHelper_FindGoodsStack(pStore, bInventory, nItemID, nMaxAcc - nAmount, &Goods)) == -1 )
	{
		if( bInventory >= 7 )
		{
			return -1;
		}
		FItemInventory& Inventory = pStore->Inventories[bInventory];
		INT Size = Inventory.bSize;
		if( Size < Inventory.bCount + 1 || !Size )
		{
			return -1;
		}
		FGenericItem* Cells = Inventory.List.GetTypedData();
		BYTE EmptyCell = 0;
		for( BYTE Index = 0; ; )
		{
			if( !Cells[Index].nItemID )
			{
				EmptyCell = Index;
				break;
			}
			if( ++Index >= Size )
			{
				return -1;
			}
		}
		FGenericItem NewItem;
		appMemzero(&NewItem, sizeof(NewItem));
		NewItem.nItemID = nItemID;
		NewItem.bInventoryIndex = bInventory;
		NewItem.bInventoryCell = EmptyCell;
		NewItem.nGeneral1 = nAmount - 1;		// *(DWORD*)0x114255C0(&NewItem), = NewItem + 0x14
		Huxley_AddItem(&NewItem, pStore);		// 0x11116470; the result is ignored
		return EmptyCell;
	}
	Goods.nAmount += nAmount;
	FGenericItem Updated;
	appMemzero(&Updated, sizeof(Updated));
	Huxley_Goods2Generic(&Goods, &Updated);		// 0x11425950
	Huxley_UpdateItem(&Updated, pStore);		// 0x11116400
	return Cell;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIWidgetList / UHuxleyUIInputBindingList / UHuxleyUIComp_ListPresenterWidgets / UHuxleyUIBarGraph
	(huxleyui.cpp neighbours)
-----------------------------------------------------------------------------*/

// 0x111DA050  vtable +816 (slot 204): hand the call to the list's presenter (CellDataComponent, exe +0x634) - `jmp` through its vtable +380
// (slot 95 = ListPresenterWidgets::GetElementWidgets) with the arguments unchanged. UHuxleyUIInputBindingList shares the slot.
void UHuxleyUIWidgetList::GetElementWidgets(INT ElementIndex, TArray<UUIObject*>& Widgets)
{
	((UHuxleyUIComp_ListPresenterWidgets*)CellDataComponent)->GetElementWidgets(ElementIndex, Widgets);
}

// 0x111DA060  vtable +824 (slot 206): the element's container (presenter vtable +384, GetElementContainer) and, when there is one,
// UUIScreenObject::FindChild(Tag, bRecursive) (0x10CEF520) on it; NULL otherwise.
UUIObject* UHuxleyUIWidgetList::FindElementWidget(INT ElementIndex, FName Tag, UBOOL bRecursive)
{
	UUIContainer* Container = ((UHuxleyUIComp_ListPresenterWidgets*)CellDataComponent)->GetElementContainer(ElementIndex);
	if( Container )
	{
		return Container->FindChild(Tag, bRecursive);
	}
	return NULL;
}

// 0x111DA0A0  vtable +828 (slot 207): `jmp` to this's vtable +752 (slot 188 = UUIList::InsertElement) with the same arguments.
INT UHuxleyUIWidgetList::InsertElementWidget(INT ElementToInsert, INT InsertIndex, UBOOL bSkipSorting)
{
	return InsertElement(ElementToInsert, InsertIndex, bSkipSorting);
}

#if RECOMP_PENDING_DECLS
// UHuxleyUIComp_ListPresenterWidgets overrides of UUIComp_ListPresenter slots. Slot names: the reference header declares InsertElement
// first (confirmed as slot 70 by HuxleyUI_10.cpp) and the order of its virtuals fits every slot below; the two ClearCellBinding overloads
// are in MSVC's reverse declaration order (slot 91 = the INT overload, `retn 4`; slot 92 = the FName overload, `retn 8`).

// 0x111DA0C0  vtable +288 (slot 72)
UBOOL UHuxleyUIComp_ListPresenterWidgets::SwapElements(INT IndexA, INT IndexB)
{
	return TRUE;
}

// 0x111DA0D0  vtable +292 (slot 73): leaves out_OverrideState untouched
UBOOL UHuxleyUIComp_ListPresenterWidgets::GetOverrideMenuState(INT ElementIndex, UClass*& out_OverrideState)
{
	return TRUE;
}

// 0x111DA0E0  vtable +296 (slot 74): `jmp` to this's vtable +372 (slot 93 = ClearElementInstances)
void UHuxleyUIComp_ListPresenterWidgets::RefreshElementSchema()
{
	ClearElementInstances();
}

// 0x111DA100  vtable +308 (slot 77): empty
void UHuxleyUIComp_ListPresenterWidgets::OnListStyleChanged(EUIListElementState ElementState)
{
}

// 0x111DA110  vtable +312 (slot 78): empty
void UHuxleyUIComp_ListPresenterWidgets::OnListMenuStateChanged(EUIListElementState ElementState)
{
}

// 0x111DA120  vtable +316 (slot 79): empty (the widgets draw themselves)
void UHuxleyUIComp_ListPresenterWidgets::Render_List(FCanvas* Canvas)
{
}

// 0x111DA190  vtable +340 (slot 85): empty
void UHuxleyUIComp_ListPresenterWidgets::ApplyElementFormatting(INT ElementIndex, FRenderParameters& Parameters)
{
}

// 0x111DA1A0  vtable +348 (slot 87): empty
void UHuxleyUIComp_ListPresenterWidgets::Render_ListElement(FCanvas* Canvas, INT ElementIndex, FRenderParameters& Parameters)
{
}

// 0x111DA1E0  vtable +364 (slot 91)
UBOOL UHuxleyUIComp_ListPresenterWidgets::ClearCellBinding(INT BindingIndex)
{
	return TRUE;
}

// 0x111DA1D0  vtable +368 (slot 92)
UBOOL UHuxleyUIComp_ListPresenterWidgets::ClearCellBinding(FName CellDataBinding)
{
	return TRUE;
}

// 0x111DA230  vtable +436 (slot 109 = Initialize): base Initialize (0x10D0E4B0), then virtual +728 (slot 182 = StoreDefaultBarState)
void UHuxleyUIBarGraph::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	Super::Initialize(inOwnerScene, inOwner);
	StoreDefaultBarState();
}
#endif

// Layout checks against the retail exe (IDA HuxleyMMOGame_2010-06-21).
template<int Ours, int Exe> struct HxGap10LayoutIs { static_assert(Ours == Exe, "layout differs from the exe"); };
template struct HxGap10LayoutIs<sizeof(FP2PSocketVTableShim), 12>;  // vptr, SocketType, SOCKET = FP2PSocket +0/+4/+8; the shim is only built to read its vptr
template struct HxGap10LayoutIs<sizeof(FSocketWin), 12>;
template struct HxGap10LayoutIs<STRUCT_OFFSET(FP2PSocket, Unknown00), 0>;
template struct HxGap10LayoutIs<STRUCT_OFFSET(FP2PSocket, Unknown04), 4>;
template struct HxGap10LayoutIs<STRUCT_OFFSET(FP2PSocket, hSocket), 8>;
template struct HxGap10LayoutIs<sizeof(FP2PSocket), 328>;  // ctor 0x111D89A0
