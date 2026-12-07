// HuxleyGap_19.types.h - C++-only pieces of huxleygap slice 19 (0x11238A90 .. 0x11244720). No UnrealScript source.
// 32-bit retail offsets, proven by the code in HuxleyGap_19.cpp. 64BIT: every pointer member and offset below moves.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

/*-----------------------------------------------------------------------------
	FDrawHuxleyWasteGenRadiusSceneProxy
	Class local to UDrawHuxleyWasteGenRadiusComponent::CreateSceneProxy (RTTI name
	??_7FDrawHuxleyWasteGenRadiusSceneProxy@?1??CreateSceneProxy@UDrawHuxleyWasteGenRadiusComponent@@UAEPAVFPrimitiveSceneProxy@@XZ@6B@,
	vtable 0x11FD20A4). A copy of the engine's UDrawSphereComponent proxy (wire sphere = three circles).
	vtable: slot 0 deleting dtor 0x11242890 (body: ~FPrimitiveSceneProxy 0x10C749F0, then free), slot 3 DrawDynamicElements 0x11242640,
	slot 11 GetViewRelevance 0x11242820, slot 17 GetMemoryStatType 0x11241680, slot 18 GetMemoryFootprint 0x11243030.
	The exe's FPrimitiveSceneProxy base is 144 bytes (see HuxleyEngine_02.types.h); this class is 176 bytes
	(operator new(176, 8) in CreateSceneProxy 0x112425A0). Members are declared in the exe's order from +144; offsets are
	documented, not enforced (the reference base class is laid out differently).
-----------------------------------------------------------------------------*/
#ifndef RECOMP_TYPE_FDrawHuxleyWasteGenRadiusSceneProxy
#define RECOMP_TYPE_FDrawHuxleyWasteGenRadiusSceneProxy
class FDrawHuxleyWasteGenRadiusSceneProxy : public FPrimitiveSceneProxy
{
public:
	FColor       SphereColor;     // +144 (0x90)  copy of UDrawSphereComponent::SphereColor (+0x1C8)
	UMaterialInterface* SphereMaterial; // +148 (0x94)  copy of UDrawSphereComponent::SphereMaterial (+0x1CC), never read in this slice
	FLOAT        SphereRadius;    // +152 (0x98)  copy of SphereRadius (+0x1D0)
	INT          SphereSides;     // +156 (0x9C)  copy of SphereSides (+0x1D4)
	DWORD        bDrawWireSphere:1;  // +160 (0xA0) bit 0, copy of UDrawSphereComponent bit 0 at +0x1D8
	DWORD        bDrawLitSphere:1;   // +160 (0xA0) bit 1, copy of bit 1 at +0x1D8
	// +164..+175: not touched by anything in this slice (left uninitialised by the exe)

	FDrawHuxleyWasteGenRadiusSceneProxy(const UDrawSphereComponent* InComponent);	// 0x11241600
	virtual void DrawDynamicElements(FPrimitiveDrawInterface* PDI, const FSceneView* View, UINT InDepthPriorityGroup, DWORD Flags=0);	// slot 3  0x11242640
	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View);						// slot 11 0x11242820
	virtual EMemoryStats GetMemoryStatType() const;												// slot 17 0x11241680
	virtual DWORD GetMemoryFootprint() const;													// slot 18 0x11243030
};
#endif

/*-----------------------------------------------------------------------------
	Engine routines this slice calls that no earlier slice named (thiscall -> __fastcall free declarations, ecx = this,
	edx unused; never linked). Names are ours.
-----------------------------------------------------------------------------*/
#ifndef RECOMP_TYPE_HxGap19_Externs
#define RECOMP_TYPE_HxGap19_Externs

// 0x10C6D240 (thiscall, one FLOAT) on a UPrimitiveComponent: stores the value at +0x10C (AlphaOverride in the layouts) and queues a reattach.
// Same routine HuxleyGame_12 declares under this name.
extern void __fastcall HxPrimitiveComponent_SetFloat10C(UPrimitiveComponent* This, void* Edx, FLOAT Value);

// 0x1099DFD0 (thiscall, ecx = the object that owns the lazy property, then FName, bAsync(=1 at every call here), Callback, Param)
// = the inverse of UObject::LoadLazyProperty 0x109ACC80 (HuxleyMMOCharacter_01.types.h): Name is a guess.
extern void Port3240_Object_UnloadLazyLoadable(UObject* This, FName PropertyName, UBOOL bUnused, UObject* Callback, INT Param);	// 0x1099DFD0 (Core Port3240_r3.cpp in the private engine tree)

// 0x109A0150 (thiscall, no stack args): sets flag 0x800000 in the object's flag word and in the flag word of every object whose
// Outer chain contains it (iterates GObjObjects). Name is a guess; the flag is the exe's RF_ bit 0x800000.
extern void __fastcall HxObject_MarkWithFlagRecursive(UObject* This, void* Edx);	// 0x109A0150

// 0x10DF9B60 (thiscall) = TArray<UAnimSet*>::operator=(const TArray<UAnimSet*>&) (shrinks to the source, memcpy; element size 4).
// The reference engine's own template is used in the source instead.

#endif
