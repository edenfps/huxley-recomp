/*=============================================================================
	bink.h: PORT3240 stand-in for the RAD Bink SDK header (the SDK is not part of this tree).

	Only what HuxleyMMOGame.exe uses of binkw32.dll is declared, written from the exe's import table (18 imports) and the argument usage at the call sites
	(FFullScreenMovieBink 0x10A47BB0 .. 0x10A4AA50, UCodecMovieBink 0x10CA9050 .. 0x10CA9F16):
	  BinkOpen@8 BinkClose@4 BinkDoFrame@4 BinkNextFrame@4 BinkWait@4 BinkShouldSkip@4 BinkPause@8 BinkGoto@12 BinkGetKeyFrame@12 BinkGetRects@8
	  BinkGetRealtime@12 BinkGetSummary@8 BinkGetFrameBuffersInfo@8 BinkRegisterFrameBuffers@8 BinkSetVolume@12 BinkSetSoundTrack@8 BinkSetSoundSystem@8
	  BinkOpenDirectSound@4
	The DLL is loaded at run time (GetProcAddress with the stdcall decorated names). When binkw32.dll is absent every call fails cleanly (BinkOpen returns
	NULL, FFullScreenMovieBink::StaticInitialize falls back to the null movie player, UCodecMovieBink::IsSupported returns FALSE).
	Calls the exe does not import (BinkSetMemory, BinkSetIOSize, BinkControlBackgroundIO, async decode, speaker volumes) are optional exports that are
	looked up the same way and silently skipped when the DLL does not export them.
=============================================================================*/

#ifndef BINK_H_
#define BINK_H_

#define RADLINK __stdcall
#define RADEXPLINK __stdcall
#define RADEXPFUNC
#define RADDEFFUNC
typedef signed char		S8;
typedef unsigned char	U8;
typedef short			S16;
typedef unsigned short	U16;
typedef int				S32;
typedef unsigned int	U32;
typedef float			F32;
typedef double			F64;

typedef unsigned int	BINKU32;
typedef int				BINKS32;

/* BinkOpen flags (values as passed by the exe: file open 0x4400 = BINKSNDTRACK | BINKNOFRAMEBUFFERS, memory open 0x04004400, codec 0x04000400) */
#define BINKNOFRAMEBUFFERS	0x00000400
#define BINKSNDTRACK		0x00004000
#define BINKFROMMEMORY		0x04000000
/* flags only used by code paths the retail exe does not take: kept so the sources compile; the DLL ignores unknown bits */
#define BINKALPHA			0x00100000
#define BINKIOSIZE			0x01000000

/* BinkGoto / BinkGetKeyFrame flags (the exe passes 1 for both) */
#define BINKGOTOQUICK		1
#define BINKGETKEYNEXT		1

/* BinkGetRects flags: the exe passes 0 (0x10CA9050) */
#define BINKSURFACEFAST		0

/* BinkControlBackgroundIO (not imported by the exe) */
#define BINKBGIOSUSPEND		1
#define BINKBGIORESUME		2

#define BINKMAXDIRTYRECTS	8
#define BINKMAXFRAMEBUFFERS	2

typedef struct BINKRECT
{
	BINKS32 Left, Top, Width, Height;
} BINKRECT;

/** exe 0x10CA9050: dirty rectangles at +56 (16 bytes each), Frames at +8, FrameNum at +12, NumTracks at +224 (0x10A496E0). */
typedef struct BINK
{
	BINKU32 Width;					// 0
	BINKU32 Height;					// 4
	BINKU32 Frames;					// 8   number of frames (1 based)
	BINKU32 FrameNum;				// 12  frame to be displayed (1 based)
	BINKU32 LastFrameNum;			// 16
	BINKU32 FrameRate;				// 20
	BINKU32 FrameRateDiv;			// 24
	BINKU32 ReadError;				// 28
	BINKU32 OpenFlags;				// 32
	BINKU32 BinkType;				// 36
	BINKU32 Size;					// 40
	BINKU32 FrameSize;				// 44
	BINKU32 SndSize;				// 48
	BINKU32 FrameChangePercent;		// 52
	BINKRECT FrameRects[BINKMAXDIRTYRECTS];	// 56
	BINKS32 NumRects;				// 184
	BINKU32 Reserved[9];			// 188 (DLL private)
	BINKU32 NumTracks;				// 224
	BINKU32 Reserved2[64];			// DLL private tail (the DLL owns the allocation, this only keeps the declared size generous)
} BINK;

typedef BINK* HBINK;

/** one plane = allocate flag + buffer pointer + pitch (12 bytes; BINKFRAMEPLANESET 48 bytes: the exe's 216 byte FBinkTextureSet at 0x10A48330 = 64 + 24 + 2 * 48 + 32). */
typedef struct BINKFRAMEPLANE
{
	BINKS32 Allocate;	// set by BinkGetFrameBuffersInfo: non zero when the application has to allocate this plane
	void* Buffer;
	BINKU32 BufferPitch;
} BINKFRAMEPLANE;

typedef struct BINKFRAMEPLANESET
{
	BINKFRAMEPLANE YPlane;
	BINKFRAMEPLANE cRPlane;
	BINKFRAMEPLANE cBPlane;
	BINKFRAMEPLANE APlane;
} BINKFRAMEPLANESET;

/** exe 0x10A48330: written by BinkGetFrameBuffersInfo, read by BinkRegisterFrameBuffers; TotalFrames +0, FrameNum +20, Frames[] +24 (32 bytes each). */
typedef struct BINKFRAMEBUFFERS
{
	BINKS32 TotalFrames;
	BINKS32 YABufferWidth;
	BINKS32 YABufferHeight;
	BINKS32 cRcBBufferWidth;
	BINKS32 cRcBBufferHeight;
	BINKS32 FrameNum;
	BINKFRAMEPLANESET Frames[BINKMAXFRAMEBUFFERS];
} BINKFRAMEBUFFERS;

/** exe 0x10A49BF0: 14 dwords are written by BinkGetRealtime; the buffer is padded for safety. */
typedef struct BINKREALTIME
{
	BINKU32 FrameNum;
	BINKU32 FrameRate;
	BINKU32 FrameRateDiv;
	BINKU32 Frames;
	BINKU32 FramesTime;
	BINKU32 FramesVideoDecompTime;
	BINKU32 FramesAudioDecompTime;
	BINKU32 FramesReadTime;
	BINKU32 FramesIdle;
	BINKU32 FramesThread;
	BINKU32 ReadBufferSize;
	BINKU32 ReadBufferUsed;
	BINKU32 FramesDataRate;
	BINKU32 Unused13;
	BINKU32 Padding[18];
} BINKREALTIME;

/** BinkGetSummary output (debug logging only, commented out in the sources); padded. */
typedef struct BINKSUMMARY
{
	BINKU32 Width;
	BINKU32 Height;
	BINKU32 TotalTime;
	BINKU32 FileFrameRate;
	BINKU32 Padding[60];
} BINKSUMMARY;

/** The run time loaded binkw32.dll exports. A NULL member was not exported. */
struct FBinkAPI
{

	HBINK	(RADLINK *Open)(const char* Name,BINKU32 Flags);
	void	(RADLINK *Close)(HBINK Bink);
	BINKS32	(RADLINK *DoFrame)(HBINK Bink);
	void	(RADLINK *NextFrame)(HBINK Bink);
	BINKS32	(RADLINK *Wait)(HBINK Bink);
	BINKS32	(RADLINK *ShouldSkip)(HBINK Bink);
	BINKS32	(RADLINK *Pause)(HBINK Bink,BINKS32 Pause);
	void	(RADLINK *Goto)(HBINK Bink,BINKU32 Frame,BINKS32 Flags);
	BINKU32	(RADLINK *GetKeyFrame)(HBINK Bink,BINKU32 Frame,BINKS32 Flags);
	BINKS32	(RADLINK *GetRects)(HBINK Bink,BINKU32 Flags);
	void	(RADLINK *GetRealtime)(HBINK Bink,BINKREALTIME* Info,BINKU32 Frames);
	void	(RADLINK *GetSummary)(HBINK Bink,BINKSUMMARY* Summary);
	void	(RADLINK *GetFrameBuffersInfo)(HBINK Bink,BINKFRAMEBUFFERS* Buffers);
	void	(RADLINK *RegisterFrameBuffers)(HBINK Bink,BINKFRAMEBUFFERS* Buffers);
	void	(RADLINK *SetVolume)(HBINK Bink,BINKU32 TrackID,BINKS32 Volume);
	BINKS32	(RADLINK *SetSoundTrack)(BINKU32 TotalTracks,BINKU32* Tracks);
	BINKS32	(RADLINK *SetSoundSystem)(void* OpenFunction,BINKU32 Param);
	void*	OpenDirectSound;	// the function pointer BinkSetSoundSystem expects (export "BinkOpenDirectSound@4")
	// optional, not imported by the exe
	void	(RADLINK *SetIOSize)(BINKU32 Size);
	BINKS32	(RADLINK *ControlBackgroundIO)(HBINK Bink,BINKU32 Control);
	void	(RADLINK *SetMemory)(void* (RADLINK *Alloc)(BINKU32),void (RADLINK *Free)(void*));
	char*	(RADLINK *GetError)(void);
};

extern FBinkAPI GBinkAPI;
/** PORT3240: obsolete run time loader (Engine/Src/FullScreenMovie.cpp). binkw32.dll is a normal static import like in the retail exe, nothing uses GBinkAPI any more. */

/*
 * The 18 imports of HuxleyMMOGame.exe, linked through ThirdParty/Lib/binkw32.lib (made from Bink/Lib/binkw32.def by Bink/Lib/mk_import_lib.cmd).
 * The retail call sites pass BinkSetSoundSystem(BinkOpenDirectSound, 0): Bink opens its own DirectSound, the exe's DSOUND.dll ordinal imports
 * belong to the engine audio device (DirectSoundCreate etc.), not to the movie player.
 */
#pragma comment(lib, "binkw32.lib")
// binkw32.lib (lib /def of the decorated exports) names its thunks __imp___X@N; bind the dllimport refs (__imp__X@N) to them.
#pragma comment(linker, "/alternatename:__imp__BinkOpen@8=__imp___BinkOpen@8")
#pragma comment(linker, "/alternatename:__imp__BinkPause@8=__imp___BinkPause@8")
#pragma comment(linker, "/alternatename:__imp__BinkGetRects@8=__imp___BinkGetRects@8")
#pragma comment(linker, "/alternatename:__imp__BinkGetSummary@8=__imp___BinkGetSummary@8")
#pragma comment(linker, "/alternatename:__imp__BinkGetKeyFrame@12=__imp___BinkGetKeyFrame@12")
#pragma comment(linker, "/alternatename:__imp__BinkGoto@12=__imp___BinkGoto@12")
#pragma comment(linker, "/alternatename:__imp__BinkSetVolume@12=__imp___BinkSetVolume@12")
#pragma comment(linker, "/alternatename:__imp__BinkSetSoundTrack@8=__imp___BinkSetSoundTrack@8")
#pragma comment(linker, "/alternatename:__imp__BinkWait@4=__imp___BinkWait@4")
#pragma comment(linker, "/alternatename:__imp__BinkShouldSkip@4=__imp___BinkShouldSkip@4")
#pragma comment(linker, "/alternatename:__imp__BinkNextFrame@4=__imp___BinkNextFrame@4")
#pragma comment(linker, "/alternatename:__imp__BinkGetRealtime@12=__imp___BinkGetRealtime@12")
#pragma comment(linker, "/alternatename:__imp__BinkClose@4=__imp___BinkClose@4")
#pragma comment(linker, "/alternatename:__imp__BinkDoFrame@4=__imp___BinkDoFrame@4")
#pragma comment(linker, "/alternatename:__imp__BinkGetFrameBuffersInfo@8=__imp___BinkGetFrameBuffersInfo@8")
#pragma comment(linker, "/alternatename:__imp__BinkOpenDirectSound@4=__imp___BinkOpenDirectSound@4")
#pragma comment(linker, "/alternatename:__imp__BinkRegisterFrameBuffers@8=__imp___BinkRegisterFrameBuffers@8")
#pragma comment(linker, "/alternatename:__imp__BinkSetSoundSystem@8=__imp___BinkSetSoundSystem@8")
extern "C"
{
	__declspec(dllimport) HBINK		RADLINK BinkOpen(const char* Name,BINKU32 Flags);
	__declspec(dllimport) void		RADLINK BinkClose(HBINK Bink);
	__declspec(dllimport) BINKS32	RADLINK BinkDoFrame(HBINK Bink);
	__declspec(dllimport) void		RADLINK BinkNextFrame(HBINK Bink);
	__declspec(dllimport) BINKS32	RADLINK BinkWait(HBINK Bink);
	__declspec(dllimport) BINKS32	RADLINK BinkShouldSkip(HBINK Bink);
	__declspec(dllimport) BINKS32	RADLINK BinkPause(HBINK Bink,BINKS32 Pause);
	__declspec(dllimport) void		RADLINK BinkGoto(HBINK Bink,BINKU32 Frame,BINKS32 Flags);
	__declspec(dllimport) BINKU32	RADLINK BinkGetKeyFrame(HBINK Bink,BINKU32 Frame,BINKS32 Flags);
	__declspec(dllimport) BINKS32	RADLINK BinkGetRects(HBINK Bink,BINKU32 Flags);
	__declspec(dllimport) void		RADLINK BinkGetRealtime(HBINK Bink,BINKREALTIME* Info,BINKU32 Frames);
	__declspec(dllimport) void		RADLINK BinkGetSummary(HBINK Bink,BINKSUMMARY* Summary);
	__declspec(dllimport) void		RADLINK BinkGetFrameBuffersInfo(HBINK Bink,BINKFRAMEBUFFERS* Buffers);
	__declspec(dllimport) void		RADLINK BinkRegisterFrameBuffers(HBINK Bink,BINKFRAMEBUFFERS* Buffers);
	__declspec(dllimport) void		RADLINK BinkSetVolume(HBINK Bink,BINKU32 TrackID,BINKS32 Volume);
	__declspec(dllimport) BINKS32	RADLINK BinkSetSoundTrack(BINKU32 TotalTracks,BINKU32* Tracks);
	__declspec(dllimport) BINKS32	RADLINK BinkSetSoundSystem(void* OpenFunction,BINKU32 Param);
	__declspec(dllimport) void*		RADLINK BinkOpenDirectSound(BINKU32 Param);
}

/** retail 0x10A4AA50: BinkSetSoundSystem(BinkOpenDirectSound, 0) */
inline BINKS32 BinkSoundUseDirectSound(void* DirectSound)						{ return BinkSetSoundSystem((void*)BinkOpenDirectSound,(BINKU32)(size_t)DirectSound); }

#endif
