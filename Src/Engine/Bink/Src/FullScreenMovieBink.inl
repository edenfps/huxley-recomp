/*=============================================================================
	FullScreenMovieBink.inl: Fullscreen movie playback support using Bink codec
	Copyright 1998-2011 Epic Games, Inc. All Rights Reserved.

	PORT3240: ported function by function from HuxleyMMOGame.exe (FFullScreenMovieBink 0x10A47A00 .. 0x10A4BA60). Retail log texts and the order of
	operations are kept; Gears-only features the exe lacks (overlays, pause, mute, hide rendering, DLC/LOC movie lookup, async decode, console code) are gone.
=============================================================================*/

#if USE_BINK_CODEC

#include "FullScreenMovieBink.h"
#include "EngineSoundClasses.h"
#include "EngineAudioDeviceClasses.h"
#include "UnSubtitleManager.h"
#include "SubtitleStorage.h"
#include "UnAudio.h"
#include "UnAudioEffect.h"
#include "Localization.h"
#include "EngineUserInterfaceClasses.h"

/*-----------------------------------------------------------------------------
	FFullScreenMovieBink
-----------------------------------------------------------------------------*/

/** Remembers which thread IDs to use for async bink tasks (only referenced by the disabled async path of UnCodecBink.inl) */
BYTE GAsyncBinkThread1 = 0;
BYTE GAsyncBinkThread2 = 0;

/** retail 0x10A48EE0: index of the localized audio track for the current language (INT and unknown languages = 0). */
static INT GetBinkLanguageTrackIndex()
{
	const FString LangExt = appGetLanguageExt();
	if( appStricmp( *LangExt, TEXT("FRA") ) == 0 ) return 1;
	if( appStricmp( *LangExt, TEXT("ITA") ) == 0 ) return 2;
	if( appStricmp( *LangExt, TEXT("DEU") ) == 0 ) return 3;
	if( appStricmp( *LangExt, TEXT("ESN") ) == 0 ) return 4;
	if( appStricmp( *LangExt, TEXT("ESM") ) == 0 ) return 5;
	if( appStricmp( *LangExt, TEXT("JPN") ) == 0 ) return 6;
	return 0;
}

/** Offsets of the retail object (0x10A4B640 allocates 168 bytes). */
void FFullScreenMovieBink::StaticLayoutChecks()
{
	static_assert( offsetof(FFullScreenMovieBink,MovieFinishEvent) == 8, "retail +8" );
	static_assert( offsetof(FFullScreenMovieBink,MemoryReadEvent) == 12, "retail +12" );
	static_assert( offsetof(FFullScreenMovieBink,MemoryMovieBytes) == 16, "retail +16" );
	static_assert( offsetof(FFullScreenMovieBink,GameThreadMovieName) == 28, "retail +28" );
	static_assert( offsetof(FFullScreenMovieBink,MovieName) == 40, "retail +40" );
	static_assert( offsetof(FFullScreenMovieBink,MovieMode) == 52, "retail +52" );
	static_assert( offsetof(FFullScreenMovieBink,MovieStopDelay) == 56, "retail +56" );
	static_assert( offsetof(FFullScreenMovieBink,CurrentFrame) == 60, "retail +60" );
	static_assert( offsetof(FFullScreenMovieBink,NumFrames) == 64, "retail +64" );
	static_assert( offsetof(FFullScreenMovieBink,FrameRate) == 68, "retail +68" );
	static_assert( offsetof(FFullScreenMovieBink,Bink) == 76, "retail +76" );
	static_assert( offsetof(FFullScreenMovieBink,bIsMovieSkippable) == 84, "retail +84" );
	static_assert( offsetof(FFullScreenMovieBink,bRenderingThreadStarted) == 88, "retail +88" );
	static_assert( offsetof(FFullScreenMovieBink,SavedGUseThreadedRendering) == 92, "retail +92" );
	static_assert( offsetof(FFullScreenMovieBink,StartupMovies) == 96, "retail +96" );
	static_assert( offsetof(FFullScreenMovieBink,StartupSequenceStep) == 108, "retail +108" );
	static_assert( offsetof(FFullScreenMovieBink,StartupMovieNames) == 116, "retail +116" );
	static_assert( offsetof(FFullScreenMovieBink,AlwaysLoadedMovieNames) == 128, "retail +128" );
	static_assert( offsetof(FFullScreenMovieBink,SkippableMovieNames) == 140, "retail +140" );
	static_assert( offsetof(FFullScreenMovieBink,BinkRender) == 152, "retail +152" );
	static_assert( offsetof(FFullScreenMovieBink,BinkAudio) == 156, "retail +156" );
	static_assert( offsetof(FFullScreenMovieBink,SubtitleFont) == 164, "retail +164" );
	static_assert( sizeof(FFullScreenMovieBink) == 168, "retail 168 bytes" );
	static_assert( sizeof(FFullScreenMovieBink::FStartupMovie) == 28, "retail element size 28" );
	static_assert( sizeof(FBinkMovieAudio) == 12, "retail 12 bytes" );
}

/**
 * Constructor (retail 0x10A4AA50)
 */
FFullScreenMovieBink::FFullScreenMovieBink()
:	MovieFinishEvent(NULL)
,	MemoryReadEvent(NULL)
,	GameThreadMovieName(TEXT(""))
,	MovieName(TEXT(""))
,	MovieMode(MM_Uninitialized)
,	MovieStopDelay(0.0f)
,	CurrentFrame(-1)
,	NumFrames(-1)
,	FrameRate(1.0/30.0)
,	Bink(NULL)
,	bHasPausedBackgroundCaching(FALSE)
,	bIsMovieSkippable(FALSE)
,	bRenderingThreadStarted(FALSE)
,	SavedGUseThreadedRendering(GUseThreadedRendering)
,	StartupSequenceStep(-1)
,	bIsWaitingForEndOfRequiredMovies(FALSE)
,	BinkRender(NULL) // deferred init
,	BinkAudio(new FBinkMovieAudio())
,	SubtitleStorage(new FSubtitleStorage())
,	SubtitleFont(NULL)
{
	// create our synchronization objects (a manual reset Event)
	check(GSynchronizeFactory);
	MovieFinishEvent = GSynchronizeFactory->CreateSynchEvent(TRUE);
	MemoryReadEvent	 = GSynchronizeFactory->CreateSynchEvent(TRUE);

	// by default, we are "done" playing a movie
	MovieFinishEvent->Trigger();

	// read movie entries from config file
	TMultiMap<FString, FString>* MovieIni = GConfig->GetSectionPrivate( TEXT("FullScreenMovie"), FALSE, TRUE, GEngineIni );
	if( MovieIni )
	{
		for( TMultiMap<FString, FString>::TIterator It(*MovieIni); It; ++It )
		{
			// add to list of startup movies
			if( It.Key() == TEXT("StartupMovies") )
			{
				StartupMovieNames.AddUniqueItem(*(It.Value()));
			}
			// add to list of memory resident movies
			else if( It.Key() == TEXT("AlwaysLoadedMovies") )
			{
				AlwaysLoadedMovieNames.AddUniqueItem(*(It.Value()));
			}
			// add to list of movies that are skippable
			else if( It.Key() == TEXT("SkippableMovies") )
			{
				SkippableMovieNames.AddUniqueItem(*(It.Value()));
			}
		}

		// font for the subtitles (kept alive for the lifetime of the player)
		FString SubtitleFontName;
		if( GConfig->GetString( TEXT("FullScreenMovie"), TEXT("SubtitleFont"), SubtitleFontName, GEngineIni ) )
		{
			SubtitleFont = Cast<UFont>( UObject::StaticLoadObject( UFont::StaticClass(), NULL, *SubtitleFontName, NULL, LOAD_None, NULL, TRUE ) );
			if( SubtitleFont )
			{
				SubtitleFont->AddToRoot();
			}
		}
	}

	// movies of other languages live in "<name>_<language>.bik"
	const FString Language( UObject::GetLanguage() );
	const UBOOL bLocalized = appStricmp( *Language, TEXT("int") ) != 0;

	// initialize list of startup movies
	for( INT Idx=0; Idx < StartupMovieNames.Num(); Idx++ )
	{
		if( bLocalized )
		{
			const FString LocPath = appGameDir() + TEXT("Movies\\") + StartupMovieNames(Idx) + TEXT("_") + Language + TEXT(".bik");
			if( GFileManager->FileSize(*LocPath) != -1 )
			{
				StartupMovieNames(Idx) = StartupMovieNames(Idx) + TEXT("_") + Language;
			}
		}
		const UBOOL bAlwaysLoaded = AlwaysLoadedMovieNames.FindItemIndex(StartupMovieNames(Idx)) != INDEX_NONE;
		new(StartupMovies) FStartupMovie(StartupMovieNames(Idx),bAlwaysLoaded);
	}

	// the localized variants of the skippable movies are skippable too
	if( bLocalized )
	{
		const INT NumSkippable = SkippableMovieNames.Num();
		for( INT Idx=0; Idx < NumSkippable; Idx++ )
		{
			SkippableMovieNames.AddItem( SkippableMovieNames(Idx) + TEXT("_") + Language );
		}
	}
}

/**
 * Destructor (retail 0x10A4B4F0)
 */
FFullScreenMovieBink::~FFullScreenMovieBink()
{
	delete BinkRender;
	delete BinkAudio;
	delete SubtitleStorage;
}

/**
 * Perform one-time initialization and create instance (retail 0x10A4B640)
 */
FFullScreenMovieSupport* FFullScreenMovieBink::StaticInitialize(UBOOL /*bUseSound*/)
{
	static FFullScreenMovieBink* StaticInstance = NULL;
	if( !StaticInstance )
	{
		StaticInstance = new FFullScreenMovieBink();
	}
	return StaticInstance;
}

/**
 * retail 0x10A49AB0
 * PORT3240: retail skips the whole tick while the D3D device is lost (TestCooperativeLevel); the RHI recreates the Bink textures itself.
 */
extern IDirect3DDevice9* GLegacyDirect3DDevice9;
extern UBOOL Port3240_D3D9IsDeviceLost();
extern void Port3240_D3D9SetDeviceLost();

void FFullScreenMovieBink::Tick(FLOAT DeltaTime)
{
	// PORT3240: retail 0x10A49AB3..0x10A49ADC: nothing is ticked while the device-lost flag (exe 0x123EDDC0) is set or there is no
	// D3D device, and a failing TestCooperativeLevel sets that flag (the game thread's RHI tick then resets the device). Without this
	// guard PumpMovie ran BinkDoFrame on a lost device: BeginUpdateTextures (0x10A47BB0) skips Lock_Bink_textures then, so the frame
	// buffer planes Bink holds a pointer to (BinkRegisterFrameBuffers keeps &bink_buffers) are still NULL from the last
	// Unlock_Bink_textures (0x10CA9050), and the decoder's block copy read address 0 in binkw32 (intermittent startup crash).
	if( Port3240_D3D9IsDeviceLost() || !GLegacyDirect3DDevice9 )
	{
		return;
	}
	if( GLegacyDirect3DDevice9->TestCooperativeLevel() != D3D_OK )
	{
		Port3240_D3D9SetDeviceLost();
		return;
	}

	// if we're delaying the movie stop, count down the delay
	if( MovieStopDelay != 0.0f )
	{
		MovieStopDelay -= DeltaTime;
		// if the delay ran out, then we will want to stop the movie
		if( MovieStopDelay <= 0.0f )
		{
			StopMovie();
		}
	}

	check(BinkRender);

	// we are only tickable if we are playing a movie
	if( Bink && PumpMovie() && (MovieMode & MF_TypeMask) == MF_TypeStreamed )
	{
		BINKREALTIME RealTime;
		BinkGetRealtime(Bink, &RealTime, 0);
	}
}

/** retail 0x10A47090 */
UBOOL FFullScreenMovieBink::IsTickable()
{
	return( Bink != NULL && BinkRender != NULL );
}

/**
 * Retail 0x10A4B6D0: every pressed key is consumed while a movie plays; Start, A, Escape, Space bar and the left mouse button skip it
 * (when it is skippable). Not a game thread only function: the render thread calls it too.
 */
UBOOL FFullScreenMovieBink::InputKey(FViewport* Viewport,INT ControllerId,FName Key,EInputEvent Event,FLOAT AmountDepressed,UBOOL bGamepad)
{
	const UBOOL bIsMoviePlaying = Bink && !MovieFinishEvent->Wait(0);
	if( Event != IE_Pressed || !bIsMoviePlaying )
	{
		return FALSE;
	}

	if( Key == KEY_XboxTypeS_Start || Key == KEY_XboxTypeS_A || Key == KEY_Escape || Key == KEY_SpaceBar || Key == KEY_LeftMouseButton )
	{
		if( IsInGameThread() && GIsThreadedRendering )
		{
			ENQUEUE_UNIQUE_RENDER_COMMAND_ONEPARAMETER(
				SkipGearsMovieCommand,	// PORT3240: retail 0x10A470B0 (vtable 0x11D2E030) names the command SkipGearsMovieCommand
				FFullScreenMovieBink*, MoviePlayer, this,
			{
				if( MoviePlayer->bIsMovieSkippable && MoviePlayer->Bink )
				{
					MoviePlayer->StopCurrentAndPlayNext();
				}
			});
			return TRUE;
		}

		if( bIsMovieSkippable && Bink )
		{
			StopCurrentAndPlayNext();
		}
	}
	return TRUE;
}

/** retail 0x10A470C0 */
void FFullScreenMovieBink::CloseRequested(FViewport* Viewport)
{
	if( BinkRender &&
		BinkRender->GetViewport() &&
		BinkRender->GetViewport() == Viewport )
	{
		// force playback to end if our viewport is being closed
		GameThreadStopMovie(0,FALSE,TRUE);
	}
}

/** retail 0x10A470F0 */
UBOOL FFullScreenMovieBink::RequiresKeyboardInput() const
{
	return TRUE;
}

/**
 * Kick off a movie play from the game thread (retail 0x10A4BA60)
 */
void FFullScreenMovieBink::GameThreadPlayMovie(EMovieMode InMovieMode, const TCHAR* InMovieFilename, INT InStartFrame)
{
	// Check for movie already playing and exit out if so
	if( MovieFinishEvent->Wait( 0 ) == FALSE )
	{
		debugf(TEXT( "Attempting to start already playing movie \"%s\"; aborting" ), *GameThreadMovieName );
		return;
	}

	// don't let a key that was down before the movie started skip it
	if( GEngine )
	{
		for( INT PlayerIndex = 0; PlayerIndex < GEngine->GamePlayers.Num(); PlayerIndex++ )
		{
			ULocalPlayer* Player = GEngine->GamePlayers(PlayerIndex);
			if( Player && Player->Actor && Player->Actor->PlayerInput )
			{
				Player->Actor->PlayerInput->FlushPressedKeys();
			}
		}
	}

	// Remember the undecorated name of the movie we're playing so kismet can use it without any modification
	GameThreadMovieName = FFilename(InMovieFilename).GetBaseFilename();

	// deferred init for bink renderer the first time we try playing a movie
	if( !BinkRender )
	{
		check(IsInGameThread());
		FBinkMovieRenderClient* NewBinkRender = new FBinkMovieRenderClient(this);
		ENQUEUE_UNIQUE_RENDER_COMMAND_TWOPARAMETER(
			InitBinkRender,
			FBinkMovieRenderClient*, NewBinkRender, NewBinkRender,
			FFullScreenMovieBink*, MoviePlayer, this,
		{
			MoviePlayer->BinkRender = NewBinkRender;
		});
	}

	if( GIsThreadedRendering )
	{
		// make sure rendering thread is done rendering
		FlushRenderingCommands();
	}
	else
	{
		// start the rendering thread if it is not enabled
		SavedGUseThreadedRendering = GUseThreadedRendering;
		GUseThreadedRendering = TRUE;
		StartRenderingThread();
		bRenderingThreadStarted = TRUE;
	}

	// make sure game isn't rendered while movie is playing
	FViewport::SetGameRenderingEnabled(FALSE);

	// reset synchronization to untriggered state
	MovieFinishEvent->Reset();

	const UBOOL bPreloaded = (InMovieMode & MF_TypePreloaded) != 0;
	if( bPreloaded )
	{
		debugf(TEXT("Starting memory preloaded movie...%s (%s)"), *GameThreadMovieName, *MovieName);
		// reset synch event to trigger loading of memory resident movie
		MemoryReadEvent->Reset();
	}
	else if( InMovieMode & MF_TypeSupplied )
	{
		debugf(TEXT("Starting memory supplied movie...%s (%s)"), *GameThreadMovieName, *MovieName);
	}
	else
	{
		debugf(TEXT("Starting file streamed movie...%s (%s)"), *GameThreadMovieName, *MovieName);
	}

	// Check the movie volume levels and update if necessary
	BinkAudio->UpdateVolumeLevels();

	// check for skippable movies. only allowed on servers
	const UBOOL bIsSkippable = (SkippableMovieNames.FindItemIndex(GameThreadMovieName) != INDEX_NONE) &&
		(!GWorld || GWorld->GetWorldInfo()->NetMode != NM_Client);

	// queue playback parameters to render thread
	struct FPlayMovieParams
	{
		FString MovieFilename;
		EMovieMode MovieMode;
		INT StartFrame;
		UBOOL bIsSkippable;
	};
	check(IsInGameThread());
	FPlayMovieParams PlayMovieParams = { FString(InMovieFilename), InMovieMode, InStartFrame, bIsSkippable };
	ENQUEUE_UNIQUE_RENDER_COMMAND_TWOPARAMETER(
		PlayGearsMovieCommand,
		FPlayMovieParams, Params, PlayMovieParams,
		FFullScreenMovieBink*, MoviePlayer, this,
	{
		// start playing the movie
		MoviePlayer->PlayMovie( Params.MovieMode, *Params.MovieFilename, NULL, 0, Params.StartFrame, Params.bIsSkippable );
	});

	// wait for the memory to be read in for ram based movie (so game thread loading doesn't conflict with this loading)
	if( bPreloaded )
	{
		debugf(TEXT("Waiting for memory preloaded movie to finish loading ..."));
		MemoryReadEvent->Wait();
		debugf(TEXT("Got memory preloaded movie event!!!"));
	}
}

/**
 * Stops the currently playing movie (retail 0x10A4B8D0; the delay and the force flag are not used)
 */
void FFullScreenMovieBink::GameThreadStopMovie(FLOAT DelayInSeconds,UBOOL bWaitForMovie,UBOOL bForceStop)
{
	check(IsInGameThread());
	ENQUEUE_UNIQUE_RENDER_COMMAND_TWOPARAMETER(
		StopGearsMovieCommand,
		FLOAT, StopDelay, DelayInSeconds,
		FFullScreenMovieBink*, MoviePlayer, this,
	{
		if( MoviePlayer->Bink )
		{
			MoviePlayer->StopCurrentAndPlayNext();
		}
	});

	GameThreadMovieName = TEXT("");

	// wait for the movie to finish (to make sure required movies are played before continuing)
	if( bWaitForMovie )
	{
		GameThreadWaitForMovie();
	}

	// shutdown the rendering thread if it was manually started
	if( bRenderingThreadStarted )
	{
		StopRenderingThread();
		GUseThreadedRendering = SavedGUseThreadedRendering;
		bRenderingThreadStarted = FALSE;
	}
}

/** retail 0x10A47150 */
void FFullScreenMovieBink::GameThreadWaitForMovie()
{
	MovieFinishEvent->Wait();
}

/** retail 0x10A48780 */
UBOOL FFullScreenMovieBink::GameThreadIsMovieFinished(const TCHAR* MovieFilename)
{
	UBOOL bMatch = TRUE;

	// if either movie name is empty, then its a match
	if( MovieFilename && appStricmp(MovieFilename, TEXT("")) != 0 &&
		appStricmp(*GameThreadMovieName, TEXT("")) != 0 )
	{
		const FString BaseName = FFilename(MovieFilename).GetBaseFilename();
		if( appStricmp(*GameThreadMovieName, *BaseName) != 0 )
		{
			bMatch = FALSE;
		}
	}

	// check the status of the event, but don't wait for it
	return bMatch ? MovieFinishEvent->Wait(0) : FALSE;
}

/** retail 0x10A488C0 */
UBOOL FFullScreenMovieBink::GameThreadIsMoviePlaying(const TCHAR* MovieFilename)
{
	// no movie was started
	if( GameThreadMovieName.Len() < 1 )
	{
		return FALSE;
	}

	UBOOL bMatch = FALSE;
	if( MovieFilename == NULL || appStricmp(MovieFilename, TEXT("")) == 0 )
	{
		bMatch = TRUE;
	}
	else
	{
		const FString BaseName = FFilename(MovieFilename).GetBaseFilename();
		bMatch = appStricmp(*GameThreadMovieName, *BaseName) == 0;
	}
	if( !bMatch )
	{
		return FALSE;
	}

	// check the status of the event, but don't wait for it
	const UBOOL bIsFinished = MovieFinishEvent->Wait(0);
	if( bIsFinished )
	{
		GameThreadMovieName = TEXT("");
	}
	return !bIsFinished;
}

/** retail 0x10A489E0 */
FString FFullScreenMovieBink::GameThreadGetLastMovieName()
{
	return GameThreadMovieName;
}

/** retail 0x10A484E0 */
void FFullScreenMovieBink::GameThreadInitiateStartupSequence()
{
	if( StartupMovies.Num() > 0 )
	{
		// start playing the first available startup movie
		GameThreadPlayMovie( MM_PlayOnceFromMemory, *StartupMovies(0).MovieName, 0 );
		FViewport::SetGameRenderingEnabled(FALSE);
	}
}

/** retail 0x10A47160 */
INT FFullScreenMovieBink::GameThreadGetCurrentFrame()
{
	return CurrentFrame;
}

/** retail 0x10A48A30 */
void FFullScreenMovieBink::ReleaseRenderResources()
{
	if( BinkRender )
	{
		BinkRender->MovieCleanupRendering();
	}
}

/**
 * Opens a Bink movie with streaming from disk (retail 0x10A49110)
 */
UBOOL FFullScreenMovieBink::OpenStreamedMovie(const TCHAR* MovieFilename)
{
	FString Path( MovieFilename );
	const FString Language( UObject::GetLanguage() );
	if( appStricmp( *Language, TEXT("INT") ) != 0 )
	{
		FString LocFilename = FFilename(Path).GetLocalizedFilename(*Language);
		if( GFileManager->FileSize(*LocFilename) != -1 )
		{
			Path = LocFilename;
		}
	}

	Bink = BinkOpen( TCHAR_TO_ANSI(*Path), BINKSNDTRACK | BINKNOFRAMEBUFFERS );
	return Bink != NULL;
}

/**
 * Loads the entire Bink movie into RAM and opens it for playback (retail 0x10A48A60)
 */
UBOOL FFullScreenMovieBink::OpenPreloadedMovie(const TCHAR* MovieFilename, void** OutBuffer, DWORD* OutBufferSize)
{
	UBOOL Result = TRUE;

	FString Path( MovieFilename );
	FString Language;
	GConfig->GetString( TEXT("Engine.Engine"), TEXT("Language"), Language, GEngineIni );
	if( Language.Len() < 1 )
	{
		Language = TEXT("INT");
	}
	if( appStricmp( *Language, TEXT("INT") ) != 0 )
	{
		FString LocFilename = FFilename(Path).GetLocalizedFilename(*Language);
		if( GFileManager->FileSize(*LocFilename) != -1 )
		{
			Path = LocFilename;
		}
	}

	if( GFileManager->FileSize(*Path) == -1 || !appLoadFileToArray(MemoryMovieBytes, *Path, GFileManager) )
	{
		return FALSE;
	}

	Bink = BinkOpen( (const char*)MemoryMovieBytes.GetData(), BINKSNDTRACK | BINKNOFRAMEBUFFERS | BINKFROMMEMORY );
	if( !Bink )
	{
		MemoryMovieBytes.Empty();
		Result = FALSE;
	}

	// PORT3240: retail 0x10A48BF6 allocates the entry's buffer WITHOUT copying the movie into it (the buffer only marks the
	// startup entry as loaded; playback uses MemoryMovieBytes) - reproduced as is.
	if( OutBuffer && OutBufferSize && MemoryMovieBytes.Num() > 0 )
	{
		*OutBuffer = appMalloc( MemoryMovieBytes.Num(), 8 );
		*OutBufferSize = MemoryMovieBytes.Num();
	}

	return Result;
}

/**
 * Kicks off the playback of a movie (retail 0x10A49BF0)
 */
UBOOL FFullScreenMovieBink::PlayMovie(EMovieMode InMovieMode, const TCHAR* InMovieFilename, void* Buffer, DWORD BufferSize, INT StartFrame, UBOOL bIsSkippable)
{
	check(!Bink);
	check(BinkRender);

	// tell bink which audio tracks it should load
	BinkAudio->SetSoundTracks();

	const FString BaseMovieName = FFilename(InMovieFilename).GetBaseFilename();

	// check to see if we're playing a startup movie
	INT StartupMovieIdx = INDEX_NONE;
	FStartupMovie* StartupMoviePtr = NULL;
	for( INT Idx=0; Idx < StartupMovies.Num(); Idx++ )
	{
		if( appStricmp( *StartupMovies(Idx).MovieName, *BaseMovieName ) == 0 )
		{
			// keep track of startup movie index
			StartupMovieIdx = Idx;
			StartupMoviePtr = &StartupMovies(Idx);
			// we use the startup movie buffers instead of the supplied buffers when opening
			if( StartupMoviePtr->Buffer != NULL )
			{
				// override the playback mode so that it reads from supplied memory
				InMovieMode = (EMovieMode)((InMovieMode & MF_LoopPlayback) | MF_TypeSupplied);
			}
			break;
		}
	}

	// load subtitle text file
	SubtitleStorage->Load( appGameDir() + TEXT("Movies\\") + BaseMovieName + TEXT(".txt") );

	const FString FullPath = appGameDir() + TEXT("Movies\\") + BaseMovieName + TEXT(".bik");

	// open the movie based on playback type
	switch( InMovieMode & MF_TypeMask )
	{
	case MF_TypeStreamed:
		OpenStreamedMovie(*FullPath);
		break;
	case MF_TypePreloaded:
		if( StartupMoviePtr )
		{
			OpenPreloadedMovie(*FullPath, &StartupMoviePtr->Buffer, &StartupMoviePtr->BufferSize);
		}
		else
		{
			OpenPreloadedMovie(*FullPath, NULL, NULL);
		}
		break;
	case MF_TypeSupplied:
		if( StartupMoviePtr && StartupMoviePtr->Buffer )
		{
			Bink = BinkOpen( (const char*)StartupMoviePtr->Buffer, BINKSNDTRACK | BINKNOFRAMEBUFFERS | BINKFROMMEMORY );
		}
		else
		{
			Bink = BinkOpen( (const char*)Buffer, BINKSNDTRACK | BINKNOFRAMEBUFFERS | BINKFROMMEMORY );
		}
		break;
	}

	// mark movie as loaded
	MemoryReadEvent->Trigger();

	// start preloading movies if we've just triggered the first startup movie
	if( StartupMovieIdx == 0 )
	{
		// init the startup sequence idx
		StartupSequenceStep = 0;
		// get async IO loader
		FIOSystem* IO = GIOManager->GetIOSystem(IOSYSTEM_GenericAsync);
		// preload the other startup movies
		for( INT Idx = 1; Idx < StartupMovies.Num(); Idx++ )
		{
			FStartupMovie& StartupMovie = StartupMovies(Idx);
			FString Pathname = appGameDir() + TEXT("Movies\\") + StartupMovie.MovieName + TEXT(".bik");
			INT FileSize = GFileManager->FileSize(*Pathname);
			if( FileSize != -1 )
			{
				// allocate space for buffer
				StartupMovie.BufferSize = FileSize;
				StartupMovie.Buffer = appMalloc(StartupMovie.BufferSize, 8);
				// increment load counter. this gets decremented when asynch load completes
				StartupMovie.LoadCounter.Increment();
				// load in background, which will happen before the game loads anything
				IO->LoadData(Pathname, 0, StartupMovie.BufferSize, StartupMovie.Buffer, &StartupMovie.LoadCounter, AIOP_Normal);
			}
			else
			{
				// no movie file exists so no buffers allocated
				StartupMovie.Buffer = NULL;
				StartupMovie.BufferSize = 0;
			}
		}
	}

	// check for failure
	if( !Bink )
	{
		debugf(TEXT("WARNING: Failed to open/prepare movie '%s' for playback!"), InMovieFilename);
		// reset any settings that we may have set
		StopCurrentAndPlayNext();
		return FALSE;
	}

	// get the length of the movie (BINKSUMMARY.TotalFrames, the ninth DWORD)
	BINKSUMMARY Summary;
	BinkGetSummary(Bink, &Summary);
	NumFrames = ((BINKU32*)&Summary)[8];

	// go to the specified start frame
	check(StartFrame >= 0 && StartFrame < NumFrames);
	if (StartFrame > 0)
	{
		StartFrame = BinkGetKeyFrame(Bink, StartFrame, BINKGETKEYNEXT);
		BinkGoto(Bink, StartFrame, BINKGOTOQUICK);
	}

	// get the framerate of the movie
	BINKREALTIME RealTimeInfo;
	BinkGetRealtime(Bink, &RealTimeInfo, 0);
	FrameRate = static_cast<DOUBLE>(RealTimeInfo.FrameRateDiv) / static_cast<DOUBLE>(RealTimeInfo.FrameRate);

	// get ready for the movie to be decoded and rendered
	BinkRender->MovieInitRendering(Bink);

	// route the opened audio tracks to the appropriate audio channels
	BinkAudio->SetAudioChannels(Bink);
	// quiet the rest of the game
	BinkAudio->PushSilence();

 	// remember the requested movie playback type
 	MovieMode = InMovieMode;

 	// remember the filename of the movie
 	MovieName = BaseMovieName;

	// mark movie as skippable
	bIsMovieSkippable = bIsSkippable;

	// setup the subtitles for this movie
	SubtitleStorage->ActivateMovie(BaseMovieName);

	return TRUE;
}

/** retail 0x10A492E0 */
UBOOL FFullScreenMovieBink::StopMovie()
{
	if( Bink )
	{
		StopCurrentAndPlayNext();
	}
	return TRUE;
}

/**
 * Perform per-frame processing, including rendering to the screen (retail 0x10A49320)
 *
 * @return TRUE if movie is still playing, FALSE if movie ended or an error stopped the movie
 */
UBOOL FFullScreenMovieBink::PumpMovie()
{
	UBOOL Result=TRUE;

	check(Bink);
	check(BinkRender);

	if( BinkWait(Bink) || !BinkRender->MovieInitRendering(Bink) )
	{
		return TRUE;
	}

	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("PumpMovie"));

	// synch and lock textures to ready them for decoding the movie frame
	BinkRender->BeginUpdateTextures(Bink);

	// decode the current movie frame to the buffer textures and swap to the next ones
	BinkDoFrame(Bink);

	// skip frames if necessary to catch up to audio
	while( BinkShouldSkip( Bink ) )
	{
		BinkNextFrame( Bink );
		BinkDoFrame( Bink );
	}

	// synch and unlock textures after decoding the movie frame
	BinkRender->EndUpdateTextures(Bink);

	// update the current frame
	BINKREALTIME RealTimeInfo;
	BinkGetRealtime(Bink, &RealTimeInfo, 0);
	const DOUBLE ElapsedMs = FrameRate * 1000.0 * (DOUBLE)RealTimeInfo.FrameNum;
	CurrentFrame = RealTimeInfo.FrameNum;

	FString Subtitle;
	const FString SubtitleID = SubtitleStorage->LookupSubtitle( (UINT)(INT64)(ElapsedMs + 0.5) );
	if( SubtitleID.Len() )
	{
		Subtitle = Localize(TEXT("Subtitles"), *SubtitleID, TEXT("Subtitles"), NULL, TRUE);
		// if it wasn't found, then just use the Key
		if( Subtitle.Len() == 0 )
		{
			Subtitle = SubtitleID;
		}
	}

	// are we playing the loading movie
	const UBOOL bIsLoadingMovie = MovieMode == MM_LoopFromSuppliedMemory;

	// render the current frame
	BinkRender->BeginRenderFrame();
	BinkRender->RenderFrame( Bink, *Subtitle, bIsLoadingMovie, SubtitleFont );

	// PORT3240: retail 0x10A49320 (PumpMovie): between RenderFrame and EndRenderFrame the render thread flushes the UI canvas
	// that FViewport::Draw handed over while the load-map movie plays (GMovieCanvas, exe 0x123DB530), so the UI draws over the movie.
	{
		extern FCanvas* GHuxleyMovieCanvas;
		if( GHuxleyMovieCanvas )
		{
			GHuxleyMovieCanvas->Port3240_RenderKeep();	// retail 0x10A495EA: 0x10CB72D0, items kept for the next movie frame
		}
	}
	BinkRender->EndRenderFrame();

	if( (MovieMode & MF_LoopPlayback) || Bink->FrameNum < Bink->Frames )
	{
		// increment to the next frame in the movie stream
		BinkNextFrame( Bink );
	}
	else
	{
		// end of playback for non-looping movies
		StopCurrentAndPlayNext();
		Result = FALSE;
	}

	return Result;
}

/**
 * Stop current movie and proceed to the next startup movie, cleaning up any memory it can (retail 0x10A48CB0)
 */
void FFullScreenMovieBink::StopCurrentAndPlayNext()
{
	// make sure the delay is no longer active
	MovieStopDelay = 0.0f;

	// reset frame numbers
	CurrentFrame = NumFrames = -1;

	// don't want to do this multiple times
	if( Bink )
	{
		if( BinkRender )
		{
			// clean up rendering
			BinkRender->MovieCleanupRendering();
		}

		// clean up the bink player
		BinkClose(Bink);
		Bink = NULL;
	}

	// toss any startup movie data that is no longer needed when not in the startup sequence
	if( StartupSequenceStep == -1 )
	{
		for( INT Idx=0; Idx < StartupMovies.Num(); Idx++ )
		{
			FStartupMovie& StartupMovie = StartupMovies(Idx);
			if( !StartupMovie.bNeverFreeBuffer && StartupMovie.Buffer != NULL )
			{
				appFree(StartupMovie.Buffer);
				StartupMovie.Buffer = NULL;
				StartupMovie.BufferSize = 0;
			}
		}
	}

	// toss the in memory version of the movie
	MemoryMovieBytes.Empty();

	// see if there are more startup movies to process
	if( !ProcessNextStartupSequence() )
	{
		// restore engine's sound
		BinkAudio->PopSilence();

		// let game render again
		FViewport::SetGameRenderingEnabled(TRUE);

		// PORT3240: retail 0x10A48CB0 (StopCurrentAndPlayNext): free the render thread's movie UI canvas (GMovieCanvas, exe 0x123DB530)
		{
			extern FCanvas* GHuxleyMovieCanvas;
			if( GHuxleyMovieCanvas )
			{
				delete GHuxleyMovieCanvas;
			}
			GHuxleyMovieCanvas = NULL;
		}

		// mark that we are done playing the movie
		MovieFinishEvent->Trigger();
	}
}

/**
 * Process the next step in the startup sequence (retail 0x10A4A6A0).
 *
 * @return TRUE if a new movie was kicked off, FALSE otherwise
 */
UBOOL FFullScreenMovieBink::ProcessNextStartupSequence()
{
	if( !StartupMovies.IsValidIndex(StartupSequenceStep) )
	{
		return FALSE;
	}

	// free memory for the now completed step
	FStartupMovie& OldStartupMovie = StartupMovies(StartupSequenceStep);
	if( !OldStartupMovie.bNeverFreeBuffer && OldStartupMovie.Buffer != NULL )
	{
		appFree(OldStartupMovie.Buffer);
		OldStartupMovie.Buffer = NULL;
		OldStartupMovie.BufferSize = 0;
	}

	// find another movie to play (first skip this one, then keep going until we have one
	for( ++StartupSequenceStep; StartupSequenceStep < StartupMovies.Num(); ++StartupSequenceStep )
	{
		if( StartupMovies(StartupSequenceStep).Buffer != NULL )
		{
			break;
		}
	}
	debugf(TEXT("Next movie? %d / %d"), StartupSequenceStep, StartupMovies.Num());
	if( !StartupMovies.IsValidIndex(StartupSequenceStep) )
	{
		StartupSequenceStep = -1;
		return FALSE;
	}

	const UBOOL bLastMovie = StartupSequenceStep == (StartupMovies.Num()-1);

	// block for load to complete
	FStartupMovie& StartupMovie = StartupMovies(StartupSequenceStep);
	while( StartupMovie.LoadCounter.GetValue() != 0 )
	{
		appSleep(0);
	}

	// if waiting to play out the required movies, then skip over the last movie
	if( bLastMovie && bIsWaitingForEndOfRequiredMovies )
	{
		bIsWaitingForEndOfRequiredMovies = FALSE;
		StartupSequenceStep = -1;
		return FALSE;
	}

	const UBOOL bIsSkippable = SkippableMovieNames.FindItemIndex(StartupMovie.MovieName) != INDEX_NONE;
	PlayMovie( MM_PlayOnceFromSuppliedMemory, *StartupMovie.MovieName, StartupMovie.Buffer, StartupMovie.BufferSize, 0, bIsSkippable );
	return TRUE;
}

/**
 * Constructor (retail 0x10A48E00)
 */
FFullScreenMovieBink::FStartupMovie::FStartupMovie(const FString& InMovieName,UBOOL bInNeverFreeBuffer)
:	MovieName(InMovieName)
,	Buffer(NULL)
,	BufferSize(0)
,	bNeverFreeBuffer(bInNeverFreeBuffer)
{
}

/**
 * Destructor (retail 0x10A48E60)
 */
FFullScreenMovieBink::FStartupMovie::~FStartupMovie()
{
	if( Buffer )
	{
		appFree(Buffer);
	}
}

/*-----------------------------------------------------------------------------
	FBinkMovieAudio
-----------------------------------------------------------------------------*/

// constants
static const FLOAT BINK_MAX_VOLUME = 32768.0f;
static const FLOAT DEFAULT_VOLUME = 0.7f;

/**
 * Constructor (inlined in retail 0x10A4AA50)
 */
FBinkMovieAudio::FBinkMovieAudio()
:	FoleyVolume(DEFAULT_VOLUME * BINK_MAX_VOLUME)
,	VoiceVolume(DEFAULT_VOLUME * BINK_MAX_VOLUME)
,	SavedMasterVolume(0.0f)
{
	// retail BinkSetSoundSystem(BinkOpenDirectSound, 0): Bink opens its own DirectSound
	BinkSoundUseDirectSound(NULL);
}

/**
 * Updates volume levels for movie voice and effects tracks (retail 0x10A47A00)
 */
void FBinkMovieAudio::UpdateVolumeLevels()
{
	// Initialize so we use default volumes if the sound groups don't exist
	FoleyVolume = DEFAULT_VOLUME;
	VoiceVolume = DEFAULT_VOLUME;

	if( GEngine && GEngine->Client )
	{
		UAudioDevice* AudioDevice = GEngine->Client->GetAudioDevice();
		if( AudioDevice )
		{
			FSoundGroupProperties* MovieEffects = AudioDevice->GetSoundGroupProperties( FName(TEXT("MovieEffects")) );
			if( MovieEffects )
			{
				FoleyVolume = MovieEffects->Volume;
			}
			FSoundGroupProperties* MovieVoice = AudioDevice->GetSoundGroupProperties( FName(TEXT("MovieVoice")) );
			if( MovieVoice )
			{
				VoiceVolume = MovieVoice->Volume;
			}
		}
	}

	FoleyVolume = Clamp<FLOAT>( FoleyVolume, 0.0f, 1.0f ) * BINK_MAX_VOLUME;
	VoiceVolume = Clamp<FLOAT>( VoiceVolume, 0.0f, 1.0f ) * BINK_MAX_VOLUME;
}

/**
 * Saves current volumes for all sound groups and sets volume to 0
 */
void FBinkMovieAudio::PushSilence()
{
	extern FLOAT GGlobalAudioMultiplier;
	GGlobalAudioMultiplier = 0.f;
	SavedMasterVolume = 1.f;
}

/**
 * Restores previous volumes for all sound groups
 */
void FBinkMovieAudio::PopSilence()
{
	// if we saved the sound, restore it
	if( SavedMasterVolume != -1.0f )
	{
		extern FLOAT GGlobalAudioMultiplier;
		GGlobalAudioMultiplier = 1.f;
		SavedMasterVolume = -1.f;
	}
}

/**
 * retail 0x10A49690 (also inlined in the movie open 0x10A49BF0): tracks 0..4 plus the localized track 5 + language index.
 */
void FBinkMovieAudio::SetSoundTracks()
{
	BINKU32 BinkSoundTracks[6];
	BinkSoundTracks[0] = 0;
	BinkSoundTracks[1] = 1;
	BinkSoundTracks[2] = 2;
	BinkSoundTracks[3] = 3;
	BinkSoundTracks[4] = 4;
	BinkSoundTracks[5] = GetBinkLanguageTrackIndex() + 5;
	BinkSetSoundTrack( 6, BinkSoundTracks );
}

/**
 * Routes audio tracks to appropriate channels (retail 0x10A496E0)
 */
void FBinkMovieAudio::SetAudioChannels(BINK* Bink)
{
	check(Bink);

	const BINKU32 Tracks[6] = { 0, 1, 2, 3, 4, (BINKU32)GetBinkLanguageTrackIndex() + 5 };

	if( Bink->NumTracks < 6 )
	{
		if( Bink->NumTracks == 3 )
		{
			BinkSetVolume( Bink, 0, (INT)FoleyVolume );
			BinkSetVolume( Bink, 1, (INT)FoleyVolume );
			BinkSetVolume( Bink, 2, (INT)FoleyVolume );
		}
		else if( Bink->NumTracks > 0 )
		{
			BinkSetVolume( Bink, 0, (INT)FoleyVolume );
		}
	}
	else
	{
		for( INT Index = 0; Index < 6; Index++ )
		{
			// the five fixed tracks are effects, the localized track is the voice
			BinkSetVolume( Bink, Tracks[Index], (INT)(Tracks[Index] <= 4 ? FoleyVolume : VoiceVolume) );
		}
	}
}

/*-----------------------------------------------------------------------------
		FBinkMovieRenderClient
-----------------------------------------------------------------------------*/

// static global bink shaders
FBinkMovieRenderClient::FInternalBinkShaders FBinkMovieRenderClient::BinkShaders;

/**
 * Constructor (retail 0x10A47B20)
 */
FBinkMovieRenderClient::FBinkMovieRenderClient(FViewportClient* InViewportClient)
:	bInitializedMovieRendering(FALSE)
,	Viewport(NULL)
,	ViewportClient(InViewportClient)
{
	check(ViewportClient);

	// init viewport
	CreateViewport();
}

/**
 * Destructor
 */
FBinkMovieRenderClient::~FBinkMovieRenderClient()
{
	// cleanup rendering resources
	MovieCleanupRendering();

	// cleanup viewports
	DestroyViewport();
}

/** retail 0x10A47250 */
void FBinkMovieRenderClient::CreateViewport()
{
	if( !Viewport )
	{
		check(GEngine && GEngine->Client && GEngine->GameViewport);
		Viewport = GEngine->GameViewport->Viewport;
		check(Viewport);
	}
}

/** retail 0x10A47340 */
void FBinkMovieRenderClient::DestroyViewport()
{
	Viewport = NULL;
}

/** retail 0x10A48510 */
UBOOL FBinkMovieRenderClient::MovieInitRendering(BINK* Bink)
{
	check(Bink);

	if( !bInitializedMovieRendering )
	{
		// initialize internal bink shaders for rendering
		BinkShaders.Init();
		// initialize internal bink textures
		BinkTextures.Init(Bink);
		// mark as initialized
		bInitializedMovieRendering = TRUE;
	}

	return TRUE;
}

/** retail 0x10A48400 + clearing the initialized flag (0x10A48CB0, 0x10A48A30) */
void FBinkMovieRenderClient::MovieCleanupRendering()
{
	if( bInitializedMovieRendering )
	{
		BinkTextures.Clear();
		bInitializedMovieRendering = FALSE;
	}
}

/** retail 0x10A47BB0 */
extern IDirect3DDevice9* GLegacyDirect3DDevice9;

void FBinkMovieRenderClient::BeginUpdateTextures(BINK* Bink)
{
	check( bInitializedMovieRendering );

	// PORT3240: retail 0x10A47BB0 only touches the D3D textures while the device is not lost (TestCooperativeLevel == D3D_OK)
	if ( GLegacyDirect3DDevice9->TestCooperativeLevel() == D3D_OK )
	{
		// lock bink buffer textures to decode into
		LockBinkTextures( BinkTextures.TextureSet );
		// register locked buffer texture ptrs
		BinkRegisterFrameBuffers( Bink, &BinkTextures.TextureSet->bink_buffers );
		// wait for the GPU to finish with the previous frame textures
		WaitForBinkTextures( BinkTextures.TextureSet );
	}
}

/** retail 0x10A47C50 */
void FBinkMovieRenderClient::EndUpdateTextures(BINK* Bink)
{
	check(bInitializedMovieRendering);
	// unlock bink buffer textures so that we can render with them (PORT3240: only while the device is not lost, retail 0x10A47C50)
	if ( GLegacyDirect3DDevice9->TestCooperativeLevel() == D3D_OK )
	{
		UnlockBinkTextures( BinkTextures.TextureSet, Bink );
	}
}

/** retail 0x10A47CE0 */
void FBinkMovieRenderClient::BeginRenderFrame()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderFMV"));

	check(Viewport);
	RHIBeginDrawingViewport( Viewport->GetViewportRHI() );
}

/** retail 0x10A47DE0 */
void FBinkMovieRenderClient::EndRenderFrame()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("EndRenderFMV"));

	check(Viewport);
	RHIEndDrawingViewport( Viewport->GetViewportRHI(), TRUE, TRUE );
}

/**
 * Retail 0x10CBB8F0 (UnSubtitleManager.cpp, called by 0x10A47EE0 with the movie's subtitle font): the text is centered horizontally in the
 * rectangle, its bottom sits 24 pixels above the rectangle bottom, drawn four times in black one pixel off in every diagonal and once in the color.
 */
static void BinkDisplaySubtitle( FCanvas* Canvas, const TCHAR* Text, FIntRect Parms, const FLinearColor& Color, UFont* Font )
{
	check( GEngine );
	check( Canvas );

	if( !Font )
	{
		if( !GEngine->MediumFont )
		{
			warnf( TEXT( "NULL GEngine->MediumFont - subtitles not rendering!" ) );
			return;
		}
		Font = GEngine->MediumFont;
	}

	Parms.Max.Y -= 24;

	INT XL, YL;
	StringSize( Font, XL, YL, TEXT("%s"), Text );

	const INT X = Parms.Min.X + (Parms.Max.X - Parms.Min.X) / 2 - XL / 2;
	const INT Y = Parms.Max.Y - YL;

	DrawString( Canvas, (FLOAT)(X - 1), (FLOAT)(Y - 1), Text, Font, FLinearColor::Black, 1.0f, 1.0f );
	DrawString( Canvas, (FLOAT)(X - 1), (FLOAT)(Y + 1), Text, Font, FLinearColor::Black, 1.0f, 1.0f );
	DrawString( Canvas, (FLOAT)(X + 1), (FLOAT)(Y + 1), Text, Font, FLinearColor::Black, 1.0f, 1.0f );
	DrawString( Canvas, (FLOAT)(X + 1), (FLOAT)(Y - 1), Text, Font, FLinearColor::Black, 1.0f, 1.0f );
	DrawString( Canvas, (FLOAT)X, (FLOAT)Y, Text, Font, Color, 1.0f, 1.0f );
}

/**
 * Render the latest decoded frame of the movie (retail 0x10A47EE0)
 */
void FBinkMovieRenderClient::RenderFrame(BINK* Bink, const TCHAR* Subtitle, UBOOL bLoadingMovie, UFont* SubtitleFont)
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("RenderFMV"));

	check(bInitializedMovieRendering);
	check(Viewport);

	UINT FrameWidth, FrameHeight;
	UINT FrameOffsetX = 0;
	UINT FrameOffsetY = 0;

	// Scale FrameWidth or FrameHeight to preserve movie aspect ratio and calculate FrameOffset
	// to display frame at center of screen
	const FLOAT MovieAspectRatio = (FLOAT) Bink->Width / Bink->Height;
	const FLOAT ScreenAspectRatio = (FLOAT) Viewport->GetSizeX() / Viewport->GetSizeY();
	if ( ScreenAspectRatio < MovieAspectRatio )
	{
		FrameWidth = Viewport->GetSizeX();
		FrameHeight = appTrunc( Viewport->GetSizeX() / MovieAspectRatio );
		FrameOffsetY = (Viewport->GetSizeY() - FrameHeight) / 2;
	}
	else
	{
		FrameWidth = appTrunc( Viewport->GetSizeY() * MovieAspectRatio );
		FrameHeight = Viewport->GetSizeY();
		FrameOffsetX = (Viewport->GetSizeX() - FrameWidth) / 2;
	}

	// Clear front buffer, because we preserve movie aspect ratio during playback and we want to have black
	// stripes (at top and bottom of the screen). If we didn't do that we would have there last rendered scene
	RHIClear(TRUE,FLinearColor::Black,FALSE,0.0f,FALSE,0);

	// PORT3240: retail 0x10A48132..0x10A48189 draws only while the device is not lost (TestCooperativeLevel == D3D_OK) and hands
	// Draw_Bink_textures (0x10CA91D0, POSITIONT = pre-transformed PIXEL coordinates) the pixel offsets with scale 1.0. The Gears
	// RHI path passed normalized -1..1 coordinates here, which drew a 2-pixel quad: every full-screen movie (Webzen intro,
	// loading screens) rendered black.
	extern IDirect3DDevice9* GLegacyDirect3DDevice9;
	if ( GLegacyDirect3DDevice9->TestCooperativeLevel() == D3D_OK )
	{
		DrawBinkTextures(
			BinkTextures.TextureSet,
			FrameWidth,
			FrameHeight,
			(FLOAT)FrameOffsetX,
			(FLOAT)FrameOffsetY,
			1.0f,
			1.0f,
			1.0f
			);

		// only process subtitles if we have an engine
		// PORT3240: retail 0x10A48136 - the subtitles are drawn inside the device-OK branch too (skipped while the device is lost)
		if( GEngine && GEngine->Client )
		{
			const UBOOL bNeedsNormalSubtitle = Subtitle && Subtitle[0] && GEngine->bSubtitlesEnabled;
			if( bLoadingMovie || bNeedsNormalSubtitle )
			{
				// create a temporary FCanvas object with the viewport so it can get the screen size (flushed by its destructor)
				FCanvas Canvas(Viewport, NULL);

				// the retail rectangle: 20%..80% of the width, 80%..95% of the height
				const DOUBLE SizeX = (DOUBLE)Viewport->GetSizeX();
				const DOUBLE SizeY = (DOUBLE)Viewport->GetSizeY();
				FIntRect SafeZone( (INT)(SizeX * (DOUBLE)0.2f), (INT)(SizeY * (DOUBLE)0.8f), (INT)(SizeX * (DOUBLE)0.8f), (INT)(SizeY * (DOUBLE)0.95f) );
				BinkDisplaySubtitle( &Canvas, Subtitle, SafeZone, FLinearColor::White, SubtitleFont );
			}
		}
	}
}

/**
 * Creates the internal bink frame buffer textures
 */
void FBinkMovieRenderClient::FInternalBinkTextures::Init(HBINK Bink)
{
	if( !bInitialized )
	{
		check(Bink);

		// allocate the texture set info and zero it (PORT3240: retail 0x10A48330 allocates and zeroes the 216 byte set, no render resource)
		TextureSet = (FBinkTextureSet*)appMalloc(sizeof(FBinkTextureSet),8);
		appMemzero(TextureSet,sizeof(FBinkTextureSet));
		// get information about the YUV frame buffers required by Bink
		BinkGetFrameBuffersInfo( Bink, &TextureSet->bink_buffers );
		// create the YUV frame buffers required for decoding by Bink
		CreateBinkTextures( TextureSet );
		bInitialized=TRUE;
	}

}

/**
 * Clears the internal bink frame buffer textures
 */
void FBinkMovieRenderClient::FInternalBinkTextures::Clear()
{
	if( bInitialized )
	{
		FreeBinkTextures( TextureSet );
		appFree( TextureSet );
		TextureSet = NULL;
		bInitialized=FALSE;
	}
}

/**
 * Creates the internal bink shaders
 */
void FBinkMovieRenderClient::FInternalBinkShaders::Init()
{
	if( !bInitialized )
	{
		// shaders for converting from YUV(+Alpha) to RGB(+Alpha)
		CreateBinkShaders();
		bInitialized=TRUE;
	}
}

/**
 * Frees the internal bink shaders
 */
void FBinkMovieRenderClient::FInternalBinkShaders::Clear()
{
	if( bInitialized )
	{
		FreeBinkShaders();
		bInitialized=FALSE;
	}
}

#endif //USE_BINK_CODEC
