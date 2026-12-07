/*=============================================================================
	Port3240_smstreaming.cpp: Webzen static mesh streaming (UStaticMeshComponent + StreamData).

	Written from HuxleyMMOGame.exe (2010-06-21); spec with every address in Docs/SMSTREAMING-SPEC.md.
	A bUseStreaming component keeps only its SavedBounds at package load; the payload {UStaticMesh* Mesh;
	TArray<FStaticMeshComponentLODInfo> LODData} stays in the package (StreamData: DataOffset/DataSize/Archive)
	and is requested through GLazyLoadAsyncManager when the viewer comes within CachedCullDistance
	(UpdateStreaming, called every tick for every registered streamable). A component without a mesh is not
	valid, so it is not attached: far city meshes are not in the scene at all.
=============================================================================*/

#include "EnginePrivate.h"
#include "UnLazyLoad3240.h"

/** exe 0x12362F7C: static mesh streaming on (console TOGGLESMSTREAMING / TOGGLESMSTREAM). */
UBOOL GStaticMeshStreamingEnabled = TRUE;
/** exe 0x12362F98: defer the payload at load instead of reading it inline (cleared by UStaticMeshComponent::Serialize for non-streaming components). */
UBOOL GStaticMeshStreamDeferPayload = TRUE;
/** exe 0x123DAC08: the first half second of world time - stream-in distances are halved. Set by UWorld::Tick before the streamables update. */
UBOOL GStreamingFirstHalfSecond = FALSE;
/** exe 0x123DC0E0: counts UpdateStreaming calls of in-range components without a mesh; every third one updates its load priority. */
static DWORD GStreamPriorityCounter = 0;

/** The payload (exe: 16 bytes, zero filled). */
struct FStaticMeshStreamPayload
{
	UStaticMesh*							Mesh;
	TArray<FStaticMeshComponentLODInfo>		LODData;
	FStaticMeshStreamPayload() : Mesh(NULL) {}
};

static FStaticMeshStreamPayload* GetPayload( FStaticMeshStreamData& StreamData ) { return (FStaticMeshStreamPayload*)StreamData.Data; }

/** exe 0x10C2E820 (StreamData slot 3) -> 0x10C2E480: read/write the payload. */
static void SerializeStreamPayload( FStaticMeshStreamData& StreamData, FArchive& Ar )
{
	FStaticMeshStreamPayload* Payload = GetPayload( StreamData );
	if( !Payload )
	{
		Payload = new FStaticMeshStreamPayload;
		StreamData.Data = Payload;
	}
	Ar << Payload->Mesh;
	Ar << Payload->LODData;
	// PORT3240: exe 0x10C2E480 also inits every payload LOD light map here (vtable +16); done once in StreamSetStaticMesh instead
}

/** exe 0x10C2EC80 (StreamData slot 1): the payload is in - give the owner its LOD data and mesh (reattaches it). */
static void OnStreamLoaded( FStaticMeshStreamData& StreamData )
{
	FStaticMeshStreamPayload* Payload = GetPayload( StreamData );
	check( Payload );		// exe: ".\Src\UnStaticMesh.cpp":1642
	UStaticMeshComponent* Owner = StreamData.Owner;
	if( Payload->Mesh && Owner )
	{
		Owner->LODData = Payload->LODData;
		Owner->StreamSetStaticMesh( Payload->Mesh );
	}
}

/** exe 0x10C2CD80 (StreamData slot 2): the payload went away. */
static void OnStreamReleased( FStaticMeshStreamData& StreamData )
{
	UStaticMeshComponent* Owner = StreamData.Owner;
	check( Owner );		// exe: ".\Src\UnStaticMesh.cpp":1652
	if( Owner->bUseStreaming )
	{
		Owner->StreamSetStaticMesh( NULL );
		Owner->LODData.Empty();
	}
}

/** Frees the payload memory (exe 0x10C2D820 + appFree). */
static void FreeStreamPayload( FStaticMeshStreamData& StreamData )
{
	FStaticMeshStreamPayload* Payload = GetPayload( StreamData );
	if( Payload )
	{
		delete Payload;
		StreamData.Data = NULL;
	}
}

/**
 * PORT3240: retail 0x10C19920 / 0x10C19B30 (the two request Ticks are the same code, the record at +0x10 has DataOffset +8,
 * DataSize +0xC, Archive +0x10 and the payload serializer at vtable slot 3): the first half of a payload request's time slice.
 * With a budget the archive is switched to async IO (locked) for the slice, then the payload range is precached; while the IO is
 * pending the thread sleeps in thirds of the budget, and when the budget runs out first the slice is over (0x10999D60) and the
 * request is ticked again next pass. Returns whether the payload is to be read now (0x1099B800 on the request's Context, stage 0).
 */
static UBOOL BeginStreamPayloadSlice( FHuxleyAsyncLazyLoad* Context, FArchive* Ar, INT DataOffset, INT DataSize, DOUBLE TimeLimit )
{
	// PORT3240: retail 0x10C1993D: async IO only while a budget is given
	if( TimeLimit > 0.0 )
	{
		Ar->SetIOMode( TRUE, TRUE );
	}
	// PORT3240: retail 0x10C1994C (inlined appSeconds): the start of this request's precache wait
	const DOUBLE StartTime = appSeconds();
	// PORT3240: retail 0x10C1998D: precache the payload range
	if( !Ar->Precache( DataOffset, DataSize ) )
	{
		// PORT3240: retail 0x10C19997: sleep a third of the budget per try (appSleep(0) without a budget: wait until it is in)
		const FLOAT SleepTime = (FLOAT)( TimeLimit * ( 1.0 / 3.0 ) );
		for( ;; )
		{
			appSleep( SleepTime );
			// PORT3240: retail 0x10C199B4..0x10C199FB: budget used up before the IO finished - end the slice (0x10999D60)
			if( TimeLimit > 0.0 && appSeconds() - StartTime > TimeLimit )
			{
				IncrementalSerializeBegin( Context );
				break;
			}
			// PORT3240: retail 0x10C19A0F
			if( Ar->Precache( DataOffset, DataSize ) )
			{
				break;
			}
		}
	}
	// PORT3240: retail 0x10C19A30: 0x1099B800( Context, Ar, 0, TimeLimit ) - FALSE when the slice is over
	return IncrementalSerializeTick( Context, Ar, 0, TimeLimit );
}

/** PORT3240: retail 0x10C19A54..0x10C19A6B: back to sync IO (unconditional), TRUE when the slice did not run out (0x10999D80). */
static UBOOL EndStreamPayloadSlice( FArchive* Ar )
{
	Ar->SetIOMode( FALSE, FALSE );
	return IncrementalSerializeIsIdle();
}

/**
 * The hook the exe registers in the package archive while a streaming payload is deferred (52 bytes, vtable 0x11DB7D18, ctor 0x10C15290).
 * An empty bulk data object (GetElementSize 0x10C152B0 returns 0, SerializeElement 0x10C152C0 asserts): its only purpose is slot 4,
 * DetachFromArchive 0x10C1FCB0 - when the archive is closed the payload is read first (if it was asked for), so the stream never
 * reads through a dead archive.
 */
class FStreamDataBulkHook : public FUntypedBulkData
{
public:
	FStaticMeshStreamData* StreamData;
	FStreamDataBulkHook( FStaticMeshStreamData* InStreamData ) : StreamData( InStreamData ) {}
	virtual INT GetElementSize() const { return 0; }
	virtual void SerializeElement( FArchive& Ar, void* Data, INT ElementIndex ) { check(FALSE); }		// exe: UnStaticMesh.cpp:3247
	virtual void DetachFromArchive( FArchive* Ar, UBOOL bEnsureBulkDataIsLoaded )
	{
		FStaticMeshStreamData& SD = *StreamData;
		if( bEnsureBulkDataIsLoaded && !SD.bLoaded && SD.Archive && SD.DataOffset && !SD.AsyncLoadObject )
		{
			FArchive* PayloadAr = (FArchive*)SD.Archive;
			const INT SavedPos = PayloadAr->Tell();
			PayloadAr->Seek( SD.DataOffset );
			UObject::BeginLoad();
			SerializeStreamPayload( SD, *PayloadAr );
			UObject::EndLoad();
			SD.bLoaded = TRUE;
			PayloadAr->Seek( SavedPos );
			OnStreamLoaded( SD );
		}
		SD.Archive = NULL;
	}
};

/**
 * The SMC streaming request (exe vtable 0x11DB7D9C, ctor 0x10C198F0, 24 bytes: StreamData at +0x10, bReturnPos at +0x14).
 * Tick (0x10C19920) reads the payload, Finish (0x10C19A80) publishes it; the destructor (0x10C19AC0) clears StreamData.AsyncLoadObject.
 */
struct FStaticMeshStreamRequest : public FAsyncLoadObject
{
	FStaticMeshStreamData*	StreamData;
	UBOOL					bReturnPos;

	FStaticMeshStreamRequest( FStaticMeshStreamData* InStreamData, UBOOL bInReturnPos )
	:	StreamData( InStreamData )
	,	bReturnPos( bInReturnPos )
	{
		Context.SavedPos = 0;
		Context.SavedIndex = 0;
		Group = NULL;
	}
	virtual ~FStaticMeshStreamRequest()
	{
		if( StreamData )
		{
			StreamData->AsyncLoadObject = NULL;
		}
	}
	/** exe 0x10C19920: one time slice. FALSE (ticked again next pass) while the payload range is not precached within the budget. */
	virtual UBOOL Tick( DOUBLE TimeLimit )
	{
		// PORT3240: the exe dereferences StreamData->Archive unchecked; it is NULL when the package archive was closed (the bulk
		// hook only reads the payload itself when no request is pending) - nothing to read then, as before.
		if( !StreamData || !StreamData->Archive )
		{
			return TRUE;
		}
		FArchive* Ar = (FArchive*)StreamData->Archive;
		// PORT3240: retail 0x10C1993D..0x10C19A37: async IO, precache wait in thirds of the budget, 0x1099B800 stage 0
		if( BeginStreamPayloadSlice( &Context, Ar, StreamData->DataOffset, StreamData->DataSize, TimeLimit ) )
		{
			// PORT3240: retail 0x10C19A39..0x10C19A52: Seek( DataOffset ), StreamData slot 3 (0x10C2E820) reads the payload
			Ar->Seek( StreamData->DataOffset );
			SerializeStreamPayload( *StreamData, *Ar );
		}
		// PORT3240: retail 0x10C19A54..0x10C19A6B: SetIOMode( FALSE, FALSE ), return 0x10999D80
		return EndStreamPayloadSlice( Ar );
	}
	/** exe 0x10C19A80. */
	virtual void Finish()
	{
		if( StreamData && StreamData->Data )
		{
			StreamData->bLoaded = TRUE;
			OnStreamLoaded( *StreamData );
		}
	}
	virtual UObject* GetOwner()
	{
		return StreamData ? StreamData->Owner : NULL;
	}
	/** exe vtable slot 5 (0x10C19910 -> StreamData vtable slot 4, 0x10C25720): the objects the component needs precached (its
	    PrecacheObjectInfos) are appended to the group's pending list; the async load manager creates and loads them with the request. */
	virtual void CollectPrecacheEntries( void* Entries )
	{
		if( StreamData && StreamData->Owner && Entries )
		{
			TArray<FPrecacheObject>& Pending = *(TArray<FPrecacheObject>*)Entries;
			const TArray<FPrecacheObject>& Infos = StreamData->Owner->PrecacheObjectInfos;
			if( &Pending != &Infos )
			{
				for( INT InfoIndex = 0; InfoIndex < Infos.Num(); InfoIndex++ )
				{
					Pending.AddItem( Infos(InfoIndex) );
				}
			}
		}
	}
};

/** exe 0x10C1F630 StreamData::Load( bReturnPos, bAsync ). */
static void LoadStreamData( FStaticMeshStreamData& StreamData, UBOOL bReturnPos, UBOOL bAsync )
{
	if( StreamData.bLoaded )
	{
		return;
	}
	FArchive* Ar = (FArchive*)StreamData.Archive;
	if( !Ar || !StreamData.DataOffset || StreamData.AsyncLoadObject )
	{
		return;
	}
	if( bAsync )
	{
		FStaticMeshStreamRequest* Request = new FStaticMeshStreamRequest( &StreamData, bReturnPos );
		StreamData.AsyncLoadObject = Request;
		GLazyLoadAsyncManager.QueueRead( Request, Ar, StreamData.DataOffset, StreamData.DataSize, 0 );
	}
	else
	{
		const INT SavedPos = Ar->Tell();
		Ar->Seek( StreamData.DataOffset );
		UObject::BeginLoad();								// exe 0x1099BF50 / 0x109AC8D0 load scope
		SerializeStreamPayload( StreamData, *Ar );
		UObject::EndLoad();
		StreamData.bLoaded = TRUE;
		if( bReturnPos )
		{
			Ar->Seek( SavedPos );
		}
		OnStreamLoaded( StreamData );
	}
}

/*-----------------------------------------------------------------------------
	UStaticMeshComponent streaming
-----------------------------------------------------------------------------*/

void UStaticMeshComponent::UpdateOccluderState()
{
	Super::UpdateOccluderState();
	if( IsOccluder == 2 && StaticMesh && StaticMesh->NeverOcclude )
	{
		bUseAsOccluder = FALSE;
	}
}

UBOOL UStaticMeshComponent::IsStreamable()
{
	return bUseStreaming;
}

void UStaticMeshComponent::ResetStreaming()
{
	StreamIn( FALSE );
}

void UStaticMeshComponent::StreamIn( UBOOL bAsync )
{
	if( GStaticMeshStreamingEnabled && StaticMesh == NULL && StreamData.AsyncLoadObject == NULL )
	{
		StreamData.Owner = this;
		LoadStreamData( StreamData, FALSE, bAsync );
	}
}

void UStaticMeshComponent::StreamOut()
{
	if( ( StaticMesh || StreamData.AsyncLoadObject ) && bUseStreaming && GIsGame && !GIsEditor )
	{
		if( StreamData.Archive && StreamData.DataOffset &&
			( !StreamData.AsyncLoadObject || GLazyLoadAsyncManager.CancelRequest( (FAsyncLoadObject*)StreamData.AsyncLoadObject ) ) )
		{
			FreeStreamPayload( StreamData );
			StreamData.bLoaded = FALSE;
			StreamData.Owner = this;
			OnStreamReleased( StreamData );
		}
	}
}

void UStaticMeshComponent::StreamSetStaticMesh( UStaticMesh* NewMesh )
{
	if( StaticMesh == NewMesh )
	{
		return;
	}
	if( NewMesh )
	{
		InitResources();		// exe 0x10C176B0: every LOD's light map ->InitResources (vtable +16)
	}
	if( Owner )
	{
		FComponentReattachContext ReattachContext( this );
		StaticMesh = NewMesh;
	}
	else
	{
		StaticMesh = NewMesh;
		AActor* OuterActor = Cast<AActor>( GetOuter() );
		if( OuterActor && GWorld )
		{
			OuterActor->AttachComponent( this );
		}
	}
}

/** exe 0x10C6D240: AlphaOverride and a deferred reattach (0x10BC5320 = BeginDeferredReattach). */
static void SetStreamAlpha( UStaticMeshComponent* Component, FLOAT Alpha )
{
	Component->AlphaOverride = Alpha;
	if( GWorld )
	{
		Component->BeginDeferredReattach();
	}
}

void UStaticMeshComponent::UpdateStreaming( APlayerController* Viewer, const FVector& ViewLocation, const FRotator& ViewRotation )
{
	if( LODOwner != NULL || !bUseStreaming )
	{
		return;
	}
	if( GIsEditor && Bounds.SphereRadius == 0.f )
	{
		StreamIn( FALSE );
	}
	const FVector Delta = Bounds.Origin - ViewLocation;
	FLOAT Distance = Delta.Size();
	if( Viewer )
	{
		Distance *= Viewer->LODDistanceFactor;
	}

	UBOOL bInRange;
	if( DetailMode > GSystemSettings.DetailMode )
	{
		bInRange = FALSE;
	}
	else
	{
		FLOAT Threshold = CachedCullDistance;
		if( Threshold == 0.f )
		{
			bInRange = TRUE;
		}
		else
		{
			if( GStreamingFirstHalfSecond )
			{
				Threshold *= 0.5f;
			}
			bInRange = Threshold > Distance;
			// LUNARITE: keep streamed meshes loaded - "camera beyond streaming distance: unload" never fires, so city planters stop
			// flipping to the stand-in with black baked lighting; the detail-level check above still applies. Off with
			// Binaries\d3dx9_31_meshstreaming.off. (live patch: d3dx9 proxy KeepStreamedMeshesLoaded, NOPs the 6-byte jbe at RVA
			// 0x3174C8, retail site 0x10C174C8 in 0x10C173E0)
			static INT bLunariteKeepLoaded = -1;
			if( bLunariteKeepLoaded < 0 )
			{
				bLunariteKeepLoaded = Port3240_IsLunariteFeatureOn(TEXT("d3dx9_31_meshstreaming.off")) ? 1 : 0;
			}
			if( bLunariteKeepLoaded )
			{
				bInRange = TRUE;
			}
		}
	}

	const FLOAT DeltaSeconds = GWorld ? GWorld->GetDeltaSeconds() : 0.f;
	if( bInRange )
	{
		StreamIn( TRUE );
		if( StaticMesh == NULL )
		{
			if( ++GStreamPriorityCounter % 3 == 0 )
			{
				const FVector Forward = ViewRotation.Vector();
				const FLOAT InvDistance = 1.f / Distance;
				const INT Priority = appTrunc( ( ( Forward | Delta ) * InvDistance + 1.5f ) * ( Bounds.SphereRadius * InvDistance * 100.f ) );
				if( StreamData.AsyncLoadObject )
				{
					GLazyLoadAsyncManager.SetPriority( (FAsyncLoadObject*)StreamData.AsyncLoadObject, Priority );
				}
			}
		}
		if( StaticMesh != NULL && AlphaOverride < 1.f )
		{
			SetStreamAlpha( this, Min( 1.f, AlphaOverride + DeltaSeconds ) );
		}
	}
	else
	{
		if( AlphaOverride <= 0.f )
		{
			StreamOut();
		}
		else
		{
			SetStreamAlpha( this, Max( 0.f, AlphaOverride - DeltaSeconds ) );
		}
	}
}

/**
 * exe 0x10C2F2C0 (StreamData slot 0): retail UStaticMeshComponent has no BeginDestroy override; the StreamData member destructor
 * releases the request. A request that is already being loaded keeps running, so it is detached from this component instead.
 */
FStaticMeshStreamData::~FStaticMeshStreamData()
{
	if( AsyncLoadObject )
	{
		FStaticMeshStreamRequest* Request = (FStaticMeshStreamRequest*)AsyncLoadObject;
		if( !GLazyLoadAsyncManager.CancelRequest( Request ) )
		{
			Request->StreamData = NULL;
		}
		AsyncLoadObject = NULL;
	}
	FreeStreamPayload( *this );
	if( DataLoader )
	{
		FStreamDataBulkHook* Hook = (FStreamDataBulkHook*)DataLoader;
		DataLoader = NULL;
		if( Archive )
		{
			// still registered in the package archive: unregister (this clears Archive)
			((FArchive*)Archive)->DetachBulkData( Hook, FALSE );
		}
		delete Hook;
	}
	Archive = NULL;
}

/*-----------------------------------------------------------------------------
	FStaticMeshLODWrapper / FStaticMeshLODArray: the retail UStaticMesh::LODModels element (36 byte wrapper, vtable 0x11DB7D54 / 0x11DB8EC0)
	and its array. Same protocol as the StreamData above, written from 0x10C1F460 (Serialize), 0x10C1F390 (Load), 0x10C2F1E0 (Unload),
	0x10C2F300 (destructor body), 0x10C2EEE0 (slot 3), 0x10C30B10 (new(LODModels)) and 0x10C30C20 (array Serialize).
-----------------------------------------------------------------------------*/

/** exe 0x12362F94 (initial value 1): see FStaticMeshLODArray::Serialize. */
UBOOL GStaticMeshLODDeferPayload = TRUE;

/** The archive hook of a deferred LOD (exe 52 bytes, vtable 0x11DB7D04, ctor 0x10C15200; slot 4 DetachFromArchive 0x10C1FC30). */
class FStaticMeshLODBulkHook : public FUntypedBulkData
{
public:
	FStaticMeshLODWrapper* LOD;
	FStaticMeshLODBulkHook( FStaticMeshLODWrapper* InLOD ) : LOD( InLOD ) {}
	virtual INT GetElementSize() const { return 0; }															// exe 0x10C15220
	virtual void SerializeElement( FArchive& Ar, void* Data, INT ElementIndex ) { check(FALSE); }				// exe 0x10C15230
	virtual void DetachFromArchive( FArchive* Ar, UBOOL bEnsureBulkDataIsLoaded )
	{
		if( bEnsureBulkDataIsLoaded && !LOD->bLoaded && LOD->Archive && LOD->DataOffset && !LOD->AsyncLoadObject )
		{
			FArchive* PayloadAr = LOD->Archive;
			const INT SavedPos = PayloadAr->Tell();
			PayloadAr->Seek( LOD->DataOffset );
			UObject::BeginLoad();
			LOD->SerializeData( *PayloadAr );
			UObject::EndLoad();
			LOD->bLoaded = TRUE;
			PayloadAr->Seek( SavedPos );
			LOD->OnLoaded();
		}
		LOD->Archive = NULL;
	}
};

/** The async request of a deferred LOD (exe vtable 0x11DB7DB4, ctor 0x10C19B00, 24 bytes: LOD at +0x10, bReturnPos at +0x14). Tick 0x10C19B30, Finish 0x10C19C90, destructor 0x10C19CD0. */
struct FStaticMeshLODRequest : public FAsyncLoadObject
{
	FStaticMeshLODWrapper*	LOD;
	UBOOL					bReturnPos;

	FStaticMeshLODRequest( FStaticMeshLODWrapper* InLOD, UBOOL bInReturnPos )
	:	LOD( InLOD )
	,	bReturnPos( bInReturnPos )
	{
		Context.SavedPos = 0;
		Context.SavedIndex = 0;
		Group = NULL;
	}
	virtual ~FStaticMeshLODRequest()
	{
		LOD->AsyncLoadObject = NULL;
	}
	/** exe 0x10C19B30 (same code as FStaticMeshStreamRequest::Tick 0x10C19920 on the LOD wrapper). */
	virtual UBOOL Tick( DOUBLE TimeLimit )
	{
		// PORT3240: the exe does not check Archive (NULL once the package archive was closed with this request pending)
		if( !LOD->Archive )
		{
			return TRUE;
		}
		FArchive* Ar = LOD->Archive;
		// PORT3240: retail 0x10C19B4D..0x10C19C47: async IO, precache wait in thirds of the budget, 0x1099B800 stage 0
		if( BeginStreamPayloadSlice( &Context, Ar, LOD->DataOffset, LOD->DataSize, TimeLimit ) )
		{
			// PORT3240: retail 0x10C19C49..0x10C19C62: Seek( DataOffset ), LOD slot 3 (0x10C2EEE0) reads the render data
			Ar->Seek( LOD->DataOffset );
			LOD->SerializeData( *Ar );
		}
		// PORT3240: retail 0x10C19C64..0x10C19C7B: SetIOMode( FALSE, FALSE ), return 0x10999D80
		return EndStreamPayloadSlice( Ar );
	}
	virtual void Finish()
	{
		if( LOD->Data )
		{
			LOD->bLoaded = TRUE;
			LOD->OnLoaded();
		}
	}
	virtual void CollectPrecacheEntries( void* Entries )			// exe 0x10C19B20
	{
		LOD->CollectPrecacheEntries( Entries );
	}
};

FStaticMeshLODWrapper::FStaticMeshLODWrapper()
:	AsyncLoadObject( NULL )
,	DataOffset( 0 )
,	DataSize( 0 )
,	Archive( NULL )
,	DataLoader( NULL )
,	bLoaded( FALSE )
,	Data( NULL )
,	Owner( NULL )
{
}

/** exe 0x10C2F300 */
FStaticMeshLODWrapper::~FStaticMeshLODWrapper()
{
	if( Archive && DataLoader )
	{
		// still registered in the package archive: unregister (this clears Archive)
		Archive->DetachBulkData( DataLoader, FALSE );
	}
	delete DataLoader;
	DataLoader = NULL;
	delete Data;
}

/** exe 0x10C2EEE0 */
void FStaticMeshLODWrapper::SerializeData( FArchive& Ar )
{
	if( !Data )
	{
		Data = new FStaticMeshRenderData;
	}
	Data->Serialize( Ar, Owner );
}

/** exe 0x10C1F460 */
void FStaticMeshLODWrapper::Serialize( FArchive& Ar )
{
	if( Ar.LicenseeVer() < VER_HUX_STATICMESH_LODSTREAM || !Ar.IsPersistent() || Ar.IsObjectReferenceCollector() || Ar.ShouldSkipBulkData() )
	{
		// inline: the payload is serialized in place
		const UBOOL bWasLoaded = bLoaded;
		SerializeData( Ar );
		if( Ar.IsPersistent() && !Ar.IsObjectReferenceCollector() && !bWasLoaded )
		{
			bLoaded = TRUE;
			OnLoaded();
		}
		return;
	}

	if( Ar.IsLoading() )
	{
		Ar << DataSize;
		DataOffset = Ar.Tell();
		Archive = &Ar;
		if( GStaticMeshLODDeferPayload && !GIsEditor && !GIsUCC && Ar.IsAllowingLazyLoading() )
		{
			// the payload stays in the package; the hook reads it when the archive is closed before it was asked for
			DataLoader = new FStaticMeshLODBulkHook( this );
			Ar.AttachBulkData( NULL, DataLoader );
			Ar.Seek( Ar.Tell() + DataSize );
			return;
		}
		SerializeData( Ar );
		bLoaded = TRUE;
		OnLoaded();
	}
	else if( Ar.IsSaving() )
	{
		// make sure the payload is resident, then a size prefixed block
		Load( TRUE, FALSE );
		const INT SizePos = Ar.Tell();
		INT BlockSize = -1;
		Ar << BlockSize;
		const INT BlockStart = Ar.Tell();
		SerializeData( Ar );
		const INT BlockEnd = Ar.Tell();
		BlockSize = BlockEnd - BlockStart;
		Ar.Seek( SizePos );
		Ar << BlockSize;
		Ar.Seek( BlockEnd );
	}
}

/** exe 0x10C1F390 */
void FStaticMeshLODWrapper::Load( UBOOL bReturnPos, UBOOL bAsync )
{
	if( bLoaded || !Archive || !DataOffset || AsyncLoadObject )
	{
		return;
	}
	if( bAsync )
	{
		FStaticMeshLODRequest* Request = new FStaticMeshLODRequest( this, bReturnPos );
		AsyncLoadObject = Request;
		GLazyLoadAsyncManager.QueueRead( Request, Archive, DataOffset, DataSize, 0 );
	}
	else
	{
		const INT SavedPos = Archive->Tell();
		Archive->Seek( DataOffset );
		UObject::BeginLoad();								// exe 0x1099BF50 / 0x109AC8D0 load scope
		SerializeData( *Archive );
		UObject::EndLoad();
		bLoaded = TRUE;
		if( bReturnPos )
		{
			Archive->Seek( SavedPos );
		}
		OnLoaded();
	}
}

/** exe 0x10C2F1E0 */
void FStaticMeshLODWrapper::Unload()
{
	if( Archive && DataOffset && ( !AsyncLoadObject || GLazyLoadAsyncManager.CancelRequest( (FAsyncLoadObject*)AsyncLoadObject ) ) )
	{
		if( Data )
		{
			delete Data;
		}
		bLoaded = FALSE;
		Data = NULL;
		OnReleased();
	}
}

/** exe 0x10C30B10 */
void* FStaticMeshLODArray::AddLOD( size_t Size )
{
	check( Size == sizeof(FStaticMeshRenderData) );		// exe: UnStaticMesh.cpp:3427
	FStaticMeshLODWrapper* LOD = new FStaticMeshLODWrapper;
	AddRawItem( LOD );
	LOD->bLoaded = TRUE;
	LOD->Data = (FStaticMeshRenderData*)appMalloc( Size );
	return LOD->Data;
}

/** exe 0x10C30C20 */
void FStaticMeshLODArray::Serialize( FArchive& Ar, UObject* Owner, INT NumEagerLODs )
{
	CountBytes( Ar );
	if( Ar.IsLoading() )
	{
		INT NewNum = 0;
		Ar << NewNum;
		Empty( NewNum );
		for( INT LODIndex = 0; LODIndex < NewNum; LODIndex++ )
		{
			// the LODs before the last NumEagerLODs are deferred
			GStaticMeshLODDeferPayload = ( NumEagerLODs != -1 && LODIndex < NewNum - NumEagerLODs );
			FStaticMeshLODWrapper* LOD = new FStaticMeshLODWrapper;
			AddRawItem( LOD );
			if( ( !Ar.IsObjectReferenceCollector() && !Ar.IsCountingMemory() ) || LOD->bLoaded )
			{
				LOD->Owner = Owner;
				LOD->Serialize( Ar );
			}
		}
	}
	else
	{
		Ar << ArrayNum;
		for( INT LODIndex = 0; LODIndex < ArrayNum; LODIndex++ )
		{
			FStaticMeshLODWrapper& LOD = GetLOD( LODIndex );
			if( ( !Ar.IsObjectReferenceCollector() && !Ar.IsCountingMemory() ) || LOD.bLoaded )
			{
				LOD.Owner = Owner;
				LOD.Serialize( Ar );
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	FStreamingManagerStaticMesh (exe vtable 0x11CB4ECC, instance dword_123D9724, created by appInit 0x10910F24).
	The only writer of its map in the exe, 0x10AB3210 (SetUser), has no callers, so the map stays empty in retail: UStaticMesh::Streamable
	(= FindEntry(this), UStaticMesh::SerializeIncremental 0x10C30DA0) stays FALSE and every LOD is loaded eagerly.
-----------------------------------------------------------------------------*/

FStreamingManagerStaticMesh* GStaticMeshStreamingManager = NULL;

FStreamingManagerStaticMesh::~FStreamingManagerStaticMesh()
{
	for( TMap<UStaticMesh*,FStaticMeshStreamEntry*>::TIterator It(Entries); It; ++It )
	{
		delete It.Value();
	}
}

FStaticMeshStreamEntry* FStreamingManagerStaticMesh::FindEntry( UStaticMesh* Mesh )
{
	FStaticMeshStreamEntry** Found = Entries.Find( Mesh );
	return Found ? *Found : NULL;
}

void FStreamingManagerStaticMesh::MarkDirty( FStaticMeshStreamEntry* Entry )
{
	if( !Entry->bDirty )
	{
		Entry->bDirty = TRUE;
		DirtyEntries.AddItem( Entry );
	}
}

void FStreamingManagerStaticMesh::SetUser( UObject* Component, UStaticMesh* Mesh, INT Value )
{
	if( Mesh && ( Mesh->HasAnyFlags( RF_NeedPostLoad ) || Mesh->Streamable ) && !GIsEditor )
	{
		FStaticMeshStreamEntry* Entry = FindEntry( Mesh );
		if( !Entry )
		{
			Entry = new FStaticMeshStreamEntry;
			Entry->Mesh = Mesh;
			Entry->ResidentLODs = 0;
			Entry->bDirty = FALSE;
			Entries.Set( Mesh, Entry );
		}
		INT UserIndex = INDEX_NONE;
		for( INT Index = 0; Index < Entry->Users.Num(); Index++ )
		{
			if( Entry->Users(Index).Component == Component )
			{
				UserIndex = Index;
				break;
			}
		}
		if( UserIndex == INDEX_NONE )
		{
			UserIndex = Entry->Users.Add();
			Entry->Users(UserIndex).Component = Component;
			Entry->Users(UserIndex).WantedLODs = 0;
		}
		if( Entry->Users(UserIndex).WantedLODs != Value )
		{
			Entry->Users(UserIndex).WantedLODs = Value;
			MarkDirty( Entry );
		}
	}
}

void FStreamingManagerStaticMesh::RemoveUser( UObject* Component, UStaticMesh* Mesh )
{
	FStaticMeshStreamEntry* Entry = FindEntry( Mesh );
	if( Entry )
	{
		for( INT Index = 0; Index < Entry->Users.Num(); Index++ )
		{
			if( Entry->Users(Index).Component == Component )
			{
				Entry->Users.Remove( Index );
				break;
			}
		}
		MarkDirty( Entry );
	}
}

void FStreamingManagerStaticMesh::RemoveMesh( UStaticMesh* Mesh )
{
	FStaticMeshStreamEntry* Entry = FindEntry( Mesh );
	if( Entry )
	{
		DirtyEntries.RemoveItem( Entry );
		Entries.Remove( Mesh );
		delete Entry;
	}
}

void FStreamingManagerStaticMesh::UpdateResourceStreaming( FLOAT DeltaTime )
{
	// PORT3240: retail 0x10AB306C / 0x10AB3080
	SCOPE_CYCLE_COUNTER(STAT_GameThreadUpdateTime);
	SCOPE_CYCLE_COUNTER(STAT_StaticMeshStreamTime);
	const DOUBLE StartTime = appSeconds();
	for( INT DirtyIndex = 0; DirtyIndex < DirtyEntries.Num(); DirtyIndex++ )
	{
		FStaticMeshStreamEntry* Entry = DirtyEntries(DirtyIndex);
		UStaticMesh* Mesh = Entry->Mesh;
		if( !Mesh->Streamable )
		{
			// the mesh is no longer streamable: forget it
			RemoveMesh( Mesh );
			DirtyIndex--;
			continue;
		}

		// the largest number of LODs any user wants, clamped to the mesh LODs
		INT Wanted = 0;
		for( INT UserIndex = 0; UserIndex < Entry->Users.Num(); UserIndex++ )
		{
			Wanted = Max( Wanted, Entry->Users(UserIndex).WantedLODs );
		}
		Wanted = Clamp( Wanted, 0, Mesh->LODModels.Num() );

		// one LOD per update toward the wish
		if( Entry->ResidentLODs != Wanted )
		{
			const UBOOL bAddedLOD = Entry->ResidentLODs < Wanted;
			Entry->ResidentLODs += bAddedLOD ? 1 : -1;
			// PORT3240: retail 0x10AB314E: stat 520 (Streaming StaticMeshes) += 1 when a LOD was added
			if( bAddedLOD )
			{
				INC_DWORD_STAT(STAT_StreamingStaticMeshes);
			}
		}

		// PORT3240: exe 0x10AB3163: the mesh loads / releases its LODs toward the resident count (0x10C2F3B0); the entry stays dirty
		// while a LOD has work pending
		const UBOOL bLODWorkPending = Mesh->UpdateLODStreaming( Entry->ResidentLODs );
		if( !bLODWorkPending && Entry->ResidentLODs == Wanted )
		{
			Entry->bDirty = FALSE;
			DirtyEntries.Remove( DirtyIndex-- );
		}

		if( appSeconds() - StartTime > 0.01 )
		{
			break;
		}
	}
}

void FStreamingManagerStaticMesh::BlockTillAllRequestsFinished()
{
	while( DirtyEntries.Num() )
	{
		UpdateResourceStreaming( 0.01f );
	}
}

void FStreamingManagerStaticMesh::NotifyLevelChange()
{
	BlockTillAllRequestsFinished();
}

/** exe 0x10AB1BA0 */
UBOOL Port3240_StaticMeshHasUsers( UObject* Mesh )
{
	return GStaticMeshStreamingManager && GStaticMeshStreamingManager->FindEntry( (UStaticMesh*)Mesh ) != NULL;
}

/** exe 0x10AB3330 (called by UStaticMeshComponent::FinishDestroy 0x10C127A0). */
void Port3240_StaticMeshUsers_Remove( UObject* Component, UObject* Mesh )
{
	if( GStaticMeshStreamingManager )
	{
		GStaticMeshStreamingManager->RemoveUser( Component, (UStaticMesh*)Mesh );
	}
}

/** exe 0x10AB2470 (called by UStaticMesh::BeginDestroy 0x10C25470): the mesh goes away. */
void Port3240_StaticMeshUsers_RemoveMesh( UObject* Mesh )
{
	if( GStaticMeshStreamingManager )
	{
		GStaticMeshStreamingManager->RemoveMesh( (UStaticMesh*)Mesh );
	}
}

void UStaticMeshComponent::FinishDestroy()
{
	Super::FinishDestroy();
	if( StaticMesh )
	{
		Port3240_StaticMeshUsers_Remove( this, StaticMesh );
	}
}

/** exe 0x10C17660: sums the light-map resource size of every LOD. */
INT UStaticMeshComponent::GetResourceSize()
{
	INT ResourceSize = 0;
	for( INT LODIndex = 0; LODIndex < LODData.Num(); LODIndex++ )
	{
		FLightMap* LightMap = LODData(LODIndex).LightMap;
		if( LightMap )
		{
			// PORT3240: the exe calls vtable slot 8 of the light-map; this tree's FLightMap has no such slot, so the sample data is counted.
			if( const FLightMap1D* LightMap1D = LightMap->GetLightMap1D() )
			{
				ResourceSize += LightMap1D->NumSamples() * ( LightMap->AllowsDirectionalLightmaps() ? sizeof(FQuantizedDirectionalLightSample) : sizeof(FQuantizedSimpleLightSample) );
			}
		}
	}
	return ResourceSize;
}

/*-----------------------------------------------------------------------------
	UStaticMeshComponent::PreSave (exe 0x10C29B70) and the save/load sides of Serialize (0x10C2FFA0).
-----------------------------------------------------------------------------*/

/** exe global map (0x10C26E10 set / 0x10C18580 find / 0x10C1E0F0 remove): component -> objects referenced from outside its package. */
static TMap<UStaticMeshComponent*,TArray<UObject*>*> GPrecacheObjectsMap;

/**
 * exe archive 0x11DB8320 (ctor 0x10C25540, operator<< 0x10C255A0): serializes the component and collects every object that is
 * not inside the component package (and is not a template, UField or ULinker), recursing into the objects it finds.
 */
class FArchivePrecacheCollector : public FArchive
{
public:
	TArray<UObject*>*	Objects;
	UObject*			Package;
	FArchivePrecacheCollector( TArray<UObject*>* InObjects, UObject* InPackage )
	:	Objects( InObjects )
	,	Package( InPackage )
	{
		// exe ctor 0x10C25540: the flags set after Reset
		ArIsSaving = TRUE;
		ArIsPersistent = TRUE;
		ArShouldSkipBulkData = TRUE;
	}
	FArchive& operator<<( UObject*& Obj )
	{
		if( Obj )
		{
			for( UObject* Outer = Obj; Outer; Outer = Outer->GetOuter() )
			{
				if( Outer->HasAnyFlags( RF_ClassDefaultObject|RF_ArchetypeObject ) )
				{
					return *this;
				}
			}
			if( !Obj->IsIn( Package ) && !Obj->IsA( UField::StaticClass() ) && !Obj->IsA( ULinker::StaticClass() ) && Objects->FindItemIndex( Obj ) == INDEX_NONE )
			{
				check( Obj->IsValid() );		// exe: UnStaticMesh.cpp:1497
				Objects->AddItem( Obj );
				Obj->Serialize( *this );
			}
		}
		return *this;
	}
	// exe vtable 0x11DB8320 has no GetArchiveName override (no "FArchivePrecacheCollector" string in the exe)
};

/** exe 0x10C2FFA0 +0x10C3002E: StreamData.Data = { Mesh = StaticMesh, LODData copy } (Owner = component). */
void Port3240_SMC_PrepareStreamPayloadForSave( UStaticMeshComponent* Component )
{
	FStaticMeshStreamData& StreamData = Component->StreamData;
	FStaticMeshStreamPayload* Payload = GetPayload( StreamData );
	if( !Payload )
	{
		Payload = new FStaticMeshStreamPayload;
		StreamData.Data = Payload;
		StreamData.Owner = Component;
	}
	Payload->Mesh = Component->StaticMesh;
	Payload->LODData = Component->LODData;
}

void UStaticMeshComponent::PreSave()
{
	PrecacheObjects.Empty();
	if( bUseStreaming )
	{
		TArray<UObject*>* Objects = new TArray<UObject*>;
		UObject* Package = GetOutermost();
		FArchivePrecacheCollector Collector( Objects, Package );
		Serialize( Collector );
		for( INT Index = 0; Index < Objects->Num(); Index++ )
		{
			UObject* Object = (*Objects)(Index);
			// exe: tag the object and its outers as imports of the package being saved
			while( Object && !Object->HasAnyFlags( RF_TagExp ) )
			{
				Object->SetFlags( RF_MarkedByCooker|RF_TagImp );
				// PORT3240: for a UTexture2D whose linker licensee version is < 22 the exe also calls 0x109A81B0(Object, 1)
				// (marks the outermost package through 0x1099D260 / 0x10980DC0, not identified).
				Object = Object->GetOuter();
			}
		}
		PrecacheObjects.Empty( Objects->Num() );
		GPrecacheObjectsMap.Set( this, Objects );
	}
}

/** The saving prelude of Serialize (exe 0x10C2FFA0 +0x10C300D1): turns the objects PreSave collected into import (-1-index) / export (index+1) references. */
void Port3240_SMC_SavePrecacheObjects( UStaticMeshComponent* Component, FArchive& Ar )
{
	TArray<UObject*>* Objects = GPrecacheObjectsMap.FindRef( Component );
	check( Objects );		// exe: UnStaticMesh.cpp:2404
	ULinker* Linker = Ar.GetLinker();
	Component->PrecacheObjects.Empty();
	for( INT ObjectIndex = 0; ObjectIndex < Objects->Num(); ObjectIndex++ )
	{
		UObject* Object = (*Objects)(ObjectIndex);
		if( Object && Linker )
		{
			INT IndexInLinker = 0;
			for( INT ImportIndex = 0; ImportIndex < Linker->ImportMap.Num(); ImportIndex++ )
			{
				if( Linker->ImportMap(ImportIndex).XObject == Object )
				{
					IndexInLinker = -1 - ImportIndex;
					break;
				}
			}
			if( IndexInLinker == 0 )
			{
				for( INT ExportIndex = 0; ExportIndex < Linker->ExportMap.Num(); ExportIndex++ )
				{
					if( Linker->ExportMap(ExportIndex)._Object == Object )
					{
						IndexInLinker = ExportIndex + 1;
						break;
					}
				}
			}
			check( IndexInLinker != 0 );		// exe: "IndexInLinker != 0" UnStaticMesh.cpp:2433
			Component->PrecacheObjects.AddItem( IndexInLinker );
		}
	}
	// exe 0x10C1E0F0 + free of the array
	GPrecacheObjectsMap.Remove( Component );
	delete Objects;
}

/** The load side (exe 0x10C2FFA0 +0x10C305A4): resolves the PrecacheObjects into PrecacheObjectInfos (12-byte {Linker, Index, Export}), verifying imports. */
void Port3240_SMC_LoadPrecacheObjects( UStaticMeshComponent* Component )
{
	ULinkerLoad* Linker = Cast<ULinkerLoad>( Component->GetLinker() );
	if( Linker )
	{
		Component->PrecacheObjectInfos.Empty();
		for( INT Index = 0; Index < Component->PrecacheObjects.Num(); Index++ )
		{
			const INT Reference = Component->PrecacheObjects(Index);
			if( Reference < 0 )
			{
				const INT ImportIndex = -1 - Reference;
				FObjectImport& Import = Linker->ImportMap(ImportIndex);
				if( (Import.XObject == NULL && !(Linker->Summary.PackageFlags & PKG_RequireImportsAlreadyLoaded))
				||	(Import.XObject && Import.XObject->HasAnyFlags( RF_NeedLoad )) )
				{
					if( Import.SourceLinker == NULL )
					{
						Linker->VerifyImport( ImportIndex );		// exe 0x109C2A60
					}
					if( Import.SourceIndex != INDEX_NONE )
					{
						check( Import.SourceLinker );		// exe: "Import.SourceLinker" UnStaticMesh.cpp:2553
						FPrecacheObject Info;
						Info.Linker = Import.SourceLinker;
						Info.Index = Import.SourceIndex;
						Info.Export = &Import.SourceLinker->ExportMap( Import.SourceIndex );
						Component->PrecacheObjectInfos.AddItem( Info );
					}
				}
			}
			else if( Reference > 0 )
			{
				const INT ExportIndex = Reference - 1;
				FObjectExport& Export = Linker->ExportMap(ExportIndex);
				if( Export._Object == NULL || Export._Object->HasAnyFlags( RF_NeedLoad ) )
				{
					FPrecacheObject Info;
					Info.Linker = Linker;
					Info.Index = ExportIndex;
					Info.Export = &Export;
					Component->PrecacheObjectInfos.AddItem( Info );
				}
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	Serialization (exe UStaticMeshComponent::Serialize 0x10C2FFA0 / StreamData::Serialize 0x10C1F700)
-----------------------------------------------------------------------------*/

/** Called by UStaticMeshComponent::Serialize for licensee >= VER_HUX_STATICMESH_STREAMDATA. */
void Port3240_SerializeStaticMeshStreamData( UStaticMeshComponent* Component, FArchive& Ar )
{
	FStaticMeshStreamData& StreamData = Component->StreamData;
	StreamData.Owner = Component;

	// non-file archives (transactions, reference collectors, duplication, the package tagging passes...): the payload inline
	// PORT3240: retail 0x10C1F72F-0x10C1F749 also takes this path for LicenseeVer < 0, and it serializes the payload object
	// itself (slot 3, 0x10C2E820: created if missing), then for a persistent non-collector archive marks it loaded and calls
	// OnLoaded (slot 1, 0x10C2EC80) once (0x10C1F888-0x10C1F8A8).
	if( Ar.LicenseeVer() < 0 || !Ar.IsPersistent() || Ar.IsObjectReferenceCollector() || Ar.ShouldSkipBulkData() )
	{
		const UBOOL bWasLoaded = StreamData.bLoaded;
		SerializeStreamPayload( StreamData, Ar );
		if( Ar.IsPersistent() && !Ar.IsObjectReferenceCollector() && !bWasLoaded )
		{
			StreamData.bLoaded = TRUE;
			OnStreamLoaded( StreamData );
		}
		return;
	}

	if( Ar.IsLoading() )
	{
		Ar << StreamData.DataSize;
		StreamData.DataOffset = Ar.Tell();
		StreamData.Archive = &Ar;
		// PORT3240: retail 0x10C1F794 - deferred only when the archive allows lazy loading (a PKG_DisallowLazyLoading linker reads inline)
		if( GStaticMeshStreamDeferPayload && !GIsEditor && !GIsUCC && Ar.IsAllowingLazyLoading() )
		{
			// exe: the hook force-loads the payload when the archive closes (FStreamDataBulkHook, registered through slot 16 = AttachBulkData)
			FStreamDataBulkHook* Hook = new FStreamDataBulkHook( &StreamData );
			StreamData.DataLoader = Hook;
			Ar.AttachBulkData( NULL, Hook );
			Ar.Seek( StreamData.DataOffset + StreamData.DataSize );
			return;
		}
		SerializeStreamPayload( StreamData, Ar );
		StreamData.bLoaded = TRUE;
		// exe OnLoaded while loading: SetStaticMesh(Data->Mesh) - assigned directly, the component is not attached yet
		FStaticMeshStreamPayload* Payload = GetPayload( StreamData );
		if( Payload && Payload->Mesh )
		{
			Component->LODData = Payload->LODData;
			Component->StaticMesh = Payload->Mesh;
		}
	}
	else if( Ar.IsSaving() )
	{
		// exe: make sure the payload is resident (Load(1,0)), then a size-prefixed block
		INT SizePos = Ar.Tell();
		INT PayloadSize = -1;
		Ar << PayloadSize;
		INT PayloadStart = Ar.Tell();
		// the payload (mesh + LODData) was handed to StreamData by the Serialize prelude; a streaming component is saved with StaticMesh == None
		FStaticMeshStreamPayload* SavePayload = GetPayload( StreamData );
		UStaticMesh* PayloadMesh = SavePayload ? SavePayload->Mesh : Component->StaticMesh;
		Ar << PayloadMesh;
		if( SavePayload )
		{
			Ar << SavePayload->LODData;
		}
		else
		{
			Ar << Component->LODData;
		}
		INT PayloadEnd = Ar.Tell();
		PayloadSize = PayloadEnd - PayloadStart;
		Ar.Seek( SizePos );
		Ar << PayloadSize;
		Ar.Seek( PayloadEnd );
	}
}

/*-----------------------------------------------------------------------------
	The per-tick update (exe UWorld::Tick 0x10AF92AD..0x10AF93B5).
-----------------------------------------------------------------------------*/

/** exe 0x10ACF1B7 (UGameEngine::Exec): TOGGLESMSTREAMING / TOGGLESMSTREAM. */
UBOOL Port3240_SMStreaming_Exec( const TCHAR* Cmd, FOutputDevice& Ar )
{
	if( ParseCommand( &Cmd, TEXT("TOGGLESMSTREAMING") ) || ParseCommand( &Cmd, TEXT("TOGGLESMSTREAM") ) )
	{
		GStaticMeshStreamingEnabled = !GStaticMeshStreamingEnabled;
		Ar.Logf( TEXT("StaticMesh Streaming %s"), GStaticMeshStreamingEnabled ? TEXT("Enabled") : TEXT("Disabled") );	// exe 0x10ACF1CB
		return TRUE;
	}
	return FALSE;
}
