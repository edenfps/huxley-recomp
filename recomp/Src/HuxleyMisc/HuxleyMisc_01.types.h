// HuxleyMisc_01.types.h - C++-only types of huxleymisc slice 01 (fhuxleytcplink.cpp, servertcplink.cpp,
// huxleygametcplink.cpp, mmoprotocol.cpp, huxleyitemsystemhelper.cpp, ahuxleybot.cpp).
// CServerTcpLink: the link a dedicated battle server (and the quest/simulation host) keeps to the game backend; it is the
// type of g_lpServerTcpLink (0x123F0F48). Layout from the vtable (RTTI ??_7CServerTcpLink@@6B@ 0x11F816F4, 34 slots) and the
// 144-byte allocation made by HuxNewServerTcpLink (0x111ABD60). 32-bit; 64BIT: every offset moves.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyTcpLink.h"

#ifndef RECOMP_TYPE_CServerTcpLink
#define RECOMP_TYPE_CServerTcpLink

class CServerTcpLink;

// Server link packet handler table (0x123F0F4C, 12 entries, filled by the start-up routine 0x111AC320):
// void handler(CServerTcpLink* This, BYTE* byData, BYTE* byEnd); byData = frame + 3, byEnd = frame + size.
typedef void (*FServerPacketHandler)(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd);
extern FServerPacketHandler g_pServerPacketTypeFunctions[12];                  // 0x123F0F4C ("funcs_111AB208" in the IDB)

#pragma pack(push, 4)
// Wire frame the server link sends: WORD size (includes the 2 size bytes), BYTE type, payload. The exe builds it in a
// 0x1004-byte stack buffer (4097 payload bytes) although MAX_SERVER_PACKETDATA is 0x1000.
// ServerTcpLink.cpp names the size field "Size" (check text "MAX_SERVER_PACKETDATA > stPacket.Size"); m_nSize is the same WORD.
struct CServerPacket { union { WORD m_nSize; WORD Size; }; BYTE m_byType; BYTE m_byData[0x1001]; };  // 0x1004 bytes
#define MAX_SERVER_PACKETDATA 0x1000

class CServerTcpLink : public CHuxleyGameTcpLink                               // sizeof 144 (0x90)
{
public:
    INT       m_bBattleVerified;      // +0x70  set to 1 by the verify answer (ProcVerify, answer 0); meaning of the rest of
                                      //        +0x74..+0x8F is not decoded (no code in this slice touches it)
    BYTE      GAP_74[28];             // +0x74

    // vtable (34 slots, base slots as FHuxleyTcpLink unless listed). Only the overrides of this slice are defined in
    // HuxleyMisc_01.cpp; the others are listed so the compiled vtable order matches the exe.
    virtual ~CServerTcpLink();                                // 3   0x111ABEC0 scalar deleting dtor (not in this slice)
    virtual INT  Send(BYTE byType, const ANSICHAR* szFormat, ...);   // 4   0x111AAE80
    virtual INT  Tick(INT nWaitTime);                         // 12  0x111AAE60 (not in this slice)
    virtual void OnConnectionSuccess();                       // 21  0x111ABBA0 (not in this slice)
    virtual void OnConnectionFail();                          // 22  0x111ABCD0 (not in this slice)
    virtual void OnClose();                                   // 23  0x111AB060
    virtual void OnDataReceived();                            // 24  0x111AB110
    virtual void Slot27();                                    // 27  0x111AAF90 (named SendReadyState in NOTES)
    virtual void SendJoinedPlayerState(INT nPID);             // 28  0x111AAFA0 op 10 "db"
    virtual void Slot29(INT nArg);                            // 29  0x111AAFC0 op 11 "db" (named SendLeftPlayerState in NOTES)
    virtual void SendQuestRoomNotice(INT nRoomPID);           // 30  0x111AAFE0 tail-jumps to slot 29 with the same argument
    virtual void Connect(const TCHAR* szIP, INT nPort);       // 32  0x111ABB50 (not in this slice)
    virtual INT  Slot33();                                    // 33  0x111ABA50 (not in this slice; HuxleyEngine_05 calls it at +132)

    // non-virtual
    CPacket* GetNextPacket();                                 // 0x111AB080 (called directly by OnDataReceived)
};
#pragma pack(pop)

// Opcode -> handler assignments of the table (from 0x111AC320):
//  0 ProcVerify 0x111AB2B0   1 nullsub 0x111AAF30   2 ProcClose 0x111AAF40   3 ProcBattleStart 0x111AC010 (other slice)
//  4 ProcPermissionRegister 0x111AAF50   5 nullsub 0x111AAF70   6 nullsub 0x111AAF80   7 0x111ABF00 (other slice)
//  8 ProcUpdateItem 0x111AB320   9 ProcSubItem 0x111AB520   10 ProcUpdateSkillSlot 0x111AB710   11 ProcOccupation 0x111AB930
void ServerProcVerify(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd);               // 0x111AB2B0
void ServerProcClose(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd);                // 0x111AAF40
void ServerProcPermissionRegister(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd);   // 0x111AAF50
void ServerProcUpdateItem(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd);           // 0x111AB320
void ServerProcSubItem(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd);              // 0x111AB520
void ServerProcUpdateSkillSlot(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd);      // 0x111AB710

#endif
