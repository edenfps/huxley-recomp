/**
 * Port 3240: engine state the GameSpy subsystem shares with Engine code in the exe.
 */
#include "OnlineSubsystemGameSpy.h"

#if WITH_UE3_NETWORKING

#if !defined(GAMESPY_ENGINE_HAS_VOICEDATACOMMON) && !defined(ENGINE_DEFINES_GVOICEDATA)
/**
 * The global voice packet state (exe 0x123DB110: four local packets, then the remote packet list at 0x123DB2C0). In the exe it
 * is an Engine global (UNetConnection voice handling at 0x10F01410 and the Huxley net code at 0x11C6BD80 use it). Defined
 * here so this module links on its own; when Engine/Src defines GVoiceData, build with -DENGINE_DEFINES_GVOICEDATA=1 (or
 * delete this block).
 */
FVoiceData GVoiceData;
#endif

#endif	//#if WITH_UE3_NETWORKING

/*-----------------------------------------------------------------------------
	Port 3240: the GameSpy SDK platform layer the exe statically links (gsPlatformUtil / gsPlatformThread, retail 0x10920B30..0x10922880).
	No GameSpy source is available; these are reconstructed from the retail code. Nothing in the exe calls them (no xrefs); they are
	kept as the exe has them: the unique id (registry) + memory function table of gsCommon (retail data 0x12359CB4) and the thread /
	semaphore / critical section wrappers.
-----------------------------------------------------------------------------*/

#if _WINDOWS

#include <time.h>

// retail 0x12359C08: the SDK's pseudo random seed (Park-Miller, multiplier 16807)
static INT GGSIRandSeed = 1;

// retail 0x10920B30
static void gsiSRand(INT Seed)
{
	GGSIRandSeed = Seed ? (Seed & 0x7FFFFFFF) : 1;
}

// retail 0x10920BB0: one step of the generator (16807 * Seed mod 2^31-1 done with 16 bit halves)
static UINT gsiRandStep(UINT Seed)
{
	UINT Low = 16807 * (WORD)Seed + (((16807 * (Seed >> 16)) & 0x7FFF) << 16);
	if (Low > 0x7FFFFFFF)
	{
		Low = (Low & 0x7FFFFFFF) + 1;
	}
	const UINT Result = Low + ((16807 * (Seed >> 16)) >> 15);
	if (Result > 0x7FFFFFFF)
	{
		return (Result & 0x7FFFFFFF) + 1;
	}
	return Result;
}

// retail 0x10920B90
static INT gsiRand()
{
	GGSIRandSeed = (INT)gsiRandStep((UINT)GGSIRandSeed);
	return GGSIRandSeed;
}

// retail 0x10920B60
static INT gsiRandInt(INT Min, INT Max)
{
	if (Max == Min)
	{
		return Min;
	}
	return Min + (INT)((UINT)gsiRand() % (UINT)(Max - Min));
}

// retail 0x10921950: a random id "xxxx-xxxx-xxxx-xxxx" of letters and digits, seeded from the performance counter, tick count, time and clock
static char* gsiGenerateID(char* KeyVal)
{
	char Charset[64];
	strcpy(Charset, "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ");
	LARGE_INTEGER PerformanceCount;
	DWORD Seed = 0;
	if (QueryPerformanceCounter(&PerformanceCount))
	{
		Seed = PerformanceCount.HighPart ^ PerformanceCount.LowPart;
	}
	Seed ^= GetTickCount();
	Seed ^= (DWORD)_time64(NULL);
	#undef clock	// the engine's clock(Timer) profiling macro hides the CRT function
	gsiSRand((INT)((DWORD)clock() ^ Seed));
	for (INT Index = 0; Index < 19; Index++)
	{
		if (Index == 4 || Index == 9 || Index == 14)
		{
			KeyVal[Index] = '-';
		}
		else
		{
			KeyVal[Index] = Charset[gsiRandInt(0, 62)];
		}
	}
	KeyVal[19] = 0;
	return KeyVal;
}

// retail 0x10921810 (GOAGetUniqueID): the machine id of the SDK, kept in HKCU\Software\GameSpy\GameSpy 3D\Registration "Crypt" (a
// 19 character id is generated and stored on first use); the dashes are squeezed out of the returned 16 character string.
char* gsiGetUniqueID()
{
	static char KeyVal[260];
	DWORD Type = REG_SZ;
	DWORD Size = 260;
	DWORD Disposition;
	HKEY Key = NULL;
	const UBOOL bMissing = RegOpenKeyExA(HKEY_CURRENT_USER, "Software\GameSpy\GameSpy 3D\Registration", 0, KEY_ALL_ACCESS, &Key) != ERROR_SUCCESS;
	LONG Result = RegQueryValueExA(Key, "Crypt", 0, &Type, (LPBYTE)KeyVal, &Size);
	if (Result != ERROR_SUCCESS || strlen(KeyVal) != 19)
	{
		gsiGenerateID(KeyVal);
		if (bMissing)
		{
			Result = RegCreateKeyExA(HKEY_CURRENT_USER, "Software\GameSpy\GameSpy 3D\Registration", 0, 0, 0, KEY_ALL_ACCESS, 0, &Key, &Disposition);
		}
		RegSetValueExA(Key, "Crypt", 0, REG_SZ, (const BYTE*)KeyVal, (DWORD)strlen(KeyVal) + 1);
	}
	RegCloseKey(Key);
	memmove(KeyVal + 4, KeyVal + 5, 4);
	memmove(KeyVal + 8, KeyVal + 10, 4);
	memmove(KeyVal + 12, KeyVal + 15, 4);
	KeyVal[16] = 0;
	return KeyVal;
}

// retail 0x10921A50 / 0x10921A70 / 0x10921A90 / 0x10921AB0
static void* gsiMalloc(size_t Size) { return malloc(Size); }
static void gsiFree(void* Block) { free(Block); }
static void* gsiRealloc(void* Block, size_t Size) { return realloc(Block, Size); }
static void* gsiMemalign(size_t Alignment, size_t Size) { return _aligned_malloc(Size, Alignment); }

// retail data 0x12359CB4: the SDK's platform function table (unique id, malloc, free, realloc, memalign)
struct FGSIPlatformFunctions
{
	char*	(*GetUniqueID)();
	void*	(*Malloc)(size_t);
	void	(*Free)(void*);
	void*	(*Realloc)(void*, size_t);
	void*	(*Memalign)(size_t, size_t);
};
FGSIPlatformFunctions GGSIPlatformFunctions = { gsiGetUniqueID, gsiMalloc, gsiFree, gsiRealloc, gsiMemalign };

// gsPlatformThread wrappers (retail 0x10922740..0x1092287C)
void gsiInitializeCriticalSection(CRITICAL_SECTION* Section)	{ InitializeCriticalSection(Section); }	// 0x10922740
void gsiEnterCriticalSection(CRITICAL_SECTION* Section)			{ EnterCriticalSection(Section); }		// 0x10922750
void gsiLeaveCriticalSection(CRITICAL_SECTION* Section)			{ LeaveCriticalSection(Section); }		// 0x10922760
void gsiDeleteCriticalSection(CRITICAL_SECTION* Section)		{ DeleteCriticalSection(Section); }		// 0x10922770
// 0x10922780: TRUE when the semaphore could be taken (WAIT_OBJECT_0) or was abandoned (0x80) right now
INT gsiTryWaitSemaphore(HANDLE Semaphore)
{
	const DWORD Result = WaitForSingleObject(Semaphore, 0);
	return (Result == WAIT_ABANDONED || Result == WAIT_OBJECT_0) ? 1 : 0;
}
HANDLE gsiCreateSemaphore(LONG InitialCount, LONG MaxCount, const char* Name)	{ return CreateSemaphoreA(NULL, InitialCount, MaxCount, Name); }	// 0x109227C0
DWORD gsiWaitForSemaphore(HANDLE Semaphore, DWORD Milliseconds)					{ return WaitForSingleObject(Semaphore, Milliseconds); }			// 0x109227F0
void gsiReleaseSemaphore(HANDLE Semaphore, LONG ReleaseCount)					{ ReleaseSemaphore(Semaphore, ReleaseCount, NULL); }				// 0x10922810
void gsiCloseHandle(HANDLE Object)												{ CloseHandle(Object); }											// 0x10922830
// 0x10922840: starts a thread; 0 and *OutThread = handle on success, -1 when CreateThread failed
INT gsiStartThread(SIZE_T StackSize, LPTHREAD_START_ROUTINE StartAddress, void* Parameter, HANDLE* OutThread)
{
	DWORD ThreadId;
	HANDLE Thread = CreateThread(NULL, StackSize, StartAddress, Parameter, 0, &ThreadId);
	if (Thread == NULL)
	{
		return -1;
	}
	*OutThread = Thread;
	return 0;
}

#endif	//#if _WINDOWS
