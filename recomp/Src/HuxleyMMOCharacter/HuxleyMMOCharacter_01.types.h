// HuxleyMMOCharacter_01.types.h - exe-local pieces huxleymmocharacter.cpp slice 01 needs and the headers lack.
// Exe thiscall -> __fastcall free function here (first arg = this, second = unused edx); never linked.
#pragma once

#include "HuxleyNativeOnly.h"

#ifndef RECOMP_TYPE_HxMMOChar01_Externs
#define RECOMP_TYPE_HxMMOChar01_Externs

// The lazy-load queue global (same object HuxleyGame_14 / HuxleyNativeOnly.h name GLazyLoadAsyncManager).
extern FAsyncLoadManager GLazyLoadAsyncManager;																	// 0x1235E028

// FAsyncLoadManager members (thiscall, ecx = &GLazyLoadAsyncManager). Names are guesses from the effect:
// 0x109D01D0 sets two members (+0x68 = 1, +0x6C = 0), 0x109D01E0 sets both to 0 (a "batching lazy loads" bracket);
// 0x109D0150 takes a queued request and, when its inner request (+0xC) is still idle (*inner == 0), stores the priority at inner+0x10.
extern void __fastcall HxAsyncLoadManager_BeginBatch(FAsyncLoadManager* Manager, void* Edx);						// 0x109D01D0
extern void __fastcall HxAsyncLoadManager_EndBatch(FAsyncLoadManager* Manager, void* Edx);							// 0x109D01E0
extern void __fastcall HxAsyncLoadManager_SetPriority(FAsyncLoadManager* Manager, void* Edx, void* Request, INT Priority);	// 0x109D0150

// UObject::LoadLazyProperty (UnObj.cpp, 3240): looks up the lazyload property PropertyName in the object's class, creates the
// async load request (or loads synchronously when !bAsync), marks the FLazyLoadPropertyInfo loaded and then calls vtable
// slot 14 (+56) = PropertyLoaded(PropertyName, Param) on Callback (or on the object itself when Callback is NULL).
// Stack args after ecx: FName (2 dwords), bAsync, Callback, Param. Name is a guess.
extern void Port3240_Object_LoadLazyLoadable(UObject* This, FName PropertyName, UBOOL bAsync, UObject* Callback, INT Param);	// 0x109ACC80 (Core Port3240_r3.cpp in the private engine tree)

// 3240 members the reference headers lack, by raw offset
// USkeletalMeshComponent.AnimLoadInfo (FLazyLoadPropertyInfo at +0x240).bLoaded (bit 0 of the dword at +0x254)
#define HXMMO_SKELMESHCOMP_ANIMLOADED(Comp)		((Comp)->AnimLoadInfo.bLoaded != 0)	// named (exe raw +0x254 bit 0; our engine's AnimLoadInfo matches the exe layout)
// USkeletalMesh bitfield dword at +0x10C; bit 3 = bForceCPUSkinning (bits: PerPolyUseSoftWeighting, UseSimpleLineCollision,
// UseSimpleBoxCollision, ForceCPUSkinning, UseFullPrecisionUVs)
// UCylinderComponent.CollisionHeight (+0x1C8)
#define HXMMO_CYLINDER_HEIGHT(Comp)				(*(FLOAT*)((BYTE*)(Comp) + 456))
// AHuxleyCityNPC: bShowOnHud = bit 1 of the dword at +0x10A0. THE HEADER DISAGREES (it puts bShowRadar/bPostRenderTraceSucceeded/
// bShowOnHud in one dword at +0x106C and IconHudTexture at +0x10A0); see NOTES section 3.
#define HXMMO_CITYNPC_SHOWONHUD(NPC)			((*(DWORD*)((BYTE*)(NPC) + 0x10A0) & 2) != 0)
// StreamableActorInterface subobject offset inside AHuxleyCityNPC (interface vptr)   // 64BIT: interface offset
#define HXMMO_CITYNPC_STREAMABLE_OFFSET			0x100C

#endif

/*-----------------------------------------------------------------------------
	TDynamicMap<K,V>
	The reference engine (UnTemplate.h) already has the exe's TDynamicMap (FDynamicMap_Mirror, 28 bytes: Hash, HashSize, Count,
	Pairs TIndirectArray, FreePairs; pair = Key, Value, Free, HashNext), so only the key support the exe's instantiation
	needs is provided here: GetTypeHash and operator== for FPresetKey (the header's own operator== is under RECOMP_STRUCTCPPTEXT, which
	nothing defines). Hash as the exe's TDynamicMap<FPresetKey, USkeletalMesh*>::FindRef (0x1123A720) computes it.
-----------------------------------------------------------------------------*/
#ifndef RECOMP_TYPE_FPresetKeySupport
#define RECOMP_TYPE_FPresetKeySupport

inline DWORD GetTypeHash(const FPresetKey& Key)
{
	return (DWORD)Key.PresetID + ((((DWORD)Key.Sex + 16 * (DWORD)Key.Tribe)) << 24);
}
// FPresetKey::operator== is a member defined inline by the 3240 header.
#endif
