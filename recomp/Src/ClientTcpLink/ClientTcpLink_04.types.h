// ClientTcpLink_04.types.h - C++-only types for clienttcplink.cpp slice 04 (idx 426-471).
// Merge into HuxleyNativeOnly.h later. Offsets are the 32-bit retail ones.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

// The function-local static of GetHuxleyP2PSharedState (0x11121C30): a critical section (global 0x123EEA58, vtable
// FCriticalSection then, in the destructor, FSynchronize) followed by a lazily created FHuxleyP2PSharedState.
//   +0x00  vtable            64BIT
//   +0x04  CRITICAL_SECTION  24 bytes (InitializeCriticalSection + SetCriticalSectionSpinCount(0xFA0) in 0x11121C30)
//   +0x1C  State             100-byte object built by 0x111D2C20; 64BIT: CRITICAL_SECTION and pointer sizes change
// Slice 04 owns the two member functions (0x11114180 GetOrCreateState, 0x11114100 destructor).
#ifndef RECOMP_TYPE_FHuxleyP2PStateHolder
#define RECOMP_TYPE_FHuxleyP2PStateHolder
struct FHuxleyP2PStateHolder
{
    void*                  VTable;           // +0x00  64BIT
    CRITICAL_SECTION       CriticalSection;  // +0x04
    FHuxleyP2PSharedState* State;            // +0x1C  64BIT (offset moves with CRITICAL_SECTION)

    FHuxleyP2PSharedState* GetOrCreateState();   // 0x11114180
    ~FHuxleyP2PStateHolder();                    // 0x11114100 (runs from atexit stub 0x11C9D620)
};
#endif
