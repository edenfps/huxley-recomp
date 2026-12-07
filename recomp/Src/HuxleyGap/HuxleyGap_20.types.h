// HuxleyGap_20.types.h - C++-only types of slice 20 (huxleygap.tags.tsv idx 1662-1735).
//
// FDrawMonsterAggroAreaSceneProxy is the class local to UDrawHuxleyMonsterAggroRadiusComponent::CreateSceneProxy
// (RTTI ??_7FDrawMonsterAggroAreaSceneProxy@?1??CreateSceneProxy@UDrawHuxleyMonsterAggroRadiusComponent@@UAEPAVFPrimitiveSceneProxy@@XZ@6B@,
// vtable 0x11FD8044). It is the 2007 FDrawSphereSceneProxy minus bSelected. sizeof 176 (operator new(176, 8) in CreateSceneProxy).
// vtable (decomp/vtables.tsv): 0 scalar deleting dtor 0x1124A4E0, 1..10 base, 11 GetViewRelevance 0x1124A480,
// 17 GetMemoryStatType 0x11249DD0, 18 GetMemoryFootprint 0x1124A770 (HuxleyMisc_03), 19 NEW virtual 0x1124A200.
// Slot 3 (DrawDynamicElements) is NOT overridden: the sphere drawing is a 20th virtual (slot 19, +76) that is not in the 2007 class.
#ifndef RECOMP_TYPE_FDrawMonsterAggroAreaSceneProxy
#define RECOMP_TYPE_FDrawMonsterAggroAreaSceneProxy
class FDrawMonsterAggroAreaSceneProxy : public FPrimitiveSceneProxy
{
public:
	FColor                     SphereColor;       // +144 (0x90)  copy of UDrawSphereComponent +0x1C8 (456)
	const UMaterialInterface*  SphereMaterial;    // +148 (0x94)  copy of UDrawSphereComponent +0x1CC (460)
	FLOAT                      SphereRadius;      // +152 (0x98)  copy of +0x1D0 (464)
	INT                        SphereSides;       // +156 (0x9C)  copy of +0x1D4 (468)
	BITFIELD                   bDrawWireSphere:1; // +160 (0xA0)  bit 0 copy of +0x1D8 (472) bit 0
	BITFIELD                   bDrawLitSphere:1;  // +160 (0xA0)  bit 1 copy of +0x1D8 (472) bit 1
	                                              // sizeof 176 (0xB0): 12 bytes of tail padding / unused in the exe

	FDrawMonsterAggroAreaSceneProxy(const UDrawSphereComponent* InComponent);                                            // 0x11249D50
	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View);                                             // slot 11  0x1124A480
	virtual EMemoryStats GetMemoryStatType() const;                                                                       // slot 17  0x11249DD0
	virtual DWORD GetMemoryFootprint() const;                                                                             // slot 18  0x1124A770 (body: HuxleyMisc_03.cpp free function)
	// slot 19 (+76) 0x1124A200: draws three wire circles and/or a lit sphere. Name is a guess; in the 2007 FDrawSphereSceneProxy this body
	// is DrawDynamicElements (slot 3), but the exe keeps slot 3 from the base class and has this as an extra virtual taking 3 arguments.
	virtual void DrawAggroAreaElements(FPrimitiveDrawInterface* PDI, const FSceneView* View, UINT DPGIndex);
};
#endif
