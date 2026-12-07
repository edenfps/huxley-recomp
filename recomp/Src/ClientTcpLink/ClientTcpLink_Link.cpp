// ClientTcpLink_Link.cpp - link wave 1 ("net"): what the ClientTcpLink slices reference but nobody had defined.
//   * the FHuxleyTcpLink base class (fhuxleytcplink.cpp, 0x1093E590-0x10940B00) and the two FArchive subclasses it creates in
//     "archive" mode (FHuxleyLinkWriter 0x1093ED60 family, FHuxleyLinkReader 0x10940A70 family), CClientTcpLink's dtor/ctor
//   * the globals of the account link (g_lpClientTcpLink, the force-connect / patch-version / compatibility values ...)
//   * small free helpers: HuxleyIpToString, HuxleyMakeIpAddr, HuxleyGetRegistryKeyPath, HuxleyHolderAtExit (now local to
//     ClientTcpLink_09), the item helpers (HuxleyItem_GetItemType ...) and FSocketSubsystemWindows_GetLocalHostAddr.
// All of it was reconstructed from the 2010-06-21 HuxleyMMOGame.exe (IDA addresses in the comments). 32-bit offsets;
// pointer-size dependent spots are marked 64BIT.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "ClientTcpLink_05.types.h"

/*=============================================================================
	Globals
=============================================================================*/

CClientTcpLink* g_lpClientTcpLink = NULL;			// 0x123EE670 the account TCP link (BSS)

FString GGameBuildType;								// 0x123EEA30 "Release" / "ReleaseRC" / "Service" ... (filled by the Launch command-line parser)
FString GGameNationType;							// 0x123EEA3C "USA" ...
FString g_strForceConnectIP;						// 0x123994E0 address of the force-connect switch
INT     g_nSimulJoinKey[4] = { 0, 0, 0, 0 };		// 0x123EEA48..54 16-byte join key stored by ConnectToServer
INT     g_bCheckPatchVersion = 0;					// 0x1239A7A8
INT     g_bForceConnect = 0;						// (exe tests == 1)
INT     g_bIsTrial = 0;								// 0x123991AC
INT     g_nForceConnectPort = 0;					// 0x123991A4
INT     g_nGameGuardState = 1;						// 0x12371EC8 (the file image holds 1)
INT     g_nNationCode = 0xF00;						// 0x1235CF18 (the file image holds 0xF00; startup code sets 256 / 512)
INT     g_nPatchVersion = 0;						// 0x1239A7A4
BYTE    g_byCompatibilityByte5 = 0;					// 0x12399D5C
// PORT3240: retail 0x12399D50 is one FCompatibilityLevelInfo (40 bytes, copied whole by FEngineLoop::PreInit 0x10910923 from
// appGetCompatibilityLevel); the recomp names are its fields: +0x00 CompositeLevel, +0x10 CPUSpeedLevel, +0x14 CPUMemoryLevel,
// +0x20 GPUDeviceLevel. They were separate zero globals here, so SetPreset(5)/AutoDetectSettings always chose preset 0.
#define g_CompatibilityLevelInfo ((DWORD)GCompatibilityLevelInfo.CompositeLevel)
#define g_dwCompatibilityLevel6 ((DWORD)GCompatibilityLevelInfo.CPUSpeedLevel)
#define g_dwCompatibilityLevel7 ((DWORD)GCompatibilityLevelInfo.CPUMemoryLevel)
#define g_dwCompatibilityLevelD70 ((DWORD)GCompatibilityLevelInfo.GPUDeviceLevel)

/*=============================================================================
	FSocketSubsystemWindows_GetLocalHostAddr  (0x10940000, __cdecl)
	The exe's FSocketSubsystemWindows::GetLocalHostAddr writes the host's first IPv4 address as ONE raw network-order dword
	(the engine's FInternetIpAddr is a 16-byte SOCKADDR_IN). It is a separate copy of the old WinSock code, NOT the engine
	subsystem's virtual (0x109445D0): it calls gethostname/gethostbyname itself (under the engine subsystem's HostByNameSynch,
	GSocketSubsystem+8), parses MULTIHOME= by hand, and has its OWN once-only "I am" log line (0x1239A7D8) whose address has
	no port - so retail logs "Init: WinSock: I am <host> (<ip>)" a second time on the first connect.
=============================================================================*/
FString HuxleyIpToString(DWORD nIP, INT nPort);
UBOOL FSocketSubsystemWindows_GetLocalHostAddr(FOutputDevice& Out, DWORD* pHostAddr)
{
	static UBOOL bLoggedHost = FALSE;	// 0x1239A7D8
	UBOOL bCanBindAll = FALSE;
	*pHostAddr = 0;
	TCHAR Home[256] = TEXT("");
	TCHAR HostName[256] = TEXT("");
	ANSICHAR AnsiHostName[256] = "";
	if ( gethostname(AnsiHostName, 256) )
	{
		Out.Logf(TEXT("%s: gethostname failed (%d)"), TEXT("WinSock"), WSAGetLastError());
	}
	appStrncpy(HostName, ANSI_TO_TCHAR(AnsiHostName), 256);
	if ( Parse(appCmdLine(), TEXT("MULTIHOME="), Home, 256) )
	{
		// a.b.c.d by hand: each '.' must be present, the four parts are _wtoi'd into the four address bytes
		TCHAR* Dot1 = appStrchr(Home, TEXT('.'));
		TCHAR* Dot2 = Dot1 ? appStrchr(Dot1 + 1, TEXT('.')) : NULL;
		TCHAR* Dot3 = Dot2 ? appStrchr(Dot2 + 1, TEXT('.')) : NULL;
		if ( Dot3 == NULL )
		{
			Out.Logf(TEXT("Invalid multihome IP address %s"), Home);
			return FALSE;
		}
		BYTE* Bytes = (BYTE*)pHostAddr;
		Bytes[0] = (BYTE)_wtoi(Home);
		Bytes[1] = (BYTE)_wtoi(Dot1 + 1);
		Bytes[2] = (BYTE)_wtoi(Dot2 + 1);
		Bytes[3] = (BYTE)_wtoi(Dot3 + 1);
		return bCanBindAll;
	}
	FCriticalSection* HostByNameSynch = *(FCriticalSection**)((BYTE*)GSocketSubsystem + 8);	// FSocketSubsystemWindows::HostByNameSynch
	HostByNameSynch->Lock();
	HOSTENT* HostEnt = gethostbyname(TCHAR_TO_ANSI(HostName));
	if ( HostEnt == NULL )
	{
		Out.Logf(TEXT("gethostbyname failed (%d)"), WSAGetLastError());
	}
	else if ( HostEnt->h_addrtype != PF_INET )
	{
		Out.Logf(TEXT("gethostbyname: non-Internet address (%d)"), WSAGetLastError());
	}
	else
	{
		*pHostAddr = *(DWORD*)HostEnt->h_addr_list[0];
		if ( !ParseParam(appCmdLine(), TEXT("PRIMARYNET")) )
		{
			bCanBindAll = TRUE;
		}
		if ( !bLoggedHost )
		{
			bLoggedHost = TRUE;
			debugf(NAME_Init, TEXT("%s: I am %s (%s)"), TEXT("WinSock"), HostName, *HuxleyIpToString(*pHostAddr, 0));
		}
	}
	HostByNameSynch->Unlock();
	return bCanBindAll;
}

/*=============================================================================
	Address helpers
=============================================================================*/

// 0x1093FF40  "%i.%i.%i.%i" built from nIP, optionally followed by ":port". The exe formats nIP, nIP>>8, nIP>>16 and nIP>>24 with
// %i WITHOUT masking to a byte (the asm pushes the raw shifted values), so the text is only meaningful in log lines; kept as is.
FString HuxleyIpToString(DWORD nIP, INT nPort)
{
// OBSERVED: the retail client logs "Connecting... (127.0.0.1:45406)" through this exact script path (OnSelectServer ->
// Connect(IpAddrToString(nIP))), so its output is a correct dotted address even though the asm shows unmasked shifts; we mask.
	FString strIP = FString::Printf(TEXT("%i.%i.%i.%i"), (INT)(nIP & 0xFF), (INT)((nIP >> 8) & 0xFF), (INT)((nIP >> 16) & 0xFF), (INT)((nIP >> 24) & 0xFF));
	if (nPort)
	{
		strIP += FString::Printf(TEXT(":%i"), nPort);
	}
	return strIP;
}

// 0x1093FAF0  FIpAddr ctor of the exe: dotted address through inet_addr, otherwise gethostbyname (blocking); stores the host-order
// address and nPort. The exe leaves the object untouched when the name cannot be resolved (its only caller, 0x1093FE00,
// tests Addr != -1 afterwards); here a failed lookup returns Addr = -1 so that test sees the failure.
FIpAddr HuxleyMakeIpAddr(const TCHAR* strIP, INT nPort)
{
	FIpAddr Result;
	Result.Addr = (DWORD)-1;
	Result.Port = 0;
	DWORD nAddr = inet_addr(TCHAR_TO_ANSI(strIP));
	if (nAddr == INADDR_NONE)
	{
		hostent* pHost = gethostbyname(TCHAR_TO_ANSI(strIP));
		if (!pHost)
		{
			GWarn->Logf(TEXT("[FIpAddr()] gethostbyname() error! (Error:%d, IP:%s, Port:%d)"), WSAGetLastError(), strIP, nPort);
			return Result;
		}
		appMemcpy(&nAddr, pHost->h_addr_list[0], pHost->h_length);
	}
	Result.Addr = ntohl(nAddr);
	Result.Port = nPort;
	return Result;
}

// 0x1111D920 (registry path by build type) is GetWebzenRegistryKey in ClientTcpLink_07.cpp (one function, as in the exe).

/*=============================================================================
	Item helpers (huxleyitemsystem code outside the slices, 0x111143D0 and 0x114254C0-0x11425B50)
=============================================================================*/

// 0x114254C0  item id range -> item type: 800000+ 5 (goods), 700000+ 7 (license), 600000+ 4 for the vehicle ids 608001..649... else 6,
// 500000+ 5, 400000+ 0, 300000+ 3 (skill), 200000+ 2 (armor), 100000+ 1 (weapon), else 0.
INT HuxleyItem_GetItemType(INT nItemID)
{
	if (nItemID >= 800000)
		return 5;
	if (nItemID >= 700000)
		return 7;
	if (nItemID >= 600000)
		return ((DWORD)(nItemID - 608001) > 0xA026) ? 6 : 4;
	if (nItemID >= 500000)
		return 5;
	if (nItemID >= 400000)
		return 0;
	if (nItemID >= 300000)
		return 3;
	if (nItemID < 200000)
		return nItemID >= 100000;
	return 2;
}

// 0x114256C0  inventory index < 7 and cell < the inventory's size (table behind g_pInvenSizes)
UBOOL HuxleyItem_IsValidCell(BYTE byInven, BYTE byCell)
{
	return byInven < 7 && byCell < g_pInvenSizes[byInven];
}

// 0x111143D0  FItemInventory::Update (struct member of the .uc's structcpptext, __userpurge in the exe)
void Huxley_InventoryUpdate(FItemInventory* pInventory, const FGenericItem* pItem, BYTE bCell)
{
	if (bCell >= pInventory->bSize)
		return;
	FGenericItem* pList = pInventory->List.GetTypedData();
	if (0 == pList[bCell].nItemID && 0 != pItem->nItemID)
		pInventory->bCount++;
	else if (0 != pList[bCell].nItemID && 0 == pItem->nItemID)
		pInventory->bCount--;
	appMemcpy(&pList[bCell], pItem, sizeof(FGenericItem));
	pList[bCell].bInventoryIndex = pInventory->bInventoryIndex;
	pList[bCell].bInventoryCell = bCell;
}

// 0x11425800  generic item -> 36-byte armor record. byState maps bit 0 -> 2 and bit 1 -> 1 (the target keeps its old value when
// neither bit is set); nGeneral3 carries the durability (low word) and the spray id (high word, biased by 664000).
void Huxley_ConvertGeneric2Armor(const FGenericItem* pGeneric, FItemArmor* pArmor)
{
	pArmor->Base.nItemID = pGeneric->nItemID;
	pArmor->Base.nCount = pGeneric->nCount;
	pArmor->Base.bInventoryIndex = pGeneric->bInventoryIndex;
	pArmor->Base.bInventoryCell = pGeneric->bInventoryCell;
	if (pGeneric->byState & 1)
		pArmor->Base.byState = 2;
	else if (pGeneric->byState & 2)
		pArmor->Base.byState = 1;
	pArmor->Base.nLimitTime = pGeneric->nLimitTime;
	pArmor->Skill[0] = pGeneric->nGeneral1;
	pArmor->Skill[1] = pGeneric->nGeneral2;
	pArmor->nDurability = (WORD)pGeneric->nGeneral3;
	if (pGeneric->nGeneral3 & 0xFFFF0000)
		pArmor->nSpray = (WORD)((DWORD)pGeneric->nGeneral3 >> 16) + 664000;
	else
		pArmor->nSpray = 0;
	pArmor->nTuneUpOptions = pGeneric->nTuneUpOptions;
}

// 0x11425880  armor record -> generic item (inverse of the above; the state bits are OR-ed into the target)
void Huxley_ConvertArmor2Generic(const FItemArmor* pArmor, FGenericItem* pGeneric)
{
	pGeneric->nItemID = pArmor->Base.nItemID;
	pGeneric->nCount = pArmor->Base.nCount;
	pGeneric->bInventoryIndex = pArmor->Base.bInventoryIndex;
	pGeneric->bInventoryCell = pArmor->Base.bInventoryCell;
	if (pArmor->Base.byState == 2)
		pGeneric->byState |= 1;
	else if (pArmor->Base.byState == 1)
		pGeneric->byState |= 2;
	pGeneric->nLimitTime = pArmor->Base.nLimitTime;
	pGeneric->nGeneral1 = pArmor->Skill[0];
	pGeneric->nGeneral2 = pArmor->Skill[1];
	if (pArmor->nSpray)
		pGeneric->nGeneral3 = ((pArmor->nSpray - 8640) << 16) + pArmor->nDurability;
	else
		pGeneric->nGeneral3 = pArmor->nDurability;
	pGeneric->nTuneUpOptions = pArmor->nTuneUpOptions;
}

// 0x11425740  generic item -> 24-byte weapon record (durability = nGeneral3, tune-up options)
static void HuxleyConvertGeneric2Weapon(const FGenericItem* pGeneric, FItemWeapon* pWeapon)
{
	pWeapon->Base.nItemID = pGeneric->nItemID;
	pWeapon->Base.nCount = pGeneric->nCount;
	pWeapon->Base.bInventoryIndex = pGeneric->bInventoryIndex;
	pWeapon->Base.bInventoryCell = pGeneric->bInventoryCell;
	if (pGeneric->byState & 1)
		pWeapon->Base.byState = 2;
	else if (pGeneric->byState & 2)
		pWeapon->Base.byState = 1;
	pWeapon->Base.nLimitTime = pGeneric->nLimitTime;
	pWeapon->nDurability = pGeneric->nGeneral3;
	pWeapon->nTuneUpOptions = pGeneric->nTuneUpOptions;
}

// 0x114257A0  weapon record -> generic item
static void HuxleyConvertWeapon2Generic(const FItemWeapon* pWeapon, FGenericItem* pGeneric)
{
	pGeneric->nItemID = pWeapon->Base.nItemID;
	pGeneric->nCount = pWeapon->Base.nCount;
	pGeneric->bInventoryIndex = pWeapon->Base.bInventoryIndex;
	pGeneric->bInventoryCell = pWeapon->Base.bInventoryCell;
	if (pWeapon->Base.byState == 2)
		pGeneric->byState |= 1;
	else if (pWeapon->Base.byState == 1)
		pGeneric->byState |= 2;
	pGeneric->nLimitTime = pWeapon->Base.nLimitTime;
	pGeneric->nGeneral3 = pWeapon->nDurability;
	pGeneric->nTuneUpOptions = pWeapon->nTuneUpOptions;
}

// 0x11425AE0  weapons and armor whose durability is not 100 and whose limit time is not -1
UBOOL Huxley_IsRepairable(const FGenericItem* pItem)
{
	INT nDurability;
	switch (HuxleyItem_GetItemType(pItem->nItemID))
	{
	case 1:
		{
			FItemWeapon Weapon;
			appMemzero(&Weapon, sizeof(Weapon));
			HuxleyConvertGeneric2Weapon(pItem, &Weapon);
			nDurability = Weapon.nDurability;
		}
		break;
	case 2:
		{
			FItemArmor Armor;
			appMemzero(&Armor, sizeof(Armor));
			Huxley_ConvertGeneric2Armor(pItem, &Armor);
			nDurability = Armor.nDurability;
		}
		break;
	default:
		return FALSE;
	}
	return nDurability != 100 && pItem->nLimitTime != -1;
}

// 0x11425B50  durability back to 100 (weapons: through the weapon record, armor: through the armor record)
void Huxley_RepairItem(FGenericItem* pItem)
{
	switch (HuxleyItem_GetItemType(pItem->nItemID))
	{
	case 1:
		{
			FItemWeapon Weapon;
			appMemzero(&Weapon, sizeof(Weapon));
			HuxleyConvertGeneric2Weapon(pItem, &Weapon);
			Weapon.nDurability = 100;
			HuxleyConvertWeapon2Generic(&Weapon, pItem);
		}
		break;
	case 2:
		{
			FItemArmor Armor;
			appMemzero(&Armor, sizeof(Armor));
			Huxley_ConvertGeneric2Armor(pItem, &Armor);
			Armor.nDurability = 100;
			Huxley_ConvertArmor2Generic(&Armor, pItem);
		}
		break;
	}
}

// Other modules (HuxleyGap_10) call these under the names of the stand-ins; the exe functions are ItemStore_Insert (0x11116470) and
// ItemStore_Replace (0x11116400) of ClientTcpLink_05.
UBOOL Huxley_AddItem(const FGenericItem* pItem, FPlayerItem2* pData)
{
	return ItemStore_Insert(pItem, pData);
}

UBOOL Huxley_UpdateItem(const FGenericItem* pItem, FPlayerItem2* pData)
{
	return ItemStore_Replace(pItem, pData);
}

/*=============================================================================
	FHuxleyLinkWriter / FHuxleyLinkReader: the FArchive subclasses of "mode 1" (FHuxleyTcpLink::Slot09)
=============================================================================*/

// Writer (132 bytes in the exe, vtable 0x11CD4860, ctor 0x1093ED60): collects what is serialised behind a 4-byte length
// placeholder; Flush stores the length and hands the whole block to the link's Send2.
class FHuxleyLinkWriter : public FArchive
{
public:
	FHuxleyTcpLink* Link;				// +0x74  64BIT: offsets follow the exe's FArchive size
	TArray<BYTE>    Buffer;				// +0x78

	FHuxleyLinkWriter(FHuxleyTcpLink* InLink) : Link(InLink)
	{
		ArIsSaving = TRUE;
		Buffer.Add(4);
	}
	virtual void Serialize(void* V, INT Length)							// 0x1093EE00
	{
		INT nIndex = Buffer.Add(Length);
		appMemcpy(&Buffer(nIndex), V, Length);
	}
	virtual void Flush()												// 0x1093EE30
	{
		if (Buffer.Num() > 4)
		{
			*(INT*)Buffer.GetData() = Buffer.Num() - 4;
			Link->Send2(Buffer.GetTypedData(), Buffer.Num());
			Buffer.Empty();
			Buffer.Add(4);
		}
	}
};

// One received frame of the reader: the size announced by the 4-byte header and the bytes that arrived so far.
struct FHuxleyLinkFrame
{
	INT          nSize;
	TArray<BYTE> Data;
};

// Reader (136 bytes in the exe, vtable 0x11CD4B28, ctor 0x10940A70): cuts the link's receive buffer into length-prefixed frames;
// Serialize hands out bytes of the oldest complete frame.
class FHuxleyLinkReader : public FArchive
{
public:
	FHuxleyTcpLink*            Link;				// +0x74  64BIT
	TArray<FHuxleyLinkFrame>   Frames;				// +0x78
	INT                        bAtEnd;				// +0x84

	FHuxleyLinkReader(FHuxleyTcpLink* InLink) : Link(InLink), bAtEnd(0)
	{
		ArIsLoading = TRUE;
	}
	virtual void Serialize(void* V, INT Length)							// 0x10940950
	{
		if (Frames.Num() && Frames(0).nSize == Frames(0).Data.Num() && Frames(0).nSize >= Length)
		{
			appMemcpy(V, Frames(0).Data.GetData(), Length);
			Frames(0).Data.Remove(0, Length);
			Frames(0).nSize -= Length;
			if (Frames(0).nSize)
			{
				bAtEnd = 0;
			}
			else
			{
				Frames.Remove(0);
				bAtEnd = 1;
			}
		}
		else
		{
			ArIsError = TRUE;
		}
	}
	virtual UBOOL AtEnd()												// 0x1093E580
	{
		return bAtEnd;
	}
	// slot 26 (0x1093FC90): move everything the link received into frames. Returns the bytes still pending in the link.
	virtual INT Poll()
	{
		INT nAvailable;
		while ((nAvailable = Link->GetRecvBufferSize()) > 0)
		{
			if (Frames.Num() && Frames.Last().Data.Num() < Frames.Last().nSize)
			{
				FHuxleyLinkFrame& Frame = Frames.Last();
				INT nTake = Min(nAvailable, Frame.nSize - Frame.Data.Num());
				INT nIndex = Frame.Data.Add(nTake);
				Link->Slot06(&Frame.Data(nIndex), nTake);
			}
			else
			{
				if ((DWORD)nAvailable < 4)
				{
					return nAvailable;
				}
				INT nIndex = Frames.AddZeroed(1);
				Link->Slot06(&Frames(nIndex), 4);
			}
		}
		return nAvailable;
	}
	// slot 27 (0x1093EAA0): number of complete frames
	virtual INT CountCompleteFrames()
	{
		INT nCount = 0;
		for (INT i = 0; i < Frames.Num(); i++)
		{
			if (Frames(i).nSize == Frames(i).Data.Num())
			{
				nCount++;
			}
		}
		return nCount;
	}
};

/*=============================================================================
	FHuxleyTcpLink  (fhuxleytcplink.cpp)
=============================================================================*/

// 0x1093EEA0
FHuxleyTcpLink::FHuxleyTcpLink()
{
	m_dLastRecvSendTimestamp = 0.0;
	m_pResolveInfo = NULL;
	m_nSendTotal = 0;
	m_nRecvTotal = 0;
	m_nState = 0;
	m_nMode = 0;
	m_pWriter = NULL;
	m_pReader = NULL;
	m_Socket = INVALID_SOCKET;
	m_dLastRecvSendTimestamp = appSeconds();
}

// 0x1093F160 (body shared by every destructor of the chain)
FHuxleyTcpLink::~FHuxleyTcpLink()
{
	if (m_nState)
	{
		closesocket(m_Socket);
		m_Socket = INVALID_SOCKET;
	}
	delete m_pWriter;
	delete m_pReader;
}

// slot 1  0x1093EF30
INT FHuxleyTcpLink::GetRecvBufferSize()
{
	return m_RecvBuffer.Num();
}

// slot 2  0x1093EF40  something to send: a live state, queued data and (when throttled) send budget left
UBOOL FHuxleyTcpLink::Slot02()
{
	return m_nState && m_SendBuffer.Num() && (!ThrottleSend || BandwidthSendBudget > 0);
}

// slot 5  0x1093F980  sends right away when nothing is queued (and the budget allows it), queues the rest. Returns nSize.
INT FHuxleyTcpLink::Send2(BYTE* byData, INT nSize)
{
	if (m_nState != 3)
	{
		return 0;
	}
	INT nSent = 0;
	if (!m_SendBuffer.Num())
	{
		INT nToSend = nSize;
		UBOOL bSend = TRUE;
		if (ThrottleSend)
		{
			nToSend = BandwidthSendBudget;
			if (BandwidthSendBudget > 0)
			{
				if (nSize <= BandwidthSendBudget)
					nToSend = nSize;
			}
			else
			{
				bSend = FALSE;
			}
		}
		if (bSend)
		{
			nSent = send(m_Socket, (const char*)byData, nToSend, 0);
			if (nSent < 0)
			{
				if (WSAGetLastError() != WSAEWOULDBLOCK)
				{
					Slot25(WSAGetLastError());
					GWarn->Logf(TEXT("!!Send() got SOCKET_ERROR %d"), WSAGetLastError());
				}
				nSent = 0;
			}
		}
	}
	if (nSent != nSize)
	{
		INT nRest = nSize - nSent;
		INT nIndex = m_SendBuffer.Add(nRest);
		appMemcpy(&m_SendBuffer(nIndex), byData + nSent, nRest);
	}
	m_nSendTotal += nSent;
	m_dLastRecvSendTimestamp = appSeconds();
	if (ThrottleSend)
	{
		BandwidthSendBudget -= nSent;
	}
	return nSize;
}

// slot 6  0x1093EAD0  pops up to nSize bytes off the receive buffer
INT FHuxleyTcpLink::Slot06(void* pDest, INT nSize)
{
	INT nCount = Min(m_RecvBuffer.Num(), nSize);
	if (nCount < 0)
	{
		m_RecvBuffer.Remove(0, 0);
		return 0;
	}
	if (nCount)
	{
		appMemcpy(pDest, m_RecvBuffer.GetData(), nCount);
	}
	m_RecvBuffer.Remove(0, nCount);
	return nCount;
}

// slot 7  0x1093EB30
void FHuxleyTcpLink::Slot07(BYTE** ppData, INT* pnSize)
{
	*pnSize = m_RecvBuffer.Num();
	*ppData = m_RecvBuffer.GetTypedData();
}

// slot 8  0x1093EF70
INT FHuxleyTcpLink::Slot08()
{
	if (m_nMode == 1)
	{
		return m_pReader->CountCompleteFrames();
	}
	return m_RecvBuffer.Num();
}

// slot 9  0x10940B00  mode 1 creates the writer and the reader archive, any other mode deletes them
void FHuxleyTcpLink::Slot09(INT nMode)
{
	m_nMode = nMode;
	if (nMode == 1)
	{
		if (!m_pWriter)
		{
			m_pWriter = new FHuxleyLinkWriter(this);
		}
		if (!m_pReader)
		{
			m_pReader = new FHuxleyLinkReader(this);
		}
	}
	else
	{
		if (m_pWriter)
		{
			delete m_pWriter;
			m_pWriter = NULL;
		}
		if (m_pReader)
		{
			delete m_pReader;
			m_pReader = NULL;
		}
	}
}

// slot 12  0x1093F320  one pump of the link. 1 = fine, 0 = select() error or a state that cannot be pumped.
INT FHuxleyTcpLink::Tick(INT nWaitTime)
{
	// a finished asynchronous host-name lookup (Slot17)
	FResolveInfo* pResolve = m_pResolveInfo;
	if (pResolve && pResolve->bWasResolved)
	{
		if (pResolve->Error)
		{
			delete pResolve;
			m_pResolveInfo = NULL;
			Slot19();
		}
		else
		{
			// the exe byte-swaps the resolved address once more before FIpAddr's own ntohl, i.e. the connect address is the
			// network-order dword read as a host-order number, and the port is 0 (kept as is; the callers connect by dotted IP)
			DWORD nResolved = ntohl(((const sockaddr_in*)(const SOCKADDR*)pResolve->Addr)->sin_addr.s_addr);
			delete pResolve;
			m_pResolveInfo = NULL;
			Slot18(ntohl(nResolved), 0);
		}
	}

	timeval Timeout;
	Timeout.tv_sec = nWaitTime;
	Timeout.tv_usec = 0;

	if (m_nState == 2)
	{
		// connecting: wait for the socket to become writable (connected) or to report an exception (failed)
		fd_set WriteSet, ExceptSet;
		WriteSet.fd_count = 1;
		WriteSet.fd_array[0] = m_Socket;
		ExceptSet.fd_count = 1;
		ExceptSet.fd_array[0] = m_Socket;
		INT nResult = select((INT)m_Socket + 1, NULL, &WriteSet, &ExceptSet, &Timeout);
		if (nResult < 0)
		{
			GWarn->Logf(TEXT("!! Error checking socket status: %i"), WSAGetLastError());
			return 0;
		}
		if (nResult)
		{
			if (__WSAFDIsSet(m_Socket, &WriteSet))
			{
				m_nState = 3;
				OnConnectionSuccess();
			}
			else if (__WSAFDIsSet(m_Socket, &ExceptSet))
			{
				m_nState = 0;
				OnConnectionFail();
			}
		}
		return 1;
	}
	if (m_nState != 3)
	{
		return 0;
	}

	// connected: poll for readability (when the receive budget allows) and writability (when there is something to send)
	fd_set ReadSet, WriteSet;
	ReadSet.fd_count = 0;
	WriteSet.fd_count = 0;
	UBOOL bRead = HasBudgetToRecv();
	UBOOL bWrite = Slot02();
	if (bRead && ReadSet.fd_count < FD_SETSIZE)
	{
		ReadSet.fd_array[ReadSet.fd_count++] = m_Socket;
	}
	if (bWrite && WriteSet.fd_count < FD_SETSIZE)
	{
		WriteSet.fd_array[WriteSet.fd_count++] = m_Socket;
	}
	if (!bRead && !bWrite)
	{
		if (nWaitTime)
		{
			appSleep((FLOAT)nWaitTime);
		}
		return 1;
	}
	INT nResult = select((INT)m_Socket + 1, bRead ? &ReadSet : NULL, bWrite ? &WriteSet : NULL, NULL, &Timeout);
	if (nResult < 0)
	{
		GWarn->Logf(TEXT("!! Error checking socket status: %i"), WSAGetLastError());
		return 0;
	}
	if (!nResult)
	{
		return 1;
	}
	if (bRead)
	{
		if (bWrite)
		{
			if (__WSAFDIsSet(m_Socket, &WriteSet))
			{
				SendPendingData();
			}
			if (!__WSAFDIsSet(m_Socket, &ReadSet))
			{
				return 1;
			}
		}
		Slot14();
		return 1;
	}
	SendPendingData();
	return 1;
}

// slot 13  0x1093F200  server side: accept one queued connection on the listen socket
void FHuxleyTcpLink::Slot13(INT nWaitTime)
{
	fd_set ReadSet;
	timeval Timeout;
	Timeout.tv_sec = nWaitTime;
	Timeout.tv_usec = 0;
	ReadSet.fd_count = 1;
	ReadSet.fd_array[0] = m_Socket;
	INT nResult = select((INT)m_Socket + 1, &ReadSet, NULL, NULL, &Timeout);
	if (nResult < 0)
	{
		GWarn->Logf(TEXT("!! Error checking socket status: %i"), WSAGetLastError());
	}
	else if (nResult)
	{
		sockaddr Addr;
		INT nAddrLen = sizeof(sockaddr_in);
		SOCKET Accepted = accept(m_Socket, &Addr, &nAddrLen);
		if (Accepted == INVALID_SOCKET)
		{
			GWarn->Logf(TEXT("!! Failed to accept queued connection: %i"), WSAGetLastError());
		}
		else
		{
			// the exe passes the 16-byte address, one more dword (stack leftover: the FSocketData port, never initialised) and the socket
			const DWORD* pAddr = (const DWORD*)&Addr;
			Slot20(pAddr[0], pAddr[1], pAddr[2], pAddr[3], 0, Accepted);
		}
	}
}

// slot 14  0x1093F610  recv into the receive buffer (1 KB per read), then OnDataReceived
void FHuxleyTcpLink::Slot14()
{
	if (ThrottleReceive && BandwidthReceiveBudget <= 0)
	{
		return;
	}
	BYTE Buf[1024];
	INT nRecv = recv(m_Socket, (char*)Buf, sizeof(Buf), 0);
	if (nRecv > 0)
	{
		m_nRecvTotal += nRecv;
		m_dLastRecvSendTimestamp = appSeconds();
		if (ThrottleReceive)
		{
			BandwidthReceiveBudget -= nRecv;
		}
		for (;;)
		{
			INT nIndex = m_RecvBuffer.Add(nRecv);
			appMemcpy(&m_RecvBuffer(nIndex), Buf, nRecv);
			nRecv = recv(m_Socket, (char*)Buf, sizeof(Buf), 0);
			if (nRecv <= 0)
			{
				break;
			}
			m_nRecvTotal += nRecv;
			if (ThrottleReceive)
			{
				BandwidthReceiveBudget -= nRecv;
				if (BandwidthReceiveBudget <= 0)
				{
					break;
				}
			}
		}
		if (m_nMode != 1)
		{
			OnDataReceived();
		}
		else
		{
			m_pReader->Poll();
			if (m_pReader->CountCompleteFrames())
			{
				OnDataReceived();
			}
		}
	}
	else
	{
		closesocket(m_Socket);
		m_Socket = INVALID_SOCKET;
		m_nState = 0;
		OnClose();
	}
}

// slot 15  0x1093F770  push queued data out; state 5 (closing) shuts the socket down once the queue is empty, state 4 waits for the
// peer's FIN
void FHuxleyTcpLink::SendPendingData()
{
	if (m_nState == 3 || m_nState == 5 || m_nState == 4)
	{
		while (m_SendBuffer.Num())
		{
			if (ThrottleSend && BandwidthSendBudget <= 0)
			{
				break;
			}
			INT nCount = Min(m_SendBuffer.Num(), 4096);
			if (ThrottleSend && nCount > BandwidthSendBudget)
			{
				nCount = BandwidthSendBudget;
			}
			INT nSent = send(m_Socket, (const char*)m_SendBuffer.GetData(), nCount, 0);
			if (nSent == m_SendBuffer.Num())
			{
				m_nSendTotal += nSent;
				m_dLastRecvSendTimestamp = appSeconds();
				if (ThrottleSend)
				{
					BandwidthSendBudget -= nSent;
				}
				m_SendBuffer.Empty();
			}
			else if (nSent >= 0)
			{
				m_SendBuffer.Remove(0, nSent);
				m_nSendTotal += nSent;
				m_dLastRecvSendTimestamp = appSeconds();
				if (ThrottleSend)
				{
					BandwidthSendBudget -= nSent;
				}
			}
			else
			{
				if (WSAGetLastError() == WSAEWOULDBLOCK)
				{
					break;
				}
				Slot25(WSAGetLastError());
				GWarn->Logf(TEXT("!!SendPendingData() got SOCKET_ERROR: %d"), WSAGetLastError());
				m_nState = 5;
				m_SendBuffer.Empty();
			}
		}
		if (m_nState == 5 && !m_SendBuffer.Num())
		{
			shutdown(m_Socket, 2);
			m_nState = 4;
		}
		if (m_nState == 4)
		{
			BYTE Buf[1024];
			if (recv(m_Socket, (char*)Buf, sizeof(Buf), 0) <= 0)
			{
				closesocket(m_Socket);
				m_nState = 0;
				m_Socket = INVALID_SOCKET;
			}
		}
	}
}

// slot 16  0x1093E590  nReason != 0: close right away; 0: let the queue drain (state 5)
void FHuxleyTcpLink::Close(INT nReason)
{
	if (nReason)
	{
		closesocket(m_Socket);
		m_Socket = INVALID_SOCKET;
		m_nState = 0;
	}
	else
	{
		m_nState = 5;
	}
}

// slot 17  0x1093FE00  connect by name: an address that parses (or resolves at once) goes to Slot18, otherwise an asynchronous
// FResolveInfo is queued and Tick delivers the result
void FHuxleyTcpLink::Slot17(const TCHAR* szHost)
{
	FIpAddr Addr = HuxleyMakeIpAddr(szHost, 0);
	if (Addr.Addr != (DWORD)-1)
	{
		Slot18(Addr.Addr, Addr.Port);
		return;
	}
	m_pResolveInfo = new FResolveInfo(szHost);
}

// slots 18-20, 25, 27, 29  empty in the base class (retn 8 / ret / retn 0x18 / retn 4 / ret / retn 4)
void FHuxleyTcpLink::Slot18(DWORD nAddr, INT nPort)
{
}

void FHuxleyTcpLink::Slot19()
{
}

void FHuxleyTcpLink::Slot20(DWORD nAddr0, DWORD nAddr1, DWORD nAddr2, DWORD nAddr3, INT nPort, SOCKET Socket)
{
}

void FHuxleyTcpLink::Slot25(INT nError)
{
}

void FHuxleyTcpLink::Slot27()
{
}

void FHuxleyTcpLink::Slot29(INT nArg)
{
}

// slots 21-24, 28, 30  empty (retn / ret / ret / ret / retn 4 / retn 4)
void FHuxleyTcpLink::OnConnectionSuccess()
{
}

void FHuxleyTcpLink::OnConnectionFail()
{
}

void FHuxleyTcpLink::OnClose()
{
}

void FHuxleyTcpLink::OnDataReceived()
{
}

void FHuxleyTcpLink::SendJoinedPlayerState(INT nPID)
{
}

void FHuxleyTcpLink::SendQuestRoomNotice(INT nRoomPID)
{
}

// slot 26  0x1093FC20  empty string
FString FHuxleyTcpLink::BuildHello()
{
	return FString();
}

// slot 31  0x1093F050
UBOOL FHuxleyTcpLink::IsConnected()
{
	return m_nState == 3;
}

/*=============================================================================
	CClientTcpLink: constructor / destructor
=============================================================================*/

// 0x11124F10
CClientTcpLink::CClientTcpLink()
{
	m_IpAddr.Addr = 0;
	m_IpAddr.Port = 0;
	SetServerAddress(TEXT("0.0.0.0"), 0);
}

// 0x1110E570 (scalar deleting destructor; the body is the base chain 0x111C05E0 -> 0x1093F160)
CClientTcpLink::~CClientTcpLink()
{
}

// Engine hook (UNetPendingLevel ctor, retail 0x10F047A0): when the account link is connected the pending level sends its HELLO
// (vtable slot 31 IsConnected, then slot 26 BuildHello) instead of the stock engine HELLO.
UBOOL Port3240_GetClientHello( FString& OutHello )
{
	if( g_lpClientTcpLink && g_lpClientTcpLink->IsConnected() )
	{
		OutHello = g_lpClientTcpLink->BuildHello();
		return TRUE;
	}
	return FALSE;
}


// ---- Engine hooks for UWorld::NotifyReceivedText (retail 0x10ADCA80, PORT3240) ----------------------------------------------------
extern FHuxleyTcpLink* g_lpActiveTcpLink;		// 0x1239A7A0 (HuxleyEngine_Link.cpp)
extern UBOOL MMOPermission_Verify( INT PID, const FGuid* Key, UNetConnection* Connection );	// 0x11197060 (MMOPermission_01.cpp)
extern void  MMOPermission_ApplyToURL( UNetConnection* Connection, FURL* pURL );				// 0x111966C0 (MMOPermission_01.cpp)

// g_lpActiveTcpLink && g_lpActiveTcpLink->IsConnected()  (vtable +124, slot 31)
UBOOL Port3240_ActiveLinkConnected()
{
	return g_lpActiveTcpLink && g_lpActiveTcpLink->IsConnected();
}

// g_lpActiveTcpLink != NULL
UBOOL Port3240_ActiveLinkPresent()
{
	return g_lpActiveTcpLink != NULL;
}

// retail sub_11197060
UBOOL Port3240_VerifyPermission( INT PID, const FGuid& Key, UNetConnection* Conn )
{
	return MMOPermission_Verify( PID, &Key, Conn );
}

// retail sub_111966C0
void Port3240_ApplyPermissionToURL( UNetConnection* Conn, FURL* URL )
{
	MMOPermission_ApplyToURL( Conn, URL );
}

// g_lpActiveTcpLink vtable +112 (slot 28, SendJoinedPlayerState)
void Port3240_ActiveLinkPlayerJoined( INT PID )
{
	if( g_lpActiveTcpLink )
	{
		g_lpActiveTcpLink->SendJoinedPlayerState( PID );
	}
}

extern void MMOPermission_RemoveConnection( UNetConnection* Connection );						// 0x11196750 (MMOPermission_01.cpp)

// retail UNetConnection::CleanUp 0x10B45EF4..0x10B45F18 (server side, after the connection left ClientConnections): drop an
// unconsumed permission, then report the player as gone through the active link (vtable +116, slot 29 = SendLeftPlayerState)
// and clear the connection's player id.
void Port3240_ServerConnectionCleanUp( UNetConnection* Conn )
{
	MMOPermission_RemoveConnection( Conn );
	if( g_lpActiveTcpLink && Conn->HuxleyPlayerId )
	{
		g_lpActiveTcpLink->Slot29( Conn->HuxleyPlayerId );
		Conn->HuxleyPlayerId = 0;
	}
}

// Layout checks against the retail exe (IDA HuxleyMMOGame_2010-06-21): sizes from the allocation / constructor, offsets from the members' users.
template<int Ours, int Exe> struct HxLinkLayoutIs { static_assert(Ours == Exe, "layout differs from the exe"); };
template struct HxLinkLayoutIs<sizeof(FHuxleyLinkWriter), 132>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyLinkWriter, Link), 0x74>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyLinkWriter, Buffer), 0x78>;
template struct HxLinkLayoutIs<sizeof(FHuxleyLinkFrame), 16>;
template struct HxLinkLayoutIs<sizeof(FHuxleyLinkReader), 136>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyLinkReader, Link), 0x74>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyLinkReader, Frames), 0x78>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyLinkReader, bAtEnd), 0x84>;
template struct HxLinkLayoutIs<sizeof(FHuxleyTcpLink), 112>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyTcpLink, m_pResolveInfo), 0x1C>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyTcpLink, m_SockAddr), 0x20>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyTcpLink, m_nPort), 0x30>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyTcpLink, m_Socket), 0x34>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyTcpLink, m_dLastRecvSendTimestamp), 0x40>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyTcpLink, m_RecvBuffer), 0x48>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyTcpLink, m_SendBuffer), 0x54>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyTcpLink, m_nState), 0x60>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyTcpLink, m_nMode), 0x64>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyTcpLink, m_pWriter), 0x68>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(FHuxleyTcpLink, m_pReader), 0x6C>;
template struct HxLinkLayoutIs<sizeof(CHuxleyGameTcpLink), 112>;
template struct HxLinkLayoutIs<sizeof(CClientTcpLink), 132>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(CClientTcpLink, m_nSendCodeNum), 0x70>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(CClientTcpLink, m_nRecvCodeNum), 0x74>;
template struct HxLinkLayoutIs<STRUCT_OFFSET(CClientTcpLink, m_IpAddr), 0x7C>;
