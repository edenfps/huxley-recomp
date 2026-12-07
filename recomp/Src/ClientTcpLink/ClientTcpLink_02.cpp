// ClientTcpLink_02.cpp - clienttcplink.cpp reconstruction, slice 02 (idx 250-372, 0x1110B8C0 - 0x1110ECD0).
// 113 of the 123 functions are generated (UHuxleySubsystem event wrappers, TArray helpers, dtor, package init); they are
// listed in ClientTcpLink_02.NOTES.md. The real code here: the CClientTcpLink connection callbacks, the receive loop,
// GetNextPacket, the packet sender, and the OnGameVersion / OnServerTime handlers.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"

// ---- globals used by this slice (names are ours) ----
extern INT   g_nPatchVersion;               // 0x1239A7A4  client patch version
extern INT   g_bCheckPatchVersion;          // 0x1239A7A8  guess: nonzero = compare the server's version with g_nPatchVersion
extern INT   g_bIsTrial;                    // 0x123991AC
typedef void (*FPacketHandler)(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd);
extern FPacketHandler g_pPacketTypeFunctions[238];   // 0x123EE678  opcode -> handler, filled by sub_11137070

// ---- helpers outside this slice ----
BYTE* HuxleyPackV(BYTE* byData, const ANSICHAR** ppFormat);                 // 0x111C1120 (ours) pack args by format letters
BYTE  HuxleyPacketChecksum(CPacket2* pbyPacket, WORD nSize);                // 0x111C1520 (ours)
void  HuxleyEncryptData(INT nCodeNum, BYTE* byData, INT nSize);             // 0x111C0FF0 (IDB EncryptData_sub_111C0FF0)
void  HuxleyDecryptData(INT nCodeNum, BYTE* byData, INT nSize);             // 0x111C1090 (IDB DecryptData_sub_111C1090)

/*-----------------------------------------------------------------------------
	CClientTcpLink
-----------------------------------------------------------------------------*/

// 0x1110E5B0 [CClientTcpLink::OnConnectionSuccess]  vtable slot 21 (+84)
void CClientTcpLink::OnConnectionSuccess()
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:601
	pSubsystem->eventOnMMOConnection(1);
}

// 0x1110E650 [CClientTcpLink::OnConnectionFail]  vtable slot 22 (+88)
void CClientTcpLink::OnConnectionFail()
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:613
	pSubsystem->eventOnMMOConnection(0);
}

// 0x1110E6F0 [IDB: CClientTcpLink::Close]  vtable slot 23 (+92) = OnClose in the header (not slot 16 Close)
void CClientTcpLink::OnClose()
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:625
	pSubsystem->eventOnMMOClosed();
	*(INT*)GAP_78 = 0;	// the "verified/connected" flag OnGameVersion sets to 1
	GLog->Logf(TEXT("[MMO] Server Disconnected!"));
}

// 0x1110E7A0 [CClientTcpLink::OnDataReceived]  vtable slot 24 (+96)
void CClientTcpLink::OnDataReceived()
{
	// +0x64 is the first dword of FHuxleyTcpLink::UNK_64 (header has m_nState at +0x60; the exe tests +0x64)
	if( m_nMode == 1 )
	{
		check(FALSE);	// ClientTcpLink.cpp:664
		return;
	}
	for( CPacket* pstPacket = GetNextPacket(); pstPacket; pstPacket = GetNextPacket() )
	{
		check(0 < INT(pstPacket->m_nSize));	// ClientTcpLink.cpp:671
		INT nPacketType = pstPacket->m_byType;
		if( (DWORD)nPacketType >= 238 )
		{
			GLog->Logf(TEXT("[NETWORK] Wrong packet type! (Type:%d)"), nPacketType);
			appMsgf(AMT_OK, TEXT("[CClientTcpLink::OnDataReceived] Wrong packet type!"));
		}
		else
		{
			FPacketHandler pFunction = g_pPacketTypeFunctions[nPacketType];
			if( pFunction )
			{
				pFunction(this, pstPacket->m_byData, (BYTE*)pstPacket + pstPacket->m_nSize);
			}
			else
			{
				GLog->Logf(TEXT("[NETWORK] Do not exist packet process function! (Type:%d)"), nPacketType);
				check(FALSE);	// ClientTcpLink.cpp:677
			}
		}
		// the handler may have closed the link; the exe reads pstPacket->Size again regardless (m_RecvBuffer is
		// emptied, not freed, by Close). TArray<BYTE>::Remove(0, Size).
		m_RecvBuffer.Remove(0, pstPacket->m_nSize);
	}
}

// 0x1110E960 [CClientTcpLink::GetNextPacket]  vtable slot 35 (+140)
CPacket* CClientTcpLink::GetNextPacket()
{
	if( GetRecvBufferSize() < 2 )
		return NULL;
	CPacket* pPacket = (CPacket*)m_RecvBuffer.GetData();
	WORD nSize = pPacket->m_nSize;
	if( nSize == 0 )
	{
		check(FALSE);	// ClientTcpLink.cpp:705
		return NULL;
	}
	if( m_RecvBuffer.Num() < nSize )
		return NULL;
	// server->client frames are encrypted from m_byType on, with the constant m_nRecvCodeNum (not rotating)
	HuxleyDecryptData(m_nRecvCodeNum, &pPacket->m_byType, nSize - 2);
	return pPacket;
}

// 0x1110EA00 [IDB: CClientTcpLink::Send2]  non-virtual; CClientTcpLink::Send (0x11116BF0, slot 4) forwards &szFormat.
// ppFormat points at the vararg block: { format string, args... }. Frame: WORD size, BYTE crc, BYTE type, data;
// client->server frames are encrypted from m_byCrc on with a rotating (m_nSendCodeNum++ & 63) code.
#if RECOMP_PENDING_DECLS
INT CClientTcpLink::SendArgs(BYTE nType, const ANSICHAR** ppFormat)
{
	CPacket2 hPacket;
	hPacket.m_byCrc  = 0;
	hPacket.m_byType = nType;
	// 64BIT: the exe stores the low 16 bits of (end pointer - &hPacket); here the byte distance.
	hPacket.m_nSize  = (WORD)(HuxleyPackV(hPacket.m_byData, ppFormat) - (BYTE*)&hPacket);
	BYTE byCrc = HuxleyPacketChecksum(&hPacket, hPacket.m_nSize);
	WORD nSize = hPacket.m_nSize;
	hPacket.m_byCrc = byCrc;
	if( hPacket.m_nSize >= 2048 )
	{
		GError->Logf(TEXT("Packet is over the maximum size. (Type:%d, Size:%d)"), hPacket.m_byType, hPacket.m_nSize);
		return 0;
	}
	INT nCode = m_nSendCodeNum++;
	HuxleyEncryptData(nCode & 63, &hPacket.m_byCrc, nSize - 2);
	return FHuxleyTcpLink::Send2((BYTE*)&hPacket, hPacket.m_nSize);
}
#endif

/*-----------------------------------------------------------------------------
	Packet handlers
-----------------------------------------------------------------------------*/

// 0x1110EAD0 [server->client opcode 1]  Unpack "dddbbdd"
void OnGameVersion(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT  nServerVersion, nFullVersion, nTrialVersion, nEvent, nUnused2;
	BYTE byUnused1, byCodeNum;
	HuxleyUnpack(byData, "dddbbdd", &nServerVersion, &nFullVersion, &nTrialVersion, &byUnused1, &byCodeNum, &nEvent, &nUnused2);

	UBOOL bVersionOk = FALSE;
	if( !g_bCheckPatchVersion )
		bVersionOk = TRUE;
	else if( g_bIsTrial )
		bVersionOk = (g_nPatchVersion == nTrialVersion);
	else
		bVersionOk = (g_nPatchVersion == nFullVersion);

	if( bVersionOk )
	{
		// the cipher code is shared by both directions: send rotates from it, receive stays on it
		pClientTcpLink->m_nSendCodeNum = byCodeNum;
		pClientTcpLink->m_nRecvCodeNum = byCodeNum;
		*(INT*)pClientTcpLink->GAP_78 = 1;
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:974
		// the client version handed to script is the constant 281, not a received field
		pSubsystem->eventOnGameVersion(nServerVersion, 281, nEvent);
		return;
	}

	// slot 16 (+0x40) Close(0), not the OnClose callback
#if RECOMP_PENDING_DECLS
	pClientTcpLink->Close(0);
#else
	pClientTcpLink->Close();
#endif
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:963
	pSubsystem->eventOnNotLatestVersion();
	GLog->Logf(TEXT("IsTrial:%d, PatchVersion:%d, Full:%d, Trial:%d"), g_bIsTrial, g_nPatchVersion, nFullVersion, nTrialVersion);
}

// 0x1110ECD0 [server->client opcode 2]  Unpack "dd"; replies with client opcode 1 (no fields)
void OnServerTime(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nTick, nServerTime;
	HuxleyUnpack(byData, "dd", &nTick, &nServerTime);
	INT nMaskedTick = nTick & 0x7FFFFFFF;

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:988
	pSubsystem->eventOnServerTick(nMaskedTick);

	pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:989
	pSubsystem->eventOnServerTime(nServerTime);

	pClientTcpLink->Send(1, "");	// unk_11F2C15E: empty format (assumed; 1 byte string)
}
