// HuxleyUI_09.cpp - huxleyui.cpp reconstruction, slice 09 (functions idx 368-439 of huxleyui.tags.tsv,
// 0x111F37C0 - 0x111F64B0, huxleyui.c lines 14916-16830, 72 functions).
//
// 26 hand-written functions below; the other 46 are generated (IMPLEMENT_CLASS pieces, event wrappers, destructors,
// adjustor thunks, TArray/struct template instantiations) and are only listed in HuxleyUI_09.NOTES.md.
//
// Many functions here are IUIDataStoreSubscriber / IUIListElementProvider interface thunks: the exe's `this` is the interface
// subobject (the generated headers hide it), so the member functions below are called on the full object; the comments give the
// interface slot. Slot numbering of the subscriber interface in the exe (no destructor slot): 0 GetUObjectInterface,
// 1 SetDataStoreBinding, 2 GetDataStoreBinding, 3 RefreshSubscriberValue, 4 GetBoundDataStores, 5 ClearBoundDataStores,
// 6 SaveSubscriberValue (publisher).
//
// Member names follow recomp\Inc as regenerated after the 2026-11-18 layout audit; the offsets in comments are the exe's.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	Engine routines and globals this slice uses that the reference headers do not have in this form.
	__fastcall(ecx, edx_unused, ...) stands in for __thiscall on free declarations; nothing here is linked.
-----------------------------------------------------------------------------*/

// Huxley-added UI action key names, created by 0x10C42EA0 next to UIKEY_Clicked (0x123DC268) ("PrevText" / "NextText").
extern FName UIKEY_PrevText;			// 0x123DC290
extern FName UIKEY_NextText;			// 0x123DC298

// UUIComp_DrawStringEditbox::SetUserText-like helper (0x10D5AF50): stores the text into UserText (+0x1A0 in the layouts, +0xD0 in the
// exe's component), clamps the caret, clears the selection and calls vtable +308 (ReapplyFormatting). Returns 0 when the text is unchanged
// (case-insensitive compare, as in the exe).
// 0x10D5AE80: UUIComp_DrawStringEditbox::SetCaretPosition(INT NewPosition, UBOOL bExtendSelection)

// vtable +308 of UUIComp_DrawString (slot 77): forwards its four arguments to Owner->RequestSceneUpdate (owner vtable +404) after
// setting a dirty bit (+360 |= 4). The reference headers call it ReapplyFormatting() without arguments; the 3240 exe passes (0, 1, 0, 0).
typedef void (__thiscall *FHxCompSlot77)(UUIComp_DrawString* Comp, UBOOL bDockingStackChanged, UBOOL bPositionsChanged, UBOOL bNavLinksOutdated, UBOOL bWidgetStylesChanged);
static FORCEINLINE void HxStringComp_ReapplyFormatting(UUIComp_DrawString* Comp, UBOOL bA, UBOOL bB, UBOOL bC, UBOOL bD)
{
	// retail slot 77 (+308) = UUIComp_DrawString::ReapplyFormatting; ours has it at slot 76 (77 = GetResolvedDataStores), so a named call.
	Comp->ReapplyFormatting(bA != 0, bB != 0, bC != 0, bD != 0);
}

// UUIString vtable +280 (slot 70): SetValue(const FString&, UBOOL) in 3240 (the reference has only the string).
typedef void (__thiscall *FHxUIStringSlot70)(UUIString* String, const FString& NewText, INT Flag);

// 0x10E97D60 is UUISkin::GetUISoundCue (reference name); 0x10CEB4D0 is UUIObject::GetActiveSkin (check(OwnerScene) at UnUIObjects.cpp:6523).

// 3240-only engine code (Port3240_ui.cpp)
extern UBOOL Port3240_UIEditbox_SetCaretPosition(UUIComp_DrawStringEditbox* Comp, INT NewCaretPosition, UBOOL bExtendSelection);	// 0x10D5AE80
extern UBOOL Port3240_UIEditbox_SetUserText(UUIComp_DrawStringEditbox* Comp, const FString& NewValue);	// 0x10D5AF50
// 0x111EC940 / 0x111EC9F0: the engine TMultiMap<FName, UObject*> members, called through the FMultiMap_Mirror
// 0x111EC9F0: TMap<FName,V>::GenerateKeyArray(TArray<FName>& out_Keys) on the 3240 map layout (16-byte pairs, key at +4)

// USkeletalMeshComponent (3240): AnimSets is a TArray at +0x258 (600); recomp\Inc has it as a 4-byte "array<AnimSet>" and every later
// member 8 bytes low (ForcedLodModel exe +0x294 / Inc +0x28C). Accessed by raw offset.
#define HX_SKMC_ANIMSETS(Comp)			(*(TArray<UAnimSet*>*)((BYTE*)(Comp) + 0x258))
#define HX_SKMC_FORCEDLODMODEL(Comp)	(*(INT*)((BYTE*)(Comp) + 0x294))

// UUILabel (3240): bHasValueChangeEvent is bit 0 of the dword at +0x48C (EngineLayouts3240.txt).
#define HX_LABEL_HASVALUECHANGEEVENT(Label)	((*(DWORD*)((BYTE*)(Label) + 0x48C) & 1) != 0)

// UUIResourceDataProvider vtable +316 (slot 79): IsProviderDisabled in later engines; the reference header has no such virtual.
typedef UBOOL (__thiscall *FHxProviderSlot79)(UObject* Provider);
static FORCEINLINE UBOOL HxResourceProvider_IsDisabled(UObject* Provider)
{
	return (*(FHxProviderSlot79*)(*(BYTE**)Provider + 316))(Provider);		// 64BIT: vtable slot size
}

// UAudioComponent (3240): bFinished is bit 0x4000 of the dword at +0x74 (EngineLayouts3240.txt; the reference header has no such member).
#define HX_AUDIO_FINISHED(Comp)		((*(DWORD*)((BYTE*)(Comp) + 0x74) & 0x4000) != 0)

/*-----------------------------------------------------------------------------
	UHuxleyUIIndexImage   (IUIDataStorePublisher at +0x44C; also the vtable of UHuxleyUIArrayImage / UHuxleyUIBattleFieldLink)
-----------------------------------------------------------------------------*/

// 0x111F37C0  publisher interface slot 6: SaveSubscriberValue. BindingIndex is ignored. Publishes the current Index as a string.
UBOOL UHuxleyUIIndexImage::SaveSubscriberValue(TArray<UUIDataStore*>& out_BoundDataStores, INT BindingIndex)
{
	FUIProviderScriptFieldValue FieldValue(EC_EventParm);	// 60 bytes zeroed, PropertyType = 0 (DATATYPE_Property)
	FieldValue.StringValue = appItoa(Index);				// 0x109707D0; interface +0x3C = object +0x488
	GetBoundDataStores(out_BoundDataStores);				// subscriber interface vtable +16
	return DataSource.SetBindingValue(FieldValue);			// 0x10E87D90 (interface +4 = object +0x450)
}

// 0x111F5B50  subscriber interface slot 3: RefreshSubscriberValue. Reads the bound value as "True"/"False"/an integer and forwards it to
// the script event SetValue(int) (0x111DBB50).
UBOOL UHuxleyUIIndexImage::RefreshSubscriberValue(INT BindingIndex)
{
	UBOOL bResult = FALSE;
	if (BindingIndex >= 100)
	{
		return ResolveDefaultDataBinding(BindingIndex);		// 0x10CF8F80
	}

	TScriptInterface<IUIDataStoreSubscriber> Subscriber(this);
	if (DataSource.ResolveMarkup(Subscriber))				// 0x10E8B5F0
	{
		FUIProviderFieldValue ResolvedValue(EC_EventParm);
		if (DataSource.GetBindingValue(ResolvedValue) && ResolvedValue.StringValue.Len() > 0)	// 0x10E87D00
		{
			INT NewIndex;
			if (ResolvedValue.StringValue == TEXT("True"))			// 0x109083A0: case-insensitive compare (the exe tests it twice)
			{
				NewIndex = 1;
			}
			else if (ResolvedValue.StringValue == TEXT("False"))
			{
				NewIndex = 0;
			}
			else
			{
				NewIndex = appAtoi(*ResolvedValue.StringValue);	// _wtoi
			}
			eventSetValue(NewIndex);							// 0x111DBB50
			bResult = TRUE;
		}
	}
	return bResult;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIEditBox_Chat
-----------------------------------------------------------------------------*/

// 0x111F38C0  slot 110 (+440): GetSupportedUIActionKeyNames. Super = UHuxleyUIEditBox (0x111F0850). Adds the history keys.
#if RECOMP_PENDING_DECLS
void UHuxleyUIEditBox_Chat::GetSupportedUIActionKeyNames(TArray<FName>& out_KeyNames)
{
	UHuxleyUIEditBox::GetSupportedUIActionKeyNames(out_KeyNames);
	out_KeyNames.AddItem(UIKEY_PrevText);
	out_KeyNames.AddItem(UIKEY_NextText);
}

// 0x111F3950  slot 196 (+784, new virtual, name is mine): splits typed chat text "<command><Separator><user id><Separator><rest>".
// Command gets the first token (the whole text when there is no separator), UserID the second. Returns TRUE when nothing follows
// the second token (also when a separator is missing), FALSE when more text follows. The three literals the exe compares with / assigns
// (word_11FA5F9C, 11FA5FA0, 11FA5FA4) are all the empty string.
UBOOL UHuxleyUIEditBox_Chat::ParseChatCommand(const FString& Text, FString& OutCommand, FString& OutUserID)
{
	FString Remainder;
	FString Tail;
	if (!Text.Split(Separator, &OutCommand, &Remainder, FALSE))			// 0x1090B610; Separator exe +0x4DC
	{
		OutCommand = Text;
		OutUserID = TEXT("");
		return TRUE;
	}
	if (!Remainder.Split(Separator, &OutUserID, &Tail, FALSE))
	{
		OutUserID = TEXT("");
		return TRUE;
	}
	return appStricmp(*Tail, TEXT("")) == 0;
}

// 0x111F5CD0  slot 182 (+728): ProcessControlChar. PrevText/NextText walk the chat history (wrapping around) and put the entry back
// into the edit box with its chat mode. Everything else goes to UHuxleyUIEditBox::ProcessControlChar (0x111E85F0).
// ChatHistory exe +0x500 (data) / +0x504 (num), CurrentHistoryIndex +0x50C, StringRenderComponent +0x480.
UBOOL UHuxleyUIEditBox_Chat::ProcessControlChar(const FSubscribedInputEventParameters& EventParms)
{
	if (StringRenderComponent && EventParms.EventType != IE_Released && EventParms.EventType != IE_DoubleClick)
	{
		if (EventParms.InputAliasName == UIKEY_PrevText)
		{
			const INT Count = ChatHistory.Num();
			if (Count <= 0)
			{
				return TRUE;
			}
			INT NewIndex;
			if (ChatHistory.IsValidIndex(CurrentHistoryIndex))		// 0x109067C0
			{
				NewIndex = (Count + CurrentHistoryIndex - 1) % Count;
			}
			else
			{
				NewIndex = Count - 1;
			}
			CurrentHistoryIndex = NewIndex;
			eventSetChatMode(ChatHistory(NewIndex).ChatModeIndex, ChatHistory(NewIndex).UserID);	// 0x111F47D0
			Port3240_UIEditbox_SetUserText((UUIComp_DrawStringEditbox*)StringRenderComponent, ChatHistory(CurrentHistoryIndex).Text);	// 0x10D5AF50
			const INT TextLen = ChatHistory(CurrentHistoryIndex).Text.Len();	// the exe uses Num ? Num - 1 : 0
			Port3240_UIEditbox_SetCaretPosition((UUIComp_DrawStringEditbox*)StringRenderComponent, TextLen, FALSE);	// 0x10D5AE80
			return TRUE;
		}
		if (EventParms.InputAliasName == UIKEY_NextText)
		{
			const INT Count = ChatHistory.Num();
			if (Count <= 0)
			{
				return TRUE;
			}
			INT NewIndex;
			if (ChatHistory.IsValidIndex(CurrentHistoryIndex))
			{
				NewIndex = (CurrentHistoryIndex + 1) % Count;
			}
			else
			{
				NewIndex = 0;
			}
			CurrentHistoryIndex = NewIndex;
			eventSetChatMode(ChatHistory(NewIndex).ChatModeIndex, ChatHistory(NewIndex).UserID);
			Port3240_UIEditbox_SetUserText((UUIComp_DrawStringEditbox*)StringRenderComponent, ChatHistory(CurrentHistoryIndex).Text);
			const INT TextLen = ChatHistory(CurrentHistoryIndex).Text.Len();
			Port3240_UIEditbox_SetCaretPosition((UUIComp_DrawStringEditbox*)StringRenderComponent, TextLen, FALSE);
			return TRUE;
		}
	}
	return UHuxleyUIEditBox::ProcessControlChar(EventParms);	// 0x111E85F0
}
#endif

// 0x111F5E90  slot 190 (+760): SetChatModeByText (native bool(string Text)). Parses "<command> <user id>" and switches the chat mode,
// clearing the edit box. The virtuals called are +784 (ParseChatCommand above) and +780 (FindChatModeByCommand, slice 03).
#if RECOMP_PENDING_DECLS
UBOOL UHuxleyUIEditBox_Chat::SetChatModeByText(const FString& Text)
{
	FString Command(TEXT(""));
	FString UserID(TEXT(""));
	if (ParseChatCommand(Text, Command, UserID))
	{
		const INT ChatModeIndex = FindChatModeByCommand(Command, UserID);
		if (ChatModeIndex >= 0)
		{
			Port3240_UIEditbox_SetUserText((UUIComp_DrawStringEditbox*)StringRenderComponent, FString(TEXT("")));	// 0x10D5AF50 (no NULL check)
			Port3240_UIEditbox_SetCaretPosition((UUIComp_DrawStringEditbox*)StringRenderComponent, 0, FALSE);
			eventSetChatMode(ChatModeIndex, UserID);			// 0x111F47D0
			return TRUE;
		}
	}
	return FALSE;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUINumericLabel   (subscriber interface at +0x44C)
-----------------------------------------------------------------------------*/

// 0x111F3A80  slot 158 (+632): Render_Widget. Draws the label, then steps CurrentValue towards TargetValue at AnimationSpeed units
// per second and refreshes the text; plays AnimationSound while counting and the end sound/cue when the target is reached.
// Members at the exe offsets AnimationSpeed 0x490, TargetValue 0x494, CurrentValue 0x498, bInteger 0x49C, LastRenderTime 0x4A0.
#if RECOMP_PENDING_DECLS
void UHuxleyUINumericLabel::Render_Widget(FCanvas* Canvas)
{
	UUILabel::Render_Widget(Canvas);		// 0x10CF1A70

	if (TargetValue == 0.f && CurrentValue == 0.f)
	{
		SetValue(bInteger ? appItoa((INT)CurrentValue) : FString::Printf(TEXT("%.2f"), CurrentValue));	// vtable +704
	}
	else
	{
		const FLOAT Remaining = TargetValue - CurrentValue;
		if (Abs(Remaining) <= 0.0001)
		{
			// target reached: only while the counting sound has not finished
			if (AnimationSound && !HX_AUDIO_FINISHED(AnimationSound))
			{
				AnimationSound->Stop();		// 0x10B06140
				if (AnimationEndSound && AnimationEndSound->SoundCue)
				{
					AnimationEndSound->Play();		// 0x10B081B0
				}
				else
				{
					UUIScreenObject::PlayUISound(AnimationEndCue, 0);		// 0x10CEAB90
				}
			}
		}
		else
		{
			const FLOAT Step = AnimationSpeed * (GWorld->GetTimeSeconds() - LastRenderTime);	// 0x10AD2FD0, no GWorld check
			FLOAT Delta;
			if (-Step <= Remaining)
			{
				Delta = (Step <= Remaining) ? Step : Remaining;
			}
			else
			{
				Delta = -Step;
			}
			CurrentValue += Delta;
			SetValue(bInteger ? appItoa((INT)CurrentValue) : FString::Printf(TEXT("%.2f"), CurrentValue));	// vtable +704
		}
	}
	LastRenderTime = GWorld->GetTimeSeconds();
}
#endif

// 0x111F3DB0  slot 177 (+708): SetNumericValue. Without animation (not in game, or speed 0) the value is shown immediately; otherwise it
// becomes the new animation target and the counting sound is started. QUIRK: AnimationSound is dereferenced without a NULL check.
void UHuxleyUINumericLabel::SetNumericValue(FLOAT Value)
{
	if (!GIsGame || AnimationSpeed == 0.f)
	{
		TargetValue = Value;
		CurrentValue = Value;
		SetValue(bInteger ? appItoa((INT)Value) : FString::Printf(TEXT("%.2f"), Value));	// vtable +704
	}
	else
	{
		TargetValue = Value;
		if (GIsGame)		// tested again in the exe
		{
			if (Abs(Value - CurrentValue) > 0.0001)
			{
				if (GetActiveSkin())		// 0x10CEB4D0: OwnerScene->SceneClient->ActiveSkin (checks OwnerScene / SceneClient)
				{
					if (!AnimationSound->SoundCue)		// no NULL check on AnimationSound
					{
						USoundCue* Cue = NULL;
						if (GetActiveSkin()->GetUISoundCue(AnimationCue, Cue) && Cue != NULL && AnimationSound)		// 0x10E97D60 on skin+0xF4 (SoundCueMap)
						{
							AnimationSound->SoundCue = Cue;
						}
					}
				}
				AnimationSound->Play();		// 0x10B081B0, no NULL check
			}
		}
	}
}

// 0x111F5FD0  subscriber interface slot 3: RefreshSubscriberValue. The bound string becomes the numeric value; fires ValueChanged
// when the label has bHasValueChangeEvent. (StaticClass of the event is 0x10A6C2B0 = UIEvent_TextValueChanged, class registration
// 0x10CD5670.)
UBOOL UHuxleyUINumericLabel::RefreshSubscriberValue(INT BindingIndex)
{
	if (BindingIndex >= 100)
	{
		return ResolveDefaultDataBinding(BindingIndex);		// 0x10CFE120
	}

	UBOOL bResult = FALSE;
	if (StringRenderComponent && bInitialized)		// interface +0x38 = object +0x484; object +0x64 bit 2
	{
		FUIProviderFieldValue ResolvedValue(EC_EventParm);
		TScriptInterface<IUIDataStoreSubscriber> Subscriber(this);
		DataSource.ResolveMarkup(Subscriber);				// 0x10E8B5F0, result ignored (object +0x454)
		DataSource.GetBindingValue(ResolvedValue);			// 0x10E87D00, result ignored
		SetNumericValue(appAtof(*ResolvedValue.StringValue));	// vtable +708
		if (HX_LABEL_HASVALUECHANGEEVENT(this))				// bHasValueChangeEvent: object +0x48C bit 0 (not in the reference UUILabel)
		{
			// PORT3240: retail 0x111F60BF activates UUIEvent_TextValueChanged (StaticClass 0x10A6C2B0), not its parent ValueChanged
			ActivateEventByClass(GetBestPlayerIndex(), UUIEvent_TextValueChanged::StaticClass(), this, 0, NULL, NULL);	// 0x10CFCDF0
		}
		bResult = TRUE;
	}
	return bResult;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIDataStore_OnlinePlayerData
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F4520  slot 78 (+312): UUIDataStore::OnCommit override; just raises the script event Commit() (0x123D... HUXLEYGAME_Commit).
void UHuxleyUIDataStore_OnlinePlayerData::OnCommit()
{
	eventCommit();
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIStructDataProvider   (IUIListElementProvider at +0x6C)
-----------------------------------------------------------------------------*/

// 0x111F4C10  (__cdecl free function, shared with another provider at 0x111F75B0): the tag of every sub provider, in order.
// The exe re-reads the source array's Num on every pass.
static TArray<FName>* HxCollectSubProviderTags(TArray<FName>* Out, const TArray<FSubProvider>* SubProviderArray)
{
	appMemzero(Out, sizeof(*Out));
	for (INT Index = 0; Index < SubProviderArray->Num(); Index++)
	{
		Out->AddItem((*SubProviderArray)(Index).PropertyName);
	}
	return Out;
}

#if RECOMP_PENDING_DECLS
// 0x111F4CD0  list-element-provider interface slot 1: GetElementProviderTags (returns the TArray through a hidden pointer).
TArray<FName> UHuxleyUIStructDataProvider::GetElementProviderTags()
{
	TArray<FName> Tags;
	HxCollectSubProviderTags(&Tags, &SubProviders);		// SubProviders: interface +0x20 = object +0x8C
	return Tags;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIComp_ListPresenterWidgets
-----------------------------------------------------------------------------*/

// 0x111F4E00  slot 95 (+380): GetElementWidgets. Only the upper bound is checked (a negative Index reads out of bounds in the exe).
void UHuxleyUIComp_ListPresenterWidgets::GetElementWidgets(INT Index, TArray<UUIObject*>& Widgets)
{
	if (Index < Elements.Num())				// Elements exe +0xDC / +0xE0
	{
		Widgets = Elements.GetTypedData()[Index]->Children;		// 0x10A8C450 (TArray operator=) from Children at +0x68
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyUIBarGraph
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F4E30  slot 183 (+732, new virtual, name is mine): lays the bars out inside the widget bounds minus the configured gaps and
// feeds them the value/maximum. Calls slots 185 (LayoutBarSections), 184 (UpdateBarSections) and 186 (UpdateBarGrade).
// An unused 60-byte field-value local is constructed and destroyed in the exe.
void UHuxleyUIBarGraph::RefreshBarSections(FLOAT Value, FLOAT MaxValue)
{
	FUIProviderScriptFieldValue UnusedFieldValue(EC_EventParm);
	FLOAT Bounds[4];
	Bounds[0] = BarLeftGapX + RenderBounds[UIFACE_Left];
	Bounds[1] = BarTopGapY + RenderBounds[UIFACE_Top];
	Bounds[2] = RenderBounds[UIFACE_Right] - BarRightGapX;
	Bounds[3] = RenderBounds[UIFACE_Bottom] - BarBottomGapY;
	LayoutBarSections(Bounds);						// vtable +740
	UpdateBarSections(Bounds, Value, MaxValue);		// vtable +736
	UpdateBarGrade();								// vtable +744
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyGameUISceneClient
-----------------------------------------------------------------------------*/

// slot 142 (+568) of UUIScene: called on the previous topmost scene with the new one. Name unknown (guess: notification that another scene
// was moved on top).
typedef void (__thiscall *FHxUISceneSlot142)(UUIScene* Scene, UUIScene* NewTopScene);

// 0x111F4F30  slot 111 (+444): SetTopmostScene. Moves an active scene to the end of ActiveScenes (exe +0x108/+0x10C, agrees with the header).
void UHuxleyGameUISceneClient::SetTopmostScene(UUIScene* Scene)
{
	const INT SceneIndex = ActiveScenes.FindItemIndex(Scene);
	if (SceneIndex != INDEX_NONE)			// the exe's search loop falls out of the function when the scene is not active
	{
		if (ActiveScenes.Num() > 0)
		{
			UUIScene* PreviousTopScene = ActiveScenes.Last();		// 0x10C33FD0 (checks Data / index)
			if (PreviousTopScene)
			{
				// retail slot 142 (+568, 0x10D03BD0, UnUIObjects.cpp:5218) = UUIScene::NotifyTopSceneChanged; ours is slot 140 -> named call
				PreviousTopScene->NotifyTopSceneChanged(Scene);
			}
		}
		ActiveScenes.RemoveItem(Scene);		// 0x111EC640: removes every occurrence
		ActiveScenes.AddItem(Scene);
		// PORT3240: retail 0x111F4FD5 calls vtable +396 (slot 99) = UGameUISceneClient::SceneStackModified (0x10C40F50: input processing
		// status, cursor render status, paused state, active control), as ChangeSceneOrder does; was UpdateInputProcessingStatus only
		SceneStackModified();
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyUIImage   (subscriber interface at +0x44C)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F4FE0  subscriber interface slot 3: RefreshSubscriberValue. After the stock image refresh, reads CoordinateDataSource and imports
// its string into the script property "Coordinates" of the object, then pushes the coordinates to the image component.
UBOOL UHuxleyUIImage::RefreshSubscriberValue(INT BindingIndex)
{
	UBOOL bResult = UUIImage::RefreshSubscriberValue(BindingIndex);		// 0x10D04F10
	FUIProviderFieldValue ResolvedValue(EC_EventParm);
	if (GetScene())								// vtable +384
	{
		TScriptInterface<IUIDataStoreSubscriber> Subscriber(this);
		if (CoordinateDataSource.ResolveMarkup(Subscriber))				// 0x10E8B5F0 (CoordinateDataSource: interface +0x4C = object +0x498)
		{
			if (CoordinateDataSource.GetBindingValue(ResolvedValue))	// 0x10E87D00
			{
				for (TFieldIterator<UProperty> It(GetClass()); It; ++It)	// 0x109420C0 / 0x10941A00
				{
					if (appStricmp(*It->GetName(), TEXT("Coordinates")) == 0)
					{
						It->ImportText(*ResolvedValue.StringValue, (BYTE*)this + It->Offset, 0, this, NULL);	// vtable +324
						ImageComponent->SetCoordinates(Coordinates);	// 0x10D57310 (+0x480 / +0x488)
						bResult &= 1;
						break;
					}
				}
			}
		}
	}
	return bResult;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIComboBox   (subscriber interface at +0x46C)
-----------------------------------------------------------------------------*/

// 0x111F51D0  subscriber interface slot 3: RefreshSubscriberValue. Index -1 refreshes everything. 0 = caption text; 1 = the combo list,
// read item by item through the markup "<field>;<n>" until the data store runs out (a non-plain-property answer also ends the loop);
// 2 = the tooltip string. Always returns TRUE. Binding indices >= 100 are not special-cased here.
UBOOL UHuxleyUIComboBox::RefreshSubscriberValue(INT BindingIndex)
{
	if ((BindingIndex == INDEX_NONE || BindingIndex == 0) && StringRenderComponent)	// object +0x518
	{
		StringRenderComponent->SetValue(CaptionDataSource.MarkupString);			// vtable +280 (object +0x4F4)
		HxStringComp_ReapplyFormatting(StringRenderComponent, 0, 1, 0, 0);			// vtable +308
	}

	if (BindingIndex == INDEX_NONE || BindingIndex == 1)
	{
		ComboData.Empty(0);															// 0x1090BFE0, object +0x54C
		FUIProviderFieldValue FieldValue(EC_EventParm);
		TScriptInterface<IUIDataStoreSubscriber> Subscriber(this);
		if (ComboDataSource.ResolveMarkup(Subscriber))								// 0x10E8B5F0 (object +0x51C)
		{
			for (INT ItemIndex = 0; ; ItemIndex++)
			{
				const FString ItemMarkup = FString::Printf(TEXT("%s;%d"), *ComboDataSource.DataStoreField.ToString(), ItemIndex);	// 0x109961 20 (FName::ToString), 0x10950180
				if (!ComboDataSource.ResolvedDataStore->GetDataStoreValue(ItemMarkup, FieldValue)		// vtable +292; ResolvedDataStore object +0x548, no NULL check
					|| FieldValue.PropertyType != DATATYPE_Property)
				{
					break;
				}
				ComboData.AddItem(FieldValue.StringValue);							// 0x1090BE30
			}
		}
	}

	if ((BindingIndex == INDEX_NONE || BindingIndex == 2) && ToolTipString)		// object +0x4A4
	{
		ToolTipString->SetValue(ToolTipDataSource.MarkupString, FALSE);	// UUIString vtable +280 (slot 70 = SetValue, same slot in ours; named); object +0x480
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIProgressBar   (subscriber interface at +0x44C)
-----------------------------------------------------------------------------*/

// 0x111F58A0  subscriber interface slot 3: RefreshSubscriberValue. A range value replaces ProgressBarValue (the bar's old percentage is
// re-applied to the new range first), a plain string becomes the value. DataSource exe +0x4DC, ProgressBarValue +0x50C.
UBOOL UHuxleyUIProgressBar::RefreshSubscriberValue(INT BindingIndex)
{
	UBOOL bResult = FALSE;
	if (BindingIndex >= 100)
	{
		return ResolveDefaultDataBinding(BindingIndex);		// 0x10CF8F80
	}

	TScriptInterface<IUIDataStoreSubscriber> Subscriber(this);
	if (DataSource.ResolveMarkup(Subscriber))				// 0x10E8B5F0
	{
		FUIProviderFieldValue ResolvedValue(EC_EventParm);
		if (DataSource.GetBindingValue(ResolvedValue) && ResolvedValue.StringValue.Len() > 0)	// 0x10E87D00
		{
			if (ResolvedValue.PropertyType == DATATYPE_RangeProperty)
			{
				const FLOAT PercentValue = UUIProgressBar::GetValue(TRUE);			// 0x10CECAB0 (non-virtual)
				ProgressBarValue = ResolvedValue.RangeValue;						// five dwords
				UUIProgressBar::SetValue(PercentValue, TRUE);						// 0x10CF2DB0 (non-virtual)
				SetValue(ResolvedValue.RangeValue.GetCurrentValue(), FALSE);		// 0x10C32A50; virtual +704
			}
			else
			{
				SetValue(appAtof(*ResolvedValue.StringValue), FALSE);				// virtual +704
			}
			bResult = TRUE;
		}
	}
	return bResult;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIMeshWidget / UHuxleyUIRandomAnimMeshWidget
-----------------------------------------------------------------------------*/

// 0x111F53E0  slot 180 (+720): AddSkeletalMesh. Creates a transient component and sets the mesh through SetSkeletalMesh (+724).
UBOOL UHuxleyUIMeshWidget::AddSkeletalMesh(USkeletalMesh* InskeletalMesh)
{
	USkeletalMeshComponent* NewComponent = ConstructObject<USkeletalMeshComponent>(USkeletalMeshComponent::StaticClass());	// 0x111E5490, Outer = (UObject*)-1
	SkeletalMeshComps.AddItem(NewComponent);										// SkeletalMeshComps exe +0x4D0
	return SetSkeletalMesh(SkeletalMeshComps.Num() - 1, InskeletalMesh);			// vtable +724
}

// 0x111F5490  slot 177 (+708): AddSkeletalMeshComponent. Duplicates the given component into this widget.
// QUIRK: the exe first constructs an unused component of the argument's class (ConstructObject<USkeletalMeshComponent>, result discarded).
UBOOL UHuxleyUIMeshWidget::AddSkeletalMeshComponent(USkeletalMeshComponent* InSkeletalMeshComponent)
{
	if (!InSkeletalMeshComponent)
	{
		return FALSE;
	}
	ConstructObject<USkeletalMeshComponent>(InSkeletalMeshComponent->GetClass());	// result unused (leaks until garbage collection)
	USkeletalMeshComponent* NewComponent = Cast<USkeletalMeshComponent>(StaticDuplicateObject(InSkeletalMeshComponent, InSkeletalMeshComponent, this, TEXT("None"), ~0, NULL));	// 0x109B44A0, 0x111ECD90
	if (!NewComponent)
	{
		return FALSE;
	}
	if (bForcedUseBaseLOD)															// object +0x460 bit 6
	{
		HX_SKMC_FORCEDLODMODEL(NewComponent) = 1;									// exe +0x294 (Inc: ForcedLodModel +0x28C)
	}
	SkeletalMeshComps.AddItem(NewComponent);
	bSetupComponents = TRUE;														// |= 1
	return TRUE;
}

// 0x111F5530  slot 185 (+740): SetAnimSet. Stores the set, replaces every component's AnimSets with it and restarts the animation.
void UHuxleyUIMeshWidget::SetAnimSet(UAnimSet* InAnimSet)
{
	AnimSet = InAnimSet;															// object +0x4DC
	for (INT ComponentIndex = 0; ComponentIndex < SkeletalMeshComps.Num(); ComponentIndex++)
	{
		USkeletalMeshComponent* Component = SkeletalMeshComps(ComponentIndex);
		if (Component)
		{
			HX_SKMC_ANIMSETS(Component).Empty(0);									// exe +600 (Inc: array<AnimSet> is 4 bytes)
			HX_SKMC_ANIMSETS(Component).AddItem(AnimSet);
		}
	}
	SetAnimPlayAndLooping(bAnimPlay, bAnimLooping, TRUE);							// vtable +748 (the exe returns its result)
}

/*-----------------------------------------------------------------------------
	UHuxleyUIDataStore_Options   (IUIListElementProvider subobject at +0x80; OptionProviders is the multimap at +0xA4)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F5600  non-virtual (name is mine): the enabled providers registered under FieldName. Used by GetElementCount.
void UHuxleyUIDataStore_Options::CollectOptionProviders(FName FieldName, TArray<UObject*>& out_Providers)
{
	out_Providers.Empty();
	TArray<UObject*> Found;
	((TMultiMap<FName, UObject*>*)&OptionProviders)->MultiFind(FieldName, Found);		// 0x111EC940
	for (INT Index = 0; Index < Found.Num(); Index++)
	{
		UObject* Provider = Found(Index);
		if (Provider && !HxResourceProvider_IsDisabled(Provider))		// vtable +316
		{
			out_Providers.AddUniqueItem(Provider);						// 0x111F4160
		}
	}
}

// 0x111F56C0  list-element-provider interface slot 1: GetElementProviderTags. Every registered key once.
TArray<FName> UHuxleyUIDataStore_Options::GetElementProviderTags()
{
	TArray<FName> Tags;
	TArray<FName> Keys;
	((TMultiMap<FName, UObject*>*)&OptionProviders)->GenerateKeyArray(Keys);			// 0x111EC9F0
	for (INT Index = 0; Index < Keys.Num(); Index++)
	{
		Tags.AddUniqueItem(Keys(Index));								// 0x1090CC30
	}
	return Tags;
}

// 0x111F5760  interface slot 2: GetElementCount
INT UHuxleyUIDataStore_Options::GetElementCount(FName FieldName)
{
	TArray<UObject*> Providers;
	CollectOptionProviders(FieldName, Providers);					// 0x111F5600 on object = interface - 0x80
	return Providers.Num();
}

// 0x111F57D0  interface slot 3: GetListElements. Elements are the provider pointers themselves (32-bit values in a TArray<INT>).
UBOOL UHuxleyUIDataStore_Options::GetListElements(FName FieldName, TArray<INT>& out_Elements)
{
	UBOOL bFound = FALSE;
	TArray<UObject*> Found;
	((TMultiMap<FName, UObject*>*)&OptionProviders)->MultiFind(FieldName, Found);		// 0x111EC940
	if (Found.Num() > 0)
	{
		out_Elements.Empty();
		for (INT Index = 0; Index < Found.Num(); Index++)
		{
			UObject* Provider = Found(Index);
			if (Provider && !HxResourceProvider_IsDisabled(Provider))	// vtable +316
			{
				out_Elements.AddUniqueItem((INT)Provider);				// 0x10B89F60; 64BIT: pointers do not fit INT
			}
		}
		bFound = TRUE;
	}
	return bFound;
}
#endif
