// HuxleyMMOCharacter_03.types.h - exe-local pieces huxleymmocharacter.cpp slice 03 needs and the headers lack.
// Exe thiscall -> __fastcall free function here (first arg = this, second = unused edx); never linked.
#pragma once

#include "HuxleyNativeOnly.h"
#include "HuxleyMMOCharacter_01.types.h"		// TDynamicMap<K,V>, HXMMO_CYLINDER_HEIGHT, HXMMO_SKELMESHCOMP_ANIMLOADED
#include "HuxleyMMOCharacter_02.types.h"		// HXMMO_SKELMESH_MATERIALS

#ifndef RECOMP_TYPE_HxMMOChar03_Externs
#define RECOMP_TYPE_HxMMOChar03_Externs

// UObject virtual slot 14 (+56) = event PropertyLoaded(name PropertyName, int Param). The exe's UObject-level implementation is the
// generated event wrapper (packs FName + INT into a 12-byte parameter block, FindFunctionChecked + ProcessEvent). Twin of slice 02's
// HxObject_PropertyUnloaded (0x109A56C0). AHuxleyCityNPC overrides the slot (0x1123EB20) and calls this as its Super.
extern void Port3240_Object_PropertyLoaded(UObject* This, FName PropertyName, INT Param);		// 0x109A56A0 (Core Port3240_r3.cpp in the private engine tree)

// 0x10B69870 (thiscall on the actor, no arguments): runs two script events through ProcessEvent (names stru_123D8348 / stru_123D84C0, the
// second only when the actor is not bDeleteMe) and, for a not-based actor that is bGameRelevant + Physics NONE/5, a virtual of its own
// (vtable +0x?): it looks like the tail of AActor's begin-play handling. Not decompiled further; name is a guess.

// USkeletalMeshComponent::FindSkelControl(FName) (3240) - the same function HuxleyVehicle_04.types.h declares (identical declaration).

// The player-mesh quality level (dword 0x123DA2B4): UHuxleyPlayerMeshDepot caps its cache at 4 (0), 20 (1) or 40 (any other value)
// meshes while bUseAutoScaling is set. Name is a guess; who writes it was not traced.
extern INT GHuxleyPlayerMeshQuality;																				// 0x123DA2B4

// USequence virtual slot 101 (+404, 0x194): called on a USequence right after it was linked into the level's game sequence (the exe's
// own name for it is unknown; HuxleyGame_20 calls it BeginPlay, a guess). Raw vtable call.   // 64BIT: vtable index
// Checked 2026-11-19: ours is slot 101 as well (USequence::BeginPlay; retail meaning not independently verified), so a named call.
#define HXMMO_SEQUENCE_BEGINPLAY(Seq)	((Seq)->BeginPlay())

// bGameRelevant-style bits are not touched here. USequenceObject::ParentSequence is at +0x4C in the exe (see HuxleyGame_20 NOTES), which the
// 490 reference layout matches only after the USequenceObject padding; the member name is used as written.

/*-----------------------------------------------------------------------------
	FMeshKey support for TDynamicMap<FMeshKey, FMeshInfo*> (the header's FMeshKey operators live under RECOMP_STRUCTCPPTEXT, which
	nothing defines). Hash as the exe's TDynamicMap::AllocHash / FindRef compute it (0x1123EE90, 0x1123A600): the XOR of the seven part
	pointers ^ ((Sex + 16 * Tribe) << 24).
-----------------------------------------------------------------------------*/
#if !RECOMP_STRUCTCPPTEXT
inline DWORD GetTypeHash(const FMeshKey& Key)
{
	// 64BIT: pointers are hashed as 32-bit words
	return ((DWORD)(PTRINT)Key.Parts[0]) ^ ((DWORD)(PTRINT)Key.Parts[1]) ^ ((DWORD)(PTRINT)Key.Parts[2]) ^ ((DWORD)(PTRINT)Key.Parts[3])
		^ ((DWORD)(PTRINT)Key.Parts[4]) ^ ((DWORD)(PTRINT)Key.Parts[5]) ^ ((DWORD)(PTRINT)Key.Parts[6])
		^ (((DWORD)Key.Sex + 16 * (DWORD)Key.Tribe) << 24);
}
// FMeshKey::operator== (0x11239010) and operator<< (0x11239070 / 0x1123DE10) are defined inline by the 3240 header itself (same semantics: Parts[5] skipped in ==).
// 0x1123CB70: FMeshInfo* serializer is a friend of FMeshInfo in the 3240 header (Users, then Mesh.SkeletalMesh).
#endif

#endif
