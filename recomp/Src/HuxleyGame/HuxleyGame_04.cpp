// HuxleyGame_04.cpp - huxleygame.cpp reconstruction, slice 04 (functions idx 208-260 of huxleygame.tags.tsv,
// 0x11147590 - 0x11149180). See HuxleyGame_04.NOTES.md.
//
// All 53 functions are UnrealScript native thunks of UHuxleySubsystem (the Send*/Request* network-request natives).
// Each one is the same shape: P_GET_* for every script parameter (in .uc order), P_FINISH, then a call of the
// non-virtual C++ method of the same name (declared in HuxleyGameClasses.h; the method bodies live elsewhere in the
// exe, 0x111C2820..0x111C59E0, NOT in this slice). The this pointer (ecx) is preserved across the GNatives calls and
// passed on. Two thunks (0x11147620, 0x11148DA0) carry no native tag; they are SendClanSecede and SendInsertBank
// (parameter shape + position between their neighbours + the header's native list).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif
