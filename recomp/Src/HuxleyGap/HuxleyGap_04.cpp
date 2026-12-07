// HuxleyGap_04.cpp -- slice 04 of the unattributed functions in Huxley's code range (huxleygap.tags.tsv idx 197-213,
// 0x111415E0 - 0x11141950 plus AutoInitializeRegistrantsHuxleyGame 0x1118F410). See HuxleyGap_04.NOTES.md.
//
// Real code written here: UHuxleyCanvas (3), AHuxleyKAsset (1), AHuxleyAI (1), UHuxleyAnimNodeSequence (2), UHuxleyDataTable (1),
// FLazyLoadData (3, guarded: needs the class to derive from FUntypedBulkData, see NOTES). Generated: 6 slot-0 stubs,
// the registration routine 0x1118F410.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_FLAZYLOADDATA_AS_BULKDATA
#define RECOMP_FLAZYLOADDATA_AS_BULKDATA 0
#endif

//
// UHuxleyCanvas  (huxleygame.cpp)
//

// 0x111415E0  [UHuxleyCanvas::ProjectEx]  vtable +296 (slot 74)  retn 0x10 (FVector by value + out W)
// World point -> pixel coordinates using the canvas' SceneView (UCanvas+0x80). X/Y are mapped from clip space (-1..1) to
// 0..ClipX / 0..ClipY with Y flipped; Z is left as the projected depth; W receives the raw clip-space W. With no SceneView
// the result is (0,0,0) and W = 0 (W is written in both cases).
FVector UHuxleyCanvas::ProjectEx(FVector location, FLOAT& W)
{
	FPlane Projected(0.f, 0.f, 0.f, 0.f);
	if (SceneView)
	{
		Projected = SceneView->Project(location);										// 0x10EA68E0 = FSceneView::Project (ViewProjectionMatrix at +0x210, divides xyz by w)
	}
	FVector Result(Projected.X, Projected.Y, Projected.Z);
	Result.X = ClipX * 0.5f + Result.X * (ClipX * 0.5f);
	Result.Y = 0.5f * ClipY + (Result.Y * -1.0f) * (0.5f * ClipY);
	W = Projected.W;
	return Result;
}

// 0x11141690  [UHuxleyCanvas::ProjectBoundingBox]  non-virtual, called directly by execProjectBoundingBox (0x11151AA0)
// Projects the 8 corners of B with the SceneView's view-projection matrix (FBox::TransformProjectBy = 0x10A1D3F0, w divide) and
// maps the result from clip space to pixels. NOTE the quirk: when there is no SceneView the output box is NOT written at all.
// Note also that the Y bounds are mapped with the same flip as ProjectEx, so ProjectedBox.Min.Y > ProjectedBox.Max.Y afterwards.
void UHuxleyCanvas::ProjectBoundingBox(FBox B, FBox& ProjectedBox)
{
	if (SceneView)
	{
		ProjectedBox = B.TransformProjectBy(SceneView->ViewProjectionMatrix);			// 28-byte FBox copy (qmemcpy 0x1C)
		ProjectedBox.Min.X = ClipX * 0.5f * ProjectedBox.Min.X;
		ProjectedBox.Min.Y = -ClipY * 0.5f * ProjectedBox.Min.Y;
		ProjectedBox.Max.X = ClipX * 0.5f * ProjectedBox.Max.X;
		ProjectedBox.Max.Y = -ClipY * 0.5f * ProjectedBox.Max.Y;
		ProjectedBox.Min.X = ClipX * 0.5f + ProjectedBox.Min.X;
		ProjectedBox.Min.Y = ClipY * 0.5f + ProjectedBox.Min.Y;
		ProjectedBox.Max.X = ClipX * 0.5f + ProjectedBox.Max.X;
		ProjectedBox.Max.Y = 0.5f * ClipY + ProjectedBox.Max.Y;
	}
}

// 0x11141740  [UHuxleyCanvas::DrawRenderToTexture]  vtable +300 (slot 75)
// Draws the render target full-size (UV 0,0 -> 1,1) at X,Y,XL,YL in white with alpha blending, straight through the engine's
// DrawTile helper 0x10CB8400 (cdecl, FCanvas* = UCanvas+0x7C).
void UHuxleyCanvas::DrawRenderToTexture(UTextureRenderTarget* Tex, FLOAT X, FLOAT Y, FLOAT XL, FLOAT YL)
{
	FLinearColor White(FColor(255, 255, 255, 255));										// 0x10A1E590 = FLinearColor(FColor) (pow 2.2)
	::DrawTile(Canvas, X, Y, XL, YL, 0.f, 0.f, 1.f, 1.f, White, Tex->Resource, TRUE);	// 64BIT: Tex->Resource is read at 3240 offset +0xCC (204)
}

//
// AHuxleyKAsset  (huxleykasset / huxleygame.cpp)
//

// 0x111417E0  [AHuxleyKAsset::InitPhysics]  vtable +792 (slot 198)
// Native of HuxleyKAsset.uc. Calls the unnamed AActor helper 0x10BC5140(0) (guard: !bDeleteMe && not unreachable/etc., then
// calls AActor vtable +756 (slot 189) with the argument) and tail-calls AActor vtable +572 (slot 143). The slot 143 name is
// a GUESS (InitRBPhys, the only physics-init virtual in the reference AActor); 0x10BC5140 is unidentified.
void AHuxleyKAsset::InitPhysics()
{
	ConditionalUpdateComponents(FALSE);			// 0x10BC5140 = AActor::ConditionalUpdateComponents(bCollisionUpdate)
	InitRBPhys();																		// vtable +572 (slot 143), tail jump
}

//
// AHuxleyAI  (huxleyai / huxleygame.cpp)
//

// 0x11141810  [AHuxleyAI::Tick]  vtable +368 (slot 92 = AActor::Tick)  retn 8
// A controller whose pawn is in stasis (APawn bStasis, bit 0x20 of byte +0x7C) does not tick at all and reports FALSE.
#if RECOMP_PENDING_DECLS
UBOOL AHuxleyAI::Tick(FLOAT DeltaTime, ELevelTick TickType)
{
	if (Pawn && Pawn->bStasis)															// Pawn = AController+0x1C4
	{
		return FALSE;
	}
	return AAIController::Tick(DeltaTime, TickType);									// 0x10AEF170 (inherited AActor::Tick path; no AAIController override in the reference headers)
}
#endif

//
// UHuxleyAnimNodeSequence  (huxleygame.cpp; UHuxleyAnimNodeSequenceEx inherits both slots)
//

// 0x11141850  [UHuxleyAnimNodeSequence::ValidAnimSequence]  vtable +400 (slot 100)  retn 0xC
// `this` is unused. TRUE when the mesh component finds the named sequence in any of its AnimSets
// (USkeletalMeshComponent::FindAnimSequence = 0x10B59BC0: NAME_None -> NULL; scans AnimSets from the last to the first).
UBOOL UHuxleyAnimNodeSequence::ValidAnimSequence(USkeletalMeshComponent* meshComp, FName SeqName)
{
	return meshComp->FindAnimSequence(SeqName) != NULL;
}

// 0x11141870  [UHuxleyAnimNodeSequence::PlayAnimation]  vtable +392 (slot 98)  retn 0x10
// SetAnim (vtable +324, slot 81) then PlayAnim (vtable +276, slot 69) with loop, rate and StartTime 0.
// NOTE the argument order of the second call: (bLoop, Rate, StartTime) = (bSeqLoop, SeqRate, 0.0).
void UHuxleyAnimNodeSequence::PlayAnimation(FName Sequence, FLOAT SeqRate, UBOOL bSeqLoop)
{
	SetAnim(Sequence);
	PlayAnim(bSeqLoop, SeqRate, 0.f);
}

//
// UHuxleyDataTable  (huxleygame.cpp)
//

// 0x111418B0  [UHuxleyDataTable::PostLoad]  vtable +28 (slot 7 = UObject::PostLoad)
// UObject::PostLoad (0x109B4360: sets RF_DebugPostLoad, loads config/localized text for per-object-config classes), then in the
// commandlet build (GIsUCC && !GIsGame) loads every entry, and always rebuilds the table map. LoadAllEntries is vtable +280
// (slot 70) and InitTableMap vtable +276 (slot 69); InitTableMap is a tail call.
#if RECOMP_PENDING_DECLS
void UHuxleyDataTable::PostLoad()
{
	UObject::PostLoad();
	if (GIsUCC && !GIsGame)
	{
		LoadAllEntries();
	}
	InitTableMap();
}
#endif

//
// FLazyLoadData  (plain C++ class, an FUntypedBulkData subclass; sizeof 0x34, Owner at +0x30)
// Guarded: the generated header's FLazyLoadData (HuxleyNativeOnly.h) has no base class and no members. The proposed
// definition is in NOTES. Compiled in the scratch check with RECOMP_FLAZYLOADDATA_AS_BULKDATA=1.
//
#if RECOMP_FLAZYLOADDATA_AS_BULKDATA

// 0x11141920  [FLazyLoadData::FLazyLoadData(UObject*)]  inline ctor; 0x10A2C8B0 = FUntypedBulkData::FUntypedBulkData()
// The decompiler loses ecx for the base call. Already called from HuxleyGame_11 as HxLazyLoadData_Construct (fastcall).
FLazyLoadData::FLazyLoadData(UObject* InOwner)
	: FUntypedBulkData()
	, Owner(InOwner)																	// +0x30
{
}

// 0x11141940  [FLazyLoadData::GetElementSize]  vtable +4 (slot 1)
INT FLazyLoadData::GetElementSize() const
{
	return 0;
}

// 0x11141950  [FLazyLoadData slot 4, +16]  retn 8  -- detach notification, identical shape to FUntypedBulkData::DetachFromArchive
// (Ar, bEnsureBulkDataIsLoaded). Name is a GUESS (in the 3240 binary this is a virtual; the 490 reference has it non-virtual).
// With bEnsureBulkDataIsLoaded set the owning UHuxleyLazyLoadObject loads its data first (vtable +276 = LoadObject), then in both
// cases the owner forgets the archive (UHuxleyLazyLoadObject::AttachedAr, +0x4C = 76, is zeroed). The return value in eax
// (the owner pointer on the first path) is incidental.
void FLazyLoadData::DetachFromArchive(FArchive* Ar, UBOOL bEnsureBulkDataIsLoaded)
{
	if (bEnsureBulkDataIsLoaded)
	{
		((UHuxleyLazyLoadObject*)Owner)->LoadObject();
	}
	((UHuxleyLazyLoadObject*)Owner)->AttachedAr = NULL;
}

#endif // RECOMP_FLAZYLOADDATA_AS_BULKDATA

// Free-function name already used by HuxleyGame_11.cpp for the constructor (0x11141920).
#if RECOMP_FLAZYLOADDATA_AS_BULKDATA
FLazyLoadData* __fastcall HxLazyLoadData_Construct(void* Memory, void* Edx, UObject* Owner)
{
	return new(Memory) FLazyLoadData(Owner);
}
#endif
