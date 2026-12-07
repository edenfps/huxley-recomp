// HuxleyGap_02.cpp -- slice 02 of the unattributed functions in Huxley's code range (huxleygap.tags.tsv idx 37-124).
//
// All 88 functions are the same compiler/script-generated routine: the per-class native-function lookup that UE3's
// script compiler emits for every class with natives (IMPLEMENT_NATIVE_HANDLER(HuxleyGame, <Class>) ->
// void* FindHuxleyGame<Class>Native(TCHAR* NativeName)). AutoInitializeRegistrantsHuxleyGame (0x1118F410) stores each
// one in GNativeLookupFuncs[(*Lookup)++] right after that class's StaticClass() registration. FindNative() then calls
// them in order until one returns non-NULL (the returned pointer is the ADDRESS of the table's Pointer field, which
// the exec-function registration code fills at startup -- the table holds NULL there on disk).
//
// Nothing here is source Huxley wrote: the tables and these lookups come from the generated HuxleyGameClasses output,
// which recomp/Src/Generated/HuxleyRegistrants.cpp already reproduces through IMPLEMENT_FUNCTION. They are NOT
// re-implemented one by one. The only compiled content below is a template that states the exact semantics (one
// wcscmp per entry, case-sensitive, scan to a NULL name), so the integrator can compare against the 88 bodies.
//
// Table entry layouts seen in the exe:
//   8 bytes  { const TCHAR* Name; Native Pointer; }                      (78 tables)
//  12 bytes  { const TCHAR* Name; Native Pointer (member-fn pointer with this-adjust, MSVC multiple-inheritance
//              layout); }                                                (10 tables: classes with a second base/interface:
//              AHuxleyCityNPC, UHuxleyGameEngine, UHuxleyLocalPlayer, UHuxleySceneDataStore, UHuxleySubsystem,
//              UHuxleyUINumericLabel, UHuxleyUIQuestState, UHuxleyGameUISceneClient,
//              UHuxleyGraphicSettingsDataProvider, UHuxleySoundSettingsDataProvider)
// Names are stored as "int" + class + exec name (e.g. L"intUHuxleyCanvasexec...") -- the lookup receives the same form.
//
// The 88 lookups (addr, generated name, table address, entry stride):
//   0x11137DA0  FindUHuxleyCanvasNative   table 0x12372A50  stride 8
//   0x11137E00  FindAHuxleyCarriedObjectNative   table 0x12372A98  stride 8
//   0x11137E60  FindAHuxleyCharacterNative   table 0x12372AA8  stride 8
//   0x11137EC0  FindAHuxleyCityNPCNative   table 0x123736C8  stride 12
//   0x11137F30  FindAHuxleyCityTransportNative   table 0x12372AB8  stride 8
//   0x11137F90  FindAHuxleyCTFBaseNative   table 0x12372AC8  stride 8
//   0x11137FF0  FindAHuxleyCTFFlagNative   table 0x12372AE0  stride 8
//   0x11138050  FindUHuxleyCustomizePresetDepotNative   table 0x12372AF8  stride 8
//   0x111380B0  FindUHuxleyDataTableNative   table 0x12372B10  stride 8
//   0x11138110  FindAHuxleyEnemyCharacterNative   table 0x12372B60  stride 8
//   0x11138170  FindAHuxleyEnvActorDoorBaseNative   table 0x12372B70  stride 8
//   0x111381D0  FindUHuxleyExplosionLightNative   table 0x12372B88  stride 8
//   0x11138230  FindAHuxleyGameNative   table 0x12372B98  stride 8
//   0x11138290  FindUHuxleyGameEngineNative   table 0x123737C4  stride 12
//   0x11138300  FindAHuxleyGameObjectiveNative   table 0x12372BD8  stride 8
//   0x11138360  FindAHuxleyGameReplicationInfoNative   table 0x12372BE8  stride 8
//   0x111383C0  FindAHuxleyGameStatsNative   table 0x12372C00  stride 8
//   0x11138420  FindAHuxleyHUDNative   table 0x12372C10  stride 8
//   0x11138480  FindUHuxleyIMENative   table 0x12372C20  stride 8
//   0x111384E0  FindAHuxleyInquisitorProjectileNative   table 0x12372C38  stride 8
//   0x11138540  FindUHuxleyInventoryDataDescriptorNative   table 0x12372C48  stride 8
//   0x111385A0  FindUHuxleyItemSystemNative   table 0x12372C60  stride 8
//   0x11138600  FindUHuxleyItemSystemHelperNative   table 0x12372C70  stride 8
//   0x11138660  FindUHuxleyItemTransactionNative   table 0x12372D08  stride 8
//   0x111386C0  FindAHuxleyKAssetNative   table 0x12372D18  stride 8
//   0x11138720  FindAHuxleyLadderVolumeNative   table 0x12372D28  stride 8
//   0x11138780  FindUHuxleyLazyLoadObjectNative   table 0x12372D38  stride 8
//   0x111387E0  FindUHuxleyLocalPlayerNative   table 0x123745A8  stride 12
//   0x11138850  FindAHuxleyLunaritesTransporterBaseNative   table 0x12372D60  stride 8
//   0x111388B0  FindAHuxleyMMOAnotherPlayerNative   table 0x12372D70  stride 8
//   0x11138910  FindAHuxleyMMOCharacterNative   table 0x12372DB0  stride 8
//   0x11138970  FindAHuxleyMMOCharacter_DecoyNative   table 0x12372DE8  stride 8
//   0x111389D0  FindUHuxleyMMOCustomAnimSetNative   table 0x12372DF8  stride 8
//   0x11138A30  FindUHuxleyMonsterAggroComponentNative   table 0x12372E10  stride 8
//   0x11138A90  FindAHuxleyMultiCharacterNative   table 0x12372E20  stride 8
//   0x11138AF0  FindAHuxleyMultiHUDBaseNative   table 0x12372E30  stride 8
//   0x11138B50  FindAHuxleyMutatorNative   table 0x12372E40  stride 8
//   0x11138BB0  FindUHuxleyNetworkTransactionNative   table 0x12372E50  stride 8
//   0x11138C10  FindAHuxleyOthelloRocketLauncherBaseNative   table 0x12372E60  stride 8
//   0x11138C70  FindAHuxleyPawnNative   table 0x12372E80  stride 8
//   0x11138CD0  FindAHuxleyPickupCargoActorNativeNative   table 0x12372EE0  stride 8
//   0x11138D30  FindAHuxleyPlayerControllerNative   table 0x12372EF0  stride 8
//   0x11138D90  FindUHuxleyPlayerMeshDepotNative   table 0x12372FA8  stride 8
//   0x11138DF0  FindUHuxleyPlayerWrapperNative   table 0x12372FE8  stride 8
//   0x11138E50  FindAHuxleyPowerPickupFactoryBaseNative   table 0x12373018  stride 8
//   0x11138EB0  FindUHuxleyProfileSettingsNative   table 0x12373028  stride 8
//   0x11138F10  FindUHuxleyQuestBindInfosNative   table 0x12373048  stride 8
//   0x11138F70  FindUHuxleyQuestMapInfoNative   table 0x12373058  stride 8
//   0x11138FD0  FindAHuxleyRadarDomRadarBaseNativeNative   table 0x12373068  stride 8
//   0x11139030  FindAHuxleyRadarDomRocketTowerBaseNative   table 0x12373078  stride 8
//   0x11139090  FindUHuxleySceneCapture2DComponentNative   table 0x12373088  stride 8
//   0x111390F0  FindUHuxleySceneDataStoreNative   table 0x12373710  stride 12
//   0x11139160  FindAHuxleyScoutNative   table 0x123730A0  stride 8
//   0x111391C0  FindUHuxleySeqAct_FieldSelectNative   table 0x123730B0  stride 8
//   0x11139220  FindUHuxleySkelControl_TurretConstrainedNative   table 0x123730C0  stride 8
//   0x11139280  FindUHuxleySkeletalMeshComponentNative   table 0x123730D8  stride 8
//   0x111392E0  FindAHuxleySpawnPoolBaseNative   table 0x123730E8  stride 8
//   0x11139340  FindUHuxleySpriteComponentNative   table 0x12373100  stride 8
//   0x111393A0  FindUHuxleySubsystemNative   table 0x12373A38  stride 12
//   0x11139410  FindUHuxleySystemSettingsNative   table 0x12373118  stride 8
//   0x11139470  FindUHuxleyTableEntryDataNative   table 0x12373130  stride 8
//   0x111394D0  FindAHuxleyTeamPhysicsVolumeNative   table 0x12373140  stride 8
//   0x11139530  FindUHuxleyTribeItemResourceNative   table 0x12373150  stride 8
//   0x11139590  FindUHuxleyUIGenericDataStoreNative   table 0x12373170  stride 8
//   0x111395F0  FindUHuxleyUIMeshWidgetNative   table 0x12373188  stride 8
//   0x11139650  FindUHuxleyUINumericLabelNative   table 0x123737A0  stride 12
//   0x111396C0  FindUHuxleyUIQuestStateNative   table 0x12373680  stride 12
//   0x11139730  FindAHuxleyVehicleNative   table 0x12373208  stride 8
//   0x11139790  FindAHuxleyVehicleFactory_TrackTurretBaseNative   table 0x12373290  stride 8
//   0x111397F0  FindAHuxleyWeaponNative   table 0x123732B0  stride 8
//   0x11139850  FindAHuxleyWeapon_RocketLauncherBaseNative   table 0x123732C8  stride 8
//   0x111398B0  FindAHuxleyWeaponAmmoChargerBaseNative   table 0x123732E8  stride 8
//   0x11139910  FindUHuxleyWeaponDataNative   table 0x123732F8  stride 8
//   0x11139970  FindAHuxleyWeaponPawnNative   table 0x12373318  stride 8
//   0x111399D0  FindUHuxleyWordFilterNative   table 0x12373328  stride 8
//   0x11139A30  FindUTestMovieTextureNative   table 0x12373348  stride 8
//   0x11139A90  FindUTextComponentNative   table 0x12373358  stride 8
//   0x11139AF0  FindUUnitTestCaseNative   table 0x12373380  stride 8
//   0x11139B50  FindUHuxleyBattleAxisPanelNative   table 0x123733D0  stride 8
//   0x11139BB0  FindUHuxleyBattleFieldInfoPanelNative   table 0x123733E0  stride 8
//   0x11139C10  FindUHuxleyBattleInfoPanelNative   table 0x123733F0  stride 8
//   0x11139C70  FindUHuxleyBugReportMenuNative   table 0x12373400  stride 8
//   0x11139CD0  FindUHuxleyControlSettingsDataProviderNative   table 0x12373418  stride 8
//   0x11139D30  FindUHuxleyGameUISceneClientNative   table 0x123745C0  stride 12
//   0x11139DA0  FindUHuxleyGraphicSettingsDataProviderNative   table 0x12373938  stride 12
//   0x11139E10  FindUHuxleySettingsDataStoreNative   table 0x12373430  stride 8
//   0x11139E70  FindUHuxleySoundSettingsDataProviderNative   table 0x12373884  stride 12
//   0x11139EE0  FindUHuxleyUIBarGraphNative   table 0x12373440  stride 8
#include "RecompEngine.h"

// Reference semantics of every body above (exact exe behaviour). Not used by the build.
struct FRecompNativeEntry8  { const TCHAR* Name; void* Pointer; };
struct FRecompNativeEntry12 { const TCHAR* Name; void* Pointer; INT ThisAdjust; };  // MI member-function pointer = 8 bytes

template<class TEntry>
static void* RecompFindNativeInTable(TEntry* Table, const TCHAR* NativeName)
{
	// Hex-Rays form: for(v1=Table[0].Name; v1; ) { if(!wcscmp(a1,v1)) return &Table[i].Pointer; v1=Table[++i].Name; } return 0;
	for (INT i = 0; Table[i].Name; i++)
	{
		if (wcscmp(NativeName, Table[i].Name) == 0)	// wcscmp, NOT appStricmp: case-sensitive
		{
			return &Table[i].Pointer;
		}
	}
	return NULL;
}

// Force instantiation so the build check covers both layouts.
void* RecompFindNative8 (FRecompNativeEntry8*  T, const TCHAR* N) { return RecompFindNativeInTable(T, N); }
void* RecompFindNative12(FRecompNativeEntry12* T, const TCHAR* N) { return RecompFindNativeInTable(T, N); }
