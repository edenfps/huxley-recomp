#include "CorePrivate.h"
#include "UnProfiler.h"

#include <Tlhelp32.h>
#include <psapi.h>

#pragma comment ( lib, "psapi.lib" )

typedef BOOL (WINAPI *TQueryThreadCycleTimeFunc) ( HANDLE ThreadHandle, PULONG64 CycleTime );

FProfilerInfo* FProfilerInfo::ProfilerParent;				// Current active profiler block
FCriticalSection FProfilerInfo::ProfilerCriticalSection;	// Critical section for accessing internal structures
FRenderingCommandStats FRenderingCommandStats::Static;

FCriticalSection ThreadDumpLock;
TQueryThreadCycleTimeFunc QueryThreadCycleTime = NULL;
FPostLoadingStats FPostLoadingStats::Static;
FILE *ThreadDumpFile = NULL;
DOUBLE ThreadDympStartTime = 0.0f;
ULONG64 TimerCounterFrequency = 0;

TMap< DWORD, FString > *ThreadMapName = NULL;
TMap< DWORD, ULONG64 > *ThreadCycleTimes = NULL;

VOID RememberThreadName( DWORD ThreadID, LPCSTR ThreadName )
{
	if ( !ThreadMapName )
	{
		ThreadMapName = new TMap< DWORD, FString >();
	}

	ThreadMapName->Set( ThreadID, *FString( ThreadName ) );
}

VOID GetThreadName( DWORD ThreadID, LPWSTR ThreadName )
{
	FString *FoundName = ThreadMapName->Find( ThreadID );
	if ( FoundName )
	{
		appStrcpy( ThreadName, 256, **FoundName );
	}
	else
	{
		appSprintf( ThreadName, TEXT("Thread 0x%X"), ThreadID );
	}
}

VOID SetThreadCounter( DWORD ThreadID, ULONG64 Value )
{
	ThreadCycleTimes->Set( ThreadID, Value );
}

ULONG64 GetThreadCounter( DWORD ThreadID )
{
	ULONG64 *Found = ThreadCycleTimes->Find( ThreadID );
	return Found ? *Found : 0;
}

VOID DumpFrameTime( DOUBLE TimeDelta )
{
	static INT FrameNum = 0;

	FScopeLock Lock( &ThreadDumpLock );

	// Calculate true time delta
	static DOUBLE LastFrameTime = appSeconds();
	DOUBLE CurTime = appSeconds();
	TimeDelta = CurTime - LastFrameTime;
	LastFrameTime = CurTime;

	if ( ThreadDumpFile )
	{
		FrameNum++;
		fwprintf( ThreadDumpFile, TEXT("Frame %i: %1.2fms\n"), FrameNum, (FLOAT)( TimeDelta * 1000.0f ) );
		fflush( ThreadDumpFile );
	}	
}

VOID DumpThreadStatus()
{
	FScopeLock Lock( &ThreadDumpLock );

	DWORD Threads[ 1024 ];
	DWORD Processes[ 1024 ];
	BOOL IsGameThread[ 1024 ];
	DOUBLE ThreadTimes[ 1024 ];
	DWORD NumThreads = 0;

	// Enumerate all threads
	HANDLE hSnapshot = CreateToolhelp32Snapshot( TH32CS_SNAPTHREAD, 0 );
	if ( hSnapshot )
	{
		DWORD ProcessID = GetCurrentProcessId();
		DWORD ThreadID = GetCurrentThreadId();

		THREADENTRY32 Info;
		appMemzero( &Info, sizeof( Info ) );
		Info.dwSize = sizeof( Info );

		if ( Thread32First( hSnapshot, &Info ) )
		{
			do
			{
				if ( /*Info.th32OwnerProcessID == ProcessID && */Info.th32ThreadID != ThreadID )
				{
					check( NumThreads < ARRAYSIZE( Threads ) );
					IsGameThread[ NumThreads ] = Info.th32OwnerProcessID == ProcessID;
					Processes[ NumThreads ] = Info.th32OwnerProcessID;
					Threads[ NumThreads ] = Info.th32ThreadID;
					NumThreads++;
				}
			}
			while ( Thread32Next( hSnapshot, &Info ) );
		}

		CloseHandle( hSnapshot );
	}

	// Dump thread list	
	DOUBLE ThreadTimeSum = 0;
	DOUBLE CurrentTime = appSeconds();
	FLOAT TimeOffset = CurrentTime - ThreadDympStartTime; 
	ThreadDympStartTime = CurrentTime;
	fwprintf( ThreadDumpFile, TEXT("Thread List after %1.2fs\n"), TimeOffset );
	for ( DWORD I=0; I<NumThreads; I++ )
	{
		DWORD ThreadID = Threads[ I ];

		// Open Thread
		HANDLE ThreadHandle = OpenThread( THREAD_QUERY_INFORMATION, FALSE, ThreadID );
		if ( !ThreadHandle )
		{
			ThreadTimes[ I ] = 0.0f;
			continue;
		}

		// Get thread times
		ULONG64 CycleTime = 0;
		QueryThreadCycleTime( ThreadHandle, &CycleTime );
		ULONG64 CycleDiff = CycleTime - GetThreadCounter( ThreadID );
		SetThreadCounter( ThreadID, CycleTime );

		// Close the fucking thread
		CloseHandle( ThreadHandle );
		ThreadHandle = NULL;
		
		// Convert to readable time
		DOUBLE ThreadRealTime = (DOUBLE)CycleDiff / (DOUBLE)TimerCounterFrequency;
		ThreadTimes[ I ] = ThreadRealTime;
		ThreadTimeSum += ThreadRealTime;
	}

	// Normalize to 100%
	DOUBLE Norm = 100.0 / ThreadTimeSum;
	for ( DWORD I=0; I<NumThreads; I++ )
	{
		DWORD ThreadID = Threads[ I ];
		DOUBLE ThreadTime = ThreadTimes[ I ] * Norm;
		if ( ThreadTime > 0.001 )
		{
			// Get thread name
			WCHAR ThreadName[ 256 ];
			appMemzero( ThreadName, sizeof( ThreadName ) );
			GetThreadName( ThreadID, ThreadName );

			// Get process from thread
			TCHAR ProcessName[ 256 ];
			HANDLE ProcessHandle = OpenProcess( PROCESS_QUERY_INFORMATION, FALSE, Processes[ I ] );
			if ( ProcessHandle )
			{
				GetProcessImageFileName( ProcessHandle, ProcessName, 256 );
			}
			else
			{
				appSprintf( ProcessName, TEXT("Process 0x%X"), Processes[I] );
			}

			// Dump line
			fwprintf( ThreadDumpFile, TEXT("%1.3f%% : %s %s %s\n"), (FLOAT)( ThreadTime ), ThreadName, IsGameThread[I] ? TEXT("(GAME)") : TEXT(""), ProcessName );
		}
	}
	fwprintf( ThreadDumpFile, TEXT("\n") );
	fflush( ThreadDumpFile );
}

DWORD WINAPI ThreadProfilerFunc( LPVOID lpParameter )
{
	RememberThreadName( GetCurrentThreadId(), "ProfilerThread" );

	fopen_s( &ThreadDumpFile, "ProfFrames\\ThreadList.txt", "w" );
	if ( ThreadDumpFile )
	{
		ThreadDympStartTime = appSeconds();

		while ( !GIsRequestingExit )
		{
			DumpThreadStatus();
			Sleep( 50 );
		}

		fclose( ThreadDumpFile );
	}
	return 0;
}

VOID StartUberProfiling()
{
	ThreadCycleTimes = new TMap< DWORD, ULONG64 >();

	return;

	// Get function
	HMODULE KernelModule = LoadLibrary( TEXT("kernel32.dll") );
	check( KernelModule );

	// Get proc....
	#pragma warning(push)
	#pragma warning(disable:4191) // disable: unsafe conversion from 'type of expression' to 'type required'
	QueryThreadCycleTime = (TQueryThreadCycleTimeFunc) GetProcAddress( KernelModule, "QueryThreadCycleTime" ); 
	if ( !QueryThreadCycleTime )
	{
		debugf( NAME_Warning, TEXT("Windows Vista is needed to use advanced thread profiling") );
		return;
	}
	#pragma warning(pop)

	// Get timer resolution
	QueryPerformanceFrequency( (LARGE_INTEGER*) &TimerCounterFrequency );

	// Remember name of the main thread
	RememberThreadName( GetCurrentThreadId(), "MainThread" );

	// Start profiler thread
	HANDLE ProfilerThread = CreateThread( NULL, 0, ThreadProfilerFunc, NULL, CREATE_SUSPENDED, NULL );
	if ( ProfilerThread )
	{
		SetThreadAffinityMask( ProfilerThread, 1 << 3 );
		SetThreadPriority( ProfilerThread, THREAD_PRIORITY_TIME_CRITICAL );
		ResumeThread( ProfilerThread );
	}
}
