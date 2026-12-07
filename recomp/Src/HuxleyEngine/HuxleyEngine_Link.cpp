// HuxleyEngine_Link.cpp - link wave 1 (agent "engine"): the Huxley globals and helpers that the HuxleyEngine slices reference
// and nobody defined. Everything here is reconstructed from the retail exe (addresses in the comments); the engine-side items
// (frame limiter, net package filter, DumpSequence, the async load manager, ...) live in the private engine tree
// (C:\HuxleyEngine3240\Src\{Core,Engine}\Src\Port3240_engine.cpp), not here.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleyEngine_05.types.h"
#include "HuxleyEngine_03.types.h"		// FHuxleyEngineSlot, FHuxleyWatchList, FHuxleyResourceRecord (+ the 01 / 02 types)

#pragma comment(lib, "psapi.lib")		// UHuxleyGameViewportClient::Exec (HuxleyEngine_03.cpp) calls GetProcessMemoryInfo

/*-----------------------------------------------------------------------------
	Globals (data addresses in the exe; initial values read from the IDB: .data initialisers, everything else is BSS = 0)
-----------------------------------------------------------------------------*/

// 0x123F0724 data / 0x123F0728 num / 0x123F072C max: the process-wide array of 36-byte records. GHuxClientContexts is its slice 02
// name; slices 03 / 04 now reach it through macros (GHuxleyEngineSlots, GHuxleyEngineSlotCount, GHuxleyEngineTable).
TArray<FHuxClientContext>	GHuxClientContexts;
FArray						GHuxleyTexturePresetArray;		// 0x123F0730 data / +4 num / +8 max, 216-byte FTextureLODSettings records
class FHuxleyAsyncNetPendingWorld* GAsyncNetPendingWorld = NULL;	// 0x123F04C4
class FHuxleyTcpLink*		g_lpActiveTcpLink = NULL;		// 0x1239A7A0
class FHuxleyTcpLink*		g_lpServerTcpLink = NULL;		// the dedicated-server link (set by UHuxleyGameEngine::Init, 0x111A9060)
TArray<UObject*>			GHuxClientContextObjects;		// 0x123BCA14: a 3240 engine global array (stand-in definition until the engine port owns it)
FString						GHuxStatAppendedName;			// 0x123F0710
FString						GHuxleyActorNamesFilter;		// 0x123F0704
TMap<FString, INT>			GHuxleyFlags;					// 0x123761C8 (FSET / FUNSET / FGET); HuxleyEngine_03.cpp reaches it as GHuxleyDebugFlags
UClass*						GHuxleyActorNamesClass = NULL;	// 0x123F04A0
// 0x1239945C is GFPSCounter.Total (engine Launch.cpp), read directly by HuxleyEngine_01 / HuxleyGap_18 (no recomp copy)
FLOAT						GCriticalLastFPS = 0.f;			// 0x123F048C
FLOAT						GCriticalLastMS = 0.f;			// 0x123F0490
FLOAT						GCriticalTimeRatio = 0.9f;		// 0x12375E40 (.data: 0x3F66666A)
UBOOL						GHuxleyFPSWarning = FALSE;		// 0x123F0494 (also read as GCriticalTimeCheck by HuxleyEngine_01.cpp, now through a macro)
INT							GHuxEngineInstanceCounter = 0;	// 0x123F04D8
INT							GHuxleyDummyViewport = 0;		// 0x123F04D4
INT							GHuxleyEngineTableEnabled = 0;	// 0x123F04D0
// GHuxleyHDRSupported (0x123DA42C) is GSystemSettings.bAllowFloatingPointRenderTargets - see HuxleyEngine_01.cpp
// 0x123D9514 is the engine's GInitShadersOnDemand (ShaderManager.cpp); UHuxleyGameEngine::LoadMap writes it directly
// PORT3240: 0x123A2C08 is the engine GIsDumpingMovie (Core.cpp), read directly by UHuxleyGameEngine::ApplySystemSettings
INT							GHuxleyLogFilterActive = 0;		// 0x12399DD0
INT							GHuxleyMinNetVersion = 3077;	// 0x1235D804 (.data) "MINVER="
INT							GHuxleyNetVersion = 3240;		// 0x1235D7FC (.data) "VER="
INT							GHuxleyTickLimit = 0;			// 0x123761F8
INT							GHuxleyTickLock = 0;			// 0x123761FC
INT							GHuxleyTickStatEnabled = 0;		// 0x123F049C
// g_CompatibilityLevelInfo (0x12399D50) is defined in ClientTcpLink_Link.cpp (net agent); HuxleyEngine_05.cpp now declares it DWORD to match.
DWORD						g_dwCompatibilityLevelD70 = 0;	// 0x12399D70
UBOOL						GHuxleyActorNamesWithTag = FALSE;	// 0x123F04A4
UBOOL						GHuxleyNetStatOverlay = FALSE;	// 0x123F0488
UBOOL						GHuxleyWatchActive = FALSE;		// 0x123F0700
BYTE*						GHuxleyLogSettings = NULL;		// 0x123C0E60 (+0xC10 -> struct whose +8 holds the category mask)

// 0x123F0498: head of the intrusive list of watch groups; every FHuxleyWatchList links itself in when it is constructed.
FHuxleyWatchList* GHuxleyWatchGroupList = NULL;
FHuxleyWatchList  GHuxleyWatchList;						// 0x123F04F8 (constructed by the static initialiser 0x11C7D3D0)

/*-----------------------------------------------------------------------------
	FHuxleyWatchList: the "STAT GENERIC" property watch group (FHuxleyStatGroup of HuxleyEngine_01.cpp)
-----------------------------------------------------------------------------*/

// 0x11C7D3D0: wcscpy_s(Name, 256, "Generic"); NextGroup = old head; head = this; atexit(0x11C9D740)
FHuxleyWatchList::FHuxleyWatchList()
{
	appStrncpy(Name, TEXT("Generic"), 256);
	FirstStat = NULL;
	NextGroup = GHuxleyWatchGroupList;
	GHuxleyWatchGroupList = this;
}

// 0x1119BDD0: the exe's "HasWatch" removes the watch Object.Property and says whether one was removed (the STAT GENERIC
// command toggles with it).
UBOOL FHuxleyWatchList::HasWatch(UObject* Object, UProperty* Property)
{
	return RemovePropertyStat(Object, Property);
}

// 0x1119BC70
void FHuxleyWatchList::AddWatch(UObject* Object, UProperty* Property)
{
	AddPropertyStat(Object, Property);
}

// 0x1119B9B0
void FHuxleyWatchList::Draw(FCanvas* Canvas, INT X, INT Y)
{
	Render(Canvas, X, Y);
}

/*-----------------------------------------------------------------------------
	Engine bookkeeping helpers
-----------------------------------------------------------------------------*/

// 0x1119F670 (thiscall on Slot+0x10): TMap<FString,UPackage*>::Set; the key compares case-insensitively (FString equality)
void HuxleyRegisterPackageName(FHuxleyEngineSlot* Slot, const TCHAR* PackageName, UPackage* Package)
{
	Slot->Packages.Set(PackageName, Package);
}

// 0x1119FBD0: the engine's unstable quicksort (insertion sort below 9 elements) over the 36-byte records, ascending by +0x18
struct FHuxleyResourceRecordSizeCompare
{
	static INT Compare(const FHuxleyResourceRecord& A, const FHuxleyResourceRecord& B)
	{
		return A.UsedSize - B.UsedSize;
	}
};
void HuxleySortResourceRecords(FHuxleyResourceRecord* Data, INT Num)
{
	Sort<FHuxleyResourceRecord, FHuxleyResourceRecordSizeCompare>(Data, Num);
}

// 0x111A1060 (thiscall on the map): TMap<INT,FHuxleyPendingProgress>::Set, returns the stored value. The pair is
// {HashNext, Key, Value[24]} = 32 bytes, which is what the engine TMap lays out.
FHuxleyPendingProgress* HxSetProgress(FMap_Mirror* Map, INT Key, const FHuxleyPendingProgress& Value)
{
	return &((TMap<INT, FHuxleyPendingProgress>*)Map)->Set(Key, Value);
}

// 0x111A6290 (thiscall): the map's destructor (pairs freed, hash freed). Leaves the mirror empty.
void HxProgressMap_Destroy(FMap_Mirror* Map)
{
	((TMap<INT, FHuxleyPendingProgress>*)Map)->~TMap();
	appMemzero(Map, sizeof(*Map));
}

// 0x10A794C0: a THISCALL member of UEngine (3240, "LightLOD"): stores the quality at UEngine+0x380 and tells the world's scene
// (vtable +112 of the object at GWorld+0x48; quality 3 and up is sent as 100). 64BIT: all offsets.
void HxEngineSetLightQuality(UEngine* Engine, INT Quality)
{
	*(INT*)((BYTE*)Engine + 0x380) = Quality;
	if (GWorld)
	{
		void* Scene = GWorld->Scene;	// exe: GWorld+0x48
		if (Scene)
		{
			((FSceneInterface*)Scene)->SetLightLOD(Quality >= 3 ? 100 : Quality, TRUE);	// FScene slot 28 (named)
		}
	}
}

// 0x10B74E40 (cdecl, engine): called right after GWorld->GetWorldInfo() by every travel routine and by DestroyNetDriver. Closes
// the net driver's server connection and forgets the driver. Returns GWorld.
UObject* sub_10B74E40()
{
	if (GWorld->NetDriver)
	{
		UNetConnection* Connection = GWorld->NetDriver->ServerConnection;
		if (Connection)
		{
			Connection->Close();			// 0x10B45C70 ("Close %s %s %s")
		}
		GWorld->NetDriver = NULL;
	}
	return GWorld;
}

// HuxleyGap_05.cpp still calls the frame limiter by its old stand-in name; the engine's is appUpdateTimaAndHandleMaxTickRate.
extern void appUpdateTimaAndHandleMaxTickRate();
void UpdateTimeAndHandleMaxTickRate()
{
	appUpdateTimaAndHandleMaxTickRate();
}

/*-----------------------------------------------------------------------------
	FHuxStatNotifyProviderFile3240 = the engine's FStatNotifyProvider_File (same layout: vptr, ProviderName, bIsEnabled,
	CurrentFrame (-1), File, AppendedName). The base constructor is protected in the engine, so it is reproduced here from the
	exe (0x10A18D50); Init and WriteString go to the engine / mirror its body (0x10A1F190, 0x10A1EDD0).
-----------------------------------------------------------------------------*/

// 0x10A18D50
FHuxStatNotifyProviderFile3240::FHuxStatNotifyProviderFile3240(const TCHAR* InProviderName)
{
	ProviderName = InProviderName;
	bEnabled = FALSE;
	Reserved12 = -1;
	if (GConfig)
	{
		GConfig->GetBool(TEXT("StatNotifyProviders"), InProviderName, (UBOOL&)bEnabled, GEngineIni);
	}
	bEnabled = bEnabled || ParseParam(appCmdLine(), ProviderName);
}

extern UBOOL StatNotifyProviderFile_Init(void* Provider);	// private engine tree (Core Port3240_engine.cpp): FStatNotifyProvider_File::Init on Provider
// 0x10A1F190 = FStatNotifyProvider_File::Init (builds <log dir><game name>[STATFILE=][_ed]<AppendedName> and opens a writer)
UBOOL FHuxStatNotifyProviderFile3240::InitFile()
{
	return StatNotifyProviderFile_Init(this);
}

// 0x10A1EDD0 = FStatNotifyProvider_File::WriteString (protected in the engine)
void CDECL FHuxStatNotifyProviderFile3240::WriteString(const ANSICHAR* Format, ...)
{
	check(File);
	ANSICHAR Buffer[1024];
	va_list ArgPtr;
	va_start(ArgPtr, Format);
	INT Length = appGetVarArgsAnsi(Buffer, ARRAY_COUNT(Buffer), ARRAY_COUNT(Buffer) - 1, Format, ArgPtr);	// 0x1097A940
	((FArchive*)File)->Serialize(Buffer, Length);						// File vtable +4
}

/*-----------------------------------------------------------------------------
	FArchiveTypedObjectReferenceCollector::CollectObject (0x1119BF70; "FHuxleyReferenceCollector::Collect" of slice 03)
-----------------------------------------------------------------------------*/

// Rejects objects whose class derives from one of the ClassFilter entries (a NULL entry rejects everything), objects outside
// LimitOuter, and objects already collected; a newly collected object is serialized into the collector when it recurses.
INT FArchiveTypedObjectReferenceCollector::CollectObject(UObject* Object, INT bAlreadyChecked)
{
	if (!bAlreadyChecked)
	{
		for (INT FilterIndex = 0; FilterIndex < ClassFilter.Num(); FilterIndex++)
		{
			UClass* Filter = ClassFilter(FilterIndex);
			if (Filter == NULL)
			{
				return 0;
			}
			if (Object->GetClass() && Object->GetClass()->IsChildOf(Filter))
			{
				return 0;
			}
		}
	}
	if (LimitOuter != NULL
		&& Object != LimitOuter && Object->GetOuter() != LimitOuter
		&& (bRequireDirectOuter || !Object->IsIn(LimitOuter)))
	{
		return 0;
	}
	if (ObjectArray->FindItemIndex(Object) == INDEX_NONE)
	{
		ObjectArray->AddItem(Object);
		if (bSerializeRecursively)
		{
			Object->Serialize(*this);		// vtable +48
		}
	}
	return 1;
}

/*-----------------------------------------------------------------------------
	UHuxleyAsyncNetPendingLevel: IMPLEMENT_CLASS pieces (HuxleyEngine.cpp)
-----------------------------------------------------------------------------*/
IMPLEMENT_CLASS(UHuxleyAsyncNetPendingLevel);

/*-----------------------------------------------------------------------------
	FHuxleyDebugToolExec::Exec (0x110DF140, huxleyed.cpp)
-----------------------------------------------------------------------------*/

// "EDITTABLE <DataTable path> <entry>" finds the UHuxleyDataTable and opens one entry in a property window
// (FDebugToolExec::EditObject); every other command goes to FDebugToolExec::Exec (EDITACTOR/EDITOBJECT/...).
UBOOL FHuxleyDebugToolExec::Exec(const TCHAR* Cmd, FOutputDevice& Ar)
{
	if (!ParseCommand(&Cmd, TEXT("EDITTABLE")))
	{
		return FDebugToolExec::Exec(Cmd, Ar);									// PORT3240: retail 0x110DF2AF -> FDebugToolExec::Exec 0x1142FAB0
	}
	FString TablePath;
	if (ParseToken(Cmd, TablePath, FALSE))
	{
		UHuxleyDataTable* Table = (UHuxleyDataTable*)UObject::StaticLoadObject(UHuxleyDataTable::StaticClass(), NULL, *TablePath, NULL, LOAD_None, NULL, TRUE);	// 0x109AE090
		if (Table)
		{
			FString EntryIndex = ParseToken(Cmd, FALSE);
			UObject* Entry = Table->FindEntry(appAtoi(*EntryIndex));			// vtable +288
			if (Entry)
			{
				EditObject(Entry);												// PORT3240: retail 0x110DF232 -> FDebugToolExec::EditObject 0x1142F990
			}
			else
			{
				Ar.Logf(TEXT("Target entry object not found"));
			}
			return TRUE;
		}
	}
	Ar.Logf(TEXT("Target DataTable not found"));
	return TRUE;
}

// Slot 0 of the base (FStatNotifyProvider_File::Init, 0x10A1F190); FHuxStatNotifyProvider_XML overrides it.
UBOOL FHuxStatNotifyProviderFile3240::Init()
{
	return InitFile();
}
