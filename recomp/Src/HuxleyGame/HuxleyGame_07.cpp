// HuxleyGame_07.cpp - huxleygame.cpp reconstruction, slice 07 (functions idx 480-522 of huxleygame.tags.tsv,
// 0x11150C30 - 0x111530D0). See HuxleyGame_07.NOTES.md.
//
// 38 UnrealScript native thunks (execXxx) of UHuxleyAnimBlendBase, UHuxleyAnimBlendForLadder, UHuxleyAnimNodeSequence,
// UHuxleyCanvas, UHuxleyCacheEnemys, UHuxleyCustomizePresetDepot, UHuxleyDataTable and UHuxleyItemSystemHelper, plus
// 5 generated functions that are listed in the NOTES (two deleting destructors, three StaticConfigName stubs; not
// written as source).
//
// Every thunk is: one P_GET_* per script parameter (in .uc order), P_FINISH, then a call of the method of the same
// name. The decompiler shows several thunks as __stdcall without `this`; the disassembly passes ecx = this through
// (the callee body is a thiscall). Where the callee is a direct call (not through the vtable) the exe calls the
// implementation address directly, so those calls are written class-qualified (non-virtual) even where the header
// declares the method virtual (see NOTES, header problems).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

//
// UHuxleyAnimBlendBase
//

//
// UHuxleyAnimBlendForLadder
//

//
// UHuxleyAnimNodeSequence
//

//
// UHuxleyCanvas
//

//
// UHuxleyCacheEnemys
//

// 0x11152050  [UHuxleyCacheEnemys::GetWorldInfo]  (logic of the exe's script thunk; does not touch `this`)
// GWorld (0x123DA1FC) is tested, then 0x10AD0BF0 (= UWorld::GetWorldInfo) is called inline.
AWorldInfo* UHuxleyCacheEnemys::GetWorldInfo()
{
	return GWorld ? GWorld->GetWorldInfo() : NULL;
}

//
// UHuxleyCustomizePresetDepot
//

//
// UHuxleyDataTable
//

//
// UHuxleyItemSystemHelper  (all callees are direct calls into 0x111D8C.. - 0x111D99..; none goes through the vtable)
//
