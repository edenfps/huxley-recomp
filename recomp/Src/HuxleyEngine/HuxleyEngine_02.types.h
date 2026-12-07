// HuxleyEngine_02.types.h : C++-only types of huxleyengine.cpp slice 02 (functions idx 49-102, 0x1119D2F0..0x1119FEC0).
// None of these have UnrealScript source. All offsets are the 32-bit retail ones, proven from the code in this slice.
// 64BIT: every pointer member and every offset below moves; the exe layouts are given in the comments.
// The integrator merges this with the other HuxleyEngine_NN.types.h files; types shared with slice 01 (the sprite proxy,
// the typed reference collector) carry the same RECOMP_TYPE_ guard so the first definition wins (compare them when merging).
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

/*-----------------------------------------------------------------------------
	Text and sprite scene proxies
-----------------------------------------------------------------------------*/

// The exe's FPrimitiveSceneProxy (3240) is 144 bytes (vptr 0, PrimitiveSceneInfo +4, LocalToWorld at +32 (16-aligned),
// determinant +96, Decals +100, ViewSpaceTranslation +112 (copied from UPrimitiveComponent+0x100), flag bits +124 (bit 6
// bUseViewOwnerDPG, bits 7..9 DPG, bits 10..12 ViewOwnerDPG), Owners +128, CullDistance +140). The reference header's base
// class is laid out differently, so the members below are placed from +144 only in the exe; they are declared in the
// exe's order and the offsets are documented, not enforced.

// FTextSceneProxy : FPrimitiveSceneProxy, vtable 0x11F??? (slot 0 deleting dtor 0x1119F570, 3 DrawDynamicElements
// 0x1119D770, 11 GetViewRelevance 0x1119DA70, 16 OnTransformChanged 0x1119D710, 17 GetMemoryStatType 0x1119D700,
// 18 GetMemoryFootprint 0x1119DB10). sizeof 208 (operator new(208, 8) in UTextComponent::CreateSceneProxy 0x1119DB70).
#ifndef RECOMP_TYPE_FTextSceneProxy
#define RECOMP_TYPE_FTextSceneProxy
class FTextSceneProxy : public FPrimitiveSceneProxy
{
public:
	FVector      Origin;          // +144 (0x90)  LocalToWorld origin, refreshed by OnTransformChanged
	FLOAT        Unused156[2];    // +156 (0x9C)  never written or read in this file (exe leaves them uninitialised)
	FLOAT        Size;            // +164 (0xA4)  copy of UTextComponent::Size (+0x1DC)
	UFont*       Font;            // +168 (0xA8)  copy of UTextComponent::Font (+0x1C8)
	FColor       TextColor;       // +172 (0xAC)  copy of UTextComponent::TextColor (+0x1D8)
	FString      Text;            // +176 (0xB0)  copy of UTextComponent::Text (+0x1CC)
	FLOAT        TextWidth;       // +188 (0xBC)  copy of UTextComponent::TextWidth (+0x1E4)
	FLOAT        TextHeight;      // +192 (0xC0)  copy of UTextComponent::TextHeight (+0x1E8)
	UBOOL        bTranslucent;    // +196 (0xC4)  UTextComponent bit 0 at +0x1E0, stored as 0 or 1

	FTextSceneProxy(const UTextComponent* InComponent);     // 0x1119D620
	virtual ~FTextSceneProxy() {}                           // 0x1119DB20 (body: ~FString, then ~FPrimitiveSceneProxy 0x10C749F0)

	virtual void DrawDynamicElements(FPrimitiveDrawInterface* PDI, const FSceneView* View, UINT InDepthPriorityGroup, DWORD Flags=0);   // slot 3  0x1119D770
	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View);                                                       // slot 11 0x1119DA70
	virtual void OnTransformChanged();                                                                                              // slot 16 0x1119D710
	virtual EMemoryStats GetMemoryStatType() const;                                                                                 // slot 17 0x1119D700
	virtual DWORD GetMemoryFootprint() const;                                                                                       // slot 18 0x1119DB10
};
#endif

// FHuxleySpriteSceneProxy : FPrimitiveSceneProxy (constructor 0x1119AFB0 and the rest live in slice 01). Members as used by
// this slice: +144 Origin, +156/+160 SizeX/SizeY, +164 reference size, +168 FTexture*, +172 FColor, +184 bit 0
// bXAxisOnlyScale, +188 FTextureCoordinates (U, V, UL, VL), +204 bTranslucent. sizeof 208 (GetMemoryFootprint).
// UHuxleySpriteComponent::ShouldRecreateProxyOnUpdateTransform (0x1119FDB0) returns TRUE, so the proxy is rebuilt on every
// move and never needs an OnTransformChanged (slot 16 is not overridden): Origin is fixed at construction.
#ifndef RECOMP_TYPE_FHuxleySpriteSceneProxy
#define RECOMP_TYPE_FHuxleySpriteSceneProxy
class FHuxleySpriteSceneProxy : public FPrimitiveSceneProxy
{
public:
	FVector      Origin;          // +144 (0x90)
	FLOAT        SizeX;           // +156 (0x9C)
	FLOAT        SizeY;           // +160 (0xA0)
	FLOAT        ReferenceSize;   // +164 (0xA4)  UHuxleySpriteComponent::DefaultScale (+0x1F4) in the constructor (slice 01, unverified); the "size / min projection" clamp uses it
	const FTexture* Sprite;       // +168 (0xA8)
	FColor       Color;           // +172 (0xAC)
	BYTE         Unknown176[8];   // +176 (0xB0)  not touched in this slice
	BITFIELD     bXAxisOnlyScale:1;   // +184 (0xB8)
	FTextureCoordinates Coordinates;  // +188 (0xBC) four FLOATs U, V, UL, VL
	UBOOL        bTranslucent;    // +204 (0xCC)

	virtual void DrawDynamicElements(FPrimitiveDrawInterface* PDI, const FSceneView* View, UINT InDepthPriorityGroup, DWORD Flags=0);   // slot 3  0x1119DD00
	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View);                                                       // slot 11 0x1119DFE0
	virtual void PreRenderView(const FSceneView* View, INT FrameNumber);                                                            // slot 12 (slice 01; keep both declarations' vtables identical)
	virtual void OnTransformChanged();                                                                                              // slot 16 (slice 01)
	virtual EMemoryStats GetMemoryStatType() const;                                                                                 // slot 17 (slice 01)
	virtual DWORD GetMemoryFootprint() const;                                                                                       // slot 18 0x1119E080
};
#endif

/*-----------------------------------------------------------------------------
	Font records as the 3240 UFont stores them (reference FFontCharacter is 20 bytes, the exe's is 24)
-----------------------------------------------------------------------------*/
#ifndef RECOMP_TYPE_FHuxFontCharacter
#define RECOMP_TYPE_FHuxFontCharacter
struct FHuxFontCharacter       // UFont::Characters element, 24 bytes (stride 24 in 0x1119D2F0)
{
	INT  StartU;               // +0
	INT  StartV;               // +4
	INT  USize;                // +8
	INT  VSize;                // +12
	BYTE TextureIndex;         // +16
	BYTE Pad17[3];             // +17
	INT  VerticalOffset;       // +20  (not read by this slice; name from the 2009+ engine, guess)
};
struct FHuxFontCharRemapPair   // TMap<WORD,WORD> pair in the exe's TMap: 8 bytes
{
	INT  HashNext;             // +0
	WORD Key;                  // +4
	WORD Value;                // +6
};
// UFont (3240, size 120): Characters TArray at +0x44, Textures TArray at +0x50, CharRemap TMap at +0x5C
// (pairs, num, max, hash, hash count), IsRemapped INT at +0x70, Kerning at +0x74.
#define HUX_UFONT_CHARACTERS  0x44
#define HUX_UFONT_TEXTURES    0x50
#define HUX_UFONT_CHARREMAP   0x5C
#define HUX_UFONT_ISREMAPPED  0x70
#endif

/*-----------------------------------------------------------------------------
	Dedicated multi-client main loop (UDummyClientsCommandlet / UHuxleyServerCommandlet)
-----------------------------------------------------------------------------*/

// One entry of the process-wide context array at 0x123F0724 (data) / 0x123F0728 (num); 36 bytes in the exe.
// Names are guesses from use: the context swaps GEngine and GWorld, and re-registers/renames the level objects it owns so
// several clients (engine + world sets) can live in one process.
#ifndef RECOMP_TYPE_FHuxClientContext
#define RECOMP_TYPE_FHuxClientContext
struct FHuxClientContext
{
	UEngine*     Engine;      // +0   -> GEngine
	UWorld*      World;       // +4   -> GWorld (0x123DA1FC)
	INT          Index;       // +8   used in "TransLevel_%d_%s"
	void*        Hook;        // +12  object whose vtable slot 12 (+0x30) is called with 0 each tick (unresolved)
	TMap<FString,UObject*> Objects;   // +16  (20 bytes in the exe's TMap) original name -> object

	void MakeCurrent();       // 0x1119F2A0
	void Suspend();           // 0x1119F3A0
};
#endif

#ifndef RECOMP_TYPE_UDummyClientsCommandlet
#define RECOMP_TYPE_UDummyClientsCommandlet
class UDummyClientsCommandlet : public UCommandlet      // slot 69 (+276) Main -> 0x1119F550
{
public:
	virtual INT Main(const FString& Params);
	virtual void CreateCustomEngine();		// slot 70 (slice 05); must match HuxleyEngine_05.types.h
	void InitializeIntrinsicPropertyValues();	// 0x11198200 (third registration callback)
	DECLARE_CLASS(UDummyClientsCommandlet, UCommandlet, CLASS_Transient|CLASS_Intrinsic, HuxleyGame)	// exe flags 0x10000008, size 132
};
#endif

#ifndef RECOMP_TYPE_UHuxleyServerCommandlet
#define RECOMP_TYPE_UHuxleyServerCommandlet
class UHuxleyServerCommandlet : public UCommandlet      // slot 69 (+276) Main -> 0x1119F560
{
public:
	virtual INT Main(const FString& Params);
	virtual void CreateCustomEngine();		// slot 70 (slice 05); must match HuxleyEngine_05.types.h
	void InitializeIntrinsicPropertyValues();	// 0x11198250 (third registration callback)
	DECLARE_CLASS(UHuxleyServerCommandlet, UCommandlet, CLASS_Transient|CLASS_Intrinsic, HuxleyGame)	// exe flags 0x10000008, size 132
};
#endif

/*-----------------------------------------------------------------------------
	Huxley XML stat provider (STATS builds)
-----------------------------------------------------------------------------*/

// FStatGroup as the exe lays it out (identical to the reference struct): Desc +0, GroupId +4, CanonicalCycleStats TMap
// +8 (20 bytes), seven first-stat pointers +28..+52 (FirstCanonicalStat, FirstCycleStat with "Next" at +0x148, then five
// small stat types with "Next" at +0x10), NextGroup +56.
#ifndef RECOMP_TYPE_FHuxStatGroupRaw
#define RECOMP_TYPE_FHuxStatGroupRaw
struct FHuxStatGroupRaw
{
	const TCHAR*      Desc;               // +0
	DWORD             GroupId;            // +4
	BYTE              CanonicalMap[20];   // +8
	BYTE*             FirstStat[7];       // +28
	FHuxStatGroupRaw* NextGroup;          // +56
};
#endif

#ifndef RECOMP_TYPE_FHuxStatNotifyProvider_XML
#define RECOMP_TYPE_FHuxStatNotifyProvider_XML
#pragma pack(push, 4)
// FStatNotifyProvider (+0..+15: vptr, ProviderName, bEnabled, -1) + FStatNotifyProvider_File (+16 File, +20 AppendedName),
// both constructors inlined in 0x1119F0C0 except the base one (0x10A18D50). Bodies of InitFile/WriteString/the base ctor are
// engine code outside this file.
class FHuxStatNotifyProviderFile3240
{
public:
	const TCHAR* ProviderName;     // +4
	INT          bEnabled;         // +8   set by the base ctor from the "StatNotifyProviders" ini / command line
	INT          Reserved12;       // +12  -1
	void*        File;             // +16  FArchive*
	const TCHAR* AppendedName;     // +20
	FHuxStatNotifyProviderFile3240(const TCHAR* InProviderName);   // 0x10A18D50
	virtual UBOOL Init();                                          // slot 0
	UBOOL InitFile();                                              // 0x10A1F190 (FStatNotifyProvider_File::Init)
	void CDECL WriteString(const ANSICHAR* Format, ...);           // 0x10A1EDD0
};

// FHuxStatNotifyProvider_XML : vtable +0 = Init 0x1119F130, ctor 0x1119F0C0, sizeof 80 (operator new(80, 8) in 0x1119F230).
class FHuxStatNotifyProvider_XML : public FHuxStatNotifyProviderFile3240
{
public:
	TMap<DWORD,INT> EnabledStats;      // +24  stat id -> 1
	TMap<DWORD,INT> EnabledGroups;     // +44  group id -> 1
	FLOAT           StatFPS;           // +64  default 100.0, "STATFPS=" on the command line
	DOUBLE          LastFrameTime;     // +68  zero-initialised (4-byte packed)
	INT             Unknown76;         // +76  not touched here (sizeof is 80 in the exe)

	FHuxStatNotifyProvider_XML();                     // 0x1119F0C0
	virtual UBOOL Init();                             // 0x1119F130
	void EnableGroup(const FHuxStatGroupRaw* Group);  // 0x1119EF70
};
#pragma pack(pop)

// FStatNotifyProvider_HuxXMLFactory: vtable slot 0 = 0x1119F230 (Create).
class FStatNotifyProvider_HuxXMLFactory
{
public:
	virtual FHuxStatNotifyProvider_XML* CreateInstance();
};
#endif

/*-----------------------------------------------------------------------------
	Typed object reference collector (a Huxley archive built on TArchiveObjectReferenceCollector<UObject>)
-----------------------------------------------------------------------------*/

// vtable 0x11F??? ; TArchiveObjectReferenceCollector<UObject> adds ObjectArray +116, SerializedObjects +120,
// LimitOuter +132, bRequireDirectOuter +136, bSerializeRecursively +140; this class adds the class filter at +144.
// ctor 0x1119E940, operator<< slot 6 (+24) 0x1119EA10, slot 0 deleting dtor 0x1119EA30 (body 0x1119C070, slice 01).
#ifndef RECOMP_TYPE_FArchiveTypedObjectReferenceCollector
#define RECOMP_TYPE_FArchiveTypedObjectReferenceCollector
class FArchiveTypedObjectReferenceCollector : public TArchiveObjectReferenceCollector<UObject>
{
public:
	TArray<UClass*> ClassFilter;    // +144 (0x90)

	FArchiveTypedObjectReferenceCollector(TArray<UObject*>* InObjectArray, TArray<UClass*> InClassFilter, UObject* InOuter,
		UBOOL bInRequireDirectOuter, UBOOL bShouldIgnoreArchetypes, UBOOL bInSerializeRecursively, UBOOL bShouldIgnoreTransient);   // 0x1119E940
	virtual FArchive& operator<<(UObject*& Object);             // slot 6  0x1119EA10
	// 0x1119BF70 (slice 01): the filtering/recording step; second argument is 0 in the call from operator<<. Name is a guess.
	INT CollectObject(UObject* Object, INT bAlreadyChecked);
};
#endif

/*-----------------------------------------------------------------------------
	36-byte record used by the sort/swap/remove template instantiations 0x1119E690, 0x1119F710, 0x1119FBD0
-----------------------------------------------------------------------------*/
#ifndef RECOMP_TYPE_FHuxSortRecord36
#define RECOMP_TYPE_FHuxSortRecord36
struct FHuxSortRecord36        // element of the array that 0x111A2B50 sorts ascending by SortKey
{
	FString A;                 // +0
	FString B;                 // +12
	INT     SortKey;           // +24  Compare(A,B) = A.SortKey - B.SortKey
	INT     Extra[2];          // +28
};
#endif
