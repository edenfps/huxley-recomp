// MMOPermission_01.types.h - C++-only types of MMOPermission.cpp (0x11193760 - 0x11197200). Merge into HuxleyNativeOnly.h later.
// This is the ONE definition of CMMOPermission (same RECOMP_TYPE_CMMOPermission guard as ClientTcpLink_14/15.types.h; whichever header
// is included first wins, so the earlier two must be dropped at integration). Offsets are the 32-bit retail ones; 64BIT marks what
// changes with pointer size (every pointer, the TIndirectArray/TArray members, the vptrs).
//
// What the file is: the host side of "may this player join my quest / simulation / battle game?". The account server hands the host a
// join permission (op 55 / op 157, or the host's own travel: op 42 / op 155) = player descriptor + inventory + 16-byte key (+ optional
// backup info). The host keeps it in a table keyed by PID (GMMOPermissions) until the joiner's HELLO (PID + KEY) arrives
// (MMOPermission_Verify), then moves it to a second table keyed by the connection (GMMOConnectionPermissions) from which the game's
// Login pulls it as URL options + a binary data blob (MMOPermission_ApplyToURL). A sweep (MMOPermission_CheckTimeouts) drops a
// permission whose HELLO did not come within [MMOPermission] CheckVerifyTimeout ms.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

class CMMOPermission;

/*-----------------------------------------------------------------------------
	Backup info: what a player had accumulated in a running game, carried through a host migration / re-join.
	RTTI names: IPlayerBackupInfo, CBattleGamePlayerBackupInfo, CQuestGamePlayerBackupInfo (the exe's own, kept).
	(ClientTcpLink_14/15 called the base CMMOBackupInfo / CGamePlayerBackupInfo: wrong name, same object.)
-----------------------------------------------------------------------------*/

// IPlayerBackupInfo: vtable 0x11F78974. Slot 0 = deleting dtor 0x111939F0, slots 1-3 = _purecall (0x11707342). Ctor 0x111937D0 only sets the vptr.
#ifndef RECOMP_TYPE_IPlayerBackupInfo
#define RECOMP_TYPE_IPlayerBackupInfo
class IPlayerBackupInfo
{
public:
	IPlayerBackupInfo() {}														// 0x111937D0
	virtual ~IPlayerBackupInfo() {}												// slot 0 +0   deleting dtor 0x111939F0
	virtual void Assign(const IPlayerBackupInfo* pOther) = 0;					// slot 1 +4   Battle 0x111937E0 / Quest 0x11197200 (copy the payload; pOther must be the same kind, nothing checks it)
	virtual void AddURLOptions(FURL* pURL) = 0;									// slot 2 +8   Battle 0x111956A0 / Quest 0x11194D40: "Backup...=%i" travel-URL options
	virtual void AddURLData(FURL* pURL) = 0;									// slot 3 +12  Battle 0x111938B0 (empty) / Quest 0x11193B50: raw bytes appended to FURL::Data
};
#endif

// Kind 1 payload. The exe's 20-byte heap object: five zeroed dwords, then Unknown0 / BackupLevelBP / Items (TArray at +8).
// Wire form (ReadBackupInfo, after the kind byte): "wb" = WORD BackupLevelBP (sign-extended into the INT), BYTE count, then count x 8 bytes.
// The 8-byte pairs are what HuxleyQuestGame.ParsePlayerBackupData reads back: (nItemID, nQuantity) of carried quest items.
#ifndef RECOMP_TYPE_FQuestBackupItem
#define RECOMP_TYPE_FQuestBackupItem
struct FQuestBackupItem
{
	INT nItemID;		// +0
	INT nQuantity;		// +4
};
struct FQuestBackupData
{
	INT                      Unknown0;			// +0x00  zero from the ctor, copied by Assign, never read here (guess: quest id / reserved)
	INT                      BackupLevelBP;		// +0x04  "BackupLevelBP=%i" (HuxleyQuestGame.Login reads it)
	TArray<FQuestBackupItem> Items;				// +0x08  Data +8, Num +0xC, Max +0x10     64BIT
	FQuestBackupData() : Unknown0(0), BackupLevelBP(0) {}
};
#endif

// CQuestGamePlayerBackupInfo: vtable 0x11F7899C, 8 bytes (kind 1). Ctor 0x111962F0 reads the wire form; dtor body 0x11196440 (decomp missed it)
// empties Items, frees the payload; deleting wrapper = slot 0 0x11196DE0.
#ifndef RECOMP_TYPE_CQuestGamePlayerBackupInfo
#define RECOMP_TYPE_CQuestGamePlayerBackupInfo
class CQuestGamePlayerBackupInfo : public IPlayerBackupInfo
{
public:
	FQuestBackupData* m_pBackupData;			// +0x04   64BIT

	CQuestGamePlayerBackupInfo(BYTE** ppSrc);									// 0x111962F0 (cursor in/out)
	virtual ~CQuestGamePlayerBackupInfo();										// slot 0: body 0x11196440 (not in the decomp), deleting 0x11196DE0
	virtual void Assign(const IPlayerBackupInfo* pOther);						// slot 1  0x11197200
	virtual void AddURLOptions(FURL* pURL);										// slot 2  0x11194D40
	virtual void AddURLData(FURL* pURL);										// slot 3  0x11193B50
};
#endif

// Kind 2 payload: the 31-byte per-player record of the simulation (battle) game-data backup, packed (the server's BattleBackupOf finds
// a player's record by its first dword == PID). Offsets inside the record; the exe's URL writer reads them at (+4 + n).
#ifndef RECOMP_TYPE_FBattleBackupData
#define RECOMP_TYPE_FBattleBackupData
#pragma pack(push, 1)
struct FBattleBackupData
{
	INT  nPID;				// +0x00  not read by this file (the server's record lookup key)
	BYTE byGameType;		// +0x04  0 = invalid (logged, no options), 1 = common fields only, 2 = radar domination, 3 = parts pickup, 4 = capture the flag
	WORD wBackupLevelBP;	// +0x05  "BackupLevelBP"
	WORD wBackupLevelScore;	// +0x07  "BackupLevelScore"
	WORD wBackupRankingBP;	// +0x09  "BackupRankingBP"
	WORD wBackupKillCount;	// +0x0B
	WORD wBackupKillBP;		// +0x0D
	WORD wBackupDeathCount;	// +0x0F
	WORD wBackupDeathBP;	// +0x11
	WORD wGame[6];			// +0x13  per game type:
							//   2: RadarActivationCount, RadarReleaseCount, RadarDefenceCount, RadarDomBP, RadarReleaseBP, RadarDefenceBP
							//   3: PartsPickupCount, PartsPickupBP (rest unused)
							//   4: CaptureFlagCount, ReturnFlagCount, GoalFlagCount, CaptureFlagBP, ReturnFlagBP, GoalFlagBP
};
#pragma pack(pop)
typedef char HX_CHECK_FBattleBackupData_is_31_bytes[(sizeof(FBattleBackupData) == 31) ? 1 : -1];
#endif

// CBattleGamePlayerBackupInfo: vtable 0x11F78988, 12 bytes (kind 2). Ctor 0x11193A50, deleting dtor 0x11194800 (decomp missed it).
#ifndef RECOMP_TYPE_CBattleGamePlayerBackupInfo
#define RECOMP_TYPE_CBattleGamePlayerBackupInfo
class CBattleGamePlayerBackupInfo : public IPlayerBackupInfo
{
public:
	BYTE               m_byUnknown4;			// +0x04  zeroed by the ctor, never used (padding or a lost flag)
	FBattleBackupData* m_pBackupData;			// +0x08  31-byte heap record   64BIT

	CBattleGamePlayerBackupInfo(BYTE** ppSrc);									// 0x11193A50 (cursor in/out)
	virtual ~CBattleGamePlayerBackupInfo();										// slot 0  0x11194800 (not in the decomp)
	virtual void Assign(const IPlayerBackupInfo* pOther);						// slot 1  0x111937E0
	virtual void AddURLOptions(FURL* pURL);										// slot 2  0x111956A0
	virtual void AddURLData(FURL* pURL);										// slot 3  0x111938B0 (empty)
};
#endif

/*-----------------------------------------------------------------------------
	The two permission tables' container. Neither is the 490 TMap nor the 3240 TMap: it is a chained hash over heap nodes
	(Hash +0, HashCount +4, Count +8, TIndirectArray<FPair> Pairs +12, free list +24 = 28 bytes). One template, two instantiations:
	  TMMOPermissionMap<INT>              GMMOPermissions            0x123F044C  PID -> pending permission (nodes at 0x123F0458)
	  TMMOPermissionMap<UNetConnection*>  GMMOConnectionPermissions  0x123F0468  connection -> verified permission (nodes at 0x123F0474)
	Everything below is the exe's generated template code (INT instantiation: 0x11193BD0 Remove, 0x11193ED0 RemoveAt, 0x111967D0 Set,
	0x11195DA0 Add, 0x11195010 node new, 0x111948E0 iterator, 0x11193D60 deref, 0x11194A10 Empty, 0x11194980 dtor; pointer
	instantiation: 0x11193C70, 0x111968F0, 0x11195F00, 0x111950D0, 0x11194B00).
	(0x11194A70 / 0x11194980 are the TIndirectArray<FPair> destructors, 0x11194060 / 0x111941C0 its Remove; 0x11194CB0 is NOT this - it is the Items array destructor.)
	HuxleyEngine_06's FHuxPermissionMap is this without the +24 free list.
-----------------------------------------------------------------------------*/
inline DWORD HxPermKeyHash(INT Key)                       { return (DWORD)Key; }
inline DWORD HxPermKeyHash(const UObject* Key)            { return Key ? (DWORD)Key->GetIndex() : 0; }	// the exe reads *(Key+4): the UObject index

template<class KeyType> struct TMMOPermissionMap
{
	struct FPair											// 16 bytes
	{
		KeyType          Key;								// +0
		CMMOPermission*  Value;								// +4
		INT              bFree;								// +8   1 = on the free list (iteration skips it)
		FPair*           HashNext;							// +12
	};
	FPair**                 Hash;							// +0x00  bucket heads (HashCount of them)
	INT                     HashCount;						// +0x04  power of two
	INT                     Count;							// +0x08  live pairs (recomputed by every rehash)
	TIndirectArray<FPair>   Pairs;							// +0x0C  Data/Num/Max; freed pairs stay in here, flagged bFree
	FPair*                  FreeList;						// +0x18

	// 0x11193BD0 / 0x11193C70. The exe returns the unlinked pair (callers ignore it).
	void Remove(KeyType Key)
	{
		if (!Hash) return;
		FPair** Link = &Hash[HxPermKeyHash(Key) & (HashCount - 1)];
		FPair* Pair = *Link;
		while (Pair)
		{
			if (Pair->Key == Key)
			{
				*Link = Pair->HashNext;
				Pair->HashNext = FreeList;
				FreeList = Pair;
				Pair->bFree = 1;
				Pair->Value = NULL;
				--Count;
				return;
			}
			Link = &Pair->HashNext;
			Pair = Pair->HashNext;
		}
	}
	// bucket walk shared by Set / the callers' hand-written finds (0x11197060, 0x111966C0, 0x11196640 ...): NULL when absent.
	FPair* FindPair(KeyType Key)
	{
		if (!Hash) return NULL;
		for (FPair* Pair = Hash[HxPermKeyHash(Key) & (HashCount - 1)]; Pair; Pair = Pair->HashNext)
		{
			if (Pair->Key == Key) return Pair;
		}
		return NULL;
	}
	// 0x11193ED0: remove the pair stored at position Index of Pairs (looks its key up again).
	void RemoveAt(INT Index) { Remove(Pairs(Index).Key); }

	// 0x111967D0 / 0x111968F0 (Set) and 0x11195DA0 / 0x11195F00 (Add): the bucket array is rebuilt whenever
	// 1 << CeilLogTwo(Pairs.Num() / 8 + 8) differs from HashCount.
	void Rehash(INT NewCount)
	{
		Count = 0;
		delete[] Hash;
		HashCount = NewCount;
		Hash = new FPair*[HashCount];
		appMemzero(Hash, sizeof(FPair*) * HashCount);
		for (INT i = 0; i < Pairs.Num(); i++)
		{
			FPair* Pair = &Pairs(i);
			if (!Pair->bFree)
			{
				DWORD Bucket = HxPermKeyHash(Pair->Key) & (HashCount - 1);
				Pair->HashNext = Hash[Bucket];
				Hash[Bucket] = Pair;
				++Count;
			}
		}
	}
	CMMOPermission** Add(KeyType Key, CMMOPermission* Value)
	{
		FPair* Pair = FreeList;
		if (Pair)
		{
			FreeList = Pair->HashNext;
			Pair->bFree = 0;
			Pair->Key = Key;
			Pair->Value = Value;
		}
		else
		{
			Pair = new(Pairs) FPair;						// 0x11195010 / 0x111950D0: Size == sizeof(T) check, GMalloc->Malloc(16, 8), AddItem
			Pair->Key = Key;
			Pair->Value = Value;
			Pair->bFree = 0;
			Pair->HashNext = NULL;
		}
		INT NewCount = 1 << appCeilLogTwo(Pairs.Num() / 8 + 8);
		if (NewCount == HashCount && Hash)
		{
			DWORD Bucket = HxPermKeyHash(Key) & (HashCount - 1);
			Pair->HashNext = Hash[Bucket];
			Hash[Bucket] = Pair;
			++Count;
		}
		else
		{
			Rehash(NewCount);								// the new pair is already in Pairs, so the rehash links it
		}
		return &Pair->Value;
	}
	CMMOPermission** Set(KeyType Key, CMMOPermission* Value)
	{
		INT NewCount = 1 << appCeilLogTwo(Pairs.Num() / 8 + 8);
		if (NewCount != HashCount || !Hash)
		{
			Rehash(NewCount);
		}
		for (FPair* Pair = Hash[HxPermKeyHash(Key) & (HashCount - 1)]; Pair; Pair = Pair->HashNext)
		{
			if (Pair->Key == Key)
			{
				Pair->Value = Value;						// an existing value is replaced, NOT freed
				return &Pair->Value;
			}
		}
		return Add(Key, Value);
	}
	// 0x11194A10 / 0x11194B00: TIndirectArray::Empty(0) + 0x11196E50's resets. The values (permissions) are destroyed by the caller first.
	void EmptyAll()
	{
		Pairs.Empty(0);
		FreeList = NULL;
		HashCount = 0;
		delete[] Hash;
		Hash = NULL;
		Count = 0;
	}

	// 0x111948E0: iterate the live pairs in Pairs order (bFree pairs are skipped). Hole-skipping loop: ++i while i < Num && Pairs(i).bFree.
	class FIterator
	{
	public:
		TMMOPermissionMap* Map;
		INT                Index;
		FIterator(TMMOPermissionMap& InMap) : Map(&InMap), Index(-1) { Advance(); }
		void Advance() { do { ++Index; } while (Index < Map->Pairs.Num() && Map->Pairs(Index).bFree); }
		operator UBOOL() const { return Index >= 0 && Index < Map->Pairs.Num(); }
		void operator++() { Advance(); }
		FPair* operator->() const { return &Map->Pairs(Index); }	// 0x11193D60 returns the pair pointer
	};
};

/*-----------------------------------------------------------------------------
	CMMOPermission - 40 bytes. Built by OnQuestCreate (op 42), OnP2PCreateSimul (op 155) on the stack and by the op 55 / op 157 handler
	0x111C0920 on the heap (which inserts it with MMOPermission_InsertVerify). The name is ours; the check() strings give the members
	m_pPlayer / m_pPlayerItem / m_pBackup (+ pOther, pSrc->m_pBackupData, pTcpLink, pVerify).
-----------------------------------------------------------------------------*/
#ifndef RECOMP_TYPE_CMMOPermission
#define RECOMP_TYPE_CMMOPermission
class CMMOPermission
{
public:
	DWORD                m_dwTick;				// +0x00  GetTickCount() when built (the timeout sweep compares against it)
	INT                  m_Key[4];				// +0x04  the 16-byte verify key (== op42 ConnData / op55 Key); HELLO's KEY=<guid> is compared with it
	F_PlayerInfo_*       m_pPlayer;				// +0x14  heap, 200 bytes   64BIT
	union											// +0x18  heap FPlayerItem2, 112 bytes. m_pPlayerItem is the exe's name (check string, MMOPermission.cpp:73);
	{												//        the other two are what ClientTcpLink_14 / _15 call it (compat, remove with them).
		FPlayerItem2*    m_pPlayerItem;
		FPlayerItem2*    m_pItem;
		FPlayerItem2*    m_pItems;
	};
	INT                  m_nSquadUID;			// +0x1C  "SquadUID=%i"   (op155 passes the wire dword the server calls RoomId)
	INT                  m_nSquadLeader;		// +0x20  "SquadLeader=%i" (op155 passes the wire byte the server calls Squad)
	IPlayerBackupInfo*   m_pBackup;				// +0x24  NULL, or a CQuestGamePlayerBackupInfo (wire kind 1) / CBattleGamePlayerBackupInfo (kind 2)   64BIT

	CMMOPermission(const INT* pKey16, const F_PlayerInfo_* pPlayerInfo, INT nSquadUID, INT nSquadLeader);		// 0x11196A50
	~CMMOPermission();																							// 0x11196170 (does not free the object)
	F_PlayerInfo_* GetPlayer();																					// 0x11193760 check(m_pPlayer) accessor
	void  Assign(const CMMOPermission* pOther);																	// 0x11196B60; operator= (0x11196C90 / 0x11196CB0) forwards when this != &other
	CMMOPermission& operator=(const CMMOPermission& Other) { if (this != &Other) Assign(&Other); return *this; }
	BYTE* ReadBackupInfo(BYTE* pSrc);																			// 0x11196CD0 kind byte [+ record]; returns the cursor
	void  AddURLOptions(FURL* pURL);																			// 0x11195340 "PID=,Name=,Character=,Team=,Level=,CombatStyle=,SquadUID=,SquadLeader=[,Spectator=1|Admin=1]" + backup options
	void  AddURLData(FURL* pURL);																				// 0x11194450 descriptor / inventory bytes appended to FURL::Data
	// compat names used by the earlier slices (same functions)
	void  AppendURLOptions(FURL* pURL) { AddURLOptions(pURL); }													// ClientTcpLink_15.types.h
	void  AppendURLData(FURL* pURL)    { AddURLData(pURL); }													// ClientTcpLink_15.types.h
	void  AddPlayerOptions(FURL* pURL) { AddURLOptions(pURL); }													// ClientTcpLink_14.types.h
	void  AddPlayerData(FURL* pURL)    { AddURLData(pURL); }													// ClientTcpLink_14.types.h
};
#endif

// The tables and the timeout (all BSS, zero until the first Set / LoadConfig).
extern INT                                GMMOCheckVerifyTimeout;		// 0x123F0448  [MMOPermission] CheckVerifyTimeout (ms), shipped DefaultEngine.ini: 30000
extern TMMOPermissionMap<INT>             GMMOPermissions;				// 0x123F044C  (HuxleyEngine_06 name)
extern TMMOPermissionMap<UNetConnection*> GMMOConnectionPermissions;	// 0x123F0468  (name ours)
