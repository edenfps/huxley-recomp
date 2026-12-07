// HuxleyMisc_03.cpp - huxleymisc.cpp reconstruction, slice 03 (functions idx 102-204 of huxleymisc.tags.tsv,
// 0x11229E10 - 0x1124C7E0, huxleymisc.c lines 4214-7679). See HuxleyMisc_03.NOTES.md for the 103-function table.
//
// The slice is nearly all generated code: 103 functions, 10 of them real source and written below, the other 93 are
// IMPLEMENT_CLASS pieces (GetPrivateStaticClass, InitializePrivateStaticClass, InternalConstructor, HasParentClassChanged),
// inline ctors / dtors / deleting dtors, a Cast<> template, and the MSVC std::vector<> helpers of a 44-byte element type
// (all only listed in the NOTES). The 10 real functions, by original source file:
//   huxleypawn.cpp                                   AHuxleyPawn::ShouldTrace / IgnoreBlockingBy, AHuxleyCharacter::TickSpecial
//   huxleymonsteraggrocomponent.cpp                  the aggro radius component's UpdateBounds, SetTranslation, a scene proxy method
//   uhuxleyuicomp_drawstringeditboxmultiline.cpp     UHuxleyUIEditBoxMultiline::GetCaretIndexAtCursor / NotifySubmitText and two
//                                                    unreferenced caret-offset helpers of UHuxleyUIComp_DrawStringEditboxMultiline
// The unnamed virtuals and helper methods are declared in HuxleyMisc_03.decls, so the definitions that need them sit inside
// RECOMP_PENDING_DECLS. Engine routines the 490 reference headers do not match are called through the __fastcall free externs
// (ecx = this, edx unused) used by the HuxleyUI slices; nothing is linked.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	huxleypawn.cpp
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11234970 [AHuxleyPawn vtable +412, slot 103 = AActor::ShouldTrace; inherited by every AHuxleyPawn subclass]   retn 0xC
//   A dead (health <= 0) pawn that is a rigid body and does not block actors can only be hit by a trace that asks for
//   blocking actors (TRACE_Blocking 0x40) when the tracing actor is not itself a Huxley pawn. Everything else is APawn's
//   rule (0x10B69970: TraceFlags & TRACE_Pawns, or a stationary pawn with TRACE_Others).
//   The condition in the exe is "A || B || C || !D || E", with A = bBlockActors (+0x80 bit 21), B = Physics != PHYS_RigidBody (+0x64),
//   C = Health > 0 (+0x2B4), D = Cast<AHuxleyPawn>(SourceActor) (0x112343F0), E = !(TraceFlags & 0x40); only then is Super asked.
UBOOL AHuxleyPawn::ShouldTrace(UPrimitiveComponent* Primitive, AActor* SourceActor, DWORD TraceFlags)
{
	return (bBlockActors
		|| Physics != PHYS_RigidBody
		|| Health > 0
		|| !Cast<AHuxleyPawn>(SourceActor)
		|| (TraceFlags & TRACE_Blocking) == 0)
		&& Super::ShouldTrace(Primitive, SourceActor, TraceFlags);		// 0x10B69970
}

// 0x112349D0 [AHuxleyPawn vtable +344, slot 86 = AActor::IgnoreBlockingBy; inherited by every AHuxleyPawn subclass]   retn 4
//   The dead rigid-body pawn above does not block another Huxley pawn. Otherwise APawn's rule (0x10B14820); the exe tests
//   the Super result and returns the literal 1 for any nonzero value, which is kept.
UBOOL AHuxleyPawn::IgnoreBlockingBy(const AActor* Other) const
{
	if (!bBlockActors && Physics == PHYS_RigidBody && Health <= 0 && Cast<AHuxleyPawn>(const_cast<AActor*>(Other)))
	{
		return TRUE;
	}
	const UBOOL bIgnore = Super::IgnoreBlockingBy(Other);		// 0x10B14820
	if (bIgnore)
	{
		return TRUE;
	}
	return bIgnore;
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyCharacter
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11234A20 [AHuxleyCharacter vtable +444, slot 111 = AActor::TickSpecial]   retn 4
//   Per-tick body/aim bookkeeping of every character (the Multi/Enemy/Hybrid/MMO characters inherit it):
//   1. AHuxleyPawn::TickSpecial (0x11231B10).
//   2. Foot placement (bEnableFootPlacement) only while the mesh is at its highest LOD (PredictedLODLevel == 0).
//   3. The script event CanSlideDownLedges() decides whether to run the slide-down update (0x1122FD10).
//   4. AimOffsetPct (+0x778, X = yaw, Y = pitch, both in turns of 16384 = 90 degrees) is the angle between the pawn's facing
//      and the controller's aim (a drone controller aims at its enemy's location instead), normalized to -32768..32767.
//      With no controller the replicated values (Aim_X_forRep / Aim_Y_forRep, +0x9C4/+0x9C8) are used as they are.
//      While the body yaw changes by more than 10 units since the last tick the X value is decayed by DeltaSeconds toward the
//      turn direction and clamped to +-1; while it hardly changes X decays toward 0.
//   LastBodyRotation (+0x9CC) always ends up as the current yaw.
void AHuxleyCharacter::TickSpecial(FLOAT DeltaSeconds)
{
	AHuxleyPawn::TickSpecial(DeltaSeconds);		// 0x11231B10

	if (bEnableFootPlacement && Mesh->PredictedLODLevel == 0)		// bit 0x40 of +0x688; Mesh = APawn +0x358, PredictedLODLevel = +0x298
	{
		UpdateFootPlacement(DeltaSeconds);		// 0x112330B0
		UpdateFootAimNode(DeltaSeconds);		// 0x1122D710
	}

	if (eventCanSlideDownLedges())		// the exe tests the result as a float local initialised to 0.0f, i.e. any nonzero bit pattern
	{
		UpdateSlideDown(DeltaSeconds);	// 0x1122FD10
	}

	const INT CurrentYaw = Rotation.Yaw;		// +0xFC
	if (Controller == NULL)
	{
		AimOffsetPct.X = Aim_X_forRep;
		AimOffsetPct.Y = Aim_Y_forRep;
		LastBodyRotation = CurrentYaw;
		return;
	}

	AHuxleyPawn* ControllerPawn = Cast<AHuxleyPawn>(Controller->Pawn);		// 0x111BE440; Controller +0x1C4 = Pawn
	if (ControllerPawn == NULL || ControllerPawn->bFreeView)				// bit 21 of +0x3B4
	{
		LastBodyRotation = CurrentYaw;
		return;
	}

	FRotator TargetRotation;
	if (Controller->IsA(AHuxleyAI_Drone::StaticClass()) && Controller->Enemy != NULL)		// 0x109069F0, Enemy = AController +0x2A0
	{
		const FVector ToEnemy = Controller->Enemy->Location - Location;
		TargetRotation = ToEnemy.Rotation();		// 0x10A19BE0
	}
	else
	{
		TargetRotation = Controller->Rotation;		// +0xF8
	}

	const FRotator Delta(TargetRotation.Pitch - Rotation.Pitch, TargetRotation.Yaw - Rotation.Yaw, TargetRotation.Roll - Rotation.Roll);
	const FRotator Normalized = Delta.Normalize();		// 0x109F2950 (and 0xFFFF / sign-fold on each component)
	AimOffsetPct.X = (FLOAT)((DOUBLE)Normalized.Yaw * 0.00006103515625);		// / 16384
	const FLOAT PitchPct = (FLOAT)((DOUBLE)Normalized.Pitch * 0.00006103515625);
	AimOffsetPct.Y = PitchPct;

	const INT YawChange = LastBodyRotation - CurrentYaw;
	if (Abs(YawChange) <= 10)
	{
		if (AimOffsetPct.X != 0.f)
		{
			if (AimOffsetPct.X > 0.f)
			{
				AimOffsetPct.X -= DeltaSeconds;
				if (AimOffsetPct.X < 0.f)
				{
					AimOffsetPct.X = 0.f;
				}
			}
			else
			{
				AimOffsetPct.X += DeltaSeconds;
				if (AimOffsetPct.X > 0.f)
				{
					AimOffsetPct.X = 0.f;
				}
			}
		}
	}
	else if (YawChange >= 0)
	{
		AimOffsetPct.X -= DeltaSeconds;
		if (AimOffsetPct.X < -1.f)
		{
			AimOffsetPct.X = -1.f;
		}
	}
	else
	{
		AimOffsetPct.X += DeltaSeconds;
		if (AimOffsetPct.X > 1.f)
		{
			AimOffsetPct.X = 1.f;
		}
	}

	Aim_X_forRep = AimOffsetPct.X;
	LastBodyRotation = CurrentYaw;
	Aim_Y_forRep = PitchPct;
}
#endif

/*-----------------------------------------------------------------------------
	huxleymonsteraggrocomponent.cpp
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1124A650 [UDrawHuxleyMonsterAggroRadiusComponent vtable +352, slot 88 = UPrimitiveComponent::UpdateBounds]
//   Identical to UDrawSphereComponent::UpdateBounds: a sphere of SphereRadius (+0x1D0) at the origin, transformed by
//   LocalToWorld (+0x70) into Bounds (+0xCC, 28 bytes). TransformBy is 0x10B03150.
void UDrawHuxleyMonsterAggroRadiusComponent::UpdateBounds()
{
	Bounds = FBoxSphereBounds(FVector(0, 0, 0), FVector(SphereRadius), SphereRadius).TransformBy(LocalToWorld);
}
#endif

// 0x1124A6F0 [UHuxleyMonsterAggroComponent::SetTranslation]  vtable +336 (slot 84)   native function SetTranslation(vector NewTranslation)
//   Stores the translation (+0x78) with the component detached from the scene: FComponentReattachContext (ctor 0x10AA30A0)
//   whose destructor was inlined (IsValidComponent +308, detach if attached +292, restore Scene +0x50 / Owner +0x54, attach +284).
void UHuxleyMonsterAggroComponent::SetTranslation(FVector NewTranslation)
{
	FComponentReattachContext ReattachContext(this);
	Translation = NewTranslation;
}

// 0x1124A770 [FDrawMonsterAggroAreaSceneProxy, vtable 0x11FD8044 slot 18 (+0x48), name is a GUESS: GetMemoryFootprint]
//   The proxy is a class local to UDrawHuxleyMonsterAggroRadiusComponent::CreateSceneProxy (RTTI name
//   ??_7FDrawMonsterAggroAreaSceneProxy@?1??CreateSceneProxy@UDrawHuxleyMonsterAggroRadiusComponent@@UAEPAVFPrimitiveSceneProxy@@XZ@6B@).
//   Returns 176 + 4 * (the INT at +0x88): the fixed size of the proxy plus 4 bytes per entry of a per-side array. The other
//   members and methods of the proxy are in functions outside this slice, so it is a free function on the raw object here.
DWORD HxDrawMonsterAggroAreaSceneProxy_GetMemoryFootprint(const void* Proxy)
{
	// exe: 4 * the INT at proxy +0x88 = Owners.ArrayMax * 4 = Owners.GetAllocatedSize() (our proxy base lays Owners out differently, so ask it)
	return ((const FPrimitiveSceneProxy*)Proxy)->GetAllocatedSize() + 176;		// 64BIT: sizeof the proxy is a 32-bit constant
}

/*-----------------------------------------------------------------------------
	uhuxleyuicomp_drawstringeditboxmultiline.cpp
-----------------------------------------------------------------------------*/

// UI engine routines called by this file (3240 versions; the 490 reference signatures differ). __fastcall(ecx, edx_unused, ...)
// stands in for __thiscall on a free declaration.
extern FString* __fastcall HxEditComp_GetDisplayString(UUIComp_DrawStringEditbox* Comp, void* Edx, FString* Out);				// 0x10D53D70 (hidden return; name from the 490 reference, UserText or the password asterisks)
extern UBOOL    __fastcall HxEditComp_SetCaretPosition(UUIComp_DrawStringEditbox* Comp, void* Edx, INT NewCaretPosition, UBOOL bExtendSelection);	// 0x10D5AE80

// 3240-only engine code (C:\HuxleyEngine3240\Src\Engine\Src\Port3240_r3.cpp)
extern FVector Port3240_UIObject_ProjectCursor(const UUIScreenObject* Widget, const FVector2D& ScreenPoint);	// 0x10D17E70 (pixel -> point on the widget's plane)
extern void    Port3240_UIString_StringSize(FRenderParameters& Parameters, const TCHAR* Text, const TCHAR* EOL, UBOOL bNoTrailingSpacing);	// 0x10E887F0
extern void    Port3240_UIString_ClipString(FRenderParameters& Parameters, const TCHAR* Text, FString& OutClipped, BYTE ClipAlignment, INT bSpacingBetweenOnly, INT bAllowPartialCharacter);	// 0x10E88A70

// 0x10D4DC80: the clip mode of the component's final style (CLIP_Normal when the style cannot be resolved)
static BYTE HxStringComp_GetClipMode(UUIComp_DrawString* Comp)
{
	FUICombinedStyleData Style;		// 0x10E95DA0
	return Comp->GetFinalStringStyle(Style) ? Style.TextClipMode : 0;
}

// the exe reads these offsets of the 3240 FUICombinedStyleData directly
typedef char HxCheckStylePadding[offsetof(FUICombinedStyleData, TextPadding) == 0x20 ? 1 : -1];
typedef char HxCheckStyleFont[offsetof(FUICombinedStyleData, DrawFont) == 0x30 ? 1 : -1];
typedef char HxCheckStyleAlign[offsetof(FUICombinedStyleData, TextAlignment) == 0x4C ? 1 : -1];
typedef char HxCheckStyleAutoScale[offsetof(FUICombinedStyleData, TextAutoScaling) + offsetof(FTextAutoScaleValue, AutoScaleMode) == 0x74 ? 1 : -1];
typedef char HxCheckStyleScale[offsetof(FUICombinedStyleData, TextScale) == 0x78 ? 1 : -1];
typedef char HxCheckStyleSpacing[offsetof(FUICombinedStyleData, TextSpacingAdjust) == 0x80 ? 1 : -1];
typedef char HxCheckRenderParams[sizeof(FRenderParameters) == 0x44 ? 1 : -1];

// Calls virtual +296 (slot 74) of the string component: (FLOAT* Origin[2], FLOAT* Extent[2]), arrays of pointers to
// the {Left, Top} and {Width, Height} floats; the engine clamps the text region by the component's ClampRegion with them.
// PORT3240: retail 0x10D52890 is engine UUIComp_DrawString::CalculateBoundingRegion (vtable slot 74, as in retail), so the exe's
// virtual call is a plain virtual call again (the local transcription of the engine body is gone).
#define HX_STRINGCOMP_APPLYCLAMPREGION(Comp, Origin, Extent) (Comp)->CalculateBoundingRegion((Origin), (Extent))

#if RECOMP_PENDING_DECLS
// 0x1124B5E0 [UHuxleyUIEditBoxMultiline vtable +704, slot 176 = UHuxleyUIEditBox::GetCaretIndexAtCursor (name from HuxleyUI_04, confirmed by the body)]   retn 4
//   Mouse picking: the character index in the text under the mouse cursor, or -1 when the widget is not active, has no
//   string component, or the cursor position is unavailable. The cursor X (in the widget's rotated space) is used as the right
//   limit of a ClipString of the visible text (starting at FirstCharacterPosition), so the answer is the number of characters
//   that still fit left of the cursor plus FirstCharacterPosition. The left/right/top/bottom auto-size paddings and the style's
//   own padding (scaled by the font factor) shrink the text region first; Y is not used.
INT UHuxleyUIEditBoxMultiline::CalculateCaretPositionFromCursorLocation(INT PlayerIndex) const
{
	return const_cast<UHuxleyUIEditBoxMultiline*>(this)->GetCaretIndexAtCursorImpl(PlayerIndex);
}

INT UHuxleyUIEditBoxMultiline::GetCaretIndexAtCursorImpl(INT PlayerIndex)
{
	FVector2D CursorPosition(0, 0);
	if (StringRenderComponent == NULL)
	{
		return -1;
	}
	if (!IsActive(PlayerIndex, NULL))		// 0x10CF0260 (the state test between IsFocused 0x10CF0220 and IsPressed 0x10CF02A0)
	{
		return -1;
	}
	if (!UUIRoot::GetCursorPosition(CursorPosition, GetScene()))		// 0x10CE9DA0; GetScene = vtable +380
	{
		return -1;
	}

	const FVector CursorInWidget = Port3240_UIObject_ProjectCursor(this, CursorPosition);		// 0x10D17E70

	FLOAT Left = RenderBounds[UIFACE_Left];		// +0x224
	FLOAT Top = RenderBounds[UIFACE_Top];		// +0x228
	FLOAT Width = RenderBounds[UIFACE_Right] - Left;		// +0x22C
	FLOAT Height = RenderBounds[UIFACE_Bottom] - Top;		// +0x230

	FUICombinedStyleData AppliedStyleData;		// 0x10E95DA0
	verify(StringRenderComponent->GetFinalStringStyle(AppliedStyleData));		// UHuxleyUIComp_DrawStringEditbox.cpp:151 (0x10D4D920)
	check(AppliedStyleData.DrawFont);					// :152

	FLOAT FontScale = 1.0f;
	if (AppliedStyleData.TextAutoScaling.AutoScaleMode == UIAUTOSCALE_ResolutionBased)
	{
		FontScale = GetAspectRatioAutoScaleFactor(AppliedStyleData.DrawFont);		// 0x10CF75F0
	}
	const FLOAT StylePaddingX = AppliedStyleData.TextPadding[UIORIENT_Horizontal] * FontScale;
	const FLOAT StylePaddingY = FontScale * AppliedStyleData.TextPadding[UIORIENT_Vertical];

	// AutoSizeParameters[0] = +0x9C (horizontal), [1] = +0xB8 (vertical): FUIAutoSizeData::GetPaddingValue (0x10C33300)
	UUIComp_DrawString* StringComp = StringRenderComponent;
	const FLOAT PaddingLeft = StylePaddingX + StringComp->AutoSizeParameters[UIORIENT_Horizontal].GetPaddingValue(UIAUTOSIZEREGION_Minimum, UIORIENT_Horizontal, UIEXTENTEVAL_Pixels, Owner);
	const FLOAT PaddingRight = StylePaddingX + StringComp->AutoSizeParameters[UIORIENT_Horizontal].GetPaddingValue(UIAUTOSIZEREGION_Maximum, UIORIENT_Horizontal, UIEXTENTEVAL_Pixels, Owner);
	const FLOAT PaddingTop = StylePaddingY + StringComp->AutoSizeParameters[UIORIENT_Vertical].GetPaddingValue(UIAUTOSIZEREGION_Minimum, UIORIENT_Vertical, UIEXTENTEVAL_Pixels, Owner);
	const FLOAT PaddingBottom = StylePaddingY + StringComp->AutoSizeParameters[UIORIENT_Vertical].GetPaddingValue(UIAUTOSIZEREGION_Maximum, UIORIENT_Vertical, UIEXTENTEVAL_Pixels, Owner);

	FLOAT* Origin[2] = { &Left, &Top };
	FLOAT* Extent[2] = { &Width, &Height };
	HX_STRINGCOMP_APPLYCLAMPREGION(StringComp, Origin, Extent);		// vtable +296

	Left += PaddingLeft;
	Top += PaddingTop;
	Width -= PaddingLeft + PaddingRight;
	Height -= PaddingTop + PaddingBottom;

	const FLOAT Right = Width + Left;
	const FLOAT ClipRight = (Right < CursorInWidget.X) ? Right : CursorInWidget.X;

	FRenderParameters Parameters;
	Parameters.DrawX = Left;
	Parameters.DrawY = Top;
	Parameters.DrawXL = ClipRight;			// an absolute edge, like the reference's RenderBounds right
	Parameters.DrawYL = Height + Top;		// absolute bottom edge
	Parameters.Scaling.X = AppliedStyleData.TextScale.X * FontScale;
	Parameters.Scaling.Y = FontScale * AppliedStyleData.TextScale.Y;
	Parameters.DrawFont = AppliedStyleData.DrawFont;
	Parameters.TextAlignment[UIORIENT_Horizontal] = AppliedStyleData.TextAlignment[UIORIENT_Horizontal];
	Parameters.TextAlignment[UIORIENT_Vertical] = AppliedStyleData.TextAlignment[UIORIENT_Vertical];
	Parameters.SpacingAdjust = AppliedStyleData.TextSpacingAdjust;
	Parameters.ViewportHeight = GetViewportHeight();		// 0x10CEA710

	FString DisplayString;
	HxEditComp_GetDisplayString(StringRenderComponent, NULL, &DisplayString);		// 0x10D53D70
	FString VisibleText = DisplayString.Mid(StringRenderComponent->FirstCharacterPosition);		// 0x10903120, count MAXINT (0x7FFFFFFF)
	FString ClippedText;
	Port3240_UIString_ClipString(Parameters, *VisibleText, ClippedText, UIALIGN_Left, 1, 1);		// 0x10E88A70, ClipAlignment 0 = left
	return ClippedText.Len() + StringRenderComponent->FirstCharacterPosition;
}

// 0x1124BB20 [UHuxleyUIEditBoxMultiline vtable +724, slot 181 = UHuxleyUIEditBox::NotifySubmitText (0x111F08A0 is the Super)]   retn 4
//   Enter in a wrapping (CLIP_Wrap = 3) edit box does not submit: it inserts a line feed (character 10) at the caret and moves
//   the caret behind it. Any other clip mode submits like the single-line edit box. Note the exe passes 0 (not PlayerIndex) to
//   SetValue, and reads the caret before the value is replaced.
void UHuxleyUIEditBoxMultiline::NotifySubmitText(INT PlayerIndex)
{
	if (HxStringComp_GetClipMode(StringRenderComponent) == CLIP_Wrap)		// 0x10D4DC80
	{
		FString CurrentValue = GetValue(TRUE);		// 0x10D05980
		const INT CaretPosition = StringRenderComponent->StringCaret.CaretPosition;		// +0x1C0
		if (CaretPosition == CurrentValue.Len())
		{
			FString NewValue = CurrentValue;
			NewValue += TEXT("\n");		// 0x10CBBED0 appends one TCHAR (10)
			SetValue(NewValue, 0, FALSE);		// 0x10CEC5F0
		}
		else
		{
			FString Head = CurrentValue.Left(CaretPosition);
			FString Tail = CurrentValue.Right(CurrentValue.Len() - CaretPosition);		// 0x109030C0
			FString HeadAndBreak = Head;
			HeadAndBreak += TEXT("\n");
			FString NewValue = HeadAndBreak + Tail;		// 0x1090B5D0 (FString + FString)
			SetValue(NewValue, 0, FALSE);
		}
		HxEditComp_SetCaretPosition(StringRenderComponent, NULL, CaretPosition + 1, FALSE);		// 0x10D5AE80
	}
	else
	{
		Super::NotifySubmitText(PlayerIndex);		// 0x111F08A0
	}
}

// 0x1124BCB0 [UHuxleyUIComp_DrawStringEditboxMultiline, non-virtual, NO callers in the exe; name is a guess]
//   The same as CalculateCaretOffset below but returns the measured width AND height of the text from the first visible
//   character up to the caret (Parameters.DrawXL / DrawYL after StringSize). Parameters is the 3240 FRenderParameters by value.
FVector2D UHuxleyUIComp_DrawStringEditboxMultiline::CalculateCaretExtent(FRenderParameters Parameters) const
{
	INT StartPosition = Clamp(FirstCharacterPosition, 0, UserText.Len());		// +0x1F4, UserText +0x1A0
	INT EndPosition = Clamp(StringCaret.CaretPosition, StartPosition, UserText.Len());		// caret +0x1C0
	FString DisplayString;
	HxEditComp_GetDisplayString((UUIComp_DrawStringEditbox*)this, NULL, &DisplayString);		// 0x10D53D70
	FString VisibleString = DisplayString.Mid(StartPosition, EndPosition - StartPosition);
	Port3240_UIString_StringSize(Parameters, *VisibleString, NULL, 1);		// 0x10E887F0
	return FVector2D(Parameters.DrawXL, Parameters.DrawYL);
}

// 0x1124BDB0 [UHuxleyUIComp_DrawStringEditboxMultiline, non-virtual, NO callers in the exe]
//   Line for line UUIComp_DrawStringEditbox::CalculateCaretOffset of the reference engine: the width of the text between the
//   first visible character and the caret. A second copy of the engine function compiled into this file (its callers, if any,
//   were optimised out or it is an unused inline of a Huxley header).
FLOAT UHuxleyUIComp_DrawStringEditboxMultiline::CalculateCaretOffset(FRenderParameters Parameters) const
{
	INT StartPosition = Clamp(FirstCharacterPosition, 0, UserText.Len());
	INT EndPosition = Clamp(StringCaret.CaretPosition, StartPosition, UserText.Len());
	FString DisplayString;
	HxEditComp_GetDisplayString((UUIComp_DrawStringEditbox*)this, NULL, &DisplayString);		// 0x10D53D70
	FString VisibleString = DisplayString.Mid(StartPosition, EndPosition - StartPosition);
	Port3240_UIString_StringSize(Parameters, *VisibleString, NULL, 1);		// 0x10E887F0
	return Parameters.DrawXL;
}
#endif
