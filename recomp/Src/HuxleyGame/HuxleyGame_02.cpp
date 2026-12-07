// HuxleyGame_02.cpp - huxleygame.cpp reconstruction, slice 02 (functions idx 93-160 of huxleygame.tags.tsv,
// 0x11143AA0 - 0x11145900, huxleygame.c lines 1754-3487). All exec thunks (UnrealScript natives); the bodies they
// call live in other slices / other source files (the method addresses are given per thunk). See HuxleyGame_02.NOTES.md.
//
// Every thunk is: one P_GET_* per script parameter (GNatives[*Code++](Object, Stack, &v)), then P_FINISH
// (Code++; if (*Code == 65) GNatives[65](Object, Stack, 0)), then the call of the declared member.
// Optional script parameters show up in the exe as `GRuntimeUCFlags &= ~RUC_SkippedOptionalParm` (dword 0x1239ABA4 &= ~2)
// before the optional parameter's Step, i.e. P_GET_*_OPTX.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

/*-----------------------------------------------------------------------------
	AHuxleyBot
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	AHuxleyAI_Drone
-----------------------------------------------------------------------------*/

// 0x11143CA0 generated: AHuxleyAI_Drone::StaticClass()
//   (if (!PrivateStaticClass) { PrivateStaticClass = GetPrivateStaticClass(TEXT("HuxleyGame")); InitializePrivateStaticClass(); }
//   cache global 0x123F12E0; GetPrivateStaticClass is 0x11228BC0 and constructs the UClass "HuxleyAI_Drone", size 1572, package Engine)

/*-----------------------------------------------------------------------------
	UHuxleyItemSystem / UHuxleyItemTransaction / UHuxleyNetworkTransaction
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	UHuxleySubsystem natives (non-virtual unless noted; bodies are in the Subsystem source slices)
-----------------------------------------------------------------------------*/
