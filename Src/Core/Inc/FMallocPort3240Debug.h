/*=============================================================================
	FMallocPort3240Debug.h: heap-corruption hunter (PORT3240, test runs only).

	Selected with -HEAPDEBUG on the command line (GCreateMalloc, LaunchEngineLoop.cpp). Every block gets a header (magic,
	size, raw pointer) and a tail canary; freed blocks are poisoned and kept in a quarantine ring before the memory goes back
	to the OS heap. Breaks into the debugger (debugrun.py prints the stack) on:
	  - Free/Realloc of a pointer this allocator never handed out (bad magic)       "HEAPDEBUG foreign"
	  - double free while the block is still quarantined                            "HEAPDEBUG double free"
	  - write past the end of a block (tail canary), seen at free time               "HEAPDEBUG overrun"
	  - write into a freed block (poison changed), seen when it leaves quarantine    "HEAPDEBUG use after free"
	Much slower and bigger than FMallocWindows; never for normal play.
=============================================================================*/

#ifndef _FMALLOC_PORT3240_DEBUG_H_
#define _FMALLOC_PORT3240_DEBUG_H_

extern "C" __declspec(dllimport) USHORT __stdcall RtlCaptureStackBackTrace( ULONG FramesToSkip, ULONG FramesToCapture, PVOID* BackTrace, PULONG BackTraceHash );

class FMallocPort3240Debug : public FMalloc
{
	enum { MAGIC_LIVE = 0x4C495645, MAGIC_FREED = 0x46524545, TAIL = 0xC0FFEE11, POISON = 0xDD };
	enum { QUARANTINE_COUNT = 1 << 16, QUARANTINE_BYTES = 256 << 20 };

	struct FHeader
	{
		void*	Raw;		// HeapAlloc result
		DWORD	Size;		// user size
		INT		Slot;		// quarantine slot while freed (first-free stack is FreeStacks[Slot])
		DWORD	Magic;
	};
	enum { STACK_DEPTH = 16 };
	void*	FreeStacks[QUARANTINE_COUNT][STACK_DEPTH];

	HANDLE	Heap;
	FHeader* Quarantine[QUARANTINE_COUNT];
	INT		QuarantineHead;
	SIZE_T	QuarantineBytes;

	static void Report( const char* What, void* Ptr )
	{
		char Buffer[256];
		sprintf_s( Buffer, sizeof(Buffer), "HEAPDEBUG %s %p\n", What, Ptr );
		OutputDebugStringA( Buffer );
		__debugbreak();
	}

	static FHeader* HeaderOf( void* Ptr )		{ return ((FHeader*)Ptr) - 1; }
	static DWORD* TailOf( FHeader* H )			{ return (DWORD*)((BYTE*)(H + 1) + H->Size); }

	void Release( FHeader* H )
	{
		// leaving quarantine: the poison must still be intact
		const BYTE* User = (const BYTE*)(H + 1);
		for ( DWORD i = 0; i < H->Size; i++ )
		{
			if ( User[i] != POISON )
			{
				Report( "use after free (write into freed block)", (void*)User );
				break;
			}
		}
		QuarantineBytes -= H->Size;
		HeapFree( Heap, 0, H->Raw );
	}

public:
	FMallocPort3240Debug() : QuarantineHead(0), QuarantineBytes(0)
	{
		Heap = HeapCreate( 0, 0, 0 );
		ULONG LFH = 2;
		HeapSetInformation( Heap, HeapCompatibilityInformation, &LFH, sizeof(LFH) );
		memset( Quarantine, 0, sizeof(Quarantine) );
		memset( FreeStacks, 0, sizeof(FreeStacks) );
	}

	virtual void* Malloc( DWORD Size, DWORD Alignment )
	{
		if ( Alignment < 16 ) Alignment = 16;
		const SIZE_T Total = sizeof(FHeader) + Size + sizeof(DWORD) + Alignment;
		BYTE* Raw = (BYTE*)HeapAlloc( Heap, 0, Total );
		if ( !Raw ) { Report( "out of memory", NULL ); return NULL; }
		BYTE* User = (BYTE*)(((SIZE_T)Raw + sizeof(FHeader) + Alignment - 1) & ~(SIZE_T)(Alignment - 1));
		FHeader* H = HeaderOf( User );
		H->Raw = Raw; H->Size = Size; H->Magic = MAGIC_LIVE;
		*TailOf(H) = TAIL;
		return User;
	}

	virtual void* Realloc( void* Ptr, DWORD NewSize, DWORD Alignment )
	{
		if ( !Ptr ) return NewSize ? Malloc( NewSize, Alignment ) : NULL;
		if ( !NewSize ) { Free( Ptr ); return NULL; }
		FHeader* H = HeaderOf( Ptr );
		if ( H->Magic != MAGIC_LIVE ) { Report( H->Magic == MAGIC_FREED ? "realloc of freed block" : "realloc of foreign pointer", Ptr ); }
		void* New = Malloc( NewSize, Alignment );
		memcpy( New, Ptr, Min<DWORD>( H->Size, NewSize ) );
		Free( Ptr );
		return New;
	}

	virtual void Free( void* Ptr )
	{
		if ( !Ptr ) return;
		FHeader* H = HeaderOf( Ptr );
		if ( H->Magic == MAGIC_FREED )
		{
			// debugrun.py prints this array (symbolized) as "first free" when it sees the break
			extern void* GPort3240HeapDebugFirstFree[18];
			appMemcpy( GPort3240HeapDebugFirstFree, FreeStacks[H->Slot], sizeof(FreeStacks[0]) );
			GPort3240HeapDebugFirstFree[16] = Ptr;
			GPort3240HeapDebugFirstFree[17] = (void*)(SIZE_T)H->Size;
			Report( "double free", Ptr ); return;
		}
		if ( H->Magic != MAGIC_LIVE ) { Report( "foreign pointer freed", Ptr ); return; }
		if ( *TailOf(H) != TAIL ) { Report( "overrun (tail canary) at free", Ptr ); }
		H->Magic = MAGIC_FREED;
		memset( Ptr, POISON, H->Size );
		// quarantine: delay reuse so double frees and use-after-free writes are caught
		FHeader*& Slot = Quarantine[QuarantineHead];
		if ( Slot ) Release( Slot );
		Slot = H;
		H->Slot = QuarantineHead;
		appMemzero( FreeStacks[QuarantineHead], sizeof(FreeStacks[0]) );
		RtlCaptureStackBackTrace( 1, STACK_DEPTH, FreeStacks[QuarantineHead], NULL );
		QuarantineHead = (QuarantineHead + 1) & (QUARANTINE_COUNT - 1);
		QuarantineBytes += H->Size;
		while ( QuarantineBytes > QUARANTINE_BYTES )
		{
			// drop the oldest
			FHeader*& Old = Quarantine[QuarantineHead];
			if ( Old ) { Release( Old ); Old = NULL; }
			QuarantineHead = (QuarantineHead + 1) & (QUARANTINE_COUNT - 1);
		}
	}

	virtual UBOOL IsInternallyThreadSafe() { return FALSE; }
};

#endif
