/*=============================================================================
	Port3240_AutoTest.cpp: UAutoTestCommandlet / UUnitTestCommandlet of the Huxley 3240 exe (AutoTest.cpp, package HuxleyGame).
	Written from the 3240 executable (HuxleyMMOGame.exe); not part of the 2007 reference.
=============================================================================*/

#include "EnginePrivate.h"
#include "EngineGameEngineClasses.h"
#include "Port3240_AutoTestCommandlets.h"

// The exe's classes have these exact sizes
C_ASSERT( sizeof(UAutoTestCommandlet) == 172 );
C_ASSERT( sizeof(UUnitTestCommandlet) == 176 );
C_ASSERT( STRUCT_OFFSET(UAutoTestCommandlet,bCurrentTestFailed) == 132 );
C_ASSERT( STRUCT_OFFSET(UAutoTestCommandlet,TestLevels) == 148 );
C_ASSERT( STRUCT_OFFSET(UAutoTestCommandlet,TimeElapsed) == 164 );
C_ASSERT( STRUCT_OFFSET(UUnitTestCommandlet,TestCases) == 148 );
C_ASSERT( STRUCT_OFFSET(UUnitTestCommandlet,TimeElapsed) == 164 );
C_ASSERT( STRUCT_OFFSET(UUnitTestCommandlet,CurrentTestCase) == 172 );
// UUnitTestCase's first script property (TestMap) follows the UObject members
C_ASSERT( sizeof(UObject) == 68 );

/*-----------------------------------------------------------------------------
	Shared state (exe globals 0x123F04D4, 0x123F1D6C..0x123F1D80, 0x123F1568).
-----------------------------------------------------------------------------*/

UBOOL					GUseDummyViewport		= FALSE;
UBOOL					GTestRunning			= FALSE;
FOutputDeviceFile*		GTestLog				= NULL;
TCHAR					GTestIniFilename[1024]	= TEXT("");
UAutoTestCommandlet*	GAutoTestCommandlet		= NULL;
UUnitTestCommandlet*	GUnitTestCommandlet		= NULL;

/**
 * Logs a line of test output (exe 0x1126E960).
 *
 * PORT3240 note: the exe passes the text itself as the format string of GWarn->Logf; "%s" is used here so a '%' in a
 * message cannot be misread as a format.
 */
void appTestLog( EName Event, const TCHAR* Str )
{
	if( !FName::SafeSuppressed(Event) )
	{
		GWarn->Logf( Event, TEXT("%s"), Str );
	}
	if( !GIsUCC && GLogConsole )
	{
		GLogConsole->Log( Event, Str );
	}
	if( GTestLog != NULL )
	{
		GTestLog->Log( Event, Str );
	}
}

/*-----------------------------------------------------------------------------
	Helpers shared by both commandlets.
-----------------------------------------------------------------------------*/

/**
 * Creates the GameEngine for a test commandlet (exe 0x1126EF40 / 0x1126F3D0, identical but for the source lines).
 * Forces the null renderer through the command line and the dummy viewport hook.
 */
static void CreateHuxleyTestEngine()
{
	// GCmdLine holds 4096 characters here (the exe's buffer is 1024)
	appStrcat( const_cast<TCHAR*>(appCmdLine()), 4096, TEXT(" -NULLRENDERER -NORC") );

	if( GIsEditor )
	{
		// the exe asserts here (check(0)): these commandlets only run as the game
		check(0);
	}
	else
	{
		UClass* EngineClass = UObject::StaticLoadClass( UGameEngine::StaticClass(), NULL, TEXT("engine-ini:Engine.Engine.GameEngine"), NULL, LOAD_None, NULL );
		GEngine = ConstructObject<UEngine>( EngineClass );
	}

	if( ParseParam( appCmdLine(), TEXT("nosound") ) || GIsBenchmarking )
	{
		GEngine->bUseSound = FALSE;
	}
	GUseDummyViewport = TRUE;

	check(GEngine);
	debugf( TEXT("Initializing Engine...") );
	GEngine->Init();
	debugf( TEXT("Initializing Engine Completed") );
}

/**
 * The main loop the commandlets run: an inlined copy of the engine loop (exe 0x11270920 / 0x11271CB0).
 * The commandlet type provides OnTimeout() (the current test ran for 300 seconds) and OnTick(DeltaTime) (called after the engine ticked).
 */
template<class CommandletType>
static void RunTestMainLoop( CommandletType* Commandlet )
{
	GIsRunning = TRUE;
	GIsRequestingExit = FALSE;

	// Used by the .com wrapper to notify that the Ctrl-C handler was triggered
	FEvent* ComWrapperShutdownEvent = GSynchronizeFactory->CreateSynchEvent( TRUE, TEXT("ComWrapperShutdown") );

	DOUBLE LastTime = appSeconds();
	while( GIsRunning && !GIsRequestingExit )
	{
		DOUBLE CurrentTime = appSeconds();
		// time never runs backwards
		if( LastTime >= CurrentTime )
		{
			CurrentTime = LastTime;
		}
		const DOUBLE DeltaTime = CurrentTime - LastTime;
		Commandlet->TimeElapsed += DeltaTime;
		if( Commandlet->TimeElapsed >= 300.0 )
		{
			Commandlet->OnTimeout();
		}

		GEngine->Tick( (FLOAT)DeltaTime );
		Commandlet->OnTick( (FLOAT)DeltaTime );
		LastTime = CurrentTime;

		// honour the engine's max tick rate
		const FLOAT MaxTickRate = GEngine->GetMaxTickRate( (FLOAT)Max(DeltaTime,0.001), TRUE );
		if( MaxTickRate > 0.f )
		{
			const FLOAT SleepTime = (FLOAT)(1.0 / MaxTickRate - (appSeconds() - CurrentTime));
			appSleep( SleepTime > 0.f ? SleepTime : 0.f );
		}

		// See if the Ctrl-C handler of the .com wrapper asked us to exit
		if( ComWrapperShutdownEvent->Wait(0) == TRUE )
		{
			GIsRequestingExit = TRUE;
		}
	}

	GSynchronizeFactory->Destroy( ComWrapperShutdownEvent );
	GIsRunning = FALSE;
}

/** Opens Testing.log and DefaultTest.ini, clears the counters and prints the header (the part both Mains start with) */
static FString BeginTestRun()
{
	FString LogFilename = FString::Printf( TEXT("%sTesting.log"), *appGameLogDir() );
	GTestLog = new FOutputDeviceFile( *LogFilename );
	appSprintf( GTestIniFilename, TEXT("%sDefaultTest.ini"), *appGameConfigDir() );
	return LogFilename;
}

/*-----------------------------------------------------------------------------
	UAutoTestCommandlet
-----------------------------------------------------------------------------*/

/** Starts the level (exe 0x1126F7E0). */
INT UAutoTestCommandlet::InitTestLevel( const TCHAR* LevelName )
{
	bCurrentTestFailed = FALSE;
	appTestLog( NAME_Log, *FString::Printf( TEXT("Test Level : %s..."), LevelName ) );
	// PORT3240: the exe calls the script event WorldInfo.ServerTravel(LevelName) (name constant at 0x123D8468)
	GWorld->GetWorldInfo()->eventServerTravel( FString(LevelName) );
	TimeElapsed = 0.0;
	return 1;
}

/** Starts the next level, or the summary when all were run (exe 0x11270710). */
INT UAutoTestCommandlet::RunNextTestLevel()
{
	if( NextTestLevel >= TestLevels.Num() )
	{
		return PrintSummary();
	}
	INT Result;
	do
	{
		const FString& LevelName = TestLevels(NextTestLevel++);
		Result = InitTestLevel( *LevelName );
		if( Result )
		{
			break;
		}
	}
	while( NextTestLevel < TestLevels.Num() );
	if( Result )
	{
		return Result;
	}
	return PrintSummary();
}

/** exe 0x1126F0F0 */
INT UAutoTestCommandlet::PrintSummary()
{
	appTestLog( NAME_Log, TEXT("") );
	appTestLog( NAME_Log, TEXT("----------------- Test Summary -----------------") );
	appTestLog( NAME_Log, *FString::Printf( TEXT("%d/%d testcases failed"), NumFailedTests, TestLevels.Num() ) );
	appTestLog( NAME_Log, *FString::Printf( TEXT("%d errors, %d warnings"), NumErrors, NumWarnings ) );
	GAutoTestCommandlet = NULL;
	GTestRunning = FALSE;
	GTestLog->TearDown();
	return GEngine->Exec( TEXT("EXIT"), *GLog );
}

/** exe 0x11270790 */
void UAutoTestCommandlet::FinishTestLevel()
{
	UAutoTestCommandlet* Commandlet = GAutoTestCommandlet;
	if( Commandlet != NULL )
	{
		GTestLog->Flush();
		Commandlet->RunNextTestLevel();
	}
}

/** The level ran for 300 seconds (inlined in the exe's loop, 0x11270E18) */
void UAutoTestCommandlet::OnTimeout()
{
	appTestLog( NAME_Error, TEXT("Test Timeout") );
	NumErrors++;
	if( !bCurrentTestFailed )
	{
		NumFailedTests++;
	}
	bCurrentTestFailed = TRUE;
	GTestLog->Flush();
	RunNextTestLevel();
}

/** Nothing to do per frame for AutoTest */
void UAutoTestCommandlet::OnTick( FLOAT DeltaTime )
{
}

/**
 * exe 0x1126EF40
 */
void UAutoTestCommandlet::CreateCustomEngine()
{
	CreateHuxleyTestEngine();
}

/**
 * exe 0x11270920
 *
 * @param Params the rest of the command line: names of test levels. Without any, the [TESTING] TestLevel list of DefaultTest.ini is used.
 */
INT UAutoTestCommandlet::Main( const FString& Params )
{
	const FString LogFilename = BeginTestRun();

	NumWarnings = 0;
	NumErrors = 0;
	NumFailedTests = 0;
	NextTestLevel = 0;
	GAutoTestCommandlet = this;
	GTestRunning = TRUE;
	GIsGame = !GIsEditor;

	appTestLog( NAME_Log, *FString::Printf( TEXT("----------------- Test Started at %s -----------------"), appTimestamp() ) );

	// Every token that names a package is a level to test
	TArray<FString> Tokens;
	TArray<FString> Switches;
	UCommandlet::ParseCommandLine( *Params, Tokens, Switches );
	for( INT TokenIndex = 0; TokenIndex < Tokens.Num(); TokenIndex++ )
	{
		FString PackageFilename;
		if( GPackageFileCache->FindPackageFile( *Tokens(TokenIndex), NULL, PackageFilename, NULL ) )
		{
			new(TestLevels) FString( Tokens(TokenIndex) );
		}
	}
	// No levels on the command line: use the ini
	if( Tokens.Num() == 0 )
	{
		GConfig->GetArray( TEXT("TESTING"), TEXT("TestLevel"), TestLevels, GTestIniFilename );
	}

	if( TestLevels.Num() > 0 )
	{
		RunNextTestLevel();
		RunTestMainLoop( this );
	}
	else
	{
		if( !FName::SafeSuppressed(NAME_Warning) )
		{
			GLog->Logf( NAME_Warning, TEXT("No test level found") );
		}
		PrintSummary();
	}
	return 0;
}

/*-----------------------------------------------------------------------------
	UUnitTestCommandlet
-----------------------------------------------------------------------------*/

/** UUnitTestCase::StaticClass() (the exe caches it in 0x123F1D80); defined in the recomp HuxleyGame slice 16 */
extern UClass* Port3240_UnitTestCaseClass();
static UClass* GetUnitTestCaseClass()
{
	return Port3240_UnitTestCaseClass();
}

/** Parameters of the script event UnitTestCase.Tick */
struct FUnitTestCaseTickParms
{
	FLOAT	DeltaTime;
	UBOOL	ReturnValue;
};

/** Starts the test case (exe 0x11271080). */
INT UUnitTestCommandlet::InitTestCase( const TCHAR* ClassName )
{
	GLog->Logf( TEXT("InitTestCase %s"), ClassName );

	UClass* TestClass = UObject::StaticLoadClass( GetUnitTestCaseClass(), NULL, ClassName, NULL, LOAD_None, NULL );
	if( TestClass == NULL )
	{
		if( !FName::SafeSuppressed(NAME_Warning) )
		{
			GLog->Logf( NAME_Warning, TEXT("Cannot find TestCase %s"), ClassName );
		}
		return 0;
	}

	CurrentTestCase = ConstructObject<UObject>( TestClass, GetTransientPackage() );
	check(CurrentTestCase);
	CurrentTestCase->AddToRoot();
	bCurrentTestFailed = FALSE;
	appTestLog( NAME_Log, *FString::Printf( TEXT("TestCase : %s..."), ClassName ) );

	// UUnitTestCase::TestMap (the first script property, right after the UObject members)
	FName& TestMap = *(FName*)((BYTE*)CurrentTestCase + sizeof(UObject));
	if( TestMap != NAME_None )
	{
		UGameEngine* GameEngine = CastChecked<UGameEngine>( GEngine );
		FURL URL( NULL );
		URL.Map = TestMap.ToString();
		FString Error;
		GameEngine->LoadMap( URL, NULL, Error );
		// PORT3240: the exe only checks for a world, it ignores LoadMap's result and Error
		if( GWorld == NULL )
		{
			appTestLog( NAME_Error, *FString::Printf( TEXT("Cannot load map : %s"), *TestMap.ToString() ) );
			CurrentTestCase = NULL;
			return 0;
		}
	}

	// UUnitTestCase::eventSetup
	CurrentTestCase->ProcessEvent( CurrentTestCase->FindFunctionChecked( FName(TEXT("Setup")) ), NULL );

	// Run every function whose name starts with "Test"
	for( TFieldIterator<UFunction> It(TestClass); It; ++It )
	{
		if( appStricmp( *It->GetName().Left(4), TEXT("Test") ) == 0 )
		{
			CurrentTestCase->ProcessEvent( *It, NULL );
		}
	}
	TimeElapsed = 0.0;
	return 1;
}

/** Starts the next test case, or the summary when all were run (exe 0x112717C0). */
INT UUnitTestCommandlet::RunNextTestCase()
{
	if( NextTestCase >= TestCases.Num() )
	{
		return PrintSummary();
	}
	INT Result;
	do
	{
		const FString& ClassName = TestCases(NextTestCase++);
		Result = InitTestCase( *ClassName );
		if( Result )
		{
			break;
		}
	}
	while( NextTestCase < TestCases.Num() );
	if( Result )
	{
		return Result;
	}
	return PrintSummary();
}

/** Tears the current test case down and starts the next (exe 0x11271820). */
INT UUnitTestCommandlet::FinishTestCase()
{
	// UUnitTestCase::eventTearDown
	CurrentTestCase->ProcessEvent( CurrentTestCase->FindFunctionChecked( FName(TEXT("TearDown")) ), NULL );
	GLog->Logf( TEXT("FinishTestCase %s"), *CurrentTestCase->GetClass()->GetName() );
	CurrentTestCase->RemoveFromRoot();
	CurrentTestCase->ConditionalBeginDestroy();
	CurrentTestCase = NULL;
	GTestLog->Flush();
	return RunNextTestCase();
}

/** exe 0x1126F260 */
INT UUnitTestCommandlet::PrintSummary()
{
	appTestLog( NAME_Log, TEXT("") );
	appTestLog( NAME_Log, TEXT("----------------- Test Summary -----------------") );
	appTestLog( NAME_Log, *FString::Printf( TEXT("%d/%d testcases failed"), NumFailedTests, TestCases.Num() ) );
	appTestLog( NAME_Log, *FString::Printf( TEXT("%d errors, %d warnings"), NumErrors, NumWarnings ) );
	GUnitTestCommandlet = NULL;
	GTestRunning = FALSE;
	GTestLog->TearDown();
	return GEngine->Exec( TEXT("EXIT"), *GLog );
}

/** The test case ran for 300 seconds (exe 0x11271F6A) */
void UUnitTestCommandlet::OnTimeout()
{
	appTestLog( NAME_Error, TEXT("Test Timeout") );
	NumErrors++;
	if( !bCurrentTestFailed )
	{
		NumFailedTests++;
	}
	bCurrentTestFailed = TRUE;
	FinishTestCase();
}

/** Ticks the test case if it probes Tick, finishing it when UnitTestCase.Tick returns TRUE (exe 0x11271FC1) */
void UUnitTestCommandlet::OnTick( FLOAT DeltaTime )
{
	// PORT3240: the exe does not check for NULL here (a timeout of the last test case would crash it)
	if( CurrentTestCase != NULL && CurrentTestCase->IsProbing( NAME_Tick ) )
	{
		FUnitTestCaseTickParms Parms;
		Parms.DeltaTime = DeltaTime;
		Parms.ReturnValue = FALSE;
		CurrentTestCase->ProcessEvent( CurrentTestCase->FindFunctionChecked( FName(TEXT("Tick")) ), &Parms );
		if( Parms.ReturnValue )
		{
			FinishTestCase();
		}
	}
}

/** exe 0x1126F3D0 */
void UUnitTestCommandlet::CreateCustomEngine()
{
	CreateHuxleyTestEngine();
}

/**
 * exe 0x11271CB0
 *
 * @param Params unused: the test cases come from [TESTING] TestCase of DefaultTest.ini
 */
INT UUnitTestCommandlet::Main( const FString& Params )
{
	const FString LogFilename = BeginTestRun();

	NumWarnings = 0;
	NumErrors = 0;
	NumFailedTests = 0;
	NextTestCase = 0;
	GUnitTestCommandlet = this;
	GTestRunning = TRUE;
	GIsGame = !GIsEditor;

	appTestLog( NAME_Log, *FString::Printf( TEXT("----------------- Test Started at %s -----------------"), appTimestamp() ) );

	GConfig->GetArray( TEXT("TESTING"), TEXT("TestCase"), TestCases, GTestIniFilename );

	if( TestCases.Num() > 0 )
	{
		RunNextTestCase();
		RunTestMainLoop( this );
	}
	else
	{
		if( !FName::SafeSuppressed(NAME_Warning) )
		{
			GLog->Logf( NAME_Warning, TEXT("No test case found") );
		}
		PrintSummary();
	}
	return 0;
}

IMPLEMENT_CLASS(UAutoTestCommandlet)
IMPLEMENT_CLASS(UUnitTestCommandlet)
