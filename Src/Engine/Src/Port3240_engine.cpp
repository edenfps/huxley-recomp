/*=============================================================================
	Port3240_engine.cpp: Engine-side pieces of Huxley's 3240 engine that the Huxley game code (the recomp) needs and the
	Gears 490 engine lacks. Written from the retail exe (HuxleyMMOGame 2010-06-21); addresses are the exe's.
	Link wave 1, agent "engine".
=============================================================================*/

#include "EnginePrivate.h"
#include "EngineSequenceClasses.h"
#include "UnTerrain.h"	// SetShaderPlatformOverride3240: ATerrain cached materials (pulls in EngineTerrainClasses.h)

/*-----------------------------------------------------------------------------
	DumpSequence (0x10B85570, UnSequence.cpp:8282): console command "DumpSequence" logs a sequence tree.
-----------------------------------------------------------------------------*/

/** Logs the objects and unregistered events of MainSeq, then recurses into its nested sequences. */
void DumpSequence( USequence* MainSeq )
{
	check(MainSeq);
	debugf( TEXT("DumpSequence(%s): SequenceObjects %d"), *MainSeq->GetFullName(), MainSeq->SequenceObjects.Num() );
	for( INT ObjectIndex = 0; ObjectIndex < MainSeq->SequenceObjects.Num(); ObjectIndex++ )
	{
		USequenceObject* SeqObj = MainSeq->SequenceObjects(ObjectIndex);
		check(SeqObj);
		debugf( TEXT("%d: %s"), ObjectIndex, *SeqObj->GetFullName() );
	}
	debugf( TEXT("DumpSequence(%s): UnregisteredEvents %d"), *MainSeq->GetFullName(), MainSeq->UnregisteredEvents.Num() );
	for( INT EventIndex = 0; EventIndex < MainSeq->UnregisteredEvents.Num(); EventIndex++ )
	{
		USequenceEvent* SeqEvent = MainSeq->UnregisteredEvents(EventIndex);
		check(SeqEvent);
		debugf( TEXT("%d: %s"), EventIndex, *SeqEvent->GetFullName() );
	}
	for( INT NestedIndex = 0; NestedIndex < MainSeq->NestedSequences.Num(); NestedIndex++ )
	{
		USequence* Seq = MainSeq->NestedSequences(NestedIndex);
		check(Seq);
		DumpSequence( Seq );
	}
}

/*-----------------------------------------------------------------------------
	Runtime shader platform switch (0x10AAD000): used by ApplySystemSettings when the user selects the SM2 path.
-----------------------------------------------------------------------------*/

extern void D3D9InitShaderModel(UBOOL bForce);							// D3D9Drv, exe 0x110D11D0
extern UShaderCache* GShaderCaches[2][SP_NumPlatforms];				// [SC_NumShaderCacheTypes = 2]: ShaderManager.cpp (exe 0x123D94E8)
extern TShaderMap<FGlobalShaderType>* GGlobalShaderMap[SP_NumPlatforms];		// ShaderManager.cpp (exe 0x123D94D8)
extern TMap<FFilename, FString> GShaderFileCache;								// ShaderManager.cpp (exe 0x123D9518)

/**
 * Switches GRHIShaderPlatform (exe 0x10AAD000). When the platform really changes, the material shader maps are re-cached
 * for the new platform (which loads that platform's shader caches and global shader map, LoadShaderCaches/VerifyGlobalShaders)
 * and every component is reattached. With bForce (ApplySystemSettings always passes TRUE) the old shader maps are flushed and
 * the shader caches / global shader maps of every other platform are dropped first.
 * Before this port the platform was switched alone, so after a run-time switch (options: ShaderModel2) GetGlobalShaderMap()
 * returned a new empty map for the new platform and the first global shader lookup asserted
 * ("Failed to find shader type FNULLPixelShader", D3D9 SetBoundShaderState for the depth-only pass).
 */
void SetShaderPlatformOverride3240( INT Platform, UBOOL bForce )
{
	if( Platform == (INT)GRHIShaderPlatform )
	{
		return;
	}
	UObject::FlushAsyncLoading();									// 0x109D6CB0
	FlushRenderingCommands();										// 0x10A46F60
	const EShaderPlatform OldPlatform = GRHIShaderPlatform;
	GRHIShaderPlatform = (EShaderPlatform)Platform;
	// The device may not support the requested model: the detection lowers it to SM2 again (exe 0x110D11D0(1)).
	D3D9InitShaderModel(TRUE);
	if( GRHIShaderPlatform == OldPlatform )
	{
		return;
	}

	if( bForce )
	{
		// Flush the material resources' shader maps (FMaterial::FlushShaderMap, exe 0x10D9B750): UMaterial::MaterialResources
		// (+0x220) and the terrain material resources (ATerrain cached materials, +0x254).
		for( TObjectIterator<UMaterial> It; It; ++It )
		{
			for( INT PlatformIndex = 0; PlatformIndex < MSP_MAX; PlatformIndex++ )
			{
				if( It->MaterialResources[PlatformIndex] )
				{
					It->MaterialResources[PlatformIndex]->FlushShaderMap();
				}
			}
		}
		for( TObjectIterator<ATerrain> It; It; ++It )
		{
			FTerrainCachedMaterials CachedMaterials = It->GetCachedTerrainMaterials();
			for( INT MatIdx = 0; MatIdx < CachedMaterials.Num(); MatIdx++ )
			{
				if( CachedMaterials(MatIdx) )
				{
					CachedMaterials(MatIdx)->FlushShaderMap();
				}
			}
		}
		// Drop the shader caches and global shader maps of every other platform (the caches leave the root set and are collected below).
		for( INT PlatformIndex = 0; PlatformIndex < SP_NumPlatforms; PlatformIndex++ )
		{
			if( PlatformIndex == (INT)GRHIShaderPlatform )
			{
				continue;
			}
			for( INT TypeIndex = 0; TypeIndex < ARRAY_COUNT(GShaderCaches); TypeIndex++ )
			{
				UShaderCache*& ShaderCache = GShaderCaches[TypeIndex][PlatformIndex];
				if( ShaderCache )
				{
					ShaderCache->RemoveFromRoot();						// 0x1099C180
					ShaderCache = NULL;
				}
			}
			if( GGlobalShaderMap[PlatformIndex] )
			{
				delete GGlobalShaderMap[PlatformIndex];					// 0x10AACCC0
				GGlobalShaderMap[PlatformIndex] = NULL;
			}
		}
		// NOTE: the exe also empties each FShaderType's shader maps here (0x10AA80F0 over the shader type list); the shaders
		// that are no longer referenced are released by the garbage collection / shader map deletes above instead.
		FlushRenderingCommands();
		GShaderFileCache.Empty();										// 0x10AA8C80 + hash reset
		if( GWorld )													// exe dword_123DA1FC
		{
			UObject::CollectGarbage( GARBAGE_COLLECTION_KEEPFLAGS, TRUE );	// 0x109DB7C0
		}
	}

	// Re-cache every material for the new platform (UMaterial::CacheResourceShaders, exe 0x10F60910) ...
	for( TObjectIterator<UMaterial> It; It; ++It )
	{
		It->CacheResourceShaders( GRHIShaderPlatform, FALSE, FALSE );
	}
	// ... the terrain material resources are deleted and rebuilt on demand ...
	for( TObjectIterator<ATerrain> It; It; ++It )
	{
		FTerrainCachedMaterials CachedMaterials = It->GetCachedTerrainMaterials();
		for( INT MatIdx = 0; MatIdx < CachedMaterials.Num(); MatIdx++ )
		{
			delete CachedMaterials(MatIdx);
			CachedMaterials(MatIdx) = NULL;
		}
	}
	// ... and every component is reattached (exe 0x10AA84F0 / 0x10AA3520).
	{
		FGlobalComponentReattachContext ReattachAll;
	}
}
