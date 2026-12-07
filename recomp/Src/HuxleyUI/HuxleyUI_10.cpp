// HuxleyUI_10.cpp - huxleyui.cpp reconstruction, slice 10 (functions idx 440-481 of huxleyui.tags.tsv,
// 0x111F6510 - 0x111F8FC0, huxleyui.c lines 16831-18750). See HuxleyUI_10.NOTES.md.
//
// 42 functions. Hand-written: UHuxleyUIComp_ListPresenterWidgets::InsertElement, the two chat edit box "publish value" overrides,
// UHuxleyUIDynamicFieldProvider::SetFieldEx, the four IUIListElement(Cell)Provider methods of the dynamic/struct data providers,
// UHuxleyUIMeshWidget::Render_Widget, UHuxleyUIDataStore_Options::GetSupportedDataFields, UHuxleyProfileSettings::
// {RefreshFromProfileSettings, ResetKeyBindingsToDefault}, UHuxleyUIInputBindingList::SetToDefault and the shared
// IUIDataStoreSubscriber::ClearBoundDataStores. Everything else (deleting destructors, InternalConstructors, event wrappers,
// IMPLEMENT_CLASS pieces, TArray::Remove/Empty instances) is generated and only listed in the NOTES.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyUI_10.types.h"
#include "CanvasScene.h"	// engine FCanvasScene (mesh widget scene)

// 3240-only engine code (C:\HuxleyEngine3240\Src\Engine\Src\Port3240_ui.cpp)
extern void Port3240_SettingsData_GetStringValue(const void* SettingsData, FString& OutValue);	// 0x10AF9AC0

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

// Helpers defined in HuxleyUI_07.cpp
extern UBOOL HuxleyUI_GetSubProviderElementIndices(TArray<INT>* OutIndices, FName FieldName, const TArray<FSubProvider>* SubProviders);			// 0x111EEC30
extern void HuxleyUI_FindSubProviderSchema(TScriptInterface<IUIListElementCellProvider>* Out, FName FieldName, const TArray<FSubProvider>* SubProviders);	// 0x111EEDF0

// TMultiMap<FName, UUIDataProvider*> instances on UHuxleyUIDataStore_Options::OptionProviders (+0xA4); generated templates.

// FSettingsData::GetStringValue: Type == 4 (string) with a non-NULL pointer -> copies it, otherwise the empty string.

// TMultiMap<FName, FUIDataStoreBinding*> pieces used by the engine's ClearBoundDataStores (20-byte map object).

// UHuxleyUIMeshWidget::Render_Widget

/*-----------------------------------------------------------------------------
	UHuxleyUIComp_ListPresenterWidgets
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111F7870  vtable slot 70 +280 (UUIComp_ListPresenter::InsertElement). Both arguments are ignored: the element value is never
// stored, the exe appends one zeroed 36-byte FUIListItem (ListItems, +0x5C) after creating one widget instance (slot 94 +376,
// AddElementInstances), reapplies formatting (slot 80 +320) and returns the index of the new widget container.
INT UHuxleyUIComp_ListPresenterWidgets::InsertElement(INT InsertIndex, INT ElementValue)
{
	AddElementInstances(1);
	TArray<FHxUIListItem3240>& Items = HXUI_RAW(TArray<FHxUIListItem3240>, this, 0x5C);	// 64BIT: 3240 FUIListItem is 36 bytes
	new(Items) FHxUIListItem3240;
	ReapplyFormatting();
	return Elements.Num() - 1;
}

#endif

/*-----------------------------------------------------------------------------
	Chat edit boxes: slot 181 +724 (UHuxleyUIEditBox base 0x111F08A0, name is a guess: it pushes the text to the bound data stores)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111F78F0  UHuxleyUIChatEditBox. Records the typed line (prefix, text, input mode) in History, trims it to MaxHistories,
// moves the history cursor to the end and chains to the editbox implementation.
// The decompiler shows a bogus extra "ebp" argument; the disassembly has the single stack argument.
void UHuxleyUIChatEditBox::NotifySubmitText(INT PlayerIndex)
{
	const FString& UserText = StringRenderComponent->GetUserTextRef();	// exe: FString at component +0x1A0 (0x480 is StringRenderComponent)
	FHistoryElem Elem;
	appMemzero(&Elem, sizeof(Elem));		// generated default ctor leaves FStringNoInit uninitialised
	Elem.Prefix = Prefix;
	Elem.Text = UserText;
	Elem.Mode = iInputMode;
	History.AddItem(Elem);
	if (History.Num() > MaxHistories)
	{
		History.Remove(0, 1);			// TArray<FHistoryElem>::Remove, 0x111F6F10
	}
	CurrentHistory = History.Num();
	UHuxleyUIEditBox::NotifySubmitText(PlayerIndex);	// 0x111F08A0
}

// 0x111F8D10  UHuxleyUIEditBox_Chat. If the line is a chat-mode switch (SetChatModeByText, vtable +760) nothing is recorded.
// Otherwise it goes into ChatHistory (current mode, LastUserID, text), the history cursor is reset to -1 and, unless the current
// mode has bKeepChatMode, the box switches back to the default chat mode.
void UHuxleyUIEditBox_Chat::NotifySubmitText(INT PlayerIndex)
{
	UUIComp_DrawStringEditbox* Component = StringRenderComponent;
	if (!Component || SetChatModeByText(Component->GetUserTextRef()))	// exe: &Component->UserText (+0x1A0)
	{
		UHuxleyUIEditBox::NotifySubmitText(PlayerIndex);
	}
	else
	{
		FChatHistoryElement Elem;
		Elem.ChatModeIndex = CurrentChatModeIndex;
		Elem.UserID = LastUserID;
		Elem.Text = Component->GetUserTextRef();
		ChatHistory.AddItem(Elem);
		if (ChatHistory.Num() > MaxHistorySize)
		{
			ChatHistory.Remove(0, 1);	// TArray<FChatHistoryElement>::Remove, 0x111F7100
		}
		CurrentHistoryIndex = INDEX_NONE;
		UHuxleyUIEditBox::NotifySubmitText(PlayerIndex);	// 0x111F08A0
		const INT Mode = CurrentChatModeIndex;
		if (Mode >= 0 && Mode < ChatModes.Num() && !ChatModes(Mode).bKeepChatMode)
		{
			eventSetChatMode(DefaultChatModeIndex, LastUserID);	// 0x111F47D0 (generated event wrapper)
		}
	}
}

#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIDynamicFieldProvider
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111F7A90  vtable slot 71 +284 = UUIDynamicFieldProvider::SetFieldValue override (the exe's execSetFieldEx 0x111F9AA0 calls it through the
// vtable; shared with// UHuxleyControlSettingsDataProvider). The field is created on first use; the stored value is replaced by FieldValue but keeps its
// original PropertyTag. Fields of an array share one name and are told apart by ArrayIndex.
// (was declared as a new virtual SetFieldEx at slot 96 - vtable diff 2026-11-24; the script native SetFieldEx is execSetFieldEx)
UBOOL UHuxleyUIDynamicFieldProvider::SetFieldValue(const FString& FieldName, const FUIProviderScriptFieldValue& FieldValue, INT ArrayIndex)
{
	if (FieldName.Len() > 0)
	{
		INT FieldIndex = FindArrayElementFieldIndex(FName(*FieldName, FNAME_Add), ArrayIndex);	// slot 95 +380
		if (FieldIndex == INDEX_NONE)
		{
			AddArrayElementField(FName(*FieldName, FNAME_Add), ArrayIndex, &FieldIndex);		// slot 94 +376
			check(FieldIndex != INDEX_NONE);												// .\Src\HuxleyUI.cpp:4702
		}
		// 64BIT: UUIDynamicFieldProvider data fields: PersistentDataFields +0x60, RuntimeDataFields +0x6C (3240 layout); 60-byte elements.
		TArray<FUIProviderScriptFieldValue>& Fields = GIsGame ? HXUI_RAW(TArray<FUIProviderScriptFieldValue>, this, 0x6C)
															  : HXUI_RAW(TArray<FUIProviderScriptFieldValue>, this, 0x60);
		FUIProviderScriptFieldValue& Stored = *(FUIProviderScriptFieldValue*)((BYTE*)Fields.GetData() + 60 * FieldIndex);	// unchecked index, as in the exe
		const FName SavedTag = Stored.PropertyTag;
		Stored = FieldValue;			// 0x10D32F40 (ecx lost by the decompiler: struct assign into Stored; best reading)
		Stored.PropertyTag = SavedTag;
		return TRUE;
	}
	return FALSE;
}

#endif

/*-----------------------------------------------------------------------------
	IUIListElementProvider / IUIListElementCellProvider methods of UHuxleyUIDynamicDataProvider (also used by its Graphic/Sound
	settings subclasses) and UHuxleyUIStructDataProvider. The exe bodies are interface thunks: `this` is the interface subobject
	(main object -120 / -108 bytes); they call GetSupportedDataFields-like virtual slot 72 (+288) on the main object with a
	temporary 12-byte array that is destroyed again (the result is never read), then work on SubProviders (+0x90 / +0x8C).
	The interface slot numbers are those of vtables.tsv (table _1 of the Dynamic provider, table _0 of the Struct provider).
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111F75B0  IUIListElementProvider slot 1 (GetElementProviderTags). Returns the PropertyName of every sub provider
// (helper 0x111F4C10 copies the first FName of each 16-byte FSubProvider; `this`+6 dwords = SubProviders at +0x90).
TArray<FName> UHuxleyUIDynamicDataProvider::GetElementProviderTags()
{
	TArray<FUIDataProviderField> Unused;
	GetSupportedDataFields(Unused);			// vtable +288, slot 72; result discarded
	TArray<FName> Tags;
	for (INT Index = 0; Index < SubProviders.Num(); Index++)
	{
		Tags.AddItem(SubProviders(Index).PropertyName);
	}
	return Tags;
}

// 0x111F7640  IUIListElementProvider slot 2 (GetElementCount); same body as UHuxleyUIStructDataProvider::GetElementCount (0x111DD530):
// the highest ArrayIndex registered for the field plus one.
INT UHuxleyUIDynamicDataProvider::GetElementCount(FName FieldName)
{
	TArray<FUIDataProviderField> Unused;
	GetSupportedDataFields(Unused);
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

// 0x111F76C0  IUIListElementProvider slot 3 (GetListElements): ArrayIndex of every sub provider matching FieldName.
UBOOL UHuxleyUIDynamicDataProvider::GetListElements(FName FieldName, TArray<INT>& out_Elements)
{
	TArray<FUIDataProviderField> Unused;
	GetSupportedDataFields(Unused);
	return HuxleyUI_GetSubProviderElementIndices(&out_Elements, FieldName, &SubProviders);	// 0x111EEC30 (HuxleyUI_07.cpp)
}

// 0x111F7750  IUIListElementProvider slot 6 (GetElementCellSchemaProvider).
TScriptInterface<IUIListElementCellProvider> UHuxleyUIDynamicDataProvider::GetElementCellSchemaProvider(FName FieldName)
{
	TArray<FUIDataProviderField> Unused;
	GetSupportedDataFields(Unused);
	TScriptInterface<IUIListElementCellProvider> Result;
	HuxleyUI_FindSubProviderSchema(&Result, FieldName, &SubProviders);			// 0x111EEDF0 (HuxleyUI_07.cpp)
	return Result;
}

// 0x111F77E0  same body for UHuxleyUIStructDataProvider (interface at +108, SubProviders at +0x8C).
TScriptInterface<IUIListElementCellProvider> UHuxleyUIStructDataProvider::GetElementCellSchemaProvider(FName FieldName)
{
	TArray<FUIDataProviderField> Unused;
	GetSupportedDataFields(Unused);
	TScriptInterface<IUIListElementCellProvider> Result;
	HuxleyUI_FindSubProviderSchema(&Result, FieldName, &SubProviders);			// 0x111EEDF0 (HuxleyUI_07.cpp)
	return Result;
}

#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIMeshWidget
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111F7BC0  vtable slot 158 +632 (UUIObject::Render_Widget). Draws the mesh canvas scene into the widget's screen rectangle.
// Positions/sizes are converted to fractions of the game viewport. LOW CONFIDENCE on the view family object layout: the decompiler
// shows two stack objects 8 bytes apart (constructed at ebp-0x44, consumed/destroyed at ebp-0x4C); reproduced as one object.
void UHuxleyUIMeshWidget::Render_Widget(FCanvas* Canvas)
{
	UpdateTransformedScale(Canvas);		// slot 196 +784, 0x111F1570
	UpdateTransformedPosition(Canvas);	// slot 197 +788, 0x111F16D0

	void* const GWorldScene = GWorld->Scene;	// exe: GWorld+0x48 (UWorld::Scene)
	if (MeshCanvasScene && MeshCanvasScene != GWorldScene && ((FCanvasScene*)MeshCanvasScene)->GetNumPrimitives() > 0)	// 0x10FBCFF0
	{
		const FLOAT Time = (FLOAT)appSeconds();	// 0x10901190
		// GEngine vtable +0x168 (slot 90) returns the game viewport as an FRenderTarget/FViewport-like object (GetSizeX +8, GetSizeY +12)
		// Named calls: our (Gears-based) vtables differ from 3240's; slot 90 is UEngine::GetAViewport in both.
		FViewport* Viewport = GEngine->GetAViewport();
		typedef UINT (__fastcall *GetSizeFn)(void*, void*);

		// GWorld+0x19C is passed when the +0x1A8 dword is non-zero (a 12-byte block, probably an array)
		FDynamicShadowStats* WorldBlock = GWorld->bGatherDynamicShadowStatsSnapshot ? &GWorld->DynamicShadowStats : NULL;	// exe GWorld+0x1A8 / +0x19C
		const INT bCanvasFlag = Canvas->IsHitTesting();	// exe FCanvas+0x24 = HitProxyConsumer (passed on to FSceneRenderer)

		// 0x10B0DC60: the 3240 scene view family constructor (13 stack args) - the 490 FSceneViewFamilyContext has no DeltaWorldTime / WorldBlock;
		// ShowFlags = 0x04023BC203003362 with bit 0x20 cleared before drawing
		FSceneViewFamilyContext ViewFamily((FRenderTarget*)Viewport, (FSceneInterface*)MeshCanvasScene, (QWORD)0x04023BC203003342ULL, Time, Time, WorldBlock, FALSE, bCanvasFlag != 0, bCanvasFlag != 0, 1.f);

		const FLOAT Width  = (RenderBounds[2] - RenderBounds[0]) * TransformedScale.X;
		const FLOAT Height = (RenderBounds[3] - RenderBounds[1]) * TransformedScale.Y;
		const FLOAT PosX = ViewportOffsetX + TransformedPosition.X;
		const FLOAT PosY = ViewportOffsetY + TransformedPosition.Y;
		const FLOAT ViewWidth  = (FLOAT)Viewport->GetSizeX();
		const FLOAT ViewHeight = (FLOAT)Viewport->GetSizeY();
		const FVector2D Size(ViewportScaleX * (Width / ViewWidth), ViewportScaleY * (Height / ViewHeight));
		const FVector2D Pos(PosX / (FLOAT)Viewport->GetSizeX(), PosY / (FLOAT)Viewport->GetSizeY());

		// MeshCanvasScene vtable +0x78 (slot 30) = FCanvasScene::CalcSceneView(ViewFamily, Offset, Size, Viewport, NULL, NULL)
		((FCanvasScene*)MeshCanvasScene)->CalcSceneView(&ViewFamily, Pos, Size, (FViewport*)Viewport, NULL, NULL);

		BeginRenderingViewFamily(Canvas, &ViewFamily);	// 0x10F99310
	}
}

#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIDataStore_Options
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111F7F70  vtable slot 72 +288 (GetSupportedDataFields). One field per OptionProviders PAIR: GenerateKeyArray on a multimap
// repeats a key for every value, so a key with N providers yields N identical fields, each listing all N providers (as in the exe).
void UHuxleyUIDataStore_Options::GetSupportedDataFields(TArray<FUIDataProviderField>& out_Fields)
{
	out_Fields.Empty(0);						// 0x10D325A0 (Slack 0)
	TArray<FName> Keys;
	((TMultiMap<FName, UUIDataProvider*>*)&OptionProviders)->GenerateKeyArray(Keys);	// 0x111EC9F0
	for (INT KeyIndex = 0; KeyIndex < Keys.Num(); KeyIndex++)
	{
		TArray<UUIDataProvider*> Providers;
		((TMultiMap<FName, UUIDataProvider*>*)&OptionProviders)->MultiFind(Keys(KeyIndex), Providers);	// 0x111EC940
		new(out_Fields) FUIDataProviderField(Keys(KeyIndex), Providers);		// 0x10D35870
	}
}

#endif

/*-----------------------------------------------------------------------------
	UHuxleyProfileSettings
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111F8290  non-virtual (name is a guess). Rebuilds the derived state after the profile settings changed: (1) the resolution value
// mappings of profile setting 502 from the client's supported resolutions, selecting the current one, and (2) every key binding's
// Keys[2] from its stored profile setting ("KeyA,KeyB") or, when none is stored, from the default input classes.
// 0x111FA210  vtable slot 94 +376: overrides the UOnlineProfileSettings hook the profile data store calls right after constructing
// the profile (before binding it), so the resolution value mappings exist before the profile provider caches them.
void UHuxleyProfileSettings::PostCreate()
{
	RefreshFromProfileSettings();
}

void UHuxleyProfileSettings::RefreshFromProfileSettings()
{
	// --- (1) resolution list (profile setting id 502)
	if (GEngine && GEngine->Client && GEngine->GameViewport && GEngine->GameViewport->Viewport)	// +0x29C Client, +0x2AC GameViewport, viewport +0x4C
	{
		for (INT MappingIndex = 0; MappingIndex < ProfileMappings.Num(); MappingIndex++)
		{
			if (ProfileMappings(MappingIndex).Id == 502)
			{
				FSettingsPropertyPropertyMetaData& Mapping = ProfileMappings(MappingIndex);
				Mapping.ValueMappings.Empty(0);

				TArray<FHxScreenResolution3240> Resolutions;
				GEngine->Client->GetSupportedResolutions(*(TArray<UClient::FClientDisplayMode>*)&Resolutions);	// UClient slot 78 (named; 12-byte records)
				for (INT Index = 0; Index < Resolutions.Num(); Index++)
				{
					FIdToStringMapping NewMapping;
					NewMapping.Id = Index;
					NewMapping.Name = FName(*FString::Printf(TEXT("%dx%d"), Resolutions(Index).ResX, Resolutions(Index).ResY), FNAME_Add);
					Mapping.ValueMappings.AddItem(NewMapping);
					if ((UINT)Resolutions(Index).ResX == GEngine->GameViewport->Viewport->GetSizeX()
						&& (UINT)Resolutions(Index).ResY == GEngine->GameViewport->Viewport->GetSizeY())
					{
						SetProfileSettingValueId(502, Index);		// vtable +328, slot 82
					}
				}
				break;
			}
		}
	}

	// --- (2) key bindings
	for (INT BindingIndex = 0; BindingIndex < KeyBindings.Num(); BindingIndex++)
	{
		FKeyBinding* Binding = &KeyBindings(BindingIndex);
		INT SettingIndex = INDEX_NONE;
		for (INT Index = 0; Index < ProfileSettings.Num(); Index++)
		{
			// FOnlineProfileSetting: PropertyId at +4, FSettingsData at +8 (24-byte elements)
			if (HXUI_RAW(INT, &ProfileSettings(Index), 4) == Binding->PID)
			{
				SettingIndex = Index;
				break;
			}
		}

		if (SettingIndex != INDEX_NONE)
		{
			FString Stored;
			Port3240_SettingsData_GetStringValue((BYTE*)&ProfileSettings(SettingIndex) + 8, Stored);	// 0x10AF9AC0
			if (Stored.Len() > 0)
			{
				TArray<FString> Parts;
				Stored.ParseIntoArray(&Parts, TEXT(","), TRUE);
				// QUIRK: no bound check. More than two parts write past Keys[1] into the next binding's PID/Category/Command.
				for (INT Part = 0; Part < Parts.Num(); Part++)
				{
					(&Binding->Keys[0])[Part] = FName(*Parts(Part), FNAME_Add);
				}
			}
			else
			{
				Binding->Keys[0] = FName(TEXT(""), FNAME_Add);	// word_11FA43A4 is the empty string -> NAME_None
			}
		}
		else
		{
			// Not stored: take the first two keys bound to the command in the default input of UHuxleyPlayerInput, then of
			// UHuxleyMMOPlayerInput. QUIRK: the key counter restarts for the second class, so its first keys that are not already in
			// Keys[0..1] overwrite the first class's results.
			for (INT Pass = 0; Pass < 2; Pass++)
			{
				UObject* DefaultObject = (Pass == 0 ? UHuxleyPlayerInput::StaticClass() : UHuxleyMMOPlayerInput::StaticClass())->GetDefaultObject();
				UPlayerInput* Input = Cast<UPlayerInput>(DefaultObject);
				check(Input);								// .\Src\HuxleyUI.cpp:7532 "Input"
				INT StartIdx = INDEX_NONE;
				for (UINT KeyCount = 0; ; )
				{
					FString Key = GetBindKeyFromCommand(Input, Binding->Command, StartIdx);	// vtable +384 (slot 96)
					if (Key == TEXT("") || StartIdx == INDEX_NONE)
					{
						break;
					}
					UBOOL bDuplicate = FALSE;
					for (INT Slot = 0; Slot < 2; Slot++)
					{
						if (appStricmp(*Key, *Binding->Keys[Slot].ToString()) == 0)
						{
							bDuplicate = TRUE;
						}
					}
					if (!bDuplicate)
					{
						Binding->Keys[KeyCount] = FName(*Key, FNAME_Add);
					}
					--StartIdx;
					if (++KeyCount >= 2)
					{
						break;
					}
				}
			}
		}
	}
}

// 0x111F8950  non-virtual (name is a guess; called by UHuxleyUIInputBindingList::SetToDefault). Clears every key binding's keys
// and drops its stored profile setting, rebuilds the defaults and refreshes every binding list.
void UHuxleyProfileSettings::ResetKeyBindingsToDefault()
{
	for (INT BindingIndex = 0; BindingIndex < KeyBindings.Num(); BindingIndex++)
	{
		KeyBindings(BindingIndex).Keys[0] = FName(NAME_None);
		KeyBindings(BindingIndex).Keys[1] = FName(NAME_None);
		for (INT Index = 0; Index < ProfileSettings.Num(); Index++)
		{
			if (HXUI_RAW(INT, &ProfileSettings(Index), 4) == KeyBindings(BindingIndex).PID)
			{
				ProfileSettings.Remove(Index, 1);		// 0x10F5D110 (24-byte elements); the scan stops at the first match
				break;
			}
		}
	}
	RefreshFromProfileSettings();
	for (INT ListIndex = 0; ListIndex < BindingLists.Num(); ListIndex++)
	{
		BindingLists(ListIndex)->RefreshListData(TRUE);	// vtable +744, slot 186
	}
}

#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIInputBindingList
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111F8B80  vtable slot 209 +836 (SetToDefault, native). The `this+275` call is the IUIDataStoreSubscriber interface (vptr at
// +0x44C) slot 3 RefreshSubscriberValue(-1); its result becomes the exe function's return value (the script signature is void).
void UHuxleyUIInputBindingList::SetToDefault()
{
	if (GIsGame)
	{
		if (Profile)
		{
			Profile->ResetKeyBindingsToDefault();	// 0x111F8950
		}
	}
	RefreshSubscriberValue(INDEX_NONE);
}

#endif

/*-----------------------------------------------------------------------------
	IUIDataStoreSubscriber::ClearBoundDataStores, shared by UHuxleyUIIndexImage, UHuxleyUIArrayImage and UHuxleyUIBattleFieldLink
	(IUIDataStorePublisher interface table slot 5; the exe has one function). `this` is the interface subobject at widget +0x44C.
-----------------------------------------------------------------------------*/

// 0x111F8BB0  (written once, as UHuxleyUIIndexImage)
void UHuxleyUIIndexImage::ClearBoundDataStores()
{
	// Engine template: clear every data binding the widget exposes (the binding map is never filled here, so the loop is empty
	// in the exe), then tell every bound data store this subscriber detached.
	TMultiMap<FName, FUIDataStoreBinding*> BindingMap;
	GetDataBindings(BindingMap);					// 0x10D07E50
	TArray<FUIDataStoreBinding*> Bindings;
	BindingMap.GenerateValueArray(Bindings);		// 0x10CE4200
	for (INT Index = 0; Index < Bindings.Num(); Index++)
	{
		Bindings(Index)->ClearDataBinding();		// 0x10E8A490
	}

	TArray<UUIDataStore*> DataStores;
	GetBoundDataStores(DataStores);					// interface slot 4 (+16)
	for (INT Index = 0; Index < DataStores.Num(); Index++)
	{
		TScriptInterface<IUIDataStoreSubscriber> Self;
		Self.SetObject(this);
		Self.SetInterface((IUIDataStoreSubscriber*)this);
		DataStores(Index)->eventSubscriberDetached(Self);	// FindFunctionChecked(stru_123D8E38) + ProcessEvent
	}
}
