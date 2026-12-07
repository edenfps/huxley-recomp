// HuxleyUI_05.cpp - huxleyui.cpp reconstruction, slice 05 (functions idx 224-253 of huxleyui.tags.tsv,
// 0x111E8EC0 - 0x111EB740 + body, decomp/huxleyui.c lines 7315-9125). See HuxleyUI_05.NOTES.md.
//
// 30 functions; 29 are source, 1 is generated (UHuxleyUIWidget static class, 0x111E9E50, NOTES only).
// Contents: UHuxleyUIEditBox::ProcessInputChar (the Huxley text editing: selection, clipboard, multi line), four
// interface thunks (GetDataStoreBinding of QuestState / Image / ComboBox), the Graphic / Sound settings providers,
// ComboBox::PostLoad, the Scrollbar dock-link setup, ItemSlotButton::Initialize, the two UIActions, the whole
// UHuxleyUIMeshWidget skeletal-mesh block, LabelPrintText, the Options data store's OptionSets lookup,
// ProfileSettings::GetBindKeyFromCommand and UHuxleyUIRangeAnimation::GetValue / SetValue.
//
// Engine members are used by name where the reference headers have them (the exe offsets differ, the NOTES list the
// disagreements). Where the exe layout of an engine class is known to differ in a way that matters for code
// (UUIComp_DrawStringEditbox, USkeletalMeshComponent), the exe offset is read raw and says so.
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
	Engine / other-slice code called from here (not written in this slice). __fastcall(ecx, edx_unused, ...) stands in for
	__thiscall on a free declaration; nothing here is linked.
-----------------------------------------------------------------------------*/

// UUIComp_DrawStringEditbox (3240): UserText +0x1A0 (FString), StringCaret.CaretPosition +0x1C0, SelectionRegion +0x1C8 / +0x1CC.
struct FHxEditboxComp;	// opaque: the component behind UUIEditBox::StringRenderComponent
// 3240-only engine code (C:\HuxleyEngine3240\Src\Engine\Src\Port3240_ui.cpp)
extern UBOOL Port3240_UIEditbox_SetCaretPosition(UUIComp_DrawStringEditbox* Comp, INT NewCaretPosition, UBOOL bExtendSelection);	// 0x10D5AE80
extern UBOOL Port3240_UIEditbox_SetSelection(UUIComp_DrawStringEditbox* Comp, INT SelStart, INT SelEnd);	// 0x10D4C730 (-1 = leave that end alone)
extern UBOOL Port3240_UIEditbox_GetSelectionRange(UUIComp_DrawStringEditbox* Comp, INT* OutStart, INT* OutEnd);	// 0x10D53DE0 (TRUE = a non-empty selection)

// UIObject / scene helpers used by the tooltip-string creation in ItemSlotButton::Initialize (0x111E8070 does the same for the
// event button; the callee roles are guessed from their bodies).

// UMeshWidget helpers

/*-----------------------------------------------------------------------------
	Local helpers
-----------------------------------------------------------------------------*/

// UUIComp_DrawStringEditbox exe layout (UserText +416, caret position +448, selection +456/+460).
static FORCEINLINE FString& HxEditUserText(FHxEditboxComp* Comp)	{ return *(FString*)((BYTE*)Comp + 0x1A0); }
static FORCEINLINE INT&     HxEditCaretPosition(FHxEditboxComp* Comp)	{ return *(INT*)((BYTE*)Comp + 0x1C0); }
static FORCEINLINE INT HxStrLen(const FString& S)					{ return S.Len(); }

// 64BIT: USkeletalMeshComponent members at their exe offsets (the 3240 layout file puts SkeletalMesh at +0x1E4, the code reads
// +0x1D8 = 472, and the Huxley mesh widget keeps its anim node at +0x1E4 = 484, layout "Animations" +0x1F0).
static FORCEINLINE USkeletalMesh*& HxCompSkeletalMesh(USkeletalMeshComponent* C)	{ return *(USkeletalMesh**)((BYTE*)C + 0x1D8); }
static FORCEINLINE UAnimNode*&     HxCompAnimNode(USkeletalMeshComponent* C)		{ return *(UAnimNode**)((BYTE*)C + 0x1E4); }
static FORCEINLINE INT&            HxCompForcedLodModel(USkeletalMeshComponent* C)	{ return *(INT*)((BYTE*)C + 0x294); }

// FVector holding Roll/Pitch/Yaw in degrees -> FRotator (0x10A1A5B0): *182.04445, Pitch from Y, Yaw from Z, Roll from X.
static FORCEINLINE FRotator HxDegreesToRotator(const FVector& V)
{
	return FRotator((INT)(V.Y * 182.04445f), (INT)(V.Z * 182.04445f), (INT)(V.X * 182.04445f));
}

// UActorComponent::bAttached (+0x58 bit 0 in the exe; protected in the reference headers)
static FORCEINLINE UBOOL HxCompAttached(UActorComponent* C)	{ return (*((BYTE*)C + 88) & 1) != 0; }

// raw call of a vtable slot on an object the 490 headers do not describe (FCanvasScene)
static FORCEINLINE void HxSceneCall(void* Scene, INT ByteOffset, void* Arg)
{
	typedef void (__thiscall *FSlot)(void*, void*);
	(*(FSlot*)(*(BYTE**)Scene + ByteOffset))(Scene, Arg);
}

/*-----------------------------------------------------------------------------
	UHuxleyUIEditBox
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E8EC0  vtable slot 136 +544 of UUIEditBox (UHuxleyUIEditBox, UHuxleyUIChatEditBox, UHuxleyUIEditBoxMultiline share it).
// Huxley's version of UUIEditBox::ProcessInputChar: adds selection handling, Ctrl-A, Ctrl-X, backspace and (multi line) Enter.
// The exe's vtable slot 183 (+732) is UUIEditBox::IsValidCharacter. The edit box state lives in the string render
// component (StringRenderComponent, +0x480): UserText, caret position and selection region.
// QUIRKS kept: Backspace, Enter on a single line, and any unhandled control character return FALSE (the result is
// only set to TRUE on the paths that jump to the common tail); the Ctrl-V length test compares the pasted length minus
// the selection length against the remaining room; with a selection, typing a character ignores MaxCharacters.
UBOOL UHuxleyUIEditBox::ProcessInputChar(INT PlayerIndex, TCHAR Character)
{
	UBOOL bResult = FALSE;
	FHxEditboxComp* Comp = (FHxEditboxComp*)StringRenderComponent;
	if (Comp == NULL)
	{
		return bResult;
	}

	FString& UserText = HxEditUserText(Comp);
	// room left for characters (INT_MAX when MaxCharacters is not positive)
	INT Remaining;
	if (MaxCharacters <= 0)
	{
		Remaining = 0x7FFFFFFF;
	}
	else
	{
		Remaining = MaxCharacters - UserText.Len();
	}

	if (IsValidCharacter(Character))	// vtable +732
	{
		if (!bReadOnly)
		{
			INT SelStart = -1;
			INT SelEnd = -1;
			if (Port3240_UIEditbox_GetSelectionRange((UUIComp_DrawStringEditbox*)(Comp), &SelStart, &SelEnd))
			{
				// replace the selection with the character
				if (SelEnd - SelStart > 0)
				{
					SetValue(UserText.Left(SelStart) + Character + UserText.Mid(SelEnd, 0x7FFFFFFF), PlayerIndex);
				}
				Port3240_UIEditbox_SetCaretPosition((UUIComp_DrawStringEditbox*)(Comp), HxEditCaretPosition(Comp) + 1, FALSE);
			}
			else if (Remaining > 0)
			{
				const INT Caret = HxEditCaretPosition(Comp);
				if (Caret == UserText.Len())
				{
					SetValue(UserText + Character, PlayerIndex);
				}
				else
				{
					SetValue(UserText.Left(Caret) + Character + UserText.Mid(Caret, 0x7FFFFFFF), PlayerIndex);
				}
				Port3240_UIEditbox_SetCaretPosition((UUIComp_DrawStringEditbox*)(Comp), Caret + 1, FALSE);
			}
		}
	}
	else
	{
		switch ((SWORD)Character)
		{
		case 1:		// Ctrl-A: caret to the end, select everything
			Port3240_UIEditbox_SetCaretPosition((UUIComp_DrawStringEditbox*)(Comp), UserText.Len(), FALSE);
			Port3240_UIEditbox_SetSelection((UUIComp_DrawStringEditbox*)(Comp), 0, ((UUIComp_DrawStringEditbox*)(Comp))->GetUserTextLength());
			break;

		case 3:		// Ctrl-C (not in password mode)
			if (!bPasswordMode)
			{
				INT SelStart = 0;
				INT SelEnd = 0;
				if (Port3240_UIEditbox_GetSelectionRange((UUIComp_DrawStringEditbox*)(Comp), &SelStart, &SelEnd))
				{
					appClipboardCopy(*UserText.Mid(SelStart, SelEnd - SelStart));
				}
			}
			break;

		case 8:		// Backspace; returns FALSE (see QUIRKS)
		{
			const INT Caret = HxEditCaretPosition(Comp);
			if (!bReadOnly)
			{
				INT SelStart = 0;
				INT SelEnd = 0;
				if (Port3240_UIEditbox_GetSelectionRange((UUIComp_DrawStringEditbox*)(Comp), &SelStart, &SelEnd))
				{
					SetValue(UserText.Left(SelStart) + UserText.Mid(SelEnd, 0x7FFFFFFF), PlayerIndex);
					Port3240_UIEditbox_SetCaretPosition((UUIComp_DrawStringEditbox*)(Comp), SelStart, FALSE);
				}
				else if (Caret > 0)
				{
					SetValue(UserText.Left(Caret - 1) + UserText.Mid(Caret, 0x7FFFFFFF), PlayerIndex);
					Port3240_UIEditbox_SetCaretPosition((UUIComp_DrawStringEditbox*)(Comp), Caret - 1, FALSE);
				}
			}
			return bResult;
		}

		case 13:	// Enter: only in multi line mode and when not read only; otherwise FALSE
		{
			const INT Caret = HxEditCaretPosition(Comp);
			if (bReadOnly || !bMultiLine)
			{
				return bResult;
			}
			if (Remaining > 0)
			{
				if (Caret == UserText.Len())
				{
					SetValue(UserText + TEXT("\n"), PlayerIndex);
				}
				else
				{
					SetValue(UserText.Left(Caret) + TEXT("\n") + UserText.Mid(Caret, 0x7FFFFFFF), PlayerIndex);
				}
				Port3240_UIEditbox_SetCaretPosition((UUIComp_DrawStringEditbox*)(Comp), Caret + 1, FALSE);
			}
			break;
		}

		case 22:	// Ctrl-V
			if (!bReadOnly)
			{
				const FString Pasted = appClipboardPaste();
				const INT PastedLen = Pasted.Len();
				INT SelStart = -1;
				INT SelEnd = -1;
				if (Port3240_UIEditbox_GetSelectionRange((UUIComp_DrawStringEditbox*)(Comp), &SelStart, &SelEnd))
				{
					if (PastedLen - (SelEnd - SelStart) < Remaining)
					{
						SetValue(UserText.Left(SelStart) + Pasted + UserText.Mid(SelEnd, 0x7FFFFFFF), PlayerIndex);
						Port3240_UIEditbox_SetCaretPosition((UUIComp_DrawStringEditbox*)(Comp), SelStart + PastedLen, FALSE);
					}
				}
				else if (PastedLen <= Remaining)
				{
					const INT Caret = HxEditCaretPosition(Comp);
					if (Caret == UserText.Len())
					{
						SetValue(UserText + Pasted, PlayerIndex);
					}
					else
					{
						SetValue(UserText.Left(Caret) + Pasted + UserText.Mid(Caret, 0x7FFFFFFF), PlayerIndex);
					}
					Port3240_UIEditbox_SetCaretPosition((UUIComp_DrawStringEditbox*)(Comp), Caret + PastedLen, FALSE);
				}
			}
			break;

		case 24:	// Ctrl-X (not in password mode)
			if (!bPasswordMode)
			{
				INT SelStart = 0;
				INT SelEnd = 0;
				if (Port3240_UIEditbox_GetSelectionRange((UUIComp_DrawStringEditbox*)(Comp), &SelStart, &SelEnd))
				{
					appClipboardCopy(*UserText.Mid(SelStart, SelEnd - SelStart));
					if (!bReadOnly)
					{
						SetValue(UserText.Left(SelStart) + UserText.Mid(SelEnd, 0x7FFFFFFF), PlayerIndex);
						Port3240_UIEditbox_SetCaretPosition((UUIComp_DrawStringEditbox*)(Comp), SelStart, FALSE);
					}
				}
			}
			break;

		default:
			return bResult;
		}
	}

	// common tail (LABEL_79): consumed; multi line boxes refresh their scrollbar
	bResult = TRUE;
	if (bMultiLine)
	{
		UpdateScrollBar();	// 0x111DFC70
	}
	return bResult;
}
#endif

/*-----------------------------------------------------------------------------
	Data store binding interface thunks (IUIDataStoreSubscriber / Publisher slot 2, +8)
-----------------------------------------------------------------------------*/

// 0x111E9A00  interface vtable ??_7UHuxleyUIQuestState@@6B@_0 slot 2. The exe entry takes the interface sub-object as this
// (QuestState +0x450) and reads this+0x24 = DataSource.MarkupString; the index is ignored.
FString UHuxleyUIQuestState::GetDataStoreBinding(INT BindingIndex) const
{
	return DataSource.MarkupString;
}

#if RECOMP_PENDING_DECLS
// 0x111E9BC0  interface vtable ??_7UHuxleyUIImage@@6B@_0 slot 2 (IUIDataStorePublisher at +0x44C; this+0x58 = CoordinateDataSource.MarkupString).
// Binding 1 is the coordinate source; every other index goes to UUIImage.
FString UHuxleyUIImage::GetDataStoreBinding(INT BindingIndex) const
{
	if (BindingIndex == 1)
	{
		return CoordinateDataSource.MarkupString;
	}
	return UUIImage::GetDataStoreBinding(BindingIndex);	// 0x10CF9380
}

// 0x111E9DC0  interface vtable ??_7UHuxleyUIComboBox@@6B@_0 slot 2. Bindings: 0 (and below) caption, 1 combo data; the event
// button owns the first two of its own, so everything above 1 is passed on shifted by two.
FString UHuxleyUIComboBox::GetDataStoreBinding(INT BindingIndex) const
{
	if (BindingIndex > 0)
	{
		if (BindingIndex == 1)
		{
			return ComboDataSource.MarkupString;
		}
		return UUIEventButton::GetDataStoreBinding(BindingIndex - 2);	// 0x111E8130
	}
	return CaptionDataSource.MarkupString;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyGraphicSettingsDataProvider / UHuxleySoundSettingsDataProvider
-----------------------------------------------------------------------------*/

// UHuxleyGameEngine = Cast<UHuxleyGameEngine>(GEngine) (0x11160060). SystemSettings is at +0x514.
// ApplySystemSettings is vtable +428 (slot 107), next to the header's SaveSystemSettings (+432).

// 0x111E9A50  vtable slot 79 +316 (OnRegister). The view only binds when the local player has a viewport client with a
// (non-empty) +0x4C member: UGameViewportClient +0x4C = GlobalInteractions (TArray data) in the 3240 layout.
void UHuxleyGraphicSettingsDataProvider::OnRegister(ULocalPlayer* Player)
{
	Owner = Player;
	if (GIsGame && Player != NULL)
	{
		UGameViewportClient* Viewport = *(UGameViewportClient**)((BYTE*)Player + 0x6C);	// ULocalPlayer::ViewportClient
		if (Viewport != NULL && *(void**)((BYTE*)Viewport + 0x4C) != NULL)
		{
			UHuxleyGameEngine* Engine = Cast<UHuxleyGameEngine>(GEngine);
			if (Engine != NULL)
			{
				BindProviderInstance(Engine->SystemSettings);	// 0x10D25D00 UUIDynamicDataProvider::BindProviderInstance
			}
		}
	}
}

// 0x111E9AA0  vtable slot 80 +320 (OnCommit): hands the provider's data source back to the engine, evaluates it and applies.
void UHuxleyGraphicSettingsDataProvider::OnCommit()
{
	if (GIsGame && Owner != NULL)
	{
		UGameViewportClient* Viewport = *(UGameViewportClient**)((BYTE*)Owner + 0x6C);
		if (Viewport != NULL && *(void**)((BYTE*)Viewport + 0x4C) != NULL)
		{
			UHuxleyGameEngine* Engine = Cast<UHuxleyGameEngine>(GEngine);
			if (Engine != NULL)
			{
				Engine->SystemSettings = Cast<UHuxleySystemSettingsUser>(((UUIDynamicDataProvider*)this)->DataSource);	// 0x111E5430
				Engine->SystemSettings->eventEvaluateFromUI();	// 0x111DB8C0 (FindFunctionChecked HUXLEYGAME_EvaluateFromUI + ProcessEvent)
				Engine->ApplySystemSettings();	// vtable +428
			}
		}
	}
}

// 0x111E9B10  vtable slot 79 +316 (OnRegister): same as the graphics provider, gated on GEngine->Client (UEngine +0x29C).
void UHuxleySoundSettingsDataProvider::OnRegister(ULocalPlayer* Player)
{
	Owner = Player;
	if (GIsGame && Player != NULL && *(void**)((BYTE*)GEngine + 0x29C) != NULL)
	{
		UHuxleyGameEngine* Engine = Cast<UHuxleyGameEngine>(GEngine);
		if (Engine != NULL)
		{
			BindProviderInstance(Engine->SystemSettings);
		}
	}
}

// 0x111E9B60  vtable slot 80 +320 (OnCommit). QUIRK: the gate is GIsGame && Owner && GEngine->Client (no check that the owner is valid beyond non-NULL).
void UHuxleySoundSettingsDataProvider::OnCommit()
{
	if (GIsGame && Owner != NULL && *(void**)((BYTE*)GEngine + 0x29C) != NULL)
	{
		UHuxleyGameEngine* Engine = Cast<UHuxleyGameEngine>(GEngine);
		if (Engine != NULL)
		{
			Engine->SystemSettings = Cast<UHuxleySystemSettingsUser>(((UUIDynamicDataProvider*)this)->DataSource);
			Engine->SystemSettings->eventEvaluateFromUI();
			Engine->ApplySystemSettings();
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyUIComboBox
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E9C30  vtable slot 7 +28 (UObject::PostLoad). Same migration as UUILabelButton::PostLoad: the old PrimaryStyle moves
// into the string render component. The "valid" test is the style id (four dwords at +0x1B0 .. +0x1BC).
void UHuxleyUIComboBox::PostLoad()
{
	UUIEventButton::PostLoad();	// 0x10CF9440

	if (!GIsUCCMake && PrimaryStyle.AssignedStyleID.IsValid())
	{
		checkf(StringRenderComponent, TEXT("%s still has a valid value for PrimaryStyle, but no StringRenderComponent to migrate settings to"), *GetWidgetPathName());
		StringRenderComponent->StringStyle = PrimaryStyle;

		// now clear the style id
		PrimaryStyle.SetStyleID(FSTYLE_ID(EC_EventParm));
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIScrollbar
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E9F50  vtable slot 177 +708 = UUIScrollbar::SetupDocLinks(UBOOL bResetLinks) (not virtual in the reference headers; the
// exe calls it through the vtable). Huxley differences from the reference: the owner links are only made when bAutoDock is
// set, and the bar/button/marker extent orientations are not touched here. ScrollbarOrientation 1 = vertical.
void UHuxleyUIScrollbar::SetupDocLinks(UBOOL bResetLinks)
{
	UUIObject* OwnerWidget = Cast<UUIObject>(GetOuter());	// 0x10C34E90
	if (OwnerWidget == NULL)
	{
		return;
	}

	const FLOAT Width = GetScrollZoneWidth();	// 0x10CEC640
	const FLOAT ButtonWidth = ButtonsExtent.GetValue(this);	// 0x10C33180
	const FLOAT CornerPadding = bAddCornerPadding ? Width : 0.f;

	if (ScrollbarOrientation == UIORIENT_Vertical)
	{
		if (bAutoDock)
		{
			if (bResetLinks || !DockTargets.IsDocked(UIFACE_Left))
			{
				SetDockParameters(UIFACE_Left, OwnerWidget, UIFACE_Right, -Width);
			}
			if (bResetLinks || !DockTargets.IsDocked(UIFACE_Top))
			{
				SetDockParameters(UIFACE_Top, OwnerWidget, UIFACE_Top, 0.f);
			}
			if (bResetLinks || !DockTargets.IsDocked(UIFACE_Right))
			{
				SetDockParameters(UIFACE_Right, OwnerWidget, UIFACE_Right, 0.f);
			}
			if (bResetLinks || !DockTargets.IsDocked(UIFACE_Bottom) || DockTargets.GetDockPadding(UIFACE_Bottom) != -CornerPadding)
			{
				SetDockParameters(UIFACE_Bottom, OwnerWidget, UIFACE_Bottom, -CornerPadding);
			}
		}

		// decrement button at the top of the bar
		if (bResetLinks || !DecrementButton->DockTargets.IsDocked(UIFACE_Left))
		{
			DecrementButton->SetDockParameters(UIFACE_Left, this, UIFACE_Left, 0.f);
		}
		if (bResetLinks || !DecrementButton->DockTargets.IsDocked(UIFACE_Top))
		{
			DecrementButton->SetDockParameters(UIFACE_Top, this, UIFACE_Top, 0.f);
		}
		if (bResetLinks || !DecrementButton->DockTargets.IsDocked(UIFACE_Right))
		{
			DecrementButton->SetDockParameters(UIFACE_Right, this, UIFACE_Right, 0.f);
		}
		if (bResetLinks || !DecrementButton->DockTargets.IsDocked(UIFACE_Bottom))
		{
			DecrementButton->SetDockParameters(UIFACE_Bottom, this, UIFACE_Top, ButtonWidth);
		}

		// increment button at the bottom of the bar
		if (bResetLinks || !IncrementButton->DockTargets.IsDocked(UIFACE_Left))
		{
			IncrementButton->SetDockParameters(UIFACE_Left, this, UIFACE_Left, 0.f);
		}
		if (bResetLinks || !IncrementButton->DockTargets.IsDocked(UIFACE_Top))
		{
			IncrementButton->SetDockParameters(UIFACE_Top, this, UIFACE_Bottom, -ButtonWidth);
		}
		if (bResetLinks || !IncrementButton->DockTargets.IsDocked(UIFACE_Right))
		{
			IncrementButton->SetDockParameters(UIFACE_Right, this, UIFACE_Right, 0.f);
		}
		if (bResetLinks || !IncrementButton->DockTargets.IsDocked(UIFACE_Bottom))
		{
			IncrementButton->SetDockParameters(UIFACE_Bottom, this, UIFACE_Bottom, 0.f);
		}

		// the marker's bottom face must be in pixels (3 = EVALPOS_PixelOwner) relative to the bar
		if (MarkerButton->Position.GetScaleType(UIFACE_Bottom) != 3)
		{
			RefreshMarker();	// 0x10CEC700
		}
		MarkerButton->Position.ChangeScaleType(this, UIFACE_Bottom, (EPositionEvalType)3, TRUE);	// 0x10C39760
	}
	else
	{
		if (bAutoDock)
		{
			if (bResetLinks || !DockTargets.IsDocked(UIFACE_Left))
			{
				SetDockParameters(UIFACE_Left, OwnerWidget, UIFACE_Left, 0.f);
			}
			if (bResetLinks || !DockTargets.IsDocked(UIFACE_Top))
			{
				SetDockParameters(UIFACE_Top, OwnerWidget, UIFACE_Bottom, -Width);
			}
			if (bResetLinks || !DockTargets.IsDocked(UIFACE_Right) || DockTargets.GetDockPadding(UIFACE_Right) != -CornerPadding)
			{
				SetDockParameters(UIFACE_Right, OwnerWidget, UIFACE_Right, -CornerPadding);
			}
			if (bResetLinks || !DockTargets.IsDocked(UIFACE_Bottom))
			{
				SetDockParameters(UIFACE_Bottom, OwnerWidget, UIFACE_Bottom, 0.f);
			}
		}

		// decrement button at the left end
		if (bResetLinks || !DecrementButton->DockTargets.IsDocked(UIFACE_Left))
		{
			DecrementButton->SetDockParameters(UIFACE_Left, this, UIFACE_Left, 0.f);
		}
		if (bResetLinks || !DecrementButton->DockTargets.IsDocked(UIFACE_Top))
		{
			DecrementButton->SetDockParameters(UIFACE_Top, this, UIFACE_Top, 0.f);
		}
		if (bResetLinks || !DecrementButton->DockTargets.IsDocked(UIFACE_Right))
		{
			DecrementButton->SetDockParameters(UIFACE_Right, this, UIFACE_Left, ButtonWidth);
		}
		if (bResetLinks || !DecrementButton->DockTargets.IsDocked(UIFACE_Bottom))
		{
			DecrementButton->SetDockParameters(UIFACE_Bottom, this, UIFACE_Bottom, 0.f);
		}

		// increment button at the right end
		if (bResetLinks || !IncrementButton->DockTargets.IsDocked(UIFACE_Left))
		{
			IncrementButton->SetDockParameters(UIFACE_Left, this, UIFACE_Right, -ButtonWidth);
		}
		if (bResetLinks || !IncrementButton->DockTargets.IsDocked(UIFACE_Top))
		{
			IncrementButton->SetDockParameters(UIFACE_Top, this, UIFACE_Top, 0.f);
		}
		if (bResetLinks || !IncrementButton->DockTargets.IsDocked(UIFACE_Right))
		{
			IncrementButton->SetDockParameters(UIFACE_Right, this, UIFACE_Right, 0.f);
		}
		if (bResetLinks || !IncrementButton->DockTargets.IsDocked(UIFACE_Bottom))
		{
			IncrementButton->SetDockParameters(UIFACE_Bottom, this, UIFACE_Bottom, 0.f);
		}

		if (MarkerButton->Position.GetScaleType(UIFACE_Right) != 3)
		{
			RefreshMarker();
		}
		MarkerButton->Position.ChangeScaleType(this, UIFACE_Right, (EPositionEvalType)3, TRUE);
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIItemSlotButton
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111EA4A0  vtable slot 109 +436 (UUIScreenObject::Initialize). Creates the second tooltip string the same way the event button
// creates its first (0x111E8070). Which style the helper resolves is a guess (callee 0x10E9F0B0 loses its ecx).
void UHuxleyUIItemSlotButton::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	UUIEventButton::Initialize(inOwnerScene, inOwner);	// 0x111E8070

	if (SecondToolTipString == NULL)
	{
		GetActiveSkin();											// 0x10CEB4D0
		UUIState* CurrentState = GetCurrentState(INDEX_NONE);		// 0x10CEF9F0
		UUIStyle* ResolvedToolTipStyle = ToolTipStyle.GetResolvedStyle();	// 0x10E9F0B0 on the tooltip style reference (+0x4A8)
		UUIStyle_Combo* Style = (ResolvedToolTipStyle && CurrentState) ? Cast<UUIStyle_Combo>(ResolvedToolTipStyle->GetStyleForState(CurrentState)) : NULL;	// 0x10D1F470

		SecondToolTipString = ConstructObject<UUIString>(UUIString::StaticClass(), this, NAME_None, 0, NULL, NULL);
		SecondToolTipString->SetStringStyle(Style);	// 0x10E8E3C0
		SecondToolTipString->StringStyleData.TextClipMode = 3;	// exe UUIString +0xA6 = StringStyleData.TextClipMode
	}
}
#endif

/*-----------------------------------------------------------------------------
	UIActions
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111EA560  vtable slot 87 +348 (USequenceOp::Activated). QUIRK: every target is cast to UUIScreenObject and its scene is
// fetched with no NULL check - a NULL or non-UI target crashes in the exe.
void UHuxleyUIAction_MouseCursorVisibility::Activated()
{
	UUIAction::Activated();	// 0x10CDBA90

	for (INT TargetIndex = 0; TargetIndex < Targets.Num(); TargetIndex++)
	{
		UUIScreenObject* Widget = Cast<UUIScreenObject>(Targets(TargetIndex));
		Widget->GetScene()->bDisplayCursor = bDisplayCursor;	// virtual +384; scene flag bit 2 at +396 in the exe
		UGameUISceneClient* SceneClient = UUIRoot::GetSceneClient();	// 0x10CE9D00
		if (SceneClient != NULL)
		{
			// retail vtable +396 (slot 99, 0x10C40F50) = UGameUISceneClient::SceneStackModified; ours is slot 98 -> named call
			SceneClient->SceneStackModified();
		}
	}
}

// 0x111EB590  vtable slot 87 +348 (Activated): removes focus from every UUIObject target (vtable +356 = KillFocus(NULL, 0)).
void UHuxleyUIAction_KillFocus::Activated()
{
	UUIAction::Activated();	// 0x10CDBA90

	for (INT TargetIndex = 0; TargetIndex < Targets.Num(); TargetIndex++)
	{
		UUIObject* Widget = Cast<UUIObject>(Targets(TargetIndex));
		if (Widget != NULL)
		{
			Widget->KillFocus(NULL, 0);
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIMeshWidget (UHuxleyUIRandomAnimMeshWidget inherits all of these)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111EA630  retail vtable slot 159 +636 = UUIObject::UpdateWidgetPrimitives(FCanvasScene*) (ours 157; was declared PostRender_Widget, which
// retail does not override - vtable diff 2026-11-24). Per frame: build the scene on demand, then give every skeletal
// mesh component and light its local-to-world matrix. LOW CONFIDENCE on the matrix product order (the decompile hides the
// implicit operand of each multiply): written as Twist * Spin * Rot/Trans * TransformedScale * MeshScale.
void UHuxleyUIMeshWidget::UpdateWidgetPrimitives(FCanvasScene* CanvasScene)
{
	if (bSetupComponents)
	{
		if (MeshCanvasScene == NULL)
		{
			CreateMeshCanvasScene();	// vtable +772
		}
		SetupMeshComponents(MeshCanvasScene);	// vtable +764
		bSetupComponents = FALSE;
	}

	for (INT CompIndex = 0; CompIndex < SkeletalMeshComps.Num(); CompIndex++)
	{
		USkeletalMeshComponent* Comp = SkeletalMeshComps(CompIndex);
		if (Comp != NULL && HxCompSkeletalMesh(Comp) != NULL)
		{
			// UI axis order: the scale matrix is diag(TransformedScale.Z, TransformedScale.X, TransformedScale.Y, 1)
			FMatrix TransformedScaleMatrix(FMatrix::Identity);
			TransformedScaleMatrix.M[0][0] = TransformedScale.Z;
			TransformedScaleMatrix.M[1][1] = TransformedScale.X;
			TransformedScaleMatrix.M[2][2] = TransformedScale.Y;

			const FMatrix RotationTranslation = FRotationTranslationMatrix(MeshRotation, MeshTranslation);	// 0x10A19A10
			const FMatrix Twist = FRotationMatrix(HxDegreesToRotator(MeshTwistRotation));						// 0x10957170 / 0x10A1A5B0

			*(FRotator*)((BYTE*)Comp + 0x19C) = FRotator(0, 0, 0);	// +412 (RotOrigin in the reference layout) = 0x10A1A5B0(0,0,0)

			FMatrix Spin(FMatrix::Identity);
			if (bTickRotation)
			{
				const FLOAT Time = GWorld->GetTimeSeconds();	// 0x10AD2FD0
				const FVector SpinDegrees(-Time * MeshTickRotationRate.X, -Time * MeshTickRotationRate.Y, -Time * MeshTickRotationRate.Z);
				Spin = FRotationMatrix(HxDegreesToRotator(SpinDegrees));
			}

			FMatrix MeshScaleMatrix(FMatrix::Identity);
			MeshScaleMatrix.M[0][0] = MeshScale;
			MeshScaleMatrix.M[1][1] = MeshScale;
			MeshScaleMatrix.M[2][2] = MeshScale;

			const FMatrix LocalToWorld = Twist * Spin * RotationTranslation * TransformedScaleMatrix * MeshScaleMatrix;
			Comp->ConditionalUpdateTransform(LocalToWorld);	// 0x10BC1390 (clears a flag, vtable +280, then +288 when attached)
			// PORT3240: retail 0x111EABA5 passes (FLOAT)GDeltaTime (dbl_1235D368, written every frame by the frame limiter 0x1090D8A0;
			// 1/30 is only its initial value). The fixed 1/30 made the preview idle run at FPS/30 speed.
			Comp->ConditionalTick((FLOAT)GDeltaTime);	// 0x10BC1420: vtable +300
		}
	}

	for (INT LightIndex = 0; LightIndex < DefaultLights.Num(); LightIndex++)
	{
		if (DefaultLights(LightIndex).LightComponent != NULL)
		{
			FMatrix WidgetMatrix;
			WidgetMatrix = GetPrimitiveTransform(this, FALSE, TRUE, TRUE);	// PORT3240: retail 0x111EAC0C calls 0x10D1A1F0 = UUIRoot::GetPrimitiveTransform(this, 0, 1, 1) (cdecl, 5 pushes), not GenerateTransformMatrix
			const FMatrix LightMatrix = FRotationMatrix(DefaultLights(LightIndex).LightDirection) * WidgetMatrix;
			DefaultLights(LightIndex).LightComponent->ConditionalUpdateTransform(LightMatrix);
		}
	}
}

// 0x111EAC70  vtable slot 192 +768 (new). Returns the mesh offset with the largest length: starts at MeshOriginPoint and, for every
// component with a mesh, takes SkeletalMesh->Bounds.Origin + SkeletalMesh->Origin when it is longer. (Name is a guess.)
FVector UHuxleyUIMeshWidget::GetMeshCenterOffset()
{
	FVector Result = MeshOriginPoint;
	for (INT CompIndex = 0; CompIndex < SkeletalMeshComps.Num(); CompIndex++)
	{
		USkeletalMeshComponent* Comp = SkeletalMeshComps(CompIndex);
		if (Comp != NULL && HxCompSkeletalMesh(Comp) != NULL)
		{
			USkeletalMesh* Mesh = HxCompSkeletalMesh(Comp);
			const FVector Candidate = Mesh->Bounds.Origin + Mesh->Origin;
			if (Candidate.Size() > Result.Size())
			{
				Result = Candidate;
			}
		}
	}
	return Result;
}

// 0x111EADB0  vtable slot 191 +764 (new). Attaches the default lights and the skeletal mesh components to the canvas scene, then
// re-applies the anim set and anim node. The scene's vtable +16 / +12 are (guess) RemoveLight / AddLight.
void UHuxleyUIMeshWidget::SetupMeshComponents(void* Scene)
{
	for (INT LightIndex = 0; LightIndex < DefaultLights.Num(); LightIndex++)
	{
		ULightComponent* Light = DefaultLights(LightIndex).LightComponent;
		if (Light != NULL)
		{
			// retail scene vtable +16 / +12 = slots 4 / 3 = FSceneInterface::RemoveLight / AddLight (same slots in ours; named)
			((FSceneInterface*)Scene)->RemoveLight(Light);
			((FSceneInterface*)Scene)->AddLight(Light);
			if (HxCompAttached(Light))
			{
				Light->ConditionalDetach();	// 0x10BC13E0
			}
			Light->ConditionalAttach((FSceneInterface*)Scene, NULL, GenerateTransformMatrix(TRUE));	// 0x10BC3EC0; PORT3240: retail 0x111EAE25 passes 0x10CF0F00 = GenerateTransformMatrix(TRUE)
		}
	}

	for (INT CompIndex = 0; CompIndex < SkeletalMeshComps.Num(); CompIndex++)
	{
		USkeletalMeshComponent* Comp = SkeletalMeshComps(CompIndex);
		if (Comp != NULL)
		{
			if (HxCompAttached(Comp))
			{
				Comp->ConditionalDetach();
			}
			Comp->ConditionalAttach((FSceneInterface*)Scene, NULL, GenerateTransformMatrix(TRUE));	// PORT3240: retail 0x111EAE96 passes 0x10CF0F00 = GenerateTransformMatrix(TRUE)
		}
	}

	if (AnimSet != NULL)
	{
		SetAnimSet(AnimSet);	// vtable +740
	}

	const FString NodeName = AnimNodeName.ToString();
	if (appStricmp(*NodeName, TEXT("None")) != 0)
	{
		SetAnimNodeSequence(AnimNodeName);	// vtable +744
		SetAnimPlayAndLooping(bAnimPlay, bAnimLooping, TRUE);	// vtable +748
	}
}
#endif

// 0x111EAF90  vtable slot 176 +704 ClearSkeletalMeshComponents
void UHuxleyUIMeshWidget::ClearSkeletalMeshComponents()
{
	for (INT CompIndex = 0; CompIndex < SkeletalMeshComps.Num(); CompIndex++)
	{
		if (SkeletalMeshComps(CompIndex) != NULL)
		{
			SkeletalMeshComps(CompIndex)->ConditionalDetach();	// 0x10BC13E0
		}
	}
	if (GIsGame)
	{
		SkeletalMeshComps.Empty();
	}
	bSetupComponents = TRUE;
}

// 0x111EB000  vtable slot 181 +724 SetSkeletalMesh. QUIRK: Index is not range checked (the exe reads the array slot directly).
UBOOL UHuxleyUIMeshWidget::SetSkeletalMesh(INT Index, USkeletalMesh* InskeletalMesh)
{
	USkeletalMeshComponent* Comp = ((USkeletalMeshComponent**)SkeletalMeshComps.GetData())[Index];
	if (Comp == NULL)
	{
		return FALSE;
	}
	Comp->SetSkeletalMesh(InskeletalMesh, TRUE);	// 0x10B621C0
	if (bForcedUseBaseLOD)
	{
		HxCompForcedLodModel(Comp) = 1;
	}
	bSetupComponents = TRUE;
	return TRUE;
}

// 0x111EB060  vtable slot 182 +728 AttachComponentToSocket. QUIRK: always uses element 0 of the array, unchecked.
void UHuxleyUIMeshWidget::AttachComponentToSocket(USkeletalMeshComponent* InSkeletalMeshComponent, FName SocketName)
{
	USkeletalMeshComponent* First = ((USkeletalMeshComponent**)SkeletalMeshComps.GetData())[0];
	if (First != NULL)
	{
		First->AttachComponentToSocket(InSkeletalMeshComponent, SocketName);	// 0x10B69060
	}
}

// 0x111EB090  vtable slot 179 +716 RemoveSkeletalMeshComponent. A negative index searches by mesh (QUIRK: the search dereferences
// every array entry, a NULL entry crashes); a non-negative index is unchecked.
UBOOL UHuxleyUIMeshWidget::RemoveSkeletalMeshComponent(USkeletalMesh* InskeletalMesh, INT SKMeshComponentIdx)
{
	if (SKMeshComponentIdx < 0)
	{
		INT FoundIndex = 0;
		if (SkeletalMeshComps.Num() > 0)
		{
			USkeletalMeshComponent** Data = (USkeletalMeshComponent**)SkeletalMeshComps.GetData();
			while (HxCompSkeletalMesh(Data[FoundIndex]) != InskeletalMesh)
			{
				if (++FoundIndex >= SkeletalMeshComps.Num())
				{
					return FALSE;
				}
			}
			SkeletalMeshComps(FoundIndex)->ConditionalDetach();
			SkeletalMeshComps.Remove(FoundIndex, 1);	// 0x10B37130
			bSetupComponents = TRUE;
			return TRUE;
		}
		return FALSE;
	}

	USkeletalMeshComponent* Comp = ((USkeletalMeshComponent**)SkeletalMeshComps.GetData())[SKMeshComponentIdx];
	if (Comp != NULL)
	{
		Comp->ConditionalDetach();
		SkeletalMeshComps.Remove(SKMeshComponentIdx, 1);
		bSetupComponents = TRUE;
		return TRUE;
	}
	return FALSE;
}

// 0x111EB130  vtable slot 178 +712 SetSkeletalMeshComponent. QUIRK: replaces the slot without detaching the old component and
// without setting bSetupComponents; Index unchecked; the slot must already hold a component.
UBOOL UHuxleyUIMeshWidget::SetSkeletalMeshComponent(USkeletalMeshComponent* InSkeletalMeshComponent, INT SKMeshComponentIdx)
{
	USkeletalMeshComponent** Data = (USkeletalMeshComponent**)SkeletalMeshComps.GetData();
	if (Data[SKMeshComponentIdx] == NULL)
	{
		return FALSE;
	}
	if (bForcedUseBaseLOD)
	{
		HxCompForcedLodModel(InSkeletalMeshComponent) = 1;
	}
	Data[SKMeshComponentIdx] = InSkeletalMeshComponent;
	return TRUE;
}

// 0x111EB170  vtable slot 186 +744 SetAnimNodeSequence: gives every component without an anim node a UHuxleyAnimNodeSequence and
// points it at the sequence.
void UHuxleyUIMeshWidget::SetAnimNodeSequence(FName InSequenceName)
{
	AnimNodeName = InSequenceName;
	for (INT CompIndex = 0; CompIndex < SkeletalMeshComps.Num(); CompIndex++)
	{
		USkeletalMeshComponent* Comp = SkeletalMeshComps(CompIndex);
		if (Comp != NULL && HxCompAnimNode(Comp) == NULL)
		{
			HxCompAnimNode(Comp) = ConstructObject<UHuxleyAnimNodeSequence>(UHuxleyAnimNodeSequence::StaticClass(), (UObject*)INVALID_OBJECT, NAME_None, 0, NULL, NULL);	// 0x111E5570
			UHuxleyAnimNodeSequence* Node = Cast<UHuxleyAnimNodeSequence>(HxCompAnimNode(Comp));	// 0x111E5650
			Node->SkelComponent = Comp;
			if (Node->AnimSeqName != InSequenceName)
			{
				Node->SetAnim(InSequenceName);	// vtable +324
			}
		}
	}
}

// 0x111EB280  vtable slot 187 +748 SetAnimPlayAndLooping. bForcedUpdate restarts or stops the nodes.
void UHuxleyUIMeshWidget::SetAnimPlayAndLooping(UBOOL bInAnimPlay, UBOOL bInAnimLooping, UBOOL bForcedUpdate)
{
	bAnimPlay = bInAnimPlay & 1;
	bAnimLooping = bInAnimLooping & 1;

	for (INT CompIndex = 0; CompIndex < SkeletalMeshComps.Num(); CompIndex++)
	{
		USkeletalMeshComponent* Comp = SkeletalMeshComps(CompIndex);
		if (Comp != NULL && HxCompAnimNode(Comp) != NULL)
		{
			UHuxleyAnimNodeSequence* Node = Cast<UHuxleyAnimNodeSequence>(HxCompAnimNode(Comp));
			if (Node != NULL)
			{
				Node->bPlaying = bAnimPlay;
				Node->bLooping = bAnimLooping;
				if (bForcedUpdate)
				{
					if (bAnimPlay)
					{
						Node->PlayAnim(bAnimLooping, 1.f, 0.f);	// vtable +276
					}
					else
					{
						Node->StopAnim();							// vtable +280
					}
				}
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyUILabelPrintText
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111EB380  vtable slot 109 +436 (Initialize). The text to print is the label's bound markup; the label starts empty.
// (In the exe the label members are 8 bytes below the header: OriginalString +0x490, CurrentString +0x49C, ProcessTime +0x4A8.)
void UHuxleyUILabelPrintText::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	UUILabel::Initialize(inOwnerScene, inOwner);	// 0x10D0E9E0

	ProcessTime = 0.f;
	OriginalString = DataSource.MarkupString;	// FString at +0x460
	((UUIString*)StringRenderComponent->ValueString)->StringStyleData.TextClipMode = 3;	// same UUIString byte (TextClipMode) as the tooltip strings
	SetValue(FString(TEXT("")));	// vtable +704
}

// 0x111EB470  vtable slot 154 +616 (UUIObject::AnimPrintText, native in the reference header too): once ~0.03 s have passed since the
// last step, CurrentString grows by one character of OriginalString. AnimTime is an absolute time stamp.
void UHuxleyUILabelPrintText::AnimPrintText(FLOAT AnimTime)
{
	if (AnimTime - ProcessTime > 0.03)	// double compare
	{
		CurrentString = OriginalString.Left(CurrentString.Len() + 1);
		ProcessTime = AnimTime;
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIDataStore_Options
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111EB520  secondary vtable ??_7UHuxleyUIDataStore_Options@@6B@_0 slot 6 (+24) = IUIListElementProvider::GetElementCellSchemaProvider(FName)
// (slot 7 +28 is GetElementCellValueProvider, HuxleyUI_08.cpp; vtable diff 2026-11-24: this was declared as a NEW main-vtable virtual
// GetOptionSetsListProvider(FScriptInterface*, INT, INT), the hidden return slot plus the FName as two INTs). Looks the "OptionSets"
// provider type up in the data store's element provider table (FieldName is ignored) and returns the interface of its default object
// (object, object + 108). The exe's this is the interface sub-object.
TScriptInterface<IUIListElementCellProvider> UHuxleyUIDataStore_Options::GetElementCellSchemaProvider(FName FieldName)
{
	TScriptInterface<IUIListElementCellProvider> Result;				// {0, 0}

	const FName OptionSets(TEXT("OptionSets"), FNAME_Add, TRUE);
	INT TypeIndex = INDEX_NONE;	// 0x10D28260: first entry whose ProviderTag matches
	for (INT Index = 0; Index < ElementProviderTypes.Num(); Index++)
	{
		if (ElementProviderTypes(Index).ProviderTag == OptionSets)
		{
			TypeIndex = Index;
			break;
		}
	}
	if (TypeIndex == INDEX_NONE)
	{
		return Result;
	}
	UClass* ProviderClass = ElementProviderTypes(TypeIndex).ProviderClass;	// entry +20
	if (ProviderClass == NULL)
	{
		return Result;
	}
	UObject* Default = ProviderClass->GetDefaultObject(FALSE);
	Result = TScriptInterface<IUIListElementCellProvider>(Cast<UUIResourceDataProvider>(Default));	// obj and obj+0x6C (NULL stays NULL)
	return Result;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyProfileSettings
-----------------------------------------------------------------------------*/

// 0x111EB620  vtable slot 96 +384. Command text bound to PInput, empty when there is no input.
FString UHuxleyProfileSettings::GetBindKeyFromCommand(UPlayerInput* PInput, const FString& Command, INT& StartIdx)
{
	FString Result(TEXT(""));
	if (PInput != NULL)
	{
		Result = PInput->GetBindNameFromCommand(Command, &StartIdx);	// 0x10C482D0
	}
	return Result;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIRangeAnimation
-----------------------------------------------------------------------------*/

// 0x111EB6B0  vtable slot 69 +276 GetValue. 0 when the animation has no span (end <= start) or the index is out of range.
// bPercentageValue is a truth test here (SetValue compares it to 1).
FLOAT UHuxleyUIRangeAnimation::GetValue(INT Index, UBOOL bPercentageValue) const
{
	if (AnimationEndTime <= AnimationStartTime || Index < 0 || Index >= Datas.Num())
	{
		return 0.f;
	}

	FRangeAnimationData& Data = const_cast<FRangeAnimationData&>(Datas(Index));
	const FLOAT Current = Data.AnimationValue.GetCurrentValue();	// 0x10C32A50
	if (bPercentageValue)
	{
		if (Data.AnimationValue.MaxValue > Data.AnimationValue.MinValue)
		{
			return (Current - Data.AnimationValue.MinValue) / (Data.AnimationValue.MaxValue - Data.AnimationValue.MinValue);
		}
	}
	return Current;
}

// 0x111EB740  vtable slot 70 +280 SetValue. Returns TRUE when the stored value moved by more than 0.0001. QUIRK: the percentage
// conversion is only done when bPercentageValue == 1 exactly, while the old value is read with a truth test.
UBOOL UHuxleyUIRangeAnimation::SetValue(INT Index, FLOAT NewValue, UBOOL bPercentageValue)
{
	if (Index >= 0 && Index < Datas.Num())
	{
		const FLOAT OldValue = GetValue(Index, bPercentageValue);	// vtable +276
		FRangeAnimationData& Data = Datas(Index);
		if (bPercentageValue == 1)
		{
			NewValue = Clamp<FLOAT>(NewValue, 0.f, 1.f) * (Data.AnimationValue.MaxValue - Data.AnimationValue.MinValue) + Data.AnimationValue.MinValue;
		}
		Data.AnimationValue.SetCurrentValue(NewValue, TRUE);	// 0x10C361C0
		return fabs(OldValue - Data.AnimationValue.GetCurrentValue()) > 0.0001;
	}
	return FALSE;
}
