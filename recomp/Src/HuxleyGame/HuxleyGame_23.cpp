// HuxleyGame_23.cpp - huxleygame.cpp reconstruction, slice 23 (functions idx 1511-1655 of huxleygame.tags.tsv,
// 0x111808D0 - 0x111867D0ish; decomp/huxleygame.c lines 46310-50433). See HuxleyGame_23.NOTES.md.
//
// 142 of the 145 functions are generated code (InternalConstructors of every class in HuxleyGame.cpp, IMPLEMENT_CLASS
// UClass-constructor pieces, deleting/inline destructors, TArray::Remove/~TArray instances, struct copies, GetPrivateStaticClass
// wrappers) and are only listed in the NOTES. What is written here is the real source of the slice:
//   * UHuxleyP2PNetDriver::InitConnect (a UTcpNetDriver::InitConnect/InitBase that adopts an already-bound P2P socket)
//   * UHuxleySubsystem::execLoadShopScript
//   * UHuxleyPlayerMeshDepot::execSetPlayerMesh
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyGame_23.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	UHuxleyP2PNetDriver
-----------------------------------------------------------------------------*/

// Not part of huxleygame.cpp. The "client TCP link" global (the account connection to the DevServer).
// g_lpClientTcpLink (CClientTcpLink*, exe global 0x123EE670) is declared in HuxleyNativeOnly.h
// 0x11121C30: lazily constructs a function-local FCriticalSection and returns the P2P manager singleton (sub_11114180 takes
// the lock). Only its dword at +92 (the pre-bound P2P FSocket) is used here. Name and class are guesses.
struct FHuxleyP2PManager;
// 0x11121C30 is GetHuxleyP2PSharedState() (ClientTcpLink_09.cpp / HuxleyNativeOnly.h): the same locked lazy singleton, ReservedSocket
// at +0x5C (= the +92 below). Link wave 1: was the stand-in HxGetP2PManager().
#define HxGetP2PManager() ((FHuxleyP2PManager*)GetHuxleyP2PSharedState())
// 0x1093FF40 "%i.%i.%i.%i" (+ ":%i" when Port != 0), bytes taken low byte first from a host-order DWORD
// 0x1093FF40 is HuxleyIpToString (ClientTcpLink_Link.cpp): "%i.%i.%i.%i" + optional ":port". Link wave 1: was HxFormatIpPort(Out, ...).
extern FString HuxleyIpToString(DWORD nIP, INT nPort);

// The P2P manager's FSocket (+92). It is an FSocket subclass with extra P2P fields, all raw offsets (names are guesses):
//   +176 FURL   URL of the host being connected to
//   +256 DWORD  remote IP (host order)     +260 INT remote port
//   +264 INT    connect request state (1 = a P2P connect is pending; InitConnect resets it to 0)
//   +272 INT    bUseRelay                  +294 WORD relay port       +296 DWORD relay IP
// 64BIT: all raw offsets below.
static inline BYTE* HxP2PSocketRaw(FHuxleyP2PManager* Mgr)
{
	return *(BYTE**)((BYTE*)Mgr + 92);
}
template<class T> static inline T& HxP2PField(BYTE* P2PSocket, INT Offset)
{
	return *(T*)(P2PSocket + Offset);
}

// 0x11184C50  [UHuxleyP2PNetDriver vtable +296, slot 74 = UNetDriver::InitConnect]  retn 0xC
// Behaves like UTcpNetDriver::InitConnect(+InitBase) except that the UDP socket is the one the P2P layer already bound; when
// no P2P connect is pending it falls straight through to UTcpNetDriver::InitConnect (0x109510B0).
UBOOL UHuxleyP2PNetDriver::InitConnect(FNetworkNotify* InNotify, const FURL& ConnectURL, FString& Error)
{
	if (!g_lpClientTcpLink
		|| !HxP2PSocketRaw(HxGetP2PManager())
		|| HxP2PField<INT>(HxP2PSocketRaw(HxGetP2PManager()), 264) != 1)
	{
		return UTcpNetDriver::InitConnect(InNotify, ConnectURL, Error);	// 0x109510B0
	}
	HxP2PField<INT>(HxP2PSocketRaw(HxGetP2PManager()), 264) = 0;

	// 0x111823F0: copy-construct the URL stored on the P2P socket (+176); ConnectURL itself is not used below
	FURL P2PURL(*(const FURL*)(HxP2PSocketRaw(HxGetP2PManager()) + 176));

	InitConnectionClass();			// vtable +280 (slot 70)
	Notify = InNotify;				// +0x5C
	Socket = (FSocket*)HxP2PSocketRaw(HxGetP2PManager());	// +0x158
	GLog->Logf(TEXT("%s [P2P] Bind FSocket in InitConnect.."), appTimestamp());	// 0x1097F210
	if (!Socket)
	{
		Socket = NULL;
		Error = FString::Printf(TEXT("WinSock: socket failed (%i)"), GSocketSubsystem->GetLastErrorCode());
		return 0;
	}

	BYTE* P2PSocket = HxP2PSocketRaw(HxGetP2PManager());
	if (HxP2PField<INT>(P2PSocket, 272))
	{
		// Relayed: log the relay address
		FString RelayAddr = HuxleyIpToString(HxP2PField<DWORD>(HxP2PSocketRaw(HxGetP2PManager()), 296), HxP2PField<WORD>(P2PSocket, 294));
		GLog->Logf(TEXT("%s [P2P] Connect Relay Address = %s"), appTimestamp(), *RelayAddr);
	}
	else
	{
		FInternetIpAddr RemoteAddr;
		RemoteAddr.SetIp(HxP2PField<DWORD>(HxP2PSocketRaw(HxGetP2PManager()), 256));
		RemoteAddr.SetPort(HxP2PField<INT>(HxP2PSocketRaw(HxGetP2PManager()), 260));
		GLog->Logf(TEXT("%s [P2P] Connect Address = %s"), appTimestamp(), *RemoteAddr.ToString(TRUE));
	}

	// ---- UTcpNetDriver::InitBase, minus socket creation and the bind ----
	if (GSocketSubsystem->RequiresChatDataBeSeparate() == FALSE && Socket->SetBroadcast() == FALSE)
	{
		Error = FString::Printf(TEXT("%s: setsockopt SO_BROADCAST failed (%i)"), TEXT("WinSock"), GSocketSubsystem->GetLastErrorCode());
		return 0;
	}
	if (Socket->SetReuseAddr() == FALSE)
	{
		GLog->Logf(TEXT("setsockopt with SO_REUSEADDR failed"));
	}
	if (Socket->SetRecvErr() == FALSE)
	{
		GLog->Logf(TEXT("setsockopt with IP_RECVERR failed"));
	}
	INT RecvSize = 0x8000;
	INT SendSize = 0x8000;
	Socket->SetReceiveBufferSize(0x8000, RecvSize);		// vtable +80
	Socket->SetSendBufferSize(0x8000, SendSize);		// vtable +76
	debugf((EName)762, TEXT("%s: Socket queue %i / %i"), TEXT("WinSock"), RecvSize, SendSize);

	// The socket is already bound, so only LocalAddr is filled in (UTcpNetDriver::InitBase would call bindnextport here)
	LocalAddr.SetIp(getlocalbindaddr(*GLog));		// 0x10944B90 + 0x1094B060
	LocalAddr.SetPort(0);
	if (Socket->SetNonBlocking() == FALSE)
	{
		Error = FString::Printf(TEXT("%s: SetNonBlocking failed (%i)"), TEXT("WinSock"), GSocketSubsystem->GetLastErrorCode());
		return 0;
	}

	// ---- rest of UTcpNetDriver::InitConnect ----
	FInternetIpAddr TempAddr;
	TempAddr.SetPort(P2PURL.Port);
	TempAddr.SetIp(0, 0, 0, 0);
	ServerConnection = ConstructObject<UNetConnection>(NetConnectionClass);
	ServerConnection->InitConnection(this, Socket, TempAddr, USOCK_Pending, TRUE, P2PURL);	// vtable +336 (+ two zero args in 3240)
	debugf((EName)772, TEXT("Game client on port %i, rate %i"), LocalAddr.GetPort(), ServerConnection->CurrentNetSpeed);
	GetServerConnection()->CreateChannel(CHTYPE_Control, 1, 0);
	return 1;
}

/*-----------------------------------------------------------------------------
	UHuxleySubsystem
-----------------------------------------------------------------------------*/

// 0x11185F00  native bool LoadShopScript(out array<IGS_Category> __GCoinShopCategories, out array<IGS_Category> __GCoinShop_SubCategories,
//             out array<IGS_Package> __GCoinShop_Packages, out array<IGS_Category> __PointShopCategories,
//             out array<IGS_Category> __PointShop_SubCategories, out array<IGS_Package> __PointShop_Packages)   (body 0x111CE110)
// The six local arrays (memset to 0 before each GNatives call) are destructed with 0x11181990 (TArray<60-byte FIGS_Category>)
// and 0x11181A20 (TArray<160-byte FIGS_Package>), so the order is Category, Category, Package, Category, Category, Package.
/*-----------------------------------------------------------------------------
	UHuxleyPlayerMeshDepot
-----------------------------------------------------------------------------*/

// 0x11186770  native void SetPlayerMesh(const out MeshKey MeshType, MergedMesh Mesh, object User)
// MeshType is a 60-byte FMeshKey (default-constructed by 0x11160C40 when the out ref is absent), Mesh a 92-byte FMergedMesh
// passed by value (the exe copy-constructs the 7 TArray<INT> via the FPartMaterialsInfo copy), the call is virtual
// (vtable +288, slot 72 -> 0x1123F900).