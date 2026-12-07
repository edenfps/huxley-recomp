/*=============================================================================
	UnContentStreaming.h: Definitions of classes used for content streaming.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

/*-----------------------------------------------------------------------------
	Stats.
-----------------------------------------------------------------------------*/

/**
 * Streaming stats
 */
enum EStreamingStats
{
	STAT_StreamingTextures = STAT_AsyncLoadingTime + 1,
	STAT_StreamingTexturesSize,
	STAT_StreamingTexturesMaxSize,
	STAT_TexturePoolAllocatedSize,
	STAT_RequestsInCancelationPhase,
	STAT_RequestsInUpdatePhase,
	STAT_RequestsInFinalizePhase,
	STAT_IntermediateTextures,
	STAT_IntermediateTexturesSize,
	STAT_RequestSizeCurrentFrame,
	STAT_RequestSizeTotal,
	STAT_StreamingFudgeFactor,
	STAT_GameThreadUpdateTime,
	STAT_RenderingThreadUpdateTime,
	STAT_RenderingThreadFinalizeTime,
	STAT_AudioResourceCreationTime,
	STAT_VolumeStreamingTickTime,
	STAT_VolumeStreamingChecks,
	// PORT3240: retail ids 520..523 (0x11C6B61A/0x11C6B63A/0x11C5A25A/0x11C5A27A)
	STAT_StreamingStaticMeshes,		// 520
	STAT_StaticMeshStreamTime,		// 521
	// 522 / 523 (STAT_StreamingObjects / STAT_ObjectStreamTime) are Core stats, see Core.h
};

/*-----------------------------------------------------------------------------
	Base streaming classes.
-----------------------------------------------------------------------------*/

/**
 * Helper structure containing all relevant information for streaming.
 */
struct FStreamingViewInfo
{
	/** View origin */
	FVector ViewOrigin;
	/** Screen size, not taking FOV into account */
	FLOAT	ScreenSize;
	/** Screen size, taking FOV into account */
	FLOAT	FOVScreenSize;
};

/**
 * Pure irtual base class of a streaming manager.
 */
struct FStreamingManagerBase
{	
	/** Virtual destructor */
	virtual ~FStreamingManagerBase()
	{}

	/**
	 * Updates streaming, taking into account all view infos.
	 *
	 * @param DeltaTime		Time since last call in seconds
	 */
	virtual void UpdateResourceStreaming( FLOAT DeltaTime ) = 0;

	/**
	 * Blocks till all pending requests are fulfilled.
	 */
	virtual void BlockTillAllRequestsFinished() = 0;

	/**
	 * Notifies manager of "level" change.
	 */
	virtual void NotifyLevelChange() = 0;

	/**
	 * Adds the passed in view information to the static array.
	 *
	 * @param ScreenSize		Screen size
	 * @param FOVScreenSize		Screen size taking FOV into account
	 */
	void AddViewInformation( const FVector& ViewOrigin, FLOAT ScreenSize, FLOAT FOVScreenSize );

	/** Don't stream world resources for the next NumFrames. */
	virtual void SetDisregardWorldResourcesForFrames( INT NumFrames ) = 0;

protected:
	/** Collection of views that need to be taken into account for streaming. */
	static TArray<FStreamingViewInfo> ViewInfos;
};

/**
 * Streaming manager collection, routing function calls to streaming managers that have been added
 * via AddStreamingManager.
 */
struct FStreamingManagerCollection : public FStreamingManagerBase
{
	/** Default constructor, initializing all member variables. */
	FStreamingManagerCollection()
	:	NumIterations(1)
	{}

	/**
	 * Updates streaming, taking into account all view infos and empties ViewInfos array.
	 *
	 * @param DeltaTime		Time since last call in seconds
	 */
	virtual void UpdateResourceStreaming( FLOAT DeltaTime );

	/**
	 * Blocks till all pending requests are fulfilled.
	 */
	virtual void BlockTillAllRequestsFinished();

	/**
	 * Notifies manager of "level" change.
	 */
	virtual void NotifyLevelChange();

	/**
	 * Adds a streaming manager to the array of managers to route function calls to.
	 *
	 * @param StreamingManager	Streaming manager to add
	 */
	void AddStreamingManager( FStreamingManagerBase* StreamingManager );

	/**
	 * Removes a streaming manager from the array of managers to route function calls to.
	 *
	 * @param StreamingManager	Streaming manager to remove
	 */
	void RemoveStreamingManager( FStreamingManagerBase* StreamingManager );

	/**
	 * Sets the number of iterations to use for the next time UpdateResourceStreaming is being called. This 
	 * is being reset to 1 afterwards.
	 *
	 * @param NumIterations	Number of iterations to perform the next time UpdateResourceStreaming is being called.
	 */
	void SetNumIterationsForNextFrame( INT NumIterations );

	/** Don't stream world resources for the next NumFrames. */
	virtual void SetDisregardWorldResourcesForFrames( INT NumFrames );

protected:
	/** Array of streaming managers to route function calls to */
	TArray<FStreamingManagerBase*> StreamingManagers;
	/** Number of iterations to perform. Gets reset to 1 each frame. */
	INT NumIterations;
};

/*-----------------------------------------------------------------------------
	Globals.
-----------------------------------------------------------------------------*/

/** Global streaming manager */
extern FStreamingManagerCollection*	GStreamingManager;

/*-----------------------------------------------------------------------------
	Texture streaming.
-----------------------------------------------------------------------------*/

struct FStreamingHandlerTextureBase;

/**
 * Streaming manager dealing with textures.
 */
struct FStreamingManagerTexture : public FStreamingManagerBase
{
	/** Constructor, initializing all members */
	FStreamingManagerTexture();

	/**
	 * Updates streaming, taking into all views infos.
	 *
	 * @param DeltaTime		Time since last call in seconds
	 */
	virtual void UpdateResourceStreaming( FLOAT DeltaTime );

	/**
	 * Blocks till all pending requests are fulfilled.
	 */
	virtual void BlockTillAllRequestsFinished();

	/**
	 * Notifies manager of "level" change so it can prioritize character textures for a few frames.
	 */
	virtual void NotifyLevelChange();

	/**
	 * Adds a textures streaming handler to the array of handlers used to determine which
	 * miplevels need to be streamed in/ out.
	 *
	 * @param TextureStreamingHandler	Handler to add
	 */
	void AddTextureStreamingHandler( FStreamingHandlerTextureBase* TextureStreamingHandler );

	/**
	 * Removes a textures streaming handler from the array of handlers used to determine which
	 * miplevels need to be streamed in/ out.
	 *
	 * @param TextureStreamingHandler	Handler to remove
	 */
	void RemoveTextureStreamingHandler( FStreamingHandlerTextureBase* TextureStreamingHandler );

	/** Don't stream world resources for the next NumFrames. */
	virtual void SetDisregardWorldResourcesForFrames( INT NumFrames );

protected:
	/** Array of texture streaming objects to use during update. */
	TArray<FStreamingHandlerTextureBase*> TextureStreamingHandlers;
	/** Remaining ticks to disregard world textures. */
	INT RemainingTicksToDisregardWorldTextures;
	/** Remaining ticks to suspend texture requests for. Used to sync up with async memory allocations. */
	INT	RemainingTicksToSuspendActivity;

	/** Fudge factor used to balance memory allocations/ use. */
	FLOAT FudgeFactor;
	/** Fudge factor rate of change. */
	FLOAT FudgeFactorRateOfChange;
	/** Last time NotifyLevelChange was called. */
	DOUBLE LastLevelChangeTime;
	/** Whether to use MinRequestedMipsToConsider limit. */
	UBOOL bUseMinRequestLimit;

	// Config variables.
	/** Limit for change of fudge factor range to avoid hysteresis */
	INT MemoryHysteresisLimit;
	/** Determines when to fiddle with fudge factor to stream out miplevels. */
	INT	MemoryDropMipLevelsLimit;
	/** Determines when to start disallowing texture miplevel increases. */
	INT MemoryStopIncreasingLimit;
	/** Limit when stop issueing new streaming requests altogether */
	INT	MemoryStopStreamingLimit;
	/** Rate of change to use when increasing fudge factor */
	FLOAT FudgeFactorIncreaseRateOfChange;
	/** Rate of change to use when decreasing fudge factor */
	FLOAT FudgeFactorDecreaseRateOfChange;
	/** 
	 * Minimum number of requested mips at which texture stream-in request is still going to be considered. 
	 * This is used by the texture priming code to prioritize large request for higher miplevels before smaller
	 * ones for background textures to avoid seeking and texture popping.
	 */
	INT MinRequestedMipsToConsider;
	/** Minimum amount of time in seconds to guarantee MinRequestedMipsToConsider to be respected. */
	FLOAT MinTimeToGuaranteeMinMipCount;
	/** Maximum amount of time in seconds to guarantee MinRequestedMipsToConsider to be respected. */
	FLOAT MaxTimeToGuaranteeMinMipCount;

	// Stats we need to keep across frames as we only iterate over a subset of textures.

	/** Number of streaming textures */
	DWORD NumStreamingTextures;
	/** Number of requests in cancelation phase. */
	DWORD NumRequestsInCancelationPhase;
	/** Number of requests in mip update phase. */
	DWORD NumRequestsInUpdatePhase;
	/** Number of requests in mip finalization phase. */
	DWORD NumRequestsInFinalizePhase;
	/** Size ot all intermerdiate textures in flight. */
	DWORD TotalIntermediateTexturesSize;
	/** Number of intermediate textures in flight. */
	DWORD NumIntermediateTextures;
	/** Size of all streaming testures. */
	DWORD TotalStreamingTexturesSize;
	/** Maximum size of all streaming textures. */
	DWORD TotalStreamingTexturesMaxSize;
	/** Number of mip count increase requests in flight. */
	DWORD TotalMipCountIncreaseRequestsInFlight;
};

/*-----------------------------------------------------------------------------
	Texture streaming hanlder.
-----------------------------------------------------------------------------*/

/**
 * Base of texture streaming handler functionality.
 */
struct FStreamingHandlerTextureBase
{
	/**
	 * Returns mip count wanted by this handler for the passed in texture. 
	 * 
	 * @param	Texture			Texture to determine wanted mip count for
	 * @param	ViewInfos		Array of view infos to use for mip count determination
	 * @param	FudgeFactor		Fudge factor hint; [1,inf] with higher values meaning that more mips should be dropped
	 * @param	LODAllowedMips	Max number of mips allowed by LOD code
	 * @return	Number of miplevels that should be streamed in or INDEX_NONE if 
	 *			texture isn't handled by this handler.
	 */
	virtual INT GetWantedMips( UTexture2D* Texture, const TArray<FStreamingViewInfo>& ViewInfos, FLOAT FudgeFactor, INT LODAllowedMips ) = 0;
};

/**
 * Static texture streaming handler. Used to stream textures on static level geometry.
 */
struct FStreamingHandlerTextureStatic : public FStreamingHandlerTextureBase
{
	/**
	 * Returns mip count wanted by this handler for the passed in texture. 
	 * 
	 * @param	Texture		Texture to determine wanted mip count for
	 * @param	ViewInfos	Array of view infos to use for mip count determination
	 * @param	FudgeFactor	Fudge factor hint; [1,inf] with higher values meaning that more mips should be dropped
	 * @param	LODAllowedMips	Max number of mips allowed by LOD code
	 * @return	Number of miplevels that should be streamed in or INDEX_NONE if 
	 *			texture isn't handled by this handler.
	 */
	virtual INT GetWantedMips( UTexture2D* Texture, const TArray<FStreamingViewInfo>& ViewInfos, FLOAT FudgeFactor, INT LODAllowedMips );
};

/**
 * Streaming handler that bases its decision on the last render time.
 */
struct FStreamingHandlerTextureLastRender : public FStreamingHandlerTextureBase
{
	/**
	 * Returns mip count wanted by this handler for the passed in texture. 
	 * 
	 * @param	Texture		Texture to determine wanted mip count for
	 * @param	ViewInfos	Array of view infos to use for mip count determination
	 * @param	FudgeFactor	Fudge factor hint; [1,inf] with higher values meaning that more mips should be dropped
	 * @param	LODAllowedMips	Max number of mips allowed by LOD code
	 * @return	Number of miplevels that should be streamed in or INDEX_NONE if 
	 *			texture isn't handled by this handler.
	 */
	virtual INT GetWantedMips( UTexture2D* Texture, const TArray<FStreamingViewInfo>& ViewInfos, FLOAT FudgeFactor, INT LODAllowedMips );
};

/**
 *	Streaming handler that bases its decision on the bForceMipStreaming flag in PrimitiveComponent.
 */
struct FStreamingHandlerTextureLevelForced : public FStreamingHandlerTextureBase
{
	/**
	 * Returns mip count wanted by this handler for the passed in texture. 
	 * 
	 * @param	Texture		Texture to determine wanted mip count for
	 * @param	ViewInfos	Array of view infos to use for mip count determination
	 * @param	FudgeFactor	Fudge factor hint; [1,inf] with higher values meaning that more mips should be dropped
	 * @param	LODAllowedMips	Max number of mips allowed by LOD code
	 * @return	Number of miplevels that should be streamed in or INDEX_NONE if 
	 *			texture isn't handled by this handler.
	 */
	virtual INT GetWantedMips( UTexture2D* Texture, const TArray<FStreamingViewInfo>& ViewInfos, FLOAT FudgeFactor, INT LODAllowedMips );
};

/*-----------------------------------------------------------------------------
	Texture streaming helper structs.
-----------------------------------------------------------------------------*/

/**
 * Structure containing all information needed for determining the screen space
 * size of an object/ texture instance.
 */
struct FStreamableTextureInstance
{
	/** Bounding sphere/ box of object */
	FSphere BoundingSphere;
	/** Object (and bounding sphere) specfic texel scale factor  */
	FLOAT	TexelFactor;

	/**
	 * FStreamableTextureInstance serialize operator.
	 *
	 * @param	Ar					Archive to to serialize object to/ from
	 * @param	TextureInstance		Object to serialize
	 * @return	Returns the archive passed in
	 */
	friend FArchive& operator<<( FArchive& Ar, FStreamableTextureInstance& TextureInstance );
};

/*-----------------------------------------------------------------------------
	Static mesh streaming (Huxley): exe FStreamingManagerStaticMesh, vtable 0x11CB4ECC, created by appInit 0x10910F24 and added to
	the streaming manager collection (global dword_123D9724). It keeps, per UStaticMesh, the users (component, wanted LOD count) and
	steps the number of resident LODs of the mesh toward the largest wish within a 10 ms budget per update. (The SMC streaming of
	Port3240_smstreaming.cpp / Port3240_streamable.cpp is the IStreamableActorInterface path driven by UWorld::Tick - a different thing.)
-----------------------------------------------------------------------------*/

class UStaticMesh;

/** exe 24 byte entry: { Mesh, resident LODs (+4), users (+8: pairs {component, wanted LODs}), bDirty (+20) }. */
struct FStaticMeshStreamEntry
{
	struct FUser
	{
		UObject*	Component;
		INT			WantedLODs;
	};
	UStaticMesh*	Mesh;
	INT				ResidentLODs;
	TArray<FUser>	Users;
	UBOOL			bDirty;
};

struct FStreamingManagerStaticMesh : public FStreamingManagerBase
{
	FStreamingManagerStaticMesh() {}
	virtual ~FStreamingManagerStaticMesh();

	/** exe 0x10AB3030: steps the resident LODs of the dirty meshes toward the largest wish, 10 ms per call. */
	virtual void UpdateResourceStreaming( FLOAT DeltaTime );
	/** exe 0x10AB0EA0: updates until nothing is dirty. */
	virtual void BlockTillAllRequestsFinished();
	/** exe 0x10AB0660: blocks like BlockTillAllRequestsFinished. */
	virtual void NotifyLevelChange();
	/** exe 0x1090D040: nothing. */
	virtual void SetDisregardWorldResourcesForFrames( INT NumFrames ) {}

	/** exe 0x10AB1170 */
	FStaticMeshStreamEntry* FindEntry( UStaticMesh* Mesh );
	/** exe 0x10AB3210 (no callers in the exe): registers Component as a user of Mesh wanting Value LODs. */
	void SetUser( UObject* Component, UStaticMesh* Mesh, INT Value );
	/** exe 0x10AB3330 (UStaticMeshComponent::FinishDestroy) */
	void RemoveUser( UObject* Component, UStaticMesh* Mesh );
	/** exe 0x10AB2470 (UStaticMesh::BeginDestroy) */
	void RemoveMesh( UStaticMesh* Mesh );

protected:
	void MarkDirty( FStaticMeshStreamEntry* Entry );		// exe 0x10AB24E0
	TMap<UStaticMesh*,FStaticMeshStreamEntry*>	Entries;
	TArray<FStaticMeshStreamEntry*>				DirtyEntries;
};

/** exe dword_123D9724 */
extern FStreamingManagerStaticMesh*	GStaticMeshStreamingManager;

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
