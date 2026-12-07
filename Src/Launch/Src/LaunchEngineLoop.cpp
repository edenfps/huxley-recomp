 /*=============================================================================
	LaunchEngineLoop.cpp: Main engine loop.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "LaunchPrivate.h"
#include "UnConsoleSupportContainer.h"
#include "UnProfiler.h"

// Static linking support forward declaration.
void InitializeRegistrantsAndRegisterNames();

//	AutoInitializeRegistrants* declarations.
	extern void AutoInitializeRegistrantsCore( INT& Lookup );
	extern void AutoInitializeRegistrantsEngine( INT& Lookup );
	extern void AutoInitializeRegistrantsGameFramework( INT& Lookup );
	extern void AutoInitializeRegistrantsUnrealScriptTest( INT& Lookup );
#if WITH_UE3_NETWORKING
	extern void AutoInitializeRegistrantsIpDrv( INT& Lookup );
#endif	//#if WITH_UE3_NETWORKING
#if defined(XBOX)
	extern void AutoInitializeRegistrantsXeAudio( INT& Lookup );
	extern void AutoInitializeRegistrantsXeDrv( INT& Lookup );
#if WITH_UE3_NETWORKING
	extern void AutoInitializeRegistrantsOnlineSubsystemLive( INT& Lookup );
#endif	//#if WITH_UE3_NETWORKING
#elif PS3
	extern void AutoInitializeRegistrantsPS3Drv( INT& Lookup );
#elif _WINDOWS  // !!! FIXME: some of these will be Unix, too!
	extern void AutoInitializeRegistrantsEditor( INT& Lookup );
	extern void AutoInitializeRegistrantsUnrealEd( INT& Lookup );
	extern void AutoInitializeRegistrantsALAudio( INT& Lookup );
	extern void AutoInitializeRegistrantsWinDrv( INT& Lookup );
#endif
#if   GAMENAME == WARGAME
	extern void AutoInitializeRegistrantsWarfareGame( INT& Lookup );
#if _WINDOWS
	extern void AutoInitializeRegistrantsWarfareEditor( INT& Lookup );
#if WITH_PANORAMA
	#if WITH_UE3_NETWORKING
		extern void AutoInitializeRegistrantsOnlineSubsystemLive( INT& Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#endif
#if !CONSOLE
	#if WITH_UE3_NETWORKING
		extern void AutoInitializeRegistrantsOnlineSubsystemPC( INT& Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#if PS3
	#if WITH_UE3_NETWORKING
		extern void AutoInitializeRegistrantsOnlineSubsystemPS3( INT& Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#if defined(XBOX)
	#if WITH_UE3_NETWORKING
		extern void AutoInitializeRegistrantsVinceOnlineSubsystemLive( INT& Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#elif GAMENAME == GEARGAME
	extern void AutoInitializeRegistrantsGearGame( INT& Lookup );
#if !CONSOLE
	extern void AutoInitializeRegistrantsGearEditor( INT& Lookup );
#endif
#elif GAMENAME == UTGAME
	extern void AutoInitializeRegistrantsUTGame( INT& Lookup );
#if !CONSOLE
	extern void AutoInitializeRegistrantsUTEditor( INT& Lookup );
#if WITH_GAMESPY
	#if WITH_UE3_NETWORKING
		extern void AutoInitializeRegistrantsOnlineSubsystemGameSpy( INT& Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#elif PS3
#if WITH_GAMESPY
	#if WITH_UE3_NETWORKING
		extern void AutoInitializeRegistrantsOnlineSubsystemGameSpy( INT& Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#endif

#elif GAMENAME == EXAMPLEGAME
	extern void AutoInitializeRegistrantsExampleGame( INT& Lookup );
#if !CONSOLE
	extern void AutoInitializeRegistrantsExampleEditor( INT& Lookup );
	#if WITH_UE3_NETWORKING
		extern void AutoInitializeRegistrantsOnlineSubsystemPC( INT& Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#elif GAMENAME == HUXLEYGAME
	extern void AutoInitializeRegistrantsHuxleyGame( INT& Lookup );
	extern void AutoInitializeRegistrantsHuxleyMMOGame( INT& Lookup );
	extern void AutoInitializeRegistrantsHuxleyEd( INT& Lookup );
	extern void AutoInitializeRegistrantsOnlineSubsystemGameSpy( INT& Lookup );
#else
	#error Hook up your game name here
#endif

//	AutoGenerateNames* declarations.
	extern void AutoGenerateNamesCore();
	extern void AutoGenerateNamesEngine();
	extern void AutoGenerateNamesGameFramework();
	extern void AutoGenerateNamesUnrealScriptTest();
#if !CONSOLE && !PLATFORM_UNIX
	extern void AutoGenerateNamesEditor();
	extern void AutoGenerateNamesUnrealEd();
#endif
#if WITH_UE3_NETWORKING
	extern void AutoGenerateNamesIpDrv();
#endif	//#if WITH_UE3_NETWORKING
#if XBOX
	#if WITH_UE3_NETWORKING
		extern void AutoGenerateNamesOnlineSubsystemLive();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#if   GAMENAME == WARGAME
	extern void AutoGenerateNamesWarfareGame();
#if !CONSOLE
	extern void AutoGenerateNamesWarfareEditor();
#if WITH_PANORAMA
	#if WITH_UE3_NETWORKING
		extern void AutoGenerateNamesOnlineSubsystemLive();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#if WITH_UE3_NETWORKING
	extern void AutoGenerateNamesOnlineSubsystemPC();
#endif	//#if WITH_UE3_NETWORKING

#elif PS3
	#if WITH_UE3_NETWORKING
		extern void AutoGenerateNamesOnlineSubsystemPS3();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#if XBOX
	#if WITH_UE3_NETWORKING
		extern void AutoGenerateNamesVinceOnlineSubsystemLive();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#elif GAMENAME == GEARGAME
	extern void AutoGenerateNamesGearGame();
#if !CONSOLE
	extern void AutoGenerateNamesGearEditor();
#endif
#elif GAMENAME == UTGAME
	extern void AutoGenerateNamesUTGame();
#if !CONSOLE
	extern void AutoGenerateNamesUTEditor();
#if WITH_GAMESPY
	#if WITH_UE3_NETWORKING
		extern void AutoGenerateNamesOnlineSubsystemGameSpy();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#elif PS3
#if WITH_GAMESPY
	#if WITH_UE3_NETWORKING
		extern void AutoGenerateNamesOnlineSubsystemGameSpy();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#endif

#elif GAMENAME == EXAMPLEGAME
	extern void AutoGenerateNamesExampleGame();
#if !CONSOLE
	extern void AutoGenerateNamesExampleEditor();
	#if WITH_UE3_NETWORKING
		extern void AutoGenerateNamesOnlineSubsystemPC();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#elif GAMENAME == HUXLEYGAME
	extern void AutoGenerateNamesHuxleyGame();
	extern void AutoGenerateNamesHuxleyMMOGame();
	extern void AutoGenerateNamesOnlineSubsystemGameSpy();
#else
	#error Hook up your game name here
#endif

/*-----------------------------------------------------------------------------
	Global variables.
-----------------------------------------------------------------------------*/

#define SPAWN_CHILD_PROCESS_TO_COMPILE 0

// General.
#if _WINDOWS && !CONSOLE
extern "C" {HINSTANCE hInstance;}
#endif

#if PS3
// we use a different GPackage here so that PS3 will use PS3Launch.log to not conflict with PC's
// Launch.log when using -writetohost
extern "C" {TCHAR GPackage[64]=TEXT("PS3Launch");}
#else
extern "C" {TCHAR GPackage[64]=TEXT("Launch");}
#endif

/** Critical section used by MallocThreadSafeProxy for synchronization										*/

#if XBOX
/** Remote debug command																					*/
static CHAR							RemoteDebugCommand[1024];		
/** Critical section for accessing remote debug command														*/
static FCriticalSection				RemoteDebugCriticalSection;	
#endif

#if PORT3240_TESTHOOKS
/** PORT3240: -HEAPDEBUG double free: stack of the first free (debugrun.py prints it) */
void* GPort3240HeapDebugFirstFree[18];	// [0..15] stack, [16] block, [17] size
#include "FMallocPort3240Debug.h"
#endif

/** Helper function called on first allocation to create and initialize GMalloc */
void GCreateMalloc()
{
#if PS3
	// this must be called before new (which calls malloc) is called
	FMallocPS3::StaticInit();
	GMalloc = new FMallocPS3();
#elif defined(XBOX)
	GMalloc = new FMallocXenon();
#elif _DEBUG
	//GMalloc = new FMallocDebug();
    GMalloc = new FMallocWindows();
#elif PLATFORM_UNIX
	GMalloc = new FMallocAnsi();
#elif _WINDOWS
	// PORT3240: -HEAPDEBUG = heap-corruption hunter (Core\Inc\FMallocPort3240Debug.h); the command line is not parsed yet here
#if PORT3240_TESTHOOKS
	if ( wcsstr( GetCommandLineW(), L"-HEAPDEBUG" ) )
	{
		GMalloc = new FMallocPort3240Debug();
	}
	else
#endif
	{
		GMalloc = new FMallocWindows();
	}
#else
	#error Please define your platform.
#endif

#if _WINDOWS && !defined(XBOX)
	// PORT3240: retail GCreateMalloc 0x109092A6: "-profilememory" on the command line wraps the allocator in the memory profiler
	// (a 0xFC byte FMallocProfiler, written to MemoryProfiler.*) before the thread safe proxy check below
	C_ASSERT( sizeof(FMallocProfiler) == 0xFC );
	if( appStrfind( GetCommandLineW(), TEXT("-profilememory") ) )
	{
		GMalloc = new FMallocProfiler( GMalloc );
	}
#endif

#if TRACK_MEM_USING_STAT_SECTIONS
	GMalloc = new FMallocProxySimpleTrack( GMalloc );
#elif KEEP_ALLOCATION_BACKTRACE
    #if _WINDOWS
	    GMalloc = new FMallocProfiler( GMalloc );
    #else
	    GMalloc = new FMallocDebugProxy( GMalloc );
    #endif
#elif USE_MALLOC_PROFILER
	GMalloc = new FMallocProfiler( GMalloc );
#endif

	// if the allocator is already thread safe, there is no need for the thread safe proxy
	if (!GMalloc->IsInternallyThreadSafe())
	{
		GMalloc = new FMallocThreadSafeProxy( GMalloc );
	}
}

#if defined(XBOX)
static FOutputDeviceFile					Log;
static FOutputDeviceAnsiError				Error;
static FFeedbackContextAnsi					GameWarn;
static FFileManagerXenon					FileManager;
#elif PS3
static FSynchronizeFactoryPU				SynchronizeFactory;
static FThreadFactoryPU						ThreadFactory;
static FOutputDeviceFile					Log;
static FOutputDeviceAnsiError				Error;
static FFeedbackContextAnsi					GameWarn;
static FFileManagerPS3						FileManager;
static FQueuedThreadPoolPS3					ThreadPool;
#elif PLATFORM_UNIX
// !!! FIXME: rename these "Linux" things.
static FSynchronizeFactoryLinux				SynchronizeFactory;
static FThreadFactoryLinux					ThreadFactory;
static FOutputDeviceFile					Log;
static FOutputDeviceAnsiError				Error;
static FFeedbackContextAnsi					GameWarn;
static FFileManagerUnix						FileManager;
static FQueuedThreadPoolLinux				ThreadPool;
#else
#include "FFeedbackContextEditor.h"
#include "ALAudio.h"
static FOutputDeviceFile					Log;
static FOutputDeviceWindowsError			Error;
static FFeedbackContextWindows				GameWarn;
static FFeedbackContextEditor				UnrealEdWarn;
static FFileManagerWindows					FileManager;
static FCallbackEventDeviceEditor			UnrealEdEventCallback;
static FCallbackQueryDeviceEditor			UnrealEdQueryCallback;
static FOutputDeviceConsoleWindows			LogConsole;
static FOutputDeviceConsoleWindowsInherited InheritedLogConsole(LogConsole);
static FSynchronizeFactoryWin				SynchronizeFactory;
static FThreadFactoryWin					ThreadFactory;
static FQueuedThreadPoolWin					ThreadPool;
#endif

static FCallbackEventObserver				GameEventCallback;
static FCallbackQueryDevice					GameQueryCallback;

#if !FINAL_RELEASE
	#if WITH_UE3_NETWORKING
		// this will allow the game to receive object propagation commands from the network
		FListenPropagator					ListenPropagator;
	#endif	//#if WITH_UE3_NETWORKING
#endif

extern	TCHAR								GCmdLine[4096];
/** Whether we are using wxWindows or not */
extern	UBOOL								GUsewxWindows;

/** Thread used for async IO manager */
FRunnableThread*							AsyncIOThread;

/** 
* if TRUE then FDeferredUpdateResource::UpdateResources needs to be called 
* (should only be set on the rendering thread)
*/
UBOOL FDeferredUpdateResource::bNeedsUpdate = TRUE;

#if _WINDOWS
#include "..\..\Launch\Resources\resource.h"
/** Resource ID of icon to use for Window */
#if   GAMENAME == WARGAME || GAMENAME == GEARGAME
INT			GGameIcon	= IDICON_GoW;
INT			GEditorIcon	= IDICON_Editor;
#elif GAMENAME == UTGAME
INT			GGameIcon	= IDICON_UTGame;
INT			GEditorIcon	= IDICON_Editor;
#elif GAMENAME == EXAMPLEGAME
INT			GGameIcon	= IDICON_DemoGame;
INT			GEditorIcon	= IDICON_DemoEditor;
#elif GAMENAME == HUXLEYGAME
// PORT3240: retail 0x12358598 / 0x1235859C = 122 / 121 (the exe's two icon groups, Launch\Resources\HuxleyMMOGame.rc)
INT			GGameIcon	= IDICON_HuxleyGame;
INT			GEditorIcon	= IDICON_HuxleyEditor;
#else
	#error Hook up your game name here
#endif

#include "../Debugger/UnDebuggerCore.h"
#endif

#if USE_BINK_CODEC && !USE_NULL_RHI
#include "../Bink/Src/FullScreenMovieBink.h"
#endif

/** global for full screen movie player */
FFullScreenMovieSupport* GFullScreenMovie = NULL;
/** Initialize the global full screen movie player */
void appInitFullScreenMoviePlayer()
{
	check( GFullScreenMovie == NULL );

	// handle disabling of movies (retail 0x109060E0: same three conditions: "nomovie" on the command line, GIsEditor, !GIsGame)
	if( appStrfind(GCmdLine, TEXT("nomovie")) != NULL || GIsEditor || !GIsGame )
	{
		GFullScreenMovie = FFullScreenMovieFallback::StaticInitialize();
	}
	else
	{
#if USE_BINK_CODEC && !USE_NULL_RHI
		GFullScreenMovie = FFullScreenMovieBink::StaticInitialize();
#else
		GFullScreenMovie = FFullScreenMovieFallback::StaticInitialize();
#endif
	}
	check( GFullScreenMovie != NULL );
}

// From UMakeCommandlet.cpp - See if scripts need rebuilding at runtime
extern UBOOL AreScriptPackagesOutOfDate();

// Lets each platform perform any post appInit processing
extern void appPlatformPostInit();

#if WITH_PANORAMA || _XBOX
/**
 * Returns the title id for this game
 * Licensees need to add their own game(s) here!
 */
DWORD appGetTitleId(void)
{
#if   GAMENAME == EXAMPLEGAME
	return 0;
#elif GAMENAME == WARGAME
	return 0x4D530842;
#elif GAMENAME == UTGAME
	return 0x4D5707DB;
#elif GAMENAME == GEARGAME
	return 0x4D53082D;
#elif GAMENAME == HUXLEYGAME
	return 0;
#else
	#error Hook up your game's title id here
#endif
}
#endif

#if WITH_GAMESPY
/**
 * Returns the game name to use with GameSpy
 * Licensees need to add their own game(s) here!
 */
const TCHAR* appGetGameSpyGameName(void)
{
#if GAMENAME == UTGAME
	static TCHAR GSGameName[7];
	GSGameName[0] = TEXT('u');
	GSGameName[1] = TEXT('t');
	GSGameName[2] = TEXT('3');
	GSGameName[3] = TEXT('p');
	GSGameName[4] = TEXT('c');
	GSGameName[5] = 0;
	return GSGameName;
#elif GAMENAME == HUXLEYGAME
	// PORT3240: retail 0x10907C90 (dead code in the exe: nothing calls it) - fills a static buffer, logs it, returns "huxley"
	static TCHAR GSGameName[7];
	GSGameName[0] = TEXT('h');
	GSGameName[1] = TEXT('u');
	GSGameName[2] = TEXT('x');
	GSGameName[3] = TEXT('l');
	GSGameName[4] = TEXT('e');
	GSGameName[5] = TEXT('y');
	GSGameName[6] = 0;
	GLog->Logf( TEXT("appGetGameSpyGameName> returning %s"), GSGameName );
	return GSGameName;
#elif GAMENAME == WARGAME || GAMENAME == GEARGAME || GAMENAME == EXAMPLEGAME
	return NULL;
#else
	#error Hook up your game's GameSpy game name here
#endif
}

/**
 * Returns the secret key used by this game
 * Licensees need to add their own game(s) here!
 */
const TCHAR* appGetGameSpySecretKey(void)
{
#if GAMENAME == UTGAME
	static TCHAR GSSecretKey[7];
	GSSecretKey[0] = TEXT('n');
	GSSecretKey[1] = TEXT('T');
	GSSecretKey[2] = TEXT('2');
	GSSecretKey[3] = TEXT('M');
	GSSecretKey[4] = TEXT('t');
	GSSecretKey[5] = TEXT('z');
	GSSecretKey[6] = 0;
	return GSSecretKey;
#elif GAMENAME == HUXLEYGAME
	// PORT3240: retail 0x10907CF0 (dead code in the exe: nothing calls it)
	static TCHAR GSSecretKey[7];
	GSSecretKey[0] = TEXT('w');
	GSSecretKey[1] = TEXT('e');
	GSSecretKey[2] = TEXT('b');
	GSSecretKey[3] = TEXT('z');
	GSSecretKey[4] = TEXT('e');
	GSSecretKey[5] = TEXT('n');
	GSSecretKey[6] = 0;
	GLog->Logf( TEXT("appGetGameSpySecretKey> returning %s"), GSSecretKey );
	return GSSecretKey;
#elif GAMENAME == WARGAME || GAMENAME == GEARGAME || GAMENAME == EXAMPLEGAME
	return NULL;
#else
	#error Hook up your game's secret key here
#endif
}
#endif

/**
 * The single function that sets the gamename based on the #define GAMENAME
 * Licensees need to add their own game(s) here!
 */
void appSetGameName()
{
	// Initialize game name
#if   GAMENAME == EXAMPLEGAME
	appStrcpy(GGameName, TEXT("Example"));
#elif GAMENAME == WARGAME
	appStrcpy(GGameName, TEXT("War"));
#elif GAMENAME == GEARGAME
	appStrcpy(GGameName, TEXT("Gear"));
#elif GAMENAME == UTGAME
	appStrcpy(GGameName, TEXT("UT"));
#elif GAMENAME == HUXLEYGAME
	appStrcpy(GGameName, TEXT("HuxleyMMO"));
#else
	#error Hook up your game name here
#endif
}

// PORT3240: retail has no -langid= handling (no "langid=" string in the exe; PreInit goes from appInit straight to SUPPRESS=)
#if 0
/**
 *	Grab language name from the commandline if there and set the language
 */
void appSetLanguageFromCmdLine()
{
	// Select which language to set based on commandline
	FString LangIdStr;
	if( Parse( appCmdLine(),TEXT("langid="), LangIdStr ) )
	{
		INT LangId = appStrtoi( *LangIdStr, NULL, 16 );
		FString SetLang(TEXT("INT"));
		switch( LangId )
		{
		case 0x0c07:	// DEU - SUBLANG_GERMAN_AUSTRIAN
		case 0x0407:	// DEU - SUBLANG_GERMAN
		case 0x1407:	// DEU - SUBLANG_GERMAN_LIECHTENSTEIN
		case 0x1007:	// DEU - SUBLANG_GERMAN_LUXEMBOURG
		case 0x0807:	// DEU - SUBLANG_GERMAN_SWISS
			SetLang = TEXT("DEU");
			break;

		case 0x2c0a:	// ESM - SUBLANG_SPANISH_ARGENTINA
		case 0x400a:	// ESM - SUBLANG_SPANISH_BOLIVIA
		case 0x340a:	// ESM - SUBLANG_SPANISH_CHILE
		case 0x240a:	// ESM - SUBLANG_SPANISH_COLOMBIA
		case 0x140a:	// ESM - SUBLANG_SPANISH_COSTA_RICA
		case 0x1c0a:	// ESM - SUBLANG_SPANISH_DOMINICAN_REPUBLIC
		case 0x300a:	// ESM - SUBLANG_SPANISH_ECUADOR
		case 0x440a:	// ESM - SUBLANG_SPANISH_EL_SALVADOR
		case 0x100a:	// ESM - SUBLANG_SPANISH_GUATEMALA
		case 0x480a:	// ESM - SUBLANG_SPANISH_HONDURAS
		case 0x080a:	// ESM - SUBLANG_SPANISH_MEXICAN
		case 0x4c0a:	// ESM - SUBLANG_SPANISH_NICARAGUA
		case 0x180a:	// ESM - SUBLANG_SPANISH_PANAMA
		case 0x3c0a:	// ESM - SUBLANG_SPANISH_PARAGUAY
		case 0x280a:	// ESM - SUBLANG_SPANISH_PERU
		case 0x500a:	// ESM - SUBLANG_SPANISH_PUERTO_RICO
		case 0x540a:	// ESM - SUBLANG_SPANISH_US
		case 0x380a:	// ESM - SUBLANG_SPANISH_URUGUAY
		case 0x200a:	// ESM - SUBLANG_SPANISH_VENEZUELA
			SetLang = TEXT("ESM");
			break;

		case 0x0c0a:	// ESN - SUBLANG_SPANISH
			SetLang = TEXT("ESN");
			break;

		case 0x080c:	// FRA - SUBLANG_FRENCH_BELGIAN
		case 0x0c0c:	// FRA - SUBLANG_FRENCH_CANADIAN	
		case 0x040c:	// FRA - SUBLANG_FRENCH	
		case 0x140c:	// FRA - SUBLANG_FRENCH_LUXEMBOURG	
		case 0x180c:	// FRA - SUBLANG_FRENCH_MONACO
		case 0x100c:	// FRA - SUBLANG_FRENCH_SWISS	
			SetLang = TEXT("FRA");
			break;

		case 0x0410:	// ITA - SUBLANG_ITALIAN
		case 0x0810:	// ITA - SUBLANG_ITALIAN_SWISS
			SetLang = TEXT("ITA");
			break;

		case 0x0c04:	// CHI - SUBLANG_CHINESE_HONGKONG
		case 0x1404:	// CHI - SUBLANG_CHINESE_MACAU
		case 0x0404:	// CHI - SUBLANG_CHINESE_TRADITIONAL
			SetLang = TEXT("CHI");
			break;

		case 0x0412:	// KOR - SUBLANG_KOREAN
			SetLang = TEXT("KOR");
			break;

		case 0x0415:	// POL - SUBLANG_POLISH
			SetLang = TEXT("POL");
			break;

		case 0x0405:	// CZE - SUBLANG_CZECH
			SetLang = TEXT("CZE");
			break;

		case 0x040e:	// HUN - SUBLANG_HUNGARIAN
			SetLang = TEXT("HUN");
			break;

		case 0x0419:	// RUS - SUBLANG_RUSSIAN
			SetLang = TEXT("RUS");
			break;
		}

		UObject::SetLanguage( *SetLang );

		switch( LangId )
		{
			case 0x080a:	// ESM - SUBLANG_SPANISH_MEXICAN
			case 0x500a:	// ESM - SUBLANG_SPANISH_PUERTO_RICO
			case 0x540a:	// ESM - SUBLANG_SPANISH_US
			case 0x0c0c:	// FRA - SUBLANG_FRENCH_CANADIAN
			case 0x1009:	// INT - SUBLANG_ENGLISH_CAN
			case 0x0409:	// INT - SUBLANG_ENGLISH_US
				GShowESRB = TRUE;
				break;
			default:
//				GShowESRB = FALSE; //always show ESRB type video now
				break;
		}
	}
	else
	{
		GShowESRB = TRUE;
	}
}
#endif

/**
 * A single function to get the list of the script packages that are used by 
 * the current game (as specified by the GAMENAME #define)
 *
 * @param PackageNames					The output array that will contain the package names for this game (with no extension)
 * @param bCanIncludeEditorOnlyPackages	If possible, should editor only packages be included in the list?
 */
void appGetGameScriptPackageNames(TArray<FString>& PackageNames, UBOOL bCanIncludeEditorOnlyPackages)
{
#if CONSOLE || PLATFORM_UNIX
	// consoles and unix NEVER want to load editor only packages
	bCanIncludeEditorOnlyPackages = FALSE;
#endif

#if   GAMENAME == EXAMPLEGAME
	PackageNames.AddItem(TEXT("ExampleGame"));
//	@todo: ExampleEditor is not in .u form yet
//	if (bCanIncludeEditorOnlyPackages)
//	{
//		PackageNames.AddItem(TEXT("ExampleEditor"));
//	}
#elif GAMENAME == WARGAME
	PackageNames.AddItem(TEXT("WarfareGame"));
	PackageNames.AddItem(TEXT("WarfareGameContent"));
	// we need to cook this as it has weapons which players can carry across maps
	// all non-native script packages need to be identified during cook for SHA signing
	PackageNames.AddItem(TEXT("WarfareGameContentWeapons"));
	if (bCanIncludeEditorOnlyPackages)
	{
		PackageNames.AddItem(TEXT("WarfareEditor"));
	}
#elif GAMENAME == GEARGAME
	PackageNames.AddItem(TEXT("GearGame"));
	PackageNames.AddItem(TEXT("GearGameContent"));
	// we need to cook this as it has weapons which players can carry across maps
	//PackageNames.AddItem(TEXT("GearGameContentWeapons"));
	if (bCanIncludeEditorOnlyPackages)
	{
		PackageNames.AddItem(TEXT("GearEditor"));
	}

#elif GAMENAME == UTGAME
	PackageNames.AddItem(TEXT("UTGame"));
	if (bCanIncludeEditorOnlyPackages)
	{
		PackageNames.AddItem(TEXT("UTEditor"));
	}

#elif GAMENAME == HUXLEYGAME
	PackageNames.AddItem(TEXT("HuxleyGame"));
	PackageNames.AddItem(TEXT("HuxleyMMOGame"));
	if (bCanIncludeEditorOnlyPackages)
	{
		PackageNames.AddItem(TEXT("HuxleyEd"));
	}
#else
	#error Hook up your game name here
#endif
}

/**
 * A single function to get the list of the script packages containing native
 * classes that are used by the current game (as specified by the GAMENAME #define)
 * Licensees need to add their own game(s) to the definition of this function!
 *
 * @param PackageNames					The output array that will contain the package names for this game (with no extension)
 * @param bCanIncludeEditorOnlyPackages	If possible, should editor only packages be included in the list?
 */
void appGetGameNativeScriptPackageNames(TArray<FString>& PackageNames, UBOOL bCanIncludeEditorOnlyPackages)
{
#if CONSOLE || PLATFORM_UNIX
	// consoles and unix NEVER want to load editor only packages
	bCanIncludeEditorOnlyPackages = FALSE;
#endif

#if   GAMENAME == EXAMPLEGAME
	PackageNames.AddItem(TEXT("ExampleGame"));
#if XBOX
	#if WITH_UE3_NETWORKING
		// only include this if we are not checking native class sizes.  Currently, the native classes which reside on specific console
		// platforms will cause native class size checks to fail even tho class sizes are hopefully correct on the target platform as the PC 
		// doesn't have access to that native class.
		if( ParseParam(appCmdLine(),TEXT("CHECK_NATIVE_CLASS_SIZES")) == FALSE )
		{
			PackageNames.AddItem(TEXT("OnlineSubsystemLive"));
		}
	#endif	//#if WITH_UE3_NETWORKING
#elif PS3 
#else
	#if WITH_UE3_NETWORKING
		PackageNames.AddItem(TEXT("OnlineSubsystemPC"));
	#endif	//#if WITH_UE3_NETWORKING
#endif
#elif GAMENAME == WARGAME
	PackageNames.AddItem(TEXT("WarfareGame"));
	if (bCanIncludeEditorOnlyPackages)
	{
		PackageNames.AddItem(TEXT("WarfareEditor"));
	}

#if XBOX
	#if WITH_UE3_NETWORKING
		// only include this if we are not checking native class sizes.  Currently, the native classes which reside on specific console
		// platforms will cause native class size checks to fail even tho class sizes are hopefully correct on the target platform as the PC 
		// doesn't have access to that native class.
		if( ParseParam(appCmdLine(),TEXT("CHECK_NATIVE_CLASS_SIZES")) == FALSE )
		{
			PackageNames.AddItem(TEXT("OnlineSubsystemLive"));
			PackageNames.AddItem(TEXT("VinceOnlineSubsystemLive"));
		}
	#endif	//#if WITH_UE3_NETWORKING
#elif PS3
	#if WITH_UE3_NETWORKING
		// only include this if we are not checking native class sizes.  Currently, the native classes which reside on specific console
		// platforms will cause native class size checks to fail even tho class sizes are hopefully correct on the target platform as the PC 
		// doesn't have access to that native class.
		if( ParseParam(appCmdLine(),TEXT("CHECK_NATIVE_CLASS_SIZES")) == FALSE )
		{
			PackageNames.AddItem(TEXT("OnlineSubsystemPS3"));
		}
	#endif	//#if WITH_UE3_NETWORKING
#else
	// DB: Loading both network packages on the PC here addresses the commandlet startup crash.
	#if WITH_UE3_NETWORKING
		#if WITH_PANORAMA
		PackageNames.AddItem(TEXT("OnlineSubsystemLive"));
		#endif
		PackageNames.AddItem(TEXT("OnlineSubsystemPC"));
	#endif	//#if WITH_UE3_NETWORKING
#endif
#elif GAMENAME == GEARGAME
	PackageNames.AddItem(TEXT("GearGame"));
	if (bCanIncludeEditorOnlyPackages)
	{
		PackageNames.AddItem(TEXT("GearEditor"));
	}
#elif GAMENAME == UTGAME
	PackageNames.AddItem(TEXT("UTGame"));
	if (bCanIncludeEditorOnlyPackages)
	{
		PackageNames.AddItem(TEXT("UTEditor"));
	}
#if XBOX
	#if WITH_UE3_NETWORKING
		// only include this if we are not checking native class sizes.  Currently, the native classes which reside on specific console
		// platforms will cause native class size checks to fail even tho class sizes are hopefully correct on the target platform as the PC 
		// doesn't have access to that native class.
		if( ParseParam(appCmdLine(),TEXT("CHECK_NATIVE_CLASS_SIZES")) == FALSE )
		{
			PackageNames.AddItem(TEXT("OnlineSubsystemLive"));
		}
	#endif	//#if WITH_UE3_NETWORKING
#elif PS3 
#if WITH_GAMESPY
	#if WITH_UE3_NETWORKING
		PackageNames.AddItem(TEXT("OnlineSubsystemGameSpy"));
	#endif	//#if WITH_UE3_NETWORKING
#endif
#else
#if WITH_GAMESPY
	#if WITH_UE3_NETWORKING
		PackageNames.AddItem(TEXT("OnlineSubsystemGameSpy"));
	#endif	//#if WITH_UE3_NETWORKING
#endif
#endif
#elif GAMENAME == HUXLEYGAME
	PackageNames.AddItem(TEXT("OnlineSubsystemGameSpy"));
	PackageNames.AddItem(TEXT("HuxleyGame"));
	PackageNames.AddItem(TEXT("HuxleyMMOGame"));
	if (bCanIncludeEditorOnlyPackages)
	{
		PackageNames.AddItem(TEXT("HuxleyEd"));
	}
#else
	#error Hook up your game name here
#endif
}

/**
 * A single function to get the list of the script packages that are used by the base engine.
 *
 * @param PackageNames					The output array that will contain the package names for this game (with no extension)
 * @param bCanIncludeEditorOnlyPackages	If possible, should editor only packages be included in the list?
 */
void appGetEngineScriptPackageNames(TArray<FString>& PackageNames, UBOOL bCanIncludeEditorOnlyPackages)
{
#if CONSOLE || PLATFORM_UNIX
	// consoles and unix NEVER want to load editor only packages
	bCanIncludeEditorOnlyPackages = FALSE;
#endif
	PackageNames.AddItem(TEXT("Core"));
	PackageNames.AddItem(TEXT("Engine"));
	PackageNames.AddItem(TEXT("GameFramework"));
	if( bCanIncludeEditorOnlyPackages )
	{
		PackageNames.AddItem(TEXT("Editor"));
		PackageNames.AddItem(TEXT("UnrealEd"));
	}	
#if GAMENAME != HUXLEYGAME
	PackageNames.AddItem(TEXT("UnrealScriptTest"));
#endif
#if WITH_UE3_NETWORKING
	PackageNames.AddItem(TEXT("IpDrv"));
#endif	//#if WITH_UE3_NETWORKING
}

/**
 * Gets the list of all native script packages that the game knows about.
 * 
 * @param PackageNames The output list of package names
 * @param bExcludeGamePackages TRUE if the list should only contain base engine packages
 * @param bIncludeLocalizedSeekFreePackages TRUE if the list should include the _LOC_int loc files
 */
void GetNativeScriptPackageNames(TArray<FString>& PackageNames, UBOOL bExcludeGamePackages, UBOOL bIncludeLocalizedSeekFreePackages)
{
	// Assemble array of native script packages.
	appGetEngineScriptPackageNames(PackageNames, !GUseSeekFreeLoading);
	if( !bExcludeGamePackages )
	{
		appGetGameNativeScriptPackageNames(PackageNames, !GUseSeekFreeLoading);
	}

	// required for seek free loading
	if( GUseSeekFreeLoading )
	{
	bIncludeLocalizedSeekFreePackages = TRUE;
	}

	// insert any localization for Seek free packages if requested
	if (bIncludeLocalizedSeekFreePackages)
	{
		for( INT PackageIndex=0; PackageIndex<PackageNames.Num(); PackageIndex++ )
		{
			// only insert localized package if it exists
			FString LocalizedPackageName = PackageNames(PackageIndex) + LOCALIZED_SEEKFREE_SUFFIX;
			FString LocalizedFileName;
			if( !GUseSeekFreeLoading || GPackageFileCache->FindPackageFile( *LocalizedPackageName, NULL, LocalizedFileName ) )
			{
				PackageNames.InsertItem(*LocalizedPackageName, PackageIndex);
				// skip over the package that we just localized
				PackageIndex++;
			}
		}
	}
}

/**
 * Gets the list of packages that are precached at startup for seek free loading
 *
 * @param PackageNames The output list of package names
 * @param EngineConfigFilename Optional engine config filename to use to lookup the package settings
 */
void GetNonNativeStartupPackageNames(TArray<FString>& PackageNames, const TCHAR* EngineConfigFilename=NULL)
{
	// if we aren't cooking, we actually just want to use the cooked startup package as the only startup package
	if (!GIsUCC)
	{
		// make sure the startup package exists
		PackageNames.AddItem(FString(TEXT("Startup")));
	}
	else
	{
		// look for any packages that we want to force preload at startup
		TMultiMap<FString,FString>* PackagesToPreload = GConfig->GetSectionPrivate( TEXT("Engine.StartupPackages"), 0, 1, 
			EngineConfigFilename ? EngineConfigFilename : GEngineIni );
		if (PackagesToPreload)
		{
			// go through list and add to the array
			for( TMultiMap<FString,FString>::TIterator It(*PackagesToPreload); It; ++It )
			{
				if (It.Key() == TEXT("Package"))
				{
					// add this package to the list to be fully loaded later
					PackageNames.AddItem(*(It.Value()));
				}
			}
		}
	}
}

/** Huxley retail 0x123D2CEC / 0x123D2CF8 / 0x12399504: [Engine.Engine] PackagesToCompress, PackagesToEncrypt, PackagesToPreload */
TArray<FString> GPackagesToCompress;
TArray<FString> GPackagesToEncrypt;
TArray<FString> GPackagesToPreload;

/**
 * Kicks off a list of packages to be read in asynchronously in the background by the
 * async file manager. The package will be serialized from RAM later.
 * 
 * @param PackageNames The list of package names to async preload
 */
void AsyncPreloadPackageList(const TArray<FString>& PackageNames)
{
	// Iterate over all native script packages and preload them.
	for (INT PackageIndex=0; PackageIndex<PackageNames.Num(); PackageIndex++)
	{
		// let ULinkerLoad class manage preloading
		ULinkerLoad::AsyncPreloadPackage(*PackageNames(PackageIndex));
	}
}

/**
 * Fully loads a list of packages.
 * 
 * @param PackageNames The list of package names to load
 */
void LoadPackageList(const TArray<FString>& PackageNames)
{
	// Iterate over all native script packages and fully load them.
	for( INT PackageIndex=0; PackageIndex<PackageNames.Num(); PackageIndex++ )
	{
		UObject* Package = UObject::LoadPackage(NULL, *PackageNames(PackageIndex), LOAD_None);
	}
}

/**
 * This will load up all of the various "core" .u packages.
 * 
 * We do this as an optimization for load times.  We also do this such that we can be assured that 
 * all of the .u classes are loaded so we can then verify them.
 *
 * @param bExcludeGamePackages	Whether to exclude game packages
 */
void LoadAllNativeScriptPackages( UBOOL bExcludeGamePackages )
{
	TArray<FString> PackageNames;

	// call the shared function to get all native script package names
	GetNativeScriptPackageNames(PackageNames, bExcludeGamePackages, FALSE);

	// load them
	LoadPackageList(PackageNames);
}

/**
 * This function will look at the given command line and see if we have passed in a map to load.
 * If we have then use that.
 * If we have not then use the DefaultLocalMap which is stored in the Engine.ini
 * 
 * @see UGameEngine::Init() for this method of getting the correct start up map
 *
 * @param CommandLine Commandline to use to get startup map (NULL or "" will return default startup map)
 *
 * @return Name of the startup map without an extension (so can be used as a package name)
 */
FString GetStartupMap(const TCHAR* CommandLine)
{
	FURL DefaultURL;
	DefaultURL.LoadURLConfig( TEXT("DefaultPlayer"), GGameIni );

	// convert commandline to a URL
	FString Error;
	TCHAR Parm[4096]=TEXT("");
	const TCHAR* Tmp = CommandLine ? CommandLine : TEXT("");
	if (!ParseToken( Tmp, Parm, ARRAY_COUNT(Parm), 0 ) || Parm[0]=='-')
	{
		appStrcpy(Parm, *FURL::DefaultLocalMap);
	}
	FURL URL(&DefaultURL, Parm, TRAVEL_Partial);

	// strip off extension of the map if there is one
	return FFilename(URL.Map).GetBaseFilename();
}

/**
 * Load all startup packages. If desired preload async followed by serialization from memory.
 * Only native script packages are loaded from memory if we're not using the GUseSeekFreeLoading
 * codepath as we need to reset the loader on those packages and don't want to keep the bulk
 * data around. Native script packages don't have any bulk data so this doesn't matter.
 *
 * The list of additional packages can be found at Engine.StartupPackages and if seekfree loading
 * is enabled, the startup map is going to be preloaded as well.
 */
void LoadStartupPackages()
{
	// should script packages load from memory?
	UBOOL bSerializeStartupPackagesFromMemory = FALSE;
	GConfig->GetBool(TEXT("Engine.StartupPackages"), TEXT("bSerializeStartupPackagesFromMemory"), bSerializeStartupPackagesFromMemory, GEngineIni);

	// Get all native script package names.
	TArray<FString> NativeScriptPackages;
	GetNativeScriptPackageNames(NativeScriptPackages, FALSE, FALSE);

	// Get list of non-native startup packages.
	TArray<FString> NonNativeStartupPackages;
	GetNonNativeStartupPackageNames(NonNativeStartupPackages);

	if( bSerializeStartupPackagesFromMemory )
	{
		// start preloading them
		AsyncPreloadPackageList(NativeScriptPackages);

		if( GUseSeekFreeLoading )
		{
			// kick them off to be preloaded
			AsyncPreloadPackageList(NonNativeStartupPackages);

			// get default startup map
			FString DefaultStartupMap = GetStartupMap(NULL);

			// get commandline startup map
			FString UsedStartupMap = GetStartupMap(appCmdLine());

			// kick off startup map (but don't add it to the list to load later, because UGameEngine::Init will load it)
			// but only if we are loading into the startup map
			if (UsedStartupMap == DefaultStartupMap)
			{
				debugf(TEXT("Preloading (default) startup map %s"), *DefaultStartupMap);
				ULinkerLoad::AsyncPreloadPackage(*DefaultStartupMap);
			}
		}
	}

	// Load the native script packages.
	LoadPackageList(NativeScriptPackages);

	if( !GUseSeekFreeLoading && !GIsEditor )
	{
		// Reset loaders on native script packages as they are always fully loaded. This ensures the memory
		// for the async preloading process can be reclaimed.
		for( INT PackageIndex=0; PackageIndex<NativeScriptPackages.Num(); PackageIndex++ )
		{
			const FString& PackageName = NativeScriptPackages(PackageIndex);
			UPackage* Package = FindObjectChecked<UPackage>(NULL,*PackageName,TRUE);
			UObject::ResetLoaders( Package );
		}
	}
#if !CONSOLE
	// with PC seekfree, the shadercaches are loaded specially, they aren't cooked in, so at 
	// this point, their linkers are still in memory and should be reset
	else
	{
		for (TObjectIterator<UShaderCache> It; It; ++It)
		{
			UObject::ResetLoaders(It->GetOutermost());
		}
	}
#endif

	// Load the other startup packages.
	LoadPackageList(NonNativeStartupPackages);
}

/**
 * Get a list of all packages that may be needed at startup, and could be
 * loaded async in the background when doing seek free loading
 *
 * @param PackageNames The output list of package names
 * @param EngineConfigFilename Optional engine config filename to use to lookup the package settings
 */
void appGetAllPotentialStartupPackageNames(TArray<FString>& PackageNames, const TCHAR* EngineConfigFilename)
{
	// native script packages
	GetNativeScriptPackageNames(PackageNames, FALSE, TRUE);
	// startup packages from .ini
	GetNonNativeStartupPackageNames(PackageNames, EngineConfigFilename);
	// add the startup map
	PackageNames.AddItem(*GetStartupMap(NULL));

	// go through and add localized versions of each package for all known languages
	// since they could be used at runtime depending on the language at runtime
	INT NumPackages = PackageNames.Num();
	for (INT PackageIndex = 0; PackageIndex < NumPackages; PackageIndex++)
	{
		// add the packagename with _XXX language extension
	    for (INT LangIndex = 0; GKnownLanguageExtensions[LangIndex]; LangIndex++)
		{
			PackageNames.AddItem(*(PackageNames(PackageIndex) + TEXT("_") + GKnownLanguageExtensions[LangIndex]));
		}
	}
}

/**
* Add a new entry to the list of shader source files
* Only unique entries which can be loaded are added as well as their #include files
*
* @param ShaderSourceFiles - [out] list of shader source files to add to
* @param ShaderFilename - shader file to add
* @param IncludeRecurseDepth - how deep to recurse when searching for includes
*/
static void AddShaderSourceFileEntry( TArray<FString>& ShaderSourceFiles, const FString& ShaderFilename, UINT IncludeRecurseDepth=5 )
{
	FString ShaderFilenameBase( FFilename(ShaderFilename).GetBaseFilename() );

	// get the filename for the the vertex factory type
	if( !ShaderSourceFiles.ContainsItem(ShaderFilenameBase) )
	{
		// load source string
		FString ShaderSourceData = LoadShaderSourceFile(*ShaderFilenameBase);
		if( ShaderSourceData.Len() > 0 )
		{
			// add to list if file was there
			ShaderSourceFiles.AddItem(ShaderFilenameBase);
			// add shader includes
			if( IncludeRecurseDepth > 0 )
			{				
				TArray<FString> ShaderIncludes;
				GetShaderIncludes(ShaderSourceData,ShaderIncludes);
				for( INT IncludeIdx=0; IncludeIdx < ShaderIncludes.Num(); IncludeIdx++ )
				{
					AddShaderSourceFileEntry( ShaderSourceFiles, ShaderIncludes(IncludeIdx), --IncludeRecurseDepth );
				}
			}			
		}
	}
}

/**
* Generate a list of shader source files that engine needs to load
*
* @param ShaderSourceFiles - [out] list of shader source files to add to
*/
void appGetAllShaderSourceFiles( TArray<FString>& ShaderSourceFiles )
{
	// add all shader source files for hashing
	for( TLinkedList<FVertexFactoryType*>::TIterator FactoryIt(FVertexFactoryType::GetTypeList()); FactoryIt; FactoryIt.Next() )
	{
		FVertexFactoryType* VertexFactoryType = *FactoryIt;
		if( VertexFactoryType )
		{
			FString ShaderFilename(VertexFactoryType->GetShaderFilename());
			AddShaderSourceFileEntry(ShaderSourceFiles,ShaderFilename);
		}
	}
	for( TLinkedList<FShaderType*>::TIterator ShaderIt(FShaderType::GetTypeList()); ShaderIt; ShaderIt.Next() )
	{
		FShaderType* ShaderType = *ShaderIt;
		if( ShaderType )
		{
			FString ShaderFilename(ShaderType->GetShaderFilename());
			AddShaderSourceFileEntry(ShaderSourceFiles,ShaderFilename);
		}
	}
	// also always add the MaterialTemplate.usf shader file
	AddShaderSourceFileEntry(ShaderSourceFiles,FString(TEXT("MaterialTemplate")));
	AddShaderSourceFileEntry(ShaderSourceFiles,FString(TEXT("Common")));
	AddShaderSourceFileEntry(ShaderSourceFiles,FString(TEXT("Definitions")));	
}

/**
* Kick off SHA verification for all shader source files
*/
void VerifyShaderSourceFiles()
{
	// get the list of shader files that can be used
	TArray<FString> ShaderSourceFiles;
	appGetAllShaderSourceFiles(ShaderSourceFiles);
	for( INT ShaderFileIdx=0; ShaderFileIdx < ShaderSourceFiles.Num(); ShaderFileIdx++ )
	{
		// load each shader source file. This will cache the shader source data after it has been verified
		LoadShaderSourceFile(*ShaderSourceFiles(ShaderFileIdx));
	}
}


/**
 * Checks for native class script/ C++ mismatch of class size and member variable
 * offset. Note that only the first and last member variable of each class in addition
 * to all member variables of noexport classes are verified to work around a compiler
 * limitation. The code is disabled by default as it has quite an effect on compile
 * time though is an invaluable tool for sanity checking and bringing up new
 * platforms.
 */
void CheckNativeClassSizes()
{
#if CHECK_NATIVE_CLASS_SIZES  // pass in via /DCHECK_NATIVE_CLASS_SIZES or set CL=/DCHECK_NATIVE_CLASS_SIZES and then this will be activated.  Good for setting up on your continuous integration machine
	debugf(TEXT("CheckNativeClassSizes..."));
	UBOOL Mismatch = FALSE;
	VERIFY_CLASS_SIZE_NODIE(ACoverNode);
	VERIFY_CLASS_SIZE_NODIE(AWeapon);
	VERIFY_CLASS_SIZE_NODIE(AKActor);
	#define NAMES_ONLY
	#define AUTOGENERATE_NAME(name)
	#define AUTOGENERATE_FUNCTION(cls,idx,name)
	#define VERIFY_CLASS_SIZES
	#include "CoreClasses.h"
	#include "EngineGameEngineClasses.h"
	#include "EngineClasses.h"
	#include "EngineAIClasses.h"
	#include "EngineMaterialClasses.h"
	#include "EngineTerrainClasses.h"
	#include "EnginePhysicsClasses.h"
	#include "EngineSequenceClasses.h"
	#include "EngineSoundClasses.h"
	#include "EngineInterpolationClasses.h"
	#include "EngineParticleClasses.h"
	#include "EngineAnimClasses.h"
	#include "EngineDecalClasses.h"
	#include "EngineFogVolumeClasses.h"
	#include "EnginePrefabClasses.h"
	#include "EngineUserInterfaceClasses.h"
	#include "EngineUIPrivateClasses.h"
	#include "EngineUISequenceClasses.h"
	#include "EngineFoliageClasses.h"
	#include "EngineSpeedTreeClasses.h"
	#include "EngineLensFlareClasses.h"
	#include "GameFrameworkClasses.h"
	#include "GameFrameworkAnimClasses.h"
	#include "UnrealScriptTestClasses.h"
#if !CONSOLE	
	#include "EditorClasses.h"
	#include "UnrealEdClasses.h"
	#include "UnrealEdCascadeClasses.h"
	#include "UnrealEdPrivateClasses.h"
#endif
#if WITH_UE3_NETWORKING
	#include "IpDrvClasses.h"
#endif	//#if WITH_UE3_NETWORKING
#if GAMENAME == WARGAME
#include "WarfareGameClasses.h"
#include "WarfareGameCameraClasses.h"
#include "WarfareGameSequenceClasses.h"
#include "WarfareGameSpecialMovesClasses.h"
#include "WarfareGameVehicleClasses.h"
#include "WarfareGameSoundClasses.h"
#include "WarfareGameAIClasses.h"
#if !CONSOLE
	#include "WarfareEditorClasses.h"
#endif
#elif GAMENAME == GEARGAME
#include "GearGameClasses.h"
#include "GearGameCameraClasses.h"
#include "GearGameSequenceClasses.h"
#include "GearGameSpecialMovesClasses.h"
#include "GearGameVehicleClasses.h"
#include "GearGameSoundClasses.h"
#include "GearGameAIClasses.h"
#if !CONSOLE
	#include "GearEditorClasses.h"
#endif
#elif GAMENAME == UTGAME
#include "UTGameClasses.h"
#include "UTGameAnimationClasses.h"
#include "UTGameSequenceClasses.h"
#include "UTGameUIClasses.h"
#include "UTGameAIClasses.h"
#include "UTGameVehicleClasses.h"
#include "UTGameOnslaughtClasses.h"
#include "UTGameUIFrontEndClasses.h"
#if !CONSOLE
	#include "UTEditorClasses.h"
#endif

#elif GAMENAME == EXAMPLEGAME
	#include "ExampleGameClasses.h"
#if !CONSOLE
    #include "ExampleEditorClasses.h"
#endif
#elif GAMENAME == HUXLEYGAME
	// Huxley class headers live in the recomp; its own size check is recomp/Inc/layout-report.txt.
#else
	#error Hook up your game name here
#endif
	#undef AUTOGENERATE_FUNCTION
	#undef AUTOGENERATE_NAME
	#undef NAMES_ONLY
	#undef VERIFY_CLASS_SIZES

	if( ( Mismatch == TRUE ) && ( GIsUnattended == TRUE ) )
	{
		appErrorf( NAME_Error, *LocalizeUnrealEd("Error_ScriptClassSizeMismatch") );
	}
	else if( Mismatch == TRUE )
	{
		appErrorf( NAME_FriendlyError, *LocalizeUnrealEd("Error_ScriptClassSizeMismatch") );
	}
	else
	{
		debugf(TEXT("CheckNativeClassSizes completed with no errors"));
	}
#endif  // #fi CHECK_NATIVE_CLASS_SIZES 
}


//#define EPICINTERNAL_CHECK_FOR_WARFARE_MILESTONE_BUILD 0 // this is set by the build machine
#define EPICINTERNAL_THIS_IS_WARFARE_MILESTONE_BUILD 0 // in the warfare branch set this to 1.  In the main branch set this to 0
/**
 * This is meant for internal epic usage to check and see if the game is allowed to run.
 * This is specifically meant to be used to check and see if warfare is using a special
 * milestone build or not
 **/
void CheckForWarfareMiletoneBuild()
{
	if( ( FString(GGameName) == TEXT("War") )
		&& ( EPICINTERNAL_THIS_IS_WARFARE_MILESTONE_BUILD == 0 )
		)
	{
		appMsgf( AMT_OK, TEXT("Your build is not the special warfare build!  Please use the warfare-artist-sync.bat to get the correct build." ) );
		GIsRequestingExit = TRUE;
	}
}

/**
 * This is meant for internal epic usage to check and see if the editor is allowed to run.  
 * It looks to see if a number of files exist and based on which ones exist and their contents
 * it will either allow the editor to run or it will tell the user to upgrade.
 **/
void CheckForQABuildCandidateStatus()
{
	// check to see here if we are allowed to run the editor!
	// Query whether this is an epic internal build or not.

	// QA build process code
	UBOOL bOnlyUseQABuildSemaphore = FALSE;

	if( ( GFileManager->FileSize( TEXT("\\\\Build-Server-01") PATH_SEPARATOR TEXT("BuildFlags") PATH_SEPARATOR TEXT("OnlyUseQABuildSemaphore.txt") ) >= 0 )
		&& ( FString(GGameName) != TEXT("War") )
		)
	{
		bOnlyUseQABuildSemaphore = TRUE;
	}

	const TCHAR* QABuildInfoFileName = TEXT("\\\\Build-Server-01") PATH_SEPARATOR TEXT("BuildFlags") PATH_SEPARATOR TEXT("QABuildInfo.ini");

	// if the QABuildInfo.ini file exists
	if( GFileManager->FileSize( QABuildInfoFileName ) >= 0 )
	{
		FConfigFile TmpConfigFile;
		TmpConfigFile.Read( QABuildInfoFileName );
		DOUBLE QABuildVersion = 0;

		TmpConfigFile.GetDouble( TEXT("QAVersion"), TEXT("EngineVersion"), QABuildVersion );

		if( ( bOnlyUseQABuildSemaphore == TRUE )
			&& ( GEngineVersion != static_cast<INT>(QABuildVersion) )
			)
		{
			appMsgf( AMT_OK, TEXT("Your build is not the QA Candidate that is being tested.  Please sync to the QA build which is labeled as:  currentQABuildInTesting" ) );
			GIsRequestingExit = TRUE;
		}
		else if( GEngineVersion < static_cast<INT>(QABuildVersion) )
		{
			appMsgf( AMT_OK, TEXT("Your build is out of date.  Please sync to the latest build which labeled as:  latestUnrealEngine3" ) );
			GIsRequestingExit = TRUE;
		}
	}
}

/**
 * Update GCurrentTime/ GDeltaTime while taking into account max tick rate.
 */
void appUpdateTimaAndHandleMaxTickRate()
{
	static DOUBLE LastTime = appSeconds();

	// Figure out whether we want to use real or fixed time step.
	UBOOL bUseFixedTimeStep = GIsBenchmarking;
#if ALLOW_TRACEDUMP
	extern UBOOL GShouldTraceGameTick;
	extern UBOOL GShouldTraceRenderTick;
	bUseFixedTimeStep = bUseFixedTimeStep || GShouldTraceGameTick || GShouldTraceRenderTick;
#endif

	// Calculate delta time and update time.
	if( bUseFixedTimeStep )
	{
		GDeltaTime		= 1.0f / 30.0f;
		LastTime		= GCurrentTime;
		GCurrentTime	+= GDeltaTime;
	}
	else
	{
		// Calculate delta time.
		GCurrentTime		= appSeconds();
		FLOAT DeltaTime		= GCurrentTime - LastTime;

		// PORT3240: retail 0x1090D8A0 clamps a negative delta time to 0 instead of erroring out (no "Detected negative delta time" error)
		if( DeltaTime < 0 )
		{
			DeltaTime = 0;
		}

		// Get max tick rate based on network settings and current delta time.
		FLOAT MaxTickRate	= GEngine->GetMaxTickRate( DeltaTime );
		FLOAT WaitTime		= 0;
		// Convert from max FPS to wait time.
		if( MaxTickRate > 0 )
		{
			WaitTime = Max( 1.f / MaxTickRate - DeltaTime, 0.f );
		}

		// Enforce maximum framerate and smooth framerate by waiting.
		STAT( DOUBLE ActualWaitTime = 0.f ); 
		if( WaitTime > 0 )
		{
			STAT(FScopeSecondsCounter ActualWaitTimeTimer(ActualWaitTime));
			SCOPE_CYCLE_COUNTER(STAT_GameTickWaitTime);

			// Sleep if we're waiting more than 5 ms. We set the scheduler granularity to 1 ms
			// at startup on PC. We reserve 2 ms of slack time which we will wait for by giving
			// up our timeslice.
			if( WaitTime > 5 / 1000.f )
			{
				appSleep( WaitTime - 3 / 1000.f );
			}

			// Give up timeslice for remainder of wait time.
			DOUBLE WaitStartTime = GCurrentTime;
			while( GCurrentTime - WaitStartTime < WaitTime )
			{
				GCurrentTime = appSeconds();
				appSleep( 0 );
			}
		}

		SET_FLOAT_STAT(STAT_GameTickWantedWaitTime,WaitTime * 1000.f);
		SET_FLOAT_STAT(STAT_GameTickAdditionalWaitTime,Max<FLOAT>((ActualWaitTime-WaitTime)*1000.f,0.f));

		GDeltaTime		= GCurrentTime - LastTime;
		LastTime		= GCurrentTime;
	}
}

#if _WINDOWS
/**
* Moved creation of the named mutex into a function so that the MutexName
* array wasn't on the stack during the entire run of the game
*/
extern BOOL   GIsRequestedEd;
extern BOOL	  GIsSecondInstanceRunning;

#endif

/*-----------------------------------------------------------------------------
	FEngineLoop implementation.
-----------------------------------------------------------------------------*/

INT FEngineLoop::PreInit( const TCHAR* CmdLine )
{
	// remember thread id of the main thread
	GGameThreadId = appGetCurrentThreadId();
	GIsGameThreadIdInitialized = TRUE;

	// setup the streaming resource flush function pointer
	GFlushStreamingFunc = &FlushResourceStreaming;

	// Set the game name.
	appSetGameName();

	// Figure out whether we want to override the package map with the seekfree version. Needs to happen before the first call
	// to UClass::Link!
	GUseSeekFreePackageMap = GUseSeekFreePackageMap || ParseParam( CmdLine, TEXT("SEEKFREEPACKAGEMAP") );

// PORT3240: Huxley retail sets GUseSeekFreeLoading after appInit, from the command line and the editor token (0x109108A7)

//test
/*
	// Store OS defined keyboard layout
	GetKeyboardLayoutName( GOSKeyboardLayout );
	// Force english keyboard layout 
	// - will be remapped by keycap system to display correct input keys and by langid to display correct localized text
	LoadKeyboardLayout( TEXT("00000409"), KLF_ACTIVATE|KLF_NOTELLSHELL|KLF_REORDER|KLF_REPLACELANG );
*/
	// Force a log flush after each line
	GForceLogFlush = ParseParam( CmdLine, TEXT("FORCELOGFLUSH") );

	// Override compression settings wrt size.
	GAlwaysBiasCompressionForSize = ParseParam( CmdLine, TEXT("BIASCOMPRESSIONFORSIZE") );

#ifdef XBOX
	appInit( CmdLine, &Log, NULL       , &Error, &GameWarn, &FileManager, &GameEventCallback, &GameQueryCallback, FConfigCacheIni::Factory );
	// WarGame uses a movie so we don't need to load and display the splash screen.
	#if GAMENAME != WARGAME
	appXenonShowSplash(TEXT("Xbox360\\Splash.bmp"));
	#endif
#else  // XBOX
	// This is done in appXenonInit on Xenon.
	GSynchronizeFactory = &SynchronizeFactory;
	GThreadFactory		= &ThreadFactory;

	GThreadPool = &ThreadPool;
	verify(GThreadPool->Create(1));

	FOutputDeviceConsole *LogConsolePtr = NULL;
#if _WINDOWS
	// see if we were launched from our .com command line launcher
	InheritedLogConsole.Connect();
	LogConsolePtr = &InheritedLogConsole;
#endif

	#if GAMENAME == UTGAME
		#if WITH_GAMESPY
		FString ModdedCmdLine(CmdLine);
		FString IgnoredString;
		// Append the default engine ini overload if not present
		if (Parse(CmdLine,TEXT("DEFENGINEINI="),IgnoredString) == FALSE)
		{
			ModdedCmdLine += TEXT(" -DEFENGINEINI=");
			ModdedCmdLine += appGameConfigDir();
			ModdedCmdLine += TEXT("DefaultEngineGameSpy.ini");
			CmdLine = *ModdedCmdLine;
		}
		#endif
	#elif GAMENAME == WARGAME
		#if WITH_PANORAMA
		FString ModdedCmdLine(CmdLine);
		FString IgnoredString;
		// Append the default engine ini overload if not present
		if (Parse(CmdLine,TEXT("DEFENGINEINI="),IgnoredString) == FALSE)
		{
			ModdedCmdLine += TEXT(" -DEFENGINEINI=");
			ModdedCmdLine += appGameConfigDir();
			ModdedCmdLine += TEXT("DefaultEngineG4WLive.ini");
			CmdLine = *ModdedCmdLine;
		}
		#endif
	#endif

	appInit( CmdLine, &Log, LogConsolePtr, &Error, &GameWarn, &FileManager, &GameEventCallback, &GameQueryCallback, FConfigCacheIni::Factory );
#endif	// XBOX

	// PORT3240: retail 0x109104D8: -SUPPRESS=A;B;C right after appInit sets RF_Suppress on each named log category
	{
		FString SuppressList;
		if( Parse( CmdLine, TEXT("SUPPRESS="), SuppressList ) )
		{
			while( SuppressList.Len() > 0 )
			{
				FString SuppressEvent;
				FString SuppressRest;
				if( SuppressList.Split( TEXT(";"), &SuppressEvent, &SuppressRest ) )
				{
					SuppressList = SuppressRest;
				}
				else
				{
					SuppressEvent = SuppressList;
					SuppressList = TEXT("");
				}
				FName SuppressName( *SuppressEvent, FNAME_Add, TRUE );
				SuppressName.SetFlags( RF_Suppress );
				GSys->Suppress.AddUniqueItem( SuppressName );		// PORT3240: retail 0x109106A2-0x109106B3 (GSys+0xC4)
			}
		}
	}

#if _WINDOWS
	// PORT3240: the Huxley exe has neither the second-instance refusal (several clients / dedicated battle servers run side by side)
	// nor the low-resolution refusal: no OneGameError_Message / OneEditorError_Message / ResolutionTooLow strings in it.
#if 0
	if( GIsSecondInstanceRunning )
	{
		FString ErrorMsg;
		if( !GIsRequestedEd )
		{
			ErrorMsg = Localize("Generic", "OneGameError_Message",TEXT("Warfaregame"));
		}
		else
		{
			ErrorMsg = Localize("Generic", "OneEditorError_Message",TEXT("Warfaregame"));
		}
		appMsgf(AMT_OK, *ErrorMsg );
		appRequestExit( FALSE );
	}

	if ( GetSystemMetrics(SM_CXSCREEN) < 800 || GetSystemMetrics(SM_CYSCREEN) < 600 )
	{
		FString LowResWarning = Localize("Generic", "ResolutionTooLow",TEXT("Warfaregame"));
		appMsgf(AMT_OK, *LowResWarning);
		appRequestExit( FALSE );
	}

#endif

	// PORT3240: retail PreInit has no Game Explorer step; it runs at the end of appPlatformInit (UnVcWin32.cpp, retail 0x1097E3A0).
#endif

	// Huxley retail 0x10910726: Webzen package lists of [Engine.Engine] (compress/encrypt are used by the package tools, the
	// preload list is async preloaded by FEngineLoop::Init)
	GConfig->GetArray( TEXT("Engine.Engine"), TEXT("PackagesToCompress"), GPackagesToCompress, GEngineIni );
	GConfig->GetArray( TEXT("Engine.Engine"), TEXT("PackagesToEncrypt"), GPackagesToEncrypt, GEngineIni );
	GConfig->GetArray( TEXT("Engine.Engine"), TEXT("PackagesToPreload"), GPackagesToPreload, GEngineIni );

#if !CONSOLE
	// Figure out whether we're the editor, ucc or the game.
	const SIZE_T CommandLineSize = appStrlen(appCmdLine())+1;
	TCHAR* CommandLine			= new TCHAR[ CommandLineSize ];
	appStrcpy( CommandLine, CommandLineSize, appCmdLine() );
	const TCHAR* ParsedCmdLine	= CommandLine;
	FString Token				= ParseToken( ParsedCmdLine, 0);

	// trim any whitespace at edges of string - this can happen if the token was quoted with leaing or trailing whitespace
	// VC++ tends to do this in its "external tools" config
	Token = Token.Trim();
#endif

	// Initialize system settings before textures are loaded from disk, and the RHI is initialized ...
	const UBOOL bSetupSystemSettingsForEditor = !CONSOLE && (Token == TEXT("EDITOR"));
#if !CONSOLE
	// Huxley retail 0x109108A7: seekfree loading only for the game and ucc, never for the editor
	GUseSeekFreeLoading = ParseParam( CmdLine, TEXT("SEEKFREELOADING") ) && !bSetupSystemSettingsForEditor;
#endif
	GSystemSettings.Initialize( bSetupSystemSettingsForEditor );

	// Initialize global shadow volume setting
	GConfig->GetBool( TEXT("Engine.Engine"), TEXT("AllowShadowVolumes"), GAllowShadowVolumes, GEngineIni );

	// Initialize the RHI.
	RHIInit();

#if _WINDOWS
	// see if we are running a remote desktop session
	UBOOL bRunningRemoteDesktop = GetSystemMetrics(SM_REMOTESESSION);
#endif

#if _WINDOWS
	// PORT3240 (retail FEngineLoop::PreInit 0x10910906..0x10910B6A): the hardware survey runs on every start (GetCompatibilityLevelWindows
	// logs it), the result goes to the global g_CompatibilityLevelInfo and is only compared with the [AppCompat] levels stored by the
	// last run. Retail does NOT call appSetCompatibilityLevel, does not write or flush any ini, has no NVPERFHUD special case and no
	// NotMinSpec message box (no such string in the exe); the Gears first-run CompatLevel logic is gone.
	{
		const FCompatibilityLevelInfo Detected = appGetCompatibilityLevel();
		GCompatibilityLevelInfo = Detected;

		if (!bRunningRemoteDesktop && !bSetupSystemSettingsForEditor)
		{
			INT Previous[3] = { 0, 0, 0 };
			INT Chosen[3] = { 0, 0, 0 };		// retail v197: computed but not read afterwards
			UBOOL bHavePrevious = GConfig->GetInt( TEXT("AppCompat"), TEXT("CompatLevelComposite"), Previous[0], GEngineIni );
			bHavePrevious &= GConfig->GetInt( TEXT("AppCompat"), TEXT("CompatLevelCPU"), Previous[1], GEngineIni );
			bHavePrevious &= GConfig->GetInt( TEXT("AppCompat"), TEXT("CompatLevelGPU"), Previous[2], GEngineIni );

			debugf( NAME_Init, TEXT("Machine  detected compatibility level: Composite: %d. CPU: %d. GPU: %d."), Detected.CompositeLevel, Detected.CPULevel, Detected.GPULevel );
			debugf( NAME_Init, TEXT("Previous detected compatibility level: Composite: %d. CPU: %d. GPU: %d."), Previous[0], Previous[1], Previous[2] );

			if (bHavePrevious)
			{
				appMemcpy( Chosen, Previous, sizeof(Chosen) );
			}

			// -CompatScale=<n> overrides all three
			INT CompatScale = 0;
			if (Parse( appCmdLine(), TEXT("CompatScale="), CompatScale ))
			{
				Chosen[0] = Chosen[1] = Chosen[2] = CompatScale;
				debugf( NAME_Init, TEXT("Compatibility level overriden from the command line: %d"), CompatScale );
			}
			else if (!bHavePrevious)
			{
				Chosen[0] = Detected.CompositeLevel;
				Chosen[1] = Detected.CPULevel;
				Chosen[2] = Detected.GPULevel;
			}
		}
	}
#endif

#if !CONSOLE && !PLATFORM_UNIX   // !!! FIXME: get this into Unix port.
#if SPAWN_CHILD_PROCESS_TO_COMPILE
	// If the scripts need rebuilding, ask the user if they'd like to rebuild them
	if(Token != TEXT("MAKE"))
	{	
		UBOOL bIsDone = FALSE;
		while (!bIsDone && AreScriptPackagesOutOfDate())
		{
			// figure out if we should compile scripts or not
			UBOOL bShouldCompileScripts = GIsUnattended;
			if( ( GIsUnattended == FALSE ) && ( GUseSeekFreeLoading == FALSE ) )
			{
				INT Result = appMsgf(AMT_YesNoCancel,TEXT("Scripts are outdated. Would you like to rebuild now?"));

				// check for Cancel
				if (Result == 2)
				{
					exit(1);
				}
				else
				{
					// 0 is Yes, 1 is No (unlike AMT_YesNo, where 1 is Yes)
					bShouldCompileScripts = Result == 0;
				}
			}

			if (bShouldCompileScripts)
			{
#ifdef _MSC_VER
				// get executable name
				TCHAR ExeName[MAX_PATH];
				GetModuleFileName(NULL, ExeName, ARRAY_COUNT(ExeName));

				// create the new process, with params as follows:
				//  - if we are running unattended, pass on the unattended flag
				//  - if not unattended, then tell the subprocess to pause when there is an error compiling
				//  - if we are running silently, pass on the flag
				void* ProcHandle = appCreateProc(ExeName, *FString::Printf(TEXT("make %s %s"), 
					GIsUnattended ? TEXT("-unattended") : TEXT("-nopauseonsuccess"), 
					GIsSilent ? TEXT("-silent") : TEXT("")));
				
				INT ReturnCode;
				// wait for it to finish and get return code
				while (!appGetProcReturnCode(ProcHandle, &ReturnCode))
				{
					appSleep(0);
				}

				// if we are running unattended, we can't run forever, so only allow one pass of compiling script code
				if (GIsUnattended)
				{
					bIsDone = TRUE;
				}
#else
				// if we can't spawn childprocess, just make within this process
				Token = TEXT("MAKE");
				bIsDone = TRUE;
#endif
			}
			else
			{
				bIsDone = TRUE;
			}
		}

		// reload the package cache, as the child process may have created script packages!
		GPackageFileCache->CachePaths();
	}
#else // SPAWN_CHILD_PROCESS_TO_COMPILE

	// If the scripts need rebuilding, ask the user if they'd like to rebuild them
	// PORT3240: retail 0x10910B8B..0x10910BC9 - not when running the PATCHSCRIPT commandlet
	if(Token != TEXT("MAKE") && Token != TEXT("PATCHSCRIPT") && AreScriptPackagesOutOfDate())
	{
		// If we are unattended, don't popup the dialog, just continue and do nothing
		// Default response in unattended mode for appMsgf is cancel - which exits immediately. It should default to 'No' in this case
		if( ( GIsUnattended == FALSE ) && ( GUseSeekFreeLoading == FALSE ) )
		{
			switch ( appMsgf(AMT_YesNoCancel, TEXT("Scripts are outdated. Would you like to rebuild now?")) )
			{
				case 0:		// Yes - compile
					Token = TEXT("MAKE");
					break;

				case 1:		// No - do nothing
					break;

				case 2:		// Cancel - exit
					appRequestExit( TRUE );
			}
		}
	}

#endif

	if( Token == TEXT("MAKE") )
	{
		// allow ConditionalLink() to call Link() for non-intrinsic classes during make
		GUglyHackFlags |= HACK_ClassLoadingDisabled;

		// Rebuilding script requires some hacks in the engine so we flag that.
		GIsUCCMake = TRUE;
	}
#endif	// CONSOLE

	// Deal with static linking.
	InitializeRegistrantsAndRegisterNames();

	// create global debug communications object (for talking to UnrealConsole)
//#if CONSOLE
#if !FINAL_RELEASE && !SHIPPING_PC_GAME && WITH_UE3_NETWORKING
	GDebugChannel = new FDebugServer();
	GDebugChannel->Init(DefaultDebugChannelReceivePort, DefaultDebugChannelSendPort);
#endif
//#endif

	// Create the streaming manager and add the default streamers.
	FStreamingManagerTexture* TextureStreamingManager = new FStreamingManagerTexture();
	// PORT3240 (retail 0x10910D0B..0x10910EB0): the handlers come from [TextureStreaming] StreamingHandler=Static/LevelForced/LastRender
	// (config order); with none of them configured the defaults are Static and LevelForced.
	{
		TArray<FString> StreamingHandlerNames;
		GConfig->GetArray( TEXT("TextureStreaming"), TEXT("StreamingHandler"), StreamingHandlerNames, GEngineIni );
		UBOOL bAddedHandler = FALSE;
		for( INT HandlerIndex = 0; HandlerIndex < StreamingHandlerNames.Num(); HandlerIndex++ )
		{
			if( StreamingHandlerNames(HandlerIndex) == TEXT("Static") )
			{
				TextureStreamingManager->AddTextureStreamingHandler( new FStreamingHandlerTextureStatic() );
				bAddedHandler = TRUE;
			}
			else if( StreamingHandlerNames(HandlerIndex) == TEXT("LevelForced") )
			{
				TextureStreamingManager->AddTextureStreamingHandler( new FStreamingHandlerTextureLevelForced() );
				bAddedHandler = TRUE;
			}
			else if( StreamingHandlerNames(HandlerIndex) == TEXT("LastRender") )
			{
				TextureStreamingManager->AddTextureStreamingHandler( new FStreamingHandlerTextureLastRender() );
				bAddedHandler = TRUE;
			}
		}
		if( !bAddedHandler )
		{
			TextureStreamingManager->AddTextureStreamingHandler( new FStreamingHandlerTextureStatic() );
			TextureStreamingManager->AddTextureStreamingHandler( new FStreamingHandlerTextureLevelForced() );
		}
	}
	GStreamingManager = new FStreamingManagerCollection();
	GStreamingManager->AddStreamingManager( TextureStreamingManager );
	// PORT3240 (retail 0x10910F24): the static mesh streaming manager joins the collection after the texture manager
	GStaticMeshStreamingManager = new FStreamingManagerStaticMesh();
	GStreamingManager->AddStreamingManager( GStaticMeshStreamingManager );
	
	GIOManager = new FIOManager();

	// Create the async IO manager.
#if XBOX
	FAsyncIOSystemXenon*	AsyncIOSystem = new FAsyncIOSystemXenon();
#elif PS3
	FAsyncIOSystemPS3*		AsyncIOSystem = new FAsyncIOSystemPS3();
#elif _MSC_VER
	FAsyncIOSystemWindows*	AsyncIOSystem = new FAsyncIOSystemWindows();
#elif PLATFORM_UNIX
	FAsyncIOSystemUnix*		AsyncIOSystem = new FAsyncIOSystemUnix();
#else
	#error implement async io manager for platform
#endif
	// This will auto- register itself with GIOMananger and be cleaned up when the manager is destroyed.
	AsyncIOThread = GThreadFactory->CreateThread( AsyncIOSystem, TEXT("AsyncIOSystem"), 0, 0, 0, TPri_BelowNormal );
	check(AsyncIOThread);
#if XBOX
	// See UnXenon.h
	AsyncIOThread->SetProcessorAffinity(ASYNCIO_HWTHREAD);
#endif

	// Init physics engine before loading anything, in case we want to do things like cook during post-load.
	InitGameRBPhys();

#if WITH_FACEFX
	// Make sure FaceFX is initialized.
	UnInitFaceFX();
#endif // WITH_FACEFX

	// PORT3240 (retail 0x10911131..0x1091119D): -trial or [Trial] bTrial, game global g_bIsTrial (0x123991AC), logged once
	{
		extern INT g_bIsTrial;
		g_bIsTrial = ParseParam( CmdLine, TEXT("trial") );
		if( !g_bIsTrial )
		{
			UBOOL bTrial = FALSE;
			GConfig->GetBool( TEXT("Trial"), TEXT("bTrial"), bTrial, GEngineIni );
			g_bIsTrial = bTrial;
		}
		debugf( TEXT("IsTrialVersion:%d"), g_bIsTrial );
	}

#if !CONSOLE
#if _WINDOWS  // !!! FIXME: get editor working on Unix.
	if( Token == TEXT("EDITOR") )
	{		
		// release our .com launcher -- this is to mimic previous behavior of detaching the console we launched from
		InheritedLogConsole.DisconnectInherited();

#if _WINDOWS
		// here we start COM (used by some console support DLLs)
		CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

		// make sure we aren't running on Remote Desktop
		if (bRunningRemoteDesktop)
		{
			// PORT3240: retail 0x109111FF: Errors.Error_RemoteDesktop of Launch, then straight back out (no appRequestExit)
			appMsgf(AMT_OK, *LocalizeError(TEXT("Error_RemoteDesktop"), TEXT("Launch")));
			return 1;
		}
#endif

		// We're the editor.
		GIsClient	= 1;
		GIsServer	= 1;
		GIsEditor	= 1;
		GIsUCC		= 0;
		GGameIcon	= GEditorIcon;

		// UnrealEd requires a special callback handler and feedback context.
		GCallbackEvent	= &UnrealEdEventCallback;
		GCallbackQuery	= &UnrealEdQueryCallback;
		GWarn		= &UnrealEdWarn;

		// Remove "EDITOR" from command line.
		appStrcpy( GCmdLine, ParsedCmdLine );

		// Set UnrealEd as the current package (used for e.g. log and localization files).
		appStrcpy( GPackage, TEXT("UnrealEd") );
 
#if EPICINTERNAL_CHECK_FOR_QA_SEMAPHORE // this should be set by the build machine
		// so if we are checking for qa semaphore BUT we also are doing a warfare milestone build and we are warfare then don't check all other games do check
#if !( EPICINTERNAL_CHECK_FOR_WARFARE_MILESTONE_BUILD && ( GAMENAME == WARGAME ) )
		if( GIsEpicInternal == TRUE )
		{
			//CheckForQABuildCandidateStatus();
			if( GIsRequestingExit == TRUE )
			{
				//appPreExit()  // this crashes as we have not initialized anything yet and appPreExit assumes we have
				return 1;
			}
		}
#endif // warfare milestone build checking
#endif
	}
	else
#endif // _WINDOWS
	{
		// See whether the first token on the command line is a commandlet.

		//@hack: We need to set these before calling StaticLoadClass so all required data gets loaded for the commandlets.
		GIsClient	= 1;
		GIsServer	= 1;
		GIsEditor	= 1;
		GIsUCC		= 1;
		UBOOL bIsSeekFreeDedicatedServer = FALSE;

		UClass* Class = NULL;

#if SHIPPING_PC_GAME
		const UBOOL bIsCookingAsUser = (appStristr(appCmdLine(), TEXT("CookPackages")) != NULL);
#else
		// when doing a user-mode cook, we need to load the startup packages full
		// @todo: Potentially figure a better way to figure this out
		const UBOOL bIsCookingAsUser = (appStristr(appCmdLine(), TEXT("CookPackages")) != NULL) && 
			(ParseParam(appCmdLine(), TEXT("user")) || ParseParam(appCmdLine(), TEXT("installed")));
#endif

		if (bIsCookingAsUser)
		{
			// disable this flag to make package loading work as expected internally
			GIsUCC = FALSE;

			// load up the seekfree startup packages
			LoadStartupPackages();

			// restore the flag
			GIsUCC = TRUE;
		}

		// We need to disregard the empty token as we try finding Token + "Commandlet" which would result in finding the
		// UCommandlet class if Token is empty.
		if( Token.Len() && appStrnicmp(*Token,TEXT("-"),1) != 0 )
		{
			DWORD CommandletLoadFlags = LOAD_NoWarn|LOAD_Quiet;
			UBOOL bNoFail = FALSE;
			if ( Token == TEXT("RUN") )
			{
				Token = ParseToken( ParsedCmdLine, 0);
				if ( Token.Len() == 0 )
				{
					warnf(TEXT("You must specify a commandlet to run, e.g. game.exe run test.samplecommandlet"));
					appRequestExit(FALSE);
					return 1;
				}
				bNoFail = TRUE;
				if ( Token == TEXT("MAKE") || Token == TEXT("MAKECOMMANDLET") )
				{
					// We can't bind to .u files if we want to build them via the make commandlet, hence the LOAD_DisallowFiles.
					CommandletLoadFlags |= LOAD_DisallowFiles;

					// allow the make commandlet to be invoked without requiring the package name
					Token = TEXT("Editor.MakeCommandlet");
				}
#if 1 // PORT3240: retail 0x109114E2 / 0x109116C2 has the SERVER / SERVERCOMMANDLET aliases (Gears PC compiled them out)
				if ( Token == TEXT("SERVER") || Token == TEXT("SERVERCOMMANDLET") )
				{
					// allow the server commandlet to be invoked without requiring the package name
					Token = TEXT("Engine.ServerCommandlet");
					bIsSeekFreeDedicatedServer = GUseSeekFreeLoading;
				}
#endif

				Class = LoadClass<UCommandlet>(NULL, *Token, NULL, CommandletLoadFlags, NULL );
				if ( Class == NULL && Token.InStr(TEXT("Commandlet")) == INDEX_NONE )
				{
					Class = LoadClass<UCommandlet>(NULL, *(Token+TEXT("Commandlet")), NULL, CommandletLoadFlags, NULL );
				}
			}
			else
			{
				// allow these commandlets to be invoked without requring the package name
				if ( Token == TEXT("MAKE") || Token == TEXT("MAKECOMMANDLET") )
				{
					// We can't bind to .u files if we want to build them via the make commandlet, hence the LOAD_DisallowFiles.
					CommandletLoadFlags |= LOAD_DisallowFiles;

					// allow the make commandlet to be invoked without requiring the package name
					Token = TEXT("Editor.MakeCommandlet");
				}
#if 1 // PORT3240: retail 0x109114E2 / 0x109116C2 has the SERVER / SERVERCOMMANDLET aliases (Gears PC compiled them out)
				else if ( Token == TEXT("SERVER") || Token == TEXT("SERVERCOMMANDLET") )
				{
					// allow the server commandlet to be invoked without requiring the package name
					Token = TEXT("Engine.ServerCommandlet");
					bIsSeekFreeDedicatedServer = GUseSeekFreeLoading;
				}
#endif
			}

			if (bIsSeekFreeDedicatedServer)
			{
				// when starting up a seekfree dedicated server, we act like we're the game starting up with the seekfree
				GIsEditor = FALSE;
				GIsUCC = FALSE;
				GIsGame = TRUE;

				// load up the seekfree startup packages
				LoadStartupPackages();
			}

			// See whether we're trying to run a commandlet. @warning: only works for native commandlets
			 
			//  Try various common name mangling approaches to find the commandlet class...
			if( !Class )
			{
				Class = FindObject<UClass>(ANY_PACKAGE,*Token,FALSE);
			}
			if( !Class )
			{
				Class = FindObject<UClass>(ANY_PACKAGE,*(Token+TEXT("Commandlet")),FALSE);
			}

			if( !Class && Token.InStr(TEXT(".")) != -1)
			{
				Class = LoadObject<UClass>(NULL,*Token,NULL,LOAD_NoWarn,NULL);
			}
			if( !Class && Token.InStr(TEXT(".")) != -1 )
			{
				Class = LoadObject<UClass>(NULL,*(Token+TEXT("Commandlet")),NULL,LOAD_NoWarn,NULL);
			}



			// ... and if successful actually load it.
			if( Class )
			{
				if ( Class->HasAnyClassFlags(CLASS_Intrinsic) )
				{
					// if this commandlet is native-only, we'll need to manually load its parent classes to ensure that it has
					// correct values in its PropertyLink array after it has been linked
					TArray<UClass*> ClassHierarchy;
					for ( UClass* ClassToLoad = Class->GetSuperClass(); ClassToLoad != NULL; ClassToLoad = ClassToLoad->GetSuperClass() )
					{
						ClassHierarchy.AddItem(ClassToLoad);
					}
					for ( INT i = ClassHierarchy.Num() - 1; i >= 0; i-- )
					{
						UClass* LoadedClass = UObject::StaticLoadClass( UObject::StaticClass(), NULL, *(ClassHierarchy(i)->GetPathName()), NULL, CommandletLoadFlags, NULL );
						check(LoadedClass);
					}
				}
				Class = UObject::StaticLoadClass( UCommandlet::StaticClass(), NULL, *Class->GetPathName(), NULL, CommandletLoadFlags, NULL );
			}
			
			if ( Class == NULL && bNoFail == TRUE )
			{
				appMsgf(AMT_OK, TEXT("Failed to find a commandlet named '%s'"), *Token);
				appRequestExit(FALSE);
				return 1;
			}
		}

		if( Class != NULL )
		{
			//@todo - make this block a separate function

			// The first token was a commandlet so execute it.
	
			// Remove commandlet name from command line.
			appStrcpy( GCmdLine, ParsedCmdLine );

			// Set UCC as the current package (used for e.g. log and localization files).
			appStrcpy( GPackage, TEXT("UCC") );

			// Bring up console unless we're a silent build.
			if( GLogConsole && !GIsSilent )
			{
				GLogConsole->Show( TRUE );
			}

			// log out the engine meta data when running a commandlet
			debugf( NAME_Init, TEXT("Version: %i"), GEngineVersion );
			debugf( NAME_Init, TEXT("Epic Internal: %i"), GIsEpicInternal );
			debugf( NAME_Init, TEXT("Compiled: %s %s"), ANSI_TO_TCHAR(__DATE__), ANSI_TO_TCHAR(__TIME__) );
			debugf( NAME_Init, TEXT("Command line: %s"), appCmdLine() );
			debugf( NAME_Init, TEXT("Base directory: %s"), appBaseDir() );
			debugf( NAME_Init, TEXT("Character set: %s"), sizeof(TCHAR)==1 ? TEXT("ANSI") : TEXT("Unicode") );
			debugf( TEXT("Executing %s"), *Class->GetFullName() );

			// Allow commandlets to individually override those settings.
			UCommandlet* Default = CastChecked<UCommandlet>(Class->GetDefaultObject(TRUE));
			Class->ConditionalLink();

			if ( GIsRequestingExit )
			{
				// commandlet set GIsRequestingExit in StaticInitialize
				return 1;
			}

			GIsClient	= Default->IsClient;
			GIsServer	= Default->IsServer;
			GIsEditor	= Default->IsEditor;
			GIsGame		= !GIsEditor;
			GIsUCC		= TRUE;

			// Reset aux log if we don't want to log to the console window.
			if( !Default->LogToConsole )
			{
				GLog->RemoveOutputDevice( GLogConsole );
			}

#if _WINDOWS
			// PORT3240: retail 0x10911E5A..0x10911F9D: -AUTODEBUG (break at the first bytecode) and -VADEBUG each attach the debugger, with
			// these log lines; the attach step logs "%s UnrealScript Debugger (currently %s)" (retail UDebugger attach 0x10907C30)
			UBOOL bPort3240AutoDebug = ParseParam(appCmdLine(),TEXT("AUTODEBUG"));
			if( bPort3240AutoDebug || ParseParam(appCmdLine(),TEXT("VADEBUG")) )
			{
				if( bPort3240AutoDebug )
				{
					debugf(TEXT("Attaching UnrealScript Debugger and breaking at first bytecode."));
				}
				else
				{
					debugf(TEXT("Attaching UnrealScript Debugger"));
				}
				UDebuggerCore* Debugger = new UDebuggerCore();
				GDebugger 			= Debugger;

				if( bPort3240AutoDebug )
				{
					// we want the UDebugger to break on the first bytecode it processes; SetBreakASAP attaches (retail 0x10911ED5..0x10911F61)
					Debugger->SetBreakASAP(TRUE);
				}
				else
				{
					// retail 0x10911F61: the attach step (logs "%s UnrealScript Debugger (currently %s)", Attaching/attached)
					Debugger->AttachDebugger();
				}

				// we need to allow the debugger to process debug opcodes prior to the first tick, so enable the debugger.
				Debugger->NotifyBeginTick();
			}
#endif

			GIsInitialLoad		= FALSE;
			GIsRequestingExit	= TRUE;	// so CTRL-C will exit immediately

			// allow the commandlet the opportunity to create a custom engine
			Class->GetDefaultObject<UCommandlet>()->CreateCustomEngine();
			if ( GEngine == NULL )
			{
#if !_WINDOWS  // !!! FIXME
				STUBBED("GIsEditor");
#else
				if ( GIsEditor )
				{
					UClass* EditorEngineClass	= UObject::StaticLoadClass( UEditorEngine::StaticClass(), NULL, TEXT("engine-ini:Engine.Engine.EditorEngine"), NULL, LOAD_None, NULL );

					// must do this here so that the engine object that we create on the next line receives the correct property values
					EditorEngineClass->GetDefaultObject(TRUE);
					EditorEngineClass->ConditionalLink();
					GEngine = GEditor			= ConstructObject<UEditorEngine>( EditorEngineClass );
					debugf(TEXT("Initializing Editor Engine..."));
					GEditor->InitEditor();
					debugf(TEXT("Initializing Editor Engine Completed"));
				}
				else
#endif
				{
					// pretend we're the game (with no client) again while loading/initializing the engine from seekfree 
					if (bIsSeekFreeDedicatedServer)
					{
						GIsEditor = FALSE;
						GIsGame = TRUE;
						GIsUCC = FALSE;
					}
					UClass* EngineClass = UObject::StaticLoadClass( UEngine::StaticClass(), NULL, TEXT("engine-ini:Engine.Engine.GameEngine"), NULL, LOAD_None, NULL );
					// must do this here so that the engine object that we create on the next line receives the correct property values
					EngineClass->GetDefaultObject(TRUE);
					EngineClass->ConditionalLink();
					GEngine = ConstructObject<UEngine>( EngineClass );
					debugf(TEXT("Initializing Game Engine..."));
					GEngine->Init();
					debugf(TEXT("Initializing Game Engine Completed"));

					// reset the flags if needed
					if (bIsSeekFreeDedicatedServer)
					{
						GIsEditor	= Default->IsEditor;
						GIsGame		= !GIsEditor;
						GIsUCC		= TRUE;
					}
				}
			}
	

#if !CONSOLE && _WINDOWS
			// Load in the console support dlls so commandlets can convert data
			GConsoleSupportContainer->LoadAllConsoleSupportModules();
#endif //!_CONSOLE && _WINDOWS

			UCommandlet* Commandlet = ConstructObject<UCommandlet>( Class );
			check(Commandlet);

			// Execute the commandlet.
			DOUBLE CommandletExecutionStartTime = appSeconds();

			Commandlet->InitExecution();
			Commandlet->ParseParms( appCmdLine() );
			INT ErrorLevel = Commandlet->Main( appCmdLine() );

			// Log warning/ error summary.
			if( Commandlet->ShowErrorCount )
			{
				if( GWarn->Errors.Num() || GWarn->Warnings.Num() )
				{
					SET_WARN_COLOR(COLOR_WHITE);
					warnf(TEXT(""));
					warnf(TEXT("Warning/Error Summary"));
					warnf(TEXT("---------------------"));

					SET_WARN_COLOR(COLOR_RED);
					for(INT I = 0; I < Min(50, GWarn->Errors.Num()); I++)
					{
						warnf((TCHAR*)GWarn->Errors(I).GetCharArray().GetData());
					}
					if (GWarn->Errors.Num() > 50)
					{
						SET_WARN_COLOR(COLOR_WHITE);
						warnf(TEXT("NOTE: Only first 50 warnings displayed."));
					}

					SET_WARN_COLOR(COLOR_YELLOW);
					for(INT I = 0; I < Min(50, GWarn->Warnings.Num()); I++)
					{
						warnf((TCHAR*)GWarn->Warnings(I).GetCharArray().GetData());
					}
					if (GWarn->Warnings.Num() > 50)
					{
						SET_WARN_COLOR(COLOR_WHITE);
						warnf(TEXT("NOTE: Only first 50 warnings displayed."));
					}
				}

				warnf(TEXT(""));

				if( ErrorLevel != 0 )
				{
					SET_WARN_COLOR(COLOR_RED);
					warnf( TEXT("Commandlet->Main return this error code: %d"), ErrorLevel );
					warnf( TEXT("With %d error(s), %d warning(s)"), GWarn->Errors.Num(), GWarn->Warnings.Num() );
				}
				else if( ( GWarn->Errors.Num() == 0 ) )
				{
					SET_WARN_COLOR(GWarn->Warnings.Num() ? COLOR_YELLOW : COLOR_GREEN);
					warnf( TEXT("Success - %d error(s), %d warning(s)"), GWarn->Errors.Num(), GWarn->Warnings.Num() );
				}
				else
				{
					SET_WARN_COLOR(COLOR_RED);
					warnf( TEXT("Failure - %d error(s), %d warning(s)"), GWarn->Errors.Num(), GWarn->Warnings.Num() );
					ErrorLevel = 1;
				}
				CLEAR_WARN_COLOR();
			}
			else
			{
				warnf( TEXT("Finished.") );
			}
		
			DOUBLE CommandletExecutionEndTime = appSeconds();
			warnf( TEXT("\nExecution of commandlet took:  %.2f seconds"), CommandletExecutionEndTime - CommandletExecutionStartTime );

			// We're ready to exit!
			return ErrorLevel;
		}
		else
#else
	{
#endif
		{
#if _WINDOWS
			// make sure we aren't running on Remote Desktop
			if (bRunningRemoteDesktop)
			{
				// PORT3240: retail 0x10912710: message, then straight back out (no appRequestExit)
				appMsgf(AMT_OK, *LocalizeError(TEXT("Error_RemoteDesktop"), TEXT("Launch")));
				return 1;
			}
#endif

			// We're a regular client.
			GIsClient		= 1;
			GIsServer		= 0;
#if !CONSOLE
			GIsEditor		= 0;
			GIsUCC			= 0;

			//@todo ship: development hack to force PC to be in line with Xbox 360.
			//oh yes, I luv hacks...
			//GSystemSettings.DetailMode = DM_Medium;
#endif

// handle launching dedicated server on console
#if CONSOLE
			// copy command line
			TCHAR* CommandLine	= new TCHAR[ appStrlen(appCmdLine())+1 ];
			appStrcpy( CommandLine, appStrlen(appCmdLine())+1, appCmdLine() );	
			// parse first token
			const TCHAR* ParsedCmdLine	= CommandLine;
			FString Token = ParseToken( ParsedCmdLine, 0);
			Token = Token.Trim();
			// dedicated server command line option
			if( Token == TEXT("SERVER") )
			{
				GIsClient = 0;
				GIsServer = 1;

				// Pretend RHI hasn't been initialized to mimick PC behavior.
				GIsRHIInitialized = FALSE;

				// Remove commandlet name from command line
				appStrcpy( GCmdLine, ParsedCmdLine );
#if XBOX
				// show server splash screen
				appXenonShowSplash(TEXT("Xbox360\\SplashServer.bmp"));
#endif
			}		
#endif

#if !FINAL_RELEASE
	#if WITH_UE3_NETWORKING
			// regular clients can listen for propagation requests
			FObjectPropagator::SetPropagator(&ListenPropagator);
	#endif	//#if WITH_UE3_NETWORKING
#endif
		}
	}

	// at this point, GIsGame is always not GIsEditor, because the only other way to set GIsGame is to be in a PIE world
	GIsGame = !GIsEditor;

#if EPICINTERNAL_CHECK_FOR_WARFARE_MILESTONE_BUILD
	CheckForWarfareMiletoneBuild(); // this will set GIsRequestingExit
#endif

	// Exit if wanted.
	if( GIsRequestingExit )
	{
		if ( GEngine != NULL )
		{
			GEngine->PreExit();
		}
		appPreExit();
		// appExit is called outside guarded block.
		return 1;
	}

	// Movie recording.
	GIsDumpingMovie	= ParseParam(appCmdLine(),TEXT("DUMPMOVIE"));

	// Benchmarking.
	GIsBenchmarking	= ParseParam(appCmdLine(),TEXT("BENCHMARK"));

	// PORT3240 (retail 0x109127F3 = appInitFullScreenMoviePlayer, its only caller): create the global full screen movie player here.
	// This needs to happen before the rendering thread starts since it adds a rendering thread tickable object
	appInitFullScreenMoviePlayer();
	
#if _WINDOWS
	if(!GIsBenchmarking)
	{
		// release our .com launcher -- this is to mimic previous behavior of detaching the console we launched from
		InheritedLogConsole.DisconnectInherited();
	}

#endif

	// Don't update ini files if benchmarking or -noini
	if( GIsBenchmarking || ParseParam(appCmdLine(),TEXT("NOINI")))
	{
		GConfig->Detach( GEngineIni );
		GConfig->Detach( GInputIni );
		GConfig->Detach( GGameIni );
		GConfig->Detach( GEditorIni );
	}

	// PORT3240 (retail PreInit 0x10912872): -forceshadermodel2 forces the shader model 2 path even on sm3 hardware.
	if( ParseParam(appCmdLine(),TEXT("FORCESHADERMODEL2")) )
	{
		warnf(TEXT("Forcing Shader Model 2 Path, including floating point blending emulation."));
		GRHIShaderPlatform = SP_PCD3D_SM2;
	}

	// do any post appInit processing, before the renderthread is started.
	appPlatformPostInit();

	// -onethread will disable renderer thread
	if (GIsClient && !ParseParam(appCmdLine(),TEXT("ONETHREAD")))
	{
		// Create the rendering thread.  Note that commandlets don't make it to this point.
		if(GNumHardwareThreads > 1)
		{
			GUseThreadedRendering = TRUE;
			StartRenderingThread();
		}
	}
	return 0;
}

INT FEngineLoop::Init()
{	
	// verify that all shader source files are intact
	// PORT3240: retail FEngineLoop::Init (0x1090F530) starts with the D3D9 shader-model detection (0x110D11D0, no-op once the RHI ran it);
	// it never calls VerifyShaderSourceFiles.
	extern void D3D9InitShaderModel(UBOOL bForce);
	D3D9InitShaderModel(FALSE);	// retail 0x1090F55A

	// Load all startup packages, always including all native script packages. This is a superset of 
	// LoadAllNativeScriptPackages, which is done by the cooker, etc.
	// Huxley retail 0x1090F56A: the startup packages are only loaded (and the initial objects rooted) for seekfree loading; the
	// game otherwise loads its script packages on demand and only async preloads [Engine.Engine] PackagesToPreload.
	if( GUseSeekFreeLoading )
	{
		LoadStartupPackages();
	}
	AsyncPreloadPackageList( GPackagesToPreload );

	if( !GUseSeekFreeLoading )
	{
		// Load the shader cache for the current shader platform if it hasn't already been loaded.
		GetLocalShaderCache( GRHIShaderPlatform );
	}

#if CONSOLE	
	// play a looping movie from RAM while booting up
	GFullScreenMovie->GameThreadInitiateStartupSequence();
#endif

	if( GUseSeekFreeLoading )
	{
		// Iterate over all class objects and force the default objects to be created. Additionally also
		// assembles the token reference stream at this point. This is required for class objects that are
		// not taken into account for garbage collection but have instances that are.
		for( TObjectIterator<UClass> It; It; ++It )
		{
			UClass*	Class = *It;
			// Force the default object to be created.
			Class->GetDefaultObject( TRUE );
			// Assemble reference token stream for garbage collection/ RTGC.
			Class->AssembleReferenceTokenStream();
		}

		// Iterate over all objects and mark them to be part of root set.
		INT NumAlwaysLoadedObjects = 0;
		for( FObjectIterator It; It; ++It )
		{
			UObject*		Object		= *It;
			ULinkerLoad*	LinkerLoad	= Cast<ULinkerLoad>(Object);
			// Exclude linkers from root set if we're using seekfree loading.
			if( !GUseSeekFreeLoading || (LinkerLoad == NULL || LinkerLoad->HasAnyFlags(RF_ClassDefaultObject)) )
			{
				Object->AddToRoot();
				NumAlwaysLoadedObjects++;
			}
		}
		debugf(TEXT("%i objects alive at end of initial load."), UObject::GetObjectArrayNum());
	}

	GIsInitialLoad = FALSE;

	// Figure out which UEngine variant to use.
	UClass* EngineClass = NULL;
	if( !GIsEditor )
	{
		// We're the game.
		EngineClass = UObject::StaticLoadClass( UGameEngine::StaticClass(), NULL, TEXT("engine-ini:Engine.Engine.GameEngine"), NULL, LOAD_None, NULL );
		GEngine = ConstructObject<UEngine>( EngineClass );
	}
	else
	{
#if !CONSOLE && !PLATFORM_UNIX
		// We're UnrealEd.
		EngineClass = UObject::StaticLoadClass( UUnrealEdEngine::StaticClass(), NULL, TEXT("engine-ini:Engine.Engine.UnrealEdEngine"), NULL, LOAD_None, NULL );
		GEngine = GEditor = GUnrealEd = ConstructObject<UUnrealEdEngine>( EngineClass );

		//@todo: put this in a better place? i think we want it for all editor, unrealed, ucc, etc
		// PORT3240: retail has no console support module loading here.
#else
		check(0);
#endif
	}

	// If the -nosound or -benchmark parameters are used, disable sound.
	if(ParseParam(appCmdLine(),TEXT("nosound")) || GIsBenchmarking)
	{
		GEngine->bUseSound = FALSE;
	}

	check( GEngine );
	debugf(TEXT("Initializing Engine..."));
	GEngine->Init();
	debugf(TEXT("Initializing Engine Completed"));

	// Verify native class sizes and member offsets.
	// PORT3240: retail Init has no CheckNativeClassSizes() call.

	// Init variables used for benchmarking and ticking.
	GCurrentTime				= appSeconds();
	MaxFrameCounter				= 0;
	MaxTickTime					= 0;
	TotalTickTime				= 0;
	LastFrameCycles				= appCycles();

	FLOAT FloatMaxTickTime		= 0;
	Parse(appCmdLine(),TEXT("SECONDS="),FloatMaxTickTime);
	MaxTickTime					= FloatMaxTickTime;
	MaxFrameCounter				= appTrunc( MaxTickTime * 30 );

	// PORT3240 diagnostics: -NOUIRENDER skips UI tick/render (TOGGLEUI only works when not standalone)
	// PORT3240: retail has no -NOUIRENDER / -NOPOSTPROCESS handling.

	FString Temp;
	if( Parse(appCmdLine(), TEXT("EXEC="), Temp) )
	{
		Temp = FString(TEXT("exec ")) + Temp;
		UGameEngine* Engine = Cast<UGameEngine>(GEngine);
		if ( Engine != NULL && Engine->GamePlayers.Num() && Engine->GamePlayers(0) )
		{
			Engine->GamePlayers(0)->Exec( *Temp, *GLog );
		}
	}

	GIsRunning		= TRUE;

	// let the propagator do it's thing now that we are done initializing
	GObjectPropagator->Unpause();

	// PORT3240 (retail 0x1090FAEA): the startup splash window is destroyed here (appHideSplash 0x11427010); no ShowCursor(FALSE) loop.
	{
		extern void appHideSplash();
		appHideSplash();
	}

	// PORT3240: the global full screen movie player is created in PreInit like retail (0x109127F3), before the rendering thread starts

	// PORT3240 (retail FEngineLoop::Init 0x1090FAF6..0x1090FB78): the startup movies only start when the game booted into the
	// default map with no pending level and without -PkgAlias, and Init does NOT stop/wait for them: they play over the running
	// login map (GetMaxTickRate ticks at 2 Hz meanwhile) and UGameEngine::Tick force-stops the player once they are done.
	{
		extern UBOOL GHuxleyStartupMovieStarted;
		UGameEngine* GameEngine = Cast<UGameEngine>(GEngine);
		if( GWorld && appStricmp( *GWorld->URL.Map, *FURL::DefaultMap ) == 0 && GameEngine && GameEngine->GPendingLevel == NULL
			&& !ParseParam( appCmdLine(), TEXT("PkgAlias") ) )
		{
			GFullScreenMovie->GameThreadInitiateStartupSequence();
			GHuxleyStartupMovieStarted = TRUE;
		}
	}

	warnf(TEXT(">>>>>>>>>>>>>> Initial startup: %.2fs <<<<<<<<<<<<<<<"), appSeconds() - GStartTime);

	// handle test movie
	if( appStrfind(GCmdLine, TEXT("movietest")) != NULL )
	{
		// make sure language is correct for localized center channel
		UObject::SetLanguage(*appGetLanguageExt());
		// get the optional moviename from the command line (-movietest=Test.sfd)
		FString TestMovieName;
		Parse(GCmdLine, TEXT("movietest="), TestMovieName);
		// use default if not specified
		if( TestMovieName.Len() > 0 )
		{
			// play movie and wait for it to be done
			GFullScreenMovie->GameThreadPlayMovie(MM_PlayOnceFromStream, *TestMovieName);
			GFullScreenMovie->GameThreadWaitForMovie();			
		}
	}

	// PORT3240: retail has no [FullScreenMovie] SkippableMovies patch/flush here.

	return 0;
}

void FEngineLoop::Exit()
{
	GIsRunning	= 0;
	GLogConsole	= NULL;

#if TRACK_FILEIO_STATS
	if( ParseParam( appCmdLine(), TEXT("DUMPFILEIOSTATS") ) )
	{
		GetFileIOStats()->DumpStats();
	}
#endif

#if !CONSOLE
	// Save the local shader cache if it has changed. This avoids loss of shader compilation work due to crashing.
    // GEMINI_TODO: Revisit whether this is worth thet slowdown in material editing once the engine has stabilized.
	SaveLocalShaderCaches();
#endif

	// Output benchmarking data.
	if( GIsBenchmarking )
	{
		FLOAT	MinFrameTime = 1000.f,
				MaxFrameTime = 0.f,
				AvgFrameTime = 0;

		// Determine min/ max framerate (discarding first 10 frames).
		for( INT i=10; i<FrameTimes.Num(); i++ )
		{		
			MinFrameTime = Min( MinFrameTime, FrameTimes(i) );
			MaxFrameTime = Max( MaxFrameTime, FrameTimes(i) );
			AvgFrameTime += FrameTimes(i);
		}
		AvgFrameTime /= FrameTimes.Num() - 10;

		// Output results to Benchmark/benchmark.log
		FString OutputString = TEXT("");
		appLoadFileToString( OutputString, *(appGameDir() + TEXT("Logs\\benchmark.log")) );
		OutputString += FString::Printf(TEXT("min= %6.2f   avg= %6.2f   max= %6.2f%s"), 1000.f / MaxFrameTime, 1000.f / AvgFrameTime, 1000.f / MinFrameTime, LINE_TERMINATOR );
		appSaveStringToFile( OutputString, *(appGameDir() + TEXT("Logs\\benchmark.log")) );

		FrameTimes.Empty();
	}

#if PS3
	debugf(TEXT("================================================"));
	debugf(TEXT("PS3 is known to crash on shutdown. This is OK."));
	debugf(TEXT("================================================"));
	GIsRequestingExit = TRUE;
	exit(0);
#endif


	// Make sure we're not in the middle of loading something.
	UObject::FlushAsyncLoading();
	// Block till all outstanding resource streaming requests are fulfilled.
	GStreamingManager->BlockTillAllRequestsFinished();
	
	if ( GEngine != NULL )
	{
		GEngine->PreExit();
	}
	appPreExit();
	DestroyGameRBPhys();

#if WITH_FACEFX
	// Make sure FaceFX is shutdown.
	UnShutdownFaceFX();
#endif // WITH_FACEFX

	// Stop the rendering thread.
	StopRenderingThread();

	delete GStreamingManager;
	GStreamingManager	= NULL;

	delete GIOManager;
	GIOManager			= NULL;

	// shutdown debug communications
#if WITH_UE3_NETWORKING && !SHIPPING_PC_GAME
	delete GDebugChannel;
	GDebugChannel = NULL;
#endif	//#if WITH_UE3_NETWORKING

	GThreadFactory->Destroy( AsyncIOThread );

#if STATS
	// Shutdown stats
	GStatManager.Destroy();
#endif
#if WITH_UE3_NETWORKING
	// Shutdown sockets layer
	appSocketExit();
#endif	//#if WITH_UE3_NETWORKING
}

#if !CONSOLE && !PLATFORM_UNIX
/** The engine loop instance the 20 ms timer re-enters (retail 0x123994A0, set by WinMain). */
extern FEngineLoop GEngineLoop;
/** SetTimer id (retail uIDEvent). */
static UINT_PTR GPort3240EngineLoopTimerID = 0x1234;
/** PORT3240: retail TimerFunc 0x10906210: runs a Tick from inside a modal OS loop unless a debugger is attached. */
static VOID CALLBACK GPort3240EngineLoopTimerProc( HWND, UINT, UINT_PTR, DWORD )
{
	if( GDebugger == NULL )
	{
		GEngineLoop.Tick();
	}
}
#endif

void FEngineLoop::Tick()
{
	PROFILER_MASTER( 0.1f );

	if (GHandleDirtyDiscError)
	{
		appSleepInfinite();
	}

	// Flush debug output which has been buffered by other threads.
	GLog->FlushThreadedLogs();

#if !CONSOLE
	// If the local shader cache has changed, save it.
	static UBOOL bIsFirstTick = TRUE;
	if ((!GIsEditor && !UObject::IsAsyncLoading()) || bIsFirstTick)
	{
		SaveLocalShaderCaches();
		bIsFirstTick = FALSE;
	}
#endif

	if( GDebugger )
	{
		GDebugger->NotifyBeginTick();
	}

	// Exit if frame limit is reached in benchmark mode.
	if( (GIsBenchmarking && MaxFrameCounter && (GFrameCounter > MaxFrameCounter))
	// or timelimt is reached if set.
	||	(MaxTickTime && (TotalTickTime > MaxTickTime)) )
	{
		GEngine->DumpFPSChart();
		appRequestExit(0);
	}

	// Set GCurrentTime, GDeltaTime and potentially wait to enforce max tick rate.
	appUpdateTimaAndHandleMaxTickRate();

	ENQUEUE_UNIQUE_RENDER_COMMAND(
		ResetDeferredUpdates,
	{
		FDeferredUpdateResource::ResetNeedsUpdate();
	});

	#ifdef UBER_PROFILING
		extern VOID DumpFrameTime( DOUBLE TimeDelta );
		DumpFrameTime( GDeltaTime );
	#endif

	// Update.
	{
		PROFILER_BLOCK( EngineTick );
		GEngine->Tick( GDeltaTime );
	}

	// Update RHI.
	{
		PROFILER_BLOCK( RHITick );
		RHITick( GDeltaTime );
	}

	// PORT3240: retail FEngineLoop::Tick (0x1090DB90) has no per-frame GSystemSettings.ApplySystemSettings() (it runs when settings change).

	// Increment global frame counter. Once for each engine tick.
	GFrameCounter++;

	// Disregard first few ticks for total tick time as it includes loading and such.
	if( GFrameCounter > 5 )
	{
		TotalTickTime+=GDeltaTime;
	}

	// Find the objects which need to be cleaned up the next frame.
	FPendingCleanupObjects* PreviousPendingCleanupObjects = PendingCleanupObjects;
	PendingCleanupObjects = GetPendingCleanupObjects();

	// Keep track of this frame's location in the rendering command queue.
	{
		PROFILER_BLOCK(BeginFence);
		PendingFrameFence.BeginFence();
	}

	// Give the rendering thread time to catch up if it's more than one frame behind if GPU lag is enabled, otherwise sync.
	{
		PROFILER_BLOCK(PendingFrameFence);
		PendingFrameFence.Wait( 1 );	// retail 0x1090DD6B: unconditional (one frame of GPU lag)
	}

	// Delete the objects which were enqueued for deferred cleanup before the previous frame.
	{
		PROFILER_BLOCK( PreviousPendingCleanupObjects );
		delete PreviousPendingCleanupObjects;
	}

#if !CONSOLE && !PLATFORM_UNIX
	// check to see if the window in the foreground was made by this process (ie, does this app
	// have focus)
	DWORD ForegroundProcess;
	GetWindowThreadProcessId(GetForegroundWindow(), &ForegroundProcess);
	UBOOL HasFocus = ForegroundProcess == GetCurrentProcessId();

	// If editor thread doesn't have the focus, don't suck up too much CPU time.
	if( GIsEditor )
	{
		static UBOOL HadFocus=1;
		if( HadFocus && !HasFocus )
		{
			// Drop our priority to speed up whatever is in the foreground.
			SetThreadPriority( GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL );
		}
		else if( HasFocus && !HadFocus )
		{
			// Boost our priority back to normal.
			SetThreadPriority( GetCurrentThread(), THREAD_PRIORITY_NORMAL );
		}
		if( !HasFocus )
		{
			// Sleep for a bit to not eat up all CPU time. (retail 0x1090DDE8: 0.01)
			appSleep(0.0099999998f);
		}
		HadFocus = HasFocus;
	}

	// if its our window, allow sound, otherwise silence it
	GALGlobalVolumeMultiplier = HasFocus ? 1.0f : 0.0f;

#endif

	if( GIsBenchmarking )
	{
#if STATS
		FrameTimes.AddItem( GFPSCounter.GetFrameTime() * 1000.f );
#endif
	}

#if XBOX
	// Handle remote debugging commands.
	{
		FScopeLock ScopeLock(&RemoteDebugCriticalSection);
		if( RemoteDebugCommand[0] != '\0' )
		{
			new(GEngine->DeferredCommands) FString(ANSI_TO_TCHAR(RemoteDebugCommand));
		}
		RemoteDebugCommand[0] = '\0';
	}
#endif

#if WITH_UE3_NETWORKING && !SHIPPING_PC_GAME
	if ( GDebugChannel )
	{
		GDebugChannel->Tick();
	}
#endif	//#if WITH_UE3_NETWORKING

	{
		PROFILER_BLOCK(DeferredCommands);
		// Execute deferred commands.
		for( INT DeferredCommandsIndex=0; DeferredCommandsIndex<GEngine->DeferredCommands.Num(); DeferredCommandsIndex++ )
		{
			// Use LocalPlayer if available...
			if( GEngine->GamePlayers.Num() && GEngine->GamePlayers(0) )
			{
				ULocalPlayer* Player = GEngine->GamePlayers(0);
				{
					Player->Exec( *GEngine->DeferredCommands(DeferredCommandsIndex), *GLog );
				}
			}
			// and fall back to UEngine otherwise.
			else
			{
				GEngine->Exec( *GEngine->DeferredCommands(DeferredCommandsIndex), *GLog );
			}
			
		}
		GEngine->DeferredCommands.Empty();
	}

#if !CONSOLE && !PLATFORM_UNIX
	// PORT3240 (retail 0x1090DF35..0x1090E041): the message pump runs last (it used to run before the focus check). While the OS is inside a
	// modal move/size loop (DispatchMessage does not return) a 20 ms Windows timer re-enters this Tick (TimerFunc 0x10906210) so the game keeps
	// running. The timer is only (re)armed for the game (not the editor) while no debugger is attached. GPort3240EngineLoopTimerActive
	// (retail 0x123994FC, read by FWindowsViewport::ProcessInput) is never set to 1 by retail code; the kill path below mirrors it.
	if( !GUsewxWindows )
	{
		extern UBOOL GPort3240EngineLoopTimerActive;
		static HWND	GPort3240TimerWindow = NULL;
		const UBOOL bTimerWasInactive = !GPort3240EngineLoopTimerActive;
		if( bTimerWasInactive && !GDebugger )
		{
			FViewport* TimerViewport = GEngine->GetAViewport();
			if( TimerViewport && !GIsEditor )
			{
				GPort3240TimerWindow = (HWND)TimerViewport->GetWindow();
				if( GPort3240TimerWindow )
				{
					SetTimer( GPort3240TimerWindow, GPort3240EngineLoopTimerID, 20, GPort3240EngineLoopTimerProc );
				}
			}
		}

		MSG Msg;
		while( GUnicodeOS ? PeekMessageW( &Msg, NULL, 0, 0, PM_REMOVE ) : PeekMessageA( &Msg, NULL, 0, 0, PM_REMOVE ) )
		{
			TranslateMessage( &Msg );
			if( GUnicodeOS )
			{
				DispatchMessageW( &Msg );
			}
			else
			{
				DispatchMessageA( &Msg );
			}
		}

		if( bTimerWasInactive && GPort3240EngineLoopTimerActive == TRUE )
		{
			if( GPort3240TimerWindow )
			{
				KillTimer( GPort3240TimerWindow, GPort3240EngineLoopTimerID );
			}
			GPort3240EngineLoopTimerActive = FALSE;
			GPort3240TimerWindow = NULL;
		}
	}
#endif
}


/*-----------------------------------------------------------------------------
	Static linking support.
-----------------------------------------------------------------------------*/

/**
 * Initializes all registrants and names for static linking support.
 */
#if GAMENAME == HUXLEYGAME
/** 3240 (exe 0x109062D0): fixed order, HuxleyEd registered twice as in retail. */
void InitializeRegistrantsAndRegisterNames()
{
	appMemzero( GNativeLookupFuncs, sizeof(GNativeLookupFuncs) );
	INT Lookup = 0;
	AutoInitializeRegistrantsCore( Lookup );
	AutoInitializeRegistrantsEngine( Lookup );
	AutoInitializeRegistrantsGameFramework( Lookup );
	AutoInitializeRegistrantsIpDrv( Lookup );
	AutoInitializeRegistrantsEditor( Lookup );
	AutoInitializeRegistrantsHuxleyEd( Lookup );
	AutoInitializeRegistrantsUnrealEd( Lookup );
	AutoInitializeRegistrantsALAudio( Lookup );
	AutoInitializeRegistrantsWinDrv( Lookup );
	AutoInitializeRegistrantsOnlineSubsystemGameSpy( Lookup );
	AutoInitializeRegistrantsHuxleyGame( Lookup );
	AutoInitializeRegistrantsHuxleyMMOGame( Lookup );
	AutoInitializeRegistrantsHuxleyEd( Lookup );
	check( Lookup < ARRAY_COUNT(GNativeLookupFuncs) );
	AutoGenerateNamesCore();
	AutoGenerateNamesEngine();
	AutoGenerateNamesGameFramework();
	AutoGenerateNamesEditor();
	AutoGenerateNamesUnrealEd();
	AutoGenerateNamesIpDrv();
	AutoGenerateNamesOnlineSubsystemGameSpy();
	AutoGenerateNamesHuxleyGame();
	AutoGenerateNamesHuxleyMMOGame();
}
#else
void InitializeRegistrantsAndRegisterNames()
{
	// Static linking.
	for( INT k=0; k<ARRAY_COUNT(GNativeLookupFuncs); k++ )
	{
		GNativeLookupFuncs[k] = NULL;
	}
	INT Lookup = 0;
	// Auto-generated lookups and statics
	AutoInitializeRegistrantsCore( Lookup );
	AutoInitializeRegistrantsEngine( Lookup );
	AutoInitializeRegistrantsGameFramework( Lookup );
	AutoInitializeRegistrantsUnrealScriptTest( Lookup );
#if WITH_UE3_NETWORKING
	AutoInitializeRegistrantsIpDrv( Lookup );
#endif	//#if WITH_UE3_NETWORKING
#if defined(XBOX)
	AutoInitializeRegistrantsXeAudio( Lookup );
	AutoInitializeRegistrantsXeDrv( Lookup );
	#if WITH_UE3_NETWORKING
		AutoInitializeRegistrantsOnlineSubsystemLive( Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#elif PS3
	AutoInitializeRegistrantsPS3Drv( Lookup );
#elif _WINDOWS  // !!! FIXME: some of these will be Unix, too!
	AutoInitializeRegistrantsEditor( Lookup );
	AutoInitializeRegistrantsUnrealEd( Lookup );
	AutoInitializeRegistrantsALAudio( Lookup );
	AutoInitializeRegistrantsWinDrv( Lookup );
#endif
#if   GAMENAME == WARGAME
	AutoInitializeRegistrantsWarfareGame( Lookup );
#if _WINDOWS
	AutoInitializeRegistrantsWarfareEditor( Lookup );
#if WITH_PANORAMA
	#if WITH_UE3_NETWORKING
		AutoInitializeRegistrantsOnlineSubsystemLive( Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#endif
#if !CONSOLE
	#if WITH_UE3_NETWORKING
		AutoInitializeRegistrantsOnlineSubsystemPC( Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#if PS3
	#if WITH_UE3_NETWORKING
		AutoInitializeRegistrantsOnlineSubsystemPS3( Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#if defined(XBOX)
	#if WITH_UE3_NETWORKING
		AutoInitializeRegistrantsVinceOnlineSubsystemLive( Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#elif GAMENAME == GEARGAME
	AutoInitializeRegistrantsGearGame( Lookup );
#if !CONSOLE
	AutoInitializeRegistrantsGearEditor( Lookup );
#endif
#elif GAMENAME == UTGAME
	AutoInitializeRegistrantsUTGame( Lookup );
#if !CONSOLE
	AutoInitializeRegistrantsUTEditor( Lookup );
#if WITH_GAMESPY
	#if WITH_UE3_NETWORKING
		AutoInitializeRegistrantsOnlineSubsystemGameSpy( Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#elif PS3
#if WITH_GAMESPY
	#if WITH_UE3_NETWORKING
		AutoInitializeRegistrantsOnlineSubsystemGameSpy( Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#endif

#elif GAMENAME == EXAMPLEGAME
	AutoInitializeRegistrantsExampleGame( Lookup );
#if !CONSOLE
	AutoInitializeRegistrantsExampleEditor( Lookup );
	#if WITH_UE3_NETWORKING
		AutoInitializeRegistrantsOnlineSubsystemPC( Lookup );
	#endif	//#if WITH_UE3_NETWORKING
#endif
#elif GAMENAME == HUXLEYGAME
#else
	#error Hook up your game name here
#endif
	// It is safe to increase the array size of GNativeLookupFuncs if this assert gets triggered.
	check( Lookup < ARRAY_COUNT(GNativeLookupFuncs) );

//	AutoGenerateNames* declarations.
	AutoGenerateNamesCore();
	AutoGenerateNamesEngine();
	AutoGenerateNamesGameFramework();
	AutoGenerateNamesUnrealScriptTest();
#if !CONSOLE && !PLATFORM_UNIX
	AutoGenerateNamesEditor();
	AutoGenerateNamesUnrealEd();
#endif
#if WITH_UE3_NETWORKING
	AutoGenerateNamesIpDrv();
#endif	//#if WITH_UE3_NETWORKING
#if XBOX
	#if WITH_UE3_NETWORKING
		AutoGenerateNamesOnlineSubsystemLive();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#if   GAMENAME == WARGAME
	AutoGenerateNamesWarfareGame();
#if _WINDOWS
	AutoGenerateNamesWarfareEditor();
#if WITH_UE3_NETWORKING
#if WITH_PANORAMA
	#if WITH_UE3_NETWORKING
		AutoGenerateNamesOnlineSubsystemLive();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#endif
#if !CONSOLE
	#if WITH_UE3_NETWORKING
		AutoGenerateNamesOnlineSubsystemPC();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#if PS3
	#if WITH_UE3_NETWORKING
		AutoGenerateNamesOnlineSubsystemPS3();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#if XBOX
	#if WITH_UE3_NETWORKING
		AutoGenerateNamesVinceOnlineSubsystemLive();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#endif	//#if WITH_UE3_NETWORKING
#elif GAMENAME == GEARGAME
	AutoGenerateNamesGearGame();
#if !CONSOLE
	AutoGenerateNamesGearEditor();
#endif
#elif GAMENAME == UTGAME
	AutoGenerateNamesUTGame();
#if !CONSOLE
	AutoGenerateNamesUTEditor();
#if WITH_GAMESPY
	#if WITH_UE3_NETWORKING
		AutoGenerateNamesOnlineSubsystemGameSpy();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#elif PS3
#if WITH_GAMESPY
	#if WITH_UE3_NETWORKING
		AutoGenerateNamesOnlineSubsystemGameSpy();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#endif

#elif GAMENAME == EXAMPLEGAME
	AutoGenerateNamesExampleGame();
#if !CONSOLE
	AutoGenerateNamesExampleEditor();
	#if WITH_UE3_NETWORKING
		AutoGenerateNamesOnlineSubsystemPC();
	#endif	//#if WITH_UE3_NETWORKING
#endif
#elif GAMENAME == HUXLEYGAME
#else
	#error Hook up your game name here
#endif
}
#endif // GAMENAME == HUXLEYGAME

/*-----------------------------------------------------------------------------
	Remote debug channel support.
-----------------------------------------------------------------------------*/

#if (defined XBOX) && ALLOW_NON_APPROVED_FOR_SHIPPING_LIB

static int dbgstrlen( const CHAR* str )
{
    const CHAR* strEnd = str;
    while( *strEnd )
        strEnd++;
    return strEnd - str;
}
static inline CHAR dbgtolower( CHAR ch )
{
    if( ch >= 'A' && ch <= 'Z' )
        return ch - ( 'A' - 'a' );
    else
        return ch;
}
static INT dbgstrnicmp( const CHAR* str1, const CHAR* str2, int n )
{
    while( n > 0 )
    {
        if( dbgtolower( *str1 ) != dbgtolower( *str2 ) )
            return *str1 - *str2;
        --n;
        ++str1;
        ++str2;
    }
    return 0;
}
static void dbgstrcpy( CHAR* strDest, const CHAR* strSrc )
{
    while( ( *strDest++ = *strSrc++ ) != 0 );
}

HRESULT __stdcall DebugConsoleCmdProcessor( const CHAR* Command, CHAR* Response, DWORD ResponseLen, PDM_CMDCONT pdmcc )
{
	// Skip over the command prefix and the exclamation mark.
	Command += dbgstrlen("UNREAL") + 1;

	// Check if this is the initial connect signal
	if( dbgstrnicmp( Command, "__connect__", 11 ) == 0 )
	{
		// If so, respond that we're connected
		lstrcpynA( Response, "Connected.", ResponseLen );
		return XBDM_NOERR;
	}

	{
		FScopeLock ScopeLock(&RemoteDebugCriticalSection);
		if( RemoteDebugCommand[0] )
		{
			// This means the application has probably stopped polling for debug commands
			dbgstrcpy( Response, "Cannot execute - previous command still pending." );
		}
		else
		{
			dbgstrcpy( RemoteDebugCommand, Command );
		}
	}

	return XBDM_NOERR;
}

#endif

/** 
* Returns whether the line can be broken between these two characters
*/
UBOOL appCanBreakLineAt( TCHAR Previous, TCHAR Current )
{
#if (GAMENAME == WARGAME) && _WINDOWS
	// This function is part of code from the Microsoft's July XDK and so cannot be used on the PS3
	extern bool WordWrap_CanBreakLineAt( WCHAR prev, WCHAR curr );

	return( WordWrap_CanBreakLineAt( Previous, Current ) );
#else
	// PORT3240 (retail appCanBreakLineAt 0x10907DB0): break before any non-alphanumeric character (so CJK breaks per character and
	// "and/or" splits as "and" "/" "or"), and after punctuation or before whitespace
	const UBOOL bAlnum = (Current >= 'A' && Current <= 'Z') || (Current >= 0xC0 && Current <= 0xFF) || (Current >= 'a' && Current <= 'z')
		|| Current == 159 || Current == 140 || Current == 156 || (Current >= '0' && Current <= '9');
	if( !bAlnum )
	{
		return TRUE;
	}
	return( iswpunct( Previous ) || Current == ' ' || Current == '	' );
#endif
}

