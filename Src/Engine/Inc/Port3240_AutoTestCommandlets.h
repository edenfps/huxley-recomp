/*=============================================================================
	Port3240_AutoTestCommandlets.h: UAutoTestCommandlet / UUnitTestCommandlet of the Huxley 3240 exe.
	Reconstructed from HuxleyMMOGame.exe (source file AutoTest.cpp, package HuxleyGame); not part of the 2007 reference.

	Both commandlets run the game (no editor, null renderer) and drive HuxleyGame test content:
	  - AutoTest   (exe 0x11271AA0, size 172): loads each level listed on the command line / [TESTING] TestLevel in
	                 DefaultTest.ini through WorldInfo.ServerTravel and lets the game's own test scripts run for up to 300 seconds each.
	  - UnitTest   (exe 0x11271BA0, size 176): for each [TESTING] TestCase in DefaultTest.ini loads the script class
	                 (a HuxleyGame.UnitTestCase subclass), optionally loads its TestMap, runs Setup, every function whose name starts
	                 with "Test", then Tick until the test case reports it is done, then TearDown.
	Both write Logs\Testing.log and finish with a summary and an EXIT command.

	Register UAutoTestCommandlet::StaticClass() then UUnitTestCommandlet::StaticClass() in AutoInitializeRegistrantsHuxleyGame.
=============================================================================*/

#ifndef _PORT3240_AUTOTESTCOMMANDLETS_H
#define _PORT3240_AUTOTESTCOMMANDLETS_H

#if SUPPORTS_PRAGMA_PACK
#pragma pack (push,4)
#endif

/*-----------------------------------------------------------------------------
	State shared with the HuxleyGame script natives (UUnitTestCase::TCCheck, Assert, ...).
	These are plain globals in the exe (0x123F1D6C..0x123F1D80, 0x123F1568).
-----------------------------------------------------------------------------*/

/** exe 0x123F04D4: set by the test commandlets' CreateCustomEngine; makes the viewport creation hook (0x111A5180 etc.) return a FDummyViewport (-NULLRENDERER) */
extern UBOOL GUseDummyViewport;
/** exe 0x123F1D6C: TRUE while a test commandlet is running */
extern UBOOL GTestRunning;
/** exe 0x123F1D74: the Testing.log file output device (also receives every test log line) */
extern class FOutputDeviceFile* GTestLog;
/** exe 0x123F1568: path of Config\DefaultTest.ini */
extern TCHAR GTestIniFilename[1024];
/** exe 0x123F1D70: the running AutoTest commandlet or NULL */
extern class UAutoTestCommandlet* GAutoTestCommandlet;
/** exe 0x123F1D78: the running UnitTest commandlet or NULL */
extern class UUnitTestCommandlet* GUnitTestCommandlet;

/**
 * Logs a line of test output to GWarn, the console (when not a commandlet console), and Testing.log (exe 0x1126E960)
 *
 * @param Event the log category (NAME_Log, NAME_Warning, NAME_Error)
 * @param Str the text
 */
void appTestLog( EName Event, const TCHAR* Str );

/*-----------------------------------------------------------------------------
	UAutoTestCommandlet
-----------------------------------------------------------------------------*/

class UAutoTestCommandlet : public UCommandlet
{
	DECLARE_CLASS(UAutoTestCommandlet,UCommandlet,CLASS_Transient|CLASS_Intrinsic,HuxleyGame);

	/** exe +132: the current level already counted as failed (so several errors only count one failed test) */
	INT				bCurrentTestFailed;
	/** exe +136: number of failed test levels */
	INT				NumFailedTests;
	/** exe +140 */
	INT				NumErrors;
	/** exe +144 (never incremented by the exe code that was decompiled, printed in the summary) */
	INT				NumWarnings;
	/** exe +148: the levels to run (exe constructor zeroes 148..156) */
	TArray<FString>	TestLevels;
	/** exe +160: index of the next level to run */
	INT				NextTestLevel;
	/** exe +164: seconds the current level has run for (DOUBLE at a 4 byte aligned offset: the exe packs to 4) */
	DOUBLE			TimeElapsed;

	/** Adds the object to the root set like the BEGIN_COMMANDLET constructor does (exe 0x112715C0) */
	UAutoTestCommandlet()
	{
		if( !HasAnyFlags(RF_ClassDefaultObject) )
		{
			AddToRoot();
		}
	}

	/** exe 0x1126E1B0: server + client + show error count, no editor, no console logging */
	void InitializeIntrinsicPropertyValues()
	{
		IsClient		= 1;
		IsEditor		= 0;
		IsServer		= 1;
		LogToConsole	= 0;
		ShowErrorCount	= 1;
		TimeElapsed		= 0.0;
	}

	/** exe 0x11270920 */
	virtual INT Main( const FString& Params );
	/** exe 0x1126EF40: creates the GameEngine (null renderer, no editor) */
	virtual void CreateCustomEngine();

	/** Starts the level (exe 0x1126F7E0): ServerTravel to it and restart the timer. @return 1 */
	INT InitTestLevel( const TCHAR* LevelName );
	/** Starts the next level, or prints the summary and exits when there is none (exe 0x11270710) */
	INT RunNextTestLevel();
	/** Prints the summary, closes Testing.log and exits the engine (exe 0x1126F0F0) */
	INT PrintSummary();
	/** Called by the test scripts when the current level is done (exe 0x11270790): flushes the log and moves on */
	static void FinishTestLevel();

	/** The level ran for 300 seconds: counts an error and moves on (inlined in the exe's Main loop) */
	void OnTimeout();
	/** Called every loop iteration after the engine ticked (nothing for AutoTest) */
	void OnTick( FLOAT DeltaTime );
};

/*-----------------------------------------------------------------------------
	UUnitTestCommandlet
-----------------------------------------------------------------------------*/

class UUnitTestCommandlet : public UCommandlet
{
	DECLARE_CLASS(UUnitTestCommandlet,UCommandlet,CLASS_Transient|CLASS_Intrinsic,HuxleyGame);

	/** exe +132: the current test case already counted as failed (set by UUnitTestCase::TCCheck failures too) */
	INT				bCurrentTestFailed;
	/** exe +136: number of failed test cases */
	INT				NumFailedTests;
	/** exe +140: errors (UUnitTestCase::TCCheck adds to it) */
	INT				NumErrors;
	/** exe +144 */
	INT				NumWarnings;
	/** exe +148: the test case class names to run */
	TArray<FString>	TestCases;
	/** exe +160: index of the next test case to run */
	INT				NextTestCase;
	/** exe +164: seconds the current test case has run for */
	DOUBLE			TimeElapsed;
	/** exe +172: the running HuxleyGame.UnitTestCase object (rooted while it runs) */
	UObject*		CurrentTestCase;

	/** exe 0x112716C0 */
	UUnitTestCommandlet()
	{
		if( !HasAnyFlags(RF_ClassDefaultObject) )
		{
			AddToRoot();
		}
	}

	/** exe 0x1126E1E0 */
	void InitializeIntrinsicPropertyValues()
	{
		IsClient		= 1;
		IsEditor		= 0;
		IsServer		= 1;
		LogToConsole	= 0;
		ShowErrorCount	= 1;
		TimeElapsed		= 0.0;
	}

	/** exe 0x11271CB0 */
	virtual INT Main( const FString& Params );
	/** exe 0x1126F3D0 */
	virtual void CreateCustomEngine();

	/** Loads, sets up and runs the Test* functions of a test case (exe 0x11271080). @return 1 if the test case is now running */
	INT InitTestCase( const TCHAR* ClassName );
	/** Starts the next test case, or prints the summary and exits (exe 0x112717C0) */
	INT RunNextTestCase();
	/** Tears down the current test case and starts the next one (exe 0x11271820) */
	INT FinishTestCase();
	/** Prints the summary, closes Testing.log and exits the engine (exe 0x1126F260) */
	INT PrintSummary();

	/** The test case ran for 300 seconds: counts an error and finishes it */
	void OnTimeout();
	/** Ticks the running test case; it returns TRUE from UnitTestCase.Tick when it is done */
	void OnTick( FLOAT DeltaTime );
};

#if SUPPORTS_PRAGMA_PACK
#pragma pack (pop)
#endif

#endif	//#ifndef _PORT3240_AUTOTESTCOMMANDLETS_H
