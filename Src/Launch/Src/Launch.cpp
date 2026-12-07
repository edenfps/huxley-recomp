/*=============================================================================
	Launch.cpp: Game launcher.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "LaunchPrivate.h"

#if _WINDOWS
#	define HAVE_WXWIDGETS 1
#endif

#if HAVE_WXWIDGETS
// use wxWidgets as a DLL
#include <wx/evtloop.h>  // has our base callback class
#endif

FEngineLoop	GEngineLoop;
/** Whether to use wxWindows when running the game */
UBOOL		GUsewxWindows;

/** Whether we should pause before exiting. used by UCC */
UBOOL		GShouldPauseBeforeExit;

/** Run from Windows Media Center */
UBOOL		GRunFromWMC = FALSE;

#if STATS
/** Global for tracking FPS */
FFPSCounter GFPSCounter;
#endif 

/*
 * Relaunch Windows Media Center.
 */
static UBOOL ReLaunchMediaCenter();

/*-----------------------------------------------------------------------------
	WinMain.
-----------------------------------------------------------------------------*/

#if _WINDOWS
extern TCHAR MiniDumpFilenameW[64];
extern char  MiniDumpFilenameA[64];
extern INT CreateMiniDump( LPEXCEPTION_POINTERS ExceptionInfo );

// use wxWidgets as a DLL
extern bool IsUnrealWindowHandle( HWND hWnd );
#endif

#if HAVE_WXWIDGETS
class WxUnrealCallbacks : public wxEventLoopBase::wxUnrealCallbacks
{
public:

	virtual bool IsUnrealWindowHandle(HWND hwnd) const
	{
		return ::IsUnrealWindowHandle(hwnd);
	}

	virtual bool IsRequestingExit() const 
	{ 
		return GIsRequestingExit ? true : false; 
	}

	virtual void SetRequestingExit( bool bRequestingExit ) 
	{ 
		GIsRequestingExit = bRequestingExit ? true : false; 
	}

};

static WxUnrealCallbacks s_UnrealCallbacks;
#endif


/**
 * Performs any required cleanup in the case of a fatal error.
 */
static void StaticShutdownAfterError()
{
	// Make sure Novodex is correctly torn down.
	DestroyGameRBPhys();

#if HAVE_WXWIDGETS
	// Unbind DLLs (e.g. SCC integration)
	WxLaunchApp* LaunchApp = (WxLaunchApp*) wxTheApp;
	if( LaunchApp )
	{
		LaunchApp->ShutdownAfterError();
	}
#endif
}


// !!! FIXME
#if PLATFORM_UNIX
#define appShowSplash(x) STUBBED("appShowSplash")
#define appHideSplash() STUBBED("appHideSplash")
#endif


/**
* Sets global to TRUE if the app should pause infinitely before exit.
* Currently used by UCC.
*/
void SetShouldPauseBeforeExit(INT ErrorLevel)
{
	// If we are UCC, determine 
	if( GIsUCC )
	{
		// UCC.
		UBOOL bInheritConsole = FALSE;

#if !CONSOLE
		if(NULL != GLogConsole)
		{
			// if we're running from a console we inherited, do not sleep indefinitely
			bInheritConsole = GLogConsole->IsInherited();
		}
#endif

		// Either close log window manually or press CTRL-C to exit if not in "silent" or "nopause" mode.
		GShouldPauseBeforeExit = !bInheritConsole && !GIsSilent && !ParseParam(appCmdLine(),TEXT("NOPAUSE"));
		// if it was specified to not pause if successful, then check that here
		if (ParseParam(appCmdLine(),TEXT("NOPAUSEONSUCCESS")) && ErrorLevel == 0)
		{
			// we succeeded, so don't pause 
			GShouldPauseBeforeExit = FALSE;
		}
	}
}

/**
 * Static guarded main function. Rolled into own function so we can have error handling for debug/ release builds depending
 * on whether a debugger is attached or not.
 */
// PORT3240: Huxley's part of GuardedMain (retail 0x10904BA0), reconstructed in the recomp (ClientTcpLink_Launch.cpp)
extern INT  HuxleyLaunch_AfterPreInit( const TCHAR* CmdLine );
extern void HuxleyLaunch_AfterInit();
extern void HuxleyLaunch_BeforeExit();

static INT GuardedMain( const TCHAR* CmdLine, HINSTANCE hInInstance, HINSTANCE hPrevInstance, INT nCmdShow )
{
	// make sure GEngineLoop::Exit() is always called.
	struct EngineLoopCleanupGuard  { ~EngineLoopCleanupGuard() { GEngineLoop.Exit(); } } CleanupGuard;

	// Set up minidump filename. We cannot do this directly inside main as we use an FString that requires 
	// destruction and main uses SEH.
#if _WINDOWS
	appStrcpy( MiniDumpFilenameW, *FString::Printf( TEXT("huxley-v%i-%s.dmp")	/* PORT3240: retail name */, GEngineVersion, *appSystemTimeString() ) );
	appStrcpyANSI( MiniDumpFilenameA, TCHAR_TO_ANSI( MiniDumpFilenameW ) );
#endif

	INT ErrorLevel	= GEngineLoop.PreInit( CmdLine );
	
	// PORT3240: retail has no SetShouldPauseBeforeExit; the UCC pause is evaluated at the end of GuardedMain.

	// PORT3240 (retail GuardedMain 0x10904BA0): GUsewxWindows (0x123991A0) is decided right after PreInit, before the Huxley block.
	GUsewxWindows = 0;
#if HAVE_WXWIDGETS
	GUsewxWindows	= GIsEditor || ParseParam(appCmdLine(),TEXT("WXWINDOWS")) || ParseParam(appCmdLine(),TEXT("REMOTECONTROL"));
#endif

	// PORT3240: retail runs the Huxley block right after PreInit (nation/build type, -connect=, launcher check, Hangame)
	{
		const INT HuxleyError = HuxleyLaunch_AfterPreInit( CmdLine );
		if ( HuxleyError != 0 )
		{
			return HuxleyError;
		}
	}

	// PORT3240 (retail 0x1090591A..0x10905E4B): no early return when PreInit failed or an exit was requested: that case falls into the
	// non-wxWidgets branch, which then skips Init and the tick loop (the Han poll shutdown below still runs, then Exit).
	if( !GUsewxWindows || ErrorLevel != 0 || GIsRequestingExit )
	{
		if( !GIsUCC && !GIsRequestingExit )
		{
			// Game without wxWindows. Retail has no -NOSPLASH switch and looks up "Splash.bmp"/"EdSplash.bmp" directly.
			FString SplashPath;
			if (appGetSplashPath(GIsEditor ? TEXT("EdSplash.bmp") : TEXT("Splash.bmp"), SplashPath) == TRUE)
			{
				appShowSplash( *SplashPath );
			}
			ErrorLevel = GEngineLoop.Init();
			appHideSplash();	// retail hides the splash unconditionally (0x10905AED)
			HuxleyLaunch_AfterInit();	// PORT3240: retail Han report 302

			while( !GIsRequestingExit )
			{
#if STATS
				GFPSCounter.Update(appSeconds());
#endif
				{
					SCOPE_CYCLE_COUNTER(STAT_FrameTime);
					GEngineLoop.Tick();
				}
#if STATS
				// Write all stats for this frame out
				GStatManager.AdvanceFrame();

				if(GIsThreadedRendering)
				{
					ENQUEUE_UNIQUE_RENDER_COMMAND(AdvanceFrame,{GStatManager.AdvanceFrameForThread();});
				}
#endif
			}
		}
		else if( GIsUCC )
		{
			// retail 0x109059F4: pause before exit in UCC unless a console was inherited / silent / -NOPAUSE
			UBOOL bPause = FALSE;
			if( (!GLogConsole || !GLogConsole->IsInherited()) && !GIsSilent && !ParseParam(appCmdLine(),TEXT("NOPAUSE")) )
			{
				bPause = TRUE;
			}
			if( (!ParseParam(appCmdLine(),TEXT("NOPAUSEONSUCCESS")) || ErrorLevel != 0) && bPause )
			{
				GLog->Flush();
				GEngineLoop.Exit();
				Sleep(INFINITE);
			}
		}
	}
	else
	{
#if HAVE_WXWIDGETS
		// use wxWidgets as a DLL
		// set the call back class here
		wxEventLoopBase::SetUnrealCallbacks( &s_UnrealCallbacks );

		// UnrealEd of game with wxWindows.
		ErrorLevel = wxEntry( hInInstance, hPrevInstance, "", nCmdShow);
#endif
	}
	HuxleyLaunch_BeforeExit();	// PORT3240: retail Han report 900 + HanPollProcess
	return ErrorLevel;
}

#if _WINDOWS

/**
 * Moved creation of the named mutex into a function so that the MutexName
 * array wasn't on the stack during the entire run of the game
 */
// PORT3240: retail (0x10902C80 / WinMain 0x10905F48) only has the unprefixed "UnrealEngine3_%d" mutex; the Guardian prefix variant
// (and ChackSecondInstance, which nothing calls) is not in the exe.
HANDLE MakeNamedMutex()
{
	TCHAR MutexName[MAX_SPRINTF]=TEXT("");

	appSprintf(MutexName, TEXT("UnrealEngine3_%d"), GAMENAME);

	return CreateMutex( NULL, TRUE, MutexName);
}


// set USE_USER_SESSION_MUTEX to TRUE to use per user session mutex 
// or set it to FALSE to use per machine/Windows mutex
#define USE_USER_SESSION_MUTEX		TRUE
HANDLE GGuardianNamedMutex = NULL;
BOOL   GAllowMultipleInstances = FALSE;
BOOL   GIsRequestedEd = FALSE;
BOOL   GIsSecondInstanceRunning = FALSE;
#if 0
static void ChackSecondInstance()
{

	OSVERSIONINFO osvi;
	memset(&osvi, 0, sizeof(osvi));
	osvi.dwOSVersionInfoSize = sizeof(osvi);
	GetVersionEx(&osvi);
	BOOL bIsWindowsXPorLater = ( (osvi.dwMajorVersion > 5) ||
		( (osvi.dwMajorVersion == 5) && (osvi.dwMinorVersion >= 1) ));

	GIsSecondInstanceRunning = FALSE;
	if( !GAllowMultipleInstances )
	{
#if USE_USER_SESSION_MUTEX == FALSE
		if( bIsWindowsXPorLater )
		{
			GGuardianNamedMutex = MakeNamedMutex( GIsRequestedEd ? TEXT("Global\\GuardianEd") : TEXT("Global\\Guardian") );
		}
		else
#endif
		{
			GGuardianNamedMutex = MakeNamedMutex( GIsRequestedEd ? TEXT("GuardianEd") : TEXT("Guardian") );
		}

		if( GGuardianNamedMutex && GetLastError() == ERROR_ALREADY_EXISTS )
		{
			GIsSecondInstanceRunning = TRUE;
		}
	}
}
#endif

/**
* Handler for crt parameter validation. Triggers error
*
* @param Expression - the expression that failed crt validation
* @param Function - function which failed crt validation
* @param File - file where failure occured
* @param Line - line number of failure
* @param Reserved - not used
*/
void InvalidParameterHandler(const TCHAR* Expression,
							 const TCHAR* Function, 
							 const TCHAR* File, 
							 UINT Line, 
							 uintptr_t Reserved)
{
	if( Expression && Function && Line )
	{
		appErrorf(TEXT("SECURE CRT: Invalid parameter detected. Expression: %s Function: %s. File: %s Line: %d\n"), Expression, Function, File, Line );
	}
	else
	{
		appErrorf(TEXT("SECURE CRT: Invalid parameter detected"));
	}
}

INT WINAPI WinMain( HINSTANCE hInInstance, HINSTANCE hPrevInstance, char*, INT nCmdShow )
{
	// all crt validation should trigger the callback
	_set_invalid_parameter_handler(InvalidParameterHandler);

#ifdef _DEBUG
	//// Disable the message box for assertions and just write to debugout instead
	//_CrtSetReportMode( _CRT_ASSERT, _CRTDBG_MODE_DEBUG );
	//// don't fill buffers with 0xfd as we make assumptions for FNames st we only use a fraction of the entire buffer
	//_CrtSetDebugFillThreshold( 0 );
#endif

	// Initialize all timing info
	appInitTiming();
	// default to no game 
	appStrcpy(GGameName, TEXT("None"));

	const TCHAR* CmdLine		= GetCommandLine();
	
	// PORT3240 (retail WinMain 0x10905EC0): no Media Center relaunch, no -multiple / -editor handling and no Guardian second-instance
	// mutex (ChackSecondInstance is no longer called; GIsSecondInstanceRunning stays FALSE).

	INT ErrorLevel			= 0;
	GIsStarted				= 1;
	hInstance				= hInInstance;
	
	// Named mutex we use to figure out whether we are the first instance of the game running (retail: unconditional, 0x10905F53).
	HANDLE NamedMutex = MakeNamedMutex();
	if( NamedMutex 
	&&	GetLastError() != ERROR_ALREADY_EXISTS 
	&& !ParseParam(CmdLine,TEXT("NEVERFIRST")) )
	{
		// We're the first instance!
		GIsFirstInstance = TRUE;
	}
	else
	{
		// There is already another instance of the game running.
		GIsFirstInstance = FALSE;
		NamedMutex = NULL;
	}

	if( IsDebuggerPresent() )
	{
		// Don't use exception handling when a debugger is attached to exactly trap the crash. This does NOT check
		// whether we are the first instance or not!
		ErrorLevel = GuardedMain( CmdLine, hInInstance, hPrevInstance, nCmdShow );
	}
	else
	{
		// Use structured exception handling to trap any crashs, walk the the stack and display a crash dialog box.
		__try
		{
			GIsGuarded = 1;
			// Run the guarded code.
			ErrorLevel = GuardedMain( CmdLine, hInInstance, hPrevInstance, nCmdShow );
			GIsGuarded = 0;
		}
		__except( CreateMiniDump( GetExceptionInformation() ) )
		{
			// Release the mutex in the error case to ensure subsequent runs don't find it.
			ReleaseMutex( NamedMutex );
			NamedMutex = NULL;

			// Crashed.
			ErrorLevel = 1;
			GError->HandleError();
			// retail handler (0x10906011): Novodex teardown (0x10A39B00) and wxApp exit only; no FaceFX shutdown.
			StaticShutdownAfterError();
		}
	}

	// Final shut down.
	appExit();
	ReleaseMutex( NamedMutex );
	NamedMutex = NULL;

	// PORT3240: retail has no Sleep(INFINITE) / GShouldPauseBeforeExit here (its UCC pause lives in GuardedMain) and no WMC relaunch.
	GIsStarted = 0;

	return ErrorLevel;
}

#include <shellapi.h>
#include <windows.h>

/*
 * If run from Windows Media Center, relaunch WMC at engine exit.
*/
static UBOOL ReLaunchMediaCenter()
{
	// Skip if not running on a Media Center
	if( GetSystemMetrics( SM_MEDIACENTER ) == 0 )
	{
		return FALSE;
	}
	
	// Get the path to Media Center
	TCHAR szExpandedPath[MAX_PATH];
	if( !ExpandEnvironmentStrings( TEXT("%SystemRoot%\\ehome\\ehshell.exe"), szExpandedPath, MAX_PATH) )
	{
		return FALSE;
	}

	// Skip if ehshell.exe doesn't exist
	if( GetFileAttributes( szExpandedPath ) == 0xFFFFFFFF )
	{
		return FALSE;
	}

	// Launch ehshell.exe
	INT_PTR result = (INT_PTR)ShellExecute( NULL, TEXT("open"), szExpandedPath, NULL, NULL, SW_SHOWNORMAL);

	return (result > 32);
}

#elif PLATFORM_UNIX

static TCHAR *BuildUnixCommandLine()
{
    STUBBED("BuildUnixCommandLine");
    return TEXT("");
}

int main(int argc, char **argv)
{
	GArgc = argc;
	GArgv = argv;

	// Initialize all timing info
	appInitTiming();
	// default to no game
	appStrcpy(GGameName, TEXT("None"));

	int ErrorLevel			= 0;
	GIsStarted				= 1;
	const TCHAR* CmdLine	= BuildUnixCommandLine();
	
	ErrorLevel = GuardedMain( CmdLine, NULL, NULL, 0 );
	// Final shut down.
	appExit();

	// pause if we should
	if (GShouldPauseBeforeExit)
	{
		sleep(0xFFFFFFFF);
	}

	GIsStarted = 0;
	return ErrorLevel;
}
#endif


// Work around for VS.NET 2005 bug with 'link library dependencies' option.
//
// http://connect.microsoft.com/VisualStudio/feedback/ViewFeedback.aspx?FeedbackID=112962

#if _MSC_VER >= 1400 && !(defined XBOX)

#pragma comment(lib, "ALAudio.lib")
#pragma comment(lib, "Core.lib")
#pragma comment(lib, "D3D9Drv.lib")
#pragma comment(lib, "Editor.lib")
#pragma comment(lib, "Engine.lib")
#if WITH_FACEFX
#pragma comment(lib, "FxStudio.lib")
#endif
#pragma comment(lib, "GameFramework.lib")

#if WITH_UE3_NETWORKING
	#pragma comment(lib, "IpDrv.lib")
#endif	//#if WITH_UE3_NETWORKING
#pragma comment(lib, "UnrealEd.lib")
#if GAMENAME != HUXLEYGAME
#pragma comment(lib, "UnrealScriptTest.lib")
#endif
#pragma comment(lib, "WinDrv.lib")

#if GAMENAME == WARGAME
#pragma comment(lib, "WarfareEditor.lib")
#pragma comment(lib, "WarfareGame.lib")
	#if !WITH_PANORAMA
		#if WITH_UE3_NETWORKING
			#pragma comment(lib, "OnlineSubsystemPC.lib")
		#endif	//#if WITH_UE3_NETWORKING
	#else
		#if WITH_UE3_NETWORKING
			#pragma comment(lib, "OnlineSubsystemLive.lib")
		#endif	//#if WITH_UE3_NETWORKING
	#endif
#elif GAMENAME == GEARGAME
#pragma comment(lib, "GearEditor.lib")
#pragma comment(lib, "GearGame.lib")
#elif GAMENAME == UTGAME
#pragma comment(lib, "UTEditor.lib")
#pragma comment(lib, "UTGame.lib")
#if WITH_UE3_NETWORKING
	#if WITH_GAMESPY
		#pragma comment(lib, "OnlineSubsystemGameSpy.lib")
	#endif
#endif	//#if WITH_UE3_NETWORKING
#elif GAMENAME == EXAMPLEGAME
#pragma comment(lib, "ExampleEditor.lib")
#pragma comment(lib, "ExampleGame.lib")
#if WITH_UE3_NETWORKING
	#pragma comment(lib, "OnlineSubsystemPC.lib")
#endif	//#if WITH_UE3_NETWORKING
#elif GAMENAME == HUXLEYGAME
// Huxley game code and OnlineSubsystemGameSpy are linked explicitly by the recomp build.
#else
#error Hook up your game name here
#endif

#endif // _MSC_VER >= 1400

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
