/*=============================================================================
	Port3240_engine.cpp: Core-side pieces of Huxley's 3240 engine that the Huxley game code (the recomp) needs and the
	Gears 490 engine lacks. Written from the retail exe (HuxleyMMOGame 2010-06-21); addresses are the exe's.
	Link wave 1, agent "engine".
=============================================================================*/

#include "CorePrivate.h"
#include "UnLazyLoad3240.h"
#if STATS
#include "UnStatsNotifyProviders.h"
#endif

/*-----------------------------------------------------------------------------
	Incremental serialization time slice ("{{HuxleyEngine {{IncrementalSerialization", Object.uc:45, UnObj.cpp).
	UObject::IncrementalSerialize (0x1099B920, Port3240_object.cpp) and its start helper (0x1099B890) set the three globals; the
	lazyload{} property loader and UHuxleyLazyLoadObject poll them through the small helpers below to give up the frame when the
	budget is used up.
-----------------------------------------------------------------------------*/

/** 0x123D2700: the current slice is used up */
UBOOL	GIncrementalSerializeTimeExceeded = FALSE;
/** 0x123D2704: a positive time budget was given for the current slice */
UBOOL	GIncrementalSerializeUseTimeLimit = FALSE;
/** 0x123D26F8: appSeconds() at the start of the slice */
DOUBLE	GIncrementalSerializeStartTime = 0.0;

/** 0x1099B890: begin a time slice. */
void IncrementalSerializeStartSlice( UBOOL bUseTimeLimit )
{
	GIncrementalSerializeTimeExceeded = FALSE;
	GIncrementalSerializeUseTimeLimit = bUseTimeLimit;
	GIncrementalSerializeStartTime = appSeconds();
}

/** 0x10999D60: a precache miss ends the slice at once when a budget is active. */
void IncrementalSerializeBegin( FHuxleyAsyncLazyLoad* State )
{
	if( GIncrementalSerializeUseTimeLimit )
	{
		GIncrementalSerializeTimeExceeded = TRUE;
	}
}

/** 0x10999D80: TRUE while the current slice has time left. */
UBOOL IncrementalSerializeIsIdle()
{
	return GIncrementalSerializeTimeExceeded == FALSE;
}

/**
 * 0x1099B800: called with the element Index reached. Returns FALSE when the slice is over (and remembers where to resume).
 */
UBOOL IncrementalSerializeTick( FHuxleyAsyncLazyLoad* State, FArchive* Ar, INT Index, DOUBLE TimeLimit )
{
	if( Index < State->SavedIndex )
	{
		return FALSE;
	}
	if( GIncrementalSerializeTimeExceeded || TimeLimit <= 0.0 )
	{
		return GIncrementalSerializeTimeExceeded == FALSE;
	}
	if( appSeconds() - GIncrementalSerializeStartTime > TimeLimit )
	{
		GIncrementalSerializeTimeExceeded = TRUE;
		if( Index > State->SavedIndex )
		{
			State->SavedPos = Ar->Tell();
			State->SavedIndex = Index;
		}
		return GIncrementalSerializeTimeExceeded == FALSE;
	}
	GIncrementalSerializeTimeExceeded = FALSE;
	return TRUE;
}

/*-----------------------------------------------------------------------------
	FAsyncLoadManager (UnLazyLoad3240.h): the queue behind UObject::LoadLazyLoadable (async) and
	UHuxleyLazyLoadObject::AsyncLoadObject (global 0x1235E028).
	The exe's request map is a 2003-style hash map; here it is a TMap. The exe runs the groups from its async package loader
	(0x109D5310, called by ProcessAsyncLoading / FlushAsyncLoading 0x109D69F0 / 0x109D5F80 and finished at EndLoad 0x109D4250);
	here FAsyncLoadManager::Tick is called by the same engine entry points (UnAsyncLoading.cpp).
-----------------------------------------------------------------------------*/

FAsyncLoadManager GLazyLoadAsyncManager;	// 0x1235E028

/** 0x109D6620: queue a read of Size bytes at Offset of Archive for Request; outside a batch every read gets a group of its own. */
void FAsyncLoadManager::QueueRead( FAsyncLoadObject* Request, void* Archive, INT Offset, INT Size, INT Priority )
{
	FAsyncLoadGroup* Group = bBatching ? CurrentGroup : NULL;
	if( Group == NULL )
	{
		Group = new FAsyncLoadGroup;
		Groups.AddItem( Group );
		Group->Priority = Priority;
	}

	FAsyncLoadRequestRecord* Record = new FAsyncLoadRequestRecord;
	Group->Requests.AddItem( Record );
	Record->bLoading = 0;
	Record->Request = Request;
	Record->Archive = Archive;
	Record->Offset = Offset;
	Record->Size = Size;

	Request->Group = Group;
	RequestMap.Set( Request, Record );
	CurrentGroup = Group;
}

/** 0x109D5160: throws away every group that has not been started (and the requests in it). TRUE when no group is left started. */
UBOOL FAsyncLoadManager::ReleaseFinishedRequests()
{
	UBOOL bAllDone = TRUE;
	for( INT GroupIndex = 0; GroupIndex < Groups.Num(); GroupIndex++ )
	{
		FAsyncLoadGroup* Group = Groups(GroupIndex);
		if( Group->bLoading )
		{
			bAllDone = FALSE;
			continue;
		}
		for( INT RecordIndex = 0; RecordIndex < Group->Requests.Num(); RecordIndex++ )
		{
			FAsyncLoadRequestRecord* Record = Group->Requests(RecordIndex);
			checkText( !Record->bLoading, "!RequestInfo.bLoading" );		// UnAsyncLoading.cpp:2006
			FAsyncLoadObject* Request = Record->Request;
			RequestMap.Remove( Request );
			if( Request )
			{
				delete Request;
			}
			delete Record;
		}
		Group->Requests.Empty();
		if( CurrentGroup == Group )
		{
			CurrentGroup = NULL;
		}
		delete Group;
		Groups.Remove( GroupIndex-- );
	}
	return bAllDone;
}

/** 0x109D01D0 / 0x109D01E0: reads queued between the two share one group. */
void FAsyncLoadManager::BeginBatch()
{
	bBatching = 1;
	CurrentGroup = NULL;
}
void FAsyncLoadManager::EndBatch()
{
	bBatching = 0;
	CurrentGroup = NULL;
}

/** 0x109D0150: reprioritise the group a request belongs to, as long as that group is still idle. */
void FAsyncLoadManager::SetPriority( FAsyncLoadObject* Request, INT Priority )
{
	if( Request && Request->Group && !Request->Group->bLoading )
	{
		Request->Group->Priority = Priority;
	}
}

/**
 * 0x109D0D00: cancel a request that has not been started yet (the property was unloaded again before its data was read).
 * Only requests whose record is idle and whose group has not been started can be cancelled; the request is freed.
 */
UBOOL FAsyncLoadManager::CancelRequest( FAsyncLoadObject* Request )
{
	FAsyncLoadRequestRecord** FoundRecord = RequestMap.Find( Request );
	if( FoundRecord == NULL || *FoundRecord == NULL )
	{
		return FALSE;
	}
	if( (*FoundRecord)->bLoading )
	{
		return FALSE;
	}
	FAsyncLoadGroup* Group = Request->Group;
	if( Group == NULL || Group->bLoading )
	{
		return FALSE;
	}
	INT RecordIndex = INDEX_NONE;
	for( INT Index = 0; Index < Group->Requests.Num(); Index++ )
	{
		if( Group->Requests(Index)->Request == Request )
		{
			RecordIndex = Index;
			break;
		}
	}
	if( RecordIndex == INDEX_NONE )
	{
		return FALSE;
	}

	FAsyncLoadRequestRecord* Record = Group->Requests(RecordIndex);
	Group->Requests.Remove( RecordIndex );		// 0x109CF240
	RequestMap.Remove( Request );				// 0x109D0460
	delete Record;
	delete Request;								// virtual deleting destructor
	return TRUE;
}

/** exe dword_123D2918: set by FlushAsyncLoading( bAsyncPackagesOnly ) (0x109D69F0, UObject::BeginLoad / UpdateLevelStreaming /
    FlushLevelStreaming pass 1) around its lazy-load pass: the precache scheduler of StartGroups is on, the pass serves one record
    (first serialize, then the object phases) or one finished group and returns. */
UBOOL GPort3240LazyLoadFlushInBeginLoad = FALSE;

/** exe 0x109D1300 comparator: records by archive pointer, then by offset. */
static INT CDECL CompareLoadRecords( const void* A, const void* B )
{
	const FAsyncLoadRequestRecord* RecordA = *(const FAsyncLoadRequestRecord**)A;
	const FAsyncLoadRequestRecord* RecordB = *(const FAsyncLoadRequestRecord**)B;
	if( RecordA->Archive == RecordB->Archive )
	{
		return RecordA->Offset - RecordB->Offset;
	}
	return (SIZE_T)RecordA->Archive > (SIZE_T)RecordB->Archive ? 1 : -1;
}

/** exe 0x109D5B14-0x109D5BB8: a pass without a time limit logs how long it took (NAME_Log, category 760). */
static void LogFlushObjectStreaming( DOUBLE StartTime )
{
	if( !FName::SafeSuppressed( NAME_Log ) )
	{
		const DOUBLE Now = appSeconds();
		debugf( NAME_Log, TEXT("Flushing Object Streaming took %.3fs (SystemTime: %.3fs)"), Now - StartTime, Now );
	}
}

/** exe layout of the manager (the Huxley game code touches Groups, bBatching and CurrentGroup directly) */
static void Port3240_CheckManagerLayout()
{
	C_ASSERT( offsetof(FAsyncLoadManager,Groups) == 0x04 );
	C_ASSERT( offsetof(FAsyncLoadManager,LoadingGroup) == 0x10 );
	C_ASSERT( offsetof(FAsyncLoadManager,bTimeExceeded) == 0x3C );
	C_ASSERT( offsetof(FAsyncLoadManager,StartTime) == 0x40 );
	C_ASSERT( offsetof(FAsyncLoadManager,bUseTimeLimit) == 0x48 );
	C_ASSERT( offsetof(FAsyncLoadManager,TimeLimit) == 0x4C );
	C_ASSERT( offsetof(FAsyncLoadManager,PreLoadIndex) == 0x54 );
	C_ASSERT( offsetof(FAsyncLoadManager,PostLoadIndex) == 0x58 );
	C_ASSERT( offsetof(FAsyncLoadManager,IOQueue) == 0x5C );
	C_ASSERT( offsetof(FAsyncLoadManager,bBatching) == 0x68 );
	C_ASSERT( offsetof(FAsyncLoadManager,CurrentGroup) == 0x6C );
	C_ASSERT( offsetof(FAsyncLoadManager,FinishedGroups) == 0x70 );
	C_ASSERT( offsetof(FAsyncLoadManager,CurrentObject) == 0x7C );
	C_ASSERT( offsetof(FAsyncLoadManager,CurrentState) == 0x80 );
	C_ASSERT( sizeof(FAsyncLoadGroup) == 0x34 );
	C_ASSERT( sizeof(FAsyncLoadQueueEntry) == 16 );
	C_ASSERT( sizeof(FAsyncLoadPendingObject) == 12 );
}

/** exe dword_123D2C4C: toggled by the finish loop of Tick, the time is only looked at every other request */
static INT GFinishToggle = 0;
/** the manager's IO queue holds at most this many precache requests ahead (exe 0x109D4700) */
#define PORT3240_MAX_QUEUED_PRECACHES 20

/** 0x109D2F40 */
UBOOL FAsyncLoadManager::IsTimeExceeded()
{
	if( !bTimeExceeded && bUseTimeLimit )
	{
		const DOUBLE Elapsed = appSeconds() - StartTime;
		bTimeExceeded = Elapsed > TimeLimit;
		if( Elapsed > TimeLimit + TimeLimit )
		{
			const FString ObjectName = CurrentObject ? CurrentObject->GetFullName() : FString(TEXT(""));
			debugf( NAME_DevStreaming, TEXT("FAsyncObject: %s %s took (less than) %5.2f ms"), CurrentState ? CurrentState : TEXT(""), *ObjectName, Elapsed * 1000.0 );
		}
	}
	return bTimeExceeded;
}

/**
 * 0x109D4700: starts the groups that have not been started (with the precache scheduler on - a time limited pass or the
 * restricted flush - the idle groups are taken in priority order, their records are sorted by (archive, offset) and every
 * request is asked for the objects it needs) and puts the precache work of the groups into the IO queue: the pending objects
 * first, then the records, at most 20 entries ahead (all of them in a plain flush). While a precache is requested the archive is
 * switched to the async IO mode for that call only.
 */
void FAsyncLoadManager::StartGroups()
{
	const UBOOL bNoScheduler = !bUseTimeLimit && !GPort3240LazyLoadFlushInBeginLoad;	// exe v25
	for( INT GroupIndex = 0; GroupIndex < Groups.Num(); GroupIndex++ )
	{
		FAsyncLoadGroup* Group = Groups(GroupIndex);
		if( !Group->bLoading )
		{
			if( !bNoScheduler )
			{
				// the idle group with the highest priority moves to this position
				INT BestIndex = GroupIndex;
				INT BestPriority = Group->Priority;
				for( INT Index = GroupIndex + 1; Index < Groups.Num(); Index++ )
				{
					if( Groups(Index)->Priority > BestPriority )
					{
						BestPriority = Groups(Index)->Priority;
						BestIndex = Index;
					}
				}
				if( BestIndex != GroupIndex )
				{
					Groups.SwapItems( GroupIndex, BestIndex );		// 0x109D0360
					Group = Groups(GroupIndex);
				}
				if( Group->Requests.Num() > 1 )
				{
					appQsort( &Group->Requests(0), Group->Requests.Num(), sizeof(FAsyncLoadRequestRecord*), CompareLoadRecords );		// 0x109D1300
				}
				for( INT RecordIndex = 0; RecordIndex < Group->Requests.Num(); RecordIndex++ )
				{
					Group->Requests(RecordIndex)->Request->CollectPrecacheEntries( &Group->Pending );		// vtable slot 5
				}
			}
			Group->bLoading = 1;
		}

		if( !bNoScheduler )
		{
			// the objects the requests need
			while( Group->NumPendingScheduled < Group->Pending.Num() )
			{
				FAsyncLoadPendingObject& Pending = Group->Pending( Group->NumPendingScheduled++ );
				FObjectExport* Export = (FObjectExport*)Pending.Export;
				if( Export->_Object )
				{
					Group->NumPendingLoaded++;
				}
				else
				{
					if( bUseTimeLimit )
					{
						ULinkerLoad* Linker = (ULinkerLoad*)Pending.Linker;
						checkf( Linker->bHasFinishedInitialization, TEXT("Object.Linker->bHasFinishedInitialization") );	// UnAsyncLoading.cpp:2736
						Linker->SetIOMode( TRUE, TRUE );
						Linker->Precache( Export->SerialOffset, Export->SerialSize2 );
						Linker->SetIOMode( FALSE, FALSE );
					}
					FAsyncLoadQueueEntry* Entry = new(IOQueue) FAsyncLoadQueueEntry;
					Entry->Type = 1;
					Entry->Group = Group;
					Entry->Index = Group->NumPendingScheduled - 1;
					Entry->Object = &Pending;
					if( IOQueue.Num() >= PORT3240_MAX_QUEUED_PRECACHES )
					{
						return;
					}
				}
			}
		}

		// the records
		while( Group->NumRequestsScheduled < Group->Requests.Num() )
		{
			const INT RecordIndex = Group->NumRequestsScheduled++;
			if( bUseTimeLimit )
			{
				FAsyncLoadRequestRecord* Record = Group->Requests(RecordIndex);
				FArchive* Ar = (FArchive*)Record->Archive;
				Ar->SetIOMode( TRUE, TRUE );
				Ar->Precache( Record->Offset, Record->Size );
				Ar->SetIOMode( FALSE, FALSE );
			}
			FAsyncLoadQueueEntry* Entry = new(IOQueue) FAsyncLoadQueueEntry;
			Entry->Type = 0;
			Entry->Group = Group;
			Entry->Index = RecordIndex;
			Entry->Object = NULL;
			if( !bNoScheduler && IOQueue.Num() >= PORT3240_MAX_QUEUED_PRECACHES )
			{
				return;	// PORT3240: retail 0x109D49FA (jge to the epilogue, not just out of the record loop)
			}
		}
	}
}

/**
 * 0x109D42F0: preloads the objects the requests created (UObject::GObjLoaded). With a time limit the next ten objects are
 * precached ahead; an object is preloaded as soon as its data is in, objects that are not UStructs / class default objects
 * are loaded in time slices (UObject::IncrementalSerialize).
 */
UBOOL FAsyncLoadManager::PreloadObjects()
{
	INT AheadIndex = PreLoadIndex;
	INT Outstanding = 0;
	if( AheadIndex >= UObject::GObjLoaded.Num() )
	{
		return PreLoadIndex >= UObject::GObjLoaded.Num();
	}
	for(;;)
	{
		if( IsTimeExceeded() )
		{
			return PreLoadIndex >= UObject::GObjLoaded.Num();
		}
		if( bUseTimeLimit && AheadIndex < UObject::GObjLoaded.Num() )
		{
			do
			{
				if( Outstanding >= 10 )
				{
					break;
				}
				UObject* Ahead = UObject::GObjLoaded(AheadIndex);
				if( Ahead->HasAnyFlags( RF_NeedLoad ) )
				{
					ULinkerLoad* Linker = Ahead->_Linker;
					checkf( Linker->bHasFinishedInitialization, TEXT("Loader->bHasFinishedInitialization") );		// UnAsyncLoading.cpp:2513
					Linker->Loader->SetIOMode( TRUE, TRUE );
					FObjectExport& AheadExport = Linker->ExportMap( Ahead->_LinkerIndex );
					Linker->Precache( AheadExport.SerialOffset, AheadExport.SerialSize2 );
					Linker->Loader->SetIOMode( FALSE, FALSE );
					Outstanding++;
				}
				AheadIndex++;
			}
			while( AheadIndex < UObject::GObjLoaded.Num() );
		}

		UObject* Object = UObject::GObjLoaded( PreLoadIndex );
		checkf( Object && Object->GetLinker(), TEXT("Object && Object->GetLinker()") );		// UnAsyncLoading.cpp:2522
		ULinkerLoad* Linker = Object->GetLinker();
		if( !bUseTimeLimit && !Object->HasAnyFlags( RF_IncrementalSerializing ) )
		{
			Linker->Preload( Object );
		}
		else if( Object->HasAnyFlags( RF_NeedLoad ) )
		{
			FObjectExport& Export = Linker->ExportMap( Object->_LinkerIndex );
			checkf( Export._Object == Object, TEXT("Export._Object==Object") );			// UnAsyncLoading.cpp:2538
			if( bUseTimeLimit )
			{
				CurrentObject = Object;
				CurrentState = TEXT("precaching");
				Linker->Loader->SetIOMode( TRUE, TRUE );
				if( !Linker->Precache( Export.SerialOffset, Export.SerialSize2 ) )
				{
					for(;;)
					{
						appSleep( (FLOAT)( TimeLimit * 0.3333333333333333 ) );
						if( IsTimeExceeded() )
						{
							Linker->Loader->SetIOMode( FALSE, FALSE );
							return FALSE;
						}
						if( Linker->Precache( Export.SerialOffset, Export.SerialSize2 ) )
						{
							break;
						}
					}
				}
			}
			CurrentState = TEXT("preloading");
			if( Object->IsA( UStruct::StaticClass() ) || Object->HasAnyFlags( RF_ClassDefaultObject ) )
			{
				Linker->Preload( Object );
			}
			else
			{
				if( !Object->HasAnyFlags( RF_ClassDefaultObject | RF_IncrementalSerializing ) )
				{
					Object->StartIncrementalSerialize();
				}
				if( !Object->IncrementalSerialize( Linker, TimeLimit, 0 ) )
				{
					Linker->Loader->SetIOMode( FALSE, FALSE );
					return FALSE;
				}
			}
			Object->ClearFlags( RF_NeedLoad );
			Linker->Loader->SetIOMode( FALSE, FALSE );
			Outstanding--;
		}
		PreLoadIndex++;
		if( PreLoadIndex >= UObject::GObjLoaded.Num() )
		{
			return TRUE;
		}
	}
}

/** 0x109D4A30 */
UBOOL FAsyncLoadManager::PostLoadObjects()
{
	while( PostLoadIndex < UObject::GObjLoaded.Num() )
	{
		if( IsTimeExceeded() )
		{
			break;
		}
		UObject* Object = UObject::GObjLoaded( PostLoadIndex++ );
		checkf( Object, TEXT("Object") );		// UnAsyncLoading.cpp:2910
		Object->ConditionalPostLoad();
		CurrentObject = Object;
		CurrentState = TEXT("postloading");
	}
	return PostLoadIndex >= UObject::GObjLoaded.Num();
}

/** 0x109D2EA0 */
UBOOL FAsyncLoadManager::FinishObjects()
{
	if( LoadingGroup )
	{
		CurrentObject = NULL;
		CurrentState = TEXT("finishing all objects");
		for( INT ObjectIndex = 0; ObjectIndex < UObject::GObjConstructedDuringAsyncLoading.Num(); ObjectIndex++ )
		{
			UObject::GObjConstructedDuringAsyncLoading(ObjectIndex)->ClearFlags( RF_AsyncLoading );
		}
		UObject::GObjConstructedDuringAsyncLoading.Empty();
		UObject::GObjLoaded.Empty();
		PreLoadIndex = 0;
		PostLoadIndex = 0;
	}
	return TRUE;
}

/** 0x109D0DA0 */
UBOOL FAsyncLoadManager::FinishNextRequest( FAsyncLoadGroup* Group )
{
	if( Group->NumFinished < Group->Requests.Num() )
	{
		FAsyncLoadRequestRecord* Record = Group->Requests( Group->NumFinished++ );
		checkText( Record->bLoading, "Request.bLoading" );		// UnAsyncLoading.cpp:2062
		FAsyncLoadObject* Request = Record->Request;
		Request->Finish();
		RequestMap.Remove( Request );
		if( Request->ShouldDelete() )
		{
			delete Request;
		}
		Record->Request = NULL;
	}
	return Group->NumFinished >= Group->Requests.Num();
}

/** 0x109D2E40 */
void FAsyncLoadManager::ReleaseGroup( FAsyncLoadGroup* Group )
{
	for( INT RecordIndex = 0; RecordIndex < Group->Requests.Num(); RecordIndex++ )
	{
		delete Group->Requests(RecordIndex);
	}
	Group->Requests.Empty();
	Group->Pending.Empty();
	if( CurrentGroup == Group )
	{
		CurrentGroup = NULL;
	}
	delete Group;
}

/**
 * The lazy-load part of the exe's async loader (0x109D5310). The groups are served one after the other; the precache work of
 * the groups sits in IOQueue (at most 20 entries ahead). The head entry is either the first serialize of a record (the request
 * reads its data and creates objects) or a pending object (created and loaded here). Once everything a group needs is loaded
 * the objects that were created are preloaded / post loaded (PreloadObjects / PostLoadObjects, resumable), the requests are
 * finished and the group is released - or, inside an open load scope, handed to FinishLoadedGroups (EndLoad).
 *
 * @param	bInUseTimeLimit	whether InTimeLimit is used (FlushAsyncLoading passes FALSE and runs to the end)
 * @param	InTimeLimit		soft limit in seconds
 * @return	TRUE when no group is left
 */
// PORT3240: retail 0x11C5A25A (type 4: DWORD counter) / 0x11C5A27A (type 0: cycle counter)
DECLARE_DWORD_COUNTER_STAT(TEXT("Streaming Objects"),STAT_StreamingObjects,STATGROUP_Streaming);
DECLARE_CYCLE_STAT(TEXT("Object Stream Time"),STAT_ObjectStreamTime,STATGROUP_Streaming);

UBOOL FAsyncLoadManager::Tick( UBOOL bInUseTimeLimit, DOUBLE InTimeLimit )
{
	// PORT3240: retail 0x109D5344: nothing queued, nothing to do (and nothing logged)
	if( Groups.Num() == 0 )
	{
		return TRUE;
	}

	// PORT3240: retail 0x109D535A / 0x109D5374: scope cycle counter + count of outstanding requests (exe this+28, the request map count)
	SCOPE_CYCLE_COUNTER(STAT_ObjectStreamTime);
	INC_DWORD_STAT_BY(STAT_StreamingObjects, RequestMap.Num());

	// PORT3240: retail 0x109D5344-0x109D53A1 has no re-entrancy test: it only sets GIsAsyncLoading (dword_123A6438, 0x109D539B),
	// which makes a FlushAsyncLoading from inside the pass return at once ("Already async loading", 0x109D69F0). bInTick is unused.
	TimeLimit = InTimeLimit;
	bUseTimeLimit = bInUseTimeLimit;
	GIsAsyncLoading = TRUE;
	bTimeExceeded = FALSE;
	StartTime = appSeconds();

	// a plain flush starts the groups once up front (exe v39)
	const UBOOL bPlainFlush = !bUseTimeLimit && !GPort3240LazyLoadFlushInBeginLoad;
	if( bPlainFlush )
	{
		StartGroups();
	}

	while( Groups.Num() > 0 )
	{
		FAsyncLoadGroup* Group = Groups(0);
		UBOOL bContinue = TRUE;		// exe v9
		UBOOL bRunQueue = FALSE;
		if( !Group->bLoading || IOQueue.Num() == 0 )
		{
			StartGroups();
			Group = Groups(0);
		}

		if( Group->NumLoaded < Group->Requests.Num() || ( bUseTimeLimit && Group->NumPendingLoaded < Group->Pending.Num() ) )
		{
			// the group still has records / pending objects to load
			bRunQueue = TRUE;
		}
		else
		{
			if( Group->Requests.Num() != 0 )
			{
				// everything the group needs is loaded: preload / post load the objects it created
				UObject::GObjBeginLoadCount++;
				bContinue = PreloadObjects();
				if( bContinue )
				{
					bContinue = PostLoadObjects();
					if( bContinue )
					{
						bContinue = FinishObjects();
					}
				}
				UObject::GObjBeginLoadCount--;
			}
			if( !bContinue )
			{
				break;
			}

			// finish the requests of the group (inside an open load scope the group is finished by EndLoad)
			CurrentObject = NULL;
			CurrentState = TEXT("LoadEnd");
			if( !UObject::GObjBeginLoadCount && !FinishNextRequest( Group ) )
			{
				do
				{
					if( !bContinue )
					{
						break;
					}
					if( ( ++GFinishToggle & 1 ) == 0 )
					{
						bContinue = !IsTimeExceeded();
					}
				}
				while( !FinishNextRequest( Group ) );
				if( !bContinue )
				{
					break;
				}
			}

			if( UObject::GObjBeginLoadCount )
			{
				FinishedGroups.AddItem( Group );
			}
			else
			{
				ReleaseGroup( Group );
			}
			Groups.Remove( 0 );
			for( INT ObjectIndex = 0; ObjectIndex < UObject::GObjConstructedDuringAsyncLoading.Num(); ObjectIndex++ )
			{
				UObject::GObjConstructedDuringAsyncLoading(ObjectIndex)->ClearFlags( RF_AsyncLoading );
			}
			UObject::GObjConstructedDuringAsyncLoading.Empty();

			if( GPort3240LazyLoadFlushInBeginLoad )
			{
				// the restricted flush pass serves a single group
				break;
			}
			bRunQueue = TRUE;
		}

		if( bRunQueue )
		{
			if( IOQueue.Num() <= 0 )
			{
				continue;
			}
			UObject::GObjBeginLoadCount++;
			for(;;)
			{
				const FAsyncLoadQueueEntry Entry = IOQueue(0);
				UBOOL bEntryDone = TRUE;		// exe v37
				if( Entry.Type == 1 )
				{
					// an object the requests need: create it, precache its data, load it
					FAsyncLoadPendingObject* Pending = (FAsyncLoadPendingObject*)Entry.Object;
					ULinkerLoad* PendingLinker = (ULinkerLoad*)Pending->Linker;
					UObject* Object = PendingLinker->CreateExport( Pending->ExportIndex );
					if( Object == NULL )
					{
						// PORT3240: the export is not created in this context (the exe dereferences it)
						Entry.Group->NumPendingLoaded++;
					}
					else
					{
					ULinkerLoad* Linker = Object->_Linker;
					checkf( Linker->bHasFinishedInitialization, TEXT("Loader->bHasFinishedInitialization") );		// UnAsyncLoading.cpp:2302
					if( Object->HasAnyFlags( RF_NeedLoad ) )
					{
						FObjectExport* Export = (FObjectExport*)Pending->Export;
						CurrentObject = Object;
						CurrentState = TEXT("Precache");
						UBOOL bPrecached = TRUE;
						if( bUseTimeLimit )
						{
							Linker->Loader->SetIOMode( TRUE, TRUE );
							bPrecached = Linker->Precache( Export->SerialOffset, Export->SerialSize2 );
						}
						if( !bPrecached )
						{
							// wait a third of the budget at a time for the data
							for(;;)
							{
								appSleep( (FLOAT)( TimeLimit * 0.3333333333333333 ) );
								if( ( appSeconds() - StartTime ) > TimeLimit )
								{
									break;
								}
								if( Linker->Precache( Export->SerialOffset, Export->SerialSize2 ) )
								{
									bPrecached = TRUE;
									break;
								}
							}
							if( !bPrecached )
							{
								debugf( NAME_DevStreaming, TEXT("FAsyncObject: Preload %s is not Precached yet"), *Object->GetFullName() );
								bEntryDone = FALSE;
							}
						}
						if( bPrecached )
						{
							CurrentState = TEXT("CachedPreloading");
							if( Object->IsA( UStruct::StaticClass() ) || Object->HasAnyFlags( RF_ClassDefaultObject ) )
							{
								Linker->Preload( Object );
							}
							else
							{
								if( !Object->HasAnyFlags( RF_ClassDefaultObject | RF_IncrementalSerializing ) )
								{
									Object->StartIncrementalSerialize();
								}
								if( !Object->IncrementalSerialize( Linker, TimeLimit, 0 ) )
								{
									bEntryDone = FALSE;
								}
							}
						}
						Linker->Loader->SetIOMode( FALSE, FALSE );
					}
					if( !bEntryDone )
					{
						IsTimeExceeded();
						bContinue = FALSE;
						UObject::GObjBeginLoadCount--;
						break;
					}
					Object->ClearFlags( RF_NeedLoad );
					Entry.Group->NumPendingLoaded++;
					}
				}
				else if( Entry.Type == 0 )
				{
					// first serialize of a record: the request reads its data
					FAsyncLoadRequestRecord* Record = Entry.Group->Requests( Entry.Index );
					LoadingGroup = Entry.Group;
					CurrentObject = NULL;
					CurrentState = TEXT("FirstSerialize");
					FArchive* Ar = (FArchive*)Record->Archive;
					if( !Ar->Precache( Record->Offset, Record->Size ) )
					{
						debugf( NAME_DevStreaming, TEXT("FAsyncObject: FirstSerialize offset %d,%d is not Precached"), Record->Offset, Record->Size );
					}
					IncrementalSerializeStartSlice( bUseTimeLimit );
					if( !Record->Request->Tick( TimeLimit ) )
					{
						IsTimeExceeded();
						bContinue = FALSE;
						UObject::GObjBeginLoadCount--;
						break;
					}
					Record->bLoading = 1;
					Entry.Group->NumLoaded++;
					if( GPort3240LazyLoadFlushInBeginLoad )
					{
						IOQueue.Remove( 0 );
						PreloadObjects();
						PostLoadObjects();
						FinishObjects();
						bContinue = FALSE;
						UObject::GObjBeginLoadCount--;
						break;
					}
				}
				else
				{
					bEntryDone = FALSE;
				}

				if( bEntryDone )
				{
					IOQueue.Remove( 0 );
					if( !bPlainFlush )
					{
						StartGroups();
					}
					bContinue = !IsTimeExceeded();
					if( bContinue && bPlainFlush && IOQueue.Num() > 0 )
					{
						continue;
					}
				}
				UObject::GObjBeginLoadCount--;
				break;
			}
			if( !bContinue )
			{
				break;
			}
		}
	}

	// exe LABEL_95
	if( Groups.Num() == 0 || !bUseTimeLimit )
	{
		checkf( UObject::GObjLoaded.Num() == 0, TEXT("UObject::GObjLoaded.Num() == 0") );										// UnAsyncLoading.cpp:2405
		checkText( Groups.Num() > 0 || IOQueue.Num() == 0, "Requests.Num() > 0 || PrecachedObjects.Num() == 0" );		// UnAsyncLoading.cpp:2406
		LoadingGroup = NULL;
		UObject::DissociateImportsAndForcedExports();	// 0x1099E5F0
	}
	GIsAsyncLoading = FALSE;
	CurrentObject = NULL;
	CurrentState = NULL;
	// PORT3240: retail 0x109D5B0F: only a pass without a time limit (FlushAsyncLoading) logs its duration
	if( !bUseTimeLimit )
	{
		LogFlushObjectStreaming( StartTime );
	}
	return Groups.Num() == 0;
}

/**
 * The finish phase (0x109D4250), run at the end of UObject::EndLoad when no load is in progress: the groups that were completed
 * while a load scope was open are finished (every request: Finish publishes the result and sends the script events) and released.
 */
void FAsyncLoadManager::FinishLoadedGroups()
{
	if( UObject::GObjBeginLoadCount != 0 || bInFinish )
	{
		return;
	}
	bInFinish = TRUE;
	for( INT GroupIndex = 0; GroupIndex < FinishedGroups.Num(); GroupIndex++ )
	{
		FAsyncLoadGroup* Group = FinishedGroups(GroupIndex);
		while( !FinishNextRequest( Group ) )
		{
		}
		ReleaseGroup( Group );
	}
	FinishedGroups.Empty();
	bInFinish = FALSE;
}

/** UObject::ProcessAsyncLoading / FlushAsyncLoading hook (UnAsyncLoading.cpp). */
UBOOL ProcessLazyLoadRequests( UBOOL bUseTimeLimit, FLOAT TimeLimit )
{
	return GLazyLoadAsyncManager.Tick( bUseTimeLimit, TimeLimit );
}

/** Hook of the end of UObject::EndLoad (exe 0x109AC8D0 -> 0x109D4250). */
void FinishLazyLoadRequests()
{
	GLazyLoadAsyncManager.FinishLoadedGroups();
}

INT GetPendingLazyLoadGroups()
{
	return GLazyLoadAsyncManager.GetGroupCount();
}

/*-----------------------------------------------------------------------------
	Net package filter (0x1235DEE0): packages named in [Engine.Engine] NetPackages. 3240's UPackageMap::Compute (0x10A26B00)
	and UPackage helpers (0x10A24F10) test a package against it; those engine functions still have to be ported.
-----------------------------------------------------------------------------*/

TMap<FString,INT> GNetPackageFilter3240;

/** 0x109CA310: add or update an entry (case-insensitive key). */
void SetNetPackageFilter( const TCHAR* PackageName, INT Value )
{
	GNetPackageFilter3240.Set( PackageName, Value );
}

/*-----------------------------------------------------------------------------
	CreatePackage with the 3240 language-suffix trim (0x109ABC70 = UObject::CreatePackage in the exe).
-----------------------------------------------------------------------------*/

/** 0x123D2710: when set the "_int" / "_kor" / "_chn" suffix stays on the package name. */
UBOOL GKeepPackageLanguageSuffix = FALSE;

/**
 * Kept for the recomp callers: UObject::CreatePackage (which, like the exe's 0x109ABC70, trims a _int/_kor/_chn suffix unless
 * GKeepPackageLanguageSuffix).
 */
UPackage* CreatePackage3240( UObject* InOuter, const TCHAR* PackageName )
{
	// PORT3240: the trim now lives in UObject::CreatePackage itself (retail 0x109ABCC4, every caller gets it); trimming here as
	// well would strip two suffixes ("Foo_int_kor"), the exe strips one.
	return UObject::CreatePackage( InOuter, PackageName );
}

/*-----------------------------------------------------------------------------
	FStatNotifyProvider_File access for the Huxley XML stat provider (its own class mirrors the layout).
-----------------------------------------------------------------------------*/

#if STATS
/** 0x10A1F190: FStatNotifyProvider_File::Init on a provider object of identical layout. */
UBOOL StatNotifyProviderFile_Init( void* Provider )
{
	return ((FStatNotifyProvider_File*)Provider)->FStatNotifyProvider_File::Init();
}
#else
UBOOL StatNotifyProviderFile_Init( void* Provider )
{
	return FALSE;
}
#endif
