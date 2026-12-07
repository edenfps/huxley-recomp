// FP2PSocket_01.cpp - fp2psocket.cpp reconstruction, slice 01 (idx 1-58, 0x111D1F70 - 0x111D4140, fp2psocket.c lines 1-1838).
// 58 functions: 15 are real code (written below), 43 are MSVC9 STL / compiler-generated and only listed in
// FP2PSocket_01.NOTES.md (std::list / std::map node, iterator and erase instantiations, length_error / out_of_range copy
// constructors, a TArray<36-byte>::operator=, trivial allocator copy constructors).
//
// The real code is the UDPSocketHelper base of the P2P socket manager (UDP socket create/close, packet framing, send helpers,
// relay-server table), the manager's constructor / CloseSocket, and three FP2PSocket members.
//
// UDP datagram framing used by every sender here (FP2PSocket.cpp, "SendUDP"):
//   +0 WORD  total size including this 4-byte header (little endian)      <- must be < 0x800
//   +2 BYTE  0
//   +3 BYTE  packet type (0xBC = client ping to a relay server, ...)
//   +4 ...   payload packed by HuxleyPackV(format letters, 0x111C1120) - see ClientTcpLink_01 notes for the letters
// The "SendUDPNoCheckSum" and "SendUDP" bodies are byte-for-byte identical in the exe apart from their log text: neither
// computes a checksum.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "../ClientTcpLink/ClientTcpLink_12.types.h"
#include "FP2PSocket_01.types.h"

// HuxleyPackV (0x111C1120, our name): packs the arguments that follow the format pointer on the stack; returns the write end.
BYTE* HuxleyPackV(BYTE* byData, const ANSICHAR** ppFormat);

/*-----------------------------------------------------------------------------
	Local helpers
-----------------------------------------------------------------------------*/

// 0x10944550  sockaddr_in -> "a.b.c.d[:port]" (this = the sockaddr: port at +2, address bytes at +4..+7; bAppendPort = 1 in every
// call here). Written out because the exe's FInternetIpAddr is not the reference one (see FSocketSubsystemWindows_GetLocalHostAddr).
static FString P2PAddrToString(const sockaddr_in* Addr)
{
	const BYTE* b = (const BYTE*)Addr;
	return FString::Printf(TEXT("%i.%i.%i.%i:%i"), (INT)b[4], (INT)b[5], (INT)b[6], (INT)b[7], (INT)ntohs(Addr->sin_port));
}

// The datagram as the exe lays it out on the stack of every sender: size word, a zero byte, the type byte, then 0x800 of payload.
struct FP2PDatagram
{
	WORD Size;           // +0
	BYTE Reserved;       // +2
	BYTE Type;           // +3
	BYTE Data[0x800];    // +4  (CPacket2)
};

/*-----------------------------------------------------------------------------
	FP2PSocket
-----------------------------------------------------------------------------*/

// 0x111D1F70  logs "[P2P] ResumeRecvThread( %d)" (unless the 0x123A2BF8 flag is set), then arms the receive loop (+0x144 = 1).
// Resuming from any thread but the game thread is logged and then fails check(IsInGameThread()) (FP2PSocket.cpp:1512).
void FP2PSocket::ResumeRecvThread(INT bResume)
{
	if( !GIsRequestingExit )
	{
		GLog->Logf(TEXT("[P2P] ResumeRecvThread( %d)"), bResume);
	}
	if( bResume )
	{
		if( !IsInGameThread() )
		{
			GLog->Logf(TEXT("skip to call ResumeRecvThread because of the caller isn't the game thread."));
			check(IsInGameThread());		// FP2PSocket.cpp:1512 (the exe evaluates IsInGameThread() a second time here)
		}
	}
	bRecvResumed = 1;
}

// 0x111D2030  mirror of ResumeRecvThread: FP2PSocket.cpp:1530; clears +0x144.
// EXE QUIRK: the game-thread guard is tested against the argument `bSuspend` (so SuspendRecvThread(0) from another thread
// passes silently), exactly like Resume.
void FP2PSocket::SuspendRecvThread(INT bSuspend)
{
	if( !GIsRequestingExit )
	{
		GLog->Logf(TEXT("[P2P] SuspendRecvThread( %d)"), bSuspend);
	}
	if( bSuspend )
	{
		if( !IsInGameThread() )
		{
			GLog->Logf(TEXT("skip to call SuspendRecvThread because of the caller isn't the game thread."));
			check(IsInGameThread());		// FP2PSocket.cpp:1530
		}
	}
	bRecvResumed = 0;
}

// 0x111D2B40  points the socket at a relay: stores the relay IP / port in host order (+0x100 / +0x104), the dotted text of the IP
// (+0xBC, rebuilt from htonl(IP) through inet_ntoa) and copies the port to +0xC8. The exe returns the port; no caller uses it.
void FP2PSocket::SetRelayTarget(const sockaddr_in* pRelayAddr)
{
	RelayIP   = ntohl(pRelayAddr->sin_addr.s_addr);
	RelayPort = ntohs(pRelayAddr->sin_port);
	in_addr Addr;
	Addr.s_addr = htonl(RelayIP);
	FString Text(ANSI_TO_TCHAR(inet_ntoa(Addr)));
	RelayAddrText = Text;
	RelayPortCopy = RelayPort;
}

/*-----------------------------------------------------------------------------
	FP2PPingClientList / FP2PStdList
-----------------------------------------------------------------------------*/

// 0x111D2190 / 0x111D21E0  std::list<T>::clear (two identical instantiations): detach every node, reset the sentinel, free the nodes.
void FP2PStdList::Clear()
{
	FP2PStdListNode* Node = Head->Next;
	Head->Next = Head;
	Head->Prev = Head;
	Size = 0;
	while( Node != Head )
	{
		FP2PStdListNode* Next = Node->Next;
		appFree(Node);
		Node = Next;
	}
}

// 0x111D2AE0  empties both lists under the container lock (lock = FCriticalSection at +0x24, scope-lock helper 0x109018D0 / 0x10901950).
void FP2PPingClientList::ClearLists()
{
	FScopeLock ScopeLock(&Lock);
	ListA.Clear();
	ListB.Clear();
}

/*-----------------------------------------------------------------------------
	UDPSocketHelper
-----------------------------------------------------------------------------*/

// closesocket + log, inlined in both 0x111D29A0 and 0x111D2C40: shutdown(SD_BOTH), closesocket, handle = -1, then logs the two
// error codes on the EName-860 channel unless the 0x123A2BF8 flag is set.
void FUDPSocketHelper::CloseSocketHandle()
{
	if( hSocket != INVALID_SOCKET )
	{
		INT ShutdownErrCode    = shutdown(hSocket, 2 /* SD_BOTH */);
		INT CloseSocketErrCode = closesocket(hSocket);
		hSocket = INVALID_SOCKET;
		if( !GIsRequestingExit )
		{
			GLog->Logf((EName)860, TEXT("CloseSocket( ShutdownErrCode:%d, CloseSocketErrCode:%d)"), ShutdownErrCode, CloseSocketErrCode);
		}
	}
}

// 0x111D29A0  destructor body: close the socket. The exe then runs the member destructors in reverse order (RelayLock, SendLock,
// RelayServers) - those are generated from the member types.
FUDPSocketHelper::~FUDPSocketHelper()
{
	CloseSocketHandle();
}

// 0x111D2A60  empties the relay-server table under RelayLock (Num = 0 first, then the allocation is released if there was one).
void FUDPSocketHelper::ClearRelayServers()
{
	FScopeLock ScopeLock(&RelayLock);
	RelayServers.Empty();
}

// 0x111D2AD0  forgets the NAT test result (NATType = 0) and the relay servers.
void FUDPSocketHelper::ResetNATInfo()
{
	NATType = 0;
	ClearRelayServers();
}

// 0x111D3860  UDPSocketHelper::createSocket(Port): tries Port, Port+1, ... until a UDP socket binds (TryCreateSocket(0) = no
// SO_REUSEADDR), then configures it and resets the NAT info. Socket options, in order: SO_BROADCAST = 1 (failure logged),
// SO_RCVBUF = 0x20000, SO_SNDBUF = 0x20000 (each followed by an unchecked getsockopt read-back), FIONBIO = 1 (failure logged).
// EXE QUIRKS: the port counter is a WORD so the loop wraps after 65535 (endless if nothing binds); the local address is fetched
// into +0x08 and NATType is cleared right after.
void FUDPSocketHelper::createSocket(INT InPort)
{
	Port = (WORD)InPort;
	while( !TryCreateSocket(0) )
	{
		++Port;
	}

	INT Broadcast = 1;
	if( setsockopt(hSocket, SOL_SOCKET, SO_BROADCAST, (const char*)&Broadcast, 4) )
	{
		INT Error = WSAGetLastError();
		GLog->Logf(TEXT("%s [P2P] Failed to SetBroadcast..Err:%d"), appTimestamp(), Error);
	}

	INT RcvBuf = 0x20000;
	INT SndBuf = 0x20000;
	INT OptLen = 4;
	setsockopt(hSocket, SOL_SOCKET, SO_RCVBUF, (const char*)&RcvBuf, 4);
	getsockopt(hSocket, SOL_SOCKET, SO_RCVBUF, (char*)&RcvBuf, &OptLen);
	setsockopt(hSocket, SOL_SOCKET, SO_SNDBUF, (const char*)&SndBuf, 4);
	getsockopt(hSocket, SOL_SOCKET, SO_SNDBUF, (char*)&SndBuf, &OptLen);

	u_long NonBlocking = 1;
	if( ioctlsocket(hSocket, FIONBIO, &NonBlocking) != 0 )
	{
		INT Error = WSAGetLastError();
		GLog->Logf(TEXT("%s [P2P] Failed to SetNonblocking..Err:%d"), appTimestamp(), Error);
	}

	GLog->Logf(TEXT("%s [P2P] UDPSocketHelper::createSocket( Port:%d)"), appTimestamp(), (INT)Port);

	LocalIP = 0;
	FOutputDeviceNull Null;
	FSocketSubsystemWindows_GetLocalHostAddr(Null, &LocalIP);
	NATType = 0;
	ClearRelayServers();
}

// 0x111D3A10  SendUDPNoCheckSum(To, Type, Format, ...): packs the payload, frames it and sends it under SendLock. Returns the payload
// bytes sent (sendto result - 4) or -1. Oversized packets (>= 0x800 including the header) are reported on GError and not sent.
// __cdecl in the exe (varargs): `this` is the first stack argument.
INT FUDPSocketHelper::SendUDPNoCheckSum(sockaddr_in To, BYTE Type, const ANSICHAR* Format, ...)
{
	FP2PDatagram Packet;
	WORD Size = (WORD)(HuxleyPackV(Packet.Data, &Format) - (BYTE*)&Packet);
	Packet.Type     = Type;
	Packet.Size     = Size;
	Packet.Reserved = 0;
	if( Size < 0x800 )
	{
		SendLock.Lock();
		INT Result = sendto(hSocket, (const char*)&Packet, Size, 0, (const sockaddr*)&To, 16);
		SendLock.Unlock();
		if( Result <= 0 )
		{
			FString Dest = P2PAddrToString(&To);
			INT Error = WSAGetLastError();
			GLog->Logf(TEXT("%s [P2P] UDPSocketHelper::SendUDPNoCheckSum..Dest:%s, Type:%d, Size:%d,  Result:%d, Err:%d"),
				appTimestamp(), *Dest, (INT)Packet.Type, (INT)Packet.Size, Result, Error);
			return -1;
		}
		FString Dest = P2PAddrToString(&To);
		INT DataSize = Result - 4;
		GLog->Logf((EName)860, TEXT("%s [P2P] Socket SendUDPNoCheckSum..Dest:%s, Type:%d, Size:%d, DataSize:%d"),
			appTimestamp(), *Dest, (INT)Packet.Type, (INT)Packet.Size, DataSize);
		return DataSize;
	}
	GError->Logf(TEXT("Packet is over the maximum size. (Type:%d, Size:%d)"), (INT)Type, (INT)Size);
	return -1;
}

// 0x111D3C00  SendUDP: identical to SendUDPNoCheckSum (same framing, no checksum) except for the log text.
INT FUDPSocketHelper::SendUDP(sockaddr_in To, BYTE Type, const ANSICHAR* Format, ...)
{
	FP2PDatagram Packet;
	WORD Size = (WORD)(HuxleyPackV(Packet.Data, &Format) - (BYTE*)&Packet);
	Packet.Type     = Type;
	Packet.Size     = Size;
	Packet.Reserved = 0;
	if( Size < 0x800 )
	{
		SendLock.Lock();
		INT Result = sendto(hSocket, (const char*)&Packet, Size, 0, (const sockaddr*)&To, 16);
		SendLock.Unlock();
		if( Result <= 0 )
		{
			FString Dest = P2PAddrToString(&To);
			INT Error = WSAGetLastError();
			GLog->Logf(TEXT("%s [P2P] UDPSocketHelper::SendUDP..Dest:%s, Type:%d, Size:%d,  Result:%d, Err:%d"),
				appTimestamp(), *Dest, (INT)Packet.Type, (INT)Packet.Size, Result, Error);
			return -1;
		}
		FString Dest = P2PAddrToString(&To);
		INT DataSize = Result - 4;
		GLog->Logf((EName)860, TEXT("%s [P2P] Socket SendUDP..Dest:%s, Type:%d, Size:%d, DataSize:%d"),
			appTimestamp(), *Dest, (INT)Packet.Type, (INT)Packet.Size, DataSize);
		return DataSize;
	}
	GError->Logf(TEXT("Packet is over the maximum size. (Type:%d, Size:%d)"), (INT)Type, (INT)Size);
	return -1;
}

// 0x111D3DF0  RelayClientPing(Index, pDestination, pData12): asks relay server #Index to forward a 12-byte blob to pDestination.
// Sends type 0xBC "dwm" = { pDestination->sin_addr (raw dword), pDestination->sin_port (raw network-order word), 12 bytes } to the
// relay (so the frame is 4 + 4 + 2 + 12 = 22 bytes). Out-of-range indexes are logged and ignored.
void FUDPSocketHelper::RelayClientPing(INT Index, const sockaddr_in* pDestination, const void* pData12)
{
	FScopeLock ScopeLock(&RelayLock);
	if( Index >= 0 && RelayServers.Num() > Index )
	{
		const FP2PRelayServer& Relay = RelayServers(Index);
		sockaddr_in To;
		appMemzero(&To, sizeof(To));
		To.sin_family      = AF_INET;
		To.sin_addr.s_addr = Relay.Address.sin_addr.s_addr;
		To.sin_port        = Relay.Address.sin_port;
		INT SentBytes = SendUDP(To, 0xBC, "dwm", (INT)pDestination->sin_addr.s_addr, (INT)pDestination->sin_port, pData12, 12);
		FString DestinationText = P2PAddrToString(pDestination);
		FString RelayText = P2PAddrToString(&Relay.Address);
		GLog->Logf((EName)860, TEXT("%s [P2P] SendClientPing to RelayServer( %s).. Destination( %s) SentBytes( %d)"),
			appTimestamp(), *RelayText, *DestinationText, SentBytes);
	}
	else
	{
		GLog->Logf(TEXT("%s [P2P] UDPSocketHelper::RelayClientPing, Out of bound. Index( %d) / NumOfRelayServers( %d)"),
			appTimestamp(), Index, RelayServers.Num());
	}
}

// 0x111D3F60  sends one packet to every relay server whose Mask intersects `Mask` (the exe has no return value). Same framing as
// SendUDP but sent without SendLock (RelayLock only) and with a per-server log on the EName-861 channel.
void FUDPSocketHelper::SendToRelayServers(INT Mask, BYTE Type, const ANSICHAR* Format, ...)
{
	FP2PDatagram Packet;
	WORD Size = (WORD)(HuxleyPackV(Packet.Data, &Format) - (BYTE*)&Packet);
	Packet.Type     = Type;
	Packet.Size     = Size;
	Packet.Reserved = 0;
	if( Size < 0x800 )
	{
		FScopeLock ScopeLock(&RelayLock);
		for( INT Index = 0; Index < RelayServers.Num(); Index++ )
		{
			const FP2PRelayServer& Relay = RelayServers(Index);
			if( (Mask & Relay.Mask) != 0 )
			{
				sockaddr_in To;
				appMemzero(&To, sizeof(To));
				To.sin_addr.s_addr = Relay.Address.sin_addr.s_addr;
				To.sin_port        = Relay.Address.sin_port;
				To.sin_family      = AF_INET;
				INT Result = sendto(hSocket, (const char*)&Packet, Packet.Size, 0, (const sockaddr*)&To, 16);
				FString RelayText = P2PAddrToString(&To);
				GLog->Logf((EName)861, TEXT("%s [P2P] SendUDP to RelayServer( %s).. Packet.Type=%d, Packet.size=%d, Result=%d"),
					appTimestamp(), *RelayText, (INT)Packet.Type, (INT)Packet.Size, Result);
			}
		}
	}
	else
	{
		GError->Logf(TEXT("Packet is over the maximum size. (Type:%d, Size:%d)"), (INT)Type, (INT)Size);
	}
}

// 0x111D4140  _GetNetworkInfo: only valid once a NAT type 1..3 is known. Reports the NAT type, the public address/port (relay entry
// [0].Public; the port converted to host order) and the local address/port. Returns 1, or 0 when NATType is outside 1..3.
// EXE QUIRKS: RelayServers(0) is read without the lock and without a Num check; *pLocalIP is the raw dword at +0x08 (see createSocket).
UBOOL FUDPSocketHelper::_GetNetworkInfo(BYTE* pNATType, DWORD* pPublicIP, WORD* pPublicPort, DWORD* pLocalIP, WORD* pLocalPort)
{
	if( NATType <= 0 || NATType >= 4 )
	{
		return 0;
	}
	BYTE Type = (BYTE)NATType;
	const sockaddr_in& Public = RelayServers(0).Public;
	sockaddr_in PublicAddr;
	appMemzero(&PublicAddr, sizeof(PublicAddr));
	PublicAddr.sin_port        = Public.sin_port;
	*pNATType                  = Type;
	PublicAddr.sin_addr.s_addr = Public.sin_addr.s_addr;
	*pPublicIP                 = Public.sin_addr.s_addr;
	PublicAddr.sin_family      = AF_INET;
	*pPublicPort               = ntohs(PublicAddr.sin_port);
	*pLocalIP                  = LocalIP;
	*pLocalPort                = Port;
	FString PublicText = P2PAddrToString(&PublicAddr);
	GLog->Logf((EName)861, TEXT("%s [P2P] UDPSocketHelper::_GetNetworkInfo, NATType( %d), PublicAddr( %s)"),
		appTimestamp(), (INT)*pNATType, *PublicText);
	return 1;
}

/*-----------------------------------------------------------------------------
	P2PSocketManager (= FHuxleyP2PSharedState)
-----------------------------------------------------------------------------*/

// 0x111D2C20  constructor: UDPSocketHelper (0x111D1CF0), then no FP2PSocket and the +0x60 dword cleared.
FP2PSocketManager::FP2PSocketManager()
	: FUDPSocketHelper()
{
	P2PSocket = NULL;
	Unknown60 = 0;
}

// 0x111D2C40  CloseSocket: stops the FP2PSocket's receive threads (0x111CF8A0) and invalidates its socket copy, forgets the NAT
// result and relay servers, then shuts down and closes the UDP socket.
void FP2PSocketManager::CloseSocket()
{
	if( P2PSocket )
	{
		P2PSocket->StopRecvThread();
		P2PSocket->hSocket = INVALID_SOCKET;
	}
	NATType = 0;
	ClearRelayServers();
	CloseSocketHandle();
}

/*-----------------------------------------------------------------------------
	Names other modules already call (free functions, first argument = the exe's `this`)
-----------------------------------------------------------------------------*/

// 0x111D2C20 (ClientTcpLink_04: the holder allocates 100 bytes and calls this)
FHuxleyP2PSharedState* ConstructHuxleyP2PSharedState(void* Memory)
{
	return (FHuxleyP2PSharedState*)new(Memory) FP2PSocketManager();
}

// 0x111D2C40 (ClientTcpLink_11)
void HuxleyP2PState_CloseSocket(FHuxleyP2PSharedState* State)
{
	((FP2PSocketManager*)State)->CloseSocket();
}

// 0x111D1F70 (ClientTcpLink_11 / _16)
void HuxleyP2PSocket_ResumeRecvThread(FSocket* Socket, INT bResume)
{
	((FP2PSocket*)Socket)->ResumeRecvThread(bResume);
}

// 0x111D2030 (ClientTcpLink_12 name)
void P2PSocket_SuspendRecvThread(FSocket* Socket, INT bSuspend)
{
	((FP2PSocket*)Socket)->SuspendRecvThread(bSuspend);
}

// 0x111D2030 (ClientTcpLink_14 name; same function)
void FP2PSocket_SuspendRecvThread(FSocket* pSocket, INT bSuspend)
{
	((FP2PSocket*)pSocket)->SuspendRecvThread(bSuspend);
}

// 0x111D2B40 (ClientTcpLink_12)
void P2PSocket_SetRelayTarget(FSocket* Socket, const sockaddr_in* pRelayAddr)
{
	((FP2PSocket*)Socket)->SetRelayTarget(pRelayAddr);
}

// Layout checks against the retail exe (IDA HuxleyMMOGame_2010-06-21).
template<int Ours, int Exe> struct HxP2P01LayoutIs { static_assert(Ours == Exe, "layout differs from the exe"); };
template struct HxP2P01LayoutIs<STRUCT_OFFSET(FP2PSocketManager, P2PSocket), 0x5C>;
template struct HxP2P01LayoutIs<STRUCT_OFFSET(FP2PSocketManager, Unknown60), 0x60>;
template struct HxP2P01LayoutIs<sizeof(FP2PSocketManager), 100>;  // 0x11114180: operator new(100) then 0x111D2C20
