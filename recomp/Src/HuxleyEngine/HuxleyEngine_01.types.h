// HuxleyEngine_01.types.h - C++-only types used by HuxleyEngine_01.cpp (huxleyengine.cpp, slice 01).
// Offsets are the 32-bit retail ones (64BIT: all of them move). The base class FPrimitiveSceneProxy comes from the 2007
// reference headers, whose member layout is NOT the 3240 one, so the proxy's own members are documented by exe offset
// only (the exe offsets are what the NOTES file and the 64-bit work care about).
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

/*-----------------------------------------------------------------------------
	FHuxleySpriteSceneProxy : FPrimitiveSceneProxy   (vtable 0x11F7D6A4, sizeof 208, alloc'd by CreateSceneProxy)
	The retail FSpriteSceneProxy with Huxley's sub-rectangle ("Coordinates"), a translucent flag and a one-axis scale.
-----------------------------------------------------------------------------*/
#ifndef RECOMP_TYPE_FHuxleySpriteSceneProxy
#define RECOMP_TYPE_FHuxleySpriteSceneProxy
class FHuxleySpriteSceneProxy : public FPrimitiveSceneProxy
{
public:
	FHuxleySpriteSceneProxy(const UHuxleySpriteComponent* InComponent);		// 0x1119AB90

	// vtable (3240 order = 2007 order here: slot 3, 11, 12, 16, 17, 18)
	virtual void DrawDynamicElements(FPrimitiveDrawInterface* PDI, const FSceneView* View, UINT DPGIndex, DWORD Flags);	// slot 3  +12 0x1119DD00 (other slice)
	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View);					// slot 11 +44 0x1119DFE0 (other slice)
	virtual void PreRenderView(const FSceneView* View, INT FrameNumber);							// slot 12 +48 0x1119AE60
	virtual void OnTransformChanged();														// slot 16 +64 0x1119AE10
	virtual EMemoryStats GetMemoryStatType() const;											// slot 17 +68 0x1119ADF0 (returns 1018)
	virtual DWORD GetMemoryFootprint() const;												// slot 18 +72 0x1119E080 (other slice)

	// Layout in the exe (all after the 3240 FPrimitiveSceneProxy, which ends at +0x90):
	//   +0x70 ViewSpaceTranslation (FVector, filled by the base constructor; not a member of the 2007 base)
	//   +0x90 Origin  +0x9C SizeX  +0xA0 SizeY  +0xA4 ScreenSize  +0xA8 Texture  +0xAC Color  +0xB0 LevelColor
	//   +0xB4 PropertyColor  +0xB8 bIsScreenSizeScaled:1  +0xBC Coordinates (16 bytes)  +0xCC bTranslucent (a whole dword, 0/1)
	FVector Origin;
	FLOAT SizeX;
	FLOAT SizeY;
	FLOAT ScreenSize;
	const FTexture* Texture;
	FColor Color;
	FColor LevelColor;
	FColor PropertyColor;
	BITFIELD bIsScreenSizeScaled : 1;
	FTextureCoordinates Coordinates;
	UBOOL bTranslucent;

	// Raw accessor for the 3240-only base member this class touches (FPrimitiveSceneInfo has no named field for it).
	FVector& PrimitiveSceneInfoViewPosRaw() { return *(FVector*)((BYTE*)PrimitiveSceneInfo + 0x2C); }	// FPrimitiveSceneInfo+0x2C, 64BIT
};
#endif

/*-----------------------------------------------------------------------------
	Old stat display ("watch a property on screen"): FStatBaseOld (vtable 0x11F7D2xx), FPropertyStat (vtable 0x11F7D2E0),
	and the group they hang off (a global at 0x123F04F8). Names of FStatBaseOld/FPropertyStat are the exe's RTTI names;
	FHuxleyStatGroup is ours (the exe has no symbol for it).
-----------------------------------------------------------------------------*/
#ifndef RECOMP_TYPE_FStatBaseOld
#define RECOMP_TYPE_FStatBaseOld
class FHuxleyStatGroup;

class FStatBaseOld
{
public:
	TCHAR          Name[256];		// +0x004 "Object.Property", 512 bytes
	FStatBaseOld*  Next;			// +0x204 next stat of the group (the list is pushed at the head)

	inline FStatBaseOld(FHuxleyStatGroup* Group, const TCHAR* InName);
	virtual ~FStatBaseOld() {}												// slot 0
	virtual INT Render(FCanvas* Canvas, INT X, INT Y) = 0;					// slot 1 +4: draws, returns the height used
	virtual FString GetValueString() = 0;									// slot 2 +8: current value as text
};

// The stat group: a name followed by the head of the stat list. Global instance at 0x123F04F8 (GPropertyStatGroup).
class FHuxleyStatGroup
{
public:
	TCHAR          Name[256];		// +0x000 printed as the heading
	FStatBaseOld*  FirstStat;		// +0x200

	INT    Render(FCanvas* Canvas, INT X, INT Y);						// 0x1119B9B0
	void   AddPropertyStat(UObject* Object, UProperty* Property);		// 0x1119BC70
	UBOOL  RemovePropertyStat(UObject* Object, UProperty* Property);	// 0x1119BDD0
};

inline FStatBaseOld::FStatBaseOld(FHuxleyStatGroup* Group, const TCHAR* InName)
{
	appStrncpy(Name, InName, 256);
	Next = Group->FirstStat;
	Group->FirstStat = this;
}

class FPropertyStat : public FStatBaseOld
{
public:
	UObject*   Object;				// +0x208
	UProperty* Property;			// +0x20C
	FPropertyStat(FHuxleyStatGroup* Group, const TCHAR* InName, UObject* InObject, UProperty* InProperty)
		: FStatBaseOld(Group, InName), Object(InObject), Property(InProperty) {}
	virtual INT Render(FCanvas* Canvas, INT X, INT Y);						// slot 1 0x1119BB00
	virtual FString GetValueString();										// slot 2 0x1119BAA0
};
#endif

/*-----------------------------------------------------------------------------
	3240 FSystemSettingsData: the 388-byte block that follows the vtable pointer of GSystemSettings (0x123DA2B0). The
	2007 FSystemSettings has a different layout, so ApplySystemSettings fills it by dword index. The names say which
	UHuxleySystemSettings value each dword is fed from (the 3240 member names are in no header available to us).
-----------------------------------------------------------------------------*/
#ifndef RECOMP_TYPE_FHuxleySystemSettingsRaw
#define RECOMP_TYPE_FHuxleySystemSettingsRaw
struct FHuxleySystemSettingsRaw
{
	INT Dword[97];
};
enum EHuxleySystemSettingsRawIndex
{
	SSR_DetailMode				= 0,	// DetailMode range, current value
	SSR_FromEnableDecals		= 4,	// EnableDecals
	SSR_FromEnableDynamicShadow	= 6,	// EnableDynamicShadow
	SSR_FromEnableDirLightMap	= 9,	// EnableDirectionalLightMap (only written while no world exists)
	SSR_FromEnableDoF			= 11,	// EnableDoF
	SSR_FromEnableAO			= 12,	// EnableAO (forced 1 in the editor)
	SSR_FromEnableBloom			= 13,	// EnableBloom
	SSR_FromEnableSunScattering	= 14,	// EnableSunScattering (forced 1 in the editor)
	SSR_DetailInverse			= 23,	// DetailMode.MaxValue - DetailMode.Current (both truncated to int)
	SSR_TextureLODSettings		= 29,	// 216-byte FTextureLODSettings copied from the texture-quality preset table (dwords 29..82)
	SSR_AnisoLevel				= 85,	// AnisoFilterLevel current value (int)
	SSR_DetailFactor			= 87,	// FLOAT: 0 / 0.5 / 1 for DetailMode 0 / 1 / other
	SSR_FromVSync				= 88,	// VSync
	SSR_ScreenPercentage		= 89,	// FLOAT, RenderScreenPercentage current value
	SSR_ResolutionX				= 91,	// from CurrentResolution "WxH"
	SSR_ResolutionY				= 92,
	SSR_FromFullScreen			= 93,	// FullScreen (written together with the resolution)
	SSR_FromHDRRendering		= 94	// HDRRendering
};
#endif
