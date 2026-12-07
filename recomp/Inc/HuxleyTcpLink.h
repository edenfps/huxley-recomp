// Huxley's account/game TCP link classes (C++ only, no script source). Layouts and vtables from the 2010-06-21 IDA
// database (local types CClientTcpLink/FHuxleyTcpLink/CPacket, RTTI vtables ??_7FHuxleyTcpLink@@6B@ 0x11CD48C8,
// ??_7CHuxleyGameTcpLink@@6B@ 0x11F8D16C, ??_7CClientTcpLink@@6B@ 0x11F40954, ??_7CServerTcpLink@@6B@ 0x11F816F4).
// Virtuals are declared in vtable slot order so the compiled vtable matches the exe; SlotNN names are placeholders for
// slots whose meaning isn't known yet (rename them when a slice identifies one, keeping the order).
// Offsets are 32-bit (64BIT: SOCKET, pointers and TArray change size).
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

#pragma pack(push, 4)

// Wire packet buffers (CPacket: 2-byte size, type, payload; CPacket2 adds a CRC byte).
struct CPacket  { WORD m_nSize; BYTE m_byType; BYTE m_byData[999]; };                    // 1002 bytes
struct CPacket2 { WORD m_nSize; BYTE m_byCrc; BYTE m_byType; BYTE m_byData[2044]; };     // 2048 bytes

// ENUM_MMO_STATE comes from HuxleyGameClasses.h (script enum)

// FHuxleyTcpLink : FInternetLink (3240 FInternetLink = vptr + FSocketData = 28 bytes; one virtual, HasBudgetToRecv).
// Implemented in fhuxleytcplink.cpp. sizeof 112.
class FHuxleyLinkWriter;   // FArchive subclasses of fhuxleytcplink.cpp (mode 1: length-prefixed frames), HuxleyMisc_Link.cpp
class FHuxleyLinkReader;

class FHuxleyTcpLink : public FInternetLink
{
public:
    FResolveInfo*      m_pResolveInfo;            // +0x1C  pending asynchronous host-name lookup (Slot17), polled by Tick
    sockaddr_in        m_SockAddr;                // +0x20
    INT                m_nPort;                   // +0x30
    SOCKET             m_Socket;                  // +0x34  64BIT
    INT                m_nSendTotal;              // +0x38
    INT                m_nRecvTotal;              // +0x3C
    DOUBLE             m_dLastRecvSendTimestamp;  // +0x40
    TArray<BYTE>       m_RecvBuffer;              // +0x48
    TArray<BYTE>       m_SendBuffer;              // +0x54
    INT                m_nState;                  // +0x60  0 closed, 1 listening, 2 connecting, 3 connected, 4 shut down, 5 closing (flush then shutdown)
    INT                m_nMode;                   // +0x64  Slot09: 1 = archive framing (m_pWriter / m_pReader), else raw byte stream
    FHuxleyLinkWriter* m_pWriter;                 // +0x68  64BIT: pointer
    FHuxleyLinkReader* m_pReader;                 // +0x6C  64BIT: pointer

    FHuxleyTcpLink();                                         // 0x1093EEA0

    // slot 0 HasBudgetToRecv is FInternetLink's
    virtual INT  GetRecvBufferSize();                         // 1  0x1093EF30
    virtual UBOOL Slot02();                                   // 2  0x1093EF40 HasDataToSend: connected-ish state with queued send data (and send budget)
    virtual ~FHuxleyTcpLink();                                // 3  0x1093FDC0 scalar deleting dtor (CClientTcpLink: 0x1110E570)
    virtual INT  Send(BYTE byType, const ANSICHAR* szFormat, ...) = 0;   // 4  pure here; CClientTcpLink 0x11116BF0
    virtual INT  Send2(BYTE* byData, INT nSize);              // 5  0x1093F980
    virtual INT  Slot06(void* pDest, INT nSize);              // 6  0x1093EAD0 ReadRecvData: pops up to nSize bytes off m_RecvBuffer
    virtual void Slot07(BYTE** ppData, INT* pnSize);          // 7  0x1093EB30 PeekRecvData: pointer and size of m_RecvBuffer
    virtual INT  Slot08();                                    // 8  0x1093EF70 bytes ready (mode 1: complete packets in the reader)
    virtual void Slot09(INT nMode);                           // 9  0x10940B00 SetMode (1 creates the writer/reader archives)
    virtual void Slot10(INT nPort);                           // 10 0x10940410 ListenSocket: socket/bind/listen(200) on nPort, m_nState = 1 (HuxleyMisc_01)
    virtual void ConnectSocket(DWORD nAddr, INT nPort);       // 11 0x109405E0 (name ours; ClientTcpLink_11)
    virtual INT  Tick(INT nWaitTime);                         // 12 0x1093F320 select() pump, nWaitTime = timeval seconds; 1 ok / 0 socket error (CClientTcpLink: 0x111254A0)
    virtual void Slot13(INT nWaitTime);                       // 13 0x1093F200 AcceptConnection: select() on the listen socket, accept -> Slot20
    virtual void Slot14();                                    // 14 0x1093F610 ReceiveData: recv into m_RecvBuffer, then OnDataReceived
    virtual void SendPendingData();                           // 15 0x1093F770
    virtual void Close(INT nReason);                          // 16 0x1093E590 one stack arg (OnGameVersion pushes 0)
    virtual void Slot17(const TCHAR* szHost);                 // 17 0x1093FE00 Connect by name: dotted/numeric address -> Slot18, else starts a FResolveInfo
    virtual void Slot18(DWORD nAddr, INT nPort);              // 18 0x1093EF90 (empty, retn 8) connect to a resolved address (host order)
    virtual void Slot19();                                    // 19 0x1093EFA0 (empty) host-name lookup failed
    virtual void Slot20(DWORD nAddr0, DWORD nAddr1, DWORD nAddr2, DWORD nAddr3, INT nPort, SOCKET Socket);   // 20 0x1093EFB0 (empty, retn 0x18) accepted connection: FSocketData by value  64BIT
    virtual void OnConnectionSuccess();                       // 21 0x1093EFC0 (empty; CClientTcpLink 0x1110E5B0)
    virtual void OnConnectionFail();                          // 22 0x1093EFD0 (empty; CClientTcpLink 0x1110E650)
    virtual void OnClose();                                   // 23 0x1093EFE0 (empty; CClientTcpLink 0x1110E6F0, IDB name "Close")
    virtual void OnDataReceived();                            // 24 0x1093EFF0 (empty; CClientTcpLink 0x1110E7A0)
    virtual void Slot25(INT nError);                          // 25 0x1093F000 (empty, retn 4) socket error report (WSAGetLastError); CClientTcpLink 0x11108920 calls OnClose when nonzero
    virtual FString BuildHello();                             // 26 0x1093FC20 base returns an empty FString (CClientTcpLink 0x11127BC0)
    virtual void Slot27();                                    // 27 0x1093F010 (empty)
    virtual void SendJoinedPlayerState(INT nPID);             // 28 0x1093F020 (empty stub, retn 4; CClientTcpLink 0x11108AB0)
    virtual void Slot29(INT nArg);                            // 29 0x1093F030 (empty stub, retn 4)
    virtual void SendQuestRoomNotice(INT nRoomPID);           // 30 0x1093F040 (empty stub, retn 4; CClientTcpLink 0x11108B60)
    virtual UBOOL IsConnected();                              // 31 0x1093F050 (CClientTcpLink 0x11109490)
};

// CHuxleyGameTcpLink : FHuxleyTcpLink, no members; overrides slot 3 (0x111C0620). In huxleygametcplink.cpp.
class CHuxleyGameTcpLink : public FHuxleyTcpLink
{
public:
    // slot 3 (0x111C0620) is this class's scalar deleting destructor (implicit)
    INT SendMemberState2(INT nOpcode, INT nPID);              // 0x111C0880 second copy of SendMemberState (assert line 193), used by CServerTcpLink slot 29
    INT SendReadyState(INT nOpcode);                          // 0x111C0770 Send(nOpcode, "bb", byte, state), used by CServerTcpLink slot 27 (op 8)
};

// CClientTcpLink : CHuxleyGameTcpLink — the client's account/game connection (g_lpClientTcpLink, 0x123EE670).
// Implemented in clienttcplink.cpp, together with the packet handlers OnXxx(CClientTcpLink*, BYTE* byData, BYTE* byEnd).
// sizeof 132 (HuxleyTestMMOConnection allocates 0x84).
class CClientTcpLink : public CHuxleyGameTcpLink
{
public:
    INT       m_nSendCodeNum;     // +0x70
    INT       m_nRecvCodeNum;     // +0x74
    BYTE      GAP_78[4];          // +0x78  set to 1 by OnGameVersion (connected/verified flag)
    FIpAddr   m_IpAddr;           // +0x7C

    CClientTcpLink();                                         // 0x11124F10 base ctor, m_IpAddr = {0,0}, SetServerAddress(L"0.0.0.0", 0)

    virtual ~CClientTcpLink();                                // 3  0x1110E570 scalar deleting dtor (base dtor 0x111C05E0)
    virtual INT  Send(BYTE byType, const ANSICHAR* szFormat, ...);   // 4  0x11116BF0
    virtual INT  Tick(INT nWaitTime);                         // 12 0x111254A0 P2P poll, MMOPermission sweep, then FHuxleyTcpLink::Tick
    virtual void OnConnectionSuccess();                       // 21 0x1110E5B0
    virtual void OnConnectionFail();                          // 22 0x1110E650
    virtual void OnClose();                                   // 23 0x1110E6F0
    virtual void OnDataReceived();                            // 24 0x1110E7A0
    virtual void Slot25(INT nError);                          // 25 0x11108920 (HuxleyGap_01)
    virtual FString BuildHello();                             // 26 0x11127BC0 "HELLO P=%i VER=%i PID=%i KEY=%s"
    virtual void Slot27();                                    // 27 0x11108AA0 (empty)
    virtual void SendJoinedPlayerState(INT nPID);             // 28 0x11108AB0 op 52 (quest) / 109 (BRT) via SendMemberState
    virtual void Slot29(INT nArg);                            // 29 0x11109480 (empty)
    virtual void SendQuestRoomNotice(INT nRoomPID);           // 30 0x11108B60 Send(199, "d", nRoomPID)
    virtual UBOOL IsConnected();                              // 31 0x11109490
    // new in CClientTcpLink
    virtual void Connect(const TCHAR* szIP, INT nPort);       // 32 0x11125280 logs "[MMO] Connecting..."
    virtual INT  SendConnect();                               // 33 0x11120B80 op 0 "bbbbmb"
    virtual INT  SetServerAddress(const TCHAR* strIP, INT nPort);   // 34 0x11120B10 resets code counters, +0x78, m_IpAddr, join key
    virtual CPacket* GetNextPacket();                         // 35 0x1110E960
    // non-virtual
    INT SendArgs(BYTE nType, const ANSICHAR** ppFormat);      // 0x1110EA00 (IDB name Send2); Send() forwards &szFormat
    INT SendMemberState(INT nOpcode, INT nPID);               // 0x111C07E0 Send(nOpcode, "db", nPID, state)
};

extern CClientTcpLink* g_lpClientTcpLink;    // 0x123EE670

// 0x10940000: the exe's GetLocalHostAddr writes ONE raw network-order IPv4 dword (not a 16-byte FInternetIpAddr). Defined in
// ClientTcpLink_Link.cpp on top of the engine's GSocketSubsystem->GetLocalHostAddr. TRUE = the host may bind every address.
extern UBOOL FSocketSubsystemWindows_GetLocalHostAddr(FOutputDevice& Out, DWORD* pHostAddr);

// Packet field reader at 0x111C1510: Unpack(byData, "dddbbdd", &a, &b, ...) — d = INT, b = BYTE, w = WORD, s = string…
// (format letters as the exe uses them; slices that identify more letters add them here).
BYTE* HuxleyUnpack(BYTE* byData, const ANSICHAR* szFormat, ...);   // 0x111C1510 (name is ours)

#pragma pack(pop)
