// HuxleyGame_01.cpp - huxleygame.cpp reconstruction, slice 01 (functions idx 1-92 of huxleygame.tags.tsv,
// 0x11141980 - 0x11143A40; decomp/huxleygame.c lines 1-1753). See HuxleyGame_01.NOTES.md.
//
// The first stretch of the file is mostly generated code (static-config-name stubs, IMPLEMENT_CLASS pieces, TArray / TMap
// template instances) which is only listed in the NOTES; what is written here is the real source: a handful of small
// Huxley virtuals, the UHuxleyLazyLoadObject helpers, the quaternion/float encoders and the first AHuxleyBot natives.
//
// Definitions that need a declaration the generated headers do not have yet are inside RECOMP_PENDING_DECLS; the
// declarations are in HuxleyGame_01.decls.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"     // C++-only types (added at integration)
#include <imm.h>

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// Engine / unidentified code called from this slice (not part of huxleygame.cpp). __fastcall(ecx, edx_unused, ...) stands in
// for __thiscall on a free declaration; nothing here is linked.
struct FHuxleyAsyncLazyLoad;	// the incremental-serialization resume state (2 dwords) handed to UHuxleyLazyLoadObject's loader (0x11141A50 arg 1)
// Link wave 1: 0x10999D60 / 0x1099B800 (were the __fastcall stand-ins HxAsyncLazyLoad_Begin / _Tick) are the engine's incremental
// serialization time-slice helpers, defined in the private engine tree (Core Port3240_engine.cpp).
extern void  IncrementalSerializeBegin(FHuxleyAsyncLazyLoad* State);																	// 0x10999D60
extern UBOOL IncrementalSerializeTick(FHuxleyAsyncLazyLoad* State, FArchive* Ar, INT Index, DOUBLE TimeLimit);							// 0x1099B800
// 0x11141A50 with its real signature (Async, DOUBLE TimeLimit; retn 0xC), defined in HuxleyGame_Link.cpp.
extern void __fastcall HxLazyLoadObject_LoadDataFromArchive(UObject* This, void* Edx, FHuxleyAsyncLazyLoad* Async, DOUBLE TimeLimit);

/*-----------------------------------------------------------------------------
	Helpers
-----------------------------------------------------------------------------*/

// 64BIT: raw access to an FArchive vtable slot that the 490 reference FArchive does not have (3240 slot 25, +0x64).
// Called with (1,1) before a lazy load and (0,0) after it; looks like a "begin/end asynchronous serialize" pair. Name unknown.
static inline void HxArchiveVSlot25(FArchive* Ar, INT A, INT B)
{
	// NEEDS ENGINE: see HuxleyGame_Link.cpp; our FArchive vtable ends at slot 24, so the raw call is skipped.
	(void)Ar; (void)A; (void)B;
}

/*-----------------------------------------------------------------------------
	UHuxleyLazyLoadObject
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11141980 [FLazyLoadData vtable slot 2, +8 = SerializeElement]  retn 0xC  (class is in HuxleyNativeOnly.h)
// A pure-virtual style stub: check(0) at HuxleyGame.cpp:1419.
void FLazyLoadData::SerializeElement(FArchive& Ar, void* Data, INT ElementIndex)
{
	check(0);
}

// 0x111419F0 [UHuxleyLazyLoadObject vtable +44, slot 11 = UObject::FinishDestroy]
void UHuxleyLazyLoadObject::FinishDestroy()
{
	if (AttachedAr && DataLoader)
	{
		// FArchive vtable +0x44 = DetachBulkData(FUntypedBulkData*, UBOOL bEnsureBulkDataIsLoaded)
		((FArchive*)AttachedAr)->DetachBulkData((FUntypedBulkData*)DataLoader, FALSE);
	}
	delete (FUntypedBulkData*)DataLoader;		// vtable[0](this, 1) = scalar deleting destructor
	DataLoader = NULL;
	Super::FinishDestroy();
}
#endif

// 0x11141A40 [UHuxleyLazyLoadObject::UnloadObject]  vtbl +288
void UHuxleyLazyLoadObject::UnloadObject()
{
	bLoaded = FALSE;		// and dword [+0x54], ~1
}

#if RECOMP_PENDING_DECLS
// 0x11141A50 [UHuxleyLazyLoadObject helper, non-virtual, retn 0xC]
// Pulls the object's data from the attached archive (synchronously, or through the async context if one is given).
// Arg 3 is a FLOAT time budget (it is converted to a double for the async tick). Arg 2 is never read.
// Names are guesses: the code is exact, the meaning of the two async-context calls is not known.
void UHuxleyLazyLoadObject::LoadDataFromArchive(FHuxleyAsyncLazyLoad* Async, INT Unused, FLOAT TimeBudget)
{
	// Link wave 1: the exe's function takes (Async, DOUBLE) (retn 0xC), not (Async, INT, FLOAT); the real body is
	// HxLazyLoadObject_LoadDataFromArchive in HuxleyGame_Link.cpp. This declaration (generated from HuxleyGame_01.decls) keeps
	// the old shape; callers should use the free function (HuxleyGame_11.cpp does).
	HxLazyLoadObject_LoadDataFromArchive(this, NULL, Async, (DOUBLE)TimeBudget);
}
#endif

/*-----------------------------------------------------------------------------
	UInterpTrackCaption / UInterpTrackStation
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11141B50 [UInterpTrackCaption vtable +276, slot 69 = UInterpTrack::GetNumKeyframes]
INT UInterpTrackCaption::GetNumKeyframes()
{
	return Texts.Num();
}

// 0x11141BA0 [UInterpTrackStation vtable +276, slot 69 = UInterpTrack::GetNumKeyframes]
INT UInterpTrackStation::GetNumKeyframes()
{
	return Stations.Num();
}

// 0x11141BB0 [UInterpTrackStation vtable +320, slot 80 = UInterpTrack::PreviewUpdateTrack]  retn 8
void UInterpTrackStation::PreviewUpdateTrack(FLOAT NewPosition, UInterpTrackInst* TrInst)
{
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyGame
-----------------------------------------------------------------------------*/

// 0x11141C00 [AHuxleyGame::SendLeave]  vtbl +824  retn 4
void AHuxleyGame::SendLeave(INT nPID)
{
}

/*-----------------------------------------------------------------------------
	Float encoders used by the 32-bit float quaternion packer (0x1115E4B0, another slice).
	1 sign bit + 3 exponent bits (bias 4, range -4..3) + mantissa. Engine-side code (FQuatFloat32NoW), kept here because it
	sits in this file's address range.
-----------------------------------------------------------------------------*/

// 0x11142D50  11 bits: sign(1) exponent(3) mantissa(7)
INT HxEncodeFloat11(FLOAT Value)
{
	if (Value == 0.0f)
	{
		return 0;
	}
	DWORD Bits = *(DWORD*)&Value;
	DWORD Mantissa = (Bits & 0x7FFFFF) + 0x8000;			// round to nearest
	INT Sign = Bits >> 31;
	INT Exponent = (BYTE)(Bits >> 23) - 127;
	if (Mantissa & 0x800000)
	{
		Mantissa = 0;
		Exponent++;
	}
	DWORD Top = Mantissa >> 16;
	if (Exponent >= -4)
	{
		if (Exponent > 3)
		{
			Exponent = 3;
		}
		return Top | (Sign << 10) | ((Exponent + 4) << 7);
	}
	if (Exponent < -5)
	{
		return 0;
	}
	return Top | (Sign << 10);
}

// 0x11142DE0  10 bits: sign(1) exponent(3) mantissa(6)
INT HxEncodeFloat10(FLOAT Value)
{
	if (Value == 0.0f)
	{
		return 0;
	}
	DWORD Bits = *(DWORD*)&Value;
	DWORD Mantissa = (Bits & 0x7FFFFF) + 0x10000;
	INT Sign = Bits >> 31;
	INT Exponent = (BYTE)(Bits >> 23) - 127;
	if (Mantissa & 0x800000)
	{
		Mantissa = 0;
		Exponent++;
	}
	DWORD Top = Mantissa >> 17;
	if (Exponent >= -4)
	{
		if (Exponent > 3)
		{
			Exponent = 3;
		}
		return Top | (Sign << 9) | ((Exponent + 4) << 6);
	}
	if (Exponent < -5)
	{
		return 0;
	}
	return Top | (Sign << 9);
}

/*-----------------------------------------------------------------------------
	AHuxleyPlayerController / UHuxleyActorChannel / UHuxleyP2PNetDriver
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111421E0 [UHuxleyActorChannel::InitializeIntrinsicPropertyValues]  (third callback of the class registration, 0x11180560)
// Registers the class as the actor channel class and marks the default object as an actor channel (CHTYPE_Actor == 2).
// The global is 0x123E02CC (also read by 0x10EFCD90): guess = UChannel::ChannelClasses[CHTYPE_Actor].
void UHuxleyActorChannel::InitializeIntrinsicPropertyValues()
{
	UChannel::ChannelClasses[CHTYPE_Actor] = GetClass();
	ChType = CHTYPE_Actor;		// dword [+0x58]
}

// 0x11142210 [UHuxleyP2PNetDriver vtable +308, slot 77 = UNetDriver::TickDispatch]  retn 4
// Pure forwarding override: calls the base implementation at 0x109520F0 with the same this/argument.
void UHuxleyP2PNetDriver::TickDispatch(FLOAT DeltaTime)
{
	Super::TickDispatch(DeltaTime);
}
#endif

// 0x11142220 [AHuxleyPlayerController::GetGameSequence]  vtbl +1052 (slot 263)  retn 4
USequence* AHuxleyPlayerController::GetGameSequence(ULevel* Level)
{
	check(NULL != Level);
	return Level->GetGameSequence();		// 0x10C79930
}

/*-----------------------------------------------------------------------------
	AHuxleyEnvActorDoorBase
-----------------------------------------------------------------------------*/

// 0x11142420 [AHuxleyEnvActorDoorBase::CheckEncroachment]  vtbl +796 (slot 199)
INT AHuxleyEnvActorDoorBase::CheckEncroachment()
{
	// 0x10B7AF30 on dword_123DA1FC (= GWorld) = UWorld::CheckEncroachment(AActor*, FVector, FRotator, UBOOL bTouchNotify)
	GWorld->CheckEncroachment(this, Location, Rotation, TRUE);
	return 0;
}

// 0x11142470 [AHuxleyEnvActorDoorBase::SetLampStatNative]  vtbl +792 (slot 198)  retn 8
void AHuxleyEnvActorDoorBase::SetLampStatNative(BYTE FrontStat, BYTE BackStat)
{
	UBOOL bFrontChanged = FALSE;
	if (LampStatFront != FrontStat)
	{
		LampStatFront = FrontStat;
		bFrontChanged = TRUE;
	}
	// 0x84 is an AActor flags dword (bit 0x80 is not in the reference AActor bitfield layout); 0x10BC5770(0) is
	// the non-virtual AActor::MarkComponentsAsDirty(bTransformOnly = FALSE) (no immediate ConditionalUpdateComponents).
	if (LampStatBack != BackStat)
	{
		*(DWORD*)((BYTE*)this + 0x84) |= 0x80;
		LampStatBack = BackStat;
		MarkComponentsAsDirty(FALSE);		// PORT3240: retail 0x111424A4
	}
	else if (bFrontChanged)
	{
		*(DWORD*)((BYTE*)this + 0x84) |= 0x80;
		MarkComponentsAsDirty(FALSE);		// PORT3240: retail 0x111424BC
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyMMOAnotherPlayer
-----------------------------------------------------------------------------*/

// 0x11142520 [AHuxleyMMOAnotherPlayer::PathCloseToTarget]  (called directly by execPathCloseToTarget, 0x1114A300)
UBOOL AHuxleyMMOAnotherPlayer::PathCloseToTarget(FLOAT& fDistance)
{
	FLOAT dX = revLocation.X - Pawn->Location.X;
	FLOAT dY = revLocation.Y - Pawn->Location.Y;
	FLOAT dZ = revLocation.Z - Pawn->Location.Z;
	FLOAT DistSq = dY * dY + dX * dX + dZ * dZ;
	fDistance = appSqrt(DistSq);
	if (fDistance >= 2.0f)
	{
		return 0;
	}
	GLog->Logf(TEXT("[PATH] Closed To Target."));
	return 1;
}

/*-----------------------------------------------------------------------------
	AForcedDirVolume
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111425C0 [AForcedDirVolume vtable +88, slot 22 = PostEditChange(UProperty*)]  retn 4
// Does not call Super::PostEditChange.
void AForcedDirVolume::PostEditChange(UProperty* PropertyThatChanged)
{
	ArrowDirection = Arrow->Rotation.Vector();		// UArrowComponent rotation at component +0x19C
}

// 0x11142600 [AForcedDirVolume vtable +344, slot 86]  retn 4
// Guess: AActor::IgnoreBlockingBy(const AActor* Other) const - returns TRUE (ignore the blocking) when the volume does
// not block pawns, or the other actor is of the exempt kind, or is of TypeToForce.
UBOOL AForcedDirVolume::IgnoreBlockingBy(const AActor* Other) const
{
	if (!bBlockPawns)
	{
		return TRUE;
	}
#if RECOMP_ENGINE_3240	// AActor vtable +732 (slot 183) = GetAProjectile: AProjectile (vtable 0x11FD22F4) overrides it, AActor returns NULL
	if (((AActor*)Other)->GetAProjectile())
	{
		return TRUE;
	}
#endif
	if (((AActor*)Other)->IsA(TypeToForce))
	{
		return TRUE;
	}
	return FALSE;
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyLadderVolume
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11142930 [AHuxleyLadderVolume vtable +28, slot 7 = UObject::PostLoad]
void AHuxleyLadderVolume::PostLoad()
{
	Super::PostLoad();		// 0x10B2F370
	SetWallParams();		// tail call through vtable +812
}
#endif

// 0x11142950 [AHuxleyLadderVolume::SetWallParams]  vtbl +812 (slot 203)
void AHuxleyLadderVolume::SetWallParams()
{
	HuxleyWallDir = HuxleyWallDir % 4;
	if (HuxleyWallDir < 0)
	{
		HuxleyWallDir += 4;
	}
	WallDir.Pitch = 0;
	WallDir.Yaw = HuxleyWallDir << 14;
	WallDir.Roll = 0;
	LookDir = WallDir.Vector();			// 0x10A1D7C0
	if (GIsEditor)
	{
		HuxleyWallDirArrow->Rotation = WallDir;		// UArrowComponent rotation at +0x19C
		HuxleyWallDirOld = HuxleyWallDir;
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyGameObjective
-----------------------------------------------------------------------------*/

// 0x11142A00 [AHuxleyGameObjective::DrawIcon]  vtbl +864 (slot 216)  retn 0x30
// (the same body serves AHuxleyRadarDomObjective, AHuxleyRadarDomRadarBaseNative and AHuxleyCTFBase)
void AHuxleyGameObjective::DrawIcon(UCanvas* Canvas, FVector IconLocation, FLOAT IconWidth, FLOAT IconAlpha, AHuxleyPlayerController* PlayerOwner, BYTE TeamNum, FLinearColor DrawColor)
{
	FLOAT Aspect = IconCoords[TeamNum].VL / IconCoords[TeamNum].UL;
	Canvas->CurX = IconLocation.X - 0.5 * IconWidth;
	Canvas->CurY = IconLocation.Y - 0.5 * IconWidth * Aspect;
	if (IconHudTexture)
	{
		Canvas->DrawTile(IconHudTexture,
			Canvas->CurX + Canvas->OrgX, Canvas->CurY + Canvas->OrgY,
			IconWidth, Aspect * IconWidth,
			IconCoords[TeamNum].U, IconCoords[TeamNum].V, IconCoords[TeamNum].UL, IconCoords[TeamNum].VL,
			DrawColor);
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyMutator
-----------------------------------------------------------------------------*/

// 0x11142AF0 [AHuxleyMutator::IsEditorGame]  vtbl +792 (slot 198)
UBOOL AHuxleyMutator::IsEditorGame()
{
	return GIsEditor;
}

/*-----------------------------------------------------------------------------
	UHuxleyIME  (Windows IME conversion mode; the viewport window comes from GEngine->GameViewport->Viewport->GetWindow())
-----------------------------------------------------------------------------*/

// 64BIT: GEngine+0x2AC (GameViewport) and viewport vtable +0x1C (slot 7 = FViewport::GetWindow) are 32-bit offsets.
static HWND HxGetGameWindow()
{
	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
	{
		return (HWND)GEngine->GameViewport->Viewport->GetWindow();
	}
	return 0;
}

// 0x11142B00 [UHuxleyIME::GetIMEConversionMode]
BYTE UHuxleyIME::GetIMEConversionMode()
{
	DWORD fdwConversion, fdwSentence;
	HIMC Context = ImmGetContext(HxGetGameWindow());
	return ImmGetConversionStatus(Context, &fdwConversion, &fdwSentence) && fdwConversion == 1;
}

// 0x11142B60 [UHuxleyIME::SetIMEConversionMode]  retn 4
void UHuxleyIME::SetIMEConversionMode(BYTE IMECMode)
{
	DWORD fdwConversion, fdwSentence;
	HIMC Context = ImmGetContext(HxGetGameWindow());
	if (ImmGetConversionStatus(Context, &fdwConversion, &fdwSentence))
	{
		fdwConversion = IMECMode != 0;
		ImmSetConversionStatus(Context, fdwConversion, fdwSentence);
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyPlayerDetector
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11142BE0 [AHuxleyPlayerDetector vtable +88, slot 22 = PostEditChange(UProperty*)]  retn 4
void AHuxleyPlayerDetector::PostEditChange(UProperty* PropertyThatChanged)
{
	Super::PostEditChange(PropertyThatChanged);		// 0x10B2EEE0 = AActor::PostEditChange
	if (RenderComponent)
	{
		RenderComponent->SphereRadius = Radious;		// UDrawSphereComponent +0x1D0
	}
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyQuestPickup
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11142C10 [AHuxleyQuestPickup vtable +444, slot 111]  retn 4
// Spins the dropped mesh while the pickup has landed and was seen in the last quarter second (never on a dedicated server).
// Name/slot are a guess (TickSpecial: one FLOAT argument, base call is an empty function 0x10... "nullsub_13"); the brief's
// example puts AHuxleyPawn::TickSpecial at slot 77 - slot 111 here is unexplained.
void AHuxleyQuestPickup::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds);
	if (DroppedMesh
		&& WorldInfo->NetMode != NM_DedicatedServer
		&& bLanded
		&& WorldInfo->TimeSeconds - LastRenderTime < 0.25f)
	{
		// cvtss2si (round to nearest), not a truncating cast
		DroppedMesh->Rotation.Yaw += appRound(YawRotationRate * DeltaSeconds);
		DroppedMesh->BeginDeferredUpdateTransform();		// 0x10BC5360
	}
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyTeamPhysicsVolume
-----------------------------------------------------------------------------*/

// 0x11142C90 [AHuxleyTeamPhysicsVolume::GetTeamNum]  vtbl +316 (slot 79)
BYTE AHuxleyTeamPhysicsVolume::GetTeamNum()
{
	return TeamIndex;
}

/*-----------------------------------------------------------------------------
	Natives
-----------------------------------------------------------------------------*/

// Layout checks against the retail exe (IDA HuxleyMMOGame_2010-06-21).
template<int Ours, int Exe> struct HxGame01LayoutIs { static_assert(Ours == Exe, "layout differs from the exe"); };
template struct HxGame01LayoutIs<sizeof(FUntypedBulkData), 0x30>;  // FLazyLoadData ctor 0x11141920 stores Owner at +0x30
template struct HxGame01LayoutIs<STRUCT_OFFSET(FLazyLoadData, Owner), 0x30>;
template struct HxGame01LayoutIs<sizeof(FLazyLoadData), 0x34>;  // 0x1115D4E9: push 34h
