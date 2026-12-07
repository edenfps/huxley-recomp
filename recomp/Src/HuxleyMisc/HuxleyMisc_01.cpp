// HuxleyMisc_01.cpp - huxleymisc slice 01 (functions idx 1-59 of huxleymisc.tags.tsv, huxleymisc.c lines 1-2022).
// Six small source files of HuxleyMMOGame.exe that sit between the big ones:
//   fhuxleytcplink.cpp        2  (listen / connect on the TCP link)
//   servertcplink.cpp        22  (CServerTcpLink: the dedicated battle server's link to the backend)
//   huxleygametcplink.cpp     2  (the two "member state" senders shared by the client and server links)
//   mmoprotocol.cpp           6  (packet pack/unpack by format letters, the cipher tables, the frame checksum)
//   huxleyitemsystemhelper.cpp 21 (UHuxleyItemSystemHelper native bodies, FPlayerItem2 alloc/dealloc, wrapper ctors)
//   ahuxleybot.cpp            6  (aim/rotation update of the AI bots, JumpOverWall, Tick; the rest of the file is in later slices)
// Generated pieces (IMPLEMENT_CLASS, ctors/dtors, TArray helpers, event wrappers, nullsubs) are only listed in
// HuxleyMisc_01.NOTES.md. Definitions that need a declaration the generated headers do not have yet are inside
// RECOMP_PENDING_DECLS (declarations in HuxleyMisc_01.decls).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleyMisc_01.types.h"
#include "../ClientTcpLink/ClientTcpLink_05.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// ---- routines / globals outside this slice (names ours unless the IDB or another slice already chose one) ----
BYTE* HuxleyPackV(BYTE* byData, const ANSICHAR** ppFormat);                       // 0x111C1120 (defined below)
BYTE  HuxleyPacketChecksum(CPacket2* pbyPacket, WORD nSize);                      // 0x111C1520 (defined below)
void  HuxleyEncryptData(INT nCodeNum, BYTE* byData, INT nSize);                   // 0x111C0FF0 (defined below)
void  HuxleyDecryptData(INT nCodeNum, BYTE* byData, INT nSize);                   // 0x111C1090 (defined below)
BYTE* HuxleyUnpackV(BYTE* byData, const ANSICHAR** ppFormat);                     // 0x111C1320 (defined below)
extern INT HuxleyProcPermissionRegister(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd, INT nReplyOpcode);   // 0x111C0920 (ClientTcpLink_01)
extern INT ItemSystemHelper_AddGoods(FPlayerItem2* pStore, BYTE bInventory, INT nItemID, INT nAmount, INT nMaxAcc);     // 0x111D9490 (not in any slice yet; name is ours)
// GIsRequestingExit (UBOOL, Core.h) is the dword at 0x123A2BF8 (initialised to -1 in the image; guess from its 60 users incl. appRequestExit 0x1097B680)

// The 3240 exe tables of the cipher (MMOProtocol.cpp). Each row is a 256-entry byte substitution.
extern BYTE g_nEncryptTable[64][256];                                             // 0x11F8D1F0 (the image has room for 100 rows before the decrypt table)
extern BYTE g_nDecryptTable[64][256];                                             // 0x11F935F0

// UWorld +0xD8 holds a pointer to an object whose dword at +0x50 is the "player state" byte the account link reports with
// every member-state packet (255 when there is no such object). The class of that object is not identified. 64BIT: offsets.
#define HUXLEY_UWORLD_STATEOBJ_OFFSET   0xD8
#define HUXLEY_STATEOBJ_STATE_OFFSET    0x50
static FORCEINLINE INT HuxleyGetMemberStateByte()
{
	// exe 0x111C084B: GWorld (+0xD8) NetDriver, its +0x50 = ClientConnections.Num() (the exe's UNetDriver layout); use the field
	// so the value is right in our layout too (the raw +0x50 read 0 instead of the connection count).
	if (GWorld && GWorld->NetDriver)
	{
		return GWorld->NetDriver->ClientConnections.Num();
	}
	return 255;
}

/*=============================================================================
	fhuxleytcplink.cpp
=============================================================================*/

// 0x10940410  [FHuxleyTcpLink vtable slot 10 (+40)]  name ours: ListenSocket. Creates the non-blocking listen socket on
// nPort (bound to the local host address, or INADDR_ANY when GetLocalHostAddr says so) and sets m_nState to 1.
// The same function is the slot-10 entry of CClientTcpLink, CServerTcpLink and CHuxleyGameTcpLink (nobody overrides it).
#if RECOMP_PENDING_DECLS
void FHuxleyTcpLink::Slot10(INT nPort)
{
	m_SockAddr.sin_family = AF_INET;
	m_Socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	check(m_Socket != INVALID_SOCKET);					// FHuxleyTcpLink.cpp:361
	u_long argp = 1;
	ioctlsocket(m_Socket, FIONBIO, &argp);
	argp = 1;
	setsockopt(m_Socket, SOL_SOCKET, SO_REUSEADDR, (const char*)&argp, sizeof(argp));
	m_nPort = nPort;
	m_SockAddr.sin_port = htons((WORD)nPort);
	// 3240 FInternetIpAddr starts with the network-order IPv4 address (see ClientTcpLink_09 NOTES); GetLocalHostAddr returns
	// TRUE when the host binds to every address, in which case the exe uses 0.
	DWORD nLocalAddr = 0;
	DWORD nAddr = FSocketSubsystemWindows_GetLocalHostAddr(*GWarn, &nLocalAddr) ? 0 : nLocalAddr;
	m_SockAddr.sin_addr.S_un.S_addr = nAddr;
	if (bind(m_Socket, (const sockaddr*)&m_SockAddr, sizeof(sockaddr_in)) < 0)
	{
		appErrorf(TEXT("Failed to bind listen socket"));		// FHuxleyTcpLink.cpp:370
	}
	if (listen(m_Socket, 200) < 0)
	{
		appErrorf(TEXT("Failed to listen on TCP socket"));		// FHuxleyTcpLink.cpp:373
	}
	GWarn->Logf(TEXT("TCP socket %d listening on port %d"), m_Socket, m_nPort);
	m_nState = 1;
}
#endif

// 0x109405E0  [FHuxleyTcpLink vtable slot 11 (+44)]  ConnectSocket(nAddr, nPort): drops an open socket, makes a fresh
// non-blocking one bound to an ephemeral port on the local host address and starts the connect. nAddr is in host order.
void FHuxleyTcpLink::ConnectSocket(DWORD nAddr, INT nPort)
{
	if (m_nState)
	{
		closesocket(m_Socket);
		m_Socket = INVALID_SOCKET;
		m_nState = 0;
	}
	m_SockAddr.sin_family = AF_INET;
	m_Socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	check(m_Socket != INVALID_SOCKET);					// FHuxleyTcpLink.cpp:630
	u_long argp = 1;
	ioctlsocket(m_Socket, FIONBIO, &argp);
	m_SockAddr.sin_family = AF_INET;
	DWORD nLocalAddr = 0;
	DWORD nLocal = FSocketSubsystemWindows_GetLocalHostAddr(*GWarn, &nLocalAddr) ? 0 : nLocalAddr;
	m_SockAddr.sin_addr.S_un.S_addr = nLocal;
	m_SockAddr.sin_port = htons(0);
	m_nPort = 0;
	argp = 1;
	setsockopt(m_Socket, SOL_SOCKET, SO_REUSEADDR, (const char*)&argp, sizeof(argp));
	if (bind(m_Socket, (const sockaddr*)&m_SockAddr, sizeof(sockaddr_in)) < 0)
	{
		appErrorf(TEXT("Failed to bind connect socket"));		// FHuxleyTcpLink.cpp:642
	}
	INT nNameLen = sizeof(sockaddr_in);
	getsockname(m_Socket, (sockaddr*)&m_SockAddr, &nNameLen);
	m_nPort = ntohs(m_SockAddr.sin_port);
	sockaddr Name;
	Name.sa_family = AF_INET;
	*(WORD*)Name.sa_data = htons((WORD)nPort);
	*(DWORD*)&Name.sa_data[2] = htonl(nAddr);
	if (connect(m_Socket, &Name, sizeof(sockaddr_in)) < 0 && WSAGetLastError() != WSAEWOULDBLOCK)
	{
		GWarn->Logf(TEXT("Connect() returned SOCKET_ERROR: %d"), WSAGetLastError());
	}
	m_nState = 2;
}

/*=============================================================================
	servertcplink.cpp   (CServerTcpLink: opcodes the backend sends to the battle server, and what the server sends back)
=============================================================================*/

// 0x111AAE80  [CServerTcpLink vtable slot 4 (+16)]  Send. Frame: WORD size (incl. the 2 size bytes), BYTE type, payload;
// no checksum and no encryption on this link (unlike the client's CClientTcpLink::SendArgs). The stack buffer is 0x1004 bytes
// although the check allows only 0x1000.
INT CServerTcpLink::Send(BYTE byType, const ANSICHAR* szFormat, ...)
{
	CServerPacket stPacket;
	stPacket.m_byType = byType;
	// 64BIT: the exe stores the low 16 bits of (end pointer - &stPacket); here the byte distance.
	stPacket.m_nSize = (WORD)(HuxleyPackV(stPacket.m_byData, &szFormat) - (BYTE*)&stPacket);
	check(MAX_SERVER_PACKETDATA > stPacket.Size);		// ServerTcpLink.cpp:253 (0x111AAED4)
	return FHuxleyTcpLink::Send2((BYTE*)&stPacket, stPacket.m_nSize);
}

// 0x111AAF40  [server opcode 2, handler table entry 2]  name ours: ServerProcClose. The backend tells the battle server to
// drop the link: Close(1) through the vtable (+64, slot 16).
void ServerProcClose(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd)
{
	pServerTcpLink->Close(1);
}

// 0x111AAF50  [server opcode 4]  name ours: ServerProcPermissionRegister. Same MMOPermission body parser as client opcode 55 /
// 157 (0x111C0920, huxleygametcplink.cpp) with reply opcode 9.
void ServerProcPermissionRegister(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd)
{
	HuxleyProcPermissionRegister((CClientTcpLink*)pServerTcpLink, byData, byEnd, 9);
}

// 0x111AAF90  [CServerTcpLink vtable slot 27 (+108)]  name ours: SendReadyState. Client slot 27 is empty; the server link sends
// op 8 "bb" through the huxleygametcplink.cpp helper 0x111C0770 (see HuxleyMisc_01.decls). The battle backend reads op 8 as a
// WORD max-player count (BattleBackendReadyHandler), which the two bytes form only while the second byte is 0.
#if RECOMP_PENDING_DECLS
void CServerTcpLink::Slot27()
{
	SendReadyState(8);
}
#endif

// 0x111AAFA0  [slot 28 (+112)]  SendJoinedPlayerState: op 10 "db" (PID, state byte) through the CClientTcpLink member
// SendMemberState, called non-virtually on the server link (the exe never tells the two apart). Backend: PlayerJoined (op 10).
void CServerTcpLink::SendJoinedPlayerState(INT nPID)
{
	if (nPID)
	{
		((CClientTcpLink*)this)->SendMemberState(10, nPID);			// 0x111C07E0
	}
}

// 0x111AAFC0  [slot 29 (+116)]  name ours: SendLeftPlayerState. op 11 "db" through the second helper 0x111C0880. Backend: PlayerLeft (op 11).
#if RECOMP_PENDING_DECLS
void CServerTcpLink::Slot29(INT nArg)
{
	if (nArg)
	{
		SendMemberState2(11, nArg);							// 0x111C0880
	}
}
#endif

// 0x111AAFE0  [slot 30 (+120)]  tail-jumps to slot 29 (+116) with the same argument, so on this link SendQuestRoomNotice is
// the "player left" sender.
void CServerTcpLink::SendQuestRoomNotice(INT nRoomPID)
{
	Slot29(nRoomPID);
}

// 0x111AB060  [slot 23 (+92)]  OnClose: raises the global exit request and logs.
void CServerTcpLink::OnClose()
{
	GIsRequestingExit = 1;
	GLog->Logf(TEXT("[MMO] Server Disconnected!"));
}

// 0x111AB080  non-virtual (called by OnDataReceived). Same frame walk as the client's GetNextPacket, minus the decryption.
CPacket* CServerTcpLink::GetNextPacket()
{
	if (GetRecvBufferSize() < 2)
	{
		return NULL;
	}
	CPacket* pPacket = (CPacket*)m_RecvBuffer.GetData();
	if (pPacket->m_nSize == 0)
	{
		check(FALSE);									// ServerTcpLink.cpp:223
		return NULL;
	}
	if (m_RecvBuffer.Num() >= (INT)pPacket->m_nSize)
	{
		return pPacket;
	}
	return NULL;
}

// 0x111AB110  [slot 24 (+96)]  OnDataReceived: dispatch every complete frame through g_pServerPacketTypeFunctions (12 opcodes).
void CServerTcpLink::OnDataReceived()
{
	// +0x64 is the first dword of FHuxleyTcpLink::UNK_64 (as in CClientTcpLink::OnDataReceived)
	if (m_nMode == 1)
	{
		check(FALSE);									// ServerTcpLink.cpp:185
		return;
	}
	for (CPacket* pstPacket = GetNextPacket(); pstPacket; pstPacket = GetNextPacket())
	{
		check(0 < INT(pstPacket->m_nSize));				// ServerTcpLink.cpp:192
		INT nPacketType = pstPacket->m_byType;
		if ((DWORD)nPacketType >= 12)
		{
			GLog->Logf(TEXT("[NETWORK] Wrong packet type! (Type:%d)"), nPacketType);
		}
		else
		{
			FServerPacketHandler pFunction = g_pServerPacketTypeFunctions[nPacketType];
			if (pFunction)
			{
				pFunction(this, pstPacket->m_byData, (BYTE*)pstPacket + pstPacket->m_nSize);
			}
			else
			{
				GLog->Logf(TEXT("[NETWORK] Do not exist packet process function! (Type:%d)"), nPacketType);
				check(FALSE);							// ServerTcpLink.cpp:198
			}
		}
		// the exe reads pstPacket->Size again after the handler (the handler may have closed the link)
		m_RecvBuffer.Remove(0, pstPacket->m_nSize);
	}
}

// 0x111AB2B0  [server opcode 0]  name ours: ServerProcVerify. "b" answer; 0 = accepted. The version in the failure log is the
// constant 19 (the same value the backend's BattleBackendStart carries).
void ServerProcVerify(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	HuxleyUnpack(byData, "b", &byAnswer);
	if (byAnswer)
	{
		pServerTcpLink->Close(1);						// vtable +64
		GLog->Logf(TEXT("[MMO] BattleServer verify failed! (Answer:%d, Version:%d)"), byAnswer, 19);
	}
	else
	{
		pServerTcpLink->m_bBattleVerified = 1;
		GLog->Logf(TEXT("[MMO] Wait for battle start from GameServer..."));
	}
}

// 0x111AB320  [server opcode 8]  name ours: ServerProcUpdateItem. "dm32" = PID, GenericItem. Twin of the client's quest-peer
// mirror (opcode 120, OnQuestUpdateSkillInfo): for every PRI with that PID, SubItem(item slot) then AddItem(item); this
// server-side copy only logs "UpdateItem Success" (no OnQuestUpdateSkillInfo event).
void ServerProcUpdateItem(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	FGenericItem* pItem;
	HuxleyUnpack(byData, "dm", &nPID, &pItem, 32);
	GLog->Logf(TEXT("[MMO] UpdateItem (PID:%d Inven:%d Cell:%d Index:%d )"), nPID, pItem->bInventoryIndex, pItem->bInventoryCell, pItem->nItemID);

	const TArray<APlayerReplicationInfo*>* pPRIArray = &GWorld->GetWorldInfo()->GRI->PRIArray;
	check(pPRIArray);									// ServerTcpLink.cpp:362
	for (INT i = 0; i < pPRIArray->Num(); i++)
	{
		AHuxleyMultiPlayerReplicationInfo* pPRI = (AHuxleyMultiPlayerReplicationInfo*)(*pPRIArray)(i);
		check(pPRI->IsA( AHuxleyMultiPlayerReplicationInfo::StaticClass()));	// ServerTcpLink.cpp:367
		if (pPRI->nPID == nPID)
		{
			UHuxleyItemWrapper* pWrapper = pPRI->eventGetItemWrapper();
			FPlayerItem2* pData = &pWrapper->m_Data;
			ItemStore_Remove(pData, pItem->bInventoryIndex, pItem->bInventoryCell);		// 0x111164F0
			if (ItemStore_Insert(pItem, pData))											// 0x11116470
			{
				GLog->Logf(TEXT("[MMO] UpdateItem Success"));
			}
		}
	}
}

// 0x111AB520  [server opcode 9]  name ours: ServerProcSubItem. "dbb" = PID, inventory, cell.
void ServerProcSubItem(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	BYTE byInventory;
	BYTE byCell;
	HuxleyUnpack(byData, "dbb", &nPID, &byInventory, &byCell);
	GLog->Logf(TEXT("[MMO] SubItem (PID:%d Inven:%d Cell:%d )"), nPID, byInventory, byCell);

	const TArray<APlayerReplicationInfo*>* pPRIArray = &GWorld->GetWorldInfo()->GRI->PRIArray;
	check(pPRIArray);									// ServerTcpLink.cpp:392
	for (INT i = 0; i < pPRIArray->Num(); i++)
	{
		AHuxleyMultiPlayerReplicationInfo* pPRI = (AHuxleyMultiPlayerReplicationInfo*)(*pPRIArray)(i);
		check(pPRI->IsA( AHuxleyMultiPlayerReplicationInfo::StaticClass()));	// ServerTcpLink.cpp:397
		if (pPRI->nPID == nPID)
		{
			UHuxleyItemWrapper* pWrapper = pPRI->eventGetItemWrapper();
			if (ItemStore_Remove(&pWrapper->m_Data, byInventory, byCell))
			{
				GLog->Logf(TEXT("[MMO] SubItem Success"));
			}
		}
	}
}

// 0x111AB710  [server opcode 10]  name ours: ServerProcUpdateSkillSlot. "dm5" = PID, five skill-slot bytes; written into the
// player wrapper's nSkillSlot[0..4] of every PRI with that PID (twin of the client's opcode 122 mirror).
void ServerProcUpdateSkillSlot(CServerTcpLink* pServerTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	BYTE* pSkillSlot;
	HuxleyUnpack(byData, "dm", &nPID, &pSkillSlot, 5);
	GLog->Logf(TEXT("ProcUpdate_SkillSlot (PID:%d SkillSlot:%d/%d/%d/%d/%d)"),
		nPID, pSkillSlot[0], pSkillSlot[1], pSkillSlot[2], pSkillSlot[3], pSkillSlot[4]);

	const TArray<APlayerReplicationInfo*>* pPRIArray = &GWorld->GetWorldInfo()->GRI->PRIArray;
	check(pPRIArray);									// ServerTcpLink.cpp:421
	for (INT i = 0; i < pPRIArray->Num(); i++)
	{
		AHuxleyMultiPlayerReplicationInfo* pPRI = (AHuxleyMultiPlayerReplicationInfo*)(*pPRIArray)(i);
		check(pPRI->IsA( AHuxleyMultiPlayerReplicationInfo::StaticClass()));	// ServerTcpLink.cpp:426
		if (pPRI->nPID == nPID)
		{
			UHuxleyPlayerWrapper* pWrapper = pPRI->eventGetPlayerWrapper();
			for (INT nSlot = 0; nSlot < 5; nSlot++)
			{
				((INT*)pWrapper->m_stPlayer.nSkillSlot.GetTypedData())[nSlot] = pSkillSlot[nSlot];
				GLog->Logf(TEXT("ProcUpdate_SkillSlot (PID:%d Pos:%d SkillSlot:%d)"),
					nPID, nSlot, ((INT*)pWrapper->m_stPlayer.nSkillSlot.GetTypedData())[nSlot]);
			}
		}
	}
}

/*=============================================================================
	huxleygametcplink.cpp   (two near-identical senders; the exe has separate copies with different assert lines)
=============================================================================*/

// 0x111C07E0  CClientTcpLink::SendMemberState (declared in HuxleyTcpLink.h). Send(nOpcode, "db", nPID, state). Used by the
// client's SendJoinedPlayerState (ops 52 / 109) and, on the server link, by slot 28 (op 10).
INT CClientTcpLink::SendMemberState(INT nOpcode, INT nPID)
{
	check(nPID);										// HuxleyGameTcpLink.cpp:186
	INT nState = HuxleyGetMemberStateByte();
	return Send((BYTE)nOpcode, "db", nPID, nState);
}

// 0x111C0880  second copy, a member of the shared base class (name ours: SendMemberState2); used by CServerTcpLink slot 29.
#if RECOMP_PENDING_DECLS
INT CHuxleyGameTcpLink::SendMemberState2(INT nOpcode, INT nPID)
{
	check(nPID);										// HuxleyGameTcpLink.cpp:193
	INT nState = HuxleyGetMemberStateByte();
	return Send((BYTE)nOpcode, "db", nPID, nState);
}
#endif

/*=============================================================================
	mmoprotocol.cpp
=============================================================================*/

// 0x111C0FF0  [IDB EncryptData_sub_111C0FF0]  per-byte substitution with row nCodeNum of the encrypt table (rotating code 0..63).
void HuxleyEncryptData(INT nCodeNum, BYTE* byData, INT nSize)
{
	check(0 <= nCodeNum && 64 > nCodeNum);				// MMOProtocol.cpp:3833
	for (BYTE* pByte = byData; pByte != byData + nSize; ++pByte)
	{
		*pByte = g_nEncryptTable[nCodeNum][*pByte];
	}
}

// 0x111C1090  [IDB DecryptData_sub_111C1090]  inverse substitution. QUIRK: the assert is only `64 > nCodeNum` (signed), so a
// negative code passes it and indexes before the table.
void HuxleyDecryptData(INT nCodeNum, BYTE* byData, INT nSize)
{
	check(64 > nCodeNum);								// MMOProtocol.cpp:3848
	for (BYTE* pByte = byData; pByte != byData + nSize; ++pByte)
	{
		*pByte = g_nDecryptTable[nCodeNum][*pByte];
	}
}

// 0x111C1120  Pack: writes the arguments of a cdecl vararg block into a packet by format letters. ppFormat points at the vararg
// block { format string pointer, args... }. Letters: I 8 bytes (two dwords), b byte (int slot), d dword, f double -> float,
// m (const void*, INT n) memcpy, s NUL-terminated string (NULL -> one 0 byte), w word (int slot). Returns the end of the data.
// QUIRK: an unknown letter only runs check(FALSE) and the loop goes on with the next letter. 64BIT: vararg slot sizes.
BYTE* HuxleyPackV(BYTE* byData, const ANSICHAR** ppFormat)
{
	const BYTE* pFormat = (const BYTE*)*ppFormat;
	BYTE* pArg = (BYTE*)(ppFormat + 1);
	for (;;)
	{
		switch ((ANSICHAR)*pFormat++)
		{
		case '\0':
			return byData;
		case 'I':
			((DWORD*)byData)[0] = ((DWORD*)pArg)[0];
			((DWORD*)byData)[1] = ((DWORD*)pArg)[1];
			pArg += 8;
			byData += 8;
			break;
		case 'b':
			*byData++ = *pArg;
			pArg += 4;
			break;
		case 'd':
			*(DWORD*)byData = *(DWORD*)pArg;
			pArg += 4;
			byData += 4;
			break;
		case 'f':
			*(FLOAT*)byData = (FLOAT)*(DOUBLE*)pArg;
			pArg += 8;
			byData += 4;
			break;
		case 'm':
		{
			const void* pSrc = *(const void**)pArg;
			INT nBytes = *(INT*)(pArg + 4);
			pArg += 8;
			appMemcpy(byData, pSrc, nBytes);
			byData += nBytes;
			break;
		}
		case 's':
		{
			const BYTE* pString = *(const BYTE**)pArg;
			pArg += 4;
			if (pString)
			{
				BYTE byChar;
				do
				{
					byChar = *pString;
					*byData++ = *pString++;
				}
				while (byChar);
			}
			else
			{
				*byData++ = 0;
			}
			break;
		}
		case 'w':
			*(WORD*)byData = *(WORD*)pArg;
			pArg += 4;
			byData += 2;
			break;
		default:
			check(FALSE);								// MMOProtocol.cpp:3929
			break;
		}
	}
}

// 0x111C1320  Unpack worker: reads a packet by format letters into the pointers of the vararg block. ppFormat as for
// HuxleyPackV. Letters: I 8 bytes, M (void* dest, INT n) memcpy, S copy a NUL string to a buffer, b byte, d dword, f float,
// m (void** ppOut, INT n) pointer into the packet then skip n, s pointer to the NUL string then skip it, w word.
// QUIRK: as for Pack, an unknown letter only runs check(FALSE). 64BIT: m/s store the pointer through a DWORD* in the exe.
BYTE* HuxleyUnpackV(BYTE* byData, const ANSICHAR** ppFormat)
{
	const ANSICHAR* pFormat = *ppFormat;
	void** ppArg = (void**)ppFormat;
	for (;;)
	{
		switch (*pFormat++)
		{
		case '\0':
			return byData;
		case 'I':
		{
			DWORD* pOut = (DWORD*)ppArg[1];
			ppArg++;
			pOut[0] = ((DWORD*)byData)[0];
			pOut[1] = ((DWORD*)byData)[1];
			byData += 8;
			break;
		}
		case 'M':
		{
			void* pDest = ppArg[1];
			INT nBytes = (INT)(PTRINT)ppArg[2];
			ppArg += 2;
			appMemcpy(pDest, byData, nBytes);
			byData += nBytes;
			break;
		}
		case 'S':
		{
			BYTE* pOut = (BYTE*)ppArg[1];
			ppArg++;
			BYTE byChar;
			do
			{
				byChar = *byData;
				*pOut++ = *byData++;
			}
			while (byChar);
			break;
		}
		case 'b':
		{
			BYTE* pOut = (BYTE*)ppArg[1];
			ppArg++;
			*pOut = *byData++;
			break;
		}
		case 'd':
		{
			DWORD* pOut = (DWORD*)ppArg[1];
			ppArg++;
			*pOut = *(DWORD*)byData;
			byData += 4;
			break;
		}
		case 'f':
		{
			FLOAT* pOut = (FLOAT*)ppArg[1];
			ppArg++;
			*pOut = *(FLOAT*)byData;
			byData += 4;
			break;
		}
		case 'm':
		{
			BYTE** pOut = (BYTE**)ppArg[1];
			INT nBytes = (INT)(PTRINT)ppArg[2];
			ppArg += 2;
			*pOut = byData;
			byData += nBytes;
			break;
		}
		case 's':
		{
			BYTE** pOut = (BYTE**)ppArg[1];
			ppArg++;
			*pOut = byData;
			byData += strlen((const char*)byData) + 1;
			break;
		}
		case 'w':
		{
			WORD* pOut = (WORD*)ppArg[1];
			ppArg++;
			*pOut = *(WORD*)byData;
			byData += 2;
			break;
		}
		default:
			check(FALSE);								// MMOProtocol.cpp:4031
			break;
		}
	}
}

// 0x111C1510  HuxleyUnpack (declared in HuxleyTcpLink.h): the variadic front of the worker above.
BYTE* HuxleyUnpack(BYTE* byData, const ANSICHAR* szFormat, ...)
{
	return HuxleyUnpackV(byData, &szFormat);
}

// 0x111C1520  frame checksum of the client -> server direction (CPacket2 with m_byCrc = 0 while summing). Sums 16-bit words
// (first byte high) of the first nSize bytes, an odd trailing byte is dropped, folds the carries and returns the one's
// complement of the low byte.
BYTE HuxleyPacketChecksum(CPacket2* pbyPacket, WORD nSize)
{
	check(pbyPacket);									// MMOProtocol.cpp:4053
	INT nLength = nSize;
	if (nSize % 2)
	{
		nLength = nSize - 1;
	}
	DWORD nChecksum = 0;
	if (nLength > 0)
	{
		const BYTE* pByte = (const BYTE*)pbyPacket;
		for (INT nWords = ((nLength - 1) >> 1) + 1; nWords > 0; nWords--)
		{
			DWORD nHigh = (DWORD)pByte[0] << 8;
			DWORD nLow = pByte[1];
			pByte += 2;
			nChecksum += nLow ^ nHigh;
		}
	}
	for (DWORD nCarry = nChecksum >> 16; nChecksum >> 16; nCarry = nChecksum >> 16)
	{
		nChecksum = nCarry + (WORD)nChecksum;
	}
	return (BYTE)~(BYTE)nChecksum;
}

/*=============================================================================
	huxleyitemsystemhelper.cpp
=============================================================================*/

// All bodies below work on the wrapper's FPlayerItem2 at UHuxleyItemWrapper +0x44 (m_Data) and take `this` only as a
// placeholder (the static script functions never use it).

// 0x111D9720  FPlayerItem2::Dealloc (static function pointer dword_123F1074, assigned by the start-up routine 0x11C7D4F0).
// Empties every inventory (size and count to 0, list freed). Name ours.
void HuxleyItemSystem_DeallocPlayerItem(FPlayerItem2* pPlayerItem)
{
	for (INT i = 0; i < INVEN_END; i++)
	{
		FItemInventory& Inventory = pPlayerItem->Inventories[i];
		Inventory.bSize = 0;
		Inventory.bCount = 0;
		Inventory.List.Empty();
	}
}

// 0x111D9760  UHuxleyItemSystemHelper::FindEmptyCell. First empty cell of the inventory (nItemID == 0) into bCell.
// False for an inventory >= 7, a full inventory (bSize < bCount + 1) or no empty cell. (The exe keeps a found-counter and
// a one-element output array; the counter stops the search at the first hit.)
UBOOL UHuxleyItemSystemHelper::FindEmptyCell(UHuxleyItemWrapper* Wrapper, BYTE bInventory, BYTE& bCell)
{
	if (bInventory >= INVEN_END)
	{
		return FALSE;
	}
	FItemInventory& Inventory = Wrapper->m_Data.Inventories[bInventory];
	BYTE bSize = Inventory.bSize;
	if (bSize < Inventory.bCount + 1)
	{
		return FALSE;
	}
	BYTE bFound = 0;
	BYTE bIndex = 0;
	if (bSize == 0)
	{
		return FALSE;
	}
	for (;;)
	{
		if (Inventory.List(bIndex).nItemID == 0)
		{
			(&bCell)[bFound] = bIndex;
			bFound++;
		}
		if (bFound >= 1)
		{
			return TRUE;
		}
		bIndex++;
		if (bIndex >= bSize)
		{
			return FALSE;
		}
	}
}

// 0x111D97F0  UHuxleyItemSystemHelper::ResetPlayerItem -> 0x11116810 (reset the inventories named in the mask)
void UHuxleyItemSystemHelper::ResetPlayerItem(UHuxleyItemWrapper* Wrapper, INT nRequiredInventories)
{
	ItemStore_ResetInventories(&Wrapper->m_Data, nRequiredInventories);
}

// 0x111D9810  AddItemId: a fresh item {nItemID, nCount = 10, inventory, cell, rest 0} put into its cell. QUIRK: nCount is the
// constant 10 (not a parameter).
UBOOL UHuxleyItemSystemHelper::AddItemId(UHuxleyItemWrapper* Wrapper, BYTE bInventory, BYTE bCell, INT nItemID)
{
	FGenericItem Item;
	appMemzero(&Item, sizeof(Item));
	Item.nItemID = nItemID;
	Item.nCount = 10;
	Item.bInventoryIndex = bInventory;
	Item.bInventoryCell = bCell;
	return (BYTE)ItemStore_Insert(&Item, &Wrapper->m_Data);		// 0x11116470
}

// 0x111D9870  AddItemData: the given item with its inventory/cell overwritten by the arguments.
UBOOL UHuxleyItemSystemHelper::AddItemData(UHuxleyItemWrapper* Wrapper, BYTE bInventory, BYTE bCell, FGenericItem Item)
{
	FGenericItem Local = Item;
	Local.bInventoryIndex = bInventory;
	Local.bInventoryCell = bCell;
	return (BYTE)ItemStore_Insert(&Local, &Wrapper->m_Data);		// 0x11116470
}

// 0x111D98C0  AddItem: the item into the cell it names.
UBOOL UHuxleyItemSystemHelper::AddItem(UHuxleyItemWrapper* Wrapper, FGenericItem Item)
{
	return (BYTE)ItemStore_Insert(&Item, &Wrapper->m_Data);			// 0x11116470
}

// 0x111D98E0  SubItem: clear (bInventory, bCell).
UBOOL UHuxleyItemSystemHelper::SubItem(UHuxleyItemWrapper* Wrapper, BYTE bInventory, BYTE bCell)
{
	return (BYTE)ItemStore_Remove(&Wrapper->m_Data, bInventory, bCell);	// 0x111164F0
}

// 0x111D9900  GetItem: copy a non-empty cell out.
UBOOL UHuxleyItemSystemHelper::GetItem(UHuxleyItemWrapper* Wrapper, BYTE bInventory, BYTE bCell, FGenericItem& Item)
{
	return (BYTE)ItemStore_Get(&Wrapper->m_Data, &Item, bInventory, bCell);	// 0x111167B0
}

// 0x111D9930  UpdateItem: overwrite the cell the item names when it holds the same item id.
UBOOL UHuxleyItemSystemHelper::UpdateItem(UHuxleyItemWrapper* Wrapper, FGenericItem Item)
{
	return (BYTE)ItemStore_Replace(&Item, &Wrapper->m_Data);			// 0x11116400
}

// 0x111D9950  AddGoodsItem: -1 unless the id is a goods item (type 5), then the stacking helper 0x111D9490.
INT UHuxleyItemSystemHelper::AddGoodsItem(UHuxleyItemWrapper* Wrapper, BYTE bInventory, INT nItemID, INT nAmount, INT nMaxAcc)
{
	if (HuxleyItem_GetItemType(nItemID) != ITEM_TYPE_GOODS)			// 0x114254C0
	{
		return -1;
	}
	return ItemSystemHelper_AddGoods(&Wrapper->m_Data, bInventory, nItemID, nAmount, nMaxAcc);
}

// 0x111D99D0  FPlayerItem2::Alloc (static function pointer dword_123F1078, assigned by 0x11C7D4F0). Gives every inventory its
// size from the global size table, a zeroed cell list of that length and its index, then resets all inventories. Name ours.
void HuxleyItemSystem_AllocPlayerItem(FPlayerItem2* pPlayerItem)
{
	for (INT i = 0; i < INVEN_END; i++)
	{
		FItemInventory& Inventory = pPlayerItem->Inventories[i];
		Inventory.bSize = g_pInvenSizes[i];						// 0x123F42D0
		Inventory.List.Empty(Inventory.bSize);
		Inventory.List.AddZeroed(Inventory.bSize);
		Inventory.bInventoryIndex = (BYTE)i;
	}
	ItemStore_ResetInventories(pPlayerItem, -1);					// 0x11116810
}

/*=============================================================================
	ahuxleybot.cpp
=============================================================================*/

// rand() * (1/32767.0): the exe's appFrand (0x1093DD40) returns a double.
static FORCEINLINE DOUBLE HuxBotFrand()
{
	return (DOUBLE)appRand() * 0.000030518509;
}

#if RECOMP_PENDING_DECLS
// 0x11225210  [AHuxleyBot::UpdatePawnRotation]  vtable +896 (slot 224 = AAIController::UpdatePawnRotation)
// The engine routine (focal point from Focus, nav-point glide correction) plus Huxley's aim error: when the bot's Focus is
// the enemy it is tracking (CurrentlyTrackedEnemy, bEnemyIsVisible) the focal point is pushed sideways by an error whose angle
// is CurrentAimError (refreshed every ErrorUpdateFrequency seconds through the script event AdjustAimError) and raised/lowered a
// little. QUIRK: the new focal point lives in a function-local STATIC shared by every bot, so a bot whose error timer has not
// elapsed takes the point the last refreshing bot computed. Ends like AHuxleyAI's version: the pawn rotates toward FocalPoint,
// the controller's Rotation = pawn Rotation with the Pitch aimed from the pawn's eye at the focal point.
void AHuxleyBot::UpdatePawnRotation()
{
	if (Focus)
	{
		FVector Target;
		if (Focus == Pawn)
		{
			// focus is itself: a point 1000 uu ahead of the pawn
			FVector Forward = Pawn->Rotation.Vector();							// 0x10A1D7C0
			FVector Ahead(Forward.X * 1000.0f, Forward.Y * 1000.0f, 1000.0f * Forward.Z);
			Target = FVector(Pawn->Location.X + Ahead.X, Pawn->Location.Y + Ahead.Y, Pawn->Location.Z + Ahead.Z);
		}
		else
		{
			Target = Focus->GetTargetLocation(Pawn);							// vtable +320 (slot 80)
		}
		FocalPoint = Target;
		TrackedVelocity = Focus->Velocity;										// +0x50C <- Focus +0x104

		if (Pawn && CurrentlyTrackedEnemy && Focus == CurrentlyTrackedEnemy)
		{
			static FVector AimedFocalPoint(0.0f, 0.0f, 0.0f);					// guard dword_123F12DC, data 0x123F12D0..D8
			if (bEnemyIsVisible)
			{
				FVector Delta = FocalPoint - Pawn->Location;
				if (WorldInfo->TimeSeconds - LastErrorUpdateTime > ErrorUpdateFrequency)
				{
					LastErrorUpdateTime = (FLOAT)(HuxBotFrand() * 0.1000000014901161 + WorldInfo->TimeSeconds);
					CurrentAimError = eventAdjustAimError(Delta.Size(), TRUE);	// 0x112224A0 -> script AdjustAimError
					FVector ToFocus = FocalPoint - Pawn->Location;
					FVector Side = (ToFocus ^ FVector(0.0f, 0.0f, 1.0f)).SafeNormal();
					FVector ToFocus2 = FocalPoint - Pawn->Location;
					FLOAT fAngle = (FLOAT)(CurrentAimError * 3.141592653589793 * 0.000030517578125);	// rotator units -> radians
					FLOAT fTan = appTan(fAngle);
					FVector Offset = Side * fTan;
					FLOAT fDist = ToFocus2.Size();
					Offset = Offset * fDist;
					AimedFocalPoint = FocalPoint + Offset;
					AimedFocalPoint.Z = (FLOAT)(HuxBotFrand() * CurrentAimError * 0.2 + AimedFocalPoint.Z);
				}
				FocalPoint = AimedFocalPoint;
			}
		}
		else
		{
			CurrentAimError = 0.0f;
			ANavigationPoint* NavFocus = Cast<ANavigationPoint>(Focus);			// 0x10AD0930
			if (NavFocus && CurrentPath && CurrentPath->Start && MoveTarget == NavFocus)
			{
				if (!Pawn->Velocity.IsZero())									// 0x10956BD0
				{
					if (Pawn->IsGlider())										// vtable +868
					{
						FocalPoint = bAdjusting ? AdjustLoc : Focus->Location;
					}
					else
					{
						FocalPoint = Focus->Location - CurrentPath->Start->Location + Pawn->Location;
					}
				}
			}
		}
	}

	Pawn->rotateToward(FocalPoint);												// vtable +872 (slot 218)
	Rotation = Pawn->Rotation;
	FVector EyeLocation(Pawn->Location.X + 0.0f, Pawn->Location.Y + 0.0f, Pawn->Location.Z + Pawn->BaseEyeHeight);
	FVector ToFocusEye(FocalPoint.X - EyeLocation.X, FocalPoint.Y - EyeLocation.Y, FocalPoint.Z - EyeLocation.Z);
	if (Focus && Focus->GetAPawn() && !Cast<AVehicle>(Focus))					// vtable +720 (slot 180); 0x10BDBC50 = Cast<AVehicle>
	{
		ToFocusEye.Z = ((APawn*)Focus)->BaseEyeHeight + ToFocusEye.Z;
	}
	Rotation.Pitch = ToFocusEye.Rotation().Pitch;								// 0x10A19BE0; only the Pitch is taken
}

// 0x11225890  [AHuxleyBot::JumpOverWall]  vtable +892 (slot 223 = AAIController::JumpOverWall(FVector WallNormal))
// Runs the engine's version (0x10BD7420: launches the pawn along the wall normal), then flags the bot as jumping over a wall
// with its apex notification on, and puts the pawn into "no jump adjust / ready to double jump".
void AHuxleyBot::JumpOverWall(FVector WallNormal)
{
	AAIController::JumpOverWall(WallNormal);									// 0x10BD7420, direct call
	APawn* JumpPawn = Pawn;
	bJumpOverWall = TRUE;
	bNotifyApex = TRUE;
	AHuxleyPawn* HuxleyPawn = Cast<AHuxleyPawn>(JumpPawn);						// 0x111BE440
	if (HuxleyPawn)
	{
		HuxleyPawn->bNoJumpAdjust = TRUE;										// +0x3B4 |= 0x50 : bits 4 and 6
		HuxleyPawn->bReadyToDoubleJump = TRUE;
	}
}

// 0x112258F0  [AHuxleyAI_OthelloBase::UpdatePawnRotation]  vtable +896
// Only the machine-gun Othello (OthelloType == OTHELLO_MG) has its own aiming; every other pawn runs AHuxleyBot's version
// (direct call to 0x11225210). Same shape as that routine with three differences: the aim offset is recomputed every tick
// (only the error value is on the timer), there is no shared static (FocalPoint is changed in place) and the focal point is
// lowered by 80 uu on top of the random Z wobble. The bEnemyIsVisible and tracked-enemy tests are the same.
void AHuxleyAI_OthelloBase::UpdatePawnRotation()
{
	AHuxleyMMOCharacter_OthelloBase* OthelloPawn = Cast<AHuxleyMMOCharacter_OthelloBase>(Pawn);		// 0x11224F60
	if (!OthelloPawn || OthelloPawn->OthelloType != OTHELLO_MG)
	{
		AHuxleyBot::UpdatePawnRotation();										// 0x11225210
		return;
	}

	if (Focus)
	{
		FVector Target;
		if (Focus == Pawn)
		{
			FVector Forward = Pawn->Rotation.Vector();							// 0x10A1D7C0
			FVector Ahead(Forward.X * 1000.0f, Forward.Y * 1000.0f, 1000.0f * Forward.Z);
			Target = FVector(Pawn->Location.X + Ahead.X, Pawn->Location.Y + Ahead.Y, Pawn->Location.Z + Ahead.Z);
		}
		else
		{
			Target = Focus->GetTargetLocation(Pawn);							// vtable +320 (slot 80)
		}
		FocalPoint = Target;
		TrackedVelocity = Focus->Velocity;

		if (Pawn && CurrentlyTrackedEnemy && Focus == CurrentlyTrackedEnemy)
		{
			if (bEnemyIsVisible)
			{
				FVector Delta = FocalPoint - Pawn->Location;
				if (WorldInfo->TimeSeconds - LastErrorUpdateTime > ErrorUpdateFrequency)
				{
					LastErrorUpdateTime = (FLOAT)(HuxBotFrand() * 0.1000000014901161 + WorldInfo->TimeSeconds);
					CurrentAimError = eventAdjustAimError(Delta.Size(), TRUE);	// 0x112224A0
				}
				FVector ToFocus = FocalPoint - Pawn->Location;
				FVector Side = (ToFocus ^ FVector(0.0f, 0.0f, 1.0f)).SafeNormal();
				FVector ToFocus2 = FocalPoint - Pawn->Location;
				FLOAT fAngle = (FLOAT)(CurrentAimError * 3.141592653589793 * 0.000030517578125);
				FLOAT fTan = appTan(fAngle);
				FVector Offset = Side * fTan;
				FLOAT fDist = ToFocus2.Size();
				Offset = Offset * fDist;
				FocalPoint = FocalPoint + Offset;
				FLOAT fZ = (FLOAT)(HuxBotFrand() * CurrentAimError * 0.2 + FocalPoint.Z);
				FocalPoint.Z = (FLOAT)(fZ - 80.0);
			}
		}
		else
		{
			CurrentAimError = 0.0f;
			ANavigationPoint* NavFocus = Cast<ANavigationPoint>(Focus);			// 0x10AD0930
			if (NavFocus && CurrentPath && CurrentPath->Start && MoveTarget == NavFocus)
			{
				if (!Pawn->Velocity.IsZero())
				{
					if (Pawn->IsGlider())
					{
						FocalPoint = bAdjusting ? AdjustLoc : Focus->Location;
					}
					else
					{
						FocalPoint = Focus->Location - CurrentPath->Start->Location + Pawn->Location;
					}
				}
			}
		}
	}

	Pawn->rotateToward(FocalPoint);												// vtable +872
	Rotation = Pawn->Rotation;
	FVector EyeLocation(Pawn->Location.X + 0.0f, Pawn->Location.Y + 0.0f, Pawn->Location.Z + Pawn->BaseEyeHeight);
	FVector ToFocusEye(FocalPoint.X - EyeLocation.X, FocalPoint.Y - EyeLocation.Y, FocalPoint.Z - EyeLocation.Z);
	if (Focus && Focus->GetAPawn() && !Cast<AVehicle>(Focus))
	{
		ToFocusEye.Z = ((APawn*)Focus)->BaseEyeHeight + ToFocusEye.Z;
	}
	Rotation.Pitch = ToFocusEye.Rotation().Pitch;
}

// 0x11226050  [AHuxleyBot::Tick]  vtable +368 (slot 92 = AActor::Tick, same slot AHuxleyAI overrides at 0x11141810)
// After the AI tick, once per full tick (TickType 2): fires the delayed warning, re-evaluates the monitored pawn, rebuilds the
// saved-position history when the enemy changes and drops history older than TrackingReactionTime (keeping the newest entry
// that is old enough).
UBOOL AHuxleyBot::Tick(FLOAT DeltaTime, ELevelTick TickType)
{
	if (bNeedDelayedLeaveVehicle)
	{
		bNeedDelayedLeaveVehicle = FALSE;
		eventDelayedLeaveVehicle();												// generated event wrapper
	}
	UBOOL bResult = AHuxleyAI::Tick(DeltaTime, TickType);						// 0x11141810
	if (bResult && TickType == LEVELTICK_All)
	{
		if (WarningProjectile && !WarningProjectile->bDeleteMe && WorldInfo->TimeSeconds > WarningDelay)
		{
			eventDelayedWarning();												// 0x11222470
			WarningProjectile = NULL;
		}
		if (MonitoredPawn)
		{
			if (Pawn && !MonitoredPawn->bDeleteMe && MonitoredPawn->Controller)
			{
				if (!Pawn->SharingVehicleWith(MonitoredPawn))					// vtable +880 (slot 220)
				{
					FVector ToMonitored = MonitoredPawn->Location - Pawn->Location;
					FLOAT fMaxDistSq = MonitorMaxDistSq;
					if (ToMonitored.SizeSquared() > fMaxDistSq)						// 0x109F24E0
					{
						eventMonitoredPawnAlert();									// 0x11222660
					}
					else
					{
						FVector FromStart = MonitoredPawn->Location - MonitorStartLoc;
						DOUBLE dQuarter = fMaxDistSq * 0.25;
						if (FromStart.SizeSquared() > dQuarter
							|| (MonitoredPawn->Velocity.SizeSquared() > MonitoredPawn->GroundSpeed * 0.6000000238418579
								&& (FVector(MonitorStartLoc - Pawn->Location) | MonitoredPawn->Velocity) > 0.0f
								&& (MonitoredPawn->Location - Pawn->Location).SizeSquared() > dQuarter))
						{
							eventMonitoredPawnAlert();
						}
					}
				}
			}
			else
			{
				eventMonitoredPawnAlert();
			}
		}
		if (CurrentlyTrackedEnemy != Enemy)
		{
			SavedPositions.Empty();
			CurrentlyTrackedEnemy = Enemy;
			if (CurrentlyTrackedEnemy && !Cast<AHuxleyPawn>(CurrentlyTrackedEnemy))	// 0x111BE440
			{
				(void)Cast<AHuxleyVehicle>(CurrentlyTrackedEnemy);					// 0x1115FF20, result unused in the exe
			}
		}
		if (CurrentlyTrackedEnemy)
		{
			INT nStale = 0;
			if (SavedPositions.Num() > 0)
			{
				for (FEnemyPosition* pEntry = &SavedPositions(0); pEntry->Time <= WorldInfo->TimeSeconds - TrackingReactionTime; pEntry++)
				{
					if (++nStale >= SavedPositions.Num())
					{
						return bResult;
					}
				}
				if (nStale > 1)
				{
					SavedPositions.Remove(0, nStale - 1);							// 0x11224FE0
				}
			}
		}
	}
	return bResult;
}
#endif
