// HuxleyMMOCharacter_02.types.h - exe-local pieces huxleymmocharacter.cpp slice 02 needs and the headers lack.
// Exe thiscall -> __fastcall free function here (first arg = this, second = unused edx); never linked.
#pragma once

#include "HuxleyNativeOnly.h"
#include "HuxleyMMOCharacter_01.types.h"		// TDynamicMap<K,V> (the exe's chained hash map behind FDynamicMap_Mirror)

#ifndef RECOMP_TYPE_HxMMOChar02_Externs
#define RECOMP_TYPE_HxMMOChar02_Externs

// UObject virtual slot 15 (+60) = event PropertyUnloaded(name PropertyName, int Param) (Object.uc line 1722; slot 14 is
// PropertyLoaded). The exe's UObject-level implementation is the generated event wrapper: it packs the FName and the INT into a
// 12-byte parameter block and runs FindFunctionChecked(<name index 1119>) + ProcessEvent. AHuxleyCityNPC overrides the slot
// (0x1123C0C0), does its native clean-up and then calls this as its Super.
extern void Port3240_Object_PropertyUnloaded(UObject* This, FName PropertyName, INT Param);		// 0x109A56C0 (Core Port3240_r3.cpp in the private engine tree)

// USeqAct_Interp (3240) lookup: the UInterpGroupInst of the interp whose GroupActor is Actor. Walks the interp's GroupInst
// array (+0x12C data, +0x130 num); both the argument and each group's actor are treated as NULL when their bDeleteMe-style
// flag (bit 3 of the byte at +0x7C) is set. Returns NULL when Actor is NULL / deleted or there is no such group.
// Name is a guess from the effect (0x10DEF1C0).
extern UInterpGroupInst* __fastcall HxSeqActInterp_FindGroupInst(USeqAct_Interp* This, void* Edx, AActor* Actor);		// 0x10DEF1C0

// 3240 members the reference headers lack, by raw offset
// USkeletalMesh.Materials (TArray<UMaterialInterface*>) at +0x60 (data) / +0x64 (num)
#define HXMMO_SKELMESH_MATERIALS(Mesh)			((Mesh)->Materials)	// named (exe raw +0x60; verified by VERIFY_CLASS_OFFSET in the engine)

// USequenceObject virtual slot 83 (+332, 0x14C): called on the NPC's StreamableSequence right after it has been unlinked from
// the level's game sequences (AHuxleyCityNPC::PropertyUnloaded). Name unknown (USequence-side clean-up).   // 64BIT: vtable index
// Checked 2026-11-19: ours is slot 83 too (USequenceObject::CleanUp, retail base is an empty stub 0x10B7DB20), so a named call.
#define HXMMO_SEQUENCE_UNLINKED_CLEANUP(Seq)	((Seq)->CleanUp())

#endif
