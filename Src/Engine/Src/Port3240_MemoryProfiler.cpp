/*=============================================================================
	Port3240_MemoryProfiler.cpp: UMemoryProfilerCommandlet (Huxley MemoryProfiler.cpp), reconstructed from the 3240 exe
	(HuxleyMMOGame.exe). See Port3240_MemoryProfilerCommandlet.h for the retail addresses.
=============================================================================*/

#include "EnginePrivate.h"
#include "EngineGameEngineClasses.h"
#include "EngineAnimClasses.h"
#include "EngineParticleClasses.h"
#include "EngineSoundNodeClasses.h"
#include "Port3240_MemoryProfilerCommandlet.h"
#include "ChartCreation.h"
#include <psapi.h>
#pragma comment( lib, "psapi.lib" )

// Compile time check that the class is the exe's 208 bytes (same idea as HuxEdSizeIs in Port3240_HuxleyEd.cpp)
template<int Ours, int Exe> struct HuxMemProfSizeIs { static_assert(Ours == Exe, "UMemoryProfilerCommandlet size differs from the exe"); };
template struct HuxMemProfSizeIs<sizeof(UMemoryProfilerCommandlet), 208>;
// Member offsets inside the exe object (Main reads/writes them by offset)
template<int Ours, int Exe> struct HuxMemProfOffsetIs { static_assert(Ours == Exe, "UMemoryProfilerCommandlet member offset differs from the exe"); };
template struct HuxMemProfOffsetIs<STRUCT_OFFSET(UMemoryProfilerCommandlet,MemoryProfilingLevels), 132>;
template struct HuxMemProfOffsetIs<STRUCT_OFFSET(UMemoryProfilerCommandlet,CameraLocations), 144>;
template struct HuxMemProfOffsetIs<STRUCT_OFFSET(UMemoryProfilerCommandlet,CameraRotations), 156>;
template struct HuxMemProfOffsetIs<STRUCT_OFFSET(UMemoryProfilerCommandlet,CameraNames), 168>;
template struct HuxMemProfOffsetIs<STRUCT_OFFSET(UMemoryProfilerCommandlet,MemoryCategoryList), 180>;
template struct HuxMemProfOffsetIs<STRUCT_OFFSET(UMemoryProfilerCommandlet,CurrentLevelIndex), 192>;
template struct HuxMemProfOffsetIs<STRUCT_OFFSET(UMemoryProfilerCommandlet,TotalElapsedTime), 204>;

/** exe 0x123F1DA0: the ini file the profiler settings are read from ("<Config>DefaultMemoryProfiler.ini") */
static TCHAR GMemoryProfilerIni[1024] = TEXT("");

/**
 * Logs a line the way the exe's helper 0x11273460 does: to the log and straight to the console device.
 */
static void MemoryProfilerLog( const TCHAR* Text )
{
	// PORT3240: retail 0x11273486 - the GWarn line is skipped while NAME_Log is suppressed
	if( !FName::SafeSuppressed(NAME_Log) )
	{
		// PORT3240: retail 0x11273495 passes the text itself as the format (push esi; push NAME_Log; Logf__VA)
		warnf( NAME_Log, Text );
	}
	if( GLogConsole != NULL )
	{
		// PORT3240: retail 0x112734A8 - FOutputDevice::Log (0x1096B880), which re-checks the NAME_Log suppress flag
		GLogConsole->Log( Text );
		GLogConsole->Flush();
	}
}

/**
 * Commandlet setup (exe 0x112731F0): leave GIsUCC off while the engine is created, so the game engine loads like in a
 * normal run. Main sets it again before returning.
 */
void UMemoryProfilerCommandlet::CreateCustomEngine()
{
	GIsUCC = FALSE;
}

/**
 * Travels to the given map and resets the per level sampling state (exe 0x11274AA0)
 *
 * @param LevelName the map to open
 */
void UMemoryProfilerCommandlet::OpenLevel( const TCHAR* LevelName )
{
	MemoryProfilerLog( *FString::Printf( TEXT("OpenLevel : %s"), LevelName ) );

	// The next frames collect the sample points of the new level
	CameraLocations.Reset();
	CurrentSamplingTime = 0.f;
	TotalElapsedTime = 0.f;
	CurrentCameraIndex = 0;
	CameraRotations.Reset();
	CameraNames.Reset();

	GWorld->GetWorldInfo()->eventServerTravel( FString(LevelName) );
}

/**
 * Collects the HuxleyMemoryProfilerPoint and PlayerStart actors of the current level into the sample lists (exe 0x11276FF0).
 * The exe walks the world info's navigation point list.
 *
 * @return TRUE if at least one sample point was found
 */
UBOOL UMemoryProfilerCommandlet::CollectSamplePoints()
{
	UBOOL bFoundAny = FALSE;
	// PORT3240: the exe's first class test is the static class of its native class HuxleyMemoryProfilerPoint (class registration 0x11183640, HuxleyGame.cpp:135, script
	// class HuxleyGame\Classes\HuxleyMemoryProfilerPoint.uc, 672 bytes). The class belongs to the HuxleyGame module, which depends on Engine, so this module
	// cannot name its StaticClass: the registered UClass is looked up by name instead (the same object); when it is not loaded only PlayerStart actors are collected.
	UClass* ProfilerPointClass = FindObject<UClass>( ANY_PACKAGE, TEXT("HuxleyMemoryProfilerPoint") );

	for( ANavigationPoint* Point = GWorld->GetWorldInfo()->NavigationPointList; Point != NULL; Point = Point->nextNavigationPoint )
	{
		if( (ProfilerPointClass != NULL && Point->IsA(ProfilerPointClass)) || Point->IsA(APlayerStart::StaticClass()) )
		{
			// The exe appends the actor's name, location and rotation in parallel lists
			new(CameraNames) FString( Point->GetName() );
			new(CameraLocations) FVector( Point->Location );
			new(CameraRotations) FRotator( Point->Rotation );
			bFoundAny = TRUE;
		}
	}
	return bFoundAny;
}

/**
 * Teleports the local player's pawn to the current sample point (exe 0x112734C0)
 *
 * @return TRUE if a pawn was moved
 */
UBOOL UMemoryProfilerCommandlet::MoveToCurrentSamplePoint()
{
	UGameEngine* GameEngine = Cast<UGameEngine>( GEngine );
	if( GameEngine == NULL || GameEngine->GamePlayers.Num() == 0 )
	{
		return FALSE;
	}
	APlayerController* PC = GameEngine->GamePlayers(0)->Actor;
	if( PC == NULL || PC->Pawn == NULL )
	{
		return FALSE;
	}
	// exe 0x10BB5340 = AActor::SetLocation (GWorld->FarMoveActor 0x10B7C410 with the location, no test / no check / not attached) and 0x10BB6DE0 = AActor::SetRotation
	// (GWorld->MoveActor 0x10B79B80 with a zero delta, FCheckResult(1.f)); the pawn is the actor.
	PC->Pawn->SetLocation( CameraLocations(CurrentCameraIndex) );
	PC->Pawn->SetRotation( CameraRotations(CurrentCameraIndex) );
	return TRUE;
}

/*-----------------------------------------------------------------------------
	Memory profiler reports (exe 0x11276890, 0x11276A00, 0x11277DC0 and their helpers).
	Every report is written twice: an HTML row merged into <Map>.html from template files and a CSV row appended to
	a .csv, both below <GameLogDir>MemoryProfilerStats.
-----------------------------------------------------------------------------*/

/** exe 0x11C7D550: header of FPS.csv (static FString 0x123F25A0, built at startup) */
static const TCHAR* GMemoryProfilerFPSCSVHeader =
	TEXT("Fps,,,,,,,,,,,,,,,,,,,,\r\n")
	TEXT("BuildVersion,LevelName,PointName,ProfileTime,ComputerName,Processors,Clock,ComputerMemory(/kb),Process Used Memory(/kb),avg FPS,% over 30 FPS,0 - 5,5 - 10,10 - 15,15 - 20,20 - 25,25 - 30,30 - 35,35 - 40,40 - 45,45 - 50,50 - 55,55 - 60,60 - INF,time,frame count,time disregarded\r\n")
	TEXT("int,string,string,datetime,string,int,float,int,int,float,float,float,float,float,float,float,float,float,float,float,float,float,float,float,float,int,float\r\n")
	TEXT("key,key,key,key,key,,,,,,,,,,,,,,,,,,,,,\r\n");
/** exe 0x11C7D570: header of SystemMemory.csv (static FString 0x123F25AC) */
static const TCHAR* GMemoryProfilerSystemCSVHeader =
	TEXT("SystemMemory,,,,,,,,,\r\n")
	TEXT("BuildVersion,LevelName,PointName,ProfileTime,ComputerName,Processors,Clock,ComputerMemory(/kb),Process Used Memory(/kb),PhysicalMemory(/kb),VirtualMemory(/kb),Animation Data Size,StaticMesh Data Size,SkeletalMesh Data Size,BSP Data Size,Level Data Size,Particle Active Size,Particle Peak Size\r\n")
	TEXT("int,string,string,datetime,string,int,float,int,int,int,int,float,float,float,float,float,float,float\r\n")
	TEXT("key,key,key,key,key,,,,,,,,,,,,\r\n");
/** exe 0x11C7D590: header of VideoMemory.csv (static FString 0x123F25B8) */
static const TCHAR* GMemoryProfilerVideoCSVHeader =
	TEXT("VideoMemory,,,,,,\r\n")
	TEXT("BuildVersion,LevelName,PointName,Category Name,ProfileTime,ComputerName,Processors,Clock,ComputerMemory(/kb),Process Used Memory(/kb),Total Num Resources,Total Size(/kb),Total Max Size(/kb)\r\n")
	TEXT("int,string,string,string,datetime,string,int,float,int,int,int,float,float\r\n")
	TEXT("key,key,key,key,key,key,,,,,,\r\n");

/** The map name every report uses in its file name and rows: the exe's UWorld::GetMapName (0x10ADF2A0) of GWorld, "None" without a world */
static FString GetMemoryProfilerMapName()
{
	return GWorld != NULL ? GWorld->GetMapName() : FString( TEXT("None") );
}

/** Loads one of the HTML building blocks, Name being the exe's complete relative path "Logs\MemoryProfilerStats\Templates\<File>.html" (exe: GameDir + relative path, GFileManager) */
static UBOOL LoadMemoryProfilerTemplate( const TCHAR* Name, FString& Contents )
{
	return appLoadFileToString( Contents, *(appGameDir() + Name) );
}

/**
 * Merges the row into <ChartDirectory><MapName>.html: an existing chart keeps everything around its "<UE3></UE3>" marker and
 * gets the new row behind it, a new chart is preamble + row + postamble. ChartDirectory ends up with the exe's doubled trailing
 * separator (the exe appends "\" to a string that already ends in one).
 * exe 0x11273660 / 0x11274BD0 / 0x11277220 (the three share this tail).
 */
static void WriteMemoryProfilerChartHTML( const TCHAR* ChartFolder, const FString& MapName, const FString& Row, const FString& Preamble, const FString& Postamble )
{
	const FString ChartDirectory = appGameLogDir() + ChartFolder + TEXT("\\");
	GFileManager->MakeDirectory( *ChartDirectory, 0 );
	const FString ChartFilename = ChartDirectory + MapName + TEXT(".html");

	FString Chart;
	if( appLoadFileToString( Chart, *ChartFilename ) )
	{
		const FString HeaderSeparator = TEXT("<UE3></UE3>");
		FString BeforeCurrentRow;
		FString AfterCurrentRow;
		Chart.Split( HeaderSeparator, &BeforeCurrentRow, &AfterCurrentRow );
		Chart = BeforeCurrentRow + HeaderSeparator + Row + AfterCurrentRow;
	}
	else
	{
		Chart = Preamble + Row + Postamble;
	}
	appSaveStringToFile( Chart, *ChartFilename );
}

/**
 * PORT3240 (exe 0x1097B4C0, the working set output): the memory the process uses, as logged by the MemLeakCheckPostGC exec ("OS System Memory Used").
 */
DWORD appGetProcessWorkingSetSize()
{
	PROCESS_MEMORY_COUNTERS ProcessMemory;
	appMemzero( &ProcessMemory, sizeof(ProcessMemory) );
	GetProcessMemoryInfo( GetCurrentProcess(), &ProcessMemory, sizeof(ProcessMemory) );
	return (DWORD)ProcessMemory.WorkingSetSize;
}

/**
 * The "ProfileTime,ComputerName,Processors,Clock,ComputerMemory,Process Used Memory" CSV columns (exe 0x11275800)
 */
static FString GetMemoryProfilerComputerInfo()
{
	INT Year, Month, DayOfWeek, Day, Hour, Min, Sec, MSec;
	appSystemTime( Year, Month, DayOfWeek, Day, Hour, Min, Sec, MSec );
	const FString TimeString = FString::Printf( TEXT("%i-%i-%i %i:%i:%i"), Year, Month, Day, Hour, Min, Sec );

	SYSTEM_INFO SystemInfo;
	GetSystemInfo( &SystemInfo );
	const FLOAT Clock = 0.000001 / GSecondsPerCycle;
	MEMORYSTATUS MemoryStatus;
	GlobalMemoryStatus( &MemoryStatus );

	// exe 0x1097B4C0 (appGetMemoryStats): the process' working set
	DWORD ProcessUsedMemory = 0;
	PROCESS_MEMORY_COUNTERS ProcessMemory;
	appMemzero( &ProcessMemory, sizeof(ProcessMemory) );
	GetProcessMemoryInfo( GetCurrentProcess(), &ProcessMemory, sizeof(ProcessMemory) );
	ProcessUsedMemory = (DWORD)ProcessMemory.WorkingSetSize;

	return FString::Printf( TEXT("%s, %s, %u, %f, %u, %u"), *TimeString, appComputerName(), (DWORD)SystemInfo.dwNumberOfProcessors, Clock, (DWORD)(MemoryStatus.dwTotalPhys >> 10), (DWORD)(ProcessUsedMemory >> 10) );
}

/**
 * Appends the row to <GameLogDir>MemoryProfilerStats\<CSVName>: the header goes in front of the first row only.
 * exe 0x11275950 / 0x112764A0 / 0x112760E0 (the three share this tail)
 */
static void AppendMemoryProfilerCSVRow( const TCHAR* CSVName, const TCHAR* Header, const FString& Row )
{
	const FString CSVDirectory = appGameLogDir() + TEXT("MemoryProfilerStats") + TEXT("\\");
	GFileManager->MakeDirectory( *CSVDirectory, 0 );
	const FString CSVFilename = CSVDirectory + CSVName;

	FString CSV;
	if( appLoadFileToString( CSV, *CSVFilename ) )
	{
		CSV += *Row;
	}
	else
	{
		CSV = FString(Header) + Row;
	}
	appSaveStringToFile( CSV, *CSVFilename );
}

/**
 * Writes the FPS chart row into <Map>.html (exe 0x11273660, called by 0x11276890)
 *
 * @param PointName		name of the sample point
 * @param TotalTime		time spent in all buckets
 * @param DeltaTime		time since the chart was started
 * @param NumFrames		frames in all buckets
 */
static void DumpMemoryProfilerFPSChartToHTML( const TCHAR* PointName, FLOAT TotalTime, FLOAT DeltaTime, INT NumFrames )
{
	MemoryProfilerLog( *FString::Printf( TEXT("DumpFPSChartToHTML = PointName : %s"), PointName ) );

	const FString MapName = GetMemoryProfilerMapName();

	FString FPSChartPreamble;
	FString FPSChartPostamble;
	FString FPSChartRow;
	UBOOL bAreAllHTMLPartsLoaded = LoadMemoryProfilerTemplate( TEXT("Logs\\MemoryProfilerStats\\Templates\\FPSChart_Preamble.html"), FPSChartPreamble )
		&& LoadMemoryProfilerTemplate( TEXT("Logs\\MemoryProfilerStats\\Templates\\FPSChart_Postamble.html"), FPSChartPostamble )
		&& LoadMemoryProfilerTemplate( TEXT("Logs\\MemoryProfilerStats\\Templates\\FPSChart_Row.html"), FPSChartRow );
	if( !bAreAllHTMLPartsLoaded )
	{
		GLog->Logf( TEXT("Missing FPS chart template files.") );
		return;
	}

	FLOAT PctTimeAbove30 = 0.f;
	for( INT BucketIndex = 0; BucketIndex < ARRAY_COUNT(GFPSChart); BucketIndex++ )
	{
		const INT StartFPS = BucketIndex * 5;
		INT EndFPS = StartFPS + 5;
		if( BucketIndex == 12 )
		{
			EndFPS = 99;
		}
		const FLOAT BucketTimePercentage = GFPSChart[BucketIndex].CummulativeTime * 100.0 / TotalTime;
		if( StartFPS >= 30 )
		{
			PctTimeAbove30 += BucketTimePercentage;
		}
		FPSChartRow = FPSChartRow.Replace( *FString::Printf( TEXT("TOKEN_%i_%i"), StartFPS, EndFPS ), *FString::Printf( TEXT("%5.2f"), BucketTimePercentage ) );
	}

	FPSChartRow = FPSChartRow.Replace( TEXT("TOKEN_CHANGELIST"),		*FString::Printf( TEXT("%i"), GBuiltFromChangeList ) );
	FPSChartRow = FPSChartRow.Replace( TEXT("TOKEN_POINTNAME"),			*FString::Printf( TEXT("%s"), PointName ) );
	FPSChartRow = FPSChartRow.Replace( TEXT("TOKEN_AVG_FPS"),			*FString::Printf( TEXT("%4.2f"), (FLOAT)((DOUBLE)NumFrames / TotalTime) ) );
	FPSChartRow = FPSChartRow.Replace( TEXT("TOKEN_PCT_ABOVE_30"),		*FString::Printf( TEXT("%4.2f"), PctTimeAbove30 ) );
	FPSChartRow = FPSChartRow.Replace( TEXT("TOKEN_TIME_DISREGARDED"),	*FString::Printf( TEXT("%4.2f"), Max<FLOAT>( 0.f, DeltaTime - TotalTime ) ) );
	FPSChartRow = FPSChartRow.Replace( TEXT("TOKEN_TIME"),				*FString::Printf( TEXT("%4.2f"), DeltaTime ) );
	FPSChartRow = FPSChartRow.Replace( TEXT("TOKEN_FRAMECOUNT"),		*FString::Printf( TEXT("%i"), NumFrames ) );

	WriteMemoryProfilerChartHTML( TEXT("MemoryProfilerStats\\FPSCharts"), MapName, FPSChartRow, FPSChartPreamble, FPSChartPostamble );
}

/**
 * Appends the FPS chart row to FPS.csv (exe 0x11275950, called by 0x11276890). Same arguments as DumpMemoryProfilerFPSChartToHTML.
 */
static void DumpMemoryProfilerFPSChartToCSV( const TCHAR* PointName, FLOAT TotalTime, FLOAT DeltaTime, INT NumFrames )
{
	MemoryProfilerLog( *FString::Printf( TEXT("DumpFPSChartToCSV = PointName : %s"), PointName ) );

	const FString MapName = GetMemoryProfilerMapName();

	const FLOAT AvgFPS = (FLOAT)((DOUBLE)NumFrames / TotalTime);
	FLOAT BucketPercentage[13];
	for( INT BucketIndex = 0; BucketIndex < 13; BucketIndex++ )
	{
		BucketPercentage[BucketIndex] = GFPSChart[BucketIndex].CummulativeTime * 100.0 / TotalTime;
	}
	// The exe adds the percentages of the buckets at or above 30 FPS (index 6 and up)
	FLOAT PctTimeAbove30 = BucketPercentage[6] + 0.f;
	PctTimeAbove30 = BucketPercentage[7] + PctTimeAbove30;
	for( INT BucketIndex = 8; BucketIndex < 13; BucketIndex++ )
	{
		PctTimeAbove30 = BucketPercentage[BucketIndex] + PctTimeAbove30;
	}

	FString Row = FString::Printf( TEXT("%i,%s,%s,"), GBuiltFromChangeList, *MapName, PointName );
	Row += *GetMemoryProfilerComputerInfo();
	Row += *FString::Printf( TEXT(",%4.2f,%4.2f"), AvgFPS, PctTimeAbove30 );
	for( INT BucketIndex = 0; BucketIndex < 13; BucketIndex++ )
	{
		Row += *FString::Printf( TEXT(",%4.2f"), BucketPercentage[BucketIndex] );
	}
	Row += *FString::Printf( TEXT(",%4.2f,%i,%4.2f\r\n"), DeltaTime, NumFrames, DeltaTime - TotalTime > 0.f ? DeltaTime - TotalTime : 0.f );

	AppendMemoryProfilerCSVRow( TEXT("FPS.csv"), GMemoryProfilerFPSCSVHeader, Row );
}

/**
 * The FPS chart report (exe 0x11276890): sums the FPS chart buckets and, when frames have been collected in a game, writes the
 * chart to HTML and CSV.
 *
 * @param PointName		name of the sample point
 */
static void MemoryProfilerFPSChart( const TCHAR* PointName )
{
	// The exe inlines appSeconds() here (the ++qword 0x123A6470 is its timing call counter)
	const FLOAT DeltaTime = appSeconds() - GFPSChartStartTime;

	FLOAT TotalTime = 0.f;
	INT NumFrames = 0;
	for( INT BucketIndex = 0; BucketIndex < ARRAY_COUNT(GFPSChart); BucketIndex++ )
	{
		NumFrames += GFPSChart[BucketIndex].Count;
		TotalTime += GFPSChart[BucketIndex].CummulativeTime;
	}

	if( TotalTime > 0.f && NumFrames > 0 && GIsGame && !GIsEditor )
	{
		DumpMemoryProfilerFPSChartToHTML( PointName, TotalTime, DeltaTime, NumFrames );
		DumpMemoryProfilerFPSChartToCSV( PointName, TotalTime, DeltaTime, NumFrames );
	}
}

/**
 * Writes the system memory row into <Map>.html (exe 0x11274BD0)
 *
 * @param PointName		name of the sample point
 * @param Values		physical, virtual, animation, static mesh, skeletal mesh, BSP, level, particle active and particle peak size in KB
 */
static void DumpMemoryProfilerSystemMemoryChartToHTML( const TCHAR* PointName, const INT* Values )
{
	MemoryProfilerLog( *FString::Printf( TEXT("DumpSystemMemoryChartToHTML = PointName : %s"), PointName ) );

	const FString MapName = GetMemoryProfilerMapName();

	FString Preamble;
	FString Postamble;
	FString Row;
	UBOOL bAreAllHTMLPartsLoaded = LoadMemoryProfilerTemplate( TEXT("Logs\\MemoryProfilerStats\\Templates\\SystemMemoryChart_Preamble.html"), Preamble )
		&& LoadMemoryProfilerTemplate( TEXT("Logs\\MemoryProfilerStats\\Templates\\SystemMemoryChart_Postamble.html"), Postamble )
		&& LoadMemoryProfilerTemplate( TEXT("Logs\\MemoryProfilerStats\\Templates\\SystemMemoryChart_Row.html"), Row );
	if( !bAreAllHTMLPartsLoaded )
	{
		GLog->Logf( TEXT("Missing System Memory chart template files.") );
		return;
	}

	Row = Row.Replace( TEXT("TOKEN_CHANGELIST"),			*FString::Printf( TEXT("%i"), GBuiltFromChangeList ) );
	Row = Row.Replace( TEXT("TOKEN_POINTNAME"),				*FString::Printf( TEXT("%s"), PointName ) );
	Row = Row.Replace( TEXT("TOKEN_PHYSICALMEMORYSIZE"),	*FString::Printf( TEXT("%u"), (DWORD)Values[0] ) );
	Row = Row.Replace( TEXT("TOKEN_VIRTUALMEMORYSIZE"),		*FString::Printf( TEXT("%u"), (DWORD)Values[1] ) );
	Row = Row.Replace( TEXT("TOKEN_ANIMATION_DATASIZE"),	*FString::Printf( TEXT("%6i"), Values[2] ) );
	Row = Row.Replace( TEXT("TOKEN_STATICMESH_DATASIZE"),	*FString::Printf( TEXT("%6i"), Values[3] ) );
	Row = Row.Replace( TEXT("TOKEN_SKELETALMESH_DATASIZE"),	*FString::Printf( TEXT("%6i"), Values[4] ) );
	Row = Row.Replace( TEXT("TOKEN_BSP_DATASIZE"),			*FString::Printf( TEXT("%6i"), Values[5] ) );
	Row = Row.Replace( TEXT("TOKEN_LEVEL_DATASIZE"),		*FString::Printf( TEXT("%6i"), Values[6] ) );
	Row = Row.Replace( TEXT("TOKEN_PARTICLE_ACTIVESIZE"),	*FString::Printf( TEXT("%6i"), Values[7] ) );
	Row = Row.Replace( TEXT("TOKEN_PARTICLE_PEAKSIZE"),		*FString::Printf( TEXT("%6i"), Values[8] ) );

	WriteMemoryProfilerChartHTML( TEXT("MemoryProfilerStats\\SystemMemoryCharts\\"), MapName, Row, Preamble, Postamble );
}

/**
 * Appends the system memory row to SystemMemory.csv (exe 0x112764A0). Same values as DumpMemoryProfilerSystemMemoryChartToHTML.
 */
static void DumpMemoryProfilerSystemMemoryChartToCSV( const TCHAR* PointName, const INT* Values )
{
	MemoryProfilerLog( *FString::Printf( TEXT("DumpSystemMemoryChartToCSV = PointName : %s"), PointName ) );

	const FString MapName = GetMemoryProfilerMapName();

	FString Row = FString::Printf( TEXT("%i,%s,%s,"), GBuiltFromChangeList, *MapName, PointName );
	Row += *GetMemoryProfilerComputerInfo();
	Row += *FString::Printf( TEXT(",%u,%u,%u,%6i,%6i,%6i,%6i,%6i,%6i\r\n"), (DWORD)Values[0], (DWORD)Values[1], (DWORD)Values[2], Values[3], Values[4], Values[5], Values[6], Values[7], Values[8] );

	AppendMemoryProfilerCSVRow( TEXT("SystemMemory.csv"), GMemoryProfilerSystemCSVHeader, Row );
}

/**
 * The system memory report (exe 0x11276A00): tallies the memory of every object by native class category.
 *
 * @param PointName		name of the sample point
 */
static void MemoryProfilerSystemMemory( const TCHAR* PointName )
{
	INT AnimationSize = 0;		// AnimSequence
	INT SkeletalMeshSize = 0;	// SkeletalMesh
	INT StaticMeshSize = 0;		// StaticMesh
	INT LevelSize = 0;			// Level / ModelComponent / StaticMeshComponent / SkeletalMeshComponent / BrushComponent
	INT BSPSize = 0;			// Model / ModelComponent / BrushComponent
	INT ParticleActiveSize = 0;	// ParticleSystemComponent counted a second time, "num"
	INT ParticlePeakSize = 0;	// ParticleSystemComponent counted a second time, "max"

	UClass* AnimSequenceClass = UAnimSequence::StaticClass();
	UClass* SkeletalMeshClass = USkeletalMesh::StaticClass();
	UClass* StaticMeshClass = UStaticMesh::StaticClass();
	UClass* LevelClass = ULevel::StaticClass();
	UClass* ModelComponentClass = UModelComponent::StaticClass();
	UClass* StaticMeshComponentClass = UStaticMeshComponent::StaticClass();
	UClass* SkeletalMeshComponentClass = USkeletalMeshComponent::StaticClass();
	UClass* BrushComponentClass = UBrushComponent::StaticClass();
	UClass* ModelClass = UModel::StaticClass();
	UClass* ParticleSystemComponentClass = UParticleSystemComponent::StaticClass();

	for( FObjectIterator It; It; ++It )
	{
		UObject* Object = *It;

		// The resource size when the object reports one, otherwise the memory its serialization counts
		INT ObjectSize = Object->GetResourceSize();
		if( ObjectSize == 0 )
		{
			FArchiveCountMem MemCount( Object );
			ObjectSize = MemCount.GetNum();
		}

		if( Object->IsA(AnimSequenceClass) )
		{
			AnimationSize += ObjectSize;
		}
		if( Object->IsA(SkeletalMeshClass) )
		{
			SkeletalMeshSize += ObjectSize;
		}
		if( Object->IsA(StaticMeshClass) )
		{
			StaticMeshSize += ObjectSize;
		}
		if( Object->IsA(LevelClass) || Object->IsA(ModelComponentClass) || Object->IsA(StaticMeshComponentClass) || Object->IsA(SkeletalMeshComponentClass) || Object->IsA(BrushComponentClass) )
		{
			LevelSize += ObjectSize;
		}
		if( Object->IsA(ModelClass) || Object->IsA(ModelComponentClass) || Object->IsA(BrushComponentClass) )
		{
			BSPSize += ObjectSize;
		}
		if( Object->IsA(ParticleSystemComponentClass) )
		{
			FArchiveCountMem MemCount( Object );
			ParticlePeakSize += MemCount.GetMax();
			ParticleActiveSize += MemCount.GetNum();
		}
	}

	// exe 0x110D3AE0 (RHI memory query) is an empty stub whose results the exe throws away.
	SIZE_T VirtualAllocations = 0;
	SIZE_T PhysicalAllocations = 0;
	GMalloc->GetAllocationInfo( VirtualAllocations, PhysicalAllocations );

	INT Values[9];
	Values[0] = PhysicalAllocations >> 10;
	Values[1] = VirtualAllocations >> 10;
	Values[2] = AnimationSize / 1024;
	Values[3] = StaticMeshSize / 1024;
	Values[4] = SkeletalMeshSize / 1024;
	Values[5] = BSPSize / 1024;
	Values[6] = LevelSize / 1024;
	Values[7] = ParticleActiveSize / 1024;
	Values[8] = ParticlePeakSize / 1024;

	DumpMemoryProfilerSystemMemoryChartToHTML( PointName, Values );
	DumpMemoryProfilerSystemMemoryChartToCSV( PointName, Values );
}

/**
 * Object reference collector with a list of classes it does not follow (the exe's FArchiveTypedObjectReferenceCollector,
 * derived from TArchiveObjectReferenceCollector<UObject>; operator<< 0x1119EA10, AddObject 0x1119BF70, constructor 0x1119E940).
 * It always serializes the objects it adds recursively and has no limiting outer.
 */
class FHuxleyTypedObjectReferenceCollector : public FArchive
{
public:
	FHuxleyTypedObjectReferenceCollector( TArray<UObject*>* InObjectArray, const TArray<UClass*>& InIgnoreClasses )
	:	ObjectArray( InObjectArray )
	,	IgnoreClasses( InIgnoreClasses )
	{
		ArIsObjectReferenceCollector = TRUE;
		ArIsPersistent = FALSE;
		ArIgnoreArchetypeRef = FALSE;
	}

	/**
	 * Adds the object and everything it references (exe 0x1119BF70)
	 *
	 * @param Object	the object to add
	 * @param bIgnoreClassTest	TRUE to skip the ignored class test (the exe's roots)
	 * @return TRUE if the object is (or already was) part of the collection
	 */
	UBOOL AddObject( UObject* Object, UBOOL bIgnoreClassTest )
	{
		if( !bIgnoreClassTest )
		{
			for( INT ClassIndex = 0; ClassIndex < IgnoreClasses.Num(); ClassIndex++ )
			{
				// A NULL entry ignores everything
				if( IgnoreClasses(ClassIndex) == NULL || Object->IsA( IgnoreClasses(ClassIndex) ) )
				{
					return FALSE;
				}
			}
		}
		if( CollectedObjects.Find( Object ) == NULL )
		{
			CollectedObjects.Set( Object, TRUE );
			ObjectArray->AddItem( Object );
			// bSerializeRecursively is always on
			Object->Serialize( *this );
		}
		return TRUE;
	}

	/** The exe's operator<<: adds every non NULL reference */
	virtual FArchive& operator<<( UObject*& Object )
	{
		if( Object != NULL )
		{
			AddObject( Object, FALSE );
		}
		return *this;
	}

	/** @return TRUE if the object has been collected */
	UBOOL Contains( UObject* Object ) const
	{
		return CollectedObjects.Find( Object ) != NULL;
	}

private:
	TArray<UObject*>* ObjectArray;
	TArray<UClass*> IgnoreClasses;
	/** The exe searches ObjectArray linearly, a map gives the same answer */
	TMap<UObject*,UBOOL> CollectedObjects;
};

/**
 * Writes the video memory (per category) row into <Map>.html (exe 0x11277220)
 *
 * @param PointName		name of the sample point
 * @param CategoryName	name of the memory category
 * @param NumResources	number of listed resources
 * @param TotalSize		size of the listed resources in KB
 * @param TotalMaxSize	maximum size of the listed resources in KB
 */
static void DumpMemoryProfilerVideoMemoryChartToHTML( const TCHAR* PointName, const TCHAR* CategoryName, INT NumResources, FLOAT TotalSize, INT TotalMaxSize )
{
	MemoryProfilerLog( *FString::Printf( TEXT("DumpVideoMemoryChartToHTML = PointName : %s, CategoryName : %s"), PointName, CategoryName ) );

	const FString MapName = GetMemoryProfilerMapName();

	FString Preamble;
	FString Postamble;
	FString Row;
	UBOOL bAreAllHTMLPartsLoaded = LoadMemoryProfilerTemplate( TEXT("Logs\\MemoryProfilerStats\\Templates\\VideoMemoryChart_Preamble.html"), Preamble )
		&& LoadMemoryProfilerTemplate( TEXT("Logs\\MemoryProfilerStats\\Templates\\VideoMemoryChart_Postamble.html"), Postamble )
		&& LoadMemoryProfilerTemplate( TEXT("Logs\\MemoryProfilerStats\\Templates\\VideoMemoryChart_Row.html"), Row );
	if( !bAreAllHTMLPartsLoaded )
	{
		GLog->Logf( TEXT("Missing VideoMemory chart template files.") );
		return;
	}

	Row = Row.Replace( TEXT("TOKEN_CHANGELIST"),		*FString::Printf( TEXT("%i"), GBuiltFromChangeList ) );
	Row = Row.Replace( TEXT("TOKEN_POINTNAME"),			*FString::Printf( TEXT("%s"), PointName ) );
	Row = Row.Replace( TEXT("TOKEN_CATEGORYNAME"),		*FString::Printf( TEXT("%s"), CategoryName ) );
	Row = Row.Replace( TEXT("TOKEN_TOTALNUMRESOURCES"),	*FString::Printf( TEXT("%u"), (DWORD)NumResources ) );
	Row = Row.Replace( TEXT("TOKEN_TOTALSIZE"),			*FString::Printf( TEXT("%.3f"), TotalSize ) );
	Row = Row.Replace( TEXT("TOKEN_TOTALMAXSIZE"),		*FString::Printf( TEXT("%u"), (DWORD)TotalMaxSize ) );

	WriteMemoryProfilerChartHTML( TEXT("MemoryProfilerStats\\VideoMemoryCharts\\"), MapName, Row, Preamble, Postamble );
}

/**
 * Appends the video memory row to VideoMemory.csv (exe 0x112760E0). Same arguments as DumpMemoryProfilerVideoMemoryChartToHTML.
 */
static void DumpMemoryProfilerVideoMemoryChartToCSV( const TCHAR* PointName, const TCHAR* CategoryName, INT NumResources, FLOAT TotalSize, INT TotalMaxSize )
{
	MemoryProfilerLog( *FString::Printf( TEXT("DumpVideoMemoryChartToCSV = PointName : %s, CategoryName : %s"), PointName, CategoryName ) );

	const FString MapName = GetMemoryProfilerMapName();

	FString Row = FString::Printf( TEXT("%i,%s,%s,%s,"), GBuiltFromChangeList, *MapName, PointName, CategoryName );
	Row += *GetMemoryProfilerComputerInfo();
	Row += *FString::Printf( TEXT(",%u,%.3f,%u\r\n"), (DWORD)NumResources, TotalSize, (DWORD)TotalMaxSize );

	AppendMemoryProfilerCSVRow( TEXT("VideoMemory.csv"), GMemoryProfilerVideoCSVHeader, Row );
}

/** @return TRUE if Class is NULL (the exe's walk treats a NULL class as a match) or the object is of that class */
static UBOOL MemoryProfilerObjectIsA( UObject* Object, UClass* Class )
{
	return Class == NULL || Object->IsA( Class );
}

/** @return TRUE if Class is Parent or derived from it; Parent is compared as a plain pointer (the exe walks the super chain without a cast) */
static UBOOL MemoryProfilerClassChainContains( UClass* Class, UObject* Parent )
{
	for( UStruct* Struct = Class; Struct != NULL; Struct = Struct->GetSuperStruct() )
	{
		if( (UObject*)Struct == Parent )
		{
			return TRUE;
		}
	}
	return FALSE;
}

/**
 * The per class memory report (exe 0x11277DC0): for every [MEMORYSTAT] MemoryCategoryList entry collects the objects of its classes
 * (and everything they reference except actors, levels, worlds, ...), totals the texture / resource memory and writes the
 * video memory chart rows.
 *
 * @param Commandlet	the commandlet (its MemoryCategoryList is read, and an entry given as a class is rewritten to the class' name)
 * @param PointName		name of the sample point
 */
static void MemoryProfilerClassReport( UMemoryProfilerCommandlet* Commandlet, const TCHAR* PointName )
{
	for( INT CategoryIndex = 0; CategoryIndex < Commandlet->MemoryCategoryList.Num(); CategoryIndex++ )
	{
		TArray<UClass*> IncludeClasses;
		TArray<UClass*> IgnoreClasses;

		if( appStricmp( *Commandlet->MemoryCategoryList(CategoryIndex), TEXT("Level") ) == 0 )
		{
			IncludeClasses.AddItem( AStaticMeshActor::StaticClass() );
			IncludeClasses.AddItem( ABrush::StaticClass() );
			IncludeClasses.AddItem( ULightMapTexture2D::StaticClass() );
			IncludeClasses.AddItem( UShadowMapTexture2D::StaticClass() );
			IgnoreClasses.AddItem( UParticleSystemComponent::StaticClass() );
			IgnoreClasses.AddItem( UParticleSystem::StaticClass() );
			// (the exe also builds a list of the strings "LightMapTexture2D", "LightMap1D", "ShadowMapTexture2D", "Static-mesh vertex positions",
			// "Static-mesh UVs" and "Static-mesh vertex tangent bases" here and never reads it)
		}
		else if( appStricmp( *Commandlet->MemoryCategoryList(CategoryIndex), TEXT("Character") ) == 0 )
		{
			// A class that is not loaded stays NULL and then matches every object
			IncludeClasses.AddItem( FindObject<UClass>( ANY_PACKAGE, TEXT("HuxleyGame.HuxleyCharacter") ) );
			IgnoreClasses.AddItem( UParticleSystemComponent::StaticClass() );
			IgnoreClasses.AddItem( UParticleSystem::StaticClass() );
		}
		else if( appStricmp( *Commandlet->MemoryCategoryList(CategoryIndex), TEXT("Vehicle") ) == 0 )
		{
			IncludeClasses.AddItem( AVehicle::StaticClass() );
			IgnoreClasses.AddItem( UParticleSystemComponent::StaticClass() );
			IgnoreClasses.AddItem( UParticleSystem::StaticClass() );
		}
		else if( appStricmp( *Commandlet->MemoryCategoryList(CategoryIndex), TEXT("Weapon") ) == 0 )
		{
			IncludeClasses.AddItem( AWeapon::StaticClass() );
		}
		else if( appStricmp( *Commandlet->MemoryCategoryList(CategoryIndex), TEXT("Particle") ) == 0 )
		{
			IncludeClasses.AddItem( UParticleSystemComponent::StaticClass() );
		}

		// Anything else is a class, either as CLASS=<name> or by its name
		if( IncludeClasses.Num() == 0 )
		{
			UClass* CategoryClass = NULL;
			if( !ParseObject<UClass>( *Commandlet->MemoryCategoryList(CategoryIndex), TEXT("CLASS="), CategoryClass, ANY_PACKAGE ) )
			{
				CategoryClass = FindObject<UClass>( ANY_PACKAGE, *Commandlet->MemoryCategoryList(CategoryIndex) );
			}
			if( CategoryClass != NULL )
			{
				IncludeClasses.AddItem( CategoryClass );
				// The entry is renamed to the class
				Commandlet->MemoryCategoryList(CategoryIndex) = CategoryClass->GetName();
			}
		}
		if( IncludeClasses.Num() <= 0 )
		{
			continue;
		}

		// References to these are not followed
		IgnoreClasses.AddItem( UWorld::StaticClass() );
		IgnoreClasses.AddItem( ULevel::StaticClass() );
		IgnoreClasses.AddItem( UClass::StaticClass() );
		IgnoreClasses.AddItem( UPackage::StaticClass() );
		IgnoreClasses.AddItem( ULinker::StaticClass() );
		IgnoreClasses.AddItem( AActor::StaticClass() );

		// Collect the objects of the classes and what they reference
		TArray<UObject*> CollectedObjects;
		FHuxleyTypedObjectReferenceCollector Collector( &CollectedObjects, IgnoreClasses );
		for( INT ClassIndex = 0; ClassIndex < IncludeClasses.Num(); ClassIndex++ )
		{
			for( FObjectIterator It( UObject::StaticClass() ); It; ++It )
			{
				UObject* Object = *It;
				if( MemoryProfilerObjectIsA( Object, IncludeClasses(ClassIndex) ) )
				{
					Collector.AddObject( Object, TRUE );
				}
			}
		}

		// The first word of the entry may name an object (usually a class) the listing is limited to
		const TCHAR* CategoryString = *Commandlet->MemoryCategoryList(CategoryIndex);
		FString FirstToken;
		ParseToken( CategoryString, FirstToken, FALSE );
		UObject* LimitObject = NULL;
		if( FirstToken.Len() > 0 )
		{
			// PORT3240: retail 0x11278CBF loads it with StaticLoadClass (NULL for a name that is not a class)
			LimitObject = UObject::StaticLoadClass( UObject::StaticClass(), NULL, *FirstToken, NULL, 0, NULL );
		}

		// Number of listed resources, their size now and their maximum size (bytes)
		DWORD TotalSize = 0;
		DWORD TotalMaxSize = 0;
		INT NumResources = 0;

		// Texture listing (the exe's ULocalPlayer::Exec LISTTEXTURES, without the sorted dump)
		if( LimitObject == NULL || MemoryProfilerClassChainContains( UTexture2D::StaticClass(), LimitObject ) )
		{
			const TCHAR* TextureOptions = *Commandlet->MemoryCategoryList(CategoryIndex);
			UBOOL bShouldOnlyListStreaming = ParseCommand( &TextureOptions, TEXT("STREAMING") );
			UBOOL bShouldOnlyListNonStreaming = ParseCommand( &TextureOptions, TEXT("NONSTREAMING") );
			GLog->Logf( TEXT("Listing %s textures."), bShouldOnlyListNonStreaming ? TEXT("non streaming") : bShouldOnlyListStreaming ? TEXT("streaming") : TEXT("all") );

			// Map of all streamable textures
			TMap<UTexture2D*,UBOOL> StreamableTextureMap;
			for( TLinkedList<UTexture2D*>::TIterator It(UTexture2D::GetStreamableList()); It; It.Next() )
			{
				StreamableTextureMap.Set( *It, TRUE );
			}

			for( FObjectIterator It( UTexture2D::StaticClass() ); It; ++It )
			{
				UTexture2D* Texture = (UTexture2D*)*It;
				if( Texture->HasAnyFlags( RF_ClassDefaultObject ) || !Collector.Contains( Texture ) )
				{
					continue;
				}

				const UBOOL bIsStreamingTexture = StreamableTextureMap.Find( Texture ) != NULL;
				const INT NumMips = Texture->Mips.Num();
				const INT MaxMips = Max( 1, Min( NumMips - Texture->GetCachedLODBias(), GMaxTextureMipCount ) );
				INT MaxSize = 0;
				INT CurrentSize = 0;
				for( INT MipIndex = NumMips - MaxMips; MipIndex < NumMips; MipIndex++ )
				{
					MaxSize += Texture->Mips(MipIndex).Data.GetBulkDataSize();
				}
				for( INT MipIndex = NumMips - Texture->ResidentMips; MipIndex < NumMips; MipIndex++ )
				{
					CurrentSize += Texture->Mips(MipIndex).Data.GetBulkDataSize();
				}

				// Streaming / non streaming filter
				if( (bShouldOnlyListStreaming && bIsStreamingTexture)
				||	(bShouldOnlyListNonStreaming && !bIsStreamingTexture)
				||	(!bShouldOnlyListStreaming && !bShouldOnlyListNonStreaming) )
				{
					// (the exe stores name (+"(S)" when streaming), "Texture", current and max size in a list it never reads)
					;
				}
				else
				{
					continue;
				}
				TotalSize += CurrentSize;
				TotalMaxSize += MaxSize;
				NumResources++;
			}
		}

		// Other resources: the collected objects of the limiting class; without one the meshes, sounds and anim sets
		for( FObjectIterator It( UObject::StaticClass() ); It; ++It )
		{
			UObject* Object = *It;
			if( !Collector.Contains( Object ) )
			{
				continue;
			}
			UBOOL bListObject;
			if( LimitObject != NULL )
			{
				bListObject = MemoryProfilerClassChainContains( Object->GetClass(), LimitObject );
			}
			else
			{
				bListObject = Object->IsA( UStaticMesh::StaticClass() ) || Object->IsA( USkeletalMesh::StaticClass() )
					|| Object->IsA( USoundNodeWave::StaticClass() ) || Object->IsA( UAnimSet::StaticClass() );
			}
			if( bListObject )
			{
				// (the exe stores path name, class name and size in a list it never reads)
				const INT ResourceSize = Object->GetResourceSize();
				TotalSize += ResourceSize;
				TotalMaxSize += ResourceSize;
				NumResources++;
			}
		}

		const FLOAT TotalSizeKB = (DOUBLE)TotalSize * 0.0009765625;
		const INT TotalMaxSizeKB = TotalMaxSize >> 10;
		DumpMemoryProfilerVideoMemoryChartToHTML( PointName, *Commandlet->MemoryCategoryList(CategoryIndex), NumResources, TotalSizeKB, TotalMaxSizeKB );
		DumpMemoryProfilerVideoMemoryChartToCSV( PointName, *Commandlet->MemoryCategoryList(CategoryIndex), NumResources, TotalSizeKB, TotalMaxSizeKB );
	}
}

/**
 * Records the statistics for the current sample point (exe 0x11279A70): the FPS chart (0x11276890), the system memory
 * (0x11276A00) and the per class memory report (0x11277DC0), all with the sample point's name (empty when there is none).
 */
void UMemoryProfilerCommandlet::SampleCurrentPoint()
{
	FString PointName;
	if( CurrentCameraIndex >= 0 && CurrentCameraIndex < CameraNames.Num() )
	{
		PointName = CameraNames(CurrentCameraIndex);
	}

	MemoryProfilerFPSChart( *PointName );
	MemoryProfilerSystemMemory( *PointName );
	MemoryProfilerClassReport( this, *PointName );
}

/**
 * Loads the settings and levels, then runs the game loop, sampling every sample point of every level (exe 0x11279B60)
 *
 * @param Params command line; non switch tokens that are package names are added to the levels to profile
 * @return 0
 */
INT UMemoryProfilerCommandlet::Main( const FString& Params )
{
	// The exe also builds "<LogDir>MemoryProfiler.log" here but never opens it.
	FString LogFilename = FString::Printf( TEXT("%sMemoryProfiler.log"), *appGameLogDir() );
	appSprintf( GMemoryProfilerIni, TEXT("%sDefaultMemoryProfiler.ini"), *appGameConfigDir() );

	TArray<FString> Tokens;
	TArray<FString> Switches;
	ParseCommandLine( *Params, Tokens, Switches );

	FLOAT MaxTime = 0.f;
	FLOAT SamplingTime = 0.f;
	GConfig->GetFloat( TEXT("SAMPLING"), TEXT("MaxTime"), MaxTime, GMemoryProfilerIni );
	GConfig->GetFloat( TEXT("SAMPLING"), TEXT("SamplingTime"), SamplingTime, GMemoryProfilerIni );
	GConfig->GetArray( TEXT("SAMPLING"), TEXT("MemoryProfilingLevel"), MemoryProfilingLevels, GMemoryProfilerIni );
	GConfig->GetArray( TEXT("MEMORYSTAT"), TEXT("MemoryCategoryList"), MemoryCategoryList, GMemoryProfilerIni );

	// Package names on the command line are profiled too
	for( INT TokenIndex = 0; TokenIndex < Tokens.Num(); TokenIndex++ )
	{
		FString PackageFilename;
		if( GPackageFileCache->FindPackageFile( *Tokens(TokenIndex), NULL, PackageFilename ) )
		{
			new(MemoryProfilingLevels) FString( Tokens(TokenIndex) );
		}
	}

	if( MemoryProfilingLevels.Num() == 0 )
	{
		warnf( NAME_Warning, TEXT("No test level found") );
		return 0;
	}

	// Open the first level
	if( CurrentLevelIndex < MemoryProfilingLevels.Num() )
	{
		OpenLevel( *MemoryProfilingLevels(CurrentLevelIndex++) );
	}

	MemoryProfilerLog( TEXT("=========== MemoryProfiler Start =========== ") );

	GIsRunning = TRUE;
	GIsRequestingExit = FALSE;
	FEvent* ComWrapperShutdownEvent = GSynchronizeFactory->CreateSynchEvent( TRUE, TEXT("ComWrapperShutdown") );

	// The exe inlines its own frame timing: the sampling clocks only advance by the time a frame took to tick (not the sleep)
	DOUBLE FrameStartTime = appSeconds();
	DOUBLE LastTime = appSeconds();
	while( GIsRunning && !GIsRequestingExit )
	{
		GCurrentTime = appSeconds();
		DOUBLE NowTime = appSeconds();
		if( LastTime >= NowTime )
		{
			NowTime = LastTime;
		}
		const FLOAT DeltaTime = NowTime - LastTime;
		GEngine->Tick( DeltaTime );
		LastTime = NowTime;

		if( CameraLocations.Num() == 0 )
		{
			// A new level: look for its sample points
			CollectSamplePoints();
		}
		else
		{
			const FLOAT FrameElapsed = appSeconds() - FrameStartTime;
			CurrentSamplingTime += FrameElapsed;
			TotalElapsedTime += FrameElapsed;
		}

		UBOOL bLevelDone = FALSE;
		if( CurrentSamplingTime < SamplingTime )
		{
			if( TotalElapsedTime >= MaxTime )
			{
				// Out of time for this level
				SampleCurrentPoint();
				bLevelDone = TRUE;
			}
		}
		else
		{
			SampleCurrentPoint();
			CurrentCameraIndex++;
			CurrentSamplingTime = 0.f;
			if( CurrentCameraIndex > CameraLocations.Num() - 1 )
			{
				bLevelDone = TRUE;
			}
			else
			{
				MoveToCurrentSamplePoint();
			}
		}

		if( bLevelDone )
		{
			if( CurrentLevelIndex >= MemoryProfilingLevels.Num() )
			{
				// Everything has been profiled
				if( GLogConsole != NULL )
				{
					GLogConsole->TearDown();
				}
				GEngine->Exec( TEXT("EXIT"), *GLog );
			}
			else
			{
				OpenLevel( *MemoryProfilingLevels(CurrentLevelIndex++) );
			}
		}

#if STATS
		GStatManager.AdvanceFrame();
#endif

		// Respect the engine's tick rate cap
		const FLOAT MaxTickRate = GEngine->GetMaxTickRate( Max( DeltaTime, 0.001f ), TRUE );
		if( MaxTickRate > 0.f )
		{
			const FLOAT SleepTime = 1.f / MaxTickRate - (FLOAT)(appSeconds() - NowTime);
			appSleep( SleepTime > 0.f ? SleepTime : 0.f );
		}

		// Ctrl-C from the .com wrapper
		if( ComWrapperShutdownEvent->Wait(0) == TRUE )
		{
			if( GWorld != NULL && GWorld->GetWorldInfo() != NULL && GWorld->GetWorldInfo()->Game != NULL )
			{
				GWorld->GetWorldInfo()->Game->eventGameEnding();
			}
			GIsRequestingExit = TRUE;
		}

		FrameStartTime = appSeconds();
	}

	GSynchronizeFactory->Destroy( ComWrapperShutdownEvent );
	GIsRunning = FALSE;
	GIsUCC = TRUE;
	return 0;
}

IMPLEMENT_CLASS(UMemoryProfilerCommandlet)

// Retail class sizes (UClass::UClass InSize pushed by GetPrivateStaticClass; ctor addresses from Work/coverage/vtdiff_tools/retail_vt2.json)
static_assert( sizeof(UMemoryProfilerCommandlet) == 208, "UMemoryProfilerCommandlet: retail size 208 (ctor 0x11279940)" );
