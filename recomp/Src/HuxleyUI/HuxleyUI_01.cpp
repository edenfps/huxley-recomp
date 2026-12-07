// HuxleyUI_01.cpp - huxleyui.cpp reconstruction, slice 01 (idx 1-69, 0x111DD6E0 - 0x111E0890, huxleyui.c lines 1-1804).
// 25 functions are real source; the other 44 are generated (IMPLEMENT_CLASS pieces) and only listed in HuxleyUI_01.NOTES.md.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// ---------------------------------------------------------------------------------------------------------------------
// 3240 engine pieces the reference headers lack (thiscall in the exe -> __fastcall free function here, never linked)
// ---------------------------------------------------------------------------------------------------------------------
// 3240-only engine code (C:\HuxleyEngine3240\Src\Engine\Src\Port3240_ui.cpp)
extern void  Port3240_UIComp_DrawString_SetScrollPosition(UUIComp_DrawString* This, FLOAT Percent);	// 0x10D4DD10
extern FLOAT Port3240_UIString_GetLineHeight(UUIString* This);	// 0x10E89A70
extern FName UIKEY_AltClicked;		// 0x123DC270: key alias that follows UIKEY_Clicked (0x123DC268) in the engine's key table; right mouse button. Name is a guess.

// UGameUISceneClient members that exist in the exe but not in the generated layout (see NOTES section 3)
#define HXUI_PENDING_ACTIVE_CONTROL(Client)	(*(UUIScreenObject**)((BYTE*)(Client) + 0x16C))		// layout 0x164 + 8
// UUIScrollbar's marker members are private in the reference header; offsets are the exe's (they match the generated layout: NudgePercent 0x4D8, MarkerPosPercent 0x4DC, MarkerSizePercent 0x4E0)
#define HXUI_SB_NUDGE(Sb)		(*(FLOAT*)((BYTE*)(Sb) + 0x4D8))
#define HXUI_SB_MARKERSIZE(Sb)	(*(FLOAT*)((BYTE*)(Sb) + 0x4E0))
#define HXUI_CURSOR_SNAPSHOT(Client)		(*(FIntPoint*)((BYTE*)(Client) + 0x170))			// two ints written by UpdateMousePosition

/*-----------------------------------------------------------------------------
	UHuxleyUIStructDataProvider
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DD6E0  (non-virtual) address of the struct this provider wraps: either an element of a struct array held in OwnerObject
// (StructProperty's outer is the UArrayProperty) or a plain struct member of OwnerObject.
BYTE* UHuxleyUIStructDataProvider::GetStructAddress()
{
	if (OwnerObject == NULL)
	{
		return NULL;
	}

	UProperty* StructProp = (UProperty*)StructProperty;
	UField* SuperField = Cast<UField>(StructProp->GetOuter());
	check(SuperField);		// ".\Src\HuxleyUI.cpp" line 968

	UArrayProperty* ArrayProp = Cast<UArrayProperty>(SuperField);
	if (ArrayProp != NULL)
	{
		check(ArrayProp->GetOuter()->IsA(UStruct::StaticClass()));	// line 975
		// the array header sits at ArrayProp->Offset inside OwnerObject; its first dword is the element data pointer
		BYTE* Data = *(BYTE**)((BYTE*)OwnerObject + ArrayProp->Offset);
		return Data + StructProp->ElementSize * StructArrayIndex;
	}

	check(SuperField->IsA(UStruct::StaticClass()));					// line 983
	return (BYTE*)OwnerObject + StructProp->Offset + StructArrayIndex * StructProp->ElementSize;
}
#endif

// 0x111DD8C0  IUIListElementProvider::GetElementCount (secondary vtable thunk: interface at +0x6C, SubProviders = interface+0x20)
// The element count of a field is the highest ArrayIndex registered for it plus one.
INT UHuxleyUIStructDataProvider::GetElementCount(FName FieldName)
{
	INT Highest = -1;
	for (INT Index = 0; Index < SubProviders.Num(); Index++)
	{
		if (SubProviders(Index).PropertyName == FieldName && SubProviders(Index).ArrayIndex > Highest)
		{
			Highest = SubProviders(Index).ArrayIndex;
		}
	}
	return Highest + 1;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIGenericDataStore / UHuxleySettingsDataStore (shared)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DDD30  vtable +304 (slot 76), also the slot of UHuxleySettingsDataStore (inherited): the first registered provider.
// Slot name is a guess (UDK calls the analogous UIDataStore virtual GetDefaultDataProvider).
UUIDataProvider* UHuxleyUIGenericDataStore::GetDefaultDataProvider()
{
	if (DataProviders.Num() <= 0)
	{
		return NULL;
	}
	return DataProviders(0).DataProvider;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIComp_ListPresenterWidgets
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DE170  (non-virtual) the owning list's MaxVisibleItems (+0x47C of UUIList); the component's Outer is the list.
INT UHuxleyUIComp_ListPresenterWidgets::GetOwnerMaxVisibleItems()
{
	return ((UUIList*)GetOuter())->MaxVisibleItems;
}

// 0x111DE180  vtable +384 (slot 96). Only the upper bound is checked (a negative index reads out of bounds in the exe).
UUIContainer* UHuxleyUIComp_ListPresenterWidgets::GetElementContainer(INT Index)
{
	if (Index < Elements.Num())
	{
		return Elements(Index);
	}
	return NULL;
}
#endif

/*-----------------------------------------------------------------------------
	UUIEventButton
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DE460  vtable +536 (slot 134) UUIScreenObject::ProcessInputKey. Same shape as UUIButton::ProcessInputKey, minus the
// repeat sound and the list-play hack, plus the alternate (right) click: it fires AltClicked on release and then feeds the
// event to the parent as a ShowContextMenu alias.
UBOOL UUIEventButton::ProcessInputKey(const FSubscribedInputEventParameters& EventParms)
{
	if (EventParms.InputAliasName == UIKEY_Clicked)
	{
		switch (EventParms.EventType)
		{
		case IE_Pressed:
		case IE_DoubleClick:
		{
			const UBOOL bIsDoubleClickPress = (EventParms.EventType == IE_DoubleClick);

			if (DELEGATE_IS_SET(OnPressed))
			{
				delegateOnPressed(this, EventParms.PlayerIndex);
			}
			if (bIsDoubleClickPress && DELEGATE_IS_SET(OnDoubleClick))
			{
				delegateOnDoubleClick(this, EventParms.PlayerIndex);
			}

			ActivateStateByClass(UUIState_Pressed::StaticClass(), EventParms.PlayerIndex);
			if (bIsDoubleClickPress)
			{
				ActivateEventByClass(EventParms.PlayerIndex, UUIEvent_OnDoubleClick::StaticClass(), this);
			}
			return TRUE;
		}
		case IE_Repeat:
			if (DELEGATE_IS_SET(OnPressRepeat))
			{
				delegateOnPressRepeat(this, EventParms.PlayerIndex);
			}
			return TRUE;

		case IE_Released:
			if (DELEGATE_IS_SET(OnPressRelease))
			{
				delegateOnPressRelease(this, EventParms.PlayerIndex);
			}

			if (IsPressed(EventParms.PlayerIndex))
			{
				PlayUISound(ClickedCue, EventParms.PlayerIndex);

				FVector2D MousePos(0, 0);
				if (!IsCursorInputKey(EventParms.InputKeyName) || !GetCursorPosition(MousePos, GetScene()) || ContainsPoint(MousePos))
				{
					if (!DELEGATE_IS_SET(OnClicked) || !delegateOnClicked(this, EventParms.PlayerIndex))
					{
						ActivateEventByClass(EventParms.PlayerIndex, UUIEvent_OnClick::StaticClass(), this);
					}
				}

				DeactivateStateByClass(UUIState_Pressed::StaticClass(), EventParms.PlayerIndex);
			}

			bDragging = FALSE;		// exe: +0x4CC bit 0 (header says +0x4D4)
			return TRUE;
		}
	}
	else if (EventParms.InputAliasName == UIKEY_AltClicked)
	{
		if (EventParms.EventType == IE_Released)
		{
			PlayUISound(ClickedCue, EventParms.PlayerIndex);
			eventAltClicked();
		}

		FSubscribedInputEventParameters AsContextMenu(EventParms);
		AsContextMenu.InputAliasName = UIKEY_ShowContextMenu;
		if (Super::ProcessInputKey(AsContextMenu))
		{
			return TRUE;
		}
	}

	return Super::ProcessInputKey(EventParms);
}

// 0x111DE710  vtable +540 (slot 135) UUIScreenObject::ProcessInputAxis: starts a drag as soon as the cursor leaves the button.
UBOOL UUIEventButton::ProcessInputAxis(const FSubscribedInputEventParameters& EventParms)
{
	if (!bDragging)		// exe: +0x4CC bit 0
	{
		UGameUISceneClient* SceneClient = GetSceneClient();		// no NULL check in the exe
		FVector2D MousePos((FLOAT)SceneClient->MousePosition.X, (FLOAT)SceneClient->MousePosition.Y);
		if (!ContainsPoint(MousePos))
		{
			bDragging = TRUE;
			eventDragBegin();
		}
	}
	return Super::ProcessInputAxis(EventParms);
}
#endif

// 0x111DE7A0  IUIDataStoreSubscriber::SetDataStoreBinding (secondary vtable slot 1, interface at +0x46C).
// The markup string lives at +0x480 (interface +0x14); the header has no member there (it falls into UUIButton's UnknownData_46C).
void UUIEventButton::SetDataStoreBinding(const FString& MarkupText, INT BindingIndex)
{
	FString& CurrentMarkup = *(FString*)((BYTE*)this + 0x480);
	if (appStricmp(*MarkupText, *CurrentMarkup) != 0)
	{
		Modify();
		CurrentMarkup = MarkupText;
	}
	RefreshSubscriberValue(BindingIndex);
}

// 0x111E8130  IUIDataStoreSubscriber::GetDataStoreBinding (secondary vtable slot 2). Returns a copy of the markup string at
// +0x480 whatever the binding index is.
FString UUIEventButton::GetDataStoreBinding(INT BindingIndex) const
{
	return *(const FString*)((const BYTE*)this + 0x480);
}

// 0x111DE810  vtable +708 (slot 177): switches the background image's colour override bit (bit 0 of the dword at +0xD8 of the
// component, inside StyleCustomization) and refreshes the component.
void UUIEventButton::EnableDrawColor(UBOOL bEnable)
{
	DWORD& OverrideBits = *(DWORD*)((BYTE*)BackgroundImageComponent + 216);
	OverrideBits ^= (((DWORD)bEnable & 0xFF) ^ OverrideBits) & 1;
	BackgroundImageComponent->RefreshAppliedStyleData();	// 0x10D51C10
}

/*-----------------------------------------------------------------------------
	UHuxleyGameUISceneClient
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DE9A0  (non-virtual, called by the tooltip renderer 0x11207250) draws the 9-piece tooltip background around the
// rectangle in Parameters (DrawX/Y/XL/YL), then lets the string draw itself with the same parameters.
// 64BIT: texture resource pointer.
static void HxUI_DrawToolTipPiece(FCanvas* Canvas, const FImageInfo& Info, FLOAT X, FLOAT Y, FLOAT SizeX, FLOAT SizeY)
{
	if (Info.Texture != NULL)
	{
		const FLOAT Width = Info.Texture->GetSurfaceWidth();
		const FLOAT Height = Info.Texture->GetSurfaceHeight();
		DrawTile(Canvas, X, Y, SizeX, SizeY,
			Info.Coordinates.U / Width, Info.Coordinates.V / Height, Info.Coordinates.UL / Width, Info.Coordinates.VL / Height,
			FLinearColor(1.f, 1.f, 1.f, 1.f), Info.Texture->Resource, 1);
	}
}

void UHuxleyGameUISceneClient::RenderToolTipBackground(FCanvas* Canvas, FRenderParameters& Parameters, UUIString* ToolTipString)
{
	const FLOAT Margin = (FLOAT)ToolTipBGCornerMargin;
	const FLOAT OuterX = Parameters.DrawX - Margin;			// left edge incl. border
	const FLOAT OuterY = Parameters.DrawY - Margin;
	const FLOAT OuterW = Parameters.DrawXL + 2 * Margin;
	const FLOAT OuterH = Parameters.DrawYL + 2 * Margin;
	const FLOAT InnerX = Margin + OuterX;
	const FLOAT RightX = OuterX + OuterW - Margin;
	const FLOAT InnerY = Margin + OuterY;
	const FLOAT BottomY = OuterY + OuterH - Margin;
	const FLOAT InnerW = OuterW - 2 * Margin;
	const FLOAT InnerH = OuterH - 2 * Margin;

	HxUI_DrawToolTipPiece(Canvas, ToolTipBackground_UL, OuterX, OuterY, Margin, Margin);
	HxUI_DrawToolTipPiece(Canvas, ToolTipBackground_T,  InnerX, OuterY, InnerW, Margin);
	HxUI_DrawToolTipPiece(Canvas, ToolTipBackground_UR, RightX, OuterY, Margin, Margin);
	HxUI_DrawToolTipPiece(Canvas, ToolTipBackground_L,  OuterX, InnerY, Margin, InnerH);
	HxUI_DrawToolTipPiece(Canvas, ToolTipBackground_C,  InnerX, InnerY, InnerW, InnerH);
	HxUI_DrawToolTipPiece(Canvas, ToolTipBackground_R,  RightX, InnerY, Margin, InnerH);
	HxUI_DrawToolTipPiece(Canvas, ToolTipBackground_LL, OuterX, BottomY, Margin, Margin);
	HxUI_DrawToolTipPiece(Canvas, ToolTipBackground_B,  InnerX, BottomY, InnerW, Margin);
	HxUI_DrawToolTipPiece(Canvas, ToolTipBackground_LR, RightX, BottomY, Margin, Margin);

	ToolTipString->Render_String(Canvas, Parameters);		// 0x10E8AE10
}

// LUNARITE: uniform UI scale (v2) - one factor from the window height instead of a per-axis stretch, so windows above 1920x1200 on
// one axis (21:9 most of all) no longer distort: s = H / CanvasHeight(H), canvas W/s x H/s; MaxCanvasWidth no longer does anything.
// CanvasHeight clamps H to MaxCanvasHeight, divides by UI Size / 100 (profile setting 504; ignored outside 50..200, so 0 = not
// loaded gives the v1 result), then floors at MinCanvasHeight - the cave's one clamp subroutine. It also remembers the scene client,
// which the UI Size slider asks to lay the scenes out again (HuxleyGap_18.cpp). (live patch: tools/patches/ui_uniform_scale.py v2,
// CLAMP_SUB 0x126882C7, globals 0x12483FF8 / 0x12483FFC)
UHuxleyGameUISceneClient* GHxLunariteSceneClient = NULL;		// G_SCENE 0x12483FFC

static INT HxLunariteCanvasHeight(UHuxleyGameUISceneClient* Client, INT WindowHeight)
{
	GHxLunariteSceneClient = Client;
	INT CanvasHeight = WindowHeight;
	if (CanvasHeight > Client->MaxCanvasHeight)						// signed compares, as the cave (+0x284 / +0x280)
	{
		CanvasHeight = Client->MaxCanvasHeight;
	}
	const INT UISize = GPort3240LunariteUISize;
	if ((UINT)(UISize - 50) <= 150)
	{
		CanvasHeight = CanvasHeight * 100 / UISize;					// integer imul/idiv
	}
	if (CanvasHeight < Client->MinCanvasHeight)
	{
		CanvasHeight = Client->MinCanvasHeight;
	}
	return CanvasHeight;
}

// LUNARITE: the cave's helper: s = H / CanvasHeight(H) for the render viewport, 1 when the viewport has no height (the scene client
// is not remembered then; also used by the resize handler, HuxleyGap_VtFix.cpp). (live patch: tools/patches/ui_uniform_scale.py HELPER_HEAD/HELPER_TAIL, cave 0x12688250)
DOUBLE HxLunariteUIScale(UHuxleyGameUISceneClient* Client)
{
	const INT WindowHeight = (INT)Client->RenderViewport->GetSizeY();
	if (WindowHeight <= 0)
	{
		return 1.0;
	}
	return (DOUBLE)WindowHeight / (DOUBLE)HxLunariteCanvasHeight(Client, WindowHeight);
}

// 0x111DF3A0  (non-virtual) scale that fits the real viewport into [Min,Max]CanvasWidth/Height. Comparisons use the
// unsigned value of the limits, the divisions the signed one (as the exe does).
FVector2D UHuxleyGameUISceneClient::GetCanvasScale()
{
	if (Port3240_IsLunarite())
	{
		// LUNARITE: uniform UI scale, X = Y = s. (live patch: tools/patches/ui_uniform_scale.py, retail site 0x111DF3A0 jmp -> cave)
		const FLOAT Scale = (FLOAT)HxLunariteUIScale(this);
		return FVector2D(Scale, Scale);
	}
	FLOAT ScaleX = 1.f;
	FLOAT ScaleY = 1.f;
	const DOUBLE Width  = (FLOAT)(UINT)RenderViewport->GetSizeX();
	const DOUBLE Height = (FLOAT)(UINT)RenderViewport->GetSizeY();

	if ((DOUBLE)(UINT)MinCanvasWidth > Width)
		ScaleX = (FLOAT)(Width / (DOUBLE)MinCanvasWidth);
	if (Width > (DOUBLE)(UINT)MaxCanvasWidth)
		ScaleX = (FLOAT)(Width / (DOUBLE)MaxCanvasWidth);
	if ((DOUBLE)(UINT)MinCanvasHeight > Height)
		ScaleY = (FLOAT)(Height / (DOUBLE)MinCanvasHeight);
	if (Height > (DOUBLE)(UINT)MaxCanvasHeight)
		ScaleY = (FLOAT)(Height / (DOUBLE)MaxCanvasHeight);

	return FVector2D(ScaleX, ScaleY);
}

// 0x111DF4E0  (non-virtual, used by 0x111FE420) the reciprocal construction of GetCanvasScale.
FVector2D UHuxleyGameUISceneClient::GetInverseCanvasScale()
{
	if (Port3240_IsLunarite())
	{
		// LUNARITE: uniform UI scale, X = Y = 1/s. (live patch: tools/patches/ui_uniform_scale.py, retail site 0x111DF4E0 jmp -> cave)
		const FLOAT InverseScale = (FLOAT)(1.0 / HxLunariteUIScale(this));
		return FVector2D(InverseScale, InverseScale);
	}
	FLOAT ScaleX = 1.f;
	FLOAT ScaleY = 1.f;
	const DOUBLE Width  = (FLOAT)(UINT)RenderViewport->GetSizeX();
	const DOUBLE Height = (FLOAT)(UINT)RenderViewport->GetSizeY();

	if ((DOUBLE)(UINT)MinCanvasWidth > Width)
		ScaleX = (FLOAT)((DOUBLE)MinCanvasWidth / Width);
	if (Width > (DOUBLE)(UINT)MaxCanvasWidth)
		ScaleX = (FLOAT)((DOUBLE)MaxCanvasWidth / Width);
	if ((DOUBLE)(UINT)MinCanvasHeight > Height)
		ScaleY = (FLOAT)((DOUBLE)MinCanvasHeight / Height);
	if (Height > (DOUBLE)(UINT)MaxCanvasHeight)
		ScaleY = (FLOAT)((DOUBLE)MaxCanvasHeight / Height);

	return FVector2D(ScaleX, ScaleY);
}

// 0x111DF620  vtable +344 (slot 86) UUISceneClient::RenderScenes: everything is drawn through a canvas scale transform.
void UHuxleyGameUISceneClient::RenderScenes(FCanvas* Canvas)
{
	const FVector2D Scale = GetCanvasScale();

	FMatrix ScaleMatrix;
	appMemzero(&ScaleMatrix, sizeof(ScaleMatrix));
	ScaleMatrix.M[0][0] = Scale.X;
	ScaleMatrix.M[1][1] = Scale.Y;
	ScaleMatrix.M[2][2] = 1.f;
	ScaleMatrix.M[3][3] = 1.f;

	// PORT3240: retail 0x111DF6B8 pushes the scale with FCanvas::PushAbsoluteTransform (0x10CB30D0: Transform * TransformStack(0))
	Canvas->PushAbsoluteTransform(ScaleMatrix);
	Super::RenderScenes(Canvas);
	Canvas->PopTransform();
}

// 0x111DF6E0  vtable +328 (slot 82) UUISceneClient::InputAxis: while an object is being dragged, tell the old and the new
// control under the cursor about the drag entering / leaving.
UBOOL UHuxleyGameUISceneClient::InputAxis(INT ControllerId, FName Key, FLOAT Delta, FLOAT DeltaTime, UBOOL bGamepad)
{
	if (DraggingObject != NULL)
	{
		UUIScreenObject* NewTarget = HXUI_PENDING_ACTIVE_CONTROL(this);
		if (NewTarget != OldDragTarget)
		{
			bDragCursorSet = FALSE;
			DragCursorImage = NULL;
#if RECOMP_ENGINE_3240
			// UIScreenObject.DragLeft/DragEntered(Source, Data) and UIObject.DragLeftFrom/DragEnteredInto(Target, Data)
			if (OldDragTarget != NULL)
			{
				OldDragTarget->eventDragLeft(DraggingObject, DragData);
			}
			DraggingObject->eventDragLeftFrom(OldDragTarget, DragData);
			if (NewTarget != NULL)
			{
				NewTarget->eventDragEntered(DraggingObject, DragData);
			}
			DraggingObject->eventDragEnteredInto(NewTarget, DragData);
#endif
		}
		OldDragTarget = NewTarget;
	}
	return Super::InputAxis(ControllerId, Key, Delta, DeltaTime, bGamepad);
}
#endif

// 0x111DF7B0  vtable +432 (slot 108) CancelDragDrop
void UHuxleyGameUISceneClient::CancelDragDrop()
{
	UUIScreenObject* Target = HXUI_PENDING_ACTIVE_CONTROL(this);
	DraggingObject = NULL;
	DragData = NULL;
#if RECOMP_ENGINE_3240
	if (Target != NULL)
	{
		Target->eventDragLeft(NULL, NULL);
	}
#endif
	OldDragTarget = NULL;
}

#if RECOMP_PENDING_DECLS
// 0x111DF7E0  vtable +316 (slot 79) UUISceneClient::GetViewportSize (slot name by behaviour): clamp to the canvas limits.
UBOOL UHuxleyGameUISceneClient::GetViewportSize(const UUIScene* Scene, FVector2D& out_ViewportSize)
{
	UBOOL bResult = Super::GetViewportSize(Scene, out_ViewportSize);
	if (Port3240_IsLunarite())
	{
		// LUNARITE: uniform UI scale - the canvas is CanvasHeight(H) high and as wide as the window's aspect gives (X * C / Y), no
		// per-axis clamp; a size with no height is left as the engine gave it. Engine PixelToScreen/ScreenToPixel go through this
		// virtual (engine a0f241f), so hit-testing stays on the cursor. (live patch: tools/patches/ui_uniform_scale.py, retail site
		// 0x111DF7F4 jmp -> cave, after the real size is read)
		const INT WindowHeight = appTrunc(out_ViewportSize.Y);		// cvttss2si
		if (WindowHeight > 0)
		{
			const INT CanvasHeight = HxLunariteCanvasHeight(this, WindowHeight);
			out_ViewportSize.X = (FLOAT)((DOUBLE)out_ViewportSize.X * (DOUBLE)CanvasHeight / (DOUBLE)out_ViewportSize.Y);
			out_ViewportSize.Y = (FLOAT)CanvasHeight;
		}
		return bResult;
	}
	out_ViewportSize.X = Clamp(out_ViewportSize.X, (FLOAT)MinCanvasWidth, (FLOAT)MaxCanvasWidth);
	out_ViewportSize.Y = Clamp(out_ViewportSize.Y, (FLOAT)MinCanvasHeight, (FLOAT)MaxCanvasHeight);
	return bResult;
}

// 0x111DF8A0  vtable +388 (slot 97) UGameUISceneClient::UpdateMousePosition: reads the real cursor and divides it by the canvas scale.
void UHuxleyGameUISceneClient::UpdateMousePosition()
{
	if (RenderViewport != NULL)
	{
		RenderViewport->GetMousePos(MousePosition);
		if (bRenderCursor)
		{
			HXUI_CURSOR_SNAPSHOT(this) = MousePosition;		// unscaled position, kept for the tooltip placement
		}

		const FVector2D Scale = GetCanvasScale();
		MousePosition.X = (INT)((FLOAT)MousePosition.X / Scale.X);
		MousePosition.Y = (INT)((FLOAT)MousePosition.Y / Scale.Y);

		if (ActiveControl != NULL && ActiveControl->NeedsActiveCursorUpdates())
		{
			FVector2D MousePos((FLOAT)MousePosition.X, (FLOAT)MousePosition.Y);
			if (ActiveControl->ContainsPoint(MousePos))
			{
				ActiveControl->NotifyMouseOver(MousePos);
			}
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIEditBox
-----------------------------------------------------------------------------*/

// 0x111DFAB0  vtable +748 (slot 187): pixel width of Text in the edit box's font.
INT UHuxleyUIEditBox::GetStrWidth(const FString& Text)
{
	FRenderParameters Parameters;		// the exe zero-fills a 17-dword 3240 version with Scaling 1,1 and alignment 3,3 (Default)
	Parameters.DrawFont = StringRenderComponent->ValueString->StringStyleData.DrawFont;
	UUIString::StringSize(Parameters, *Text, NULL);		// 3240 passes a fourth argument (1)
	return (INT)Parameters.DrawXL;
}

// 0x111DFB70  vtable +756 (slot 189): scrollbar moved by PositionChange (a nudge) or sent to an end.
UBOOL UHuxleyUIEditBox::OnScroll(FLOAT PositionChange, UBOOL bPositionMaxed)
{
	if (PositionChange == 0.f)
	{
		return FALSE;
	}

	FLOAT NewPosition;
	if (!bPositionMaxed)
	{
		NewPosition = HXUI_SB_NUDGE(ScrollBar) * PositionChange;
		if (Abs(NewPosition) > HXUI_SB_MARKERSIZE(ScrollBar))
		{
			NewPosition = Clamp(NewPosition, -HXUI_SB_MARKERSIZE(ScrollBar), HXUI_SB_MARKERSIZE(ScrollBar));
		}
		NewPosition += ScrollBar->GetMarkerPosPercent();		// virtual +704 in the exe
	}
	else if (PositionChange >= 0.f)
	{
		NewPosition = 1.f - HXUI_SB_MARKERSIZE(ScrollBar);
	}
	else
	{
		NewPosition = 0.f;
	}

	ScrollBar->SetMarkerPosition(NewPosition);
	Port3240_UIComp_DrawString_SetScrollPosition(StringRenderComponent, NewPosition);
	return TRUE;
}

#if RECOMP_PENDING_DECLS
// 0x111DFC70  (non-virtual, called from slots 134 and 136) re-lays out the text and moves the scrollbar marker so the caret stays visible.
// FUIStringNode in 3240 differs from the 2007 header: the node's Y position is the float at +0x24.
void UHuxleyUIEditBox::UpdateScrollBar()
{
	for (INT Face = 0; Face < 4; Face++)
	{
		StringRenderComponent->ResolveFacePosition((EUIWidgetFace)Face);
	}

	UUIComp_DrawStringEditbox* Comp = StringRenderComponent;
	if (Comp->CaretNode != NULL && !(*(DWORD*)((BYTE*)ScrollBar + 0x64) & 1)	/* bHidden, private in the reference header */)
	{
		FLOAT FirstLineY = 0.f;
		UUIString* String = Comp->ValueString;
		for (INT NodeIndex = 0; NodeIndex < String->Nodes.Num(); NodeIndex++)
		{
			FUIStringNode* Node = String->Nodes(NodeIndex);
			if (Node->IsTextNode() && !Node->IsFormattingParent())
			{
				FirstLineY = Node->Position.Y;	// exe node +0x24 (our FUIStringNode matches: Position at +0x20)
				break;
			}
		}

		String = Comp->ValueString;
		FLOAT CaretPosition = (Comp->CaretNode->Position.Y - FirstLineY) / String->StringExtent.Y;
		const FLOAT VisibleFraction = Port3240_UIString_GetLineHeight(String) * String->StringStyleData.TextScale.Y / String->StringExtent.Y;

		if (ScrollBar->GetMarkerPosPercent() > CaretPosition)
		{
			ScrollBar->SetMarkerPosition(CaretPosition);
			Port3240_UIComp_DrawString_SetScrollPosition(Comp, CaretPosition);
		}
		else if (CaretPosition + VisibleFraction > HXUI_SB_MARKERSIZE(ScrollBar) + ScrollBar->GetMarkerPosPercent())
		{
			const FLOAT Overshoot = CaretPosition + VisibleFraction - HXUI_SB_MARKERSIZE(ScrollBar);
			CaretPosition = (Overshoot < 0.f) ? 0.f : Overshoot;
			ScrollBar->SetMarkerPosition(CaretPosition);
			Port3240_UIComp_DrawString_SetScrollPosition(Comp, CaretPosition);
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIQuestState
-----------------------------------------------------------------------------*/

// 0x111DFF40  IUIDataStoreSubscriber::SetDataStoreBinding (secondary vtable slot 1, interface at +0x450)
void UHuxleyUIQuestState::SetDataStoreBinding(const FString& MarkupText, INT BindingIndex)
{
	if (appStricmp(*MarkupText, *DataSource.MarkupString) != 0)
	{
		Modify();
		DataSource.MarkupString = MarkupText;
	}
	RefreshSubscriberValue(BindingIndex);
}

/*-----------------------------------------------------------------------------
	UHuxleyUIDynamicFieldProvider
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E0110  vtable +380 (slot 95, new; also UHuxleyControlSettingsDataProvider). Fields of an array share one name: returns the
// index (in the runtime fields in game, the persistent ones in the editor) of the ArrayIndex-th field called FieldName, or -1.
// Name is a guess.
INT UHuxleyUIDynamicFieldProvider::FindArrayElementFieldIndex(FName FieldName, INT ArrayIndex)
{
	INT Wanted = ArrayIndex;
	if (ArrayIndex == -1)
	{
		Wanted = 0;
	}

	TArray<FUIProviderScriptFieldValue>& Fields = GIsGame ? RuntimeDataFields : PersistentDataFields;
	INT Seen = 0;
	for (INT FieldIndex = 0; FieldIndex < Fields.Num(); FieldIndex++)
	{
		if (Fields(FieldIndex).PropertyTag == FieldName)
		{
			if (Seen == Wanted)
			{
				return FieldIndex;
			}
			Seen++;
		}
	}
	return -1;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIImage
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E02E0  IUIDataStoreSubscriber::SetDataStoreBinding (secondary vtable slot 1, interface at +0x44C). Binding index 1 is the
// coordinate source; any other index is the base image's.
void UHuxleyUIImage::SetDataStoreBinding(const FString& MarkupText, INT BindingIndex)
{
	if (BindingIndex == 1)
	{
		if (appStricmp(*MarkupText, *CoordinateDataSource.MarkupString) != 0)
		{
			Modify();
			CoordinateDataSource.MarkupString = MarkupText;
			RefreshSubscriberValue(1);
		}
	}
	else
	{
		UUIImage::SetDataStoreBinding(MarkupText, BindingIndex);
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUITabButton
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E0730  vtable +536 (slot 134) UUIScreenObject::ProcessInputKey. Resolves the alias itself instead of reading
// InputAliasName, and unlike UUIToggleButton never toggles: press activates the pressed state, release (over the button) clicks.
UBOOL UHuxleyUITabButton::ProcessInputKey(const FSubscribedInputEventParameters& EventParms)
{
	FName Alias;
	if (!TranslateKey(EventParms, Alias) || Alias != UIKEY_Clicked)
	{
		return Super::ProcessInputKey(EventParms);
	}

	if (EventParms.EventType == IE_Pressed)
	{
		ActivateStateByClass(UUIState_Pressed::StaticClass(), EventParms.PlayerIndex);
		return TRUE;
	}
	if (EventParms.EventType != IE_Released)
	{
		return Super::ProcessInputKey(EventParms);
	}

	UGameUISceneClient* SceneClient = GetSceneClient();		// no NULL check in the exe
	FVector2D MousePos((FLOAT)SceneClient->MousePosition.X, (FLOAT)SceneClient->MousePosition.Y);
	if (!IsCursorInputKey(EventParms.InputKeyName) || ContainsPoint(MousePos))
	{
		PlayUISound(ClickedCue, EventParms.PlayerIndex);
		ActivateEventByClass(EventParms.PlayerIndex, UUIEvent_OnClick::StaticClass(), this);
		eventClicked();
	}
	DeactivateStateByClass(UUIState_Pressed::StaticClass(), EventParms.PlayerIndex);
	return TRUE;
}

// 0x111E0850  vtable +632 (slot 158) UUIObject::Render_Widget: in the editor a selected tab keeps its group's visibility up to date.
// The TabGroup test reads +0x4E0 (header: +0x4E8, see NOTES).
void UHuxleyUITabButton::Render_Widget(FCanvas* Canvas)
{
	if (GIsEditor && IsSelected() && TabGroup != NULL)
	{
		eventUpdateTabGroupsVisibility();
	}
	Super::Render_Widget(Canvas);
}
#endif
