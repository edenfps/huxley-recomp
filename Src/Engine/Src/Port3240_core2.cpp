/*=============================================================================
	Port3240_core2.cpp: 3240-only Engine natives/members that have no 2007 reference body.
	Written from the 3240 executable (HuxleyMMOGame.exe 2010-06-21), not part of the 2007 reference.

	Contents (exe addresses in the function comments):
		AGameReplicationInfo EncodeMemory family (Webzen anti-cheat value encoding, UnController.cpp:2644..2796)
		AWorldInfo::DestroyNetDriver / DoMemoryTracking
		UEngine::GetLanguage / GetLastMovieName / IsTrialVersion / PlayLoadMapMovie / StopMovie
		AGameInfo::ParseKillMessage
		GetSystemSettings()
		UOnlineProfileSettings::GetProfileSettingMetaData / SetProfileSettingValueFloat
=============================================================================*/

#include "EnginePrivate.h"
#include "EngineGameEngineClasses.h"
#include "FullScreenMovie.h"
#include "UnNet.h"
#include "SystemSettings.h"

/*-----------------------------------------------------------------------------
	Layout checks (3240 exe offsets the code below was ported against).
-----------------------------------------------------------------------------*/

C_ASSERT( STRUCT_OFFSET(AGameReplicationInfo,EncodeMagicNumber) == 596 );	// exe: this + 149 dwords
C_ASSERT( STRUCT_OFFSET(UWorld,NetDriver) == 0xD8 );						// 0x10B74E40: [GWorld+0D8h]
C_ASSERT( STRUCT_OFFSET(UNetDriver,ServerConnection) == 0x58 );				// 0x10B74E40: [NetDriver+58h]
C_ASSERT( STRUCT_OFFSET(AWorldInfo,NetMode) == 816 );						// 0x10BDDC90: WorldInfo + 816
C_ASSERT( STRUCT_OFFSET(UOnlineProfileSettings,ProfileSettings) == 84 );	// 0x10F5E590 / 0x10F5E770
C_ASSERT( STRUCT_OFFSET(UOnlineProfileSettings,DefaultSettings) == 96 );
C_ASSERT( STRUCT_OFFSET(UOnlineProfileSettings,ProfileMappings) == 120 );
C_ASSERT( sizeof(FSettingsPropertyPropertyMetaData) == 52 );
C_ASSERT( sizeof(FOnlineProfileSetting) == 24 );

/*-----------------------------------------------------------------------------
	Globals the exe keeps in the engine/game border.
-----------------------------------------------------------------------------*/

/** Defined by the Huxley game module (recomp ClientTcpLink_Link.cpp, exe 0x123991AC); read by UEngine::IsTrialVersion. */
extern INT g_bIsTrial;

/**
 * Exe 0x123DB52C: set to 1 once the load-map movie has been started by UEngine::PlayLoadMapMovie (0x10A8D630) and cleared by
 * appRequestExit (0x1097B680) when it stops the movie. Other exe readers: 0x1097ECD0, 0x10ACB7E0, 0x10B0DE00, 0x10B40EB0.
 * appRequestExit (0x1097B680, Core UnVcWin32.cpp through GAppRequestExitStopMovieHook below) stops the movie and clears it.
 * Other exe readers: UnClient.cpp (0x10B0DE00), UnGame.cpp (0x10ACB7E0), UnPlayer.cpp (0x10B40EB0), the error exit 0x1097ECD0 (same stop).
 */
UBOOL GHuxleyLoadMapMovieStarted = FALSE;

/** exe 0x1097B680 / 0x1097ECD0: stop the full screen movie (GameThreadStopMovie(0, FALSE, TRUE)) and clear the flag. */
static void Port3240_StopMovieForExit()
{
	if( GFullScreenMovie )
	{
		GFullScreenMovie->GameThreadStopMovie( 0.0f, FALSE, TRUE );
		GHuxleyLoadMapMovieStarted = FALSE;
	}
}
extern void (*GAppRequestExitStopMovieHook)();
static struct FPort3240ExitHookInstaller
{
	FPort3240ExitHookInstaller() { GAppRequestExitStopMovieHook = Port3240_StopMovieForExit; }
} GPort3240ExitHookInstaller;
/** Core FOutputDeviceWindowsError::HandleError (retail 0x109DD240) writes the Huxley bug report and starts the reporter through these
 *  (Engine Port3240_ui.cpp: appCreateBugReport 0x10A2FA60, appLaunchBugReporter 0x10A2F960). */
extern UBOOL appCreateBugReport(const FString& Filename, const FString& Description, const FString& MapName, const FString& PlayerName, const FVector& PlayerLocation);
extern UBOOL appLaunchBugReporter(const FString& BugReporterApp, const FString& ReportFilename, const FString& LogFilename, const FString& ScreenShotDir, INT WaitTime, const FString& DumpFilename);
extern UBOOL (*GAppCreateBugReportHook)( const FString& Filename, const FString& Description, const FString& MapName, const FString& PlayerName, const FVector& PlayerLocation );
extern UBOOL (*GAppLaunchBugReporterHook)( const FString& BugReporterApp, const FString& ReportFilename, const FString& LogFilename, const FString& ScreenShotDir, INT WaitTime, const FString& DumpFilename );
static struct FPort3240BugReportHookInstaller
{
	FPort3240BugReportHookInstaller() { GAppCreateBugReportHook = appCreateBugReport; GAppLaunchBugReporterHook = appLaunchBugReporter; }
} GPort3240BugReportHookInstaller;
/** Exe 0x123DB530 (GMovieCanvas): the latest UI canvas FViewport::Draw (0x10B0DE00) hands to the render thread while the load-map movie plays
 *  (swapped in by render command 0x10B0C050); the Bink PumpMovie (0x10A49320) flushes it over each movie frame and StopCurrentAndPlayNext (0x10A48CB0) frees it. */
FCanvas* GHuxleyMovieCanvas = NULL;
/** exe 0x123DA1F0: set by FEngineLoop::Init when it started the startup movies; UGameEngine::Tick stops the player when they end. */
UBOOL GHuxleyStartupMovieStarted = FALSE;

/*-----------------------------------------------------------------------------
	GetSystemSettings (the project-provided singleton accessor)
-----------------------------------------------------------------------------*/

/**
 * The exe's object sits at 0x123DA2B0 and is constructed by static initialisation (the accessor itself is just the address);
 * a function-local static is the engine-documented pattern and is constructed at first use (also during static construction).
 */
FSystemSettings& GetSystemSettings()
{
	static FSystemSettings SystemSettingsSingleton;
	return SystemSettingsSingleton;
}

/*-----------------------------------------------------------------------------
	AGameReplicationInfo EncodeMemory (Webzen anti-cheat). Values are stored multiplied by a per-type magic number
	(EncodeMagicNumber[emType], replicated) so that they cannot be found/edited as plain ints/floats in memory.
-----------------------------------------------------------------------------*/

// PORT3240: retail assert texts say "UCONST_ENCODE_MAX > emType" / "MAGIC_MIN <= ..." (0x11DA8068..), so use those names.
// UCONST_ENCODE_MAX (8) comes from EngineClasses.h.
#define MAGIC_MIN	200
#define MAGIC_MAX	5000

// PORT3240: retail (e.g. 0x10BD7D52) expands the stock check() macro: IsDebuggerPresent -> appFailAssertFuncDebug,
// debug break, appFailAssertFunc. appFailAssert is that macro, with retail's __FILE__/__LINE__ spelled out.
#define HX_ASSERT_LINE( Expr, Line ) \
	if( !(Expr) ) appFailAssert( #Expr, ".\\Src\\UnController.cpp", Line );

/** 0x10BDEE40 (UnController.cpp:2644): fresh random magic numbers in [200, 5000], then log them. */
void AGameReplicationInfo::InitEncodeMemory()
{
	for( INT nArray = 0; nArray < UCONST_ENCODE_MAX; nArray++ )
	{
		EncodeMagicNumber[nArray] = appRand() % (MAGIC_MAX - MAGIC_MIN + 1) + MAGIC_MIN;
		HX_ASSERT_LINE( MAGIC_MIN <= EncodeMagicNumber[nArray] && MAGIC_MAX >= EncodeMagicNumber[nArray], 2644 );
	}
	LogEncodeMagicNumber();
}

/** 0x10BDDC90: dumps the magic numbers (called by InitEncodeMemory and by ReplicatedEvent('EncodeMagicNumber')). */
void AGameReplicationInfo::LogEncodeMagicNumber()
{
	if( !GWorld )
	{
		GLog->Logf( NAME_HuxleyEncodeMemory, TEXT(">>> Encode memory... World is NULL!") );
		return;
	}
	AWorldInfo* WI = GWorld->GetWorldInfo();
	if( !WI )
	{
		GLog->Logf( NAME_HuxleyEncodeMemory, TEXT(">>> Encode memory... WorldInfo is NULL!") );
		return;
	}

	FString NetModeName = TEXT("UnKnown");
	switch( WI->NetMode )
	{
		case 0: NetModeName = TEXT("Standalone");		break;
		case 1: NetModeName = TEXT("DedicatedServer");	break;
		case 2: NetModeName = TEXT("ListenServer");		break;
		case 3: NetModeName = TEXT("Client");			break;
		default: break;
	}
	GLog->Logf( NAME_HuxleyEncodeMemory, TEXT(">>> Encode memory MagicNumber... (%s)"), *NetModeName );
	for( INT nArray = 0; nArray < UCONST_ENCODE_MAX; nArray++ )
	{
		GLog->Logf( NAME_HuxleyEncodeMemory, TEXT("   [%d] %d"), nArray, EncodeMagicNumber[nArray] );
	}
}

/** 0x10BD7D40 (UnController.cpp:2689). */
INT AGameReplicationInfo::EncodeNumInt( BYTE emType )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2689 );
	HX_ASSERT_LINE( 0 < EncodeMagicNumber[emType], 2690 );
	return EncodeMagicNumber[emType];
}

/** 0x10BD7E10 (UnController.cpp:2698). */
FLOAT AGameReplicationInfo::EncodeNumFloat( BYTE emType )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2698 );
	HX_ASSERT_LINE( 0 < EncodeMagicNumber[emType], 2699 );
	return (FLOAT)EncodeMagicNumber[emType];
}

/** 0x10BD7EE0: nEncode = nValue * Magic. */
void AGameReplicationInfo::SetEncodeInt( BYTE emType, INT& nEncode, const INT nValue )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2706 );
	nEncode = nValue * EncodeMagicNumber[emType];
}

/** 0x10BD7F60: nEncode / Magic. */
INT AGameReplicationInfo::GetEncodeInt( BYTE emType, INT nEncode )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2713 );
	return nEncode / EncodeMagicNumber[emType];
}

/** 0x10BD7FE0: nEncode = Magic * (nEncode / Magic + nValue). */
void AGameReplicationInfo::AddEncodeInt( BYTE emType, INT& nEncode, const INT nValue )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2720 );
	const INT Magic = EncodeMagicNumber[emType];
	nEncode = Magic * (nValue + nEncode / Magic);
}

/** 0x10BD8070: nEncode = Magic * (nEncode / Magic - nValue). */
void AGameReplicationInfo::SubEncodeInt( BYTE emType, INT& nEncode, const INT nValue )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2728 );
	const INT Magic = EncodeMagicNumber[emType];
	nEncode = Magic * (nEncode / Magic - nValue);
}

/** 0x10BD8100: nEncode = (nValue * Magic) * (nEncode / Magic). */
void AGameReplicationInfo::MultiplyEncodeInt( BYTE emType, INT& nEncode, const INT nValue )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2736 );
	const INT Magic = EncodeMagicNumber[emType];
	nEncode = nValue * Magic * (nEncode / Magic);
}

/** 0x10BD8190: nEncode = Magic * (nEncode / Magic / nValue). */
void AGameReplicationInfo::DivideEncodeInt( BYTE emType, INT& nEncode, const INT nValue )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2744 );
	const INT Magic = EncodeMagicNumber[emType];
	nEncode = Magic * (nEncode / Magic / nValue);
}

/** 0x10BD8220: fEncode = (FLOAT)Magic * fValue. */
void AGameReplicationInfo::SetEncodeFloat( BYTE emType, FLOAT& fEncode, const FLOAT fValue )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2753 );
	fEncode = (FLOAT)EncodeMagicNumber[emType] * fValue;
}

/** 0x10BD82B0: fEncode / (FLOAT)Magic. */
FLOAT AGameReplicationInfo::GetEncodeFloat( BYTE emType, FLOAT fEncode )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2761 );
	return fEncode / (FLOAT)EncodeMagicNumber[emType];
}

/** 0x10BD8330: fEncode = ((fEncode / Magic) + nValue) * Magic (all single precision). */
void AGameReplicationInfo::AddEncodeFloat( BYTE emType, FLOAT& nEncode, const FLOAT nValue )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2769 );
	const FLOAT Magic = (FLOAT)EncodeMagicNumber[emType];
	nEncode = ((nEncode / Magic) + nValue) * Magic;
}

/** 0x10BD83C0. */
void AGameReplicationInfo::SubEncodeFloat( BYTE emType, FLOAT& nEncode, const FLOAT nValue )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2778 );
	const FLOAT Magic = (FLOAT)EncodeMagicNumber[emType];
	nEncode = ((nEncode / Magic) - nValue) * Magic;
}

/** 0x10BD8450. */
void AGameReplicationInfo::MultiplyEncodeFloat( BYTE emType, FLOAT& nEncode, const FLOAT nValue )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2787 );
	const FLOAT Magic = (FLOAT)EncodeMagicNumber[emType];
	nEncode = ((nEncode / Magic) * nValue) * Magic;
}

/** 0x10BD84E0. */
void AGameReplicationInfo::DivideEncodeFloat( BYTE emType, FLOAT& nEncode, const FLOAT nValue )
{
	HX_ASSERT_LINE( UCONST_ENCODE_MAX > emType, 2796 );
	const FLOAT Magic = (FLOAT)EncodeMagicNumber[emType];
	nEncode = ((nEncode / Magic) / nValue) * Magic;
}

/*-----------------------------------------------------------------------------
	AWorldInfo
-----------------------------------------------------------------------------*/

/**
 * 0x10B74E40 (called by execDestroyNetDriver 0x10A68A40): closes the client's server connection and forgets GWorld's NetDriver.
 * Note the exe ignores 'this' and works on GWorld; the driver object itself is NOT destroyed here.
 */
void AWorldInfo::DestroyNetDriver()
{
	if( GWorld->NetDriver )
	{
		if( GWorld->NetDriver->ServerConnection )
		{
			GWorld->NetDriver->ServerConnection->Close();	// 0x10B45C70 (logs "Close %s %s %s", closes channels, marks closed)
		}
		GWorld->NetDriver = NULL;
	}
}

/**
 * exec thunk 0x10A68B50 calls virtual slot 200 of AWorldInfo.
 * Retail slot 200 = 0x10ACF7F0 (vtable 0x11D80A98; slots 198 / 199 = GetLocalURL / GetAddressURL match ours): logs "**** MemLeakCheck ****" and
 * runs the console command MemLeakCheck.
 */
void AWorldInfo::DoMemoryTracking()
{
	GLog->Logf( TEXT("**** MemLeakCheck ****") );
	GEngine->Exec( TEXT("MemLeakCheck"), *GLog );
}

/*-----------------------------------------------------------------------------
	AGameInfo::ParseKillMessage (0x10BBE880; exec 0x10A855A0)
-----------------------------------------------------------------------------*/

/**
 * Replaces the first "%k" with the killer and then the first "%o" with the victim in DeathMessage. Quirk kept from the exe: the
 * returned string is only assigned when a token is found (a message without %k and %o returns the empty string).
 */
FString AGameInfo::ParseKillMessage( const FString& KillerName, const FString& VictimName, const FString& DeathMessage )
{
	FString Result;
	FString Str = DeathMessage;

	const TCHAR* Found = appStrstr( *Str, TEXT("%k") );
	if( Found )
	{
		const INT Pos = (INT)(Found - *Str);
		if( Pos != -1 )
		{
			Result = Str.Left( Pos );
			Result += *KillerName;
			Result += Str.Right( Str.Len() - Pos - 2 );
			Str = Result;
		}
	}

	Found = appStrstr( *Str, TEXT("%o") );
	if( Found )
	{
		const INT Pos = (INT)(Found - *Str);
		if( Pos != -1 )
		{
			Result = Str.Left( Pos );
			Result += *VictimName;
			Result += Str.Right( Str.Len() - Pos - 2 );
		}
	}
	return Result;
}

/*-----------------------------------------------------------------------------
	UEngine natives
-----------------------------------------------------------------------------*/

/** 0x10A87660 / execGetLanguage 0x10A8B7F0: the exe's language accessor is the constant "int" (UObject::GetLanguage). */
FString UEngine::GetLanguage()
{
	return FString( UObject::GetLanguage() );
}

/** 0x10A87620 / execGetLastMovieName 0x10A8B720: GFullScreenMovie->GameThreadGetLastMovieName(), "" without a movie system. */
FString UEngine::GetLastMovieName()
{
	if( GFullScreenMovie )
	{
		return GFullScreenMovie->GameThreadGetLastMovieName();
	}
	return FString( TEXT("") );
}

/** execIsTrialVersion 0x10A7E8D0: g_bIsTrial (exe 0x123991AC, defined by the game module). */
UBOOL UEngine::IsTrialVersion()
{
	return g_bIsTrial;
}

/**
 * 0x10A8D630 (execPlayLoadMapMovie 0x10A8E040): if no movie is playing, picks a random entry of the [FullScreenMovie]
 * LoadMapMovies lines of the engine ini and starts it looping from memory (mode 129), unless -NoLoadingMovie is on the command line.
 */
UBOOL UEngine::PlayLoadMapMovie()
{
	UBOOL bStarted = FALSE;
	if( GFullScreenMovie && !GFullScreenMovie->GameThreadIsMoviePlaying( TEXT("") ) )
	{
		TMultiMap<FString,FString>* Section = GConfig->GetSectionPrivate( TEXT("FullScreenMovie"), FALSE, TRUE, GEngineIni );
		if( Section )
		{
			TArray<FString> Movies;
			for( TMultiMap<FString,FString>::TIterator It(*Section); It; ++It )
			{
				if( appStricmp( *It.Key(), TEXT("LoadMapMovies") ) == 0 )
				{
					Movies.AddItem( It.Value() );
				}
			}
			if( Movies.Num() > 0 && !ParseParam( appCmdLine(), TEXT("NoLoadingMovie") ) )
			{
				const INT Pick = appRand() % Movies.Num();
				GFullScreenMovie->GameThreadPlayMovie( (EMovieMode)129, *Movies(Pick), 0 );	// 129 == MM_LoopFromMemory
				bStarted = TRUE;
				GHuxleyLoadMapMovieStarted = TRUE;
			}
		}
	}
	return bStarted;
}

/** execStopMovie 0x10A7E850: the bDelayStopUntilGameHasRendered parameter is read but ignored; the stop is always (0.0, no wait, force). */
void UEngine::StopMovie( UBOOL bDelayStopUntilGameHasRendered )
{
	if( GFullScreenMovie )
	{
		GFullScreenMovie->GameThreadStopMovie( 0.0f, FALSE, TRUE );
	}
}

/*-----------------------------------------------------------------------------
	UOnlineProfileSettings
-----------------------------------------------------------------------------*/

/** 0x10F5F090 (vtable slot 81): copies the ProfileMappings entry named SettingName into MetaData. */
UBOOL UOnlineProfileSettings::GetProfileSettingMetaData( FName SettingName, FSettingsPropertyPropertyMetaData& MetaData )
{
	for( INT Index = 0; Index < ProfileMappings.Num(); Index++ )
	{
		const FSettingsPropertyPropertyMetaData& Mapping = ProfileMappings(Index);
		if( Mapping.Name == SettingName )
		{
			MetaData.Id = Mapping.Id;
			MetaData.Name = Mapping.Name;
			MetaData.MappingType = Mapping.MappingType;
			MetaData.ValueMappings = Mapping.ValueMappings;
			MetaData.PredefinedValues = Mapping.PredefinedValues;
			MetaData.MinVal = Mapping.MinVal;
			MetaData.MaxVal = Mapping.MaxVal;
			MetaData.RangeIncrement = Mapping.RangeIncrement;
			return TRUE;
		}
	}
	return FALSE;
}

/**
 * 0x10F5E770 (vtable slot 84; its Int twin is 0x10F5E590 slot 83): sets a raw/ranged profile setting to a float.
 * Behaviour kept from the exe: when the setting is mapped and a default exists but ProfileSettings has no entry yet, the default
 * entry is copied into ProfileSettings with the new float written into that copy and the search then continues
 * with the next mapping (so that call returns FALSE unless a later mapping also matches).
 */
UBOOL UOnlineProfileSettings::SetProfileSettingValueFloat( INT ProfileSettingId, FLOAT Value )
{
	for( INT MapIndex = 0; MapIndex < ProfileMappings.Num(); MapIndex++ )
	{
		const FSettingsPropertyPropertyMetaData& MetaData = ProfileMappings(MapIndex);
		if( MetaData.Id != ProfileSettingId )
		{
			continue;
		}

		// Find the setting in ProfileSettings
		INT SettingIndex = INDEX_NONE;
		for( INT Index2 = 0; Index2 < ProfileSettings.Num(); Index2++ )
		{
			if( ProfileSettings(Index2).ProfileSetting.PropertyId == ProfileSettingId )
			{
				SettingIndex = Index2;
				break;
			}
		}

		if( SettingIndex == INDEX_NONE )
		{
			// Not set yet: seed it from the defaults (copy with the new float written into the copy), then keep searching.
			for( INT Index2 = 0; Index2 < DefaultSettings.Num(); Index2++ )
			{
				if( DefaultSettings(Index2).ProfileSetting.PropertyId == ProfileSettingId )
				{
					FOnlineProfileSetting NewSetting;
					appMemzero( &NewSetting, sizeof(NewSetting) );
					NewSetting.Owner = DefaultSettings(Index2).Owner;
					NewSetting.ProfileSetting.PropertyId = DefaultSettings(Index2).ProfileSetting.PropertyId;
					NewSetting.ProfileSetting.Data = DefaultSettings(Index2).ProfileSetting.Data;	// deep copy
					NewSetting.ProfileSetting.Data.SetData( Value );
					ProfileSettings.AddItem( NewSetting );
					break;
				}
			}
			continue;
		}

		if( MetaData.MappingType != PVMT_RawValue && MetaData.MappingType != PVMT_Ranged )
		{
			debugf( TEXT("SetProfileSettingValue(%d) did not find a valid MappingType"), ProfileSettingId );
			return FALSE;
		}
		ProfileSettings(SettingIndex).ProfileSetting.Data.SetData( Value );
		return TRUE;
	}
	return FALSE;
}
