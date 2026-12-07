// HuxleyGame_Link.cpp - link wave 1 (agent "engine"): the Huxley globals, natives and helpers that the HuxleyGame slices reference
// and nobody defined. Reconstructed from the retail exe (addresses in the comments); engine-side items live in the private engine
// tree (Core / Engine Port3240_engine.cpp).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"

/*-----------------------------------------------------------------------------
	Globals
-----------------------------------------------------------------------------*/

// GHuxleyLoadTrackingEnabled (0x123D28B8) is the engine's GPort3240TrackLoad (Core UnLinker.cpp): BeginLoadTracking turns on
// the engine's "Blocked Loading" logging, it is not a separate flag.

// 0x123A2BF8 etc. are defined by their own slices. GetSystemSettings is the game module's singleton accessor (the exe's object
// sits at 0x123DA2B0, constructed by static initialisation; the 3240 FSystemSettings port adds the 388-byte data block).
// GetSystemSettings() is defined by the engine now (private tree Engine/Src/Port3240_core2.cpp).

/*-----------------------------------------------------------------------------
	FLazyLoadData (FUntypedBulkData subclass, 0x34 bytes, Owner at +0x30). The same four functions exist in HuxleyGap_04.cpp behind
	RECOMP_FLAZYLOADDATA_AS_BULKDATA; that macro must stay undefined (these are the definitions that get linked).
-----------------------------------------------------------------------------*/

// 0x11141920 (inline constructor; 0x10A2C8B0 = FUntypedBulkData::FUntypedBulkData())
FLazyLoadData::FLazyLoadData(UObject* InOwner)
	: FUntypedBulkData()
	, Owner(InOwner)
{
}

// 0x11141940 (slot 1)
INT FLazyLoadData::GetElementSize() const
{
	return 0;
}

// 0x11141950 (slot 4, retn 8): with bEnsureBulkDataIsLoaded the owner loads its data first (UHuxleyLazyLoadObject::LoadObject,
// vtable +276); in both cases the owner then forgets the archive.
void FLazyLoadData::DetachFromArchive(FArchive* Ar, UBOOL bEnsureBulkDataIsLoaded)
{
	if (bEnsureBulkDataIsLoaded)
	{
		((UHuxleyLazyLoadObject*)Owner)->LoadObject();
	}
	((UHuxleyLazyLoadObject*)Owner)->AttachedAr = NULL;
}

// 0x11141920 as HuxleyGame_11.cpp calls it (placement construction into appMalloc'd memory)
FLazyLoadData* __fastcall HxLazyLoadData_Construct(void* Memory, void* Edx, UObject* Owner)
{
	return new(Memory) FLazyLoadData(Owner);
}

/*-----------------------------------------------------------------------------
	UHuxleyLazyLoadObject::LoadDataFromArchive (0x11141A50, retn 0xC: Async + DOUBLE time limit)
-----------------------------------------------------------------------------*/

struct FHuxleyAsyncLazyLoad;
extern void  IncrementalSerializeBegin(FHuxleyAsyncLazyLoad* State);																// Core Port3240_engine.cpp
extern UBOOL IncrementalSerializeTick(FHuxleyAsyncLazyLoad* State, FArchive* Ar, INT Index, DOUBLE TimeLimit);

// 3240 FArchive vtable slot 25 (+0x64, absent in the 2007 FArchive): called with (1,1) before a lazy load and (0,0) after it.
static inline void HxArchiveVSlot25(FArchive* Ar, INT A, INT B)
{
	// NEEDS ENGINE: retail FArchive slot 25 (+100) is base-empty (0x1093E7F0, retn 8) and overridden by FArchiveAsync
	// (0x109D00B0): SetIOMode(bBlockOnIO = A, bLock = B) { assert(!(bIOModeLocked && bLock)); bBlock = A; bIOModeLocked = B;
	// if (outstanding request) bBlock = 1 }. Our FArchive vtable ends at slot 24, so the raw call ran off the table into a
	// neighbouring vtable. Skipped until the engine's FArchive/FArchiveAsync get the virtual.
	(void)Ar; (void)A; (void)B;
}

// Pulls the object's data from the attached archive: synchronously, or in time slices when an async state is given (the slice
// is over when IncrementalSerializeTick says so; the data is then serialized on a later call).
void __fastcall HxLazyLoadObject_LoadDataFromArchive(UObject* ThisObject, void* Edx, FHuxleyAsyncLazyLoad* Async, DOUBLE TimeLimit)
{
	UHuxleyLazyLoadObject* This = (UHuxleyLazyLoadObject*)ThisObject;
	if (This->bLoaded || This->AttachedAr == NULL || This->DataOffsetInFile == 0)
	{
		return;
	}
	FArchive* Ar = (FArchive*)This->AttachedAr;

	if (Async)
	{
		HxArchiveVSlot25(Ar, 1, 1);
	}
	INT SavedPos = 0;
	if (!Async)
	{
		SavedPos = Ar->Tell();									// vtable +0x30
	}

	if (!Ar->Precache(This->DataOffsetInFile, This->DataSizeOnDisk) && Async)	// vtable +0x48
	{
		IncrementalSerializeBegin(Async);						// 0x10999D60
	}

	if (!Async || IncrementalSerializeTick(Async, Ar, 0, TimeLimit))	// 0x1099B800
	{
		UObject::BeginLoad();									// 0x1099BF50
		Ar->Seek(This->DataOffsetInFile);						// vtable +0x3C
		This->UObject::Serialize(*Ar);							// direct (non-virtual) call
		UObject::EndLoad();										// 0x109AC8D0
	}

	if (Async)
	{
		HxArchiveVSlot25(Ar, 0, 0);
	}
	else
	{
		Ar->Seek(SavedPos);
	}
}

/*-----------------------------------------------------------------------------
	FLazyLoadAsyncLoadObject vtable (0x11165310 / 0x1115D700 / 0x1115D730): the Huxley subclass of the engine's FAsyncLoadObject,
	called through its vtable by FAsyncLoadManager (Core Port3240_engine.cpp). __fastcall shims stand in for __thiscall.
-----------------------------------------------------------------------------*/

extern UBOOL FLazyLoadAsyncLoadObject_Tick(BYTE* This, DOUBLE TimeLimit);		// HuxleyGame_11.cpp
extern void  FLazyLoadAsyncLoadObject_Finish(BYTE* This);						// HuxleyGame_11.cpp

// slot 0, 0x11165310: scalar deleting destructor (the exe first resets the vtable to FAsyncLoadObject's)
static void* __fastcall HxLazyLoadRequest_DeletingDtor(BYTE* This, void* Edx, BYTE bFlags)
{
	if (bFlags & 1)
	{
		appFree(This);
	}
	return This;
}
static UBOOL __fastcall HxLazyLoadRequest_Tick(BYTE* This, void* Edx, DOUBLE TimeLimit)	// slot 1 +4
{
	return FLazyLoadAsyncLoadObject_Tick(This, TimeLimit);
}
static void __fastcall HxLazyLoadRequest_Finish(BYTE* This, void* Edx)						// slot 2 +8
{
	FLazyLoadAsyncLoadObject_Finish(This);
}
// slots 3..5 are inherited from the engine's FAsyncLoadObject (vtable 0x11F61774): GetOwner 0x1099B110 (NULL), ShouldDelete 0x1099B120
// (TRUE: the manager deletes the request after Finish), CollectPrecacheEntries 0x1099B130 (nothing; one argument).
static UObject* __fastcall HxLazyLoadRequest_GetOwner(BYTE* This, void* Edx)					// slot 3 +0xC
{
	return NULL;
}
static UBOOL __fastcall HxLazyLoadRequest_ShouldDelete(BYTE* This, void* Edx)					// slot 4 +0x10
{
	return TRUE;
}
static void __fastcall HxLazyLoadRequest_CollectPrecacheEntries(BYTE* This, void* Edx, void* Entries)	// slot 5 +0x14, retn 4
{
}
void* FLazyLoadAsyncLoadObject_vftable[6] =
{
	(void*)&HxLazyLoadRequest_DeletingDtor,
	(void*)&HxLazyLoadRequest_Tick,
	(void*)&HxLazyLoadRequest_Finish,
	(void*)&HxLazyLoadRequest_GetOwner,
	(void*)&HxLazyLoadRequest_ShouldDelete,
	(void*)&HxLazyLoadRequest_CollectPrecacheEntries,
};

/*-----------------------------------------------------------------------------
	UPrimitiveComponent AlphaOverride setter (0x10C6D240, "{{AlphaOverride")
-----------------------------------------------------------------------------*/

// this+0x10C = Value (UPrimitiveComponent::AlphaOverride in the 3240 layout), then, in a world, a deferred reattach (0x10BC5320)
void __fastcall HxPrimitiveComponent_SetFloat10C(UPrimitiveComponent* This, void* Edx, FLOAT Value)
{
	*(FLOAT*)((BYTE*)This + 0x10C) = Value;		// 64BIT: raw offset
	if (GWorld)
	{
		This->BeginDeferredReattach();
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyGameStats::GetMapFilename (0x11164CE0; exec thunk 0x1116A2E0): HuxleyGame_14.cpp wrote the body as a free function
-----------------------------------------------------------------------------*/

extern FString AHuxleyGameStats_GetMapFilename();		// HuxleyGame_14.cpp
FString AHuxleyGameStats::GetMapFilename()
{
	return AHuxleyGameStats_GetMapFilename();
}

// UHuxleySubsystem::DestroyNetDriver (0x111C1620) is defined in HuxleySubsystem_Link.cpp (it forwards to HuxleyGap_09's
// HuxleyOnOwnerStartPrepare: GWorld->GetWorldInfo() then sub_10B74E40, which HuxleyEngine_Link.cpp defines).

/*-----------------------------------------------------------------------------
	AHuxleyPlayerController: Massive ad stubs and the camera shake helpers (exec thunks 0x1114AC90..0x1114B360)
-----------------------------------------------------------------------------*/

// 0x1114B360 / 0x1114AC90: the natives are empty (the exe calls a nullsub): the Massive in-game ad system is stripped.
void AHuxleyPlayerController::ActivateMassiveAD(UBOOL bState)
{
}
void AHuxleyPlayerController::MassiveInitialize()
{
}

// 0x11236510: Offset has reached MaxOffset: take MaxOffset as the new Offset and decay (Time > 1) MaxOffset and Rate, or stop
// the shake altogether (Time <= 1).
void AHuxleyPlayerController::CheckShake(FLOAT& MaxOffset, FLOAT& Offset, FLOAT& Rate, FLOAT Time)
{
	FLOAT Max = MaxOffset;
	if (fabs(Offset) >= fabs(Max))
	{
		Offset = Max;
		if (Time <= 1.0)
		{
			MaxOffset = 0.0f;
			Offset = 0.0f;
			Rate = 0.0f;
		}
		else
		{
			FLOAT Ratio = (FLOAT)(MaxOffset / Rate);
			DOUBLE NewRate;
			if (fabs(Ratio) * Time > 1.0)
			{
				MaxOffset = (FLOAT)(MaxOffset * -1.0);
				NewRate = -1.0 * Rate;
			}
			else
			{
				MaxOffset = (FLOAT)(MaxOffset * (1.0 / Time - 1.0));
				NewRate = Rate / (1.0 / Time - 1.0);
			}
			Rate = (FLOAT)NewRate;
		}
	}
}

// 0x112365D0: advance a signed 16-bit rotation component by Rate * DeltaTime (wrapping at 0x8000), then run the shake check
// on it as a float.
void AHuxleyPlayerController::UpdateShakeRotComponent(FLOAT& Max, INT& Current, FLOAT& Rate, FLOAT Time, FLOAT DeltaTime)
{
	FLOAT Advanced = (FLOAT)(Rate * DeltaTime + (DOUBLE)(WORD)Current);
	INT Wrapped = (WORD)(INT)Advanced;
	Current = Wrapped;
	if (Wrapped > 0x8000)
	{
		Current = Wrapped - 0x10000;
	}
	FLOAT Value = (FLOAT)Current;
	CheckShake(Max, Value, Rate, Time);
	Current = (INT)Value;
}
