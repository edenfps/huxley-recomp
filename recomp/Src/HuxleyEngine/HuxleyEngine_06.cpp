// HuxleyEngine_06.cpp - huxleyengine.cpp, slice 06: the three functions the decomp split left unattributed
// (0x111AA180 - 0x111AAE60): the FHuxleyAsyncNetPendingWorld destructor and server-side text handler (the "?seamless" world
// that hosts a quest / battle / P2P session) and UHuxleyGameEngine::Browse, the engine's URL/travel entry point.
// Every function keeps its // 0xADDR. Names are ours unless said otherwise (see NOTES).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleyEngine_05.types.h"
#include "../MMOPermission/MMOPermission_01.types.h"		// CMMOPermission, TMMOPermissionMap, GMMOPermissions (integration: real table type)

/*-----------------------------------------------------------------------------
	Globals and routines outside this slice
-----------------------------------------------------------------------------*/
extern FHuxleyTcpLink*              g_lpActiveTcpLink;					// 0x1239A7A0 (HuxleySubsystem_03 / HuxleyEngine_04 name)
extern INT                          GHuxleyNetVersion;					// 0x1235D7FC "VER=" (slice 04 name): the exe's GEngineVersion
extern INT                          GHuxleyMinNetVersion;				// 0x1235D804 "MINVER=" (slice 04 name): GEngineMinNetVersion
extern FHuxleyAsyncNetPendingWorld* GAsyncNetPendingWorld;				// 0x123F04C4 (slice 01 name)
extern UObject*                     sub_10B74E40();						// 0x10B74E40 (slice 01 name, thiscall with ecx = the AWorldInfo that GWorld->GetWorldInfo() just returned)

// The MMOPermission table: process-wide pending join permissions, keyed by player id (0x123F044C, MMOPermission.cpp). It is an
// older-style TMap: hash bucket array, bucket count, element count, then a TArray of node pointers. A node whose +8 is non-zero
// is a hole and is skipped when iterating. (A permission is added by the quest/battle join handlers, ClientTcpLink slices 14/15.)
// GMMOPermissions (TMMOPermissionMap<INT>, 0x123F044C) comes from MMOPermission_01.types.h (integration 2026-11-18).

// 0x11197060  cdecl: look up the permission of player PID, compare its stored 16-byte key with the one the client sent
// ("[MMO] Different verify key! (Server:%s, Client:%s)" and fail), on success store PID in the connection (+0x4F7C), hand the
// permission to the connection's world (0x111968F0) and remove it from the table (0x11193BD0).
UBOOL MMOPermission_Verify(INT PID, const FGuid* Key, UNetConnection* Connection);	// MMOPermission_01.cpp
// 0x111A1060  TMap<INT,FHuxleyPendingProgress>::Set (same extern as slice 05), returns the stored record.
extern FHuxleyPendingProgress* HxSetProgress(FMap_Mirror* Map, INT Key, const FHuxleyPendingProgress& Value);
// 0x11199CB0  TMap<INT,FHuxleyPendingProgress>::Find(const INT* Key) (thiscall on the map); slice 05 has a static copy.
extern FHuxleyPendingProgress* HxFindProgress(const FMap_Mirror& Map, INT Key);	// 0x11199CB0, HuxleyEngine_05.cpp (link wave 1: replaces HxProgressMap_Find)
// 0x111A8290  slice 05's static helper (must be made non-static, see NOTES): rebuilds UHuxleyGameEngine::MultiplayTransitionInfo.
extern void HxUpdateTransitionInfo(FMap_Mirror* ProgressMap, INT LocalUID);
// 0x111A6290  TMap<INT,FHuxleyPendingProgress> destructor: GMalloc->Free(Hash), Hash = NULL, HashCount = 0 (+0x10 field), then the
// pair array destructor 0x111A5620 (destroys every record's FString, frees the array).
extern void HxProgressMap_Destroy(FMap_Mirror* Map);
// 0x111C49B0  UHuxleySubsystem (huxleysubsystem.cpp): calls the script function HUXLEYGAME_GetPlayerPID on the subsystem, then
// 0x111C2120(PID, Arg). Browse calls it with 1 when a connection failed/closed (name and meaning guessed: tell the master the player left the room).
// 0x111C49B0 is UHuxleySubsystem::RequestListenDiagnostics(ErrCode) (HuxleySubsystem_02.cpp): sends the PlayerLeft packet for the logged-in
// player id through SendDiagnosticsResult (0x111C2120). Link wave 1: was the stand-in HxSubsystem_PlayerLeftSession.

// UNetConnection fields as the exe lays them out (the 3240 UNetConnection is not in EngineLayouts3240.txt):
//   +0x68 FOutputDevice base (Logf goes here), +0x70 State, +0xE4 NegotiatedVer, +0xE8 UserFlags, +0x4F7C player id (0 until HELLO is accepted).
// The 490 member names State / NegotiatedVer / UserFlags are used below; only the player id has no 490 counterpart.
#define HXE_CONN_PID(Connection)	(*(INT*)((BYTE*)(Connection) + 0x4F7C))

// FName::SafeSuppressed tests use the same convention as slice 05: debugf((EName)N, ...) = "if (!suppressed) Logf(N, ...)".
// 772 = NAME_DevNet, 760 = the category of the "AbortToEntry" line (mask test reads the log-settings word at +0xBE0, not +0xC10).
#define HXE_LOG_DEVNET		((EName)772)
#define HXE_LOG_ABORT		((EName)760)

/*-----------------------------------------------------------------------------
	FHuxleyAsyncNetPendingWorld
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111AA180  destructor body (the +4 deleting-destructor thunk 0x111A9B40 passes this-4 and frees). Destroys the progress map and the
// URL, then resets the FCallbackEventDevice vptr at +4. (The FNetworkNotify vptr at +0 is not touched: that class has no destructor.)
FHuxleyAsyncNetPendingWorld::~FHuxleyAsyncNetPendingWorld()
{
	HxProgressMap_Destroy(&ProgressMap);		// 0x111A6290, ProgressMap at +0x90
	// URL (+0x0C) is destroyed here by the member destructor: 0x1090E6D0
}
#endif

// 0x111AA240  FNetworkNotify slot 4 (+0x10 of the +0 vtable): the server's text messages from a joining client, from the time the
// connection opens until the world is ready. Messages understood here: USERFLAG, HELLO, ACK PRG=; everything else goes to the world
// (GWorld's own NotifyReceivedText) once bReady is set, and is dropped before that.
// Protocol (answers the client's HELLO, see CClientTcpLink::BuildHello 0x11125xxx / UHuxleyAsyncNetPendingLevel::SendHello):
//   MMO form  (the account link g_lpActiveTcpLink is connected, i.e. a listen/dedicated Huxley server):
//       "HELLO P=1 VER=3 PID=<id> KEY=<guid>"  -> checked against the MMOPermission table, answered with
//       "PLAYER PID=<id> NAME=<name>" + "PROGRESS PID=<id> PRG=<n>" for every other player, then "PRELOAD PKG=<map>"
//       failure: "FAILURE [MMO] Wrong HELLO information! (VERSION:3, <ver>, PID:<pid>)" or "FAILURE Not permission!", then the link is closed.
//   plain form (no account link): "HELLO MINVER= VER=" (default 219) -> "UPGRADE MINVER=%i VER=%i" + close, or "PRELOAD PKG=<map>".
//   NOTE: no CHALLENGE / NETSPEED / HAVE exchange in this class (the 2007 UWorld ones), the client's reply to PRELOAD is the engine's.
void FHuxleyAsyncNetPendingWorld::NotifyReceivedText(UNetConnection* Connection, const TCHAR* Text)
{
	if (ParseCommand(&Text, TEXT("USERFLAG")))
	{
		Connection->UserFlags = appAtoi(Text);			// +0xE8
	}

	debugf(HXE_LOG_DEVNET, TEXT("Async Level server received: (%.2f) %s"), appSeconds(), Text);

	if (!bReady && ParseCommand(&Text, TEXT("HELLO")))
	{
		// Make sure every player that holds a join permission has a progress record (the local/host player has one from the
		// constructor); only when the permission table is not already covered (Count + 1 > records).
		if (GMMOPermissions.Count + 1 > ProgressMap.PairNum)
		{
			INT NodeIndex = -1;
			do { NodeIndex++; } while (NodeIndex < GMMOPermissions.Pairs.Num() && GMMOPermissions.Pairs(NodeIndex).bFree);	// 0x111948E0
			while (NodeIndex >= 0 && NodeIndex < GMMOPermissions.Pairs.Num())
			{
				CMMOPermission* Permission = GMMOPermissions.Pairs(NodeIndex).Value;
				F_PlayerInfo_* Player = Permission->GetPlayer();	// 0x11193760 (check(m_pPlayer), MMOPermission.cpp:254; a call in the exe)
				if (!HxFindProgress(ProgressMap, Player->stPlayer.nPID))		// 0x11199CB0
				{
					FHuxleyPendingProgress NewRecord;
					NewRecord.PID = Player->stPlayer.nPID;
					NewRecord.Name = Player->stPlayer.strName;
					NewRecord.Progress = 0.f;
					NewRecord.Unknown14 = 0;
					HxSetProgress(&ProgressMap, NewRecord.PID, NewRecord);		// 0x111A1060
				}
				do { NodeIndex++; } while (NodeIndex < GMMOPermissions.Pairs.Num() && GMMOPermissions.Pairs(NodeIndex).bFree);
			}
		}

		if (g_lpActiveTcpLink && g_lpActiveTcpLink->IsConnected())		// vtable +124 (slot 31)
		{
			// ---- MMO form ----
			FString Failure;
			INT HelloVer = 0;
			INT HelloPID = 0;
			Parse(Text, TEXT("VER="), HelloVer);							// 0x10969FB0
			Parse(Text, TEXT("PID="), HelloPID);
			UBOOL bFailed = FALSE;
			if (HelloVer != 3 || HelloPID == 0)
			{
				Failure = FString::Printf(TEXT("[MMO] Wrong HELLO information! (VERSION:%d, %d, PID:%d)"), 3, HelloVer, HelloPID);
				bFailed = TRUE;
			}
			else
			{
				FGuid Key(0, 0, 0, 0);
				Parse(Text, TEXT("KEY="), Key);								// 0x1096A0D0
				if (HXE_CONN_PID(Connection) == 0 && !MMOPermission_Verify(HelloPID, &Key, Connection))	// 0x11197060
				{
					Failure = FString("Not permission!");		// 0x111AA4E1: an ANSI literal in the exe
					bFailed = TRUE;
				}
			}
			if (bFailed)
			{
				debugf(HXE_LOG_DEVNET, TEXT("%s"), *Failure);
				Connection->Logf(TEXT("FAILURE %s"), *Failure);
				Connection->FlushNet();									// vtable +308
				Connection->State = USOCK_Closed;						// +0x70 = 1
				return;
			}

			Connection->NegotiatedVer = 3;								// +0xE4
			// Tell the joining client about everybody else. QUIRK: walks the sparse array's raw data without checking for holes.
			for (INT Index = 0; Index >= 0 && Index < ProgressMap.PairNum; Index++)
			{
				FHuxleyPendingProgress* Entry = (FHuxleyPendingProgress*)((BYTE*)ProgressMap.Pairs + 32 * Index + 8);
				if (HXE_CONN_PID(Connection) != Entry->PID)
				{
					Connection->Logf(TEXT("PLAYER PID=%d NAME=%s"), Entry->PID, *Entry->Name);
					// 0x11198EB0 (stdcall): Connection->Logf("PROGRESS PID=%d PRG=%d", Entry->PID, (INT)Entry->Progress)
					Connection->Logf(TEXT("PROGRESS PID=%d PRG=%d"), Entry->PID, (INT)Entry->Progress);
				}
			}
		}
		else
		{
			// ---- plain UE form ----
			INT RemoteMinVer = 219;
			INT RemoteVer = 219;
			Parse(Text, TEXT("MINVER="), RemoteMinVer);
			Parse(Text, TEXT("VER="), RemoteVer);
			if (RemoteVer < GHuxleyMinNetVersion || RemoteMinVer > GHuxleyNetVersion)
			{
				Connection->Logf(TEXT("UPGRADE MINVER=%i VER=%i"), GHuxleyMinNetVersion, GHuxleyNetVersion);
				Connection->FlushNet();									// vtable +308
				Connection->State = USOCK_Closed;
				return;
			}
			Connection->NegotiatedVer = Min(RemoteVer, GHuxleyNetVersion);
		}

		Connection->Logf(TEXT("PRELOAD PKG=%s"), *URL.Map);				// URL.Map at +0x28
		HxUpdateTransitionInfo(&ProgressMap, LocalUID);					// 0x111A8290
		return;
	}

	if (ParseCommand(&Text, TEXT("ACK")))
	{
		INT Progress = 0;
		Parse(Text, TEXT("PRG="), Progress);
		FHuxleyPendingProgress* Entry = HxFindProgress(ProgressMap, HXE_CONN_PID(Connection));	// 0x11199CB0, key = the connection's player id
		if (Entry)
		{
			FLOAT NewProgress = (FLOAT)Progress;
			if (Entry->Progress != NewProgress)
			{
				Entry->Progress = NewProgress;
				// 0x1119A870: PROGRESS to every client connection except this one. Its second parameter is the UNetConnection*
				// (slice 05's declaration names it INT ExceptUID; 0 = nobody is excluded). 64BIT: pointer passed as INT.
				SendProgress(Entry, (INT)(PTRINT)Connection);
				HxUpdateTransitionInfo(&ProgressMap, LocalUID);			// 0x111A8290
			}
		}
	}
	else if (bReady)
	{
		// the world is up: its own handler (FNetworkNotify subobject of GWorld at +0x44, slot 4)
		GWorld->NotifyReceivedText(Connection, Text);
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyGameEngine::Browse
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111AA830  vtable +408 (slot 102) = UGameEngine::Browse(FURL URL, FString& Error) override. The FURL is a by-value 80-byte 3240 FURL
// (20 dwords on the stack, then the Error pointer). This is the travel entry point of the MMO flow (START / ?seamless / ?closed):
//   - "<map>.unreal" link files are resolved through [Link] Server of that file;
//   - local-internal URL (no host) with "seamless": builds the server-side FHuxleyAsyncNetPendingWorld (GAsyncNetPendingWorld) that
//     hosts the session (this is what quest / battle server and simulation hosts do after "START <map>?...?seamless");
//   - internal URL with "seamless" on a client: starts a UHuxleyAsyncNetPendingLevel (GPendingLevel) that connects to the host
//     (the account link must already be connected: the client HELLO is the MMO form, see NotifyReceivedText above);
//   - "failed" / "closed": abort to the lobby without loading a map (this exe never LoadMaps DefaultLocalMap here, unlike 2007);
//   - everything else (plain local maps, non-seamless client joins, restart, load=, external URLs) is UGameEngine::Browse (0x10AC7F80).
// Returns FALSE except for the "failed"/"closed" path (TRUE) and the base class result.
UBOOL UHuxleyGameEngine::Browse(FURL URL, FString& Error)
{
	Error = TEXT("");

	// Convert .unreal link files (identical to UGameEngine::Browse; the pointer difference of a failed strstr is reproduced as is)
	const TCHAR* LinkStr = TEXT(".unreal");
	if (appStrstr(*URL.Map, LinkStr) - *URL.Map == appStrlen(*URL.Map) - appStrlen(LinkStr))
	{
		debugf(TEXT("Link: %s"), *URL.Map);
		FString NewUrlString;
		if (GConfig->GetString(TEXT("Link"), TEXT("Server"), NewUrlString, *URL.Map))		// vtable +24
		{
			URL = FURL(NULL, *NewUrlString, TRAVEL_Absolute);								// 0x10ABE700 + 0x1094D1C0
		}
		else
		{
			Error = FString::Printf(LocalizeSecure(LocalizeError(TEXT("InvalidLink"), TEXT("Engine")), *URL.Map));	// 0x10972D40 / 0x109421B0
			return FALSE;
		}
	}

	debugf(TEXT("Browse: %s"), *URL.String());												// 0x10ABE280

	if (!URL.Valid)
	{
		Error = FString::Printf(LocalizeSecure(LocalizeError(TEXT("InvalidUrl"), TEXT("Engine")), *URL.String()));
		return FALSE;
	}

	if (URL.IsLocalInternal() && URL.HasOption(TEXT("seamless")))							// 0x10ABD680, 0x10ABD7D0
	{
		// Server side of a seamless session (no GIsClient test: dedicated servers come through here too).
		if (GPendingLevel)
		{
			CancelPending();																// vtable +416 (slot 104)
		}
		// QUIRK: an existing GAsyncNetPendingWorld is overwritten, not deleted.
		FHuxURL3240 PendingURL = URL;		// the 80-byte 3240 FURL (Data included)															// 0x10AC4ED0 (copy for the by-value constructor argument)
		GAsyncNetPendingWorld = new FHuxleyAsyncNetPendingWorld(this, PendingURL);			// appMalloc(164, 8) + 0x111A9600
		return FALSE;
	}

	if (URL.IsInternal() && GIsClient && URL.HasOption(TEXT("seamless")))					// 0x10ABD630
	{
		// Client side of a seamless session.
		if (GPendingLevel)
		{
			CancelPending();
		}
		GPendingLevel = new UHuxleyAsyncNetPendingLevel(URL);								// operator new 0x111A7A70 (272 bytes, transient package), ctor 0x111A6B40
		// QUIRK: GPendingLevel is dereferenced without a null test (operator new never returns NULL in practice).
		if (!GPendingLevel->NetDriver)														// +0xA8
		{
			SetProgress(TEXT("Networking Failed"), *GPendingLevel->Error, 6.f);				// vtable +300 (slot 75), Error FString at +0xBC
			GPendingLevel = NULL;
		}
		return FALSE;
	}

	if (URL.HasOption(TEXT("failed")) || URL.HasOption(TEXT("closed")))
	{
		TransitionType = TT_None;															// BYTE at +0x310
		debugf(HXE_LOG_ABORT, *LocalizeError(TEXT("AbortToEntry"), TEXT("Engine")));		// log category mask word at +0xBE0
		UOnlineSubsystem* OnlineSub = UGameEngine::GetOnlineSubsystem();
		if (OnlineSub)
		{
			((UHuxleySubsystem*)OnlineSub)->RequestListenDiagnostics(1);									// 0x111C49B0
		}
		CancelPending();																	// vtable +416, unconditionally
		GWorld->GetWorldInfo();																// 0x10AD0BF0, unconditional (GWorld is not tested)
		sub_10B74E40();																		// thiscall on the result; see slice 01's ConnectToBattleServer
		return TRUE;
	}

	return UGameEngine::Browse(URL, Error);													// 0x10AC7F80, the URL is copied for the call
}
#endif // RECOMP_PENDING_DECLS
