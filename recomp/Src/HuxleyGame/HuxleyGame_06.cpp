// HuxleyGame_06.cpp - huxleygame.cpp reconstruction, slice 06 (tags idx 421-479, 0x1114DF50 - 0x11150B80,
// decomp/huxleygame.c lines 10795-12552). See HuxleyGame_06.NOTES.md for the full 59-function table.
//
// The slice is one contiguous run of native exec thunks (BattleCharacter ladder, CityNPC, Vehicle, CityTransport,
// TurretConstrained, SpawnPoolBase, QuestBindInfos, the UI data store / mesh widget / quest state / numeric label,
// IME, AnimBlendBase) interleaved with compiler-generated code (static-class getters, trivial ctors, the UHuxleyIME
// deleting destructor, one event wrapper). Only the thunks are written as source; everything generated is listed
// in the NOTES.
//
// Thunk shape (all of them): P_GET_* per script parameter, P_FINISH, then one call of the declared member (a vtable
// call when the header says "virtual", a direct call when the header says "native implementation (non-virtual)").
// A P_GET_*_OPTX is recognisable in the decompile by `dword_1239ABA4 &= ~2u` (GRuntimeUCFlags &= ~RUC_SkippedOptionalParm)
// before that parameter's Step; the value on the line before is the default.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif
#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif

/*-----------------------------------------------------------------------------
	AHuxleyBattleCharacter
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	AHuxleyCityNPC
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	AHuxleyVehicle
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	AHuxleyCityTransport
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	UHuxleySkelControl_TurretConstrained  (both bodies are non-virtual members; `this` is passed in ecx, the
	decompiler dropped it: 0x1114F410 does `mov edi, ecx ... mov ecx, edi; call sub_1120E750`)
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	AHuxleySpawnPoolBase
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	UHuxleyQuestBindInfos
-----------------------------------------------------------------------------*/

// 0x1114F9A0  [UHuxleyQuestBindInfos::GetWorldInfo]  (logic of the exe's script thunk; does not touch `this`)
// GWorld (0x123DA1FC) is tested, then 0x10AD0BF0 (= UWorld::GetWorldInfo) is called inline.
AWorldInfo* UHuxleyQuestBindInfos::GetWorldInfo()
{
	return GWorld ? GWorld->GetWorldInfo() : NULL;
}

/*-----------------------------------------------------------------------------
	UHuxleySceneDataStore  /  UHuxleyUIGenericDataStore
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	UHuxleyUIMeshWidget  (all virtual, slots 176..190)
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	UHuxleyUIQuestState  (UIDataStoreSubscriber implemented through the secondary vtable at this+0x450)
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	UHuxleyUINumericLabel
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	UHuxleyIME  (neither body touches `this`)
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	UHuxleyAnimBlendBase
-----------------------------------------------------------------------------*/
