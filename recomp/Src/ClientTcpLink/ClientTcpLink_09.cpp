// ClientTcpLink_09.cpp - clienttcplink.cpp reconstruction, slice 09 (idx 636-677, 0x11120720 - 0x11122C20).
// 42 functions: 9 real (the client's connect-time members, five packet handlers and the P2P shared-state accessor) and
// 33 generated (struct copy constructors/dtors, TArray template instantiations, F_Player_ constructors, one
// CastChecked<UHuxleyPlayerWrapper>, and 11 UHuxleySubsystem::eventOnXxx wrappers). The generated ones are listed in
// ClientTcpLink_09.NOTES.md and are not written here.
//
// HuxleyUnpack letters used here: b BYTE, d INT, m (void** ppOut, INT nBytes) = pointer into the packet, skip nBytes.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "ClientTcpLink_04.types.h"
#include "ClientTcpLink_05.types.h"

// ---- helpers / globals outside this slice (names are ours) ----
extern INT         g_bIsTrial;                                              // 0x123991AC
// PORT3240: retail 0x12399D50 is one FCompatibilityLevelInfo (40 bytes, copied whole by FEngineLoop::PreInit 0x10910923 from
// appGetCompatibilityLevel); the recomp names are its fields: +0x00 CompositeLevel, +0x10 CPUSpeedLevel, +0x14 CPUMemoryLevel,
// +0x20 GPUDeviceLevel. They were separate zero globals here, so SetPreset(5)/AutoDetectSettings always chose preset 0.
#define g_CompatibilityLevelInfo ((DWORD)GCompatibilityLevelInfo.CompositeLevel)
#define g_dwCompatibilityLevel6 ((DWORD)GCompatibilityLevelInfo.CPUSpeedLevel)
#define g_dwCompatibilityLevel7 ((DWORD)GCompatibilityLevelInfo.CPUMemoryLevel)
#define g_dwCompatibilityLevelD70 ((DWORD)GCompatibilityLevelInfo.GPUDeviceLevel)
extern BYTE        g_byCompatibilityByte5;                                  // 0x12399D5C  (guess: client capability byte)
extern INT         g_nSimulJoinKey[4];                                      // 0x123EEA48..54  16-byte key stored by ConnectToServer, zeroed by slot 34
extern const TCHAR* GetWebzenRegistryKey();                                 // 0x1111D920  "Software\Webzen\HuxleyTheDystopia[_KR|_KRC]\" by build string, else a default path
extern FString     HuxleyIpToString(DWORD nIP, INT nPort);                  // 0x1093FF40  "%i.%i.%i.%i" (low byte first) + optional ":port"
extern FIpAddr     HuxleyMakeIpAddr(const TCHAR* strIP, INT nPort);         // 0x1093FAF0  thiscall FIpAddr ctor: dotted IP or gethostbyname, ntohl, Port

/*-----------------------------------------------------------------------------
	CClientTcpLink: connect-time members
-----------------------------------------------------------------------------*/

// 0x11120A40  reads (and creates on first run) the DWORD HKCU\<GetWebzenRegistryKey()>\NPT, default 12500000.
// Sent to the server in the connect packet. Purpose of the value is unknown (name is the registry value's).
INT HuxleyGetNPT()
{
	HKEY  hKey;
	DWORD dwDisposition;
	DWORD dwType;
	DWORD dwSize;
	DWORD dwData;

	if( RegOpenKeyExW(HKEY_CURRENT_USER, GetWebzenRegistryKey(), 0, KEY_READ | KEY_WRITE, &hKey) != ERROR_SUCCESS )
	{
		if( RegCreateKeyExW(HKEY_CURRENT_USER, GetWebzenRegistryKey(), 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &hKey, &dwDisposition) != ERROR_SUCCESS )
			return 0;
	}
	dwType = REG_DWORD;
	dwSize = 4;
	dwData = 0;
	if( RegQueryValueExW(hKey, TEXT("NPT"), NULL, &dwType, (LPBYTE)&dwData, &dwSize) != ERROR_SUCCESS )
	{
		dwData = 12500000;
		RegSetValueExW(hKey, TEXT("NPT"), 0, REG_DWORD, (const BYTE*)&dwData, 4);
	}
	RegCloseKey(hKey);
	return (INT)dwData;
}

#if RECOMP_PENDING_DECLS
// 0x11120B10  vtable slot 34 (+0x88). Resets the link before a connect: both cipher counters, the connected flag at +0x78,
// the server address, and the four-int join key global. Returns 0 (the result is never used).
INT CClientTcpLink::SetServerAddress(const TCHAR* strIP, INT nPort)
{
	m_nSendCodeNum = 0;
	m_nRecvCodeNum = 0;
	*(DWORD*)GAP_78 = 0;
	m_IpAddr = HuxleyMakeIpAddr(strIP, nPort);
	g_nSimulJoinKey[0] = 0;
	g_nSimulJoinKey[1] = 0;
	g_nSimulJoinKey[2] = 0;
	g_nSimulJoinKey[3] = 0;
	return 0;
}

// 0x11120B80  vtable slot 33 (+0x84). Client -> server opcode 0 "bbbbmb": the four bytes of the local host address (in
// memory order), an 11-byte compatibility block, then the trial flag. Returns the result of Send (header says void).
INT CClientTcpLink::SendConnect()
{
	// 11 bytes on the wire (packed): DWORD level info, then BYTE, BYTE, BYTE, then the DWORD NPT value.
#pragma pack(push,1)
	struct
	{
		DWORD LevelInfo;      // +0  g_CompatibilityLevelInfo
		BYTE  Byte4;          // +4  low byte of g_dwCompatibilityLevel6
		BYTE  Byte5;          // +5  g_byCompatibilityByte5
		BYTE  Byte6;          // +6  low byte of g_dwCompatibilityLevel7
		INT   NPT;            // +7  HuxleyGetNPT()
	} Compat;
#pragma pack(pop)

	FOutputDeviceNull NullOut;     // the exe passes a bare FOutputDevice on the stack; the routine only logs through it
	DWORD             LocalAddr = 0;
	FSocketSubsystemWindows_GetLocalHostAddr(NullOut, &LocalAddr);
	// the exe's GetLocalHostAddr stores the network-order IPv4 dword; its bytes are sent low byte first = first octet first
	const BYTE* pIp = (const BYTE*)&LocalAddr;

	Compat.NPT       = HuxleyGetNPT();
	Compat.Byte4     = (BYTE)g_dwCompatibilityLevel6;
	Compat.Byte6     = (BYTE)g_dwCompatibilityLevel7;
	Compat.LevelInfo = g_CompatibilityLevelInfo;
	Compat.Byte5     = g_byCompatibilityByte5;
	return Send(0, "bbbbmb", (INT)pIp[0], (INT)pIp[1], (INT)pIp[2], (INT)pIp[3], &Compat, (INT)11, g_bIsTrial);
}
#endif

/*-----------------------------------------------------------------------------
	Server -> client packet handlers
-----------------------------------------------------------------------------*/

// 0x11120DC0 [server->client opcode 156]  "dm" = host IP (DWORD, wire order), 16-byte join key (not copied)
// Server SimulationJoinMatch: agrees. The simultaneous-play (BRT) host is reached over the normal "START <ip>?seamless"
// route: ConnectToServer(MMO_STATE_BRT = 5, ip, key). The trailing HanRepot(5 = HANREPORT_BATTLESTART, 312) is the
// Korean publisher's usage report.
void OnP2PJoinSimul(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT   nHostIP;
	INT*  pKey16;
	HuxleyUnpack(byData, "dm", &nHostIP, &pKey16, (INT)16);

	FString strIP = HuxleyIpToString((DWORD)nHostIP, 0);
	GLog->Logf(TEXT("%s [P2P] Join Simul. (IP:%s)"), appTimestamp(), *strIP);

	((UHuxleyGameEngine*)GEngine)->ConnectToServer(MMO_STATE_BRT, (DWORD)nHostIP, pKey16);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:4199
	pSubsystem->HanRepot(HANREPORT_BATTLESTART, 312);
}

// 0x11121070 [server->client opcode 216]  "m" 5 bytes, "b" N, "m" 4*N bytes, then 7 BYTE counts and sum(counts) 32-byte items
// Server SelectStyle: agrees (skill permutation, license ids, per-inventory item counts, GenericItem records).
// Replaces the selected player's skill-slot list, license list and whole item store, then fires OnSelectStyle.
void OnSelectStyle(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE* pSkillSlots;
	BYTE  byLicenseCount;
	INT*  pLicenses;
	BYTE* pNext = HuxleyUnpack(byData, "m", &pSkillSlots, (INT)5);
	pNext = HuxleyUnpack(pNext, "b", &byLicenseCount);
	BYTE* pCounts = HuxleyUnpack(pNext, "m", &pLicenses, (INT)(4 * byLicenseCount));

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6292
	UHuxleyPlayerWrapper* pPlayer = pSubsystem->m_SelectPlayer;	// no null check in the exe

	pPlayer->m_stPlayer.nSkillSlot.Empty();
	for( INT i = 0; i < 5; i++ )
		pPlayer->m_stPlayer.nSkillSlot.AddItem((INT)pSkillSlots[i]);

	pPlayer->m_stPlayer.nLicenseList.Empty();
	for( INT i = 0; i < byLicenseCount; i++ )
		pPlayer->m_stPlayer.nLicenseList.AddItem(pLicenses[i]);

	FPlayerItem2* pStore = &pPlayer->m_Item->m_Data;
	INT nItemCount = pCounts[0] + pCounts[1] + pCounts[2] + pCounts[3] + pCounts[4] + pCounts[5] + pCounts[6];
	BYTE* pItem = pCounts + 7;
	ItemStore_ResetInventories(pStore, -1);
	for( ; nItemCount > 0; nItemCount-- )
	{
		ItemStore_Insert((const FGenericItem*)pItem, pStore);
		pItem += 32;
	}

	pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6317
	pSubsystem->eventOnSelectStyle();
}

// 0x11121300 [server->client opcode 219]  "ddbb" = ItemID, TuneUpOptions, Type, AfterSelectPlayer
// Server NotifyExpirationItem: agrees. Queues an FExpirationItem on the subsystem; AfterSelectPlayer != 0 also fires
// OnNotifyExpirationItem so the script drains the queue.
void OnNotifyExpirationItem(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FExpirationItem Item;
	appMemzero(&Item, sizeof(Item));	// the exe copies the struct with the three unread pad bytes uninitialised
	BYTE byAfterSelectPlayer;
	HuxleyUnpack(byData, "ddbb", &Item.nItemID, &Item.nTuneUpOptions, &Item.byType, &byAfterSelectPlayer);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6328
	// HEADER PROBLEM: the header puts m_arExpirationItem at +0x680, the exe uses +0x6C0 (lea ecx,[esi+6C0h]).
	TArray<FExpirationItem>* pQueue = (TArray<FExpirationItem>*)((BYTE*)pSubsystem + 0x6C0);
	pQueue->AddItem(Item);

	GLog->Logf(TEXT("ProcNotifyExpirationItem ItemID(%d) TuneUpOptions(%d) Type(%d) AfterSelectPlayer(%d)"),
		Item.nItemID, Item.nTuneUpOptions, (INT)Item.byType, (INT)byAfterSelectPlayer);

	if( byAfterSelectPlayer )
		pSubsystem->eventOnNotifyExpirationItem();
}

// 0x11121400 [server->client opcode 231]  "d" Count, then "m" Count * 20 bytes of FDurativeItem
// Server DurativeItemList: agrees (ItemID, OptionValue, ExpirationDate, AddInfo, CityItemGroup + 3 pad bytes).
// Replaces the selected player's m_DurativeItems. The client does not validate Count: a negative Count makes the
// unsigned loop compare below run past the packet.
void OnDurativeItemList(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nCount = 0;
	BYTE* pNext = HuxleyUnpack(byData, "d", &nCount);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6723
	pSubsystem->m_SelectPlayer->m_DurativeItems.Empty();

	if( nCount )
	{
		FDurativeItem* pItems;
		HuxleyUnpack(pNext, "m", &pItems, (INT)(20 * nCount));
		UINT nIndex = 0;
		do
		{
			const FDurativeItem& Src = pItems[nIndex];
			pSubsystem->m_SelectPlayer->m_DurativeItems.AddItem(Src);
			GLog->Logf(TEXT("%s ProcDurativeItemList::AddDurativeItem..ItemID( %d) CityItemGroup( %d) GeneralValue( %d) AddInfo( %d)"),
				appTimestamp(), Src.nItemID, (INT)Src.byCityItemGroup, Src.nOptionValue, Src.nAddInfo);
			nIndex++;
		}
		while( (UINT)nCount > nIndex );
	}
	else
	{
		GLog->Logf(TEXT("%s ProcDurativeItemList::DurativeItems is empty!!!"), appTimestamp());
	}
}

// 0x111215E0 [server->client opcode 233]  "b" Count, then "m" Count * 12 bytes of FPersonalBuff
// Server PersonalBuffs: agrees (ID, Group, ModifierType, CanBeCumulated, Level, ExpirationDate). Replaces the selected
// player's m_PersonalBuffs.
void OnPersonalBuffs(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byCount = 0;
	BYTE* pNext = HuxleyUnpack(byData, "b", &byCount);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6770
	pSubsystem->m_SelectPlayer->m_PersonalBuffs.Empty();

	if( byCount )
	{
		FPersonalBuff* pBuffs;
		HuxleyUnpack(pNext, "m", &pBuffs, (INT)(12 * byCount));
		for( INT i = 0; i < byCount; i++ )
		{
			const FPersonalBuff& Src = pBuffs[i];
			pSubsystem->m_SelectPlayer->m_PersonalBuffs.AddItem(Src);
			GLog->Logf(TEXT("%s ProcPersonalBuffs::AddPersonalBuff..ID( %d) byGroup( %d) ModifierType( %d) CanBeCumulated( %d) Level( %d) ExpirationDate( %d)"),
				appTimestamp(), Src.nID, (INT)Src.byGroup, (INT)Src.byModifierType, (INT)Src.byCanBeCumulated, (INT)Src.byLevel, Src.nExpirationDate);
		}
	}
	else
	{
		GLog->Logf(TEXT("%s ProcPersonalBuffs::PersonalBuffs is empty!!!"), appTimestamp());
	}
}

/*-----------------------------------------------------------------------------
	P2P shared state accessor
-----------------------------------------------------------------------------*/

// 0x11121C30  function-local static FHuxleyP2PStateHolder (global 0x123EEA58, init flag bit 0 of 0x123EEA78) built on
// first use: FCriticalSection vtable, InitializeCriticalSection, spin count 0xFA0, State = NULL, atexit(0x11C9D620).
// Returns the lazily created shared state (FHuxleyP2PStateHolder::GetOrCreateState, 0x11114180, in slice 04).
static BYTE  s_HolderStorage[sizeof(FHuxleyP2PStateHolder)];		// 0x123EEA58, zero-initialised
static DWORD s_dwInitFlags = 0;										// 0x123EEA78

// 0x11C9D620  atexit stub: runs ~FHuxleyP2PStateHolder (0x11114100) on the holder
static void HuxleyHolderAtExit()
{
	((FHuxleyP2PStateHolder*)s_HolderStorage)->~FHuxleyP2PStateHolder();
}

FHuxleyP2PSharedState* GetHuxleyP2PSharedState()
{
	FHuxleyP2PStateHolder* pHolder = (FHuxleyP2PStateHolder*)s_HolderStorage;

	if( (s_dwInitFlags & 1) == 0 )
	{
		s_dwInitFlags |= 1;
		pHolder->VTable = NULL;		// the exe stores FCriticalSection's vftable here; 64BIT
		InitializeCriticalSection(&pHolder->CriticalSection);
		SetCriticalSectionSpinCount(&pHolder->CriticalSection, 0xFA0);
		pHolder->State = NULL;
		atexit(HuxleyHolderAtExit);
	}
	return pHolder->GetOrCreateState();
}
