// HuxleyGap_09.cpp -- slice 09 of the unattributed functions in Huxley's code range (huxleygap.tags.tsv idx 538-693,
// 0x111BC340 - 0x111D0DE0, huxleygap.c lines 15408-17413). See HuxleyGap_09.NOTES.md.
//
// Real code written here (original files guessed in the NOTES):
//   * pathing/navigation overrides (huxleypathing.cpp): AHuxleyMultiScout, UHuxleyTrajectoryReachSpec family, AHuxleyPickupFactory,
//     AHuxleyTeamPlayerStart, AHuxleyScout, AHuxleyCeilingNode; AHuxleyPawn::calcMoveFlags (huxleypawn.cpp)
//   * huxleygametcplink.cpp: CHuxleyGameTcpLink::SendReadyState, HuxleyProcPermissionRegister (op 55 / op 157 body), HuxleyOnOwnerStartPrepare
//   * huxleysubsystem.cpp: the small UHuxleySubsystem natives between 0x111C1640 and 0x111C1A20 (state queries and the first
//     client->server senders, ops 8, 13-15, 17-20)
//   * fp2psocket.cpp: raw send/recv under the send lock, ping-list lock, FP2PSocket::StopRecvThread, SetHostRelay, ClearPendingFlag
// Everything else in the range (compiler-generated std::map / std::list / TArray instantiations, std::exception pieces, struct
// ctors, return-this stubs, CHuxleyGameTcpLink ctors/dtors) is only listed in the NOTES.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "../MMOPermission/MMOPermission_01.types.h"
#include "../ClientTcpLink/ClientTcpLink_05.types.h"
#include "../FP2PSocket/FP2PSocket_03.types.h"

/*-----------------------------------------------------------------------------
	Helpers outside this slice
-----------------------------------------------------------------------------*/

// The test every account-link sender runs first (open-coded in the exe, short-circuit order kept).
#ifndef HX_SEND
#define HX_SEND(...) \
	do { if (GIsClient && g_lpClientTcpLink) { if (g_lpClientTcpLink->IsConnected()) g_lpClientTcpLink->Send(__VA_ARGS__); } } while (0)
#endif

// 0x10B74E40 (engine; also declared by HuxleySubsystem_01.cpp): tests a dword in GWorld and, when set, releases the object it refers to.
extern UObject* sub_10B74E40();
// 0x11196640 / 0x11196FD0 (mmopermission.cpp, MMOPermission_01.cpp): drop an old pending permission for a PID / register a new one.
void MMOPermission_RemoveVerify(INT PID);
void MMOPermission_InsertVerify(INT PID, CMMOPermission* pVerify);
// 0x1235CF18: service/nation code (ClientTcpLink_11.cpp name); the US service is 512 (0xF00 in the file image).
extern INT g_nNationCode;
// 0x1239A7B0: INT sent as the last field of the Verify packet (HuxleySubsystem_02.cpp name).
extern INT GHuxleyPaymentType;

// _Player_.nUserStatus values (HuxleyPlayerWrapper.uc consts): 1 normal, 90 spectator, >= 100 admin (0x111C1740 / 0x111C1720 test them).
#define HX_USERSTATUS_NORMAL     1
#define HX_USERSTATUS_SPECTATOR  90
#define HX_USERSTATUS_ADMIN      100

/*-----------------------------------------------------------------------------
	huxleypathing.cpp -- reach specs
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111BC460  vtable UHuxleyTrajectoryReachSpec +304 (slot 76), inherited by UHuxleyJumpPadReachSpec / UHuxleyTranslocatorReachSpec
//   Empty (retn 4, one pointer argument). NAME IS A GUESS: slot 76 follows PathColor (slot 75) and the reference UReachSpec has
//   AddToDebugRenderProxy(FDebugRenderSceneProxy*) there; Huxley (unlike UT3's trajectory spec) draws nothing.
void UHuxleyTrajectoryReachSpec::AddToDebugRenderProxy(FDebugRenderSceneProxy* DRSP)
{
}

// 0x111BC470  vtable UHuxleyTranslocatorReachSpec +312 (slot 78) = UHuxleyTrajectoryReachSpec::GetInitialVelocity override
//   Returns the cached velocity (+0xA0, three floats) through the hidden return pointer.
FVector UHuxleyTranslocatorReachSpec::GetInitialVelocity()
{
	return CachedVelocity;			// +0xA0
}

#endif

/*-----------------------------------------------------------------------------
	huxleypathing.cpp -- AHuxleyPickupFactory / AHuxleyTeamPlayerStart / AHuxleyScout / AHuxleyMultiScout / AHuxleyCeilingNode
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111BC4A0  vtable AHuxleyPickupFactory +292 (slot 73) = ANavigationPoint::FindBase (was declared InitForPathFinding, which is slot 201 in
//   the 3240 vtable - vtable diff 2026-11-24; Item/WeaponAmmoCharger/
//   LunaritesTransporter/PowerPickupFactoryBase inherit). Only pickups with bAlignToSurface (+0x2BC bit 1) run the base routine
//   0x10BED0E0; all others skip path initialisation entirely.
void AHuxleyPickupFactory::FindBase()
{
	if (bAlignToSurface)			// +0x2BC bit 1
	{
		Super::FindBase();	// 0x10BED0E0
	}
}

// 0x111BC4B0  vtable AHuxleyPickupFactory +380 (slot 95) = AActor::Spawned (name from the Super's log "Spawned Clear paths rebuilt";
//   AHuxleyMMOCharacter's slot-95 override calls AActor::Spawned 0x10B2D280 the same way)
//   Base ANavigationPoint::Spawned (0x10BF31B0), then, in the editor only (the world has not begun play, 0x10AD2F30), the same
//   re-seat as a finished move: PostEditMove(TRUE) (vtable +376).
void AHuxleyPickupFactory::Spawned()
{
	Super::Spawned();				// 0x10BF31B0
	if (!GWorld->HasBegunPlay())	// 0x10AD2F30: PersistentLevel's world-info bit 8 (asserts PersistentLevel, UnWorld.cpp:2704)
	{
		PostEditMove(TRUE);
	}
}

// 0x111BC4E0  vtable AHuxleyTeamPlayerStart +380 (slot 95) = AActor::Spawned (AHuxleyRadarDomPlayerStart inherits)
//   Base ANavigationPoint::Spawned, then PostEditChange(NULL) (vtable +88) so the editor sprite matches TeamNumber. No play test.
void AHuxleyTeamPlayerStart::Spawned()
{
	Super::Spawned();				// 0x10BF31B0
	PostEditChange(NULL);
}

// 0x111BC590  vtable AHuxleyScout +1016 (slot 254) = AScout::AddSpecialPaths(INT, UBOOL)  (AHuxleyMultiScout inherits)
//   Empty (retn 8). Name from the reference AScout, the only 2-argument void virtual after SetPathColor.
void AHuxleyScout::AddSpecialPaths(INT NumPaths, UBOOL bOnlyChanged)
{
}

// 0x111BC340  vtable AHuxleyMultiScout +1012 (slot 253) = AScout::SetPathColor override (the single scout uses 0x111BF220)
//   Colour index of a reach spec by its collision radius against four sizes of the scout (GetSize = vtable +1008, FName lookups
//   with FNAME_Find): "Scroop" and "Panthino" are fetched and thrown away; the compare uses "Othello" and "BattleTank":
//     radius < Othello.X  -> 0;   radius == Othello.X -> 1;   radius > Othello.X -> 3 when radius == BattleTank.X, else 2.
//   EXE QUIRKS: the BattleTank test is an equality test (looks meant as a bound), so index 3 is only reached on an exact match;
//   and the four GetSize calls always run in the order Scroop, Othello, Panthino, BattleTank.
//   (Hex-Rays mislabels the out vectors; the stack layout was worked out from the disassembly: Othello at ebp-0x30, BattleTank at
//   ebp-0x24, Scroop at ebp-0x18, Panthino at ebp-0xC, and the compares read their X components.)
void AHuxleyMultiScout::SetPathColor(UReachSpec* ReachSpec)
{
	const FVector ScroopSize = GetSize(FName(TEXT("Scroop"), FNAME_Find));
	const FVector OthelloSize = GetSize(FName(TEXT("Othello"), FNAME_Find));
	const FVector PanthinoSize = GetSize(FName(TEXT("Panthino"), FNAME_Find));
	const FVector BattleTankSize = GetSize(FName(TEXT("BattleTank"), FNAME_Find));
	(void)ScroopSize;
	(void)PanthinoSize;

	const FLOAT Radius = (FLOAT)ReachSpec->CollisionRadius;		// UReachSpec +0x70 (INT, converted with fild/fstp to a float)
	if (Radius <= OthelloSize.X)
	{
		ReachSpec->PathColorIndex = (OthelloSize.X <= Radius) ? 1 : 0;		// +0x81
	}
	else
	{
		ReachSpec->PathColorIndex = (Radius == BattleTankSize.X) ? 3 : 2;
	}
}

// 0x111C0530  vtable AHuxleyCeilingNode +844 (slot 211) = ANavigationPoint::CanConnectTo(ANavigationPoint*, UBOOL)
//   Only connects to other ceiling nodes: Cast<AHuxleyCeilingNode>(Nav) (0x111C0400) and then the base test 0x10BECF30.
//   Result is exactly 0 or 1.
UBOOL AHuxleyCeilingNode::CanConnectTo(ANavigationPoint* Nav, UBOOL bCheckDistance)
{
	return Cast<AHuxleyCeilingNode>(Nav) != NULL && Super::CanConnectTo(Nav, bCheckDistance);
}

// 0x111BC550  vtable AHuxleyPawn +928 (slot 232) = APawn::calcMoveFlags (inherited by every AHuxleyPawn subclass)
//   The reference's R_WALK | R_FLY | R_SWIM | R_JUMP sum plus one more flag worth 16 for bCanDoubleJump (AHuxleyPawn +0x3B4 bit 19).
//   Exe bit tests: APawn +0x1E4 bit 10 (bCanWalk) = 1, bit 12 (bCanFly) = 2, bit 11 (bCanSwim) = 4, bit 8 (bJumpCapable) = 8.
INT AHuxleyPawn::calcMoveFlags()
{
	return (bCanWalk * 1) + (bCanFly * 2) + (bCanSwim * 4) + (bJumpCapable * 8) + (bCanDoubleJump * 16);
}

#endif

// 0x111BC500  vtable AHuxleyScout +792 (slot 198) = APawn::SuggestJumpVelocity (AHuxleyMultiScout inherits; declared in the header)
//   Clears bRequiresDoubleJump (AHuxleyScout +0x3DC bit 0) and defers to AScout/APawn (0x10B6DF40). Same shape as AHuxleyPawn's
//   override at 0x111BD7B0 (HuxleyPathing_01.cpp).
UBOOL AHuxleyScout::SuggestJumpVelocity(FVector& JumpVelocity, FVector Destination, FVector Start)
{
	bRequiresDoubleJump = FALSE;		// +0x3DC bit 0
	return Super::SuggestJumpVelocity(JumpVelocity, Destination, Start) != 0;
}

/*-----------------------------------------------------------------------------
	huxleygametcplink.cpp
-----------------------------------------------------------------------------*/

// The F_PlayerInfo_ / F_Player_ default and argument constructors the exe runs inline (0x1112ADF0, 0x11122080). The header only has
// them under RECOMP_STRUCTCPPTEXT, so they are written out; identical to the static copies in ClientTcpLink_15.cpp.
static void HuxleyGap09_ConstructPlayerInfo(F_PlayerInfo_& Info)
{
	appMemzero(&Info, sizeof(Info));
	Info.stPlayer.nIndex = -1;
	Info.stPlayer.nUserStatus = HX_USERSTATUS_NORMAL;
	static const BYTE DefaultCustom[25] = { 0,0,0, 100,100,0, 100,100,100,100, 100,100,100, 100,100, 100,100, 100,100,100,0, 0,0,0,0 };
	appMemcpy(&Info.stCustom, DefaultCustom, sizeof(Info.stCustom));
}

static void HuxleyGap09_ConstructPlayer(F_Player_& Player, INT nPID, const FString& strName, INT nIndex, INT nUserStatus, INT nMoney,
	FLOAT fDelRemainTime, INT nClanMark, INT nQT, BYTE byPCRoomValid)
{
	appMemzero(&Player, sizeof(Player));
	Player.nPID = nPID;
	Player.strName = strName;
	Player.nIndex = nIndex;
	Player.nUserStatus = nUserStatus;
	Player.nMoney = nMoney;
	Player.fDelRemainTime = fDelRemainTime;
	Player.nClanMark = nClanMark;
	Player.nQT = nQT;
	Player.byPCRoomValid = byPCRoomValid;
}

// 0x111C0660  (cdecl, packet-handler signature; no code or data reference anywhere in the exe) huxleygametcplink.cpp. "d" = PID. Walks
//   GWorld's NetDriver connections from the last to the first (re-reading the driver and the array every iteration, a Close can change
//   them) and closes the first connection whose player id (UNetConnection +0x4F7C) equals the PID. A NULL entry trips
//   check(Connection) (HuxleyGameTcpLink.cpp:169, once per debugger-present branch; here one check).
void HuxleyProcCloseConnectionByPID(CClientTcpLink* pLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	HuxleyUnpack(byData, "d", &nPID);
	if (GWorld && GWorld->NetDriver)
	{
		for (INT nIndex = GWorld->NetDriver->ClientConnections.Num() - 1; nIndex >= 0; nIndex--)
		{
			UNetConnection* Connection = GWorld->NetDriver->ClientConnections(nIndex);
			check(Connection);												// HuxleyGameTcpLink.cpp:169
			if (nPID == *(INT*)((BYTE*)Connection + 0x4F7C))				// 64BIT: UNetConnection player id offset
			{
				Connection->Close();										// 0x10B45C70
				return;
			}
		}
	}
}

// 0x111C0770  CHuxleyGameTcpLink::SendReadyState (non-virtual; CServerTcpLink slot 27 calls it with op 8; declared in HuxleyTcpLink.h)
//   Send(nOpcode, "bb", MaxPlayers, ClientCount): first the game's MaxPlayers (GWorld -> WorldInfo +0x358 Game -> AGameInfo +0x240,
//   0 when anything on the way is missing), second the number of client connections (GWorld+0xD8 NetDriver, its +0x50 =
//   ClientConnections.Num(); 255 when there is no net driver). Each travels as ONE byte.
//   Server: BattleBackendReadyHandler reads the pair as one WORD max-player count (HuxleyMisc_01 note), which only equals MaxPlayers
//   while the connection count is 0 (true at the moment the host announces itself).
INT CHuxleyGameTcpLink::SendReadyState(INT nOpcode)
{
	INT nClients;
	if (GWorld && GWorld->NetDriver)				// UWorld +0xD8
	{
		nClients = GWorld->NetDriver->ClientConnections.Num();		// +0x50 in the exe (the reference has it at +0x4C)
	}
	else
	{
		nClients = 255;
	}
	INT nMaxPlayers;
	AWorldInfo* WorldInfo = GWorld ? GWorld->GetWorldInfo() : NULL;
	if (WorldInfo && WorldInfo->Game)				// AWorldInfo +0x358
	{
		nMaxPlayers = WorldInfo->Game->MaxPlayers;	// AGameInfo +0x240
	}
	else
	{
		nMaxPlayers = 0;
	}
	return Send(nOpcode, "bb", nMaxPlayers, nClients);
}

// 0x111C0920  shared body of op 55 (QuestPermissionRegister, ClientTcpLink_17 passes reply op 51), op 157 (SimulationPermissionRegister,
//   reply op 108) and the server link's own handler (HuxleyMisc_01: reply op 9). The host side of "may this player join my game": the account server sends
//   the joiner's descriptor + inventory + a 16-byte key; the host stores them as a pending CMMOPermission keyed by PID (checked
//   later by the joiner's HELLO, MMOPermission_Verify) and answers Send(nReplyOpcode, "db", PID, 1).
//   Wire: "mdbdsbbdmmmmsbm" = Key(16), RoomId/SquadUID (d), Squad/SquadLeader (b), PID, Name (s), Character, UserStatus, Money, 25-byte
//   custom, 20-byte char info, 8-byte points, 5 skill slots, ClanName (s), spectator flag, 8-byte property; then "d"+20*n durative
//   items, "b"+12*n personal buffs, "b"+4*n licenses, "b" byPCRoomValid, then the backup block (CMMOPermission::ReadBackupInfo:
//   type byte, record), 7 BYTE inventory counts and sum(counts) x 32-byte items. The same descriptor block as OnP2PCreateSimul
//   (op 155, ClientTcpLink_15.cpp) minus the map/min-players/game-type header.
//   Behaviour notes: 1) an existing pending permission for the PID is dropped FIRST (MMOPermission_RemoveVerify), before anything
//   is parsed into a record; 2) the permission is heap allocated (40 bytes, 8-aligned) and is NOT freed here: the table owns it;
//   3) the exe's return value is whatever is left in eax after the F_PlayerInfo_ destructor (garbage; every caller ignores it), so
//   the Send result is returned here; 4) `byEnd` (third argument) is never used.
INT HuxleyProcPermissionRegister(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd, INT nReplyOpcode)
{
	const INT* pKey16 = NULL;
	INT   nSquadUID = 0;
	char  cSquad = 0;
	INT   nPID = 0;
	const ANSICHAR* szName = NULL;
	BYTE  byCharacter = 0;
	BYTE  byUserStatus = 0;
	INT   nMoney = 0;
	const BYTE* pCustom = NULL;
	const BYTE* pCharInfo = NULL;
	const BYTE* pPoints = NULL;
	const BYTE* pSkillSlots = NULL;
	const ANSICHAR* szClanName = NULL;
	BYTE  bySpectator = 0;
	const BYTE* pProperty = NULL;

	BYTE* pData = HuxleyUnpack(byData, "mdbdsbbdmmmmsbm", &pKey16, (INT)16, &nSquadUID, &cSquad, &nPID, &szName, &byCharacter,
		&byUserStatus, &nMoney, &pCustom, (INT)25, &pCharInfo, (INT)20, &pPoints, (INT)8, &pSkillSlots, (INT)5, &szClanName,
		&bySpectator, &pProperty, (INT)8);

	INT nDurativeCount = 0;
	pData = HuxleyUnpack(pData, "d", &nDurativeCount);
	const FDurativeItem* pDurative = NULL;
	if( nDurativeCount )
		pData = HuxleyUnpack(pData, "m", &pDurative, 20 * nDurativeCount);
	BYTE byBuffCount = 0;
	pData = HuxleyUnpack(pData, "b", &byBuffCount);
	const FPersonalBuff* pBuffs = NULL;
	if( byBuffCount )
		pData = HuxleyUnpack(pData, "m", &pBuffs, 12 * (INT)byBuffCount);
	BYTE byLicenseCount = 0;
	pData = HuxleyUnpack(pData, "b", &byLicenseCount);
	const INT* pLicenses = NULL;
	if( byLicenseCount )
		pData = HuxleyUnpack(pData, "m", &pLicenses, 4 * (INT)byLicenseCount);
	BYTE byPCRoomValid = 0;
	pData = HuxleyUnpack(pData, "b", &byPCRoomValid);

	MMOPermission_RemoveVerify(nPID);		// 0x11196640

	// ---- the joiner's player descriptor ----
	F_PlayerInfo_ Info;
	HuxleyGap09_ConstructPlayerInfo(Info);			// 0x1112ADF0
	{
		F_Player_ Player;
		HuxleyGap09_ConstructPlayer(Player, nPID, FString(ANSI_TO_TCHAR(szName)), (INT)byCharacter, (INT)byUserStatus, 0, 0.0f, 0, 0, 0);	// 0x11122080
		Info.stPlayer = Player;
	}
	Info.stPlayer.strClanName = ANSI_TO_TCHAR(szClanName);
	Info.stPlayer.nMoney = nMoney;
	Info.stPlayer.nQT = 0;
	appMemcpy(&Info.stCustom, pCustom, sizeof(F_Custom_));		// via the F_Custom_(LPCUSTOM) constructor 0x11114490
	Info.stCharInfo.nLevel = (INT)*(const SWORD*)pCharInfo;
	Info.stCharInfo.byStyle = pCharInfo[2];
	Info.stCharInfo.byRank = pCharInfo[3];
	Info.stCharInfo.byJob = pCharInfo[4];
	Info.stCharInfo.nLunaritesFuel = *(const INT*)(pCharInfo + 8);
	Info.stCharInfo.nNick = *(const INT*)(pCharInfo + 12);
	Info.stCharInfo.nTitle = *(const INT*)(pCharInfo + 16);
	Info.stPtInfo.nBP = *(const INT*)pPoints;
	Info.stPtInfo.nLP = (INT)*(const WORD*)(pPoints + 4);
	Info.stPlayerProperty.nRespawnCount = *(const INT*)pProperty;
	Info.stPlayerProperty.byInvenExpandStep = pProperty[4];
	Info.stPlayerProperty.byBankExpandStep = pProperty[5];
	Info.stPlayer.byPCRoomValid = byPCRoomValid;
	if( bySpectator )
		Info.stPlayer.nUserStatus = HX_USERSTATUS_SPECTATOR;
	for( INT i = 0; i < 5; i++ )
		Info.stPlayer.nSkillSlot.AddItem((INT)pSkillSlots[i]);
	for( INT i = 0; i < nDurativeCount; i++ )
		Info.stPlayer.DurativeItems.AddItem(pDurative[i]);
	for( INT i = 0; i < (INT)byBuffCount; i++ )
		Info.stPlayer.PersonalBuffs.AddItem(pBuffs[i]);
	for( INT i = 0; i < (INT)byLicenseCount; i++ )
		Info.stPlayer.nLicenseList.AddItem(pLicenses[i]);

	// ---- the pending permission: descriptor copy, backup info, inventory; owned by the table afterwards ----
	void* pMemory = appMalloc(sizeof(CMMOPermission), 8);		// GMalloc->Malloc(40, 8)
	CMMOPermission* pPermission = new(pMemory) CMMOPermission(pKey16, &Info, nSquadUID, (INT)cSquad);		// 0x11196A50
	BYTE* pCounts = pPermission->ReadBackupInfo(pData);		// 0x11196CD0
	INT nItems = (INT)pCounts[0] + pCounts[1] + pCounts[2] + pCounts[3] + pCounts[4] + pCounts[5] + pCounts[6];
	const BYTE* pItem = pCounts + 7;
	ItemStore_ResetInventories(pPermission->m_pItems, -1);	// 0x11116810
	while( nItems > 0 )
	{
		ItemStore_Insert((const FGenericItem*)pItem, pPermission->m_pItems);	// 0x11116470
		pItem += sizeof(FGenericItem);
		nItems--;
	}
	MMOPermission_InsertVerify(nPID, pPermission);			// 0x11196FD0

	return pClientTcpLink->Send(nReplyOpcode, "db", nPID, 1);
}

/*-----------------------------------------------------------------------------
	huxleygametcplink.cpp / huxleysubsystem.cpp -- engine hook used by the travel handlers
-----------------------------------------------------------------------------*/

// 0x111C1620  (ClientTcpLink_04.cpp declares it; OnOwnerStart, OnNATTest and others call it before the travel events)
//   GWorld->GetWorldInfo() with the result unused, then 0x10B74E40 (releases the object a dword in GWorld refers to). Same pair as
//   the first two calls of SendMoveMapSilent. (OnNATTest loads ecx = subsystem before the call, but the function ignores it.)
void HuxleyOnOwnerStartPrepare()
{
	GWorld->GetWorldInfo();		// 0x10AD0BF0, result unused
	sub_10B74E40();
}

/*-----------------------------------------------------------------------------
	UHuxleySubsystem (huxleysubsystem.cpp) -- state queries
-----------------------------------------------------------------------------*/

// 0x111C1640  [UHuxleySubsystem::Close]  closes the account link with reason 1 (only the client has one)
void UHuxleySubsystem::Close()
{
	if (GIsClient)
	{
		if (g_lpClientTcpLink)
		{
			g_lpClientTcpLink->Close(1);		// vtable +0x40 (slot 16)
		}
	}
}

// 0x111C1660  [UHuxleySubsystem::IsConnected]  body of execIsConnected
UBOOL UHuxleySubsystem::IsConnected()
{
	return GIsClient && g_lpClientTcpLink && g_lpClientTcpLink->IsConnected();
}

// 0x111C1680  [UHuxleySubsystem::IsServiceTypeReal]  true for service/nation code 512 (the US service)
UBOOL UHuxleySubsystem::IsServiceTypeReal()
{
	return g_nNationCode == 512;
}

// 0x111C1690  [UHuxleySubsystem::GetPaymentType]  the global that the Verify packet sends last (HuxleySubsystem_02.cpp, 0x1239A7B0)
INT UHuxleySubsystem::GetPaymentType()
{
	return GHuxleyPaymentType;
}

// 0x111C16A0  [UHuxleySubsystem::SetMMOState]  stores the MMO state byte (+0x435)
void UHuxleySubsystem::SetMMOState(BYTE emState)
{
	m_emMMOState = emState;
}

// 0x111C16B0  [UHuxleySubsystem::IsMMOState]  without bIsConnect: plain compare; with it the account link must be up as well
UBOOL UHuxleySubsystem::IsMMOState(BYTE emState, UBOOL bIsConnect)
{
	if (!bIsConnect)
	{
		return m_emMMOState == emState;
	}
	return GIsClient && g_lpClientTcpLink && g_lpClientTcpLink->IsConnected() && m_emMMOState == emState;
}

// 0x111C1710  [UHuxleySubsystem::SetSquadState]  m_nSquadState (+0x538) = nStat
void UHuxleySubsystem::SetSquadState(INT nStat)
{
	m_nSquadState = nStat;
}

// 0x111C1720  [UHuxleySubsystem::IsAdmin]  selected player's nUserStatus (m_SelectPlayer +0x450 -> m_stPlayer +0x44 -> +0x28 = +0x6C) >= 100.
//   No null test on m_SelectPlayer.
UBOOL UHuxleySubsystem::IsAdmin()
{
	return m_SelectPlayer->m_stPlayer.nUserStatus >= HX_USERSTATUS_ADMIN;
}

// 0x111C1740  [UHuxleySubsystem::IsSpectator]  same field == 90
UBOOL UHuxleySubsystem::IsSpectator()
{
	return m_SelectPlayer->m_stPlayer.nUserStatus == HX_USERSTATUS_SPECTATOR;
}

// 0x111C1760  [UHuxleySubsystem::SendConnect]  runs the link's op 0 sender (vtable +0x84, slot 33) when connected
void UHuxleySubsystem::SendConnect()
{
	if (GIsClient && g_lpClientTcpLink)
	{
		if (g_lpClientTcpLink->IsConnected())
		{
			g_lpClientTcpLink->SendConnect();
		}
	}
}

// 0x111C1790  [UHuxleySubsystem::BZTypeToBZCategory]  EBattleZoneGameType -> EBattleZoneCategory
//   TDM/TDDM/THM -> TDM (2); Radar -> RADAR (3); CTF -> CTF (4); DM/DDM/HM -> DM (1); None/Pickup/MBM/Quest/anything else -> None (0).
BYTE UHuxleySubsystem::BZTypeToBZCategory(BYTE InGameType)
{
	switch (InGameType)
	{
	case 1:		// EBZType_TDM
	case 6:		// EBZType_TDDM
	case 8:		// EBZType_THM
		return 2;	// BattleZoneCategory_TDM
	case 2:		// EBZType_Radar
		return 3;	// BattleZoneCategory_RADAR
	case 4:		// EBZType_CTF
		return 4;	// BattleZoneCategory_CTF
	case 5:		// EBZType_DM
	case 7:		// EBZType_DDM
	case 9:		// EBZType_HM
		return 1;	// BattleZoneCategory_DM
	default:
		return 0;	// BattleZoneCategory_None
	}
}

// 0x111C17F0  [UHuxleySubsystem::SendLoading]  vtable +276 (slot 69): empty (retn 4); the header declares it virtual (HuxleyGame_02.decls)
void UHuxleySubsystem::SendLoading(UBOOL bLoading)
{
}

/*-----------------------------------------------------------------------------
	UHuxleySubsystem -- first client->server senders. Same guard in each: GIsClient && g_lpClientTcpLink && IsConnected().
-----------------------------------------------------------------------------*/

// 0x111C1800  op 8 "wd"  nIndex as a WORD, then the constant 281. Server: SelectServerRequest = short Index + int Unknown (agrees; the
//   second field is a constant 281, probably the client build number).
void UHuxleySubsystem::SendSelectServer(INT nIndex)
{
	HX_SEND(8, "wd", nIndex, 281);
}

// 0x111C1850  op 13 "d"  PID. Server: PlayerRestoreRequest (agrees)
void UHuxleySubsystem::SendPlayerRestore(INT nPID)
{
	HX_SEND(13, "d", nPID);
}

// 0x111C1890  op 14 "db"  PID + bDirectSimul. Server: PlayerSelectRequest int Pid + bool DirectSimul (agrees)
void UHuxleySubsystem::SendPlayerSelect(INT nPID, UBOOL bDirectSimul)
{
	HX_SEND(14, "db", nPID, bDirectSimul);
}

// 0x111C18E0  op 15 "d"  PID. Server: PlayerInfoViewRequest accepts "d" and the "db" of RequestAnotherPlayerInfo (agrees)
void UHuxleySubsystem::_SendPlayerInfoView(INT nPID)
{
	HX_SEND(15, "d", nPID);
}

// 0x111C1920  op 17 "mm"  the 12-byte location (3 floats) and the 12-byte rotator (3 INTs), straight from the by-value arguments.
//   Server: SpawnRequest fffddd = 24 bytes in the same order (agrees)
void UHuxleySubsystem::SendSpawn(FVector vecLocation, FRotator rotRotation)
{
	HX_SEND(17, "mm", &vecLocation, 12, &rotRotation, 12);
}

// 0x111C1970  [UHuxleySubsystem::SendPlayerDetailInfo]  empty (nullsub_1152): the native exists in script but sends nothing in retail
void UHuxleySubsystem::SendPlayerDetailInfo(INT nPID)
{
}

// 0x111C1980  op 18 "fffw"  location as three floats (promoted to doubles through the variadic call), nYaw truncated to an unsigned
//   16-bit value. Server: MoveInputRequest float X, Y, Z + short Yaw (agrees)
void UHuxleySubsystem::SendMoveInput(FVector Location, INT nYaw)
{
	HX_SEND(18, "fffw", Location.X, Location.Y, Location.Z, (WORD)nYaw);
}

// 0x111C19E0  op 19 "b"  event byte. Server: MoveEventRequest byte Event (agrees)
void UHuxleySubsystem::SendMoveEvent(INT nEvent)
{
	HX_SEND(19, "b", (BYTE)nEvent);
}

// 0x111C1A20  op 20 "bb"  map index, position. Server: MoveMapHandler (map byte, position byte) (agrees, same as op 138 SendMoveMapSilent)
void UHuxleySubsystem::SendMoveMap(INT nIndex, INT nPosition)
{
	HX_SEND(20, "bb", nIndex, nPosition);
}

/*-----------------------------------------------------------------------------
	fp2psocket.cpp glue (the part the linker left in front of the file's range)
-----------------------------------------------------------------------------*/

// 0x111CF870  (ClientTcpLink_16.cpp calls it from OnPlayerList through this name; "name is a guess: clears a pending flag")
//   InterlockedExchange(&State->+0x1C, 0): FUDPSocketHelper::Unknown1C (zeroed by its constructor, set to 1 by the packet builder
//   that FP2PSocket_02.cpp describes: "+0x1C is exchanged with 1 and the packet is only built when it was 0").
void HuxleyP2PState_ClearPendingFlag(FHuxleyP2PSharedState* State)
{
	InterlockedExchange((volatile LONG*)((BYTE*)State + 0x1C), 0);
}

// 0x111CF8A0  FP2PSocket::StopRecvThread (declared in FP2PSocket_01.types.h; name ours): called by CloseSocket 0x111D2C40, 0x111D6580
//   and initSocket 0x111D8AB0. Clears the running flag (+0x14), then waits for each of the two receive threads (+0x0C, +0x10) without
//   timeout, closes the handle and forgets it.
void FP2PSocket::StopRecvThread()
{
	HANDLE hFirst = hThreadA;		// +0x0C (read before the flag is cleared, as the exe does)
	bThreadsRunning = 0;			// +0x14
	if (hFirst)
	{
		WaitForSingleObject(hFirst, INFINITE);
		CloseHandle(hThreadA);
		hThreadA = 0;
	}
	if (hThreadB)					// +0x10
	{
		WaitForSingleObject(hThreadB, INFINITE);
		CloseHandle(hThreadB);
		hThreadB = 0;
	}
}

// 0x111CF8F0  stores the host's relay endpoint (called by OnPeerAddrList-type handlers: sub_1112A720): HostPID +0x120, HostAddr
//   (as received) +0x128, HostPort (as received) +0x126. Declared by ClientTcpLink_12.types.h.
void P2PSocket_SetHostRelay(FSocket* Socket, INT nHostPID, INT nAddress, WORD wPort)
{
	FP2PSocket* pSocket = (FP2PSocket*)Socket;
	pSocket->HostPID = nHostPID;		// +0x120
	pSocket->HostAddr = nAddress;		// +0x128
	pSocket->HostPort = wPort;			// +0x126
}

// 0x111D0A50  FP2PSocketManager::SendRaw (name ours, declared in FP2PSocket_03.types.h): sendto of a prepared buffer with the
//   16-byte destination, under the send lock (+0x24 vtable / +0x28 CRITICAL_SECTION). Returns sendto()'s result.
INT P2PManager_SendRaw(FP2PSocketManager* Manager, const char* Buf, INT Len, const sockaddr* To)
{
	Manager->SendLock.Lock();
	INT Result = sendto(Manager->hSocket, Buf, Len, 0, To, 16);
	Manager->SendLock.Unlock();
	return Result;
}

// 0x111D0AA0  FP2PSocketManager::RecvRaw (name ours; no callers in the exe): recvfrom with a 16-byte address buffer. EXE QUIRK: it takes
//   the SEND lock (+0x28), the same one SendRaw uses, not the relay lock.
INT P2PManager_RecvRaw(FP2PSocketManager* Manager, char* Buf, INT Len, sockaddr* From)
{
	INT FromLen = 16;
	Manager->SendLock.Lock();
	INT Result = recvfrom(Manager->hSocket, Buf, Len, 0, From, &FromLen);
	Manager->SendLock.Unlock();
	return Result;
}

// 0x111D0B70 / 0x111D0B90  take / release the ping-list lock (FP2PPingManager::PingLock, CRITICAL_SECTION at +0x28 of the list object
//   = socket+0x50); names from ClientTcpLink_11.cpp. OwnerPingTime (0x111267E0) is the only caller of the first.
void HuxleyP2PSocket_LockPingList(void* pPingList)
{
	((FP2PPingManager*)pPingList)->PingLock.Lock();
}

void HuxleyP2PSocket_UnlockPingList(void* pPingList)
{
	((FP2PPingManager*)pPingList)->PingLock.Unlock();
}
