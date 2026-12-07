/*=============================================================================
	Port3240_D3DCounters.inl (PORT3240 TEMP): counts IDirect3DDevice9 calls by vtable slot.
	The same file is included by the recomp D3D9 RHI and by the retail harness proxy (client-dll Autotest.cpp)
	so both exes are measured the same way. x86 only (naked thunks).
=============================================================================*/

#pragma once

namespace D3DCounters
{
	static volatile LONG Count[120];
	static void* Orig[120];
	static volatile LONG Frames = 0;
	static volatile LONG RenderStateCount[256];
	static void (*TraceHook)( DWORD Value ) = 0;	// harness: frametrace logging of blend sets
	static volatile LONG SamplerStateCount[16];
	typedef HRESULT (__stdcall* SetRenderState_t)(void*, DWORD, DWORD);
	typedef HRESULT (__stdcall* SetSamplerState_t)(void*, DWORD, DWORD, DWORD);
	static HRESULT __stdcall HookSetRenderState( void* Device, DWORD State, DWORD Value )
	{
		InterlockedIncrement( &Count[57] ); InterlockedIncrement( &RenderStateCount[State & 255] );
		if( State == 27 && TraceHook ) TraceHook( Value );
		return ((SetRenderState_t)Orig[57])( Device, State, Value );
	}
	static HRESULT __stdcall HookSetSamplerState( void* Device, DWORD Sampler, DWORD Type, DWORD Value )
	{
		InterlockedIncrement( &Count[69] ); InterlockedIncrement( &SamplerStateCount[Type & 15] );
		return ((SetSamplerState_t)Orig[69])( Device, Sampler, Type, Value );
	}

#define D3DCOUNTER_THUNK(i) static __declspec(naked) void Thunk##i() { __asm { lock inc dword ptr [Count + (i*4)] } __asm { jmp dword ptr [Orig + (i*4)] } }
	D3DCOUNTER_THUNK(17) D3DCOUNTER_THUNK(37) D3DCOUNTER_THUNK(39) D3DCOUNTER_THUNK(43) D3DCOUNTER_THUNK(47)
	D3DCOUNTER_THUNK(65) D3DCOUNTER_THUNK(67) D3DCOUNTER_THUNK(75)
	D3DCOUNTER_THUNK(81) D3DCOUNTER_THUNK(82) D3DCOUNTER_THUNK(83) D3DCOUNTER_THUNK(84) D3DCOUNTER_THUNK(87)
	D3DCOUNTER_THUNK(92) D3DCOUNTER_THUNK(94) D3DCOUNTER_THUNK(100) D3DCOUNTER_THUNK(102) D3DCOUNTER_THUNK(104)
	D3DCOUNTER_THUNK(107) D3DCOUNTER_THUNK(109) D3DCOUNTER_THUNK(34)
#undef D3DCOUNTER_THUNK

	struct FSlot { int Index; void (*Thunk)(); const char* Name; };
	static const FSlot Slots[] =
	{
		{17,Thunk17,"Present"},{37,Thunk37,"SetRenderTarget"},{39,Thunk39,"SetDepthStencil"},{43,Thunk43,"Clear"},
		{47,Thunk47,"SetViewport"},{57,(void(*)())HookSetRenderState,"SetRenderState"},{65,Thunk65,"SetTexture"},{67,Thunk67,"SetTSS"},
		{69,(void(*)())HookSetSamplerState,"SetSamplerState"},{75,Thunk75,"SetScissorRect"},{81,Thunk81,"DP"},{82,Thunk82,"DIP"},
		{83,Thunk83,"DPUP"},{84,Thunk84,"DIPUP"},{87,Thunk87,"SetVertexDecl"},{92,Thunk92,"SetVS"},
		{94,Thunk94,"SetVSConstF"},{100,Thunk100,"SetStreamSource"},{102,Thunk102,"SetStreamFreq"},{104,Thunk104,"SetIndices"},
		{107,Thunk107,"SetPS"},{109,Thunk109,"SetPSConstF"},{34,Thunk34,"StretchRect"},
	};

	/** Patches the device's vtable (all devices of the class share it). Call once. */
	inline void Install( void* Device )
	{
		void** VTable = *(void***)Device;
		for( int i = 0; i < (int)(sizeof(Slots)/sizeof(Slots[0])); i++ )
		{
			const int Index = Slots[i].Index;
			if( Orig[Index] ) continue;
			DWORD Old = 0;
			if( VirtualProtect( &VTable[Index], sizeof(void*), PAGE_EXECUTE_READWRITE, &Old ) )
			{
				Orig[Index] = VTable[Index];
				VTable[Index] = (void*)Slots[i].Thunk;
				VirtualProtect( &VTable[Index], sizeof(void*), Old, &Old );
			}
		}
	}

	/** Per-frame averages since the last call into Buffer, then resets. Frames = Present calls. */
	inline void Report( char* Buffer, int BufferSize )
	{
		const LONG Presents = Count[17] > 0 ? Count[17] : 1;
		int At = sprintf_s( Buffer, BufferSize, "d3dstats frames %ld per frame:", Count[17] );
		for( int i = 0; i < (int)(sizeof(Slots)/sizeof(Slots[0])) && At < BufferSize - 40; i++ )
		{
			if( Slots[i].Index == 17 ) continue;
			At += sprintf_s( Buffer + At, BufferSize - At, " %s %.1f", Slots[i].Name, (double)Count[Slots[i].Index] / Presents );
		}
		At += sprintf_s( Buffer + At, BufferSize - At, " | RS:" );
		for( int i = 0; i < 256 && At < BufferSize - 24; i++ ) if( RenderStateCount[i] ) At += sprintf_s( Buffer + At, BufferSize - At, " %d=%.0f", i, (double)RenderStateCount[i] / Presents );
		At += sprintf_s( Buffer + At, BufferSize - At, " | SS:" );
		for( int i = 0; i < 16 && At < BufferSize - 24; i++ ) if( SamplerStateCount[i] ) At += sprintf_s( Buffer + At, BufferSize - At, " %d=%.0f", i, (double)SamplerStateCount[i] / Presents );
		for( int i = 0; i < 120; i++ ) Count[i] = 0;
		for( int i = 0; i < 256; i++ ) RenderStateCount[i] = 0;
		for( int i = 0; i < 16; i++ ) SamplerStateCount[i] = 0;
	}
}
