// ClientTcpLink_04.cpp - clienttcplink.cpp reconstruction, slice 04 (idx 426-471, 0x11111C70 - 0x111147C0).
// 32 of the 46 functions are server->client packet handlers (the dispatch table is filled by sub_11137070; the opcode
// of each is in the comment). Each reads its fields with HuxleyUnpack and calls the script event on the online
// subsystem (eventOnXxx = the generated ProcessEvent wrapper). The other 14 are generated (struct constructors,
// TArray instantiations, FItemInventory::Update) except the two members of the P2P shared-state holder at the end.
// All 14 non-handlers are listed in ClientTcpLink_04.NOTES.md.
//
// HuxleyUnpack (0x111C1510 -> 0x111C1320, MMOProtocol.cpp) format letters, read from its switch:
//   b BYTE  w WORD  d INT  f FLOAT  I 8 bytes  S copy a NUL-terminated string  s pointer to the string in the packet
//   m (ppData, nBytes): *ppData = pointer into the packet, skips nBytes (never NULL)  M (pDest, nBytes): memcpy
// It returns the pointer after the last field read.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "ClientTcpLink_04.types.h"

// ---- globals / helpers outside this slice (names are ours) ----
extern INT g_nGameGuardState;                                       // 0x12371EC8  set by op235, never read in this slice
void HuxleyOnOwnerStartPrepare();                                   // 0x111C1620  (no args) clears a pointer in the engine global 0x123DA1FC; purpose unknown
FHuxleyP2PSharedState* ConstructHuxleyP2PSharedState(void* Memory); // 0x111D2C20  base ctor 0x111D1CF0, then +0x5C and +0x60 = 0
void DestructHuxleyP2PSharedState(FHuxleyP2PSharedState* State);    // 0x111D4750

/*-----------------------------------------------------------------------------
	Battle zone room / simultaneous-play room (opcodes 134-154)
-----------------------------------------------------------------------------*/

// 0x11111C70 [server->client opcode 144]  "bd" = State (EBattleZoneRoomState), Timeout in ms
void OnUpdateBZRoomState(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byState = 0;
	INT  nTimeout = 0;
	HuxleyUnpack(byData, "bd", &byState, &nTimeout);
	GLog->Logf(TEXT("Received RoomState. (State:%d, Timeout:%d)"), byState, nTimeout);
	nTimeout /= 1000;	// the script gets seconds

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:4570
	pSubsystem->eventOnUpdateBZRoomState(byState, nTimeout);
}

// 0x11111D70 [server->client opcode 135]  "b" = Answer
void OnChangeRoomInfo(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer = 0;
	HuxleyUnpack(byData, "b", &byAnswer);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:4873
	pSubsystem->eventOnChangeRoomInfo(byAnswer);
}

// 0x11111E30 [server->client opcode 143]  "b" = Answer. Answer 0 (success) also starts the battle for everyone.
void OnOwnerStart(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer = 0;
	HuxleyUnpack(byData, "b", &byAnswer);

	if( byAnswer )
	{
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:4889
		pSubsystem->eventOnOwnerStart(byAnswer);
	}
	else
	{
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:4883 (checked, result unused)
		HuxleyOnOwnerStartPrepare();

		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:4884
		pSubsystem->eventOnOwnerStart(byAnswer);

		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:4885
		pSubsystem->eventOnStartBC();
	}
}

// 0x11112080 [server->client opcode 140]  "b" = Answer, then "d" = PlayerID only when Answer == 0.
// A reply about the local player becomes OnReady(answer); anyone else's becomes OnReadyBC(pid).
// The exe reads the selected player at subsystem +0x450 (header says m_SelectPlayer is at +0x4A8, see NOTES).
void OnReady(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer = 0;
	INT  nPlayerID = 0;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byAnswer);
	if( !byAnswer )
		HuxleyUnpack(byNext, "d", &nPlayerID);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:4920
	UHuxleyPlayerWrapper* pSelectPlayer = pSubsystem->m_SelectPlayer;
	if( pSelectPlayer && pSelectPlayer->m_stPlayer.nPID == nPlayerID )
	{
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:4923
		pSubsystem->eventOnReady(byAnswer);
	}
	else
	{
		pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:4927
		pSubsystem->eventOnReadyBC(nPlayerID);
	}
}

// 0x11112240 [server->client opcode 141]  "d" = PlayerID
void OnReadyCancelBC(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPlayerID = 0;
	HuxleyUnpack(byData, "d", &nPlayerID);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:4936
	pSubsystem->eventOnReadyCancelBC(nPlayerID);
}

// 0x11112300 [server->client opcode 142]  "db" = PlayerID, PlayerState
void OnSimulPlayerStateBusy(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT  nPlayerID = 0;
	BYTE byPlayerState = 0;
	HuxleyUnpack(byData, "db", &nPlayerID, &byPlayerState);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:4945
	pSubsystem->eventOnSimulPlayerStateBusy(nPlayerID, byPlayerState);
}

// 0x111123D0 [server->client opcode 134]  "b" = Answer, then "b" = SquadID unless Answer == 1
void OnChangeSpecies(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer = 0;
	BYTE bySquad = 0;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byAnswer);
	if( byAnswer != 1 )
		HuxleyUnpack(byNext, "b", &bySquad);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:4959
	pSubsystem->eventOnChangeSpecies(byAnswer, bySquad);
}

// 0x111124C0 [server->client opcode 138]  "bdb" = Species, PlayerID, SquadID
void OnChangeSpeciesBC(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE bySpecies = 0;
	INT  nPlayerID = 0;
	BYTE bySquad = 0;
	HuxleyUnpack(byData, "bdb", &bySpecies, &nPlayerID, &bySquad);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:4970
	pSubsystem->eventOnChangeSpeciesBC(nPlayerID, bySpecies, bySquad);
}

// 0x111125B0 [server->client opcode 148]  "b" = RoomID. The packet has no player id: the event always gets PlayerID 0.
void OnLeavePlayerBC(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byRoomID = 0;
	HuxleyUnpack(byData, "b", &byRoomID);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5060
	pSubsystem->eventOnLeavePlayerBC(byRoomID, 0);
}

// 0x11112680 [server->client opcode 150]  "db" = PlayerID, State
void OnChangePlayerStateBC(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT  nPlayerID = 0;
	BYTE byState = 0;
	HuxleyUnpack(byData, "db", &nPlayerID, &byState);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5070
	pSubsystem->eventOnChangePlayerStateBC(nPlayerID, byState);
}

// 0x11112750 [server->client opcode 152]  "b" = Answer
void OnChangeSquad(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer = 0;
	HuxleyUnpack(byData, "b", &byAnswer);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5080
	pSubsystem->eventOnChangeSquad(byAnswer);
}

// 0x11112810 [server->client opcode 154]  no fields
void OnKickOut(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5085
	pSubsystem->eventOnKickOut();
}

// 0x111128A0 [server->client opcode 153]  "db" = PlayerID, SquadID (a byte on the wire)
void OnChangeSquadBC(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT  nPlayerID = 0;
	BYTE bySquad = 0;
	HuxleyUnpack(byData, "db", &nPlayerID, &bySquad);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5123
	pSubsystem->eventOnChangeSquadBC(nPlayerID, bySquad);
}

// 0x11112970 [server->client opcode 149]  "bb" = RoomID, GameState
void OnChangeGameStateBC(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byRoomID = 0;
	BYTE byGameState = 0;
	HuxleyUnpack(byData, "bb", &byRoomID, &byGameState);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5132
	pSubsystem->eventOnChangeGameStateBC(byRoomID, byGameState);
}

/*-----------------------------------------------------------------------------
	Auction (opcodes 165-169)
-----------------------------------------------------------------------------*/

// 0x11112A40 [server->client opcode 165]  "b" = Answer
void OnAuctionRegisterCancel(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer = 0;
	HuxleyUnpack(byData, "b", &byAnswer);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5274
	pSubsystem->eventOnAuctionRegisterCancel(byAnswer);
}

// 0x11112AF0 [server->client opcode 166]  "b" = Answer, then "d" = item index when Answer == 0. The index is read
// into a local and thrown away; the event gets only the answer.
void OnAuctionBid(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	INT  nItemIndex;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byAnswer);
	if( !byAnswer )
		HuxleyUnpack(byNext, "d", &nItemIndex);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5290
	pSubsystem->eventOnAuctionBid(byAnswer);
}

// 0x11112BC0 [server->client opcode 168]  "b" = Result, then "d" = item index when Result is 0 (success) or 11
void OnAuctionBidTimeout(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byResult);
	INT  nItemIndex = 0;
	if( !byResult || byResult == 11 )
		HuxleyUnpack(byNext, "d", &nItemIndex);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5306
	pSubsystem->eventOnAuctionBidTimeout(byResult, nItemIndex);
}

// 0x11112CB0 [server->client opcode 169]  "b" = Result, then "d" = item index. Anything but Result 0 is ignored
// completely (no event).
void OnAuctionSold(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	INT  nItemIndex;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byResult);
	if( !byResult )
	{
		HuxleyUnpack(byNext, "d", &nItemIndex);

		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:5322
		pSubsystem->eventOnAuctionSold(byResult, nItemIndex);	// 0x1110AAD0
	}
}

/*-----------------------------------------------------------------------------
	Shop price rates, city, undo-sell list (opcodes 27, 28, 195-197)
-----------------------------------------------------------------------------*/

// 0x11112D60 [server->client opcode 27]  "ffffffff" = Sapi buy/sell, Alter buy/sell, Sapi repair, Alter repair,
// Sapi tune-up, Alter tune-up (the exe's pointer order is buy/sell x2, then repair x2, then tune-up x2)
void OnPriceRate(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FLOAT fSapiBuy, fSapiSell, fAlterBuy, fAlterSell, fSapiRepair, fAlterRepair, fSapiTuneUp, fAlterTuneUp;
	HuxleyUnpack(byData, "ffffffff", &fSapiBuy, &fSapiSell, &fAlterBuy, &fAlterSell,
		&fSapiRepair, &fAlterRepair, &fSapiTuneUp, &fAlterTuneUp);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5851
	pSubsystem->eventOnPriceRate(fSapiBuy, fSapiSell, fAlterBuy, fAlterSell, fSapiRepair, fAlterRepair, fSapiTuneUp, fAlterTuneUp);

	GLog->Logf(TEXT("ProcPriceRate (SapiBuy:%f, SapiSell:%f, AlterBuy:%f, AlterSell:%f)"), (DOUBLE)fSapiBuy, (DOUBLE)fSapiSell, (DOUBLE)fAlterBuy, (DOUBLE)fAlterSell);
	GLog->Logf(TEXT("ProcRepairRate (Sapi:%f, Alter:%f)"), (DOUBLE)fSapiRepair, (DOUBLE)fAlterRepair);
	GLog->Logf(TEXT("ProcTuneUpRate (Sapi:%f, Alter:%f)"), (DOUBLE)fSapiTuneUp, (DOUBLE)fAlterTuneUp);
}

// 0x11112F20 [server->client opcode 28]  no fields
void OnCityCompulsionReturn(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5861
	pSubsystem->eventOnCityCompulsionReturn();
}

// 0x11112FB0 [server->client opcode 195]  "bdwd" = Serial, ItemIndex, Count, Price
void OnUndoItemInsert(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE bySerial;
	INT  nItemIndex;
	WORD wCount;
	INT  nPrice;
	HuxleyUnpack(byData, "bdwd", &bySerial, &nItemIndex, &wCount, &nPrice);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5873
	pSubsystem->eventOnUndoItemInsert(bySerial, nItemIndex, wCount, nPrice);	// 0x1110AE40
}

// 0x11113060 [server->client opcode 196]  "b" = Serial
void OnUndoItemRemove(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE bySerial;
	HuxleyUnpack(byData, "b", &bySerial);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5882
	pSubsystem->eventOnUndoItemRemove(bySerial);
}

// 0x11113120 [server->client opcode 197]  "b" = Answer
void OnUndoItem(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	HuxleyUnpack(byData, "b", &byAnswer);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:5891
	pSubsystem->eventOnUndoItem(byAnswer);
}

/*-----------------------------------------------------------------------------
	Battle records (opcode 223)
-----------------------------------------------------------------------------*/

// 0x111131E0 [server->client opcode 223]  "bbw" = Sheet, Result, Bytes; the record follows as raw bytes.
// Result 1 = failure (log only). Sheet 1 FSummaryBattleRecord (76), 2 FAdditionBattleRecord (144),
// 3 FLocalBattleFieldRecord (84), 4 FBattleFieldRecord (36). The record is copied only when Bytes equals the exact
// struct size; otherwise the event still fires with an all-zero record.
void OnCharBattleRecord(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byRecordSheet = 0;
	BYTE byResult = 0;
	WORD wBytes = 0;
	BYTE* byRecord = HuxleyUnpack(byData, "bbw", &byRecordSheet, &byResult, &wBytes);

	if( byResult == 1 )
	{
		GLog->Logf(TEXT("ProcCharBattleRecord. Failed( Sheet:%d, Result:%d, Bytes:%d)"), byRecordSheet, byResult, wBytes);
		return;
	}

	switch( byRecordSheet )
	{
	case 1:
		{
			FSummaryBattleRecord Record;
			appMemzero(&Record, sizeof(Record));
			GLog->Logf(TEXT("ProcCharBattleRecord( FSummaryBattleRecord, Sheet:%d, Result:%d, Server:%d, sizeof:%d)"), byRecordSheet, byResult, wBytes, (INT)sizeof(FSummaryBattleRecord));
			if( wBytes == sizeof(FSummaryBattleRecord) )
				HuxleyUnpack(byRecord, "M", &Record, (INT)sizeof(FSummaryBattleRecord));
			UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:6377
			pSubsystem->eventOnReceivedSummaryBattleRecord(byResult, Record);	// 0x1110A720
		}
		break;
	case 2:
		{
			FAdditionBattleRecord Record;
			appMemzero(&Record, sizeof(Record));
			GLog->Logf(TEXT("ProcCharBattleRecord( FAdditionBattleRecord, Sheet:%d, Result:%d, Server:%d, sizeof:%d)"), byRecordSheet, byResult, wBytes, (INT)sizeof(FAdditionBattleRecord));
			if( wBytes == sizeof(FAdditionBattleRecord) )
				HuxleyUnpack(byRecord, "M", &Record, (INT)sizeof(FAdditionBattleRecord));
			UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:6391
			pSubsystem->eventOnReceivedAdditionBattleRecord(byResult, Record);	// 0x1110A6C0
		}
		break;
	case 3:
		{
			FLocalBattleFieldRecord Record;
			appMemzero(&Record, sizeof(Record));
			GLog->Logf(TEXT("ProcCharBattleRecord( FLocalBattleFieldRecord, Sheet:%d, Result:%d, Server:%d, sizeof:%d)"), byRecordSheet, byResult, wBytes, (INT)sizeof(FLocalBattleFieldRecord));
			if( wBytes == sizeof(FLocalBattleFieldRecord) )
				HuxleyUnpack(byRecord, "M", &Record, (INT)sizeof(FLocalBattleFieldRecord));
			UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:6405
			pSubsystem->eventOnReceivedLocalBattleFieldRecord(byResult, Record);	// 0x1110A660
		}
		break;
	case 4:
		{
			FBattleFieldRecord Record;
			appMemzero(&Record, sizeof(Record));
			GLog->Logf(TEXT("ProcCharBattleRecord( FBattleFieldRecord, Sheet:%d, Result:%d, Server:%d, sizeof:%d)"), byRecordSheet, byResult, wBytes, (INT)sizeof(FBattleFieldRecord));
			if( wBytes == sizeof(FBattleFieldRecord) )
				HuxleyUnpack(byRecord, "M", &Record, (INT)sizeof(FBattleFieldRecord));
			UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
			check(pSubsystem);	// ClientTcpLink.cpp:6419
			pSubsystem->eventOnReceivedBattleFieldRecord(byResult, Record);	// 0x1110A600
		}
		break;
	default:
		GLog->Logf(TEXT("ProcCharBattleRecord. Unknown BattleRecordSheet( %d) Result( %d) Bytes( %d)"), byRecordSheet, byResult, wBytes);
		break;
	}
}

/*-----------------------------------------------------------------------------
	Simultaneous-play room, city warp (opcodes 225, 226)
-----------------------------------------------------------------------------*/

// 0x11113630 [server->client opcode 225]  "bd" = MsgType, LeftTime
void OnSimulRoomMsg(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byMsgType;
	INT  nLeftTime;
	HuxleyUnpack(byData, "bd", &byMsgType, &nLeftTime);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6435
	pSubsystem->eventOnSimulRoomMsg(byMsgType, nLeftTime);
}

// 0x11113700 [server->client opcode 226]  "b" = Answer
void OnCityWarp(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	HuxleyUnpack(byData, "b", &byAnswer);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6444
	pSubsystem->eventOnCityWarp(byAnswer);
}

/*-----------------------------------------------------------------------------
	Timed items and personal buffs (opcodes 230, 232, 234, 237)
-----------------------------------------------------------------------------*/

// 0x111137C0 [server->client opcode 230]  "d" = ServerTime (unix seconds). Expires the selected player's durative
// items (UHuxleyPlayerWrapper::UpdateListOfDurativeItem, 0x11171630). The exe reads the player at subsystem +0x450
// and does not null-check it.
void OnUpdateListOfDurativeItem(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nServerTime = 0;
	HuxleyUnpack(byData, "d", &nServerTime);
	if( nServerTime <= 0 )
	{
		GLog->Logf(TEXT("%s ProcUpdateListOfDurativeItem::ServerTime is zero!!!"), appTimestamp());
	}
	else
	{
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:6709
		pSubsystem->m_SelectPlayer->UpdateListOfDurativeItem(nServerTime);
	}
}

// 0x11113880 [server->client opcode 232]  "d" = ServerTime (unix seconds)
void OnUpdateListOfPersonalBuffs(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nServerTime = 0;
	HuxleyUnpack(byData, "d", &nServerTime);
	if( nServerTime <= 0 )
	{
		GLog->Logf(TEXT("%s ProcUpdateListOfPersonalBuffs::ServerTime is zero!!!"), appTimestamp());
	}
	else
	{
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:6757
		pSubsystem->eventOnUpdateListOfPersonalBuffs(nServerTime);
	}
}

// 0x11113970 [server->client opcode 234]  "b" = Action (ENUM_BUFF_RESULT_CODE). Codes 0-4 and 9 are plain results
// (OnPersonalBuffResult). Codes 5 added, 6 deleted, 7 incremented, 8 decremented carry a 12-byte FPersonalBuff
// ("m" = pointer into the packet) and call the matching script event. Any other code: nothing happens.
void OnPersonalBuffResult(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAction = 0;
	BYTE* byNext = HuxleyUnpack(byData, "b", &byAction);
	if( byAction <= 4 || byAction == 9 )
	{
		UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
		check(pSubsystem);	// ClientTcpLink.cpp:6812
		pSubsystem->eventOnPersonalBuffResult(byAction);
	}
	else
	{
		FPersonalBuff* pBuff = NULL;
		HuxleyUnpack(byNext, "m", &pBuff, (INT)sizeof(FPersonalBuff));
		if( pBuff )	// "m" never yields NULL, so the else branch is unreachable in practice
		{
			switch( byAction )
			{
			case 5:
				{
					UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
					check(pSubsystem);	// ClientTcpLink.cpp:6828
					FPersonalBuff Buff(*pBuff);	// 0x11109620 = FPersonalBuff copy
					pSubsystem->eventOnAddPersonalBuff(Buff);	// 0x1110A550
				}
				break;
			case 6:
				{
					UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
					check(pSubsystem);	// ClientTcpLink.cpp:6831
					FPersonalBuff Buff(*pBuff);
					pSubsystem->eventOnDeletePersonalBuff(Buff);	// 0x1110A4E0
				}
				break;
			case 7:
				{
					UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
					check(pSubsystem);	// ClientTcpLink.cpp:6834
					FPersonalBuff Buff(*pBuff);
					pSubsystem->eventOnIncrementPersonalBuff(Buff);	// 0x1110A430
				}
				break;
			case 8:
				{
					UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
					check(pSubsystem);	// ClientTcpLink.cpp:6837
					FPersonalBuff Buff(*pBuff);
					pSubsystem->eventOnDecrementPersonalBuff(Buff);	// 0x1110A3C0
				}
				break;
			default:
				return;
			}
		}
		else
		{
			GLog->Logf(TEXT("%s ProcPersonalBuffs::PersonalBuff is empty. AddAction:%d"), appTimestamp(), byAction);
		}
	}
}

// 0x11113CA0 [server->client opcode 237]  "b" = Result (ENUM_DRINK_RESULT_CODE)
void OnBuyDrink(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult = 0;
	HuxleyUnpack(byData, "b", &byResult);

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);	// ClientTcpLink.cpp:6849
	pSubsystem->eventOnBuyDrink(byResult);
}

/*-----------------------------------------------------------------------------
	GameGuard state, ping list (opcodes 235, 236)
-----------------------------------------------------------------------------*/

// 0x11113D60 [server->client opcode 235]  "b" = GameGuard state; stored in the global at 0x12371EC8
void OnGameGuardState(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byState = 0;
	HuxleyUnpack(byData, "b", &byState);
	g_nGameGuardState = byState;
	GLog->Logf(TEXT("%s GameGuard state has been changed to %d."), appTimestamp(), (INT)byState);
}

// 0x11113DB0 [server->client opcode 236]  "w" = Count, then Count entries of 3 bytes {WORD Key, BYTE PingGrade}
// ("m" = pointer into the packet). One OnUpdatePingTime per entry.
void OnUpdatePingTime(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	WORD wCount = 0;
	BYTE* byNext = HuxleyUnpack(byData, "w", &wCount);
	if( wCount )
	{
		BYTE* byEntries = NULL;
		HuxleyUnpack(byNext, "m", &byEntries, 3 * (INT)wCount);
		if( byEntries )	// "m" never yields NULL, so the else branch is unreachable in practice
		{
			for( WORD wIndex = 0; wIndex < wCount; ++wIndex )
			{
				WORD wKey = *(WORD*)(byEntries + 3 * wIndex);
				BYTE byPingGrade = byEntries[3 * wIndex + 2];
				GLog->Logf(TEXT("AddPingEntry( Key:%d, PingGrade:%d)"), (INT)wKey, (INT)byPingGrade);

				UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
				check(pSubsystem);	// ClientTcpLink.cpp:6879
				pSubsystem->eventOnUpdatePingTime(wKey, byPingGrade);
			}
		}
		else
		{
			GLog->Logf(TEXT("Invalid SimulRoomPingList packet. Num:%d"), (INT)wCount);
		}
	}
}

/*-----------------------------------------------------------------------------
	FHuxleyP2PStateHolder - the locked lazy holder behind GetHuxleyP2PSharedState (0x11121C30)
-----------------------------------------------------------------------------*/

// 0x11114180  double-checked lazy creation of the shared P2P state under the holder's critical section
FHuxleyP2PSharedState* FHuxleyP2PStateHolder::GetOrCreateState()
{
	if( !State )
	{
		if( !TryEnterCriticalSection(&CriticalSection) )
			EnterCriticalSection(&CriticalSection);
		if( !State )
		{
			void* Memory = appMalloc(100, 8);
			State = Memory ? ConstructHuxleyP2PSharedState(Memory) : NULL;
		}
		LeaveCriticalSection(&CriticalSection);	// the exe does this through the scope-lock destructor 0x10901950
	}
	return State;
}

// 0x11114100  destroys the state (0x111D4750, then GMalloc free), then the critical section
FHuxleyP2PStateHolder::~FHuxleyP2PStateHolder()
{
	if( State )
	{
		DestructHuxleyP2PSharedState(State);
		appFree(State);
		State = NULL;
	}
	// vtable becomes FCriticalSection's, DeleteCriticalSection, then FSynchronize's (compiler-generated chain)
	DeleteCriticalSection(&CriticalSection);
}
