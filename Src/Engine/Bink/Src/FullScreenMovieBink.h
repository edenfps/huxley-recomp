/*=============================================================================
	FullScreenMovieBink.h: Fullscreen movie playback support using Bink codec
	Copyright 1998-2011 Epic Games, Inc. All Rights Reserved.

	PORT3240: matches HuxleyMMOGame.exe (FFullScreenMovieBink 0x10A4AA50 ctor .. 0x10A4BA60 GameThreadPlayMovie). The member layout follows the retail object
	(168 bytes, offsets in the comments and checked by FFullScreenMovieBink::StaticLayoutChecks): the retail class has no overlay, pause, mute, DLC,
	LocateMovie or hide-rendering support, and its vtable ends after the FFullScreenMovieSupport interface.
=============================================================================*/

#ifndef _FULLSCREENMOVIEBINK_H_
#define _FULLSCREENMOVIEBINK_H_

#include "BinkHeaders.h"

// control if we should use background bink decoding
// PORT3240: the retail binkw32.dll import list has no async decode functions (BinkDoFrameAsync, BinkStartAsyncThread, ...)
#define USE_ASYNC_BINK 0

#if USE_ASYNC_BINK
extern BYTE GAsyncBinkThread1;
extern BYTE GAsyncBinkThread2;
#endif

/**
 * Bink full-screen movie player
 */
class FFullScreenMovieBink : public FFullScreenMovieSupport
{
public:

	/**
	 * Perform one-time initialization and create instance
	 *
	 * @param bUseSound - unused, the retail player (0x10A4B640, no parameters) always creates the Bink audio
	 * @return new instance if successful
	 */
	static FFullScreenMovieSupport* StaticInitialize(UBOOL bUseSound=TRUE);

	/**
	 * Destructor (retail 0x10A4B4F0)
	 */
	virtual ~FFullScreenMovieBink();

	// FTickableObject interface

	/** retail 0x10A49AB0 */
	virtual void Tick(FLOAT DeltaTime);

	/** retail 0x10A47090 */
	virtual UBOOL IsTickable();

	// FViewportClient interface

	/** retail 0x10A4B6D0: consumes every pressed key while a movie plays, Start/A/Escape/SpaceBar/LeftMouseButton skip a skippable movie */
	virtual UBOOL InputKey(FViewport* Viewport,INT ControllerId,FName Key,EInputEvent Event,FLOAT AmountDepressed,UBOOL bGamepad);

	/** retail 0x10A470C0 */
	virtual void CloseRequested(FViewport* Viewport);

	/** retail 0x10A470F0 */
	virtual UBOOL RequiresKeyboardInput() const;

	// FFullScreenMovieSupport interface (retail vtable slots 6..13)

	/** retail 0x10A4BA60 */
	virtual void GameThreadPlayMovie(EMovieMode InMovieMode, const TCHAR* MovieFilename, INT StartFrame=0);

	/** retail 0x10A4B8D0 (DelayInSeconds and bForceStop are not used by the retail function) */
	virtual void GameThreadStopMovie(FLOAT DelayInSeconds=0.0f,UBOOL bWaitForMovie=TRUE,UBOOL bForceStop=FALSE);

	/** retail 0x10A47150 */
	virtual void GameThreadWaitForMovie();

	/** retail 0x10A48780 */
	virtual UBOOL GameThreadIsMovieFinished(const TCHAR* MovieFilename);

	/** retail 0x10A488C0 */
	virtual UBOOL GameThreadIsMoviePlaying(const TCHAR* MovieFilename);

	/** retail 0x10A489E0 */
	virtual FString GameThreadGetLastMovieName();

	/** retail 0x10A484E0 */
	virtual void GameThreadInitiateStartupSequence();

	/** retail 0x10A47160 */
	virtual INT GameThreadGetCurrentFrame();

	/**
	 * Retail vtable slot 14 (0x10A48A30), called by the D3D device reset (D3DDevice.cpp, after the dynamic RHI resources were released) with no
	 * arguments: frees the internal Bink textures of the render client so they are recreated by the next MovieInitRendering.
	 * PORT3240: FFullScreenMovieSupport (Engine/Inc/FullScreenMovie.h) still declares Mute/ShouldPlayLoadingMovie/SetPlayLoadingMovie in the slots
	 * the retail interface uses for this function; when the interface declares ReleaseRenderResources this becomes the override.
	 */
	virtual void ReleaseRenderResources();

protected:

	/**
	 * Constructor (retail 0x10A4AA50)
	 */
	FFullScreenMovieBink();

private:

	/** Compile time check of the member offsets against the retail object (defined in the .inl, never called). */
	static void StaticLayoutChecks();

	/** retail 0x10A49110: opens a Bink movie with streaming from disk, using the localized file when it exists */
	UBOOL OpenStreamedMovie(const TCHAR* MovieFilename);

	/** retail 0x10A48A60: loads the entire Bink movie into RAM (MemoryMovieBytes) and opens it; fills the startup movie buffer when given */
	UBOOL OpenPreloadedMovie(const TCHAR* MovieFilename, void** OutBuffer, DWORD* OutBufferSize);

	/** retail 0x10A49BF0: render thread side of the movie start */
	UBOOL PlayMovie(EMovieMode InMovieMode, const TCHAR* MovieFilename, void* Buffer=NULL, DWORD BufferSize=0, INT StartFrame=0, UBOOL bIsSkippable=FALSE);

	/** retail 0x10A492E0 */
	UBOOL StopMovie();

	/** retail 0x10A49320: per-frame processing, including rendering to the screen */
	UBOOL PumpMovie();

	/** retail 0x10A48CB0: stop the current movie and proceed to the next startup movie */
	void StopCurrentAndPlayNext();

	/** retail 0x10A4A6A0: process the next step in the startup sequence */
	UBOOL ProcessNextStartupSequence();

	/** retail +8: signaled while no movie plays */
	FEvent* MovieFinishEvent;

	/** retail +12: signaled when the memory preloaded movie was read */
	FEvent* MemoryReadEvent;

	/** retail +16: the read in data for memory playback */
	TArray<BYTE> MemoryMovieBytes;

	/** retail +28: game thread's copy of the movie name */
	FString GameThreadMovieName;

	/** retail +40: movie thread's copy of the movie name (the name of the movie most recently started) */
	FString MovieName;

	/** retail +52: playback mode of the current movie */
	EMovieMode MovieMode;

	/** retail +56: delay counter for delayed movie stop */
	FLOAT MovieStopDelay;

	/** retail +60 / +64: frame information */
	INT CurrentFrame, NumFrames;

	/** retail +68 */
	DOUBLE FrameRate;

	/** retail +76: bink handle */
	BINK* Bink;

	/** retail +80 (not read by any retail function) */
	UBOOL bHasPausedBackgroundCaching;

	/** retail +84: TRUE if the movie can be skipped with a button press */
	UBOOL bIsMovieSkippable;

	/** retail +88: TRUE if we manually started the rendering thread and it needs to be stopped */
	UBOOL bRenderingThreadStarted;

	/** retail +92: used to save/restore the global flag */
	UBOOL SavedGUseThreadedRendering;

	/** Buffer to store information about the startup movie sequence (retail element size 28) */
	class FStartupMovie
	{
	public:
		/** Constructor (retail 0x10A48E00) */
		FStartupMovie(const FString& InMovieName, UBOOL bInNeverFreeBuffer);
		/** Destructor (retail 0x10A48E60) */
		~FStartupMovie();
		/** Name of the movie */
		const FString MovieName;
		/** Movie bytes loaded from disk. Stays resident until movie finishes playing */
		void* Buffer;
		/** Size of the movie buffer */
		DWORD BufferSize;
		/** Used to signal when asynch loading of movie buffer has finished */
		FThreadSafeCounter LoadCounter;
		/** if TRUE then the movie buffer stays in memory */
		UBOOL bNeverFreeBuffer;
	};

	/** retail +96: list of movies which are loaded and played at startup */
	TArray<FStartupMovie> StartupMovies;

	/** retail +108: where are we in the startup sequence (-1 means normal playback) */
	INT StartupSequenceStep;

	/** retail +112 */
	UBOOL bIsWaitingForEndOfRequiredMovies;

	/** retail +116: list of startup movie names. from config */
	TArray<FString> StartupMovieNames;
	/** retail +128: list of movie names that stay resident. from config */
	TArray<FString> AlwaysLoadedMovieNames;
	/** retail +140: list of skippable movie names. from config (plus the localized "_<language>" variants) */
	TArray<FString> SkippableMovieNames;

	/** retail +152: bink rendering */
	class FBinkMovieRenderClient* BinkRender;
	/** retail +156: bink audio */
	class FBinkMovieAudio* BinkAudio;
	/** retail +160: manages subtitle keys and text for the movies */
	class FSubtitleStorage* SubtitleStorage;
	/** retail +164: font of the subtitles, "FullScreenMovie" SubtitleFont in the engine ini (kept in the root set) */
	UFont* SubtitleFont;
};

/**
* Audio support for Bink movies (retail object, 12 bytes)
*/
class FBinkMovieAudio
{
public:
	/**
	 * Constructor (retail: inlined in the movie player constructor 0x10A4AA50)
	 */
	FBinkMovieAudio();

	/**
	 * Updates volume levels for movie voice and effects tracks (retail 0x10A47A00, called before playing movie)
	 */
	void UpdateVolumeLevels();

	/**
	 * Mutes the engine's sound (retail inlined in the movie open 0x10A49BF0)
	 */
	void PushSilence();

	/**
	 * Restores the engine's sound (retail inlined in 0x10A48CB0)
	 */
	void PopSilence();

	/**
	 * Setup the bink audio tracks which should be loaded (retail 0x10A49690)
	 * Should be called before opening bink movie for playback
	 */
	void SetSoundTracks();

	/**
	 * Routes audio tracks to appropriate channels (retail 0x10A496E0)
	 * Should be called after opening bink movie for playback
	 *
	 * @param Bink Handle to Bink interface
	 */
	void SetAudioChannels(BINK* Bink);

private:
	/** The volume to apply to foley tracks (everything but the voice tracks)  */
	FLOAT FoleyVolume;

	/** The volume to apply to the voice tracks (the localized track)  */
	FLOAT VoiceVolume;

	/** Saved master sound volume to restore after movie is done */
	FLOAT SavedMasterVolume;
};

/**
 * Rendering support for Bink movies
 */
class FBinkMovieRenderClient
{
public:

	/**
	 * Constructor (retail 0x10A47B20)
	 */
	FBinkMovieRenderClient(FViewportClient* InViewportClient);

	/**
	 * Destructor
	 */
	virtual ~FBinkMovieRenderClient();

	/**
	 * Create the viewport for rendering the movies to (retail 0x10A47250)
	 */
	void CreateViewport();

	/**
	 * Destroy the viewport that was created (retail 0x10A47340)
	 */
	void DestroyViewport();

	/**
	 * Initialize internal rendering structures for a particular movie (retail 0x10A48510)
	 *
	 * @param Bink Handle to Bink interface
	 * @return TRUE if successful
	 */
	UBOOL MovieInitRendering(BINK* Bink);

	/**
	 * Teardown internal rendering structures for a particular movie (retail 0x10A48400 plus the flag)
	 */
	void MovieCleanupRendering();

	/** TRUE if the internal Bink textures were created for the current movie */
	UBOOL IsInitialized() const
	{
		return bInitializedMovieRendering;
	}

	/**
	 * Start updating textures for a single movie frame (retail 0x10A47BB0)
	 *
	 * @param Bink Handle to Bink interface
	 */
	void BeginUpdateTextures(BINK* Bink);

	/**
	 * End updating textures for a single movie frame (retail 0x10A47C50)
	 *
	 * @param Bink Handle to Bink interface
	 */
	void EndUpdateTextures(BINK* Bink);

	/**
	 * Start rendering for a single movie frame (retail 0x10A47CE0)
	 */
	void BeginRenderFrame();

	/**
	 * End rendering for a single movie frame (retail 0x10A47DE0)
	 */
	void EndRenderFrame();

	/**
	 * Render the latest decoded frame of the movie (retail 0x10A47EE0)
	 *
	 * @param Bink Handle to Bink interface
	 * @param Subtitle The subtitle string to render this frame (can be NULL or empty)
	 * @param bLoadingMovie TRUE if we are rendering the loading movie
	 * @param SubtitleFont Font for the subtitle (NULL = GEngine->MediumFont)
	 */
	void RenderFrame(BINK* Bink, const TCHAR* Subtitle, UBOOL bLoadingMovie, UFont* SubtitleFont);

	// accessors

	FViewport* GetViewport()
	{
		return Viewport;
	}

private:
	/** Have we found a width and height from the movie and initialized rendering buffers */
	UBOOL bInitializedMovieRendering;
	/** Viewport used to render */
	FViewport* Viewport;
	/** TRUE if we have a widescreen display */
	UBOOL bIsWideScreen;
	/** Viewport client for input/event handling */
	FViewportClient* ViewportClient;

	/**
	 * Creates the internal bink frame buffer textures
	 */
	struct FInternalBinkTextures
	{
		FInternalBinkTextures() : bInitialized(FALSE) {}
		void Init(HBINK Bink);
		void Clear();

		/** internal frame buffers created for bink decoding. These are also used to render to the final surface */
		FBinkTextureSet* TextureSet;

		/** TRUE if internal bink frame buffer textures have been initialized */
		UBOOL bInitialized;
	};
	FInternalBinkTextures BinkTextures;

	/**
	 * Creates the shaders needed to copy the YUV texture results to a target
	 */
	struct FInternalBinkShaders
	{
		FInternalBinkShaders() : bInitialized(FALSE) {}
		~FInternalBinkShaders() { Clear(); }
		void Init();
		void Clear();

		/** TRUE if the internal bink shaders have been initialized. */
		UBOOL bInitialized;
	};
	static FInternalBinkShaders BinkShaders;

};


#endif //_FULLSCREENMOVIEBINK_H_
