// HuxleyGame_03.cpp - huxleygame.cpp reconstruction, slice 03 (functions idx 161-207 of huxleygame.tags.tsv,
// 0x111459D0 - 0x11147500, huxleygame.c lines 3488-5194). All 47 functions are UHuxleySubsystem native exec thunks
// (quest / inventory / auction / squad / LFS "Send..." packets). Each thunk reads its UnrealScript parameters off
// the FFrame, runs P_FINISH, and forwards to the non-virtual member of the same name (no vtable slot, no result).
// The bodies those members forward to live in other slices (e.g. sub_111C2030 = SendQuestInsertItem: builds
// opcode 46 "dd" and sends it on g_lpClientTcpLink). See HuxleyGame_03.NOTES.md.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

/*-----------------------------------------------------------------------------
	UHuxleySubsystem natives (non-virtual; registered through sub_11C7BF40)
-----------------------------------------------------------------------------*/
