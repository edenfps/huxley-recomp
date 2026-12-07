/*=============================================================================
	Port3240_MemoryProfilerCommandlet.h: UMemoryProfilerCommandlet, reconstructed from the Huxley 3240 exe
	(MemoryProfiler.cpp, package HuxleyGame).

	  GetPrivateStaticClass 0x11279950, InternalConstructor 0x11277C30, IntrinsicInit ("static constructor") 0x11273290,
	  vtable 0x11FED7BC: Main 0x11279B60 and CreateCustomEngine 0x112731F0 are the only overrides (vtable slots 69 / 70).
	  sizeof = 208, class flags 0x10000008 (CLASS_Transient|CLASS_Intrinsic), config name "Engine".

	The commandlet walks the HuxleyMemoryProfilerPoint / PlayerStart actors of every level listed under [SAMPLING]
	MemoryProfilingLevel in DefaultMemoryProfiler.ini, moves the player there and samples timing/memory statistics.
=============================================================================*/

#ifndef _PORT3240_MEMORYPROFILERCOMMANDLET_H
#define _PORT3240_MEMORYPROFILERCOMMANDLET_H

class UMemoryProfilerCommandlet : public UCommandlet
{
	DECLARE_CLASS(UMemoryProfilerCommandlet,UCommandlet,CLASS_Transient|CLASS_Intrinsic,HuxleyGame);

	/** exe +132: maps to profile; [SAMPLING] MemoryProfilingLevel plus the map names given on the command line */
	TArray<FString>	MemoryProfilingLevels;
	/** exe +144: sample locations (12 byte elements) collected from the current level's profiler points / player starts */
	TArray<FVector>	CameraLocations;
	/** exe +156: sample rotations, parallel to CameraLocations */
	TArray<FRotator> CameraRotations;
	/** exe +168: names of the actors the samples were taken from, parallel to CameraLocations */
	TArray<FString>	CameraNames;
	/** exe +180: [MEMORYSTAT] MemoryCategoryList */
	TArray<FString>	MemoryCategoryList;
	/** exe +192: index of the next level to open */
	INT				CurrentLevelIndex;
	/** exe +196: sample point being profiled in the current level */
	INT				CurrentCameraIndex;
	/** exe +200: seconds spent at the current sample point */
	FLOAT			CurrentSamplingTime;
	/** exe +204: seconds spent in the current level */
	FLOAT			TotalElapsedTime;

	/** Roots the commandlet (retail's constructor does what BEGIN_COMMANDLET's does) */
	UMemoryProfilerCommandlet()
	{
		if ( !HasAnyFlags(RF_ClassDefaultObject) )
		{
			AddToRoot();
		}
	}

	/** exe 0x11273290: unlike most commandlets this one is not an editor commandlet and does not log to the console */
	void InitializeIntrinsicPropertyValues()
	{
		LogToConsole		= 0;
		IsClient			= 1;
		IsEditor			= 0;
		IsServer			= 1;
		ShowErrorCount		= 1;
		CurrentLevelIndex	= 0;
		CurrentCameraIndex	= 0;
		CurrentSamplingTime	= 0.f;
		TotalElapsedTime	= 0.f;
	}

	/** exe 0x112731F0 */
	virtual void CreateCustomEngine();
	/** exe 0x11279B60 */
	virtual INT Main( const FString& Params );

private:
	/** exe 0x11274AA0: travels to the given map and restarts the per level sampling state */
	void OpenLevel( const TCHAR* LevelName );
	/** exe 0x11276FF0: gathers the profiler points / player starts of the current level. @return TRUE if any was found */
	UBOOL CollectSamplePoints();
	/** exe 0x112734C0: moves the local player to the current sample point. @return TRUE if the player could be moved */
	UBOOL MoveToCurrentSamplePoint();
	/** exe 0x11279A70: records the statistics for the current sample point */
	void SampleCurrentPoint();
};

#endif	//#ifndef _PORT3240_MEMORYPROFILERCOMMANDLET_H
