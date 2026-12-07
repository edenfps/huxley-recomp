// HuxleyUI_02.cpp - huxleyui.cpp reconstruction, slice 02 (idx 70-138, 0x111E09A0 - 0x111E35B0, 69 functions).
// 18 hand-written functions below; the other 51 are generated (IMPLEMENT_CLASS pieces, one trivial stub) and are only
// listed in HuxleyUI_02.NOTES.md.
//
// Engine members are named after the reference headers; where the exe reads a member at a different offset than
// recomp\Inc says, the comment gives "exe +0x... (Inc +0x...)" and NOTES section 3 has the evidence.
#include "RecompEngine.h"
#include "CanvasScene.h"	// FCanvasScene (UHuxleyUIMeshWidget::MeshCanvasScene)
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"

/*-----------------------------------------------------------------------------
	Engine routines and globals this slice calls that the reference headers do not have in this form.
	All 0xADDR are exe addresses (thiscall unless noted); names are descriptive.
-----------------------------------------------------------------------------*/

// UIKEY_QuickTransaction: Huxley-added UI action key name, created next to UIKEY_Clicked/AltClicked by 0x10C42EA0
// 3240-only engine code (Port3240_ui.cpp in the private engine tree)
extern void Port3240_UIComp_DrawString_SetScrollPosition(UUIComp_DrawString* Component, FLOAT PositionPercent);	// 0x10D4DD10
extern FName UIKEY_QuickTransaction;	// 0x123DC278 (Index) / 0x123DC27C (Number)

// 0x10CE9D00: GEngine->(+0x264)->(+100)->(+128); the object whose ints at +84/+88 are the cursor position.
// Returns NULL without a game viewport; the callers dereference it unchecked (flagged in NOTES).
extern BYTE* HxEngine_GetCursorSource();

// 0x10CFDD10: UUIObject::SetDataStoreBinding for the widget-owned bindings (index 100 = ToolTip, 101 = ContextMenuData);
// called non-virtually from the interface thunk of classes that only handle indices below 100.

// 0x10CB8820 (cdecl): DrawString, 3240 signature (the reference one has no spacing/viewport arguments); Port3240_r3.cpp in the private engine tree.
extern INT Port3240_DrawString(FCanvas* Canvas, FLOAT StartX, FLOAT StartY, const TCHAR* Text, UFont* Font,
	const FLinearColor& Color, FLOAT XScale, FLOAT YScale, FLOAT HorizSpacingAdjust, FLOAT* ViewportHeight);

// 0x10E95DC0: FUICombinedStyleData(3240)::operator= (field-wise copy of the 0x8C-byte struct, thiscall on Dest)

// 0x10D4BD10: UUIComp_DrawImage::GetImageStyle(FUICombinedStyleData& out) in 3240 (fills a copy; the reference returns a const ref)

// 0x10D4DD10: UUIComp_DrawString: re-applies the scrollbar position (percent) to the string clip region

// 0x10D57530: UUIComp_DrawString::Render_String(FCanvas*)

// 0x10BC13E0: UActorComponent detach-and-clear: if the attached bit (+0x58 & 1) is set calls vtable +292 (Detach),
// then zeroes the two scene/owner pointers at +0x50/+0x54. Returns 0.

// UUIScrollbar's NudgePercent (+0x4D8) / MarkerSizePercent (+0x4E0) are private in the reference header
#define HX_SCROLLBAR_FLOAT(Scrollbar, Offset) (*(FLOAT*)((BYTE*)(Scrollbar) + (Offset)))

// UUIScrollbar: vtable +704 (slot 176, first virtual after UUIObject's 176) returns the marker position in percent
typedef FLOAT (__thiscall *FHxScrollbarGetFloat)(UUIScrollbar*);

/*-----------------------------------------------------------------------------
	UHuxleyUIComboBox   (0x111E09F0)
	IUIDataStoreSubscriber thunk: the exe's `this` is the subobject at +0x46C (hence `this - 283` for the UObject).
	Binding 0 = CaptionDataSource, 1 = ComboDataSource, anything above 1 goes to UUIEventButton with the index shifted by 2.
-----------------------------------------------------------------------------*/

// 0x111E09F0
void UHuxleyUIComboBox::SetDataStoreBinding(const FString& MarkupText, INT BindingIndex)
{
	if (BindingIndex > 0)
	{
		if (BindingIndex == 1)
		{
			// exe +0xBC from the subobject = object +0x528 (Inc: ComboDataSource +0x524 + 0xC = +0x530)
			if (ComboDataSource.MarkupString != MarkupText)	// FString !=, case-insensitive (0x1095FCB0)
			{
				Modify();	// vtable +24
				ComboDataSource.MarkupString = MarkupText;	// 0x10918B00
			}
			RefreshSubscriberValue(1);	// subscriber interface vtable +12
		}
		else
		{
			UUIEventButton::SetDataStoreBinding(MarkupText, BindingIndex - 2);	// 0x111DE7A0
		}
	}
	else
	{
		// exe +0x88 from the subobject = object +0x4F4 (Inc: CaptionDataSource +0x4F0 + 0xC = +0x4FC)
		if (CaptionDataSource.MarkupString != MarkupText)
		{
			Modify();
			CaptionDataSource.MarkupString = MarkupText;
		}
		RefreshSubscriberValue(BindingIndex);
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyUIItemSlotButton   (0x111E0EA0, 0x111E1010)
	Members are 8 bytes lower in the exe than in recomp\Inc (see NOTES): bHighlighted bits at +0x4EC (Inc +0x4F4),
	HighlightImageComponent +0x504 (Inc +0x50C), OnQuickTransaction delegate +0x55C (Inc +0x564).
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E0EA0  slot 134 (+536)
UBOOL UHuxleyUIItemSlotButton::ProcessInputKey(const FSubscribedInputEventParameters& EventParms)
{
	if (EventParms.InputAliasName == UIKEY_Clicked)
	{
		if (EventParms.EventType == IE_Released && bShowInfoWithClick)	// exe: this+1260 & 2
		{
			// !IsCursorInputKey(...) || cursor inside the widget
			FVector2D MousePos;
			UBOOL bAccept = !UUIRoot::IsCursorInputKey(EventParms.InputKeyName);	// 0x10CEF330 -> 0x10CE9D30
			if (!bAccept)
			{
				BYTE* CursorSource = HxEngine_GetCursorSource();	// no NULL check in the exe
				MousePos.X = (FLOAT)*(INT*)(CursorSource + 84);
				MousePos.Y = (FLOAT)*(INT*)(CursorSource + 88);
				bAccept = ContainsPoint(MousePos);	// vtable +500
			}
			if (bAccept)
			{
				PlayUISound(ClickedCue, EventParms.PlayerIndex);	// 0x10CEAB90: only if GEngine->GameViewport->..(+100)
				ActivateEventByClass(EventParms.PlayerIndex, UUIEvent_OnClick::StaticClass(), this, 0, 0, 0);	// 0x10CFCDF0
				eventClicked();	// 0x111DBCA0
				DeactivateStateByClass(UUIState_Pressed::StaticClass(), EventParms.PlayerIndex, NULL);	// 0x10CEFD40
				return TRUE;
			}
		}
	}
	else if (EventParms.InputAliasName == UIKEY_QuickTransaction)
	{
		if (EventParms.EventType == IE_Pressed)
		{
			ActivateStateByClass(UUIState_Pressed::StaticClass(), EventParms.PlayerIndex, NULL);	// 0x10CEFBC0
			return TRUE;
		}
		if (EventParms.EventType == IE_Released)
		{
			PlayUISound(ClickedCue, EventParms.PlayerIndex);
			if (DELEGATE_IS_SET(OnQuickTransaction))	// 0x10B00B10 on the delegate at +0x55C
			{
				delegateOnQuickTransaction(this, EventParms.PlayerIndex);	// 0x111DBDD0
			}
			DeactivateStateByClass(UUIState_Pressed::StaticClass(), EventParms.PlayerIndex, NULL);
			return TRUE;
		}
	}
	// the exe returns 1 for any non-zero result and the result itself (0) otherwise
	UBOOL bResult = UUIEventButton::ProcessInputKey(EventParms);	// 0x111DE460
	if (bResult)
	{
		return TRUE;
	}
	return bResult;
}


// 0x111E1010  slot 158 (+632)
void UHuxleyUIItemSlotButton::Render_Widget(FCanvas* Canvas)
{
	Super::Render_Widget(Canvas);	// 0x10CF1C90 (UUIButton::Render_Widget)

	if (bHighlighted	// exe: this+1260 & 1
		|| HasActiveStateOfClass(UUIState_Focused::StaticClass(), 0, NULL)	// 0x111E1057: class global 0x123DC108 = UIState_Focused (GetPrivateStaticClass 0x10C3F110)
		)
	{
		// RenderBounds at +0x224 (matches Inc)
		FRenderParameters Parameters(RenderBounds[UIFACE_Left], RenderBounds[UIFACE_Top],
			RenderBounds[UIFACE_Right] - RenderBounds[UIFACE_Left], RenderBounds[UIFACE_Bottom] - RenderBounds[UIFACE_Top]);
		HighlightImageComponent->RenderComponent(Canvas, Parameters);	// vtable +280, no NULL check
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIMeshWidget   (0x111E17E0)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E17E0  slot 195 (+780), new virtual; name is a guess (nothing in the script or strings names it)
void UHuxleyUIMeshWidget::ReleaseCanvasScene()
{
	FCanvasScene* Scene = (FCanvasScene*)MeshCanvasScene;	// exe +0x44C
	if (Scene)
	{
		for (INT LightIndex = 0; LightIndex < DefaultLights.Num(); LightIndex++)	// exe +0x4E8 (data) / +0x4EC (num), 16-byte elements
		{
			ULightComponent* LightComponent = DefaultLights(LightIndex).LightComponent;
			if (LightComponent)
			{
				Scene->RemoveLight(LightComponent);	// vtable +16
				LightComponent->ConditionalDetach();	// 0x10BC13E0
			}
		}
		Scene->Release();	// vtable +76
		MeshCanvasScene = NULL;
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUILabel   (0x111E19A0 - 0x111E1B00)
	ScrollBar is at +0x490 and HideScrollBar at +0x494 in the exe (Inc +0x498 / +0x49C).
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E19A0  retail slot 170 (+680) = UUILabel::ResolveFacePosition(EUIWidgetFace) (ours 168). The Super 0x10CEC080 takes the one argument
// the exe passes on; the earlier AnimSetVisibility(UBOOL) reading was wrong (vtable diff 2026-11-24: retail does not override AnimSetVisibility).
void UHuxleyUILabel::ResolveFacePosition(EUIWidgetFace Face)
{
	UUILabel::ResolveFacePosition(Face);	// 0x10CEC080
	if (HideScrollBar)
	{
		ScrollBar->eventSetVisibility(FALSE);	// the parameter is overwritten with 0
	}
}
#endif

// 0x111E1A00  slot 177 (+708)
UBOOL UHuxleyUILabel::OnScroll(FLOAT PositionChange, UBOOL bPositionMaxed)
{
	if (PositionChange == 0.f)
	{
		return FALSE;
	}

	// UUIScrollbar members at +0x4D8 NudgePercent, +0x4E0 MarkerSizePercent (match Inc)
	FLOAT NewPosition;
	if (!bPositionMaxed)
	{
		FLOAT Delta = HX_SCROLLBAR_FLOAT(ScrollBar, 0x4D8) * PositionChange;
		if (fabsf(Delta) > HX_SCROLLBAR_FLOAT(ScrollBar, 0x4E0))
		{
			Delta = Clamp<FLOAT>(Delta, HX_SCROLLBAR_FLOAT(ScrollBar, 0x4E0) * -1.0f, HX_SCROLLBAR_FLOAT(ScrollBar, 0x4E0));	// 0x10957360
		}
		NewPosition = ScrollBar->GetMarkerPosPercent() + Delta;	// exe slot 176 returns MarkerPosPercent (+0x4DC)
	}
	else if (PositionChange >= 0.f)
	{
		NewPosition = 1.f - HX_SCROLLBAR_FLOAT(ScrollBar, 0x4E0);
	}
	else
	{
		NewPosition = 0.f;
	}

	ScrollBar->SetMarkerPosition(NewPosition);	// 0x10CFA880
	Port3240_UIComp_DrawString_SetScrollPosition(StringRenderComponent, NewPosition);	// 0x10D4DD10
	return TRUE;
}

#if RECOMP_PENDING_DECLS
// 0x111E1B00  slot 158 (+632)
void UHuxleyUILabel::Render_Widget(FCanvas* Canvas)
{
	if (LabelBackground)	// exe +0x488
	{
		FRenderParameters Parameters(RenderBounds[UIFACE_Left], RenderBounds[UIFACE_Top],
			RenderBounds[UIFACE_Right] - RenderBounds[UIFACE_Left], RenderBounds[UIFACE_Bottom] - RenderBounds[UIFACE_Top]);
		LabelBackground->RenderComponent(Canvas, Parameters);	// vtable +280
	}
	if (StringRenderComponent)	// exe +0x484
	{
		StringRenderComponent->Render_String(Canvas);	// 0x10D57530
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUILabelPrintText   (0x111E1D60)
	CurrentString is at +0x49C in the exe (Inc +0x4A4).
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E1D60  slot 158 (+632)
void UHuxleyUILabelPrintText::Render_Widget(FCanvas* Canvas)
{
	if (LabelBackground)
	{
		FRenderParameters Parameters(RenderBounds[UIFACE_Left], RenderBounds[UIFACE_Top],
			RenderBounds[UIFACE_Right] - RenderBounds[UIFACE_Left], RenderBounds[UIFACE_Bottom] - RenderBounds[UIFACE_Top]);
		LabelBackground->RenderComponent(Canvas, Parameters);
	}

	// style of the label's string: StringRenderComponent->ValueString (+0x94) -> struct at +0x58; unchecked pointers
	const FUICombinedStyleData StyleData(StringRenderComponent->ValueString->StringStyleData);	// 0x10E95DC0 (StringStyleData = UUIString +0x58)

	// the current text is drawn at the widget's top-left corner (no clipping, no alignment)
	Port3240_DrawString(Canvas, RenderBounds[UIFACE_Left], RenderBounds[UIFACE_Top], *CurrentString, StyleData.DrawFont,
		StyleData.TextColor, StyleData.TextScale.X, StyleData.TextScale.Y, StyleData.TextSpacingAdjust.X, NULL);	// 0x10CB8820
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIProgressBar   (0x111E2900)
	exe offsets: bDrawOverlay +0x4D8, ProgressBarOrientation +0x520, bReverse +0x524, RangeAnimation +0x528 (all match Inc).
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E2900  slot 158 (+632)
void UHuxleyUIProgressBar::Render_Widget(FCanvas* Canvas)
{
	if (RangeAnimation)
	{
		RangeAnimation->Update();	// vtable +292
	}

	FRenderParameters Parameters(RenderBounds[UIFACE_Left], RenderBounds[UIFACE_Top],
		RenderBounds[UIFACE_Right] - RenderBounds[UIFACE_Left], RenderBounds[UIFACE_Bottom] - RenderBounds[UIFACE_Top]);

	if (BackgroundImageComponent)	// +0x450
	{
		BackgroundImageComponent->RenderComponent(Canvas, Parameters);
	}

	if (FillImageComponent)	// +0x454
	{
		FUICombinedStyleData ImageStyle;	// 0x10E95DA0
		FillImageComponent->CustomizeAppliedStyle(ImageStyle);	// 0x10D4BD10 (UUIComp_DrawImage::GetImageStyle in the exe's naming)
		const FTextureCoordinates OriginalCoords = ImageStyle.AtlasCoords;
		FTextureCoordinates Coords = OriginalCoords;

		FLOAT Percent;
		if (RangeAnimation && RangeAnimation->AnimationEndTime > RangeAnimation->AnimationStartTime)
		{
			Percent = RangeAnimation->GetValue(0, TRUE);	// vtable +276
		}
		else
		{
			Percent = GetValue(TRUE);	// 0x10CECAB0
		}
		if (Percent < 0.f)
		{
			Percent = 0.f;
		}
		else if (Percent >= 1.f)
		{
			Percent = 1.f;
		}
		if (bReverse)
		{
			Percent = 1.f - Percent;
		}

		FRenderParameters FillParameters = Parameters;
		if (ProgressBarOrientation == UIORIENT_Horizontal)
		{
			FillParameters.DrawXL = (RenderBounds[UIFACE_Right] - RenderBounds[UIFACE_Left]) * Percent;
			Coords.UL = Percent * Coords.UL;
		}
		else
		{
			// fills from the bottom: the image and the draw rectangle both shrink towards the bottom edge
			FLOAT FillHeight = (RenderBounds[UIFACE_Bottom] - RenderBounds[UIFACE_Top]) * Percent;
			FillParameters.DrawY = Parameters.DrawYL + Parameters.DrawY - FillHeight;
			FillParameters.DrawYL = FillHeight;
			Coords.VL = Percent * Coords.VL;
			Coords.V = OriginalCoords.VL + Coords.V - Coords.VL;
		}
		FillImageComponent->SetCoordinates(Coords);	// 0x10D57310
		FillImageComponent->RenderComponent(Canvas, FillParameters);
		FillImageComponent->SetCoordinates(OriginalCoords);
	}

	if (bDrawOverlay)	// exe +0x4D8 & 1
	{
		if (OverlayImageComponent)	// +0x458
		{
			OverlayImageComponent->RenderComponent(Canvas, Parameters);
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUISpiderChart   (0x111E2D80 - 0x111E3070)
	Values is at +0x464 (data) / +0x468 (num), RangeAnimation at +0x470, both as in recomp\Inc.
	An element is 24 bytes: FUIRangeData (20) + bReverse bit at +0x14.
-----------------------------------------------------------------------------*/

// 0x111E2D80  (UnrealScript: SetValues)
UBOOL UHuxleyUISpiderChart::SetValues(const TArray<FLOAT>& NewValues, UBOOL bPercentageValue)
{
	UBOOL bChanged = FALSE;
	for (INT Corner = 0; Corner < Min(Values.Num(), NewValues.Num()); Corner++)
	{
		FUIRangeData& Range = Values(Corner).RangeData;
		FLOAT OldValue = Range.GetCurrentValue();	// 0x10C32A50 (rounds when bIntRange)
		FLOAT NewValue = NewValues(Corner);
		if (bPercentageValue == 1)	// compared against 1, not truthiness
		{
			FLOAT Percent = NewValue;
			if (Percent < 0.f)
			{
				Percent = 0.f;
			}
			else if (Percent >= 1.f)
			{
				Percent = 1.f;
			}
			NewValue = (Range.MaxValue - Range.MinValue) * Percent + Range.MinValue;
		}
		Range.SetCurrentValue(NewValue, TRUE);	// 0x10C361C0
		if (fabsf(OldValue - Range.GetCurrentValue()) > 0.0001f)
		{
			bChanged |= TRUE;
		}
	}
	if (bChanged)
	{
		PlayAnimation();	// vtable +704
		return bChanged;
	}
	return bChanged;
}

// 0x111E2EC0  (UnrealScript: SetValue)
UBOOL UHuxleyUISpiderChart::SetValue(INT Corner, FLOAT NewValue, UBOOL bPercentageValue)
{
	if (Corner >= 0 && Corner < Values.Num())
	{
		FUIRangeData& Range = Values(Corner).RangeData;
		FLOAT OldValue = Range.GetCurrentValue();
		if (bPercentageValue == 1)
		{
			NewValue = Clamp<FLOAT>(NewValue, 0.f, 1.f) * (Range.MaxValue - Range.MinValue) + Range.MinValue;	// 0x10957360
		}
		Range.SetCurrentValue(NewValue, TRUE);
		if (fabsf(OldValue - Range.GetCurrentValue()) <= 0.0001f)
		{
			return FALSE;
		}
		PlayAnimation();
		return TRUE;
	}
	return FALSE;
}

// 0x111E2FC0  (UnrealScript: GetValue; the exec thunk 0x111563F0 calls this body directly)
FLOAT UHuxleyUISpiderChart::GetValue(INT Corner, UBOOL bPercentageValue) const
{
	if (Corner < 0 || Corner >= Values.Num())
	{
		return 0.f;
	}
	FUIRangeData& Range = const_cast<FUIRangeData&>(Values(Corner).RangeData);
	FLOAT CurrentValue = Range.GetCurrentValue();
	if (bPercentageValue)
	{
		if (Range.MaxValue > Range.MinValue)
		{
			return (CurrentValue - Range.MinValue) / (Range.MaxValue - Range.MinValue);
		}
	}
	return CurrentValue;
}

// 0x111E3040  (UnrealScript: GetReverse; the exec thunk 0x11156540 calls this body directly)
UBOOL UHuxleyUISpiderChart::GetReverse(INT Corner) const
{
	if (Corner < 0 || Corner >= Values.Num())
	{
		return FALSE;
	}
	return Values(Corner).bReverse & 1;
}

#if RECOMP_PENDING_DECLS
// 0x111E3070  not a native; the chart's own getter that follows the range animation while one is running.
// Name is a guess (caller: Render_Widget slot 158 0x111EBDB0).
FLOAT UHuxleyUISpiderChart::GetAnimatedValue(INT Corner, UBOOL bPercentageValue)
{
	FLOAT Result;
	if (RangeAnimation && RangeAnimation->AnimationEndTime > RangeAnimation->AnimationStartTime)
	{
		Result = RangeAnimation->GetValue(Corner, bPercentageValue);	// vtable +276
	}
	else
	{
		Result = GetValue(Corner, bPercentageValue);	// 0x111E2FC0
	}
	if (!bPercentageValue)
	{
		return Result;
	}
	if (Result < 0.f)
	{
		return 0.f;
	}
	if (Result >= 1.f)
	{
		return 1.f;
	}
	return Result;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIIndexImage / UHuxleyUIArrayImage   (0x111E33D0 - 0x111E3530)
	IUIDataStorePublisher subobject at +0x44C; DataSource at +0x450 (its MarkupString at +0x45C), Index at +0x488.
-----------------------------------------------------------------------------*/

// 0x111E33D0  IUIDataStoreSubscriber::SetDataStoreBinding thunk (the exe's `this` is the subobject, UObject = this - 0x44C)
void UHuxleyUIIndexImage::SetDataStoreBinding(const FString& MarkupText, INT BindingIndex)
{
	if (BindingIndex >= 100)
	{
		SetDefaultDataBinding(MarkupText, BindingIndex);	// 0x10CFDD10
		return;
	}
	// any index below 100 writes DataSource
	if (DataSource.MarkupString != MarkupText)	// 0x1095FCB0
	{
		Modify();	// vtable +24
		DataSource.MarkupString = MarkupText;	// 0x10918B00
		RefreshSubscriberValue(BindingIndex);	// subscriber interface vtable +12
	}
}

#if RECOMP_PENDING_DECLS
// 0x111E3440  slot 101 (+404): UUIObject::RequestSceneUpdate (4 flags; the base 0x10CEB700 forwards to GetScene()'s slot 101).
// Shared by UHuxleyUIIndexImage, UHuxleyUIArrayImage and UHuxleyUIBattleFieldLink (same vtable pointer).
void UHuxleyUIIndexImage::RequestSceneUpdate(UBOOL bDockingStackChanged, UBOOL bPositionsChanged, UBOOL bNavLinksOutdated, UBOOL bWidgetStylesChanged)
{
	eventSetValue(Index);	// ProcessEvent(HUXLEYGAME_SetValue, &Index), inlined event wrapper
	UUIObject::RequestSceneUpdate(bDockingStackChanged, bPositionsChanged, bNavLinksOutdated, bWidgetStylesChanged);	// 0x10CEB700
}

// 0x111E34A0  slot 21 (+84)
void UHuxleyUIIndexImage::PostEditChange(FEditPropertyChain& PropertyThatChanged)
{
	if (PropertyThatChanged.Num() > 0)
	{
		// the exe takes GetActiveNode() unchecked, then tests the property pointer
		UProperty* ChangedProperty = PropertyThatChanged.GetActiveNode()->GetValue();	// 0x10A07550
		if (ChangedProperty)
		{
			if (ChangedProperty->GetFName() == FName(TEXT("Index")))
			{
				eventSetValue(Index);	// 0x111DBB50
			}
		}
	}
}

// 0x111E3530  slot 21 (+84)
void UHuxleyUIArrayImage::PostEditChange(FEditPropertyChain& PropertyThatChanged)
{
	if (PropertyThatChanged.Num() > 0)
	{
		UProperty* ChangedProperty = PropertyThatChanged.GetActiveNode()->GetValue();
		if (ChangedProperty)
		{
			if (ChangedProperty->GetFName() == FName(TEXT("CoordinatesTextures")))
			{
				eventSetValue(Index);
			}
		}
	}
	UHuxleyUIIndexImage::PostEditChange(PropertyThatChanged);	// 0x111E34A0
}
#endif
