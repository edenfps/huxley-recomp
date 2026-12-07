/*=============================================================================
	UnLazyLoad3240.h: Webzen's lazy-load runtime (3240): the async load request manager behind
	UObject::LoadLazyLoadable and UHuxleyLazyLoadObject::AsyncLoadObject, and the incremental serialization time slice.
	Written from HuxleyMMOGame.exe (2010-06-21); addresses are the exe's. Implemented in Port3240_engine.cpp / Port3240_object.cpp.
=============================================================================*/

#ifndef __UNLAZYLOAD3240_H__
#define __UNLAZYLOAD3240_H__

/*-----------------------------------------------------------------------------
	Incremental serialization time slice (UObject::IncrementalSerialize 0x1099B920, start helper 0x1099B890)
-----------------------------------------------------------------------------*/

/** Resume state of one incrementally serialized request (the 2-dword context embedded in FAsyncLoadObject at +4). */
struct FHuxleyAsyncLazyLoad
{
	INT SavedPos;		// archive position to resume from (Tell() when the slice ran out)
	INT SavedIndex;		// element index reached
};

/** 0x1099B890: begin a time slice (bUseTimeLimit = a positive budget was given). */
void IncrementalSerializeStartSlice( UBOOL bUseTimeLimit );
/** 0x10999D60: a precache miss ends the slice at once when a budget is active. */
void IncrementalSerializeBegin( FHuxleyAsyncLazyLoad* State );
/** 0x10999D80: TRUE while the current slice has time left. */
UBOOL IncrementalSerializeIsIdle();
/** 0x1099B800: called with the element Index reached. Returns FALSE when the slice is over (and remembers where to resume). */
UBOOL IncrementalSerializeTick( FHuxleyAsyncLazyLoad* State, FArchive* Ar, INT Index, DOUBLE TimeLimit );

/*-----------------------------------------------------------------------------
	FAsyncLoadManager: the queue behind UObject::LoadLazyLoadable (async) and UHuxleyLazyLoadObject::AsyncLoadObject
	(global 0x1235E028). Fields the Huxley game code touches directly keep their exe offsets: Groups +4, bBatching +0x68,
	CurrentGroup +0x6C.
-----------------------------------------------------------------------------*/

struct FAsyncLoadGroup;

/**
 * Base of the requests the manager owns. Exe vtable 0x11F61774: 0 deleting destructor, 1 Tick, 2 Finish, 3 GetOwner (base: NULL),
 * 4 ShouldDelete (base: TRUE), 5 CollectPrecacheEntries (base: nothing). The Huxley request (FLazyLoadAsyncLoadObject, vtable 0x11F632FC)
 * and the property request (Port3240_object.cpp) are subclasses with Owner at +0x10.
 */
struct FAsyncLoadObject
{
	virtual ~FAsyncLoadObject() {}									// +0
	/** Loads the data (one time slice). TRUE when the request is completely loaded, FALSE when it must be ticked again. */
	virtual UBOOL Tick( DOUBLE TimeLimit ) = 0;						// +4
	/** Called on the main thread once every request of the group is loaded: publishes the result. */
	virtual void Finish() = 0;										// +8
	virtual UObject* GetOwner() { return NULL; }					// +0xC (0x1099B110)
	virtual UBOOL ShouldDelete() { return TRUE; }					// +0x10 (0x1099B120)
	virtual void CollectPrecacheEntries( void* Entries ) {}			// +0x14 (0x1099B130, nullsub)
	FHuxleyAsyncLazyLoad	Context;								// +4  (2 dwords)
	FAsyncLoadGroup*		Group;									// +0xC set by QueueRead
};

/** 20-byte record of one queued read. */
struct FAsyncLoadRequestRecord
{
	INT						bLoading;		// set once the request has been ticked to completion (waits for Finish)
	FAsyncLoadObject*		Request;
	void*					Archive;
	INT						Offset;
	INT						Size;
};

/**
 * 12-byte entry of FAsyncLoadGroup::Pending: an object a request needs that has to be created and loaded before the group
 * is finished (the static mesh stream request reports the PrecacheObjectInfos of its component; same layout as the
 * engine's FPrecacheObject).
 */
struct FAsyncLoadPendingObject
{
	void*	Linker;			// ULinkerLoad* that holds the export
	INT		ExportIndex;	// index into that linker's ExportMap (ULinkerLoad::CreateExport)
	void*	Export;			// FObjectExport* of that export
};

/** 52-byte group of records that are loaded together. */
struct FAsyncLoadGroup
{
	INT									bLoading;			// +0  the group has been started; a started group cannot be cancelled
	TArray<FAsyncLoadRequestRecord*>	Requests;			// +4
	INT									Priority;			// +0x10
	TArray<FAsyncLoadPendingObject>		Pending;			// +0x14 objects the requests need precached (CollectPrecacheEntries)
	INT									NumRequestsScheduled;	// +0x20 records put into the manager's IO queue
	INT									NumPendingScheduled;	// +0x24 pending objects put into the IO queue (or found loaded)
	INT									NumLoaded;			// +0x28 records ticked to completion
	INT									NumPendingLoaded;	// +0x2C pending objects created and loaded
	INT									NumFinished;		// +0x30 records Finish()ed (exe 0x109D0DA0)
	FAsyncLoadGroup() : bLoading(0), Priority(0), NumRequestsScheduled(0), NumPendingScheduled(0), NumLoaded(0), NumPendingLoaded(0), NumFinished(0) {}
};

/** 16-byte entry of the manager's IO queue: Type 0 = first serialize of Group->Requests(Index), 1 = precache/load of a pending object. */
struct FAsyncLoadQueueEntry
{
	INT						Type;
	FAsyncLoadGroup*		Group;
	INT						Index;
	void*					Object;		// the FAsyncLoadPendingObject of a type 1 entry
};

struct FAsyncLoadManager
{
	virtual ~FAsyncLoadManager() {}
	TArray<FAsyncLoadGroup*>	Groups;						// +4
	FAsyncLoadGroup*			LoadingGroup;				// +0x10 group whose first serialize ran in this pass (exe this+16)
	BYTE						ExeRequestMap[0x28];		// +0x14 .. +0x3B: the exe's own request map (unused here)
	INT							bTimeExceeded;				// +0x3C
	DOUBLE						StartTime;					// +0x40
	INT							bUseTimeLimit;				// +0x48
	DOUBLE						TimeLimit;					// +0x4C
	INT							PreLoadIndex;				// +0x54 index into UObject::GObjLoaded of the next object to preload
	INT							PostLoadIndex;				// +0x58 index of the next object to post load
	TArray<FAsyncLoadQueueEntry> IOQueue;					// +0x5C at most 20 precache requests ahead
	INT							bBatching;					// +0x68
	FAsyncLoadGroup*			CurrentGroup;				// +0x6C
	TArray<FAsyncLoadGroup*>	FinishedGroups;				// +0x70 completed while a load scope was open, finished by EndLoad (0x109D4250)
	class UObject*				CurrentObject;				// +0x7C object the pass is working on (for the time overrun log)
	const TCHAR*				CurrentState;				// +0x80 what it is doing with it
	TMap<FAsyncLoadObject*,FAsyncLoadRequestRecord*>	RequestMap;	// ours, past the exe layout
	UBOOL						bInTick;					// ours: re-entrancy guard
	UBOOL						bInFinish;					// ours: re-entrancy guard (exe dword_123D2C48)

	FAsyncLoadManager()
	:	LoadingGroup(NULL), bTimeExceeded(0), StartTime(0), bUseTimeLimit(0), TimeLimit(0), PreLoadIndex(0), PostLoadIndex(0)
	,	bBatching(0), CurrentGroup(NULL), CurrentObject(NULL), CurrentState(NULL), bInTick(FALSE), bInFinish(FALSE)
	{
		appMemzero( ExeRequestMap, sizeof(ExeRequestMap) );
	}

	void QueueRead( FAsyncLoadObject* Request, void* Archive, INT Offset, INT Size, INT Priority );	// 0x109D6620
	UBOOL ReleaseFinishedRequests();																	// 0x109D5160
	void BeginBatch();																				// 0x109D01D0
	void EndBatch();																				// 0x109D01E0
	void SetPriority( FAsyncLoadObject* Request, INT Priority );									// 0x109D0150
	/** 0x109D0D00: cancel a request that has not been started (frees it). FALSE when it is already being loaded. */
	UBOOL CancelRequest( FAsyncLoadObject* Request );
	/** The lazy-load part of the exe's per-frame async loader (0x109D5310). TRUE when every group has been finished. */
	UBOOL Tick( UBOOL bUseTimeLimit, DOUBLE TimeLimit );
	/** The finish phase (0x109D4250): finish the groups that were completed inside an open load scope; only when no load is in progress. */
	void FinishLoadedGroups();
	INT GetGroupCount() const { return Groups.Num(); }

	/** 0x109D2F40: whether the time budget of the pass is used up (logs requests that overran it by more than a factor of two). */
	UBOOL IsTimeExceeded();
	/** 0x109D4700: starts the idle groups (priority order, sorted records, collected precache objects) and fills the IO queue. */
	void StartGroups();
	/** 0x109D42F0 / 0x109D4A30 / 0x109D2EA0: the three phases over UObject::GObjLoaded; each returns TRUE when it is through. */
	UBOOL PreloadObjects();
	UBOOL PostLoadObjects();
	UBOOL FinishObjects();
	/** 0x109D0DA0: finish the next request of a group; TRUE when all have been finished. */
	UBOOL FinishNextRequest( FAsyncLoadGroup* Group );
	/** 0x109D2E40: frees the records of a group and the group. */
	void ReleaseGroup( FAsyncLoadGroup* Group );
};

extern FAsyncLoadManager GLazyLoadAsyncManager;	// 0x1235E028

/** Hooks of UObject::ProcessAsyncLoading / FlushAsyncLoading / IsAsyncLoading (UnAsyncLoading.cpp). */
UBOOL ProcessLazyLoadRequests( UBOOL bUseTimeLimit, FLOAT TimeLimit );
INT GetPendingLazyLoadGroups();
void FinishLazyLoadRequests();		// end of UObject::EndLoad

#endif
