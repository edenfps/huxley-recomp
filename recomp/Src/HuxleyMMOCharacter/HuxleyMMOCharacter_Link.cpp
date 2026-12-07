// HuxleyMMOCharacter_Link.cpp - link wave 1 ("gap" agent): symbols HuxleyMMOCharacter references and nobody defined.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"

// 0x123DA2B4 = first data dword of GSystemSettings (0x123DA2B0): the DetailMode current value ("player mesh quality": 0 -> 4 cached
// meshes, 1 -> 20, else 40 in AHuxleyCityNPC's mesh cache). ApplySystemSettings (HuxleyEngine_01, SSR_DetailMode) writes the same dword;
// until the 3240 FSystemSettings is ported this is its own variable and must be kept in step with it.
INT GHuxleyPlayerMeshQuality = 0;

// FAsyncLoadManager (0x1235E028) members, raw offsets (the struct is opaque in the recomp headers):
//   +0x68 bBatching, +0x6C batch counter.   // 64BIT: raw offsets
// 0x109D01D0  start a batch
void __fastcall HxAsyncLoadManager_BeginBatch(FAsyncLoadManager* Manager, void* Edx)
{
	Manager->BeginBatch();	// engine member: bBatching=1, CurrentGroup=NULL (exe +0x68 / +0x6C)
}

// 0x109D01E0  end a batch
void __fastcall HxAsyncLoadManager_EndBatch(FAsyncLoadManager* Manager, void* Edx)
{
	Manager->EndBatch();
}

// 0x109D0150  Request = queued load request: its inner request (+0xC) takes the priority (inner +0x10) while it is still idle (*inner == 0).
//   (0x109D0150 is __stdcall (Request, Priority) with no ecx use; the manager argument is unused.)
void __fastcall HxAsyncLoadManager_SetPriority(FAsyncLoadManager* Manager, void* Edx, void* Request, INT Priority)
{
	if (Request)
	{
		Manager->SetPriority((FAsyncLoadObject*)Request, Priority);	// engine member: group of the request, while the group is idle (exe: Request+0xC, +0x10)
	}
}
