/*=============================================================================
	UnVcWin32.cpp: Visual C++ Windows 32-bit core.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

// Core includes.
#include "CorePrivate.h"
#include "UnThreadingWindows.h"		// For getting thread context in the stack walker.
#include "../../IpDrv/Inc/UnIpDrv.h"		// For GDebugChannel
#include "ChartCreation.h"
#include "UnProfiler.h"

#pragma pack(push,8)
#include <stdio.h>
#include <float.h>
#include <time.h>
#include <io.h>
#include <direct.h>
#include <errno.h>
#include <sys/stat.h>
#pragma pack(pop)

// Resource includes.
#include "../../Launch/Resources/Resource.h"

#pragma pack(push,8)
#include <string.h>
#include <TlHelp32.h>				// For module info.
#include <DbgHelp.h>				// For stack walker.
#include <psapi.h>
#include <ShellAPI.h>
#include <MMSystem.h>

#include "../../../External/DirectX10/Include/rpcsal.h"
#include "../../../External/DirectX10/Include/gameux.h"					// For IGameExplorer
#include <shlobj.h>
#include <intshcut.h>

#include <Softpub.h>				// For authenticode
#include <wincrypt.h>
#include <wintrust.h>

#include "../../WinDrv/Inc/WinDrv.h"


#pragma pack(pop)

// Link with the Wintrust.lib file.
#pragma comment (lib, "wintrust")
#pragma comment (lib, "imm32")

// toggle this to allow running with SHIPPING_PC_GAME without a signed exe and proper hashes
#define DISABLE_AUTHENTICATION_FOR_DEV 0

/**
 *	Whether we should be checking for device lost every drawcall.
 */
UBOOL GParanoidDeviceLostChecking = TRUE;

/** Resource ID of icon to use for Window */
extern INT GGameIcon;




/** PORT3240: TRUE when started with -AUTOTEST=<script> (in-process test driver, WinDrv Port3240_Autotest.cpp). */
#if PORT3240_TESTHOOKS
#if PORT3240_TESTHOOKS
UBOOL appPort3240IsAutotest()
{
	static INT Cached = -1;
	if ( Cached < 0 )
	{
		FString Script;
		Cached = Parse( appCmdLine(), TEXT("AUTOTEST="), Script ) ? 1 : 0;
	}
	return Cached == 1;
}
#else
#define appPort3240IsAutotest() FALSE
#endif
#else
#define appPort3240IsAutotest() FALSE
#endif




/*----------------------------------------------------------------------------
	Hotkeys for the 'Yes/No to All' dialog
----------------------------------------------------------------------------*/

#define HOTKEY_YES			100
#define HOTKEY_NO			101
#define HOTKEY_CANCEL		102

/*----------------------------------------------------------------------------
	Misc functions.
----------------------------------------------------------------------------*/

/**
 * Displays extended message box allowing for YesAll/NoAll
 * @return 3 - YesAll, 4 - NoAll, -1 for Fail
 */
int MessageBoxExt( EAppMsgType MsgType, HWND HandleWnd, const TCHAR* Text, const TCHAR* Caption );

/**
 * Callback for MessageBoxExt dialog (allowing for Yes to all / No to all and Cancel )
 * @return		One of ART_Yes, ART_Yesall, ART_No, ART_NoAll, ART_Cancel.
 */
BOOL CALLBACK MessageBoxDlgProc( HWND HandleWnd, UINT Message, WPARAM WParam, LPARAM LParam );

/*-----------------------------------------------------------------------------
	FOutputDeviceWindowsError.
-----------------------------------------------------------------------------*/

//
// Sends the message to the debugging output.
//
void appOutputDebugString( const TCHAR *Message )
{
	OutputDebugString( Message );
#if WITH_UE3_NETWORKING && !SHIPPING_PC_GAME
	if ( GDebugChannel )
	{
		GDebugChannel->SendText( FDebugServer::CHANNEL_Debug, TCHAR_TO_ANSI(Message) );
	}
#endif	//#if WITH_UE3_NETWORKING
}

/** Sends a message to a remote tool. */
void appSendNotificationString( const ANSICHAR *Message )
{
	OutputDebugString( ANSI_TO_TCHAR(Message) );
#if WITH_UE3_NETWORKING && !SHIPPING_PC_GAME
	if ( GDebugChannel )
	{
		GDebugChannel->SendText( FDebugServer::CHANNEL_Remote, Message );
	}
#endif	//#if WITH_UE3_NETWORKING
}

/** PORT3240: exe 0x1097B680 stops the full screen movie (GFullScreenMovie lives in Engine) before it exits; Engine installs this (Port3240_core2.cpp). */
void (*GAppRequestExitStopMovieHook)() = NULL;

//
// Immediate exit.
//
void appRequestExit( UBOOL Force )
{
	debugf( TEXT("appRequestExit(%i)"), Force );
	if( GAppRequestExitStopMovieHook && IsInGameThread() )
	{
		GAppRequestExitStopMovieHook();
	}
	if( Force )
	{
		// Force immediate exit. Dangerous because config code isn't flushed, etc.
		ExitProcess( 1 );
	}
	else
	{
		// Tell the platform specific code we want to exit cleanly from the main loop.
		PostQuitMessage( 0 );
		GIsRequestingExit = 1;
	}
}

//
// Get system error.
//
const TCHAR* appGetSystemErrorMessage( INT Error )
{
	static TCHAR Msg[1024];
	*Msg = 0;
	if( Error==0 )
		Error = GetLastError();
#if UNICODE
	if( !GUnicodeOS )
	{
		ANSICHAR ACh[1024];
		FormatMessageA( FORMAT_MESSAGE_FROM_SYSTEM, NULL, Error, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), ACh, 1024, NULL );
		appStrcpy( Msg, ANSI_TO_TCHAR(ACh) );
	}
	else
#endif
	{
		FormatMessage( FORMAT_MESSAGE_FROM_SYSTEM, NULL, Error, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), Msg, 1024, NULL );
	}
	if( appStrchr(Msg,'\r') )
		*appStrchr(Msg,'\r')=0;
	if( appStrchr(Msg,'\n') )
		*appStrchr(Msg,'\n')=0;
	return Msg;
}

/*-----------------------------------------------------------------------------
	Clipboard.
-----------------------------------------------------------------------------*/

//
// Copy text to clipboard.
//
void appClipboardCopy( const TCHAR* Str )
{
	if( OpenClipboard(GetActiveWindow()) )
	{
		verify(EmptyClipboard());
#if UNICODE
		HGLOBAL GlobalMem;
		if( GUnicode && !GUnicodeOS )
		{
			INT Count = WideCharToMultiByte(CP_ACP,0,Str,-1,NULL,0,NULL,NULL);
			GlobalMem = GlobalAlloc( GMEM_DDESHARE | GMEM_MOVEABLE, Count+1 );
			check(GlobalMem);
			ANSICHAR* Data = (ANSICHAR*) GlobalLock( GlobalMem );
			WideCharToMultiByte(CP_ACP,0,Str,-1,Data,Count,NULL,NULL);
			Data[Count] = 0;
			GlobalUnlock( GlobalMem );
			if( SetClipboardData( CF_TEXT, GlobalMem ) == NULL )
				appErrorf(TEXT("SetClipboardData(A) failed with error code %i"), GetLastError() );
		}
		else
#endif
		{
			INT StrLen = appStrlen(Str);
			GlobalMem = GlobalAlloc( GMEM_DDESHARE | GMEM_MOVEABLE, sizeof(TCHAR)*(StrLen+1) );
			check(GlobalMem);
			TCHAR* Data = (TCHAR*) GlobalLock( GlobalMem );
			appStrcpy( Data, (StrLen+1), Str );
			GlobalUnlock( GlobalMem );
			if( SetClipboardData( GUnicode ? CF_UNICODETEXT : CF_TEXT, GlobalMem ) == NULL )
				appErrorf(TEXT("SetClipboardData(%s) failed with error code %i"), GUnicode ? TEXT("W") : TEXT("A"), GetLastError() );
		}
		verify(CloseClipboard());
	}
}

//
// Paste text from clipboard.
//
FString appClipboardPaste()
{
	FString Result;
	if( OpenClipboard(GetActiveWindow()) )
	{
		HGLOBAL GlobalMem = NULL;
		UBOOL Unicode = 0;
		if( GUnicode && GUnicodeOS )
		{
			GlobalMem = GetClipboardData( CF_UNICODETEXT );
			Unicode = 1;
		}
		if( !GlobalMem )
		{
			GlobalMem = GetClipboardData( CF_TEXT );
			Unicode = 0;
		}
		if( !GlobalMem )
			Result = TEXT("");
		else
		{
			void* Data = GlobalLock( GlobalMem );
			check( Data );	
			if( Unicode )
				Result = (TCHAR*) Data;
			else
			{
				ANSICHAR* ACh = (ANSICHAR*) Data;
				INT i;
				for( i=0; ACh[i]; i++ );
				TArray<TCHAR> Ch(i+1);
				for( i=0; i<Ch.Num(); i++ )
					Ch(i)=FromAnsi(ACh[i]);
				Result = &Ch(0);
			}
			GlobalUnlock( GlobalMem );
		}
		verify(CloseClipboard());
	}
	else Result=TEXT("");

	return Result;
}

/*-----------------------------------------------------------------------------
	DLLs.
-----------------------------------------------------------------------------*/

void* appGetDllHandle( const TCHAR* Filename )
{
	check(Filename);	
	return TCHAR_CALL_OS(LoadLibraryW(Filename),LoadLibraryA(TCHAR_TO_ANSI(Filename)));
}

//
// Free a DLL.
//
void appFreeDllHandle( void* DllHandle )
{
	check(DllHandle);
	FreeLibrary( (HMODULE)DllHandle );
}

//
// Lookup the address of a DLL function.
//
void* appGetDllExport( void* DllHandle, const TCHAR* ProcName )
{
	check(DllHandle);
	check(ProcName);
	return (void*)GetProcAddress( (HMODULE)DllHandle, TCHAR_TO_ANSI(ProcName) );
}

/*-----------------------------------------------------------------------------
	Formatted printing and messages.
-----------------------------------------------------------------------------*/

/**
* Helper function to write formatted output using an argument list
*
* @param Dest - destination string buffer
* @param DestSize - size of destination buffer
* @param Count - number of characters to write (not including null terminating character)
* @param Fmt - string to print
* @param Args - argument list
* @return number of characters written or -1 if truncated
*/
/**
 * PORT3240: the retail exe links the VC8 CRT (msvcr80.dll), whose printf prints three-digit exponents ("1.000000e-007") and rounds
 * the last printed digit half up ("-41448.289063"). This tree links the UCRT; these two process-wide printf options (one option
 * word shared by every module of the exe, see corecrt_stdio_config.h) select the same legacy output. Set by a C++ static
 * initializer, i.e. after the CRT's own default options and before any engine code formats text.
 */
static struct FPort3240LegacyCrtFormat
{
	FPort3240LegacyCrtFormat()
	{
		_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS |= _CRT_INTERNAL_PRINTF_LEGACY_THREE_DIGIT_EXPONENTS;
		_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS &= ~(unsigned __int64)_CRT_INTERNAL_PRINTF_STANDARD_ROUNDING;
	}
} GPort3240LegacyCrtFormat;

INT appGetVarArgs( TCHAR* Dest, SIZE_T DestSize, INT Count, const TCHAR*& Fmt, va_list ArgPtr )
{
#if USE_SECURE_CRT
	//INT Result = _vsntprintf_s(Dest,DestSize,Count/*_TRUNCATE*/,Fmt,ArgPtr);
    //INT Result = _vsntprintf_s(Dest,DestSize,_TRUNCATE,Fmt,ArgPtr);
    INT Result = _vsntprintf_s(Dest,Count,_TRUNCATE,Fmt,ArgPtr);
#else
	INT Result = _vsntprintf(Dest,Count,Fmt,ArgPtr);
#endif
	va_end( ArgPtr );
	return Result;
}

/**
* Helper function to write formatted output using an argument list
* ASCII version
*
* @param Dest - destination string buffer
* @param DestSize - size of destination buffer
* @param Count - number of characters to write (not including null terminating character)
* @param Fmt - string to print
* @param Args - argument list
* @return number of characters written or -1 if truncated
*/
INT appGetVarArgsAnsi( ANSICHAR* Dest, SIZE_T DestSize, INT Count, const ANSICHAR*& Fmt, va_list ArgPtr )
{
#if USE_SECURE_CRT
	INT Result = _vsnprintf_s(Dest,DestSize,Count/*_TRUNCATE*/,Fmt,ArgPtr);
#else
	INT Result = _vsnprintf(Dest,Count,Fmt,ArgPtr);
#endif
	va_end( ArgPtr );
	return Result;
}

void appDebugMessagef( const TCHAR* Fmt, ... )
{
	TCHAR TempStr[4096]=TEXT("");
	GET_VARARGS( TempStr, ARRAY_COUNT(TempStr), ARRAY_COUNT(TempStr)-1, Fmt, Fmt );
	if( GIsUnattended == TRUE || appPort3240IsAutotest() )
	{
		debugf(TempStr);
	}
	else
	{
		MessageBox(NULL, TempStr, TEXT("appDebugMessagef"),MB_OK|MB_SYSTEMMODAL);
	}
}

VARARG_BODY( UBOOL, appMsgf, const TCHAR*, VARARG_EXTRA(EAppMsgType Type) )
{
	TCHAR TempStr[16384]=TEXT("");
	GET_VARARGS( TempStr, ARRAY_COUNT(TempStr), ARRAY_COUNT(TempStr)-1, Fmt, Fmt );
	if( GIsUnattended == TRUE || appPort3240IsAutotest() )
	{
		if (GWarn)
		{
			warnf(TempStr);
		}

		switch(Type)
		{
		case AMT_YesNo:
			return 0; // No
		case AMT_OKCancel:
			return 1; // Cancel
		case AMT_YesNoCancel:
			return 2; // Cancel
		case AMT_CancelRetryContinue:
			return 0; // Cancel
		case AMT_YesNoYesAllNoAll:
			return ART_No; // No
		default:
			return 1;
		}
	}
	else
	{
		HWND ParentWindow = GWarn ? (HWND)GWarn->hWndEditorFrame : (HWND)NULL;
		switch( Type )
		{
			case AMT_YesNo:
				return MessageBox( ParentWindow, TempStr, TEXT("Message"), MB_YESNO|MB_SYSTEMMODAL ) == IDYES;
				break;
			case AMT_OKCancel:
				return MessageBox( ParentWindow, TempStr, TEXT("Message"), MB_OKCANCEL|MB_SYSTEMMODAL ) == IDOK;
				break;
			case AMT_YesNoCancel:
				{
					INT Return = MessageBox(ParentWindow, TempStr, TEXT("Message"), MB_YESNOCANCEL | MB_ICONQUESTION | MB_SYSTEMMODAL);
					// return 0 for Yes, 1 for No, 2 for Cancel
					return Return == IDYES ? 0 : (Return == IDNO ? 1 : 2);
				}
			case AMT_CancelRetryContinue:
				{
					INT Return = MessageBox(ParentWindow, TempStr, TEXT("Message"), MB_CANCELTRYCONTINUE | MB_ICONQUESTION | MB_DEFBUTTON2 | MB_SYSTEMMODAL);
					// return 0 for Cancel, 1 for Retry, 2 for Continue
					return Return == IDCANCEL ? 0 : (Return == IDTRYAGAIN ? 1 : 2);
				}
				break;
			case AMT_YesNoYesAllNoAll:
				return MessageBoxExt( AMT_YesNoYesAllNoAll, ParentWindow, TempStr, TEXT("Message") );
				// return 0 for No, 1 for Yes, 2 for YesToAll, 3 for NoToAll
				break;
			case AMT_YesNoYesAllNoAllCancel:
				return MessageBoxExt( AMT_YesNoYesAllNoAllCancel, ParentWindow, TempStr, TEXT("Message") );
				// return 0 for No, 1 for Yes, 2 for YesToAll, 3 for NoToAll, 4 for Cancel
				break;
			default:
				MessageBox( ParentWindow, TempStr, TEXT("Message"), MB_OK|MB_SYSTEMMODAL );
				break;
		}
	}
	return 1;
}

void appGetLastError( void )
{
	TCHAR TempStr[MAX_SPRINTF]=TEXT("");
	appSprintf( TempStr, TEXT("GetLastError : %d\n\n%s"), GetLastError(), appGetSystemErrorMessage() );
	if( GIsUnattended == TRUE )
	{
		appErrorf(TempStr);
	}
	else
	{
		MessageBox( NULL, TempStr, TEXT("System Error"), MB_OK|MB_SYSTEMMODAL );
	}
}

// Interface for recording loading errors in the editor
void EdClearLoadErrors()
{
	GEdLoadErrors.Empty();
}

VARARG_BODY( void VARARGS, EdLoadErrorf, const TCHAR*, VARARG_EXTRA(INT Type) )
{
	TCHAR TempStr[4096]=TEXT("");
	GET_VARARGS( TempStr, ARRAY_COUNT(TempStr), ARRAY_COUNT(TempStr)-1, Fmt, Fmt );

	// Check to see if this error already exists ... if so, don't add it.
	// NOTE : for some reason, I can't use AddUniqueItem here or it crashes
	for( INT x = 0 ; x < GEdLoadErrors.Num() ; ++x )
		if( GEdLoadErrors(x) == FEdLoadError( Type, TempStr ) )
			return;

	new( GEdLoadErrors )FEdLoadError( Type, TempStr );
}


/*-----------------------------------------------------------------------------
	Timing.
-----------------------------------------------------------------------------*/

//
// Sleep this thread for Seconds, 0.0 means release the current
// timeslice to let other threads get some attention.
//
void appSleep( FLOAT Seconds )
{
	Sleep( (DWORD)(Seconds * 1000.0) );
}

/**
 * Sleeps forever. This function does not return!
 */
void appSleepInfinite()
{
	Sleep(INFINITE);
}

//
// Return the system time.
//
void appSystemTime( INT& Year, INT& Month, INT& DayOfWeek, INT& Day, INT& Hour, INT& Min, INT& Sec, INT& MSec )
{
	SYSTEMTIME st;
	GetLocalTime( &st );

	Year		= st.wYear;
	Month		= st.wMonth;
	DayOfWeek	= st.wDayOfWeek;
	Day			= st.wDay;
	Hour		= st.wHour;
	Min			= st.wMinute;
	Sec			= st.wSecond;
	MSec		= st.wMilliseconds;
}

/**
* Returns a string with a unique timestamp (useful for creating log filenames)
*/
FString appSystemTimeString( void )
{
	// Create string with system time to create a unique filename.
	INT Year, Month, DayOfWeek, Day, Hour, Min, Sec, MSec;

	appSystemTime( Year, Month, DayOfWeek, Day, Hour, Min, Sec, MSec );
	FString	CurrentTime = FString::Printf( TEXT( "%i.%02i.%02i-%02i.%02i.%02i" ), Year, Month, Day, Hour, Min, Sec );

	return( CurrentTime );
}

/*-----------------------------------------------------------------------------
	Link functions.
-----------------------------------------------------------------------------*/

//
// Launch a uniform resource locator (i.e. http://www.epicgames.com/unreal).
// This is expected to return immediately as the URL is launched by another
// task.
//
void appLaunchURL( const TCHAR* URL, const TCHAR* Parms, FString* Error )
{
	debugf( NAME_Log, TEXT("LaunchURL %s %s"), URL, Parms?Parms:TEXT("") );
	INT Code = (INT)TCHAR_CALL_OS(ShellExecuteW(NULL,TEXT("open"),URL,Parms?Parms:TEXT(""),TEXT(""),SW_SHOWNORMAL),ShellExecuteA(NULL,"open",TCHAR_TO_ANSI(URL),Parms?TCHAR_TO_ANSI(Parms):"","",SW_SHOWNORMAL));
	if( Error )
		*Error = Code<=32 ? LocalizeError(TEXT("UrlFailed"),TEXT("Core")) : TEXT("");
}

//
// Creates a new process and its primary thread. The new process runs the
// specified executable file in the security context of the calling process.
//
void *appCreateProc( const TCHAR* URL, const TCHAR* Parms )
{
	debugf( NAME_Log, TEXT("CreateProc %s %s"), URL, Parms );

	TCHAR CommandLine[MAX_SPRINTF]=TEXT("");
	appSprintf( CommandLine, TEXT("%s %s"), URL, Parms );

	PROCESS_INFORMATION ProcInfo;
	SECURITY_ATTRIBUTES Attr;
	Attr.nLength = sizeof(SECURITY_ATTRIBUTES);
	Attr.lpSecurityDescriptor = NULL;
	Attr.bInheritHandle = TRUE;

#if UNICODE
	if( GUnicode && !GUnicodeOS )
	{
		STARTUPINFOA StartupInfoA = { sizeof(STARTUPINFOA), NULL, NULL, NULL,
			CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
			NULL, NULL, NULL, NULL, SW_HIDE, NULL, NULL,
			NULL, NULL, NULL };
		if( !CreateProcessA( NULL, TCHAR_TO_ANSI(CommandLine), &Attr, &Attr, TRUE, DETACHED_PROCESS | REALTIME_PRIORITY_CLASS,
			NULL, NULL, &StartupInfoA, &ProcInfo ) )
			return NULL;
	}
	else
#endif
	{
		STARTUPINFO StartupInfo = { sizeof(STARTUPINFO), NULL, NULL, NULL,
			CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
			NULL, NULL, NULL, NULL, SW_HIDE, NULL, NULL,
			NULL, NULL, NULL };
		if( !CreateProcess( NULL, CommandLine, &Attr, &Attr, TRUE, DETACHED_PROCESS | REALTIME_PRIORITY_CLASS,
			NULL, NULL, &StartupInfo, &ProcInfo ) )
			return NULL;
	}
	return (void*)ProcInfo.hProcess;
}

//
// Retrieves the termination status of the specified process.
//
UBOOL appGetProcReturnCode( void* ProcHandle, INT* ReturnCode )
{
	return GetExitCodeProcess( (HANDLE)ProcHandle, (DWORD*)ReturnCode ) && *((DWORD*)ReturnCode) != STILL_ACTIVE;
}

/*-----------------------------------------------------------------------------
	File finding.
-----------------------------------------------------------------------------*/

//
// Deletes 1) all temporary files; 2) all cache files that are no longer wanted.
//
void appCleanFileCache()
{
	// do standard cache cleanup
	GSys->PerformPeriodicCacheCleanup();

	// perform any other platform-specific cleanup here
}

/*-----------------------------------------------------------------------------
	Guids.
-----------------------------------------------------------------------------*/

//
// Create a new globally unique identifier.
//
FGuid appCreateGuid()
{
	FGuid Result(0,0,0,0);
	verify( CoCreateGuid( (GUID*)&Result )==S_OK );
	return Result;
}

/*-----------------------------------------------------------------------------
	Command line.
-----------------------------------------------------------------------------*/

// Get startup directory.  NOTE: Only one return value is valid at a time!
const TCHAR* appBaseDir()
{
	static TCHAR Result[512]=TEXT("");
	if( !Result[0] )
	{
		// Get directory this executable was launched from.
#if UNICODE
		if( GUnicode && !GUnicodeOS )
		{
			ANSICHAR ACh[256];
			GetModuleFileNameA( hInstance, ACh, ARRAY_COUNT(ACh) );
			MultiByteToWideChar( CP_ACP, 0, ACh, -1, Result, ARRAY_COUNT(Result) );
		}
		else
#endif
		{
			GetModuleFileName( hInstance, Result, ARRAY_COUNT(Result) );
		}
		INT StringLength = appStrlen(Result);

		if(StringLength > 0)
		{
			--StringLength;
			for(; StringLength > 0; StringLength-- )
			{
				if( Result[StringLength - 1] == PATH_SEPARATOR[0] || Result[StringLength - 1] == '/' )
				{
					break;
				}
			}
		}
		Result[StringLength] = 0;
	}
	return Result;
}

// Get computer name.  NOTE: Only one return value is valid at a time!
const TCHAR* appComputerName()
{
	static TCHAR Result[256]=TEXT("");
	if( !Result[0] )
	{
		DWORD Size=ARRAY_COUNT(Result);
#if UNICODE
		if( GUnicode && !GUnicodeOS )
		{
			ANSICHAR ACh[ARRAY_COUNT(Result)];
			GetComputerNameA( ACh, &Size );
			MultiByteToWideChar( CP_ACP, 0, ACh, -1, Result, ARRAY_COUNT(Result) );
		}
		else
#endif
		{
			GetComputerName( Result, &Size );
		}
		TCHAR *c, *d;
		for( c=Result, d=Result; *c!=0; c++ )
			if( appIsAlnum(*c) )
				*d++ = *c;
		*d++ = 0;
	}
	return Result;
}

// Get user name.  NOTE: Only one return value is valid at a time!
const TCHAR* appUserName()
{
	static TCHAR Result[256]=TEXT("");
	if( !Result[0] )
	{
		DWORD Size=ARRAY_COUNT(Result);
#if UNICODE
		if( GUnicode && !GUnicodeOS )
		{
			ANSICHAR ACh[ARRAY_COUNT(Result)];
			GetUserNameA( ACh, &Size );
			MultiByteToWideChar( CP_ACP, 0, ACh, -1, Result, ARRAY_COUNT(Result) );
		}
		else
#endif
		{
			GetUserName( Result, &Size );
		}
		TCHAR *c, *d;
		for( c=Result, d=Result; *c!=0; c++ )
			if( appIsAlnum(*c) )
				*d++ = *c;
		*d++ = 0;
	}
	return Result;
}

// shader dir relative to appBaseDir
const TCHAR* appShaderDir()
{
	static TCHAR Result[256] = TEXT("..") PATH_SEPARATOR TEXT("Engine") PATH_SEPARATOR TEXT("Shaders");
	return Result;
}

/**
 * Retrieve a environment variable from the system
 *
 * @param VariableName The name of the variable (ie "Path")
 * @param Result The string to copy the value of the variable into
 * @param ResultLength The size of the Result string
 */
void appGetEnvironmentVariable(const TCHAR* VariableName, TCHAR* Result, INT ResultLength)
{
	DWORD Error = GetEnvironmentVariable(VariableName, Result, ResultLength);
	if (Error <= 0)
	{
		// on error, just return an empty string
		*Result = 0;
	}
}

/*-----------------------------------------------------------------------------
	App init/exit.
-----------------------------------------------------------------------------*/

//
// Platform specific initialization.
//
static void DoCPUID( int i, DWORD *A, DWORD *B, DWORD *C, DWORD *D )
{
#if ASM_X86
 	__asm
	{			
		mov eax,[i]
		_emit 0x0f
		_emit 0xa2

		mov edi,[A]
		mov [edi],eax

		mov edi,[B]
		mov [edi],ebx

		mov edi,[C]
		mov [edi],ecx

		mov edi,[D]
		mov [edi],edx

		mov eax,0
		mov ebx,0
		mov ecx,0
		mov edx,0
		mov esi,0
		mov edi,0
	}
#else
	*A=*B=*C=*D=0;
#endif
}

/** Original C- Runtime pure virtual call handler that is being called in the (highly likely) case of a double fault */
_purecall_handler DefaultPureCallHandler;

/**
 * Our own pure virtual function call handler, set by appPlatformPreInit. Falls back
 * to using the default C- Runtime handler in case of double faulting.
 */
static void PureCallHandler()
{
	static INT AlreadyCalled = 0;
	appDebugBreak();
	if( AlreadyCalled )
	{
		// Call system handler if we're double faulting.
		if( DefaultPureCallHandler )
			DefaultPureCallHandler();
	}
	else
	{
		AlreadyCalled = 1;
		if( GIsRunning )
		{
			appMsgf( AMT_OK, TEXT("Pure virtual function being called while application was running (GIsRunning == 1).") );
		}
		appErrorf(TEXT("Pure virtual function being called") );
	}
}

/** Does PC specific initialization of timing information */
void appInitTiming(void)
{
	LARGE_INTEGER Frequency;
	verify( QueryPerformanceFrequency(&Frequency) );
	GSecondsPerCycle = 1.0 / Frequency.QuadPart;
	GStartTime = appSeconds();
}


/**
 * PORT3240: retail 0x1097E170. Verifies the authenticode certificate of the running exe and of every *.dll in the current directory.
 * Retail differs from the stock UE3 helper: one function, no WINTRUST_FILE_INFO helper, and the failed file is reported through its
 * out parameter only (the message is shown by the caller).
 *
 * @param AppPath Pathname to the executable which should always be checked
 * @param FailedFile This will hold the of the file that failed (only set on a failure)
 *
 * @returns FALSE if verification failed for any file and the game should not continue
 */
static UBOOL VerifyAuthenticodeCertificates(const TCHAR* AppPath, FString& FailedFile)
{
	GUID WVTPolicyGUID = WINTRUST_ACTION_GENERIC_VERIFY_V2;

	WINTRUST_DATA WinTrustData;
	appMemzero(&WinTrustData, sizeof(WinTrustData));
	WinTrustData.cbStruct = sizeof(WinTrustData);
	WinTrustData.dwUIChoice = WTD_UI_NONE;
	WinTrustData.fdwRevocationChecks = WTD_REVOKE_NONE;
	WinTrustData.dwProvFlags = WTD_SAFER_FLAG;
	WinTrustData.dwUIContext = WTD_UICONTEXT_EXECUTE;
	WinTrustData.dwUnionChoice = WTD_CHOICE_FILE;

	WINTRUST_FILE_INFO FileData;
	appMemzero(&FileData, sizeof(FileData));
	FileData.cbStruct = sizeof(WINTRUST_FILE_INFO);
	WinTrustData.pFile = &FileData;

	TArray<FString> FilesToVerify;
	FilesToVerify.AddItem(AppPath);
	GFileManager->FindFiles(FilesToVerify, TEXT("*.dll"), TRUE, FALSE);

	for (INT FileIndex = 0; FileIndex < FilesToVerify.Num(); FileIndex++)
	{
		FileData.pcwszFilePath = *FilesToVerify(FileIndex);
		if (WinVerifyTrust(NULL, &WVTPolicyGUID, &WinTrustData) != ERROR_SUCCESS)
		{
			FailedFile = FilesToVerify(FileIndex);
			return FALSE;
		}
	}

	return TRUE;
}

/**
 * PORT3240: retail 0x1097E3A0 (tail of retail appPlatformInit 0x1097EB00). Game Explorer integration: -auth certificate check,
 * -installge / -uninstallge (register / unregister the game with the Vista Game Explorer, then exit) and the parental
 * controls check. Runtime triggers: the certificate check only runs with -auth on the command line, -installge / -uninstallge only
 * with those switches (both exit(1) afterwards); the parental controls check runs on every start (VerifyAccess returns TRUE
 * on a system without parental controls, and on XP CoCreateInstance fails and access is granted).
 *
 * @returns TRUE if the game can continue (all failure paths exit the process like retail)
 */
UBOOL HandleGameExplorerIntegration()
{
	TCHAR AppPath[MAX_PATH + 1];
	GetModuleFileName(NULL, AppPath, MAX_PATH);

	if (ParseParam( appCmdLine(), TEXT("auth")))
	{
		FString FailedFile;
		if (VerifyAuthenticodeCertificates(AppPath, FailedFile) == FALSE)
		{
			appMsgf(AMT_OK, TEXT("Modified executable code [%s] is not allowed. Goodbye!\n(Handle this better, as this string makes it easy to find code to hack around :) )"), *FailedFile);
			exit(1);
		}
	}

	CoInitialize(NULL);

	IGameExplorer* GameExp = NULL;
	HRESULT hr = CoCreateInstance(__uuidof(GameExplorer), NULL, CLSCTX_INPROC_SERVER, __uuidof(IGameExplorer), (void**) &GameExp);

	BOOL bHasAccess = 1;
	BSTR AppPathBSTR = SysAllocString(AppPath);
	if (SUCCEEDED(hr) && GameExp)
	{
		GameExp->VerifyAccess(AppPathBSTR, &bHasAccess);
	}

	// retail 0x1097E4CA: instance GUID of the Game Explorer entry {363A88A3-0CB1-4451-A9F1-AE588BA414A3}
	static const GUID GameInstanceGUID = { 0x363A88A3, 0x0CB1, 0x4451, { 0xA9, 0xF1, 0xAE, 0x58, 0x8B, 0xA4, 0x14, 0xA3 } };

	if (ParseParam( appCmdLine(), TEXT("installge")))
	{
		if (bHasAccess && GameExp)
		{
			BSTR BaseDirBSTR = SysAllocString(appBaseDir());
			HRESULT AddHr = GameExp->AddGame(AppPathBSTR, BaseDirBSTR, GIS_CURRENT_USER, const_cast<GUID*>(&GameInstanceGUID));
			if (SUCCEEDED(AddHr))
			{
				TCHAR LocalAppData[MAX_PATH];
				SHGetFolderPath(NULL, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, NULL, 0, LocalAppData);
				OLECHAR GUIDString[260];
				StringFromGUID2(GameInstanceGUID, GUIDString, 259);

				const FString GameDir = FString(LocalAppData) + TEXT("\\Microsoft\\Windows\\GameExplorer\\") + GUIDString;
				const FString PlayTasks = GameDir + TEXT("\\PlayTasks");
				const FString SupportTasks = GameDir + TEXT("\\SupportTasks");
				GFileManager->MakeDirectory(*PlayTasks, TRUE);
				GFileManager->MakeDirectory(*SupportTasks, TRUE);

				IShellLinkW* ShellLink = NULL;
				IPersistFile* PersistFile = NULL;
				hr = CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**) &ShellLink);
				if (SUCCEEDED(hr) && ShellLink)
				{
					ShellLink->QueryInterface(IID_IPersistFile, (void**) &PersistFile);
					ShellLink->SetPath(AppPath);
					ShellLink->SetArguments(TEXT("-installed"));
					ShellLink->SetDescription(TEXT("Play"));
					GFileManager->MakeDirectory(*(PlayTasks + TEXT("\\0")), TRUE);
					PersistFile->Save(*(PlayTasks + TEXT("\\0\\Play.lnk")), TRUE);

					ShellLink->SetArguments(TEXT("-uninstallge -installed"));
					ShellLink->SetDescription(TEXT("Uninstall from Game Explorer"));
					GFileManager->MakeDirectory(*(PlayTasks + TEXT("\\4")), TRUE);
					PersistFile->Save(*(PlayTasks + TEXT("\\4\\Uninstall.lnk")), TRUE);
					PersistFile->Release();
					ShellLink->Release();
				}

				IUniformResourceLocatorW* UrlLink = NULL;
				CoCreateInstance(CLSID_InternetShortcut, NULL, CLSCTX_INPROC_SERVER, IID_IUniformResourceLocatorW, (void**) &UrlLink);
				if (UrlLink)
				{
					PersistFile = NULL;
					UrlLink->QueryInterface(IID_IPersistFile, (void**) &PersistFile);
					UrlLink->SetURL(TEXT("http://www.huxley.co.kr/"), 0);
					GFileManager->MakeDirectory(*(SupportTasks + TEXT("\\0")), TRUE);
					if (PersistFile)
					{
						PersistFile->Save(*(SupportTasks + TEXT("\\0\\Huxley.url")), TRUE);
						PersistFile->Release();
					}
					UrlLink->Release();
				}
			}
			else
			{
				hr = AddHr;
			}
			appMsgf(AMT_OK, TEXT("GameExplorer installation was %s, quitting now."), SUCCEEDED(hr) ? TEXT("successful") : TEXT("a failure"));
			SysFreeString(BaseDirBSTR);
		}
		else
		{
			appMsgf(AMT_OK, TEXT("GameExplorer installation failed because you don't have access (check parental control levels and that you are running XP). You should not need Admin access"));
		}
		exit(1);
	}

	if (ParseParam( appCmdLine(), TEXT("uninstallge")))
	{
		if (GameExp)
		{
			const UBOOL bFailed = FAILED(GameExp->RemoveGame(GameInstanceGUID));
			appMsgf(AMT_OK, TEXT("GameExplorer uninstallation was %s, quitting now."), bFailed ? TEXT("a failure") : TEXT("successful"));
		}
		else
		{
			appMsgf(AMT_OK, TEXT("GameExplorer uninstallation failed because you are probably not running Vista."));
		}
		exit(1);
	}

	SysFreeString(AppPathBSTR);
	CoUninitialize();

	// if we don't have access, we must quit ASAP after showing a message
	if (!bHasAccess)
	{
		appMsgf(AMT_OK, *LocalizeError(TEXT("Error_ParentalControls"), TEXT("Launch")));
		exit(1);
	}

	return TRUE;
}

// fwd decl
void InitSHAHashes();

/**
* Called during appInit() after cmd line setup
*/
void appPlatformPreInit()
{
	// Check Windows version.
	OSVERSIONINFO Version;
	Version.dwOSVersionInfoSize = sizeof(OSVERSIONINFO);
	GetVersionEx(&Version);
	GUnicodeOS = Version.dwPlatformId==VER_PLATFORM_WIN32_NT;

	DefaultPureCallHandler = _set_purecall_handler( PureCallHandler );

	// initialize the file SHA hash mapping
	InitSHAHashes();
}

/** PORT3240: retail 0x1239AA44, set by appPlatformInit */
DWORD GTotalPhysicalMemory = 0;

void appPlatformInit()
{
	// Randomize.
    if( GIsBenchmarking )
	{
		appCrtSRand( 0 );
	}
    else
	{
		// PORT3240: retail 0x1097EB19 calls _time64 (VS2005 64-bit time_t); we build with _USE_32BIT_TIME_T
		appCrtSRand( (unsigned)_time64( NULL ) );
	}

	// Set granularity of sleep and such to 1 ms.
	timeBeginPeriod( 1 );

	// Identity.
	debugf( NAME_Init, TEXT("Computer: %s"), appComputerName() );
	debugf( NAME_Init, TEXT("User: %s"), appUserName() );

	// Get CPU info.
	SYSTEM_INFO SI;
	GetSystemInfo(&SI);
	debugf( NAME_Init, TEXT("CPU Page size=%i, Processors=%i"), SI.dwPageSize, SI.dwNumberOfProcessors );
	GNumHardwareThreads = SI.dwNumberOfProcessors;

	// PORT3240: retail appPlatformInit (0x1097EB00) has no CPUID / SSE check and no "CPU Detected" line.

	// Timer resolution.
	debugf( NAME_Init, TEXT("High frequency timer resolution =%f MHz"), 0.000001 / GSecondsPerCycle );

	// Get memory.
	MEMORYSTATUS M;
	GlobalMemoryStatus(&M);
	debugf( NAME_Init, TEXT("Memory total: Phys=%iK Pagef=%iK Virt=%iK"), M.dwTotalPhys/1024, M.dwTotalPageFile/1024, M.dwTotalVirtual/1024 );

	// PORT3240: retail 0x1097ECC2 keeps the physical memory size (read by the memory stat gatherer 0x10F9FEC0); no stat manager hook.
	GTotalPhysicalMemory = M.dwTotalPhys;

	// PORT3240: retail 0x1097ECCC tail-calls the Game Explorer handler (HandleGameExplorerIntegration, retail 0x1097E3A0); the
	// result is ignored (every failure path exits the process inside it).
	extern UBOOL HandleGameExplorerIntegration();
	HandleGameExplorerIntegration();
}

/**
 * PORT3240: retail FEngineLoop::PreInit (0x10910350) has no platform post-init step: no startup window, no window class
 * registration (UWindowsClient::Init 0x109378E0 registers it) and no early Launch.int load. Kept only as an empty hook
 * because Launch still calls it.
 */
void appPlatformPostInit()
{
}

/**
 *	Pumps Windows messages.
 */
void appWinPumpMessages()
{
	MSG Msg;
	while ( PeekMessage(&Msg,NULL,0,0,PM_REMOVE) )
	{		
		PROFILER_CUSTOM( FProfilerBlock b( TRUE, TEXT("MSG: %i, WParam: 0x%X, LParam: 0x%X"), Msg.message, Msg.wParam, Msg.lParam ) );
		if ( Msg.message == WM_KEYUP && Msg.wParam == VK_RETURN )
		{
		//	DebugBreak();
		//	return;
		}
#if WITH_PANORAMA
		extern UBOOL appPanoramaInputTranslateMessage(LPMSG);
		// If not handled by Live, handle it ourselves
		if (appPanoramaInputTranslateMessage(&Msg))
		{
			TranslateMessage( &Msg );
			DispatchMessage( &Msg );
		}
#else
		TranslateMessage( &Msg );
		DispatchMessage( &Msg );
#endif
	}
}

/** PORT3240: no startup window in retail (see appPlatformPostInit); nothing to show. */
void appShowGameWindow()
{
}

/*-----------------------------------------------------------------------------
	Stack walking.
-----------------------------------------------------------------------------*/

typedef BOOL  (WINAPI *TFEnumProcesses)( DWORD * lpidProcess, DWORD cb, DWORD * cbNeeded);
typedef BOOL  (WINAPI *TFEnumProcessModules)(HANDLE hProcess, HMODULE *lphModule, DWORD cb, LPDWORD lpcbNeeded);
typedef DWORD (WINAPI *TFGetModuleBaseName)(HANDLE hProcess, HMODULE hModule, LPSTR lpBaseName, DWORD nSize);
typedef DWORD (WINAPI *TFGetModuleFileNameEx)(HANDLE hProcess, HMODULE hModule, LPSTR lpFilename, DWORD nSize);
typedef BOOL  (WINAPI *TFGetModuleInformation)(HANDLE hProcess, HMODULE hModule, LPMODULEINFO lpmodinfo, DWORD cb);

static TFEnumProcesses			FEnumProcesses;
static TFEnumProcessModules		FEnumProcessModules;
static TFGetModuleBaseName		FGetModuleBaseName;
static TFGetModuleFileNameEx	FGetModuleFileNameEx;
static TFGetModuleInformation	FGetModuleInformation;

/**
 * Helper function performing the actual stack walk. This code relies on the symbols being loaded for best results
 * walking the stack albeit at a significant performance penalty.
 *
 * This helper function is designed to be called within a structured exception handler.
 *
 * @param	BackTrace			Array to write backtrace to
 * @param	MaxDepth			Maxium depth to walk - needs to be less than or equal to array size
 * @param	Context				Thread context information
 * @return	EXCEPTION_EXECUTE_HANDLER
 */
static INT CaptureStackTraceHelper( QWORD *BackTrace, DWORD MaxDepth, CONTEXT* Context )
{
	STACKFRAME64		StackFrame64;
	HANDLE				ProcessHandle;
	HANDLE				ThreadHandle;
	unsigned long		LastError;
	UBOOL				bStackWalkSucceeded	= TRUE;
	DWORD				CurrentDepth		= 0;

	__try
	{
		// Get context, process and thread information.
		ProcessHandle	= GetCurrentProcess();
		ThreadHandle	= GetCurrentThread();

		// Zero out stack frame.
		memset( &StackFrame64, 0, sizeof(StackFrame64) );

		// Initialize the STACKFRAME structure.
		StackFrame64.AddrPC.Offset       = Context->Eip;
		StackFrame64.AddrPC.Mode         = AddrModeFlat;
		StackFrame64.AddrStack.Offset    = Context->Esp;
		StackFrame64.AddrStack.Mode      = AddrModeFlat;
		StackFrame64.AddrFrame.Offset    = Context->Ebp;
		StackFrame64.AddrFrame.Mode      = AddrModeFlat;

		// Walk the stack one frame at a time.
		while( bStackWalkSucceeded && (CurrentDepth < MaxDepth) )
		{
			bStackWalkSucceeded = StackWalk64(  IMAGE_FILE_MACHINE_I386, 
												ProcessHandle, 
												ThreadHandle, 
												&StackFrame64,
												Context,
												NULL,
												SymFunctionTableAccess64,
												SymGetModuleBase64,
												NULL );

			BackTrace[CurrentDepth++] = StackFrame64.AddrPC.Offset;

			if( !bStackWalkSucceeded  )
			{
				// StackWalk failed! give up.
				LastError = GetLastError( );
				break;
			}

			if( StackFrame64.AddrFrame.Offset == 0 )
			{
				// This frame offset is not valid.
				break;
			}
		}
		
	} 
	__except ( EXCEPTION_EXECUTE_HANDLER )
	{
		// We need to catch any execptions within this function so they dont get sent to 
		// the engine's error handler, hence causing an infinite loop.
		return EXCEPTION_EXECUTE_HANDLER;
	} 

	// NULL out remaining entries.
	for ( ; CurrentDepth<MaxDepth; CurrentDepth++ )
	{
		BackTrace[CurrentDepth] = NULL;
	}

	return EXCEPTION_EXECUTE_HANDLER;
}

#pragma DISABLE_OPTIMIZATION // Work around "flow in or out of inline asm code suppresses global optimization" warning C4740.

/**
 * Capture a stack backtrace and optionally use the passed in exception pointers.
 *
 * @param	BackTrace			[out] Pointer to array to take backtrace
 * @param	MaxDepth			Entries in BackTrace array
 * @param	Context				Optional thread context information
 */
void appCaptureStackBackTrace( QWORD* BackTrace, DWORD MaxDepth, CONTEXT* Context )
{
	// Make sure we have place to store the information before we go through the process of raising
	// an exception and handling it.
	if( BackTrace == NULL || MaxDepth == 0 )
	{
		return;
	}

	if( Context )
	{
		CaptureStackTraceHelper( BackTrace, MaxDepth, Context );
	}
	else
	{
#ifdef _WIN64
		// Raise an exception so CaptureStackBackTraceHelper has access to context record.
		__try
		{
			RaiseException(	0,			// Application-defined exception code.
							0,			// Zero indicates continuable exception.
							0,			// Number of arguments in args array (ignored if args is NULL)
							NULL );		// Array of arguments
			}
		// Capture the back trace.
		__except( CaptureStackTraceHelper( BackTrace, MaxDepth, GetExceptionInformation()->ContextRecord ) )
		{
		}
#else
		// Use a bit of inline assembly to capture the information relevant to stack walking which is
		// basically EIP and EBP.
		CONTEXT HelperContext;
		memset( &HelperContext, 0, sizeof(CONTEXT) );
		HelperContext.ContextFlags = CONTEXT_FULL;

		// Use a fake function call to pop the return address and retrieve EIP.
		__asm
		{
			call FakeFunctionCall
		FakeFunctionCall: 
			pop eax
			mov HelperContext.Eip, eax
			mov HelperContext.Ebp, ebp
		}

		// Capture the back trace.
		CaptureStackTraceHelper( BackTrace, MaxDepth, &HelperContext );
#endif
	}
}

#pragma ENABLE_OPTIMIZATION

/**
 * Walks the stack and appends the human readable string to the passed in one.
 * @warning: The code assumes that HumanReadableString is large enough to contain the information.
 *
 * @param	HumanReadableString	String to concatenate information with
 * @param	HumanReadableStringSize size of string in characters
 * @param	IgnoreCount			Number of stack entries to ignore (some are guaranteed to be in the stack walking code)
 * @param	Context				Optional thread context information
 */ 
void appStackWalkAndDump( ANSICHAR* HumanReadableString, SIZE_T HumanReadableStringSize, INT IgnoreCount, CONTEXT* Context )
{	
	// Initialize stack walking... loads up symbol information.
	appInitStackWalking();

	// Temporary memory holding the stack trace.
	#define MAX_DEPTH 100
	DWORD64 StackTrace[MAX_DEPTH];
	memset( StackTrace, 0, sizeof(StackTrace) );

	// Capture stack backtrace.
	appCaptureStackBackTrace( StackTrace, MAX_DEPTH, Context );

	// Skip the first two entries as they are inside the stack walking code.
	INT CurrentDepth = IgnoreCount;
	while( StackTrace[CurrentDepth] )
	{
		appProgramCounterToHumanReadableString( StackTrace[CurrentDepth], HumanReadableString, HumanReadableStringSize );
		appStrcatANSI( HumanReadableString, HumanReadableStringSize, "\r\n" );
		CurrentDepth++;
	}
}


/** 
 * Dump current function call stack to log file.
 */
void appDumpCallStackToLog(INT IgnoreCount/* =2 */)
{
	// Initialize stack walking... loads up symbol information.
	appInitStackWalking();

	// Capture C++ callstack
	#define MAX_DEPTH 100
	QWORD FullBackTrace[MAX_DEPTH];
	memset( FullBackTrace, 0, sizeof(FullBackTrace) );
	appCaptureStackBackTrace( FullBackTrace, MAX_DEPTH );
	FString CallStackString;

	// Iterate over all addresses in the callstack to look up symbol name. Skipping IgnoreCount first entries.
	for( INT AddressIndex=IgnoreCount; AddressIndex<ARRAY_COUNT(FullBackTrace) && FullBackTrace[AddressIndex]; AddressIndex++ )
	{
		ANSICHAR AddressInformation[512];
		AddressInformation[0] = 0;
		appProgramCounterToHumanReadableString( FullBackTrace[AddressIndex], AddressInformation, ARRAY_COUNT(AddressInformation)-1, VF_DISPLAY_FILENAME );
		CallStackString = CallStackString + TEXT("\t") + FString(AddressInformation) + TEXT("\r\n");
	}

	// Finally log callstack
	debugf(TEXT("%s \r\n\r\n"),*CallStackString);
}


/**
 * Converts the passed in program counter address to a human readable string and appends it to the passed in one.
 * @warning: The code assumes that HumanReadableString is large enough to contain the information.
 *
 * @param	ProgramCounter			Address to look symbol information up for
 * @param	HumanReadableString		String to concatenate information with
 * @param	HumanReadableStringSize size of string in characters
 * @param	VerbosityFlags			Bit field of requested data for output.
 */ 
void appProgramCounterToHumanReadableString( QWORD ProgramCounter, ANSICHAR* HumanReadableString, SIZE_T HumanReadableStringSize, EVerbosityFlags VerbosityFlags )
{
	ANSICHAR			SymbolBuffer[sizeof(IMAGEHLP_SYMBOL64) + 512];
	PIMAGEHLP_SYMBOL64	Symbol;
	DWORD				SymbolDisplacement		= 0;
	DWORD64				SymbolDisplacement64	= 0;
	DWORD				LastError;
	
	HANDLE				ProcessHandle = GetCurrentProcess();

	// Initialize stack walking as it loads up symbol information which we require.
	appInitStackWalking();

	// Initialize symbol.
	Symbol					= (PIMAGEHLP_SYMBOL64) SymbolBuffer;
	Symbol->SizeOfStruct	= sizeof(SymbolBuffer);
	Symbol->MaxNameLength	= 512;

	// Get symbol from address.
	if( SymGetSymFromAddr64( ProcessHandle, ProgramCounter, &SymbolDisplacement64, Symbol ) )
	{
		ANSICHAR			FunctionName[MAX_SPRINTF];

		// Skip any funky chars in the beginning of a function name.
		INT Offset = 0;
		while( Symbol->Name[Offset] < 32 || Symbol->Name[Offset] > 127 )
		{
			Offset++;
		}

		// Write out function name if there is sufficient space.
		appSprintfANSI( FunctionName,  ("%s() "), (const ANSICHAR*)(Symbol->Name + Offset) );
		appStrcatANSI( HumanReadableString, HumanReadableStringSize, FunctionName );
	}
	else
	{
		// No symbol found for this address.
		LastError = GetLastError( );
	}

	if( VerbosityFlags & VF_DISPLAY_FILENAME )
	{
		IMAGEHLP_LINE64		ImageHelpLine;
		ANSICHAR			FileNameLine[MAX_SPRINTF];

		// Get Line from address
		ImageHelpLine.SizeOfStruct = sizeof( ImageHelpLine );
		if( SymGetLineFromAddr64( ProcessHandle, ProgramCounter, &SymbolDisplacement, &ImageHelpLine) )
		{
			appSprintfANSI( FileNameLine, ("0x%-8x + %d bytes [File=%s line=%d] "), (DWORD) ProgramCounter, SymbolDisplacement, (const ANSICHAR*)(ImageHelpLine.FileName), ImageHelpLine.LineNumber );
		}
		else    
		{
			// No line number found.  Print out the logical address instead.
			appSprintfANSI( FileNameLine, "Address = 0x%-8x (filename not found) ", (DWORD) ProgramCounter );
		}
		appStrcatANSI( HumanReadableString, HumanReadableStringSize, FileNameLine );
	}

	if( VerbosityFlags & VF_DISPLAY_MODULE )
	{
		IMAGEHLP_MODULE64	ImageHelpModule;
		ANSICHAR			ModuleName[MAX_SPRINTF];

		// Get module information from address.
		ImageHelpModule.SizeOfStruct = sizeof( ImageHelpModule );
		if( SymGetModuleInfo64( ProcessHandle, ProgramCounter, &ImageHelpModule) )
		{
			// Write out Module information if there is sufficient space.
			appSprintfANSI( ModuleName, "[in %s]", (const ANSICHAR*)(ImageHelpModule.ImageName) );
			appStrcatANSI( HumanReadableString, HumanReadableStringSize, ModuleName );
		}
		else
		{
			LastError = GetLastError( );
		}
	}
}

/**
 * Converts the passed in program counter address to a symbol info struct, filling in module and filename, line number and displacement.
 * @warning: The code assumes that the destination strings are big enough
 *
 * @param	ProgramCounter			Address to look symbol information up for
 * @return	symbol information associated with program counter
 */
FProgramCounterSymbolInfo appProgramCounterToSymbolInfo( QWORD ProgramCounter )
{
	// Create zeroed out return value.
	FProgramCounterSymbolInfo	SymbolInfo;
	appMemzero( &SymbolInfo, sizeof(SymbolInfo) );

	ANSICHAR			SymbolBuffer[sizeof(IMAGEHLP_SYMBOL64) + 512];
	PIMAGEHLP_SYMBOL64	Symbol;
	DWORD				SymbolDisplacement		= 0;
	DWORD64				SymbolDisplacement64	= 0;
	DWORD				LastError;
	
	HANDLE				ProcessHandle = GetCurrentProcess();

	// Initialize stack walking as it loads up symbol information which we require.
	appInitStackWalking();

	// Initialize symbol.
	Symbol					= (PIMAGEHLP_SYMBOL64) SymbolBuffer;
	Symbol->SizeOfStruct	= sizeof(SymbolBuffer);
	Symbol->MaxNameLength	= 512;

	// Get symbol from address.
	if( SymGetSymFromAddr64( ProcessHandle, ProgramCounter, &SymbolDisplacement64, Symbol ) )
	{
		// Skip any funky chars in the beginning of a function name.
		INT Offset = 0;
		while( Symbol->Name[Offset] < 32 || Symbol->Name[Offset] > 127 )
		{
			Offset++;
		}

		// Write out function name.
		appStrcpyANSI( SymbolInfo.FunctionName, Symbol->Name + Offset );
	}
	else
	{
		// No symbol found for this address.
		LastError = GetLastError( );
	}

	// Get Line from address
	IMAGEHLP_LINE64	ImageHelpLine;
	ImageHelpLine.SizeOfStruct = sizeof( ImageHelpLine );
	if( SymGetLineFromAddr64( ProcessHandle, ProgramCounter, &SymbolDisplacement, &ImageHelpLine) )
	{
		appStrcpyANSI( SymbolInfo.Filename, ImageHelpLine.FileName );
		SymbolInfo.LineNumber			= ImageHelpLine.LineNumber;
		SymbolInfo.SymbolDisplacement	= SymbolDisplacement;
	}
	else    
	{
		// No line number found.
		appStrcatANSI( SymbolInfo.Filename, "Unknown" );
		SymbolInfo.LineNumber			= 0;
		SymbolDisplacement				= 0;
	}

	// Get module information from address.
	IMAGEHLP_MODULE64 ImageHelpModule;
	ImageHelpModule.SizeOfStruct = sizeof( ImageHelpModule );
	if( SymGetModuleInfo64( ProcessHandle, ProgramCounter, &ImageHelpModule) )
	{
		// Write out Module information.
		appStrcpyANSI( SymbolInfo.ModuleName, ImageHelpModule.ImageName );
	}
	else
	{
		LastError = GetLastError( );
	}

	return SymbolInfo;
}


#pragma warning(disable:4191) //@todo: figure out why this is needed

/**
 * Loads modules for current process.
 */ 
static void LoadProcessModules()
{
	INT			ErrorCode = 0;	
	HANDLE		ProcessHandle = GetCurrentProcess(); 
	const INT	MAX_MOD_HANDLES = 1024;
	HMODULE		ModuleHandleArray[MAX_MOD_HANDLES];
	HMODULE*	ModuleHandlePointer = ModuleHandleArray;
	DWORD		BytesRequired;
	MODULEINFO	ModuleInfo;

	// Enumerate process modules.
	UBOOL bEnumProcessModulesSucceeded = FEnumProcessModules( ProcessHandle, ModuleHandleArray, sizeof(ModuleHandleArray), &BytesRequired );
	if( !bEnumProcessModulesSucceeded )
	{
		ErrorCode = GetLastError();
		return;
	}

	// Static array isn't sufficient so we dynamically allocate one.
	UBOOL bNeedToFreeModuleHandlePointer = FALSE;
	if( BytesRequired > sizeof( ModuleHandleArray ) )
	{
		// Keep track of the fact that we need to free it again.
		bNeedToFreeModuleHandlePointer = TRUE;
		ModuleHandlePointer = (HMODULE*) appMalloc( BytesRequired );
		FEnumProcessModules( ProcessHandle, ModuleHandlePointer, sizeof(ModuleHandleArray), &BytesRequired );
	}

	// Find out how many modules we need to load modules for.
	INT	ModuleCount = BytesRequired / sizeof( HMODULE );

	// Load the modules.
	for( INT ModuleIndex=0; ModuleIndex<ModuleCount; ModuleIndex++ )
	{
		ANSICHAR ModuleName[1024];
		ANSICHAR ImageName[1024];
		FGetModuleInformation( ProcessHandle, ModuleHandleArray[ModuleIndex], &ModuleInfo,sizeof( ModuleInfo ) );
		FGetModuleFileNameEx( ProcessHandle, ModuleHandleArray[ModuleIndex], ImageName, 1024 );
		FGetModuleBaseName( ProcessHandle, ModuleHandleArray[ModuleIndex], ModuleName, 1024 );

		// Load module.
		if( !SymLoadModule64( ProcessHandle, ModuleHandleArray[ModuleIndex], ImageName, ModuleName, (DWORD64) ModuleInfo.lpBaseOfDll, (DWORD) ModuleInfo.SizeOfImage ) )
		{
			ErrorCode = GetLastError();
		}
	} 

	// Free the module handle pointer allocated in case the static array was insufficient.
	if( bNeedToFreeModuleHandlePointer )
	{
		appFree( ModuleHandlePointer );
	}
}

/**
 * Initializes the symbol engine if needed.
 */ 
UBOOL appInitStackWalking()
{
	static UBOOL SymEngInitialized = FALSE;
	
	// Only initialize once.
	if( !SymEngInitialized )
	{
		void* DllHandle = appGetDllHandle( TEXT("PSAPI.DLL") );
		if( DllHandle == NULL )
		{
			return FALSE;
		}

		// Load dynamically linked PSAPI routines.
		FEnumProcesses			= (TFEnumProcesses)			appGetDllExport( DllHandle,TEXT("EnumProcesses"));
		FEnumProcessModules		= (TFEnumProcessModules)	appGetDllExport( DllHandle,TEXT("EnumProcessModules"));
		FGetModuleFileNameEx	= (TFGetModuleFileNameEx)	appGetDllExport( DllHandle,TEXT("GetModuleFileNameExA"));
		FGetModuleBaseName		= (TFGetModuleBaseName)		appGetDllExport( DllHandle,TEXT("GetModuleBaseNameA"));
		FGetModuleInformation	= (TFGetModuleInformation)	appGetDllExport( DllHandle,TEXT("GetModuleInformation"));

		// Abort if we can't look up the functions.
		if( !FEnumProcesses || !FEnumProcessModules || !FGetModuleFileNameEx || !FGetModuleBaseName || !FGetModuleInformation )
		{
			return FALSE;
		}

		// Set up the symbol engine.
		DWORD SymOpts = SymGetOptions();
		SymOpts |= SYMOPT_LOAD_LINES ;
		SymOpts |= SYMOPT_DEBUG;
		SymSetOptions ( SymOpts );

		// Initialize the symbol engine.
#ifdef _DEBUG
#if WITH_PANORAMA
		SymInitialize ( GetCurrentProcess(), "Lib/Debug-G4WLive", TRUE );
#else
		SymInitialize ( GetCurrentProcess(), "Lib/Debug", TRUE );
#endif
#elif FINAL_RELEASE
		SymInitialize ( GetCurrentProcess(), "Lib/ReleaseLTCG", TRUE );
#elif WITH_PANORAMA
		SymInitialize ( GetCurrentProcess(), "Lib/Release-G4WLive", TRUE );
#else
		SymInitialize ( GetCurrentProcess(), "Lib/Release", TRUE );
#endif
		LoadProcessModules();

		SymEngInitialized = TRUE;
	}
	return SymEngInitialized;
}

/** Returns the language setting that is configured for the platform */
FString appGetLanguageExt(void)
{
	FString Temp;
	GConfig->GetString( TEXT("Engine.Engine"), TEXT("Language"), Temp, GEngineIni );
	if (Temp.Len() == 0)
	{
		Temp = TEXT("INT");
	}
	return Temp;
}


/*-----------------------------------------------------------------------------
	SHA-1 functions.
-----------------------------------------------------------------------------*/

/** Global map of filename to hash value */
TMap<FString, BYTE*> GSHAHashMap;

/**
* Get the hash values out of the executable hash section
*
* NOTE: hash keys are stored in the executable, you will need to put a line like the
*		 following into your PCLaunch.rc settings:
*			ID_HASHFILE RCDATA "..\\..\\..\\..\\GameName\\Build\\Hashes.sha"
*
*		 Then, use the -sha option to the cooker (must be from commandline, not
*       frontend) to generate the hashes for .ini, loc, startup packages, and .usf shader files
*
*		 You probably will want to make and checkin an empty file called Hashses.sha
*		 into your source control to avoid linker warnings. Then for testing or final
*		 final build ONLY, use the -sha command and relink your executable to put the
*		 hashes for the current files into the executable.
*/
void InitSHAHashes()
{
#if WITH_SHA_VALIDATE_ENABLED
	DWORD SectionSize = 0;
	void* SectionData = NULL;
	// find the resource for the file hash in the exe by ID
	HRSRC HashFileFindResH = FindResource(NULL,MAKEINTRESOURCE(ID_HASHFILE),RT_RCDATA);
	if( !HashFileFindResH )
	{
		appGetLastError();
	}
	else
	{
		// load it
		HGLOBAL HashFileLoadResH = LoadResource(NULL,HashFileFindResH);
		if( !HashFileLoadResH )
		{
			appGetLastError();
		}
		else
		{
			// get size
			SectionSize = SizeofResource(NULL,HashFileFindResH);
			// get the data. no need to unlock it
			SectionData = (BYTE*)LockResource(HashFileLoadResH);
		}
	}

	// look for the hash section
	if( SectionData )
	{
		// if it exists, parse it
		DWORD Offset = 0;
		while (Offset < SectionSize)
		{
			// format is null terminated string followed by hash
			ANSICHAR* Filename = (ANSICHAR*)SectionData + Offset;

			// make sure it's not an empty string (this could happen with an empty hash file)
			if (Filename[0])
			{
				// skip over the file
				Offset += strlen(Filename) + 1;

				// offset now points to the hash data, so save a pointer to it
				GSHAHashMap.Set(ANSI_TO_TCHAR(Filename), (BYTE*)SectionData + Offset);

				// move the offset over the hash (always 20 bytes)
				Offset += 20;
			}
		}
		// we should be exactly at the end
		check(Offset == SectionSize);
	}
#endif
}

/**
 * Gets the stored SHA hash from the platform, if it exists. This function
 * must be able to be called from any thread.
 *
 * @param Pathname Pathname to the file to get the SHA for
 * @param Hash 20 byte array that receives the hash
 *
 * @return TRUE if the hash was found, FALSE otherwise
 */
UBOOL appGetFileSHAHash(const TCHAR* Pathname, BYTE Hash[20])
{
	// look for this file in the hash
	// only the filename is used not the path
	BYTE** HashData = GSHAHashMap.Find( FFilename(Pathname).GetCleanFilename().ToLower() );
	// did we find it?
	if (HashData)
	{
		// return it
		appMemcpy(Hash, *HashData, 20);
	}
	// return TRUE if we found the hash
	return HashData != NULL;
}

/**
 * Callback that is called if the asynchronous SHA verification fails
 * This will be called from a pooled thread.
 *
 * @param FailedPathname Pathname of file that failed to verify
 * @param bFailedDueToMissingHash TRUE if the reason for the failure was that the hash was missing, and that was set as being an error condition
 */
void appOnFailSHAVerification(const TCHAR* FailedPathname, UBOOL bFailedDueToMissingHash)
{
	// PORT3240: retail 0x1097ECD0: Errors.SHAFail (Launch) with %p replaced by the pathname is shown in a message box (the
	// built-in text when the localization is missing), then appRequestExit(TRUE); no appErrorf, no debugf variant
	FString SHAFailFormat = Localize(TEXT("Errors"), TEXT("SHAFail"), TEXT("Launch"));
	if (SHAFailFormat.Len() < 2)
	{
		appMsgf(AMT_OK, TEXT("SHA Verification failed for '%s'. Reason: %s"),
			FailedPathname ? FailedPathname : TEXT("Unknown file"),
			bFailedDueToMissingHash ? TEXT("Missing hash") : TEXT("Bad hash"));
	}
	else
	{
		SHAFailFormat = SHAFailFormat.Replace(TEXT("%p"), FailedPathname);
		appMsgf(AMT_OK, *SHAFailFormat);
	}
	appRequestExit(TRUE);
}

/*----------------------------------------------------------------------------
	Misc functions.
----------------------------------------------------------------------------*/

/**
 * Helper global variables, used in MessageBoxDlgProc for set message text.
 */
static TCHAR* GMessageBoxText = NULL;
static TCHAR* GMessageBoxCaption = NULL;
/**
 * Used by MessageBoxDlgProc to indicate whether a 'Cancel' button is present and
 * thus 'Esc should be accepted as a hotkey.
 */
static UBOOL GCancelButtonEnabled = FALSE;

/**
 * Displays extended message box allowing for YesAll/NoAll
 * @return 3 - YesAll, 4 - NoAll, -1 for Fail
 */
int MessageBoxExt( EAppMsgType MsgType, HWND HandleWnd, const TCHAR* Text, const TCHAR* Caption )
{
	GMessageBoxText = (TCHAR *) Text;
	GMessageBoxCaption = (TCHAR *) Caption;

	if( MsgType == AMT_YesNoYesAllNoAll )
	{
		GCancelButtonEnabled = FALSE;
		return DialogBox( GetModuleHandle(NULL), MAKEINTRESOURCE(IDD_YESNO2ALL), HandleWnd, MessageBoxDlgProc );
	}
	else if( MsgType == AMT_YesNoYesAllNoAllCancel )
	{
		GCancelButtonEnabled = TRUE;
		return DialogBox( GetModuleHandle(NULL), MAKEINTRESOURCE(IDD_YESNO2ALLCANCEL), HandleWnd, MessageBoxDlgProc );
	}

	return -1;
}


/**
 * Calculates button position and size, localize button text.
 * @param HandleWnd handle to dialog window
 * @param Text button text to localize
 * @param DlgItemId dialog item id
 * @param PositionX current button position (x coord)
 * @param PositionY current button position (y coord)
 * @return TRUE if succeeded
 */
static UBOOL SetDlgItem( HWND HandleWnd, const TCHAR* Text, INT DlgItemId, INT* PositionX, INT* PositionY )
{
	SIZE SizeButton;
		
	HDC DC = CreateCompatibleDC( NULL );
	GetTextExtentPoint32( DC, Text, wcslen(Text), &SizeButton );
	DeleteDC(DC);
	DC = NULL;

	SizeButton.cx += 14;
	SizeButton.cy += 8;

	HWND Handle = GetDlgItem( HandleWnd, DlgItemId );
	if( Handle )
	{
		*PositionX -= ( SizeButton.cx + 5 );
		SetWindowPos( Handle, HWND_TOP, *PositionX, *PositionY - SizeButton.cy, SizeButton.cx, SizeButton.cy, 0 );
		SetDlgItemText( HandleWnd, DlgItemId, Text );
		
		return TRUE;
	}

	return FALSE;
}

/**
 * Callback for MessageBoxExt dialog (allowing for Yes to all / No to all )
 * @return		One of ART_Yes, ART_Yesall, ART_No, ART_NoAll, ART_Cancel.
 */
BOOL CALLBACK MessageBoxDlgProc( HWND HandleWnd, UINT Message, WPARAM WParam, LPARAM LParam )
{
    switch(Message)
    {
        case WM_INITDIALOG:
			{
				// Sets most bottom and most right position to begin button placement
				RECT Rect;
				POINT Point;
				
				GetWindowRect( HandleWnd, &Rect );
				Point.x = Rect.right;
				Point.y = Rect.bottom;
				ScreenToClient( HandleWnd, &Point );
				
				INT PositionX = Point.x - 8;
				INT PositionY = Point.y - 10;

				// Localize dialog buttons, sets position and size.
				FString CancelString;
				FString NoToAllString;
				FString NoString;
				FString YesToAllString;
				FString YesString;

				// The Localize* functions will return the Key if a dialog is presented before the config system is initialized.
				// Instead, we use hard-coded strings if config is not yet initialized.
				if( !GIsStarted || !GConfig || !GSys )
				{
					CancelString = TEXT("Cancel");
					NoToAllString = TEXT("No to All");
					NoString = TEXT("No");
					YesToAllString = TEXT("Yes to All");
					YesString = TEXT("Yes");
				}
				else
				{
					CancelString = LocalizeUnrealEd("Cancel");
					NoToAllString = LocalizeUnrealEd("NoToAll");
					NoString = LocalizeUnrealEd("No");
					YesToAllString = LocalizeUnrealEd("YesToAll");
					YesString = LocalizeUnrealEd("Yes");
				}
				SetDlgItem( HandleWnd, *CancelString, IDC_CANCEL, &PositionX, &PositionY );
				SetDlgItem( HandleWnd, *NoToAllString, IDC_NOTOALL, &PositionX, &PositionY );
				SetDlgItem( HandleWnd, *NoString, IDC_NO_B, &PositionX, &PositionY );
				SetDlgItem( HandleWnd, *YesToAllString, IDC_YESTOALL, &PositionX, &PositionY );
				SetDlgItem( HandleWnd, *YesString, IDC_YES, &PositionX, &PositionY );

				SetDlgItemText( HandleWnd, IDC_MESSAGE, GMessageBoxText );
				SetWindowText( HandleWnd, GMessageBoxCaption );

				// If parent window exist, get it handle and make it foreground.
				HWND ParentWindow = GetTopWindow( HandleWnd );
				if( ParentWindow )
				{
					SetWindowPos( ParentWindow, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE );
				}

				SetForegroundWindow( HandleWnd );
				SetWindowPos( HandleWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE );

				RegisterHotKey( HandleWnd, HOTKEY_YES, 0, 'Y' );
				RegisterHotKey( HandleWnd, HOTKEY_NO, 0, 'N' );
				if ( GCancelButtonEnabled )
				{
					RegisterHotKey( HandleWnd, HOTKEY_CANCEL, 0, VK_ESCAPE );
				}

				// Windows are foreground, make them not top most.
				SetWindowPos( HandleWnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE );
				if( ParentWindow )
				{
					SetWindowPos( ParentWindow, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE );
				}

				return TRUE;
			}
		case WM_DESTROY:
			{
				UnregisterHotKey( HandleWnd, HOTKEY_YES );
				UnregisterHotKey( HandleWnd, HOTKEY_NO );
				if ( GCancelButtonEnabled )
				{
					UnregisterHotKey( HandleWnd, HOTKEY_CANCEL );
				}
				return TRUE;
			}
		case WM_COMMAND:
            switch( LOWORD( WParam ) )
            {
                case IDC_YES:
                    EndDialog( HandleWnd, ART_Yes );
					break;
                case IDC_YESTOALL:
                    EndDialog( HandleWnd, ART_YesAll );
					break;
				case IDC_NO_B:
                    EndDialog( HandleWnd, ART_No );
					break;
				case IDC_NOTOALL:
                    EndDialog( HandleWnd, ART_NoAll );
					break;
				case IDC_CANCEL:
					if ( GCancelButtonEnabled )
					{
						EndDialog( HandleWnd, ART_Cancel );
					}
					break;
            }
			break;
		case WM_HOTKEY:
			switch( WParam )
			{
			case HOTKEY_YES:
				EndDialog( HandleWnd, ART_Yes );
				break;
			case HOTKEY_NO:
				EndDialog( HandleWnd, ART_No );
				break;
			case HOTKEY_CANCEL:
				if ( GCancelButtonEnabled )
				{
					EndDialog( HandleWnd, ART_Cancel );
				}
				break;
			}
			break;
        default:
            return FALSE;
    }
    return TRUE;
}


/** 
 * This will update the passed in FMemoryChartEntry with the platform specific data
 *
 * @param FMemoryChartEntry the struct to fill in
 **/
void appUpdateMemoryChartStats( struct FMemoryChartEntry& MemoryEntry )
{
	//@todo fill in these values

	// set the memory chart data
	MemoryEntry.GPUMemUsed = 0;

	MemoryEntry.NumAllocations = 0;
	MemoryEntry.AllocationOverhead = 0;
	MemoryEntry.AllignmentWaste = 0;
}

FCompatibilityLevelInfo GCompatibilityLevelInfo;	// retail g_CompatibilityLevelInfo

/**
 * Get the compatibility level info for the app (retail 0x1097B470: a thin wrapper of GetCompatibilityLevelWindows 0x1195AAD0).
 */
FCompatibilityLevelInfo appGetCompatibilityLevel()
{
	// the function lives in WinDrv (CompatibilityEvaluator.cpp); the retail exe is one image, so does our static link
	extern void GetCompatibilityLevelWindows( FCompatibilityLevelInfo* Info );

	FCompatibilityLevelInfo Info;
	GetCompatibilityLevelWindows( &Info );
	return Info;
}

/**
 * Set compatibility level for the app.
 * 
 * @param	level		from 1..5
 * 
 * @return	UBOOL		TRUE if setting was successful
 */
UBOOL appSetCompatibilityLevel(UINT level)
{
	// extern the function in from WinDrv. Shady, but better than calling a WinDrv function directly from where we shouldn't.
	//extern UBOOL SetCompatibilityLevelWindows(UINT level);

	//return SetCompatibilityLevelWindows(level);
	return TRUE;
}



/*-----------------------------------------------------------------------------
	PORT3240: CRT rand shared with SpeedTreeRT.dll (see appCrtRand in UnVcWin32.h).
-----------------------------------------------------------------------------*/

typedef int (__cdecl *FPort3240CrtRand)(void);
typedef void (__cdecl *FPort3240CrtSRand)(unsigned int);

static FPort3240CrtRand GPort3240RealRand = NULL;
static FPort3240CrtSRand GPort3240RealSRand = NULL;
#if PORT3240_TESTHOOKS
#if PORT3240_TESTHOOKS
INT GPort3240ScriptRand = 0;
#endif
#endif

#if PORT3240_TESTHOOKS
/*
 * Rand trace (autotest A/B only, env HUXLEY_AUTOTEST_RANDTRACE=<file>): the same lines the retail harness writes - every
 * main-thread srand with its seed, caller and the rand() calls since the previous one, and every script Rand/FRand with its
 * index since the last srand. SpeedTreeRT.dll's own MSVCR80 rand/srand imports are redirected here so its calls are counted.
 */
static FILE* GPort3240RandTrace = NULL;
static DWORD GPort3240RandThread = 0;
static DWORD GPort3240RandSinceSeed = 0;
static DWORD GPort3240SRandCount = 0;
static DWORD GPort3240RandCallerAddr[512];
static DWORD GPort3240RandCallerCount[512];
static INT GPort3240RandCallerNum = 0;

static void __cdecl Port3240TraceSRand( unsigned int Seed, DWORD Caller )
{
	if( GPort3240RandTrace && GetCurrentThreadId() == GPort3240RandThread )
	{
		fprintf( GPort3240RandTrace, "srand #%u seed=%u caller=%08X rands_since_last=%u callers:", ++GPort3240SRandCount, Seed, Caller, GPort3240RandSinceSeed );
		for( INT i = 0; i < GPort3240RandCallerNum; i++ )
		{
			fprintf( GPort3240RandTrace, " %08X:%u", GPort3240RandCallerAddr[i], GPort3240RandCallerCount[i] );
		}
		fprintf( GPort3240RandTrace, "\n" );
		fflush( GPort3240RandTrace );
		GPort3240RandSinceSeed = 0;
		GPort3240RandCallerNum = 0;
	}
	GPort3240RealSRand( Seed );
}

static int Port3240TraceRand( DWORD Caller )
{
	const int R = GPort3240RealRand();
	if( GPort3240RandTrace && GetCurrentThreadId() == GPort3240RandThread )
	{
		++GPort3240RandSinceSeed;
		INT i = 0;
		while( i < GPort3240RandCallerNum && GPort3240RandCallerAddr[i] != Caller ) { i++; }
		if( i < GPort3240RandCallerNum ) { GPort3240RandCallerCount[i]++; }
		else if( GPort3240RandCallerNum < 512 ) { GPort3240RandCallerAddr[i] = Caller; GPort3240RandCallerCount[i] = 1; GPort3240RandCallerNum++; }
		if( !GPort3240ScriptRand && GPort3240RandSinceSeed <= 20000 )
		{
			fprintf( GPort3240RandTrace, "rand idx=%u raw=%d caller=%08X\n", GPort3240RandSinceSeed, R, Caller );
		}
		if( GPort3240ScriptRand )
		{
			fprintf( GPort3240RandTrace, "scriptrand idx=%u since srand #%u raw=%d caller=%08X\n", GPort3240RandSinceSeed, GPort3240SRandCount, R, Caller );
			fflush( GPort3240RandTrace );
		}
	}
	return R;
}

static int __cdecl Port3240DllRand( void ) { return Port3240TraceRand( (DWORD)(PTRINT)_ReturnAddress() ); }
static void __cdecl Port3240DllSRand( unsigned int Seed ) { Port3240TraceSRand( Seed, (DWORD)(PTRINT)_ReturnAddress() ); }

static void Port3240PatchModuleImport( HMODULE Module, const char* Dll, const char* Function, void* Replacement )
{
	BYTE* Base = (BYTE*)Module;
	IMAGE_NT_HEADERS* Nt = (IMAGE_NT_HEADERS*)(Base + ((IMAGE_DOS_HEADER*)Base)->e_lfanew);
	const DWORD Rva = Nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
	if( !Rva ) return;
	for( IMAGE_IMPORT_DESCRIPTOR* D = (IMAGE_IMPORT_DESCRIPTOR*)(Base + Rva); D->Name; ++D )
	{
		if( _stricmp( (const char*)(Base + D->Name), Dll ) != 0 ) continue;
		IMAGE_THUNK_DATA* Names = (IMAGE_THUNK_DATA*)(Base + (D->OriginalFirstThunk ? D->OriginalFirstThunk : D->FirstThunk));
		IMAGE_THUNK_DATA* Slots = (IMAGE_THUNK_DATA*)(Base + D->FirstThunk);
		for( ; Names->u1.AddressOfData; ++Names, ++Slots )
		{
			if( IMAGE_SNAP_BY_ORDINAL( Names->u1.Ordinal ) ) continue;
			if( strcmp( (const char*)((IMAGE_IMPORT_BY_NAME*)(Base + Names->u1.AddressOfData))->Name, Function ) != 0 ) continue;
			DWORD Old;
			VirtualProtect( &Slots->u1.Function, sizeof(void*), PAGE_READWRITE, &Old );
			Slots->u1.Function = (DWORD)(PTRINT)Replacement;
			VirtualProtect( &Slots->u1.Function, sizeof(void*), Old, &Old );
		}
	}
}

#endif // PORT3240_TESTHOOKS

static void Port3240ResolveCrtRand()
{
	if( GPort3240RealRand != NULL )
	{
		return;
	}
	// msvcr80.dll is a WinSxS assembly: it is only reachable once SpeedTreeRT.dll (an import of the exe) mapped it.
	HMODULE Crt80 = GetModuleHandleW( L"msvcr80.dll" );
	FPort3240CrtRand Rand80 = Crt80 ? (FPort3240CrtRand)GetProcAddress( Crt80, "rand" ) : NULL;
	FPort3240CrtSRand SRand80 = Crt80 ? (FPort3240CrtSRand)GetProcAddress( Crt80, "srand" ) : NULL;
	GPort3240RealSRand = (Rand80 && SRand80) ? SRand80 : &srand;
	GPort3240RealRand = (Rand80 && SRand80) ? Rand80 : &rand;

#if PORT3240_TESTHOOKS
	WCHAR TracePath[MAX_PATH];
	if( GetEnvironmentVariableW( L"HUXLEY_AUTOTEST_RANDTRACE", TracePath, MAX_PATH ) )
	{
		GPort3240RandTrace = _wfopen( TracePath, L"w" );
		GPort3240RandThread = GetCurrentThreadId();
		HMODULE SpeedTree = GetModuleHandleW( L"SpeedTreeRT.dll" );
		if( SpeedTree )
		{
			Port3240PatchModuleImport( SpeedTree, "MSVCR80.dll", "rand", (void*)&Port3240DllRand );
			Port3240PatchModuleImport( SpeedTree, "MSVCR80.dll", "srand", (void*)&Port3240DllSRand );
		}
		if( GPort3240RandTrace )
		{
			fprintf( GPort3240RandTrace, "rand trace on (main thread %u, msvcr80 %s)\n", GPort3240RandThread, Rand80 ? "yes" : "NO" );
			fflush( GPort3240RandTrace );
		}
	}
#endif // PORT3240_TESTHOOKS
}

INT appCrtRand()
{
	Port3240ResolveCrtRand();
#if PORT3240_TESTHOOKS
	return GPort3240RandTrace ? Port3240TraceRand( (DWORD)(PTRINT)_ReturnAddress() ) : GPort3240RealRand();
#else
	return GPort3240RealRand();
#endif
}

void appCrtSRand( UINT Seed )
{
	Port3240ResolveCrtRand();
#if PORT3240_TESTHOOKS
	if( GPort3240RandTrace ) { Port3240TraceSRand( Seed, (DWORD)(PTRINT)_ReturnAddress() ); } else { GPort3240RealSRand( Seed ); }
#else
	GPort3240RealSRand( Seed );
#endif
}
