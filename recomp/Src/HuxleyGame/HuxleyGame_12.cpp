// HuxleyGame_12.cpp - huxleygame.cpp reconstruction, slice 12 (functions idx 920-993 of huxleygame.tags.tsv,
// 0x1115F2E0 - 0x11161B60+, huxleygame.c lines 21658-23511). See HuxleyGame_12.NOTES.md for the full 74-function table.
//
// Of the 74 functions only 12 are real source: the HUD actor-overlay loop, the canvas-size event relay, three TickSpecial
// overrides (power-up pickup spinner, timed power-up countdown, dropped-lunarite fade/spin), the three PlayerWrapper buff
// natives (with the two rules the exe inlines into their thunks), the two AnotherPlayer path natives, the FieldSelect
// level-load native and the FMeshKey default constructor. The rest is generated (IMPLEMENT_CLASS pieces, Cast<>/
// ConstructObject<> instantiations, TArray/TMap template code, inline constructors) and is only listed in the NOTES.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// Engine code called from this slice (not part of huxleygame.cpp). __fastcall(ecx, edx_unused, ...) stands in for
// __thiscall on a free declaration; nothing here is linked.
// 0x10C6D240: UPrimitiveComponent-level setter: stores one FLOAT at component+0x10C and then does what
//   BeginDeferredReattach (0x10BC5320) does. Name and exact member unknown (see NOTES, unresolved).
extern void __fastcall HxPrimitiveComponent_SetFloat10C(UPrimitiveComponent* This, void* Edx, FLOAT Value);

/*-----------------------------------------------------------------------------
	AHuxleyHUD  (also reached from AHuxleyMultiHUDBase, same vtable slot)
-----------------------------------------------------------------------------*/

// 0x1115F450 [AHuxleyHUD::DrawActorOverlays]  vtable +792 (slot 198) of AHuxleyHUD and AHuxleyMultiHUDBase (inherits it)
//   (IDA: __thiscall(this, a2..a7) = the FVector Viewpoint and the FRotator ViewRotation passed by value, 6 dwords).
//   Skipped while the full map is shown (bViewingFullMap, bit 1 of the dword at +0x474). The view rotation is turned into a
//   direction vector (FRotator::Vector, 0x10A1D7C0) and every actor in PostRenderedActors gets its NativePostRenderFor
//   (vtable +324, slot 81) called with the owning PlayerController and the canvas.
//   Header problem: the exe reads PlayerOwner at +0x1D0 (464) and Canvas at +0x438 (1080); the reference AHUD has them at
//   +0x1CC / +0x414. Names are used here; see NOTES.
void AHuxleyHUD::DrawActorOverlays(FVector Viewpoint, FRotator ViewRotation)
{
	if (!bViewingFullMap)
	{
		const FVector ViewDirection = ViewRotation.Vector();
		for (INT ActorIndex = 0; ActorIndex < PostRenderedActors.Num(); ActorIndex++)
		{
			AActor* PostRenderedActor = PostRenderedActors(ActorIndex);
			if (PostRenderedActor != NULL)
			{
				PostRenderedActor->NativePostRenderFor(PlayerOwner, Canvas, Viewpoint, ViewDirection);
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyMultiHUDBase
-----------------------------------------------------------------------------*/

// 0x1115F4F0 [AHuxleyMultiHUDBase::NativeResetUISceneClientCanvasSize]  vtable +796 (slot 199)
//   The tags call this an event-wrapper: it is the real native virtual with the generated
//   eventCallResetUISceneClientCanvasSize() inlined (FindFunctionChecked(HUXLEYGAME_CallResetUISceneClientCanvasSize) +
//   ProcessEvent through vtable +244). Does nothing in the editor, or when GIsGame is not set.
void AHuxleyMultiHUDBase::NativeResetUISceneClientCanvasSize()
{
	if (!GIsEditor)
	{
		if (GIsGame)
		{
			eventCallResetUISceneClientCanvasSize();
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyPowerPickupFactoryBase  (subclasses inherit it)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x1115F530 [AHuxleyPowerPickupFactoryBase::TickSpecial]  vtable +444 (slot 111) = AActor::TickSpecial(FLOAT)
//   Calls AHuxleyPickupFactory::TickSpecial (0x1115BE20) first, then spins the Spinner component on its yaw, but not on a
//   dedicated server and only while the pickup was rendered within the last 0.2 s. (Spinner is the +0x2FC member; the exe
//   applies the rotation with cvtss2si, i.e. rounded to nearest, hence appRound.)
//   Header problems: exe reads WorldInfo->NetMode at +0x330 and TimeSeconds at +0x2D8; the reference AWorldInfo has
//   them at +0x314 / +0x2BC (a uniform +0x1C shift, so the members are the same).
void AHuxleyPowerPickupFactoryBase::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds);

	if (WorldInfo->NetMode != NM_DedicatedServer && Spinner != NULL
		&& !Spinner->HiddenGame
		&& (WorldInfo->TimeSeconds - LastRenderTime) < 0.2f)
	{
		Spinner->Rotation.Yaw += appRound(YawRotationRate * DeltaSeconds);
		// 0x10BC5360: BeginDeferredUpdateTransform
		Spinner->BeginDeferredUpdateTransform();
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyTimedPowerup
-----------------------------------------------------------------------------*/

// 0x1115F5B0 [AHuxleyTimedPowerup::TickSpecial]  vtable +444 (slot 111) = AActor::TickSpecial(FLOAT)
//   (nullsub_13 first = AActor::TickSpecial.) While it has an Owner and time left it copies the owner's time dilation
//   (the float at +0x60; the reference AActor has CustomTimeDilation at +0x64), counts TimeRemaining down and fires the
//   script event TimeExpired (0x1114C430 = eventTimeExpired, FindFunctionChecked + ProcessEvent) when it reaches 0.
//   Without an owner or time left the dilation goes back to 1.0.
void AHuxleyTimedPowerup::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds);

	if (Owner != NULL && TimeRemaining > 0.0f)
	{
		CustomTimeDilation = Owner->CustomTimeDilation;
		TimeRemaining -= DeltaSeconds;
		if (TimeRemaining <= 0.0f)
		{
			eventTimeExpired();
		}
	}
	else
	{
		CustomTimeDilation = 1.0f;
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyDroppedLunaritePickupBase
-----------------------------------------------------------------------------*/

// 0x1115F780 [AHuxleyDroppedLunaritePickupBase::TickSpecial]  vtable +444 (slot 111) = AActor::TickSpecial(FLOAT)
//   Only when the mesh exists, we are not a dedicated server and the actor is fading out (bFadeOut, bit 1 of +0x1C8):
//   the mesh gets Clamp(LifeSpan, 0, 1) through the component setter at 0x10C6D240 (the fade value, member guess), then,
//   if the actor was rendered within 0.2 s, the mesh spins on its yaw like the other pickups (cvtss2si rounding).
void AHuxleyDroppedLunaritePickupBase::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds);

	if (DroppedMesh != NULL && WorldInfo->NetMode != NM_DedicatedServer && bFadeOut)
	{
		HxPrimitiveComponent_SetFloat10C(DroppedMesh, NULL, Clamp(LifeSpan, 0.0f, 1.0f));
		if ((WorldInfo->TimeSeconds - LastRenderTime) < 0.2f)
		{
			DroppedMesh->Rotation.Yaw += appRound(YawRotationRate * DeltaSeconds);
			DroppedMesh->BeginDeferredUpdateTransform();
		}
	}
}

/*-----------------------------------------------------------------------------
	FMeshKey
-----------------------------------------------------------------------------*/

// 0x11160C40 [FMeshKey::FMeshKey]  NOW EMITTED INLINE BY THE MAKE HEADER (without the F_Custom_ defaults below; the script struct defaults supply those). Kept as a helper holding the exe behaviour:
//   default values inlined first). Tribe and Sex are NOT initialised by it. The 14 bytes written by the strcpy of
//   "dddddddddddddd" at +38 are CustomData bytes 6..19 (Nose1 .. EyeBrow3) = 100, the terminating NUL is byEyeBrow4.
//   Called from UHuxleyPlayerMeshDepot::execQueryPlayerMesh (0x11173810) and one more function (huxleygame.c line 50362).
static void RecompInitMeshKeyDefaults(FMeshKey& Key)
{
	Key.CustomData.byHair = 0;
	Key.CustomData.byColor = 0;
	Key.CustomData.bySkin = 0;
	Key.CustomData.byEye1 = 100;
	Key.CustomData.byEye2 = 100;
	Key.CustomData.byEye3 = 0;
	Key.CustomData.byNose1 = 100;
	Key.CustomData.byNose2 = 100;
	Key.CustomData.byNose3 = 100;
	Key.CustomData.byNose4 = 100;
	Key.CustomData.byMouth1 = 100;
	Key.CustomData.byMouth2 = 100;
	Key.CustomData.byMouth3 = 100;
	Key.CustomData.byJaws1 = 100;
	Key.CustomData.byJaws2 = 100;
	Key.CustomData.byFace1 = 100;
	Key.CustomData.byFace2 = 100;
	Key.CustomData.byEyeBrow1 = 100;
	Key.CustomData.byEyeBrow2 = 100;
	Key.CustomData.byEyeBrow3 = 100;
	Key.CustomData.byEyeBrow4 = 0;
	Key.CustomData.byMakeUp = 0;
	Key.CustomData.byPersonality = 0;
	Key.CustomData.byPersonalityX = 0;
	Key.CustomData.byPersonalityY = 0;
	for (INT i = 0; i < ARRAY_COUNT(Key.Parts); ++i)
	{
		Key.Parts[i] = NULL;
	}
}

#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleyPlayerWrapper
-----------------------------------------------------------------------------*/

// UHuxleyPlayerWrapper::GIsBuffValid has no function of its own in the exe: the compiler inlined it into the thunk below
// (0x11160830). Rule: the buff has a positive ID, a non-zero level and an expiration date that is not negative.
UBOOL UHuxleyPlayerWrapper::GIsBuffValid(FPersonalBuff InBuff)
{
	return InBuff.nID > 0 && InBuff.byLevel != 0 && InBuff.nExpirationDate >= 0;
}

// UHuxleyPlayerWrapper::GCanBeCumulated is inlined into its thunk as well (0x111609F0): the old buff must allow
// cumulating (byCanBeCumulated) and both buffs must have the same ID.
UBOOL UHuxleyPlayerWrapper::GCanBeCumulated(FPersonalBuff InOldBuff, FPersonalBuff InNewBuff)
{
	return InOldBuff.nID == InNewBuff.nID && InOldBuff.byCanBeCumulated != 0;
}

// 0x11160830 [UHuxleyPlayerWrapper::execGIsBuffValid]  (GIsBuffValid inlined)
//   The FPersonalBuff parameter is initialised to the struct default before the Step: nID 0, byLevel 1 (the exe stores
//   0, 0x01000000, 0 on the stack).
// 0x111608D0 [UHuxleyPlayerWrapper::execGCanBeReplaced]  -> 0x1115EA00 (HuxleyGame_11.cpp)
// 0x111609F0 [UHuxleyPlayerWrapper::execGCanBeCumulated]  (GCanBeCumulated inlined)
/*-----------------------------------------------------------------------------
	AHuxleyMMOAnotherPlayer
-----------------------------------------------------------------------------*/

// 0x11160AC0 [AHuxleyMMOAnotherPlayer::execPathBlocked]  -> 0x1115F040 (HuxleyGame_11.cpp)
//   (IDA shows __thiscall(this, Stack, Result); this is the object, not a lost value.)
// 0x11160B30 [AHuxleyMMOAnotherPlayer::execPathSetSpeed]  -> 0x1115F110 (HuxleyGame_11.cpp)
/*-----------------------------------------------------------------------------
	UHuxleySeqAct_FieldSelect
-----------------------------------------------------------------------------*/

// 0x11160CB0 [UHuxleySeqAct_FieldSelect::execLevelLoadByName]  -> 0x11256560
//   The 28-byte FFieldProperty is read straight into the stack frame and passed by value (7 dwords) to LevelLoadByName.