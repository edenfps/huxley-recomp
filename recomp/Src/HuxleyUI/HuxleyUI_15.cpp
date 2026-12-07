// HuxleyUI_15.cpp - huxleyui.cpp reconstruction, slice 15 (the last; functions idx 823-850 of huxleyui.tags.tsv,
// 0x11207BE0 - 0x1120A790 + body, decomp/huxleyui.c lines 29120-31320). See HuxleyUI_15.NOTES.md.
//
// 28 functions (+ 0x111DAFD0, unattributed in the tags): 21 are source (below; 2 of them static helpers), 7 are generated (IMPLEMENT_CLASS pieces of UHuxleyControlSettingsDataProvider and
// UHuxleyUIBattleFieldLink, the ConstructObject<UHuxleyUIDynamicFieldProvider> / CastChecked<UHuxleyUIArrayImage> /
// GetArchetype<UHuxleyUIHueSlider> template instances) and are listed in the NOTES only.
//
// Contents: the three "one of a group" input handlers (ExclusiveButton, CheckBox, RadioButton), the reference / external frame
// pair, the key binding list (SaveSubscriberValue, RefreshListData, OnKeyBound, GetInvalidBinding and the helpers that keep the
// binders and the profile in sync), the three widget creators (IndexImage image, ColorPanel children, HueSlider slider), the
// scene data store initialisation and the battle info panel child creation.
//
// Everything that needs a declaration the generated headers lack (HuxleyUI_15.decls) is inside RECOMP_PENDING_DECLS.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"

// 3240-only engine code (C:\HuxleyEngine3240\Src\Engine\Src\Port3240_ui.cpp)
extern UBOOL Port3240_UITextStyleOverride_SetDrawColor(void* This, const FLinearColor* Color);	// 0x10E93560
extern UBOOL Port3240_UITextStyleOverride_SetAlignment(void* This, INT Orientation, FLOAT Alignment);	// 0x10E93B90

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// 64BIT: raw access to a member at its 32-bit exe offset, for members the layouts do not name.
#define HXUI_RAW(T, Obj, Off) (*(T*)((BYTE*)(Obj) + (Off)))

/*-----------------------------------------------------------------------------
	Engine / unidentified code called from this slice (exe addresses; not part of huxleyui.cpp).
	__fastcall(ecx, edx_unused, ...) stands in for __thiscall on a free declaration. Nothing is linked.
-----------------------------------------------------------------------------*/

// Same declaration as slice 01 (HuxleyUI_01.cpp): walks the widget's state stack, looks the key up in the alias table.

// 0x10CF9080  UUIObject (not virtual here: the frame override calls the base by address). Stops every running UI animation of the
// widget (eventStopUIAnimation(NAME_None, Seq, FALSE) for each AnimStack entry that has bit 0 set in its +12 flags), empties the
// AnimStack and then calls the same virtual (+524, slot 131) on every child. Name is mine.

// 0x10E93560  FUITextStyleOverride (the exe's 3240 layout, at UUIComp_DrawString +0x104): copies the 4 floats into the draw colour
// and sets override bit 0. Returns whether anything changed. Name is mine.
// 0x10E93B90  same struct: TextAlignment[Orientation] (float at +0x28 + 4 * Orientation) = Alignment, sets override bit 8 (0x100).

// 0x10E9C890  FUIStyleReference (UUIComp_DrawImage +0xDC / UUIComp_DrawString +0x148): the currently resolved style (+0x1C). Called
// with (0, NULL) here, i.e. no re-resolve and no change flag.
// 0x10E9C6B0  same struct: assigns the style (needs the style's +0x74 pointer set and, if the reference has an owner id, a valid one);
// returns whether it was accepted.

// UIKEY_Clicked (0x123DC268) and UIKEY_ShowContextMenu (0x123DC1F8) come from the engine headers (UnUIKeys.h).

/*-----------------------------------------------------------------------------
	Small helpers shared by the functions below
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// GetArchetype<T>() as the exe instantiates it (0x11206380 UHuxleyUIIndexImage, 0x11206440 UHuxleyUIColorPanel,
// 0x112063E0 UHuxleyBattleInfoPanel, 0x11209710 UHuxleyUIHueSlider): the archetype (UObject +0x40) if it IsA T, else NULL.
// The callers dereference the result without a NULL test, exactly like the exe.
template<class T> static T* HxGetArchetype(UObject* Object)
{
	UObject* Archetype = Object->GetArchetype();	// UObject::ObjectArchetype (+0x40)
	if (Archetype == NULL)
	{
		return NULL;
	}
	return Archetype->IsA(T::StaticClass()) ? (T*)Archetype : NULL;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIExclusiveButton
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11207D30  vtable +536 (slot 134) UUIScreenObject::ProcessInputKey. After the toggle button handled the key: on release of the
// Clicked / ShowContextMenu alias, every exclusive button of the scene that is in the same group (this one included, and the group
// is not tested for NAME_None here) is set to FALSE, then this button is set to TRUE.
UBOOL UHuxleyUIExclusiveButton::ProcessInputKey(const FSubscribedInputEventParameters& EventParms)
{
	const UBOOL bResult = UUIToggleButton::ProcessInputKey(EventParms);		// 0x10D16A60
	if (bResult)
	{
		FName Alias;
		if (TranslateKey(EventParms, Alias)			// 0x10CFCF80
			&& (Alias == UIKEY_Clicked || Alias == UIKEY_ShowContextMenu)
			&& EventParms.EventType == IE_Released)
		{
			TArray<UUIObject*> Widgets = GetScene()->GetChildren(TRUE);		// vtable +384 (slot 96), then 0x10D029F0 (returning variant)
			for (INT WidgetIndex = 0; WidgetIndex < Widgets.Num(); WidgetIndex++)
			{
				UHuxleyUIExclusiveButton* Button = Cast<UHuxleyUIExclusiveButton>(Widgets(WidgetIndex));		// 0x11206200
				if (Button && Button->GroupName == GroupName)
				{
					Button->SetValue(FALSE, EventParms.PlayerIndex);		// 0x10CFEC60
				}
			}
			SetValue(TRUE, EventParms.PlayerIndex);
		}
	}
	return bResult;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIReferenceFrame / UHuxleyUIExternalFrame
	A reference frame (the "source" widget with a FrameName) and any number of external frames with the same name: an external frame
	reports the position of the reference frame, and when a reference frame is initialised or its animations are stopped the scenes
	holding external frames of that name are asked to reposition.
-----------------------------------------------------------------------------*/

// 0x11207E60  static. For every active scene: the first UHuxleyUIExternalFrame (any depth) named FrameName gets its scene's
// bUpdateScenePositions set. Nothing happens without a scene client or for NAME_None.
static void HxUpdateExternalFrameScenes(const FName& FrameName)
{
	UGameUISceneClient* SceneClient = UUIRoot::GetSceneClient();			// 0x10CE9D00
	if (SceneClient == NULL || FrameName == NAME_None)
	{
		return;
	}

	for (INT SceneIndex = 0; SceneIndex < SceneClient->ActiveScenes.Num(); SceneIndex++)	// Num re-read every pass
	{
		TArray<UUIObject*> Widgets;
		SceneClient->ActiveScenes(SceneIndex)->GetChildren(Widgets, TRUE, NULL);	// 0x10D02880
		for (INT WidgetIndex = 0; WidgetIndex < Widgets.Num(); WidgetIndex++)
		{
			UUIObject* Widget = Widgets(WidgetIndex);
			if (Widget && Widget->IsA(UHuxleyUIExternalFrame::StaticClass()))	// class 0x123F1160, inlined IsA
			{
				UHuxleyUIExternalFrame* Frame = (UHuxleyUIExternalFrame*)Widget;
				if (Frame->FrameName == FrameName)
				{
					Frame->GetScene()->bUpdateScenePositions = TRUE;			// +0x1E4 |= 2, GetScene() is vtable +384
					break;
				}
			}
		}
	}
}

// 0x11208000  static. The reference frame named FrameName: scenes are searched from the last active scene to the first, each scene's
// widgets in order, and the first match wins. NULL without a scene client or for NAME_None.
static UHuxleyUIReferenceFrame* HxFindReferenceFrame(const FName& FrameName)
{
	UHuxleyUIReferenceFrame* Result = NULL;
	UGameUISceneClient* SceneClient = UUIRoot::GetSceneClient();			// 0x10CE9D00
	if (SceneClient == NULL || FrameName == NAME_None)
	{
		return NULL;
	}

	for (INT SceneIndex = SceneClient->ActiveScenes.Num() - 1; SceneIndex >= 0 && Result == NULL; SceneIndex--)
	{
		TArray<UUIObject*> Widgets;
		SceneClient->ActiveScenes(SceneIndex)->GetChildren(Widgets, TRUE, NULL);	// 0x10D02880
		for (INT WidgetIndex = 0; WidgetIndex < Widgets.Num(); WidgetIndex++)
		{
			UHuxleyUIReferenceFrame* Frame = Cast<UHuxleyUIReferenceFrame>(Widgets(WidgetIndex));	// 0x112062C0
			if (Frame && Frame->FrameName == FrameName)
			{
				Result = Frame;
				break;
			}
		}
	}
	return Result;
}

#if RECOMP_PENDING_DECLS
// 0x11207FB0  vtable +436 (slot 109 = Initialize): base Initialize (0x10D0E4B0), then the external frames of this name are told to reposition.
void UHuxleyUIReferenceFrame::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	Super::Initialize(inOwnerScene, inOwner);
	HxUpdateExternalFrameScenes(FrameName);
}

// 0x11207FE0  vtable +524 (slot 131; name is a judgement, see HxUIObject_StopAllUIAnimations): base behaviour, then the same update.
void UHuxleyUIReferenceFrame::StopAllUIAnimations()
{
	Super::StopAllUIAnimations();							// 0x10CF9080 (UUIObject::StopAllUIAnimations, now a real engine virtual)
	HxUpdateExternalFrameScenes(FrameName);
}

// 0x11208130  vtable +364 (slot 91) UUIScreenObject::GetPosition(Face, OutputType, bZeroOrigin, bIgnoreDockPadding), returns a float.
// In game, with a reference frame of the same name: when the scene client has a render viewport the reference frame's scene is brought
// up to date first (UpdateScene, vtable +416 = slot 104), and the reference frame's own position is returned in EVALPOS_PixelViewport
// (1) whatever OutputType was asked for. Otherwise the base GetPosition (0x10D115A0) answers; the exe passes FALSE for
// bIgnoreDockPadding there instead of forwarding it (the 4th stack argument is never read).
FLOAT UHuxleyUIExternalFrame::GetPosition(BYTE Face, BYTE OutputType, UBOOL bZeroOrigin, UBOOL bIgnoreDockPadding) const	// PORT3240: const so it overrides UUIScreenObject::GetPosition (it never did; docked windows ignored their reference frame)
{
	if (GIsGame)
	{
		UHuxleyUIReferenceFrame* Reference = HxFindReferenceFrame(FrameName);
		if (Reference)
		{
			if (HXUI_RAW(void*, UUIRoot::GetSceneClient(), 0x4C))			// UUISceneClient::RenderViewport; no NULL test of the client
			{
				Reference->GetScene()->UpdateScene();						// vtable +416
			}
			return Reference->GetPosition(Face, EVALPOS_PixelViewport, FALSE, FALSE);	// vtable +364 in the exe
		}
	}
	return UUIContainer::GetPosition(Face, OutputType, bZeroOrigin, FALSE);	// 0x10D115A0
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIInputBindingList   (BindingLabel +0x680, KeyBinder +0x684, KeyBinder_Secondary +0x688, Profile +0x68C, NoKey +0x69C,
	Category +0x6A8; UUIList::Items at +0x618). The IUIDataStorePublisher subobject is at +0x44C.
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11208900  IUIDataStorePublisher interface slot 6 (+24) SaveSubscriberValue (the exe's `this` is the interface subobject).
// Copies the keys shown by the binders back into the profile's key bindings: for each list row, the primary binder's key into
// Keys[0] and the secondary binder's key into Keys[1] of the binding the binder points at (KeyIndex). Always returns TRUE.
// The secondary binder is not NULL-tested (a row without one crashes, as in the exe); BindingIndex is ignored.
UBOOL UHuxleyUIInputBindingList::SaveSubscriberValue(TArray<UUIDataStore*>& out_BoundDataStores, INT BindingIndex)
{
	if (Profile)
	{
		for (INT ElementIndex = 0; ElementIndex < Items.Num(); ElementIndex++)
		{
			UHuxleyUIInputBinder* Binder = Cast<UHuxleyUIInputBinder>(FindElementWidget(ElementIndex, FName(TEXT("InputBinder")), TRUE));	// vtable +824, 0x11206320
			UHuxleyUIInputBinder* Secondary = Cast<UHuxleyUIInputBinder>(FindElementWidget(ElementIndex, FName(TEXT("SecondaryInputBinder")), TRUE));
			if (Binder)
			{
				FKeyBinding& Binding = Profile->KeyBindings(Binder->KeyIndex);
				Binding.Keys[0] = Binder->BoundKey;
				Binding.Keys[1] = Secondary->BoundKey;
			}
		}
	}
	return TRUE;
}

// 0x112089F0  vtable +840 (slot 210) native GetInvalidBinding. Only the FIRST InputBinder row is looked at: if neither it nor its
// coupled (secondary) binder has a key, the friendly name of its key binding is returned; otherwise (or with no profile / no binder)
// the empty string. The coupled binder is not NULL-tested.
FString UHuxleyUIInputBindingList::GetInvalidBinding()
{
	if (Profile)
	{
		for (INT ElementIndex = 0; ElementIndex < Items.Num(); ElementIndex++)
		{
			UHuxleyUIInputBinder* Binder = Cast<UHuxleyUIInputBinder>(FindElementWidget(ElementIndex, FName(TEXT("InputBinder")), TRUE));	// vtable +824
			if (Binder)
			{
				UHuxleyUIInputBinder* Coupled = Binder->CoupledBinder;
				if (Binder->BoundKey != NAME_None || Coupled->BoundKey != NAME_None)
				{
					break;
				}
				return Profile->KeyBindings(Binder->KeyIndex).FriendlyName;
			}
		}
	}
	return FString(TEXT(""));
}

// 0x112081B0  non-virtual (name is mine; also called by the profile's UpdateBindingLists and at the end of RefreshListData).
// In game, with a profile: sets the caption of every row's primary binder and of its coupled binder to the name of the key it is
// bound to, or to NoKey when it has none.
void UHuxleyUIInputBindingList::UpdateBinderCaptions()
{
	if (GIsGame && Profile)
	{
		for (INT ElementIndex = 0; ElementIndex < Items.Num(); ElementIndex++)
		{
			UHuxleyUIInputBinder* Binder = Cast<UHuxleyUIInputBinder>(FindElementWidget(ElementIndex, FName(TEXT("InputBinder")), TRUE));	// vtable +824
			if (Binder)
			{
				// The exe compares two empty string literals before taking the name (always true); effectively: key name if bound.
				FString KeyText;
				if (Binder->BoundKey != NAME_None)
				{
					KeyText = HxGetKeyDisplayName(Binder->BoundKey);			// 0x10A87320 (key display name map)
				}
				if (appStricmp(*KeyText, TEXT("")) == 0)
				{
					KeyText = NoKey;
				}
				Binder->SetCaption(KeyText);								// vtable +708 (UUILabelButton::SetCaption)

				UHuxleyUIInputBinder* Coupled = Binder->CoupledBinder;
				if (Coupled)
				{
					FString CoupledText;
					if (Coupled->BoundKey != NAME_None)
					{
						CoupledText = HxGetKeyDisplayName(Coupled->BoundKey);	// 0x10A87320
					}
					if (appStricmp(*CoupledText, TEXT("")) == 0)
					{
						CoupledText = NoKey;
					}
					Coupled->SetCaption(CoupledText);
				}
			}
		}
	}
}

// 0x112083F0  non-virtual (name is mine). Called when KeyBindingIndex was bound to Key: every OTHER binder of this list (primary and
// coupled) that already holds Key loses it, and the friendly name of the (last) binding it was taken from is returned as "[Name] ".
// Rows only conflict within compatible categories: a binding of category 1-2 only clears lists of category <= 2, one of category 3
// only lists of category 0 or 3; other categories clear everywhere. An empty string means nothing was taken from this list.
FString UHuxleyUIInputBindingList::ClearDuplicatedKey(INT KeyBindingIndex, FName Key)
{
	FString TakenFrom(TEXT(""));

	const BYTE BindingCategory = Profile->KeyBindings(KeyBindingIndex).Category;
	if (BindingCategory > 0)
	{
		if (BindingCategory <= 2)
		{
			if (Category > 2)
			{
				return TakenFrom;
			}
		}
		else if (BindingCategory == 3)
		{
			if (Category != 0 && Category != 3)
			{
				return TakenFrom;
			}
		}
	}

	for (INT ElementIndex = 0; ElementIndex < Items.Num(); ElementIndex++)
	{
		UHuxleyUIInputBinder* Binder = Cast<UHuxleyUIInputBinder>(FindElementWidget(ElementIndex, FName(TEXT("InputBinder")), TRUE));	// vtable +824
		if (Binder)
		{
			if (Binder->KeyIndex != KeyBindingIndex && Binder->BoundKey == Key)
			{
				TakenFrom = Profile->KeyBindings(Binder->KeyIndex).FriendlyName;
				Binder->BoundKey = NAME_None;
			}

			UHuxleyUIInputBinder* Coupled = Binder->CoupledBinder;
			if (Coupled)
			{
				if (Coupled->KeyIndex != KeyBindingIndex && Coupled->BoundKey == Key)
				{
					TakenFrom = Profile->KeyBindings(Coupled->KeyIndex).FriendlyName;
					Coupled->BoundKey = NAME_None;
				}
				// the primary may have kept Key (its own binding is the new one): then the coupled copy goes too
				if (Binder->BoundKey == Key && Coupled->BoundKey == Key)
				{
					Coupled->BoundKey = NAME_None;
				}
			}
		}
	}

	if (TakenFrom.Len() > 0)
	{
		TakenFrom = FString(TEXT("[")) + TakenFrom + FString(TEXT("] "));
	}
	return TakenFrom;
}

// 0x11209A30  vtable +744 (slot 186) UUIList::RefreshListData override (does not call the base; bResolveDataSource is ignored; returns TRUE).
// In game, with a local player: finds the profile (Player->Actor->OnlinePlayerData->ProfileProvider->Profile, not NULL-tested after the
// Cast), registers this list with it (3 or more lists means stale ones: the registry is reset to just this list), then adds one row
// per key binding of this list's Category and wires the row's label and binders: label = FriendlyName, binder KeyIndex / OnKeyBound
// delegate (target this) / BoundKey = Keys[0] (primary) and Keys[1] (secondary), and the two binders point at each other.
// Finally refreshes the binder captions.
UBOOL UHuxleyUIInputBindingList::RefreshListData(UBOOL bResolveDataSource)
{
	ClearElements();													// vtable +768 (slot 192)

	if (GIsGame)
	{
		ULocalPlayer* Player = GetPlayerOwner(INDEX_NONE);				// 0x10CEF4B0
		if (Player)
		{
			Profile = Cast<UHuxleyProfileSettings>(Player->Actor->OnlinePlayerData->ProfileProvider->Profile);	// 0x111C5D10
			if (Profile->BindingLists.AddUniqueItem(this) >= 3)			// 0x111F4080
			{
				Profile->BindingLists.Empty();
				Profile->BindingLists.AddUniqueItem(this);
			}

			for (INT BindingIndex = 0; BindingIndex < Profile->KeyBindings.Num(); BindingIndex++)	// Num re-read every pass
			{
				if (Category == Profile->KeyBindings(BindingIndex).Category)
				{
					const INT ElementIndex = InsertElement(BindingIndex, INDEX_NONE, FALSE);	// vtable +752 (slot 188)
					FKeyBinding& Binding = Profile->KeyBindings(BindingIndex);

					UUILabel* Label = Cast<UUILabel>(FindElementWidget(ElementIndex, FName(TEXT("BindingLabel")), TRUE));	// 0x111E5740
					if (Label)
					{
						Label->SetValue(Binding.FriendlyName);			// vtable +704
					}

					UHuxleyUIInputBinder* Binder = Cast<UHuxleyUIInputBinder>(FindElementWidget(ElementIndex, FName(TEXT("InputBinder")), TRUE));
					if (Binder)
					{
						Binder->KeyIndex = BindingIndex;
						if (FName(TEXT("OnKeyBound")) != NAME_None)
						{
							Binder->__OnKeyBound__Delegate.Object = this;
							Binder->__OnKeyBound__Delegate.FunctionName = FName(TEXT("OnKeyBound"));
						}
						else
						{
							Binder->__OnKeyBound__Delegate.Object = NULL;
							Binder->__OnKeyBound__Delegate.FunctionName = NAME_None;
						}
						Binder->BoundKey = Binding.Keys[0];
					}

					UHuxleyUIInputBinder* Secondary = Cast<UHuxleyUIInputBinder>(FindElementWidget(ElementIndex, FName(TEXT("SecondaryInputBinder")), TRUE));
					if (Secondary)
					{
						Secondary->KeyIndex = BindingIndex;
						if (FName(TEXT("OnKeyBound")) != NAME_None)
						{
							Secondary->__OnKeyBound__Delegate.Object = this;
							Secondary->__OnKeyBound__Delegate.FunctionName = FName(TEXT("OnKeyBound"));
						}
						else
						{
							Secondary->__OnKeyBound__Delegate.Object = NULL;
							Secondary->__OnKeyBound__Delegate.FunctionName = NAME_None;
						}
						Secondary->BoundKey = Binding.Keys[1];
						if (Binder)
						{
							Secondary->CoupledBinder = Binder;
							Binder->CoupledBinder = Secondary;
						}
					}
				}
			}

			UpdateBinderCaptions();										// 0x112081B0
		}
	}
	return TRUE;
}

// 0x11209D30  vtable +832 (slot 208, new; script event OnKeyBound delegate target). A key was bound to binding InKeyIndex: unless it was
// cleared (NAME_None), every list of the profile releases the key from its other bindings, the profile script is warned with the
// names of the bindings that lost it (event is fired even when the text is empty), and all binder captions are refreshed.
void UHuxleyUIInputBindingList::OnKeyBound(INT InKeyIndex, FName InNewKey)
{
	FString Message(TEXT(""));
	if (InNewKey != NAME_None)
	{
		Message = Profile->ClearDuplicatedKeys(InKeyIndex, InNewKey);	// 0x11209920 (Profile is not NULL-tested)
		Profile->eventDuplicatedBindingDetectedWarning(Message);		// 0x111F4380
		Profile->UpdateBindingLists();									// 0x112098F0
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyProfileSettings   (KeyBindings +0x88, 48-byte elements; BindingLists +0xA0)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x112098F0  non-virtual (name is mine). Refreshes the binder captions of every registered key binding list.
void UHuxleyProfileSettings::UpdateBindingLists()
{
	for (INT ListIndex = 0; ListIndex < BindingLists.Num(); ListIndex++)	// Num re-read every pass
	{
		BindingLists(ListIndex)->UpdateBinderCaptions();				// 0x112081B0
	}
}

// 0x11209920  non-virtual (name is mine). The concatenated ClearDuplicatedKey results of every registered list.
FString UHuxleyProfileSettings::ClearDuplicatedKeys(INT KeyBindingIndex, FName Key)
{
	FString Result(TEXT(""));
	for (INT ListIndex = 0; ListIndex < BindingLists.Num(); ListIndex++)
	{
		Result += BindingLists(ListIndex)->ClearDuplicatedKey(KeyBindingIndex, Key);	// 0x112083F0, += is 0x1090B420
	}
	return Result;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUICheckBox / UHuxleyUIRadioButton   (GroupName +0x4DC; UUICheckbox::bIsChecked at +0x4D8 bit 0)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11209160  vtable +536 (slot 134) UUIScreenObject::ProcessInputKey. After the checkbox handled the key: on release of the
// Clicked / ShowContextMenu alias, every checkbox of the scene in this checkbox's (non NAME_None) group, this one included, is set to
// the OPPOSITE of this checkbox's CURRENT state (re-read each time: setting this one flips it), then this checkbox is set the same way.
UBOOL UHuxleyUICheckBox::ProcessInputKey(const FSubscribedInputEventParameters& EventParms)
{
	const UBOOL bResult = UUICheckbox::ProcessInputKey(EventParms);		// 0x10D16810
	if (bResult)
	{
		FName Alias;
		if (TranslateKey(EventParms, Alias)		// 0x10CFCF80
			&& (Alias == UIKEY_Clicked || Alias == UIKEY_ShowContextMenu)
			&& EventParms.EventType == IE_Released)
		{
			TArray<UUIObject*> Widgets = GetScene()->GetChildren(TRUE);	// vtable +384, 0x10D029F0
			for (INT WidgetIndex = 0; WidgetIndex < Widgets.Num(); WidgetIndex++)
			{
				UHuxleyUICheckBox* CheckBox = Cast<UHuxleyUICheckBox>(Widgets(WidgetIndex));		// 0x11206920
				if (CheckBox && GroupName != NAME_None && CheckBox->GroupName == GroupName)
				{
					CheckBox->SetValue(!bIsChecked, EventParms.PlayerIndex);	// 0x10CFE860
				}
			}
			SetValue(!bIsChecked, EventParms.PlayerIndex);
		}
	}
	return bResult;
}

// 0x112092B0  vtable +536 (slot 134) UUIScreenObject::ProcessInputKey. Radio behaviour: on release of the Clicked / ShowContextMenu alias,
// every radio button of the scene in this one's (non NAME_None) group, this one included, is set to FALSE, then this one is set to TRUE.
UBOOL UHuxleyUIRadioButton::ProcessInputKey(const FSubscribedInputEventParameters& EventParms)
{
	const UBOOL bResult = UUICheckbox::ProcessInputKey(EventParms);		// 0x10D16810
	if (bResult)
	{
		FName Alias;
		if (TranslateKey(EventParms, Alias)
			&& (Alias == UIKEY_Clicked || Alias == UIKEY_ShowContextMenu)
			&& EventParms.EventType == IE_Released)
		{
			TArray<UUIObject*> Widgets = GetScene()->GetChildren(TRUE);
			for (INT WidgetIndex = 0; WidgetIndex < Widgets.Num(); WidgetIndex++)
			{
				UHuxleyUIRadioButton* Radio = Cast<UHuxleyUIRadioButton>(Widgets(WidgetIndex));	// 0x11206980
				if (Radio && GroupName != NAME_None && Radio->GroupName == GroupName)
				{
					Radio->SetValue(FALSE, EventParms.PlayerIndex);
				}
			}
			SetValue(TRUE, EventParms.PlayerIndex);
		}
	}
	return bResult;
}
#endif

/*-----------------------------------------------------------------------------
	Widget creators.  Shape shared by all of them: pick the class (member, or a default after a log line), create the widget from the
	archetype's member of the same name, store it, add it as child 0 (check), mark it protected (SetPrivateBehavior(0x388) =
	PRIVATE_Protected | PRIVATE_NotDockable, recursive).
	QUIRK: every "NULL ...Class detected" Logf below has a %s in the format and no argument in the exe (the vararg is read from
	whatever is on the stack); reproduced as written, it is only reached when the class member is NULL.
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11208B00  vtable +708 (slot 177, new; shared by UHuxleyUIIndexImage, UHuxleyUIArrayImage, UHuxleyUIBattleFieldLink; name is mine).
// Creates the child image once, stretched over the whole widget (all four faces percentage of owner: 0, 0, 1, 1).
void UHuxleyUIIndexImage::InitializeImage()
{
	if (Image == NULL)
	{
		UClass* WidgetClass = ImageClass;
		if (WidgetClass == NULL)
		{
			GWarn->Logf((EName)760, TEXT("NULL ImageClass detected for '%s'.  Defaulting to Engine.UIImage"));	// 0x1096BA00, see QUIRK above
			WidgetClass = UUIImage::StaticClass();
		}
		Image = Cast<UUIImage>(CreateWidget(this, WidgetClass, HxGetArchetype<UHuxleyUIIndexImage>(this)->Image, FName(TEXT("Image"))));	// 0x10D11090, 0x111ED030
		check(Image != NULL);											// .\Src\HuxleyUI.cpp:8967
		if (Image)
		{
			// 0x10C32D00: ScaleType[Face] = 5 (EVALPOS_PercentageOwner) for the four faces, byte store at Position+16+Face
			((BYTE*)&Image->Position)[16 + UIFACE_Left] = EVALPOS_PercentageOwner;
			((BYTE*)&Image->Position)[16 + UIFACE_Top] = EVALPOS_PercentageOwner;
			((BYTE*)&Image->Position)[16 + UIFACE_Right] = EVALPOS_PercentageOwner;
			((BYTE*)&Image->Position)[16 + UIFACE_Bottom] = EVALPOS_PercentageOwner;
			Image->SetPosition(0.0f, (BYTE)UIFACE_Left, (BYTE)EVALPOS_PercentageOwner, FALSE);		// 0x10D02C30
			Image->SetPosition(0.0f, (BYTE)UIFACE_Top, (BYTE)EVALPOS_PercentageOwner, FALSE);
			Image->SetPosition(1.0f, (BYTE)UIFACE_Right, (BYTE)EVALPOS_PercentageOwner, FALSE);
			Image->SetPosition(1.0f, (BYTE)UIFACE_Bottom, (BYTE)EVALPOS_PercentageOwner, FALSE);
			check(InsertChild(Image, 0, FALSE) != INDEX_NONE);							// .\Src\HuxleyUI.cpp:8981 "InsertChild(Image, 0, FALSE) != INDEX_NONE"
			Image->SetPrivateBehavior(0x388, TRUE, TRUE);				// 0x10CF1670
		}
	}
}

// 0x11208D20  vtable +704 (slot 176, new; name is mine). Creates the colour box and the hue selector once and docks them: the box fills
// the panel (all four faces docked to the panel's), with a -0.8 padding on its right face (pixel-scene type 2); the selector fills the
// panel except that its left face is docked to the box's right face.
void UHuxleyUIColorPanel::InitializeChildWidgets()
{
	if (ColorBox2D == NULL)
	{
		UClass* WidgetClass = ColorBox2DClass;
		if (WidgetClass == NULL)
		{
			GWarn->Logf((EName)760, TEXT("NULL ColorBox2DClass detected for '%s'.  Defaulting to HuxleyGame.UHuxleyUIColorBox2D"));	// see QUIRK above
			WidgetClass = UHuxleyUIColorBox2D::StaticClass();
		}
		ColorBox2D = Cast<UHuxleyUIColorBox2D>(CreateWidget(this, WidgetClass, HxGetArchetype<UHuxleyUIColorPanel>(this)->ColorBox2D, FName(TEXT("ColorBox2D"))));	// 0x112064A0
		ColorBox2D->SetDockTarget(UIFACE_Top, this, UIFACE_Top);		// vtable +564 (slot 141)
		ColorBox2D->SetDockTarget(UIFACE_Bottom, this, UIFACE_Bottom);
		ColorBox2D->SetDockTarget(UIFACE_Left, this, UIFACE_Left);
		ColorBox2D->SetDockTarget(UIFACE_Right, this, UIFACE_Right);
		ColorBox2D->SetDockPadding(UIFACE_Right, -0.8f, 2, FALSE);		// vtable +568 (slot 142)
		check(InsertChild(ColorBox2D, 0, FALSE) != INDEX_NONE);								// .\Src\HuxleyUI.cpp:9637 "InsertChild(ColorBox2D, 0, FALSE) != INDEX_NONE"
		ColorBox2D->SetPrivateBehavior(0x388, TRUE, TRUE);
	}

	if (ColorSelector == NULL)
	{
		UClass* WidgetClass = ColorSelectorClass;
		if (WidgetClass == NULL)
		{
			GWarn->Logf((EName)760, TEXT("NULL ColorSelectorClass detected for '%s'.  Defaulting to HuxleyGame.UHuxleyUIHueSlider"));	// see QUIRK above
			WidgetClass = UHuxleyUIHueSlider::StaticClass();
		}
		ColorSelector = Cast<UHuxleyUIColorSelector>(CreateWidget(this, WidgetClass, HxGetArchetype<UHuxleyUIColorPanel>(this)->ColorSelector, FName(TEXT("ColorSelector"))));	// 0x112066E0
		ColorSelector->SetDockTarget(UIFACE_Top, this, UIFACE_Top);
		ColorSelector->SetDockTarget(UIFACE_Bottom, this, UIFACE_Bottom);
		ColorSelector->SetDockTarget(UIFACE_Left, ColorBox2D, UIFACE_Right);
		ColorSelector->SetDockTarget(UIFACE_Right, this, UIFACE_Right);
		check(InsertChild(ColorSelector, 0, FALSE) != INDEX_NONE);								// .\Src\HuxleyUI.cpp:9665 "InsertChild(ColorSelector, 0, FALSE) != INDEX_NONE"
		ColorSelector->SetPrivateBehavior(0x388, TRUE, TRUE);
	}
}

// 0x1120A790  vtable +712 (slot 178, new; name is mine). Creates the hue slider once, docked to all four faces of this widget.
void UHuxleyUIHueSlider::InitializeSliderWidget()
{
	if (HueSlider == NULL)
	{
		UClass* WidgetClass = SliderClass;
		if (WidgetClass == NULL)
		{
			GWarn->Logf((EName)760, TEXT("NULL SliderClass detected for '%s'.  Defaulting to Engine.UISlider"));	// see QUIRK above
			WidgetClass = UUISlider::StaticClass();
		}
		HueSlider = Cast<UUISlider>(CreateWidget(this, WidgetClass, HxGetArchetype<UHuxleyUIHueSlider>(this)->HueSlider, FName(TEXT("HueSlider"))));	// 0x111ED4B0
		HueSlider->SetDockTarget(UIFACE_Top, this, UIFACE_Top);
		HueSlider->SetDockTarget(UIFACE_Bottom, this, UIFACE_Bottom);
		HueSlider->SetDockTarget(UIFACE_Left, this, UIFACE_Left);
		HueSlider->SetDockTarget(UIFACE_Right, this, UIFACE_Right);
		check(InsertChild(HueSlider, 0, FALSE) != INDEX_NONE);								// .\Src\HuxleyUI.cpp:9726 "InsertChild(HueSlider, 0, FALSE) != INDEX_NONE"
		HueSlider->SetPrivateBehavior(0x388, TRUE, TRUE);
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleySceneDataStore
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11209770  vtable +320 (slot 80) UUIDataStore::InitializeDataStore override. Runs the scene data store initialisation (0x10D4B1A0: creates a
// UUIDynamicFieldProvider SceneDataProvider if there is none and runs its InitializeRuntimeFields), then REPLACES the provider with a
// UHuxleyUIDynamicFieldProvider (the first one is just dropped) and initialises that. In game, or when providers exist already, the data
// provider list is emptied; otherwise (editor, empty list) one UHuxleyUIDynamicDataProvider is constructed for every class name of
// DataProviderClasses (class loaded by name, no NULL / validity test besides the IsChildOf check inside ConstructObject).
void UHuxleySceneDataStore::InitializeDataStore()
{
	USceneDataStore::InitializeDataStore();								// 0x10D4B1A0

	SceneDataProvider = ConstructObject<UHuxleyUIDynamicFieldProvider>(UHuxleyUIDynamicFieldProvider::StaticClass(), this);	// 0x112093F0
	SceneDataProvider->InitializeRuntimeFields();						// vtable +364 (slot 91)

	if (GIsGame || DataProviders.Num() != 0)
	{
		DataProviders.Empty();
	}
	else
	{
		for (INT ClassIndex = 0; ClassIndex < DataProviderClasses.Num(); ClassIndex++)	// Num re-read every pass
		{
			UClass* ProviderClass = LoadClass<UObject>(NULL, *DataProviderClasses(ClassIndex), NULL, LOAD_None, NULL);	// 0x109AE090
			UHuxleyUIDynamicDataProvider* Provider = ConstructObject<UHuxleyUIDynamicDataProvider>(ProviderClass, this);		// 0x111FABD0
			DataProviders.AddItem(Provider);
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyBattleInfoPanel   (flag bFirstInitialize at +0x474 bit 4; DefaultChildrenBounds[8] at +0x49C, 28 bytes each)
	The three virtuals at slots 178-180 (+712 / +716 / +720) are called through this panel's vtable although the first two never use
	`this` (0x111E3880 is documented in slice 03, 0x111DAFD0 is the same style lookup as the tail below, applied to a label).
-----------------------------------------------------------------------------*/

// 3240-only engine code (Port3240_ui.cpp)
extern UBOOL Port3240_UITextStyleOverride_SetDrawColor(void* This, const FLinearColor* Color);	// 0x10E93560
extern UBOOL Port3240_UITextStyleOverride_SetAlignment(void* This, INT Orientation, FLOAT Alignment);	// 0x10E93B90

#if RECOMP_PENDING_DECLS
// 0x111DAFD0  vtable +716 (slot 179, new; name is mine). NOT in huxleyui.tags.tsv (assign.tsv: "unattributed", 127 bytes), written here because
// the function above calls it and no other slice owns it. `retn 10h`, never reads `this`. Gives the label's string the named style of the
// scene's active skin when that style exists, has a style id and differs from the current one, flagging the scene for a style refresh.
void UHuxleyBattleInfoPanel::SetLabelStyleByName(UUILabel* Label, UUIScene* Scene, FName StyleTag)
{
	if (Label && Scene)
	{
		UUIStyle* Style = Scene->GetActiveSkin()->FindStyle(StyleTag);		// 0x10CEB040, 0x10E97D40
		if (Style && (HXUI_RAW(INT, Style, 0x44) | HXUI_RAW(INT, Style, 0x48) | HXUI_RAW(INT, Style, 0x4C) | HXUI_RAW(INT, Style, 0x50))
			&& Label->StringRenderComponent)							// UUILabel +0x484
		{
			void* StringStyleReference = (BYTE*)Label->StringRenderComponent + 0x148;	// UUIComp_DrawString::StringStyle
			if (((FUIStyleReference*)StringStyleReference)->GetResolvedStyle(NULL, NULL) != Style)	// 0x10E9C890
			{
				if (((FUIStyleReference*)StringStyleReference)->SetStyle(Style))				// 0x10E9C6B0
				{
					Scene->bRefreshWidgetStyles = TRUE;					// +0x1E4 |= 0x10
				}
			}
		}
	}
}

// Creates one UUILabel child exactly like the exe does for each of the six labels: widget from the archetype's member, stored into the
// member BEFORE InsertChild (reference parameter), child 0, protected, default bounds, style by name.
// The exe inlines this per label (its check text names the member, e.g. "InsertChild(MapNameLabel, 0, FALSE) != INDEX_NONE").
#define HX_CREATE_BATTLEINFO_LABEL(Member, LabelClass, Template, WidgetName, OwnerScene, BoundsIndex) \
	Member = CastChecked<UUILabel>(CreateWidget(this, LabelClass, Template, FName(WidgetName)));	/* PORT3240: retail 0x111ED270 = CastChecked<UUILabel> */ \
	check(InsertChild(Member, 0, FALSE) != INDEX_NONE); \
	Member->SetPrivateBehavior(0x388, TRUE, TRUE); \
	SetChildPosition(Member, DefaultChildrenBounds[BoundsIndex]);	/* vtable +712 (0x111E3880) */ \
	SetLabelStyleByName(Member, OwnerScene, FName(TEXT("DHuxTextFrameMain")));	/* vtable +716 (0x111DAFD0) */

// 0x11209DF0  vtable +720 (slot 180, new; name is mine; `retn 8`: the second argument is not used). Called with the owning scene.
// On the first initialisation of the panel (bFirstInitialize): creates, if still missing, the six labels (map name, game type title and
// value, player count title and value, minimum level) and the two array images (occupation and win status, each followed by the script
// event that initialises it), then makes the panel's background image use the "DHuxImgFrame2IconChamfer" style of the active skin when
// that style exists, has a style id and differs from the current one, flagging the scene for a style refresh.
void UHuxleyBattleInfoPanel::InitializeChildWidgets(UUIScene* OwnerScene, INT Unused)
{
	if (bFirstInitialize)
	{
		UClass* ImageClassPtr = UHuxleyUIArrayImage::StaticClass();		// lazily 0x123F11AC
		UClass* LabelClass = UUILabel::StaticClass();					// lazily 0x123DC794 (Engine)

		if (MapNameLabel == NULL)
		{
			HX_CREATE_BATTLEINFO_LABEL(MapNameLabel, LabelClass, HxGetArchetype<UHuxleyBattleInfoPanel>(this)->MapNameLabel, TEXT("MapNameLabel"), OwnerScene, 0);
			if (UUIComp_DrawString* NameString = MapNameLabel->StringRenderComponent)	// UUILabel +0x484 (the exe tests it after the style call)
			{
				// yellow (1, 1, 0, 1), centred both ways, as customisation of the string style (FUITextStyleOverride at +0x104)
				const FLinearColor NameColor(1.0f, 1.0f, 0.0f, 1.0f);
				Port3240_UITextStyleOverride_SetDrawColor((BYTE*)NameString + 0x104, &NameColor);	// 0x10E93560
				Port3240_UITextStyleOverride_SetAlignment((BYTE*)NameString + 0x104, 0, 0.5f);		// 0x10E93B90
				Port3240_UITextStyleOverride_SetAlignment((BYTE*)NameString + 0x104, 1, 0.5f);
			}
		}
		if (GameTypeTitleLabel == NULL)
		{
			HX_CREATE_BATTLEINFO_LABEL(GameTypeTitleLabel, LabelClass, HxGetArchetype<UHuxleyBattleInfoPanel>(this)->GameTypeTitleLabel, TEXT("GameTypeTitleLabel"), OwnerScene, 1);
		}
		if (GameTypeLabel == NULL)
		{
			HX_CREATE_BATTLEINFO_LABEL(GameTypeLabel, LabelClass, HxGetArchetype<UHuxleyBattleInfoPanel>(this)->GameTypeLabel, TEXT("GameTypeLabel"), OwnerScene, 2);
		}
		if (PlayerCountTitleLabel == NULL)
		{
			HX_CREATE_BATTLEINFO_LABEL(PlayerCountTitleLabel, LabelClass, HxGetArchetype<UHuxleyBattleInfoPanel>(this)->PlayerCountTitleLabel, TEXT("PlayerCountTitleLabel"), OwnerScene, 3);
		}
		if (PlayerCountLabel == NULL)
		{
			HX_CREATE_BATTLEINFO_LABEL(PlayerCountLabel, LabelClass, HxGetArchetype<UHuxleyBattleInfoPanel>(this)->PlayerCountLabel, TEXT("PlayerCountLabel"), OwnerScene, 4);
		}
		if (MinLevelLabel == NULL)
		{
			HX_CREATE_BATTLEINFO_LABEL(MinLevelLabel, LabelClass, HxGetArchetype<UHuxleyBattleInfoPanel>(this)->MinLevelLabel, TEXT("MinLevelLabel"), OwnerScene, 5);
		}

		if (OccupationStatusImage == NULL)
		{
			OccupationStatusImage = CastChecked<UHuxleyUIArrayImage>(CreateWidget(this, ImageClassPtr, HxGetArchetype<UHuxleyBattleInfoPanel>(this)->OccupationStatusImage, FName(TEXT("OccupationStatusImage"))));	// 0x112094D0
			check(InsertChild(OccupationStatusImage, 0, FALSE) != INDEX_NONE);							// .\Src\HuxleyUI.cpp:9382
			OccupationStatusImage->SetPrivateBehavior(0x388, TRUE, TRUE);
			SetChildPosition(OccupationStatusImage, DefaultChildrenBounds[6]);	// vtable +712
			eventInitOccupationStatusImage();
		}
		if (WinStatusImage == NULL)
		{
			WinStatusImage = CastChecked<UHuxleyUIArrayImage>(CreateWidget(this, ImageClassPtr, HxGetArchetype<UHuxleyBattleInfoPanel>(this)->WinStatusImage, FName(TEXT("WinStatusImage"))));
			check(InsertChild(WinStatusImage, 0, FALSE) != INDEX_NONE);							// .\Src\HuxleyUI.cpp:9396
			WinStatusImage->SetPrivateBehavior(0x388, TRUE, TRUE);
			SetChildPosition(WinStatusImage, DefaultChildrenBounds[7]);
			eventInitWinStatusImage();
		}

		UUIStyle* Style = OwnerScene->GetActiveSkin()->FindStyle(FName(TEXT("DHuxImgFrame2IconChamfer")));	// 0x10CEB040, 0x10E97D40
		if (Style && (HXUI_RAW(INT, Style, 0x44) | HXUI_RAW(INT, Style, 0x48) | HXUI_RAW(INT, Style, 0x4C) | HXUI_RAW(INT, Style, 0x50))	// style id (16 bytes) not zero
			&& BackgroundImageComponent)
		{
			void* ImageStyleReference = (BYTE*)BackgroundImageComponent + 0xDC;		// UUIComp_DrawImage::ImageStyle in the exe layout
			if (((FUIStyleReference*)ImageStyleReference)->GetResolvedStyle(NULL, NULL) != Style)	// 0x10E9C890
			{
				if (((FUIStyleReference*)ImageStyleReference)->SetStyle(Style))			// 0x10E9C6B0
				{
					OwnerScene->bRefreshWidgetStyles = TRUE;							// +0x1E4 |= 0x10
				}
			}
		}
	}
}
#endif
