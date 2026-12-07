/*=============================================================================
	Port3240_streamable.cpp: Webzen's streamable-actor registry (city NPC / StaticMeshGroupActor distance streaming).

	Retail keeps a TArray<IStreamableActorInterface*> in UWorld at +0x264 (UWorld ctors 0x10ADEF00 / 0x10ADF150):
	  - UWorld::UpdateComponents (0x10AD2790) empties it before the levels re-attach their actors,
	  - ULevel::IncrementalUpdateComponents (0x10C82150) adds every actor whose interface answers IsStreamable() (slot 2),
	  - UWorld::RemoveActor (0x10AD5A40) and ULevel::ClearComponents (0x10C7D290) remove the actor again.
	The consumer that calls UpdateStreaming (interface slot 1: Viewer, ViewLocation, ViewRotation) is UWorld::Tick
	0x10AF92AD-0x10AF93A4 (STAT 0x20B scope): inside the !IsPaused block, after the UpdateCamera loop and
	ProcessLevelStreamingVolumes, every registered actor gets UpdateStreaming with the first local player's view point.
	Without this the city NPCs never stream their meshes in (invisible) and their Mesh is never attached (GetBoneMatrix
	warnings every tick).
	Kept outside UWorld (our UWorld layout has no slot at +0x264); one list, reset when GWorld changes.
=============================================================================*/

#include "EnginePrivate.h"

static TArray<IStreamableActorInterface*> GStreamableActors;
static TArray<AActor*> GStreamableActorOwners;		// parallel to GStreamableActors (the level visibility check needs the actor)
static TArray<UBOOL> GStreamableIsComponent;		// parallel: the entry is a component interface (exe 0x10C82A90 loop), not the actor's own
static UWorld* GStreamableActorsWorld = NULL;

static IStreamableActorInterface* GetStreamable( UObject* Object )
{
	return Object ? (IStreamableActorInterface*)Object->GetInterfaceAddress( UStreamableActorInterface::StaticClass() ) : NULL;
}

/** UWorld::UpdateComponents: the levels are about to re-register their actors. */
void Port3240_Streamable_Reset()
{
	GStreamableActors.Empty();
	GStreamableActorOwners.Empty();
	GStreamableIsComponent.Empty();
	GStreamableActorsWorld = GWorld;
}

/** ULevel::IncrementalUpdateComponents, after an actor's components were updated. */
void Port3240_Streamable_Register( AActor* Actor )
{
	if ( !GWorld )
	{
		return;
	}
	if ( GStreamableActorsWorld != GWorld )
	{
		Port3240_Streamable_Reset();
	}
	IStreamableActorInterface* Streamable = GetStreamable( Actor );
	if ( Streamable && Streamable->IsStreamable() )
	{
		GStreamableActors.AddItem( Streamable );
		GStreamableActorOwners.AddItem( Actor );
		GStreamableIsComponent.AddItem( FALSE );
	}
	// exe 0x10C82A90: then every component of the actor that implements the interface (static mesh streaming)
	for ( INT ComponentIndex = 0; Actor && ComponentIndex < Actor->Components.Num(); ComponentIndex++ )
	{
		UActorComponent* Component = Actor->Components(ComponentIndex);
		IStreamableActorInterface* ComponentStreamable = GetStreamable( Component );
		if ( ComponentStreamable && ComponentStreamable->IsStreamable() )
		{
			GStreamableActors.AddItem( ComponentStreamable );
			GStreamableActorOwners.AddItem( Actor );
			GStreamableIsComponent.AddItem( TRUE );
		}
	}
}

/** UWorld::RemoveActor / ULevel::ClearComponents. */
void Port3240_Streamable_Unregister( AActor* Actor )
{
	if ( !Actor || !GIsGame )
	{
		return;
	}
	// the actor's own entry and the entries of its components (PORT3240: the component part is inferred, see the spec)
	for ( INT Index = GStreamableActorOwners.Num() - 1; Index >= 0; Index-- )
	{
		if ( GStreamableActorOwners(Index) == Actor )
		{
			GStreamableActors.Remove( Index );
			GStreamableActorOwners.Remove( Index );
			GStreamableIsComponent.Remove( Index );
		}
	}
}

/** UWorld::Tick (retail 0x10AF92AD), !paused, after the cameras updated and ProcessLevelStreamingVolumes. */
void Port3240_Streamable_Tick()
{
	if ( !GIsGame || GIsEditor || !GWorld || GStreamableActorsWorld != GWorld || GStreamableActors.Num() == 0 || !GEngine )
	{
		return;
	}
	UGameEngine* GameEngine = Cast<UGameEngine>( GEngine );
	if ( !GameEngine || GameEngine->GamePlayers.Num() == 0 || !GameEngine->GamePlayers(0) )
	{
		return;
	}
	// exe 0x10AF92DF: the first half second of world time halves the stream-in distances
	extern UBOOL GStreamingFirstHalfSecond;
	GStreamingFirstHalfSecond = GWorld->GetTimeSeconds() < 0.5f;
	// exe: the first local player with a controller that is a local player controller; view point from the script event,
	// location replaced by the view target's
	APlayerController* Viewer = NULL;
	for ( INT PlayerIndex = 0; PlayerIndex < GameEngine->GamePlayers.Num(); PlayerIndex++ )
	{
		ULocalPlayer* Player = GameEngine->GamePlayers(PlayerIndex);
		if ( Player && Player->Actor && Player->Actor->IsLocalPlayerController() )
		{
			Viewer = Player->Actor;
			break;
		}
	}
	if ( !Viewer )
	{
		return;
	}
	FVector ViewLocation(0,0,0);
	FRotator ViewRotation(0,0,0);
	Viewer->eventGetPlayerViewPoint( ViewLocation, ViewRotation );
	if ( Viewer->ViewTarget )
	{
		ViewLocation = Viewer->ViewTarget->Location;
	}
	for ( INT Index = 0; Index < GStreamableActors.Num(); Index++ )
	{
		// Retail order (log): a streamed level's actors get BeginPlay before any city NPC's lazy properties arrive
		// ("I moved this actor" -> "HuxleyCityNPC OnPropertyLoaded"). The NPC's PropertyLoaded begins its StreamableSequence, whose
		// HuxleySeqEvent_NPCUsed looks the NPC up with FActorIterator - which skips levels still being associated. Streaming an
		// actor of a level that is still being added (registration happens at component update, before InitializeActors /
		// RouteBeginPlay) made every dealer/quest NPC event miss its originator. Wait until the level is fully visible.
		AActor* Owner = GStreamableActorOwners(Index);
		ULevel* Level = Owner ? Owner->GetLevel() : NULL;
		if ( !GStreamableIsComponent(Index) && Level && Level->bHasVisibilityRequestPending )
		{
			continue;
		}
		if ( GStreamableActors(Index) )
		{
			GStreamableActors(Index)->UpdateStreaming( Viewer, ViewLocation, ViewRotation );
		}
	}
}
