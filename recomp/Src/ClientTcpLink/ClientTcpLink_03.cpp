// ClientTcpLink slice 03 (idx 373-425, 0x1110EE40-0x11111C70 -> clienttcplink.c lines 4250-6015).
// Server -> client packet handlers, one per opcode, in the order the exe lays them out: account/character (opcodes 4-24,
// 117), battle (29/30/34), quest (37-61, 63), inventory/economy (64-68, 80, 90-95), vehicle (174/175), transport
// (118/119), parameter/license, BRT zone info (151). Four unreferenced BRT/inventory handlers (no dispatch-table entry)
// are at the end of their groups.
//
// Every handler has the exe's signature (CClientTcpLink*, BYTE* byData, BYTE* byEnd), reads its fields with
// HuxleyUnpack (format letters in NOTES) and then calls an event on the online subsystem. The `eventOnXxx` call is the
// generated UHuxleySubsystem wrapper (FindFunctionChecked + ProcessEvent of the packed parms), so it is called, not rebuilt.
// Each handler starts with `check(pSubsystem)` in the exe (ClientTcpLink.cpp, line numbers in the comments).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"

// UGameEngine::GetOnlineSubsystem() returns the UOnlineSubsystem; in Huxley it is always the UHuxleySubsystem.
static FORCEINLINE UHuxleySubsystem* GetHuxleySubsystem()
{
	return (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
}

// Exe offsets of two UHuxleySubsystem members read by raw offset in this slice (see NOTES, header problem 1: the header
// comment says +0x4A8 / +0x4AC, the exe uses +0x450 / +0x454 in OnEvent and OnBuyItem).
#define HX_SUBSYSTEM_SELECTPLAYER_OFFSET   0x450   // UHuxleyPlayerWrapper* m_SelectPlayer   (header: +0x4A8)
#define HX_SUBSYSTEM_ITEMTRANSACTION_OFFSET 0x454  // UHuxleyItemTransaction* m_ItemTransaction (header: +0x4AC)

// 0x1119D180 (huxleyengine.cpp): thiscall on GEngine. Stores the 16-byte key in a global (dword_123EEA48..54), calls
// UHuxleySubsystem::SetMMOState(MMOState), formats ServerIP as dotted text and runs the console command
// "START <ip>?seamless". Declared as a free function until the huxleyengine.cpp slice names it (see .decls).
extern void HuxleyEngine_ConnectToServer(UEngine* Engine, BYTE MMOState, DWORD ServerIP, const INT* Key16);   // 0x1119D180

// ---------------------------------------------------------------------------------------------------------------------
// Account / character / world
// ---------------------------------------------------------------------------------------------------------------------

// 0x1110EE40  opcode 4  "dbddd"  (server ActiveEvent: agrees)
void OnActiveEvent(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nEvent;
	BYTE bActive;
	INT nParameter;
	INT nValue1;
	INT nValue2;
	HuxleyUnpack(byData, "dbddd", &nEvent, &bActive, &nParameter, &nValue1, &nValue2);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // .\Src\ClientTcpLink.cpp line 1017
	pSubsystem->eventOnActiveEvent(nEvent, bActive, nParameter, nValue1, nValue2);
}

// 0x1110EF00  opcode 6  "b"  (server NewMember: agrees)
void OnNewMember(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	HuxleyUnpack(byData, "b", &byAnswer);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1047
	pSubsystem->eventOnNewMember(byAnswer);
}

// 0x1110EFC0  opcode 13  "b", then only when the answer is 0 "dbb"  (server DeletePlayer: agrees)
void OnDeletePlayer(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	BYTE* byRest = HuxleyUnpack(byData, "b", &byAnswer);

	INT nPID = 0;
	BYTE byDelFlag = 0;
	BYTE byDelRemain = 0;
	if (byAnswer == 0)
	{
		HuxleyUnpack(byRest, "dbb", &nPID, &byDelFlag, &byDelRemain);
	}

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1436
	pSubsystem->eventOnDeletePlayer(byAnswer, nPID, byDelFlag, (FLOAT)byDelRemain);
}

// 0x1110F0A0  opcode 14  "bd"  (server RestorePlayer: agrees)
void OnRestorePlayer(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	INT nPID;
	HuxleyUnpack(byData, "bd", &byAnswer, &nPID);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1445
	pSubsystem->eventOnRestorePlayer(byAnswer, nPID);
}

// 0x1110F170  opcode 15  "d"  (server SelectPlayer: agrees)
void OnSelectPlayer(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	HuxleyUnpack(byData, "d", &nPID);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1457
	pSubsystem->eventOnSelectPlayer(nPID);
}

// 0x1110F230  opcode 21  "d"  (server DelPlayer: agrees)
void OnDelPlayer(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	HuxleyUnpack(byData, "d", &nPID);
	debugf(TEXT("ProcDelPlayer PID(%i) "), nPID);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1543
	pSubsystem->eventOnDelPlayer(nPID);
}

// 0x1110F300  opcode 22  "dfffw"  (server MoveInput: agrees, short Yaw is read back as an unsigned 16-bit value)
void OnMoveInput(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	FLOAT fX;
	FLOAT fY;
	FLOAT fZ;
	WORD wYaw;
	HuxleyUnpack(byData, "dfffw", &nPID, &fX, &fY, &fZ, &wYaw);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1556
	pSubsystem->eventOnMoveInput(nPID, fX, fY, fZ, (INT)wYaw);
}

// 0x1110F400  opcode 23  "fffw"  (server MoveInputForce: agrees)
void OnMoveInputForce(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	FLOAT fX;
	FLOAT fY;
	FLOAT fZ;
	WORD wYaw;
	HuxleyUnpack(byData, "fffw", &fX, &fY, &fZ, &wYaw);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1568
	pSubsystem->eventOnMoveInputForce(fX, fY, fZ, (INT)wYaw);
}

// 0x1110F4F0  opcode 24  "db"  (server MoveEvent: agrees)
void OnMoveEvent(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	BYTE byEvent;
	HuxleyUnpack(byData, "db", &nPID, &byEvent);
	debugf(TEXT("ProcMoveEvent PID(%i) "), nPID);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1578
	pSubsystem->eventOnMoveEvent(nPID, byEvent);
}

// 0x1110F5D0  opcode 117  "dbd"  (server WorldEvent: agrees)
// Events about the selected player itself go to OnSelfEvent(event, value); everyone else's go to OnEvent(pid, event)
// and the value is dropped.
void OnEvent(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	BYTE byEvent;
	INT nValue;
	HuxleyUnpack(byData, "dbd", &nPID, &byEvent, &nValue);
	debugf(TEXT("ProcEvent PID(%i) Event(%i) Value(%i)"), nPID, (INT)byEvent, nValue);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1589
	// 64BIT: pointer member read by raw exe offset (header problem 1 in NOTES)
	UHuxleyPlayerWrapper* pSelectPlayer = *(UHuxleyPlayerWrapper**)((BYTE*)pSubsystem + HX_SUBSYSTEM_SELECTPLAYER_OFFSET);
	if (pSelectPlayer != NULL && pSelectPlayer->m_stPlayer.nPID == nPID)
	{
		pSubsystem = GetHuxleySubsystem();
		check(pSubsystem); // line 1592
		pSubsystem->eventOnSelfEvent(byEvent, nValue);
	}
	else
	{
		pSubsystem = GetHuxleySubsystem();
		check(pSubsystem); // line 1596
		pSubsystem->eventOnEvent(nPID, byEvent);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Battle
// ---------------------------------------------------------------------------------------------------------------------

// 0x1110F7A0  opcode 29  "bbb"  (server BattleReserve: agrees)
// The first byte (axis) is sign-extended by the exe (movsx), the other two are zero-extended.
void OnBattleReserve(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	SBYTE sbAxis;
	BYTE byReserve;
	BYTE byAnswer;
	HuxleyUnpack(byData, "bbb", &sbAxis, &byReserve, &byAnswer);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1626
	pSubsystem->eventOnBattleReserve((INT)sbAxis, byReserve, byAnswer);
}

// 0x1110F840  opcode 30  "bb"  (server BattleInvite: agrees; axis sign-extended as above)
void OnBattleInvite(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	SBYTE sbAxis;
	BYTE byArea;
	HuxleyUnpack(byData, "bb", &sbAxis, &byArea);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1636
	pSubsystem->eventOnBattleInvite((INT)sbAxis, byArea);
}

// 0x1110F910  opcode 34  "bbb"  (server BattleOccupation: agrees)
void OnBattleOccupation(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byServer;
	BYTE byFromSpecies;
	BYTE byToSpecies;
	HuxleyUnpack(byData, "bbb", &byServer, &byFromSpecies, &byToSpecies);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1760
	pSubsystem->eventOnBattleOccupation(byServer, byFromSpecies, byToSpecies);
}

// ---------------------------------------------------------------------------------------------------------------------
// Quest
// ---------------------------------------------------------------------------------------------------------------------

// 0x1110F9E0  opcode 40  "ddb"  (server QuestCheck: agrees)
void OnQuestCheck(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	INT nIndex;
	BYTE byAnswer;
	HuxleyUnpack(byData, "ddb", &nPID, &nIndex, &byAnswer);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1783
	pSubsystem->eventOnQuestCheck(nPID, nIndex, byAnswer);
}

// 0x1110FAB0  opcode 41  "ddb"  (server QuestDecision: agrees)
void OnQuestDecision(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	INT nQuestIndex;
	BYTE byDifficultyLevel = 0;
	HuxleyUnpack(byData, "ddb", &nPID, &nQuestIndex, &byDifficultyLevel);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1793
	pSubsystem->eventOnQuestDecision(nPID, nQuestIndex, byDifficultyLevel);
}

// 0x1110FB90  opcode 37  "bd"  (server QuestAcquire: agrees)
void OnQuestAcquire(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	INT nIndex;
	HuxleyUnpack(byData, "bd", &byAnswer, &nIndex);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1886
	pSubsystem->eventOnQuestAcquire(byAnswer, nIndex);
}

// 0x1110FC50  opcode 53  "db"  (server QuestCanStart: agrees)
void OnQuestCanStart(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nQuestIndex;
	BYTE byCanStart;
	HuxleyUnpack(byData, "db", &nQuestIndex, &byCanStart);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1895
	pSubsystem->eventOnQuestCanStart(nQuestIndex, byCanStart);
}

// 0x1110FD10  opcode 54  "ddb"  (server QuestStart: DIFFERS, see NOTES finding 1)
// The exe hands HuxleyUnpack the addresses (Buf + 1), (Buf + 0) and &nQuestIndex for the three fields, so the second
// 4-byte read overwrites the low three bytes of the first (a retail bug, kept as is):
//   wire d#1 (server Pid)        -> Buf[1..4], then bytes 1..3 are overwritten by d#2
//   wire d#2 (server QuestIndex) -> Buf[0..3]
//   wire b   (server Answer)     -> nQuestIndex (low byte; the other three bytes are uninitialised stack in the exe)
// and the event gets nPID = *(INT*)(Buf + 1), nAnswer = Buf[0] (= low byte of the server's QuestIndex).
void OnQuestStart(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE Buf[5];
	INT nQuestIndex = 0; // the exe leaves bytes 1..3 uninitialised
	appMemzero(Buf, sizeof(Buf));
	HuxleyUnpack(byData, "ddb", Buf + 1, Buf, &nQuestIndex);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 1905
	pSubsystem->eventOnQuestStart(*(INT*)(Buf + 1), (INT)Buf[0], nQuestIndex);
}

// 0x1110FDE0  opcode 43  "b", then only when the answer is 0 "db"  (server QuestEnter: agrees)
// Position defaults to -1 and is a signed byte (SHIBYTE) when widened for the event.
void OnQuestEnter(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	INT nQuestIndex = 0;
	SBYTE sbPosition = -1;
	BYTE* byRest = HuxleyUnpack(byData, "b", &byAnswer);
	if (byAnswer == 0)
	{
		HuxleyUnpack(byRest, "db", &nQuestIndex, &sbPosition);
	}
	debugf(TEXT("ProcQuestEnter( Answer:%d, QuestIndex:%d, Position:%d )"), (INT)byAnswer, nQuestIndex, (INT)sbPosition);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2183
	pSubsystem->eventOnQuestEnter(byAnswer, nQuestIndex, (INT)sbPosition);
}

// 0x1110FF00  opcode 52  "b", then when the answer is 0 "dm" (IP + a 16-byte block, not copied)  (server QuestJoin: agrees)
// A non-zero answer is forwarded to the script as an error. Answer 0 connects to the dedicated quest server: the engine
// routine switches to MMO_STATE_QUEST and issues "START <ip>?seamless" (0x1119D180).
void OnQuestJoin(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	BYTE* byRest = HuxleyUnpack(byData, "b", &byAnswer);
	if (byAnswer != 0)
	{
		UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
		check(pSubsystem); // line 2210
		pSubsystem->eventOnQuestJoin(byAnswer);
	}
	else
	{
		INT nServerIP;
		INT* pKey16;
		HuxleyUnpack(byRest, "dm", &nServerIP, &pKey16, (INT)16);
		HuxleyEngine_ConnectToServer(GEngine, MMO_STATE_QUEST, (DWORD)nServerIP, pKey16);
	}
}

// 0x1110FFF0  opcode 44  "dd"  (server QuestEnterRequestNotice: agrees)
void OnQuestEnterRequest(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nKey;
	INT nQuestIndex;
	HuxleyUnpack(byData, "dd", &nKey, &nQuestIndex);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2220
	pSubsystem->eventOnQuestEnterRequest(nKey, nQuestIndex);
}

// 0x111100B0  opcode 46  "ddb"  (server QuestShare: agrees)
void OnQuestShare(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	INT nIndex;
	BYTE byAnswer;
	HuxleyUnpack(byData, "ddb", &nPID, &nIndex, &byAnswer);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2237
	pSubsystem->eventOnQuestShare(nPID, nIndex, byAnswer);
}

// 0x11110180  opcode 47  "dd"  (server QuestShareRequest: agrees)
void OnQuestShareRequest(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	INT nIndex;
	HuxleyUnpack(byData, "dd", &nPID, &nIndex);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2246
	pSubsystem->eventOnQuestShareRequest(nPID, nIndex);
}

// 0x11110240  NOT registered in the dispatch table (no references). IDB: sub_11110240.
// "b", then when the answer is 0 or 29 "dd" (read and discarded), then OnUpdateInventoryViews() with no parameters.
// Looks like a copy of OnInsertDropItem_Quest whose event call was replaced.
void OnUpdateInventoryViewsLegacy(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	INT nItemIndex = 0;
	INT nNum = 0;
	BYTE* byRest = HuxleyUnpack(byData, "b", &byAnswer);
	if (byAnswer == 0 || byAnswer == 29)
	{
		HuxleyUnpack(byRest, "dd", &nItemIndex, &nNum);
	}

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2261
	pSubsystem->eventOnUpdateInventoryViews();
}

// 0x11110320  opcode 50  "b", then when the answer is 0 or 29 "dd"  (server InsertDropItemQuest: agrees)
void OnInsertDropItem_Quest(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	INT nItemIndex = 0;
	INT nNum = 0;
	BYTE* byRest = HuxleyUnpack(byData, "b", &byResult);
	if (byResult == 0 || byResult == 29)
	{
		HuxleyUnpack(byRest, "dd", &nItemIndex, &nNum);
	}

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2276
	pSubsystem->eventOnInsertDropItem_Quest(byResult, nItemIndex, nNum);
}

// 0x11110420  opcode 48  "bd"  (server QuestRetire: agrees)
void OnQuestRetire(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	INT nIndex;
	HuxleyUnpack(byData, "bd", &byAnswer, &nIndex);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2312
	pSubsystem->eventOnQuestRetire(byAnswer, nIndex);
}

// 0x111104E0  opcode 56  "bdbbb"  (server QuestProgressAnswer opcode 56: agrees)
void OnQuestListenRallyPoint(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	INT nIndex;
	BYTE byRP;
	BYTE byMaxRP;
	BYTE byComplete;
	HuxleyUnpack(byData, "bdbbb", &byAnswer, &nIndex, &byRP, &byMaxRP, &byComplete);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2329
	pSubsystem->eventOnQuestListenRallyPoint(byAnswer, nIndex, byRP, byMaxRP, byComplete);
}

// 0x111105A0  opcode 58  "bdbbb"  (server QuestProgressAnswer opcode 58: agrees)
void OnQuestListenObjectiveComplete(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	INT nIndex;
	BYTE byObjective;
	BYTE byCount;
	BYTE byVisible;
	HuxleyUnpack(byData, "bdbbb", &byAnswer, &nIndex, &byObjective, &byCount, &byVisible);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2341
	pSubsystem->eventOnQuestListenObjectiveComplete(byAnswer, nIndex, byObjective, byCount, byVisible);
}

// 0x11110660  opcode 49  "bd"  (server QuestComplete opcode 49: agrees)
// The IDB calls this OnInsertDropItem_AtOnce_Quest_0, but it fires the script event OnQuestComplete(answer, index); the
// real OnInsertDropItem_AtOnce_Quest is opcode 51 (another slice).
void OnInsertDropItem_AtOnce_Quest_0(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	INT nIndex;
	HuxleyUnpack(byData, "bd", &byAnswer, &nIndex);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2350
	pSubsystem->eventOnQuestComplete(byAnswer, nIndex);
}

// 0x11110720  opcode 59  "db" + "M"  (server QuestListenDropItem opcode 59: agrees)
// Wire: PID, count (byte), then count x {item index, number} as 8-byte records copied into a 200-INT stack array
// (the exe does not clamp the count: more than 100 records overflow the stack). One OnQuestListenDropItem event per record.
void OnQuestListenDropItem(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	BYTE byNum;
	INT Drops[200];
	BYTE* byRest = HuxleyUnpack(byData, "db", &nPID, &byNum);
	debugf(TEXT("ProcQuestListenGetDropItem Num(%d)"), (INT)byNum);
	HuxleyUnpack(byRest, "M", Drops, (INT)(8 * byNum));

	for (INT DropIndex = 0; DropIndex < (INT)byNum; DropIndex++)
	{
		debugf(TEXT("ProcQuestListenGetDropItem Index(%d) Num(%d) PID(%d)"), Drops[2 * DropIndex], Drops[2 * DropIndex + 1], nPID);

		UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
		check(pSubsystem); // line 2369
		pSubsystem->eventOnQuestListenDropItem(Drops[2 * DropIndex], Drops[2 * DropIndex + 1], nPID);
	}
}

// 0x11110870  opcode 60  "db" + "M"  (server QuestListenDropItem opcode 60: agrees; same layout and overflow as above)
void OnQuestListenDropItem_Group(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	BYTE byNum;
	INT Drops[200];
	BYTE* byRest = HuxleyUnpack(byData, "db", &nPID, &byNum);
	debugf(TEXT("ProcQuestListenGetDropItem_Group Num(%d) PID(%d)"), (INT)byNum, nPID);
	HuxleyUnpack(byRest, "M", Drops, (INT)(8 * byNum));

	for (INT DropIndex = 0; DropIndex < (INT)byNum; DropIndex++)
	{
		debugf(TEXT("ProcQuestListenGetDropItem_Group Index(%d) Num(%d) PID(%d)"), Drops[2 * DropIndex], Drops[2 * DropIndex + 1], nPID);

		UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
		check(pSubsystem); // line 2389
		pSubsystem->eventOnQuestListenDropItem_Group(Drops[2 * DropIndex], Drops[2 * DropIndex + 1], nPID);
	}
}

// 0x111109C0  opcode 61  "db"  (server QuestListenSpawn: agrees)
void OnQuestListenSpawn(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	BYTE byAnswer;
	HuxleyUnpack(byData, "db", &nPID, &byAnswer);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2398
	pSubsystem->eventOnQuestListenSpawn(nPID, byAnswer);
}

// 0x11110A80  opcode 63  "db"  (server ListenDiagnostics: agrees)
void OnListenDiagnostics(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nClientPID;
	INT nErrCode = 0; // the byte is read into the low byte of a zeroed INT
	HuxleyUnpack(byData, "db", &nClientPID, &nErrCode);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2406
	pSubsystem->eventOnListenDiagnostics(nClientPID, nErrCode);
}

// ---------------------------------------------------------------------------------------------------------------------
// Items / economy
// ---------------------------------------------------------------------------------------------------------------------

// 0x11110B50  opcode 64  "b"  (server BuyItem: agrees)
// Unlike every other handler this one does not call the subsystem's event: it calls OnBuyItem on the subsystem's
// UHuxleyItemTransaction (read by raw exe offset, without a NULL check).
void OnBuyItem(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	HuxleyUnpack(byData, "b", &byResult);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2470
	// 64BIT: pointer member read by raw exe offset (header problem 1 in NOTES)
	UHuxleyItemTransaction* pItemTransaction = *(UHuxleyItemTransaction**)((BYTE*)pSubsystem + HX_SUBSYSTEM_ITEMTRANSACTION_OFFSET);
	pItemTransaction->eventOnBuyItem(byResult);
}

// 0x11110C10  opcode 65  "b"  (server SellItem: agrees)
void OnSellItem(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	HuxleyUnpack(byData, "b", &byResult);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2478
	pSubsystem->eventOnSellItem(byResult);
}

// 0x11110CC0  opcode 66  "b"  (server DropItem: agrees)
void OnDropItem(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	HuxleyUnpack(byData, "b", &byResult);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2486
	pSubsystem->eventOnDropItem(byResult);
}

// 0x11110D70  opcode 68  "dbd"  (server EquipArmorOther: agrees)
void OnEquipArmorOther(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	BYTE byPart;
	INT nItemID;
	HuxleyUnpack(byData, "dbd", &nPID, &byPart, &nItemID);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2590
	pSubsystem->eventOnEquipArmorOther(nPID, byPart, nItemID);
}

// 0x11110E40  opcode 94  "b"  (server ItemArrange: agrees)
void OnItemArrange(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	HuxleyUnpack(byData, "b", &byResult);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2679
	pSubsystem->eventOnItemArrange(byResult);
}

// 0x11110EF0  opcode 174  "b"  (server SummonVehicle: agrees)  IDB: sub_11110EF0
// Fires the script event OnSummonVehicle, but logs "ProcRemoveVehicle" (copy/paste in the original source).
void OnSummonVehicle(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	HuxleyUnpack(byData, "b", &byResult);
	debugf(TEXT("ProcRemoveVehicle (Result:%d)"), (INT)byResult);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2940
	pSubsystem->eventOnSummonVehicle(byResult);
}

// 0x11110FC0  opcode 175  "dd"  (server UpdateVehicle: agrees)  IDB: sub_11110FC0
void OnUpdateVehicle(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nTargetPID;
	INT nVehicleIndex;
	HuxleyUnpack(byData, "dd", &nTargetPID, &nVehicleIndex);
	debugf(TEXT("ProcUpdateVehicle (TargetPID:%d, VehicleIndex:%d)"), nTargetPID, nVehicleIndex);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 2949
	pSubsystem->eventOnUpdateVehicle(nTargetPID, nVehicleIndex);
}

// 0x111110A0  opcode 16  "bd"  (server Parameter: agrees)
// Two events: OnParameter(parameter, value, 0) and then OnUpdatePlayerparameter().
void OnParameter(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byParameter;
	INT nValue;
	HuxleyUnpack(byData, "bd", &byParameter, &nValue);
	debugf(TEXT("ProcParameter (Parameter:%d) (Value:%d) "), (INT)byParameter, nValue);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 3006
	pSubsystem->eventOnParameter(byParameter, nValue, 0);

	pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 3007
	pSubsystem->eventOnUpdatePlayerparameter();
}

// 0x11111210  opcode 18  "b"  (server PossibleCreateCamp: agrees)
void OnPossibleCreateCamp(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byPossibleCamp;
	HuxleyUnpack(byData, "b", &byPossibleCamp);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 3050
	pSubsystem->eventOnPossibleCreateCamp(byPossibleCamp);
}

// 0x111112D0  opcode 95  "bbd"  (server ProcLicense: agrees)
void OnProcLicense(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byPlus;
	BYTE byResult;
	INT nLicense;
	HuxleyUnpack(byData, "bbd", &byPlus, &byResult, &nLicense);
	debugf(TEXT("ProcLicense Plus(%d) Result(%d) License(%d)"), (INT)byPlus, (INT)byResult, nLicense);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 3089
	pSubsystem->eventOnProcLicense(byPlus, byResult, nLicense);
}

// 0x111113A0  opcode 80  "dbM" (32-byte item)  (server UpdateArmorOther: agrees)
void OnUpdateArmorOther(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nPID;
	BYTE byPart;
	FGenericItem Item;
	appMemzero(&Item, sizeof(Item));
	HuxleyUnpack(byData, "dbM", &nPID, &byPart, &Item, (INT)sizeof(FGenericItem));

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 3180
	pSubsystem->eventOnUpdateArmorOther(nPID, byPart, Item);
}

// ---------------------------------------------------------------------------------------------------------------------
// Transport / crafting / inventory views / BRT
// ---------------------------------------------------------------------------------------------------------------------

// 0x11111480  opcode 118  "b"  (server TransportEnter: agrees)
void OnTransportEnter(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	HuxleyUnpack(byData, "b", &byAnswer);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 3667
	pSubsystem->eventOnTransportEnter(byAnswer);
}

// 0x11111540  opcode 119  "bfffw"  (server TransportLeave: agrees)
void OnTransportLeave(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	FLOAT fX;
	FLOAT fY;
	FLOAT fZ;
	WORD wYaw;
	HuxleyUnpack(byData, "bfffw", &byAnswer, &fX, &fY, &fZ, &wYaw);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 3679
	pSubsystem->eventOnTransportLeave(byAnswer, fX, fY, fZ, (INT)wYaw);
}

// 0x11111640  opcode 91  "b"  (server Craft: agrees)
void OnCraft(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byResult;
	HuxleyUnpack(byData, "b", &byResult);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 3951
	pSubsystem->eventOnCraft(byResult);
}

// 0x111116F0  opcode 93  "d"  (server InsertLearnedRecipe: agrees)
void OnInsertLearnedRecipe(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nCraftRecipe;
	HuxleyUnpack(byData, "d", &nCraftRecipe);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 3977
	pSubsystem->eventOnInsertLearnedRecipe(nCraftRecipe);
}

// 0x111117B0  opcode 90  "b"  (server UpdateInventoryViews: agrees)
// 0 = OnUpdateInventoryViews(), 1 = OnUpdateEquipViews(), anything else is ignored.
void OnUpdateInventoryViews(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byView;
	HuxleyUnpack(byData, "b", &byView);

	if (byView == 0)
	{
		UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
		check(pSubsystem); // line 3996
		pSubsystem->eventOnUpdateInventoryViews();
	}
	else if (byView == 1)
	{
		UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
		check(pSubsystem); // line 3999
		pSubsystem->eventOnUpdateEquipViews();
	}
}

// 0x111118E0  NOT registered in the dispatch table (no references). IDB: sub_111118E0.
// "b", when the answer is 0 "db" (index, signed-byte position, default -1); logs ProcBRTEnter; fires OnBRTEnter.
void OnBRTEnter(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byAnswer;
	INT nIndex = 0;
	SBYTE sbPosition = -1;
	BYTE* byRest = HuxleyUnpack(byData, "b", &byAnswer);
	if (byAnswer == 0)
	{
		HuxleyUnpack(byRest, "db", &nIndex, &sbPosition);
	}
	debugf(TEXT("ProcBRTEnter (Answer:%d) (Index:%d) (Position:%d)"), (INT)byAnswer, nIndex, (INT)sbPosition);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 4018
	pSubsystem->eventOnBRTEnter(byAnswer, nIndex, (INT)sbPosition);
}

// 0x11111A00  NOT registered in the dispatch table (no references). IDB: sub_11111A00.
// "b"; fires OnBRTStart(remain) and only then logs ProcBRTStart.
void OnBRTStart(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	BYTE byRemain;
	HuxleyUnpack(byData, "b", &byRemain);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 4027
	pSubsystem->eventOnBRTStart(byRemain);
	debugf(TEXT("ProcBRTStart (%d)"), (INT)byRemain);
}

// 0x11111AD0  NOT registered in the dispatch table (no references). IDB: sub_11111AD0.
// "d"; fires OnBRTEnterRequest(index).
void OnBRTEnterRequest(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	INT nIndex;
	HuxleyUnpack(byData, "d", &nIndex);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 4207
	pSubsystem->eventOnBRTEnterRequest(nIndex);
}

// 0x11111B90  opcode 151  "m" (a 12-byte F_BattleZoneInfo_ read in place from the packet)  (server BRTZoneInfo: agrees)
// The exe passes no size to the "m" field (it reads a stale stack slot), which only affects the unused return pointer.
void OnBRTZoneInfo(CClientTcpLink* pClientTcpLink, BYTE* byData, BYTE* byEnd)
{
	F_BattleZoneInfo_* pInfo;
	HuxleyUnpack(byData, "m", &pInfo, (INT)sizeof(F_BattleZoneInfo_));
	debugf(TEXT("ProcBRTZoneInfo Max(%d) Sapi(%d) Alter(%d) IsReadyButtonOn(%d) State(%d) Start(%d) LeaderPID(%d)"),
		(INT)pInfo->byMaxTeam, (INT)pInfo->bySapi, (INT)pInfo->byAlter, (INT)pInfo->bIsReadyButtonOn, (INT)pInfo->enumEnemyState, (INT)pInfo->bStart, pInfo->nLeaderPID);

	UHuxleySubsystem* pSubsystem = GetHuxleySubsystem();
	check(pSubsystem); // line 4218
	pSubsystem->eventOnBRTZoneInfo(*pInfo);
}
