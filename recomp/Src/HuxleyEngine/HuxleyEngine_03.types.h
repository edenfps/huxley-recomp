// HuxleyEngine slice 03 (huxleyengine.c lines 3781-6810): C++-only types used by the console/overlay code of
// UHuxleyGameViewportClient and UHuxleyLocalPlayer. None of these have a .uc. Field names are descriptive guesses.
// They will be merged into one header later.
#pragma once
#include "HuxleyNativeOnly.h"
#include "HuxleyEngine_01.types.h"	// FHuxleyStatGroup / FStatBaseOld / FPropertyStat (the watch list is one)
#include "HuxleyEngine_02.types.h"	// FArchiveTypedObjectReferenceCollector

// ---------------------------------------------------------------------------------------------------------------------
// One entry of the engine-slot array at 0x123F0724 (count 0x123F0728, 36 bytes each). 0x111A0EF0 finds the entry whose
// Engine == GEngine and records a loaded package in its name map. 0x111A9060 (engine init) stores g_lpServerTcpLink at
// +12 of entry 0 (huxleyengine.c line 9292).
#ifndef RECOMP_TYPE_FHuxleyEngineSlot
#define RECOMP_TYPE_FHuxleyEngineSlot
struct FHuxleyEngineSlot
{
    UEngine*                 Engine;        // +0x00
    INT                      Unknown04;     // +0x04
    INT                      Unknown08;     // +0x08
    void*                    ServerTcpLink; // +0x0C  (64BIT: pointer) = g_lpServerTcpLink for slot 0
    TMap<FString, UPackage*> Packages;      // +0x10  20 bytes: TMap<FString,UPackage*> keyed case-insensitively; set by 0x1119F670
};
#endif

// ---------------------------------------------------------------------------------------------------------------------
// The property watch list behind "STAT GENERIC" (global object at 0x123F04F8, constructed by 0x11C7D3D0 /
// 0x11C9D740 static init). Members are implemented in huxleyengine.c slice 02 (0x1119B9B0, 0x1119BC70, 0x1119BDD0,
// 0x111982F0); names here are guesses from use.
#ifndef RECOMP_TYPE_FHuxleyWatchList
#define RECOMP_TYPE_FHuxleyWatchList
// Link wave 1: the watch list is the FHuxleyStatGroup of HuxleyEngine_01.types.h (name at +0x000, stat list head at +0x200)
// plus the "next group" link at +0x204 (the 0x11C7D3D0 static initialiser stores "Generic" into Name and pushes the group on
// the global group list 0x123F0498). HasWatch/AddWatch/Draw forward to slice 01's RemovePropertyStat / AddPropertyStat / Render:
// 0x1119BDD0 (the exe's "HasWatch") REMOVES the matching watch and returns whether one was removed.
struct FHuxleyWatchList : public FHuxleyStatGroup
{
    FHuxleyWatchList* NextGroup;                            // +0x204
    FHuxleyWatchList();                                     // 0x11C7D3D0
    UBOOL HasWatch(UObject* Object, UProperty* Property);   // 0x1119BDD0 (thiscall, returns bool)
    void  AddWatch(UObject* Object, UProperty* Property);   // 0x1119BC70
    void  Clear();                                          // 0x111982F0 ("STAT GENERIC NONE")
    void  Draw(FCanvas* Canvas, INT X, INT Y);              // 0x1119B9B0 (called with 0, 0)
};
#endif

// ---------------------------------------------------------------------------------------------------------------------
// FArchive subclass that collects the objects referenced from the roots handed to Collect(); used by
// "RESOURCEMEMORYUSAGEBY". Constructor 0x1119E940 (this, OutObjects, IgnoreClasses by value, 0, QWORD 1, 0, 0),
// Collect = 0x1119BF70(this, Object, 1). Vtable is the FArchive vtable with the subclass overrides (slice 02).
// Link wave 1: FHuxleyReferenceCollector (ctor 0x1119E940, Collect 0x1119BF70) was the same class as
// FArchiveTypedObjectReferenceCollector (HuxleyEngine_02.types.h); removed, call site switched.

// ---------------------------------------------------------------------------------------------------------------------
// 36-byte record built by "RESOURCEMEMORYUSAGEBY" (TArray element, built by hand with copy constructors in the exe).
// Count (+0x20) is initialised to 0 and never written, so the "%u x" part of the report always prints 0.
#ifndef RECOMP_TYPE_FHuxleyResourceRecord
#define RECOMP_TYPE_FHuxleyResourceRecord
struct FHuxleyResourceRecord
{
    FString Name;        // +0x00  object path name ("(S)" appended for streaming textures)
    FString Type;        // +0x0C  class name, or "Texture"
    INT     UsedSize;    // +0x18  bytes (resident mips for textures; GetResourceSize for the rest)
    INT     FullSize;    // +0x1C  bytes at full detail
    INT     Count;       // +0x20  always 0
};
#endif

// Node of the engine's global list of streamable textures (head pointer returned by 0x10F65C70).
#ifndef RECOMP_TYPE_FHuxleyTextureNode
#define RECOMP_TYPE_FHuxleyTextureNode
struct FHuxleyTextureNode
{
    UTexture2D*          Texture;   // +0x00
    FHuxleyTextureNode*  Next;      // +0x04  (64BIT: pointer)
};
#endif
