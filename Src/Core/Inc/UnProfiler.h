/*=============================================================================
Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#ifndef _UNPROFILERH
#define _UNPROFILERH

//#define UBER_PROFILING

#include <stdio.h>

/*
 * Simple time measurement
 */
class FProfilerTimer
{
public:
	DOUBLE		StartTime;
	DOUBLE		Duration;

public:
	FProfilerTimer()
		: StartTime( 0 )
		, Duration( 0 )
	{
	}

	/*
	 * Start timer
	 */
	VOID Start()
	{
		StartTime = appSeconds();
	}

	/*
	 * Stop timer
	 */
	VOID Stop( )
	{
		FLOAT EndTime = appSeconds();
		Duration = EndTime - StartTime;
	}
};


class FRenderingCommandInfo;

/// Rendering command stats
class FRenderingCommandStats
{
public:
	TArray< FRenderingCommandInfo* >		Commands;
	FCriticalSection						LockSection;
	static FRenderingCommandStats			Static;

public:
	//! Purge
	VOID Purge();
	
	//! Dump to file
	VOID Dump( FILE *f );
};

/// Rendering command info
class FRenderingCommandInfo
{
public:
	FString		Command;
	DOUBLE		Time;

public:
	//! Constructor
	FRenderingCommandInfo( const TCHAR *InCommand, DOUBLE InTime )
		: Command( InCommand )
		, Time( InTime )
	{
		FScopeLock Lock( &FRenderingCommandStats::Static.LockSection );
		FRenderingCommandStats::Static.Commands.AddItem( this );
	};	
};

/// Scoped rendering command info
class FRenderingCommandScoped
{
	FString					Command;
	FProfilerTimer			Timer;

public:
	FRenderingCommandScoped( const TCHAR *InCommand  )
		: Command( InCommand )
	{
		Timer.Start();
	}

	~FRenderingCommandScoped()
	{
		Timer.Stop();
		if ( Timer.Duration > 0.0005f )
		{
			new FRenderingCommandInfo( *Command, Timer.Duration );
		}
	}
};

inline VOID FRenderingCommandStats::Purge()
{
	TArray< FRenderingCommandInfo* > Copy;
	{
		FScopeLock Lock( &LockSection );
		Copy = Commands;
		Commands.Empty();
	}

	for ( INT i=0; i<Copy.Num(); i++ )
	{
		delete Copy(i);
	}
}

#ifdef UBER_PROFILING
	#define PROFILER_RC( command ) FRenderingCommandScoped c( command );
#else
	#define PROFILER_RC( command ) 
#endif
	
//! Dump to file
inline VOID FRenderingCommandStats::Dump( FILE *f )
{
	TArray< FRenderingCommandInfo* > Copy;
	{
		FScopeLock Lock( &LockSection );
		Copy = Commands;
		Commands.Empty();
	}

	fwprintf( f, TEXT("%i rendering commands\n"), Copy.Num() );
	DOUBLE TotalTime = 0;
	for ( INT i=0; i<Copy.Num(); i++ )
	{
		FRenderingCommandInfo* Info = Copy(i);
		fwprintf( f, TEXT(" [%i]: %1.2fus %s\n"), i, (FLOAT)(Info->Time * 1000000.0), *Info->Command );
		TotalTime += Info->Time;
		delete Copy(i);
	}
	fwprintf( f, TEXT("%f ms this frame\n"), (FLOAT)(TotalTime * 1000.0f ) );

}

/*
 * Single profiler information
 */

class FProfilerInfo
{
public:
	static FProfilerInfo*		ProfilerParent;				// Current active profiler block
	static FCriticalSection		ProfilerCriticalSection;	// Critical section for accessing internal structures

public:
	FString						Name;		// Block name
	FProfilerTimer				Timer;		// Timer
	TArray<FProfilerInfo*>		Children;	// Sub infos
	FProfilerInfo*				Parent;		// Parent block

public:
	//! Constructor
	FProfilerInfo( BOOL NewParent, const TCHAR *BlockName )
		: Name( BlockName )
		, Parent( NULL )
	{
		// Start timer
		Timer.Start();
		
		// Setup parent
		if ( FProfilerInfo::ProfilerParent )
		{
			Parent = FProfilerInfo::ProfilerParent;
			Parent->Children.AddItem( this );
		}

		// Make new parent
		if ( NewParent )
		{
			FProfilerInfo::ProfilerParent = this;
		}
	}

	//! Destructor
	~FProfilerInfo()
	{
		// Delete child blocks
		for ( INT i=0; i<Children.Num(); i++ )
		{
			::delete Children(i);
		}
	}

	//! Context has left tick block
	VOID GrabTimer()
	{
		// Stop timer
		Timer.Stop();

		// Pop context
		if ( FProfilerInfo::ProfilerParent == this )
		{
			FProfilerInfo::ProfilerParent = Parent;
		}
	}

	//! Output to file
	VOID WriteToFile( FILE *f, INT level )
	{
		// Leading
		static TCHAR buf[ MAX_STRING_CONST_SIZE ];
		for ( INT i=0; i<level; i++ )
		{
			buf[i] = ' ';
		}
		buf[ level ] = 0;

		// Print info
		DOUBLE Offset = Parent ? ( Timer.StartTime - Parent->Timer.StartTime ) : 0.0f;
		fwprintf( f, TEXT("O: %10.3f  D: %10.3f, %s%s\n"), (FLOAT)(Offset*1000.0), (FLOAT)(Timer.Duration*1000.0), buf, *Name );

		// Print sub events
		for ( INT i=0; i<Children.Num(); i++ )
		{
			Children(i)->WriteToFile( f, level+2 );
		}
	}
};

// Profiler master block
class FProfilerMaster
{
protected:
	FProfilerInfo*		Info;			// Master block
	DOUBLE				TimeLimit;		// Time limit for single frame before it gets dumped to log

public:
	/** Constructor */
	FProfilerMaster( DOUBLE InTimeLimit )
		: TimeLimit( InTimeLimit )
		, Info( NULL )
	{
		FScopeLock lock( &FProfilerInfo::ProfilerCriticalSection );
		Info = ::new FProfilerInfo( TRUE, TEXT("Frame") );
	}

	/** Destructor */
	~FProfilerMaster()
	{
		if ( Info != NULL )
		{
			{
				FScopeLock lock( &FProfilerInfo::ProfilerCriticalSection );
				Info->GrabTimer();
				check( FProfilerInfo::ProfilerParent == NULL );
			}

			static INT FrameNum = 0;
			FrameNum++;

			// Dump to file if frame was to long
			if ( Info->Timer.Duration > TimeLimit )
			{
				// Create output file
				CHAR FileName[ 64 ];
				sprintf_s( FileName, ARRAYSIZE(FileName), "ProfFrames\\Frame%04i.txt", FrameNum );
				FILE * f = NULL;
				fopen_s( &f, FileName, "w" );
				check( f );

				INT ms = (INT)( Info->Timer.Duration * 1000.0f );
				fwprintf( f, TEXT( "Total frame time: %i ms\n" ), ms );
				Info->WriteToFile( f, 0 );
	
				// Dump rendering 
				FRenderingCommandStats::Static.Dump( f );

				// Close file
				fclose( f );
			}
			else
			{
				// Clear stats
				FRenderingCommandStats::Static.Purge();
			}

			// Delete cached frame info
			::delete Info;
			Info = NULL;
		}
	}
};

// Helper
class FProfilerBlock
{
public:

public:
	FProfilerInfo*	Info;	/** Profiler info block */

public:
	//! Constructor
	FProfilerBlock( BOOL newParent, const TCHAR *Fmt, ... )
		: Info( NULL )
	{
		FScopeLock lock( &FProfilerInfo::ProfilerCriticalSection );

		// Create only if we have valid parent (i.e. we are inside FProfilerMaster section)
		if ( 1 && FProfilerInfo::ProfilerParent )
		{
			static TCHAR Buf[ MAX_STRING_CONST_SIZE*4 ];

			// Format name string
			va_list Args; 
			va_start( Args, Fmt ); 
			vswprintf_s( Buf, ARRAYSIZE(Buf), Fmt, Args );
			va_end( Args );

			// Create info block
			Info = ::new FProfilerInfo( newParent, Buf );
		}
	}

	//! End block
	~FProfilerBlock()
	{
		FScopeLock lock( &FProfilerInfo::ProfilerCriticalSection );

		// Stop timer
		if ( Info )
		{
			Info->GrabTimer();
		}
	}
};

class FProfilerPerfTest
{
protected:
	FProfilerTimer		Timer;		// Internal timer
	FString				Name;		// Block name
	FLOAT				Treshold;	// Treshold

public:
	//! Constructor
	FProfilerPerfTest( FLOAT treshold, const TCHAR *Fmt, ... )
		: Treshold( treshold )
	{
		static TCHAR Buf[ MAX_STRING_CONST_SIZE*4 ];

		// Format name string
		va_list Args; 
		va_start( Args, Fmt ); 
		vswprintf_s( Buf, ARRAYSIZE(Buf), Fmt, Args );
		va_end( Args );

		Name = Buf;
		Timer.Start();
	}

	//! Destructor
	~FProfilerPerfTest()
	{
		Timer.Stop();

		if ( Timer.Duration > Treshold )
		{
			debugf( TEXT("!!!WARN: %s took %1.2fms"), *Name, (FLOAT)( Timer.Duration * 1000.0f ) );
		}
	}
};

/// Post loading profiler
class FPostLoadingBlock
{
public:
	DOUBLE		LoadStart;
	DOUBLE		Time;
	FString		Object;
	UClass*		Class;

public:
	//! Constructor
	FPostLoadingBlock( UObject *ObjectPtr )
		: Object( ObjectPtr->GetPathName() )
		, Class( ObjectPtr->GetClass() )
		, Time( 0 )
		, LoadStart( appSeconds() )
	{};

	//! Finalize timer
	VOID Finalize()
	{
		Time = appSeconds() - LoadStart;
	}
};

class Dupa { public: static INT Compare( FLOAT a, FLOAT b ) { if ( a > b ) return -1; if ( a < b ) return 1; return 0; } };

/// Post loading stats
class FPostLoadingStats
{
public:
	static FPostLoadingStats Static;

public:
	TArray< FPostLoadingBlock* >	Blocks;
	FCriticalSection				BlocksLock;
	INT								FrameNum;

public:
	FPostLoadingStats()
		: FrameNum( 0 )
	{
	};

	//! Dump
	VOID Dump()
	{
		// Count frames
		FrameNum++;

		// Copy data
		TArray< FPostLoadingBlock* > Copy;
		{
			FScopeLock Lock( &BlocksLock );
			Copy = Blocks;
			Blocks.Empty();
		}

		// No object
		if ( !Copy.Num() )
		{
			return;
		}

		// Create output file
		CHAR FileName[ 64 ];
		sprintf_s( FileName, ARRAYSIZE(FileName), "PostLoadDump\\Frame%04i.txt", FrameNum, Copy.Num() );
		FILE * f = NULL;
		fopen_s( &f, FileName, "w" );
		check( f );

		FLOAT TotalTime = 0.0f;
		for ( INT i=0; i<Copy.Num(); i++ )
		{
			FPostLoadingBlock *Block = Copy(i);
			TotalTime += Block->Time;
		}

		// Header
		fwprintf( f, TEXT("%i post loaded objects at frame %i\n"), FrameNum, Copy.Num() );
		fwprintf( f, TEXT("%1.3f ms total time\n"), TotalTime * 1000.0f );

		// Group per class
		TMap< UClass*, DOUBLE > PerClassStats;
		for ( INT i=0; i<Copy.Num(); i++ )
		{
			FPostLoadingBlock *Block = Copy(i);
			DOUBLE *PTime = PerClassStats.Find( Block->Class );
			if ( PTime )
			{
				*PTime += Block->Time;
			}
			else
			{
				PerClassStats.Set( Block->Class, Block->Time );
			}
		}

		PerClassStats.ValueSort<Dupa>();

		// Show per class stats
		for ( TMap< UClass*, DOUBLE >::TConstIterator i( PerClassStats ); i; ++i )
		{
			UClass *Class = i.Key();

			INT Count=0;
			for ( INT j=0; j<Copy.Num(); j++ )
			{
				FPostLoadingBlock *Block = Copy(j);
				Count += Block->Class == Class ? 1 : 0;
			}

			DOUBLE time = (FLOAT)( i.Value() * 1000.0f );
			DOUBLE avg = time / (FLOAT)Count;
			fwprintf( f, TEXT("%1.3f ms (avg %1.3f us) in %i of '%s'\n"), time, avg * 1000.0f, Count, *Class->GetName() );
		}

		// Dump objects
		for ( INT i=0; i<Copy.Num(); i++ )
		{
			FPostLoadingBlock *Block = Copy(i);
			fwprintf( f, TEXT("%1.3f ms in '%s'\n"), (FLOAT)( Block->Time * 1000.0f ), *Block->Object ); 
		}

		// Cleanup
		for ( INT i=0; i<Copy.Num(); i++ )
		{
			::delete Copy(i);
		}

		fclose( f );
	}
};

/// Scoped profiler block
class FPostLoadingScoped
{
private:
	FPostLoadingBlock*		Block;

public:
	FPostLoadingScoped( UObject *Object )
	{
		Block = new FPostLoadingBlock( Object );
	}

	~FPostLoadingScoped()
	{
		Block->Finalize();
		FScopeLock Lock( &FPostLoadingStats::Static.BlocksLock );
		FPostLoadingStats::Static.Blocks.AddItem( Block );
	}
};

#ifdef UBER_PROFILING
	#define PROFILER_MASTER( x ) FProfilerMaster MasterPP( x ); 
	#define PROFILER_BLOCK( x ) FProfilerBlock cc##x##cc( TRUE, TEXT(#x) );
	#define PROFILER_SUBBLOCK( x ) FProfilerBlock cc##x##cc( FALSE, TEXT(#x) );
	#define PROFILER_FUNCTION( ) FProfilerBlock cc##x##cc( FALSE, TEXT("%s %s"), __FUNCTION__, *GetPathName() );
	#define PROFILER_CUSTOM( x ) x;
#else
	#define PROFILER_MASTER( x )
	#define PROFILER_BLOCK( x )
	#define PROFILER_SUBBLOCK( x )
	#define PROFILER_FUNCTION( )
	#define PROFILER_CUSTOM( x ) 
#endif

#endif
