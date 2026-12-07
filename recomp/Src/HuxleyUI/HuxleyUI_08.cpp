// HuxleyUI_08.cpp - huxleyui.cpp reconstruction, slice 08 (idx 342-367, 0x111F0B10 - 0x111F37A0, 26 functions).
// 26 hand-written functions below; nothing in this slice is generated (no event wrappers, no IMPLEMENT_CLASS pieces).
//
// Many of these are IUIDataStoreSubscriber / IUIListElementProvider interface thunks: the exe's `this` is the interface
// subobject, which the generated headers hide (the member function here is called on the full object). The
// comments give the interface offset where it matters.
//
// Engine members are named after the reference headers; where the exe reads a member at a different offset than
// recomp\Inc says, the comment gives "exe +0x... (Inc +0x...)" and NOTES section 3 has the evidence.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyUI_08.types.h"

/*-----------------------------------------------------------------------------
	Engine routines and globals this slice uses that the reference headers do not have in this form.
	All 0xADDR are exe addresses; names are descriptive.
-----------------------------------------------------------------------------*/

// UIKEY_QuickTransaction / UIKEY_PrevText / UIKEY_NextText now come from the engine's UnUIKeys.h.
// The engine-side key name table (Port3240_ui.cpp HxKeyNameTable): 142 FNames in UnKeys.h order; entry 13 is KEY_Escape.
extern FName HxKeyNameTable[142];		// 0x123D9064
#define HX_KEY_NAME_COUNT 142

// UHuxleyUIWidget: the native interface class (IMPLEMENT_CLASS'ed interface "HuxleyUIWidget" in package HuxleyGame).
// Lazily created static class global 0x123F114C (created by 0x111E9E50("HuxleyGame") + 0x111E0AA0).
extern UClass* HxStaticClass_HuxleyUIWidget();

// 0x10D04B80: UUIObject::GetDefaultDataStores (adds the ToolTip / ContextMenuData resolved data stores with AddUniqueItem).
extern void HxEngine_UIObject_GetDefaultDataStores(UUIObject* Widget, TArray<UUIDataStore*>& out_BoundDataStores);

// 0x10E8B570: UUIString::GetResolvedDataStores (Nodes array at +0x4C/+0x50; adds each node's data store with AddUniqueItem)
extern void HxEngine_UIString_GetResolvedDataStores(UUIString* String, TArray<UUIDataStore*>& out_DataStores);

// 0x10D05010: UUIImage::GetBoundDataStores (the interface thunk): adds ToolTip's, ContextMenuData's and ImageDataSource's
// resolved data stores (AddUniqueItem each).

// 0x111EC940: TMultiMap<FName, UObject*>::MultiFind(FName Key, TArray<UObject*>& out_Values) on the 3240 map layout
// (the reference TMap is a different layout, so UHuxleyUIDataStore_Options::OptionProviders can't use it).

// 0x10C3FCE0-style class getters for the Engine classes the button code activates states/events by (lazy globals
// 0x123DC10C = UUIState_Pressed, 0x123DC6CC = UUIEvent_OnDoubleClick); the ref headers' StaticClass() is used below.

// 0x10F87CD0: FCanvas::TransformStack (a TArray of 80-byte FTransformEntry at Canvas+0x38) .Last(0), returning its matrix.
// The exe reads the top matrix directly; the reference FCanvas::GetTransform() multiplies by the inverse of the bottom one.
// 64BIT: raw 32-bit offsets.
static inline const FMatrix* HxCanvasTopTransform(FCanvas* Canvas)
{
	// the engine's FCanvas::TransformStack now holds the exe's 80-byte FTransformEntry (matrix + CRC) but stays private (and the
	// rest of FCanvas is not at the exe offsets): the named accessor returns the same top entry's matrix
	return &Canvas->GetFullTransform();
}
// FCanvas::RenderTarget is at Canvas+0x1C (GetSizeX/GetSizeY are vtable +8/+12 in 3240)
static inline FRenderTarget* HxCanvasRenderTarget(FCanvas* Canvas)
{
	return Canvas->GetRenderTarget();		// our FCanvas layout differs from the exe's (+0x1C)
}

/*-----------------------------------------------------------------------------
	UHuxleyUIChatEditBox   (0x111F0B10, 0x111F0BA0)
	Exe members (match the regenerated header): History +0x4E0, CurrentHistory +0x4EC, Prefix +0x4B4, iInputMode +0x4C0.
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F0B10  slot 110 (+440): UUIScreenObject::GetSupportedUIActionKeyNames
void UHuxleyUIChatEditBox::GetSupportedUIActionKeyNames(TArray<FName>& out_KeyNames)
{
	UHuxleyUIEditBox::GetSupportedUIActionKeyNames(out_KeyNames);	// 0x111F0850
	out_KeyNames.AddItem(UIKEY_PrevText);
	out_KeyNames.AddItem(UIKEY_NextText);
}

// 0x111F0BA0  slot 182 (+728): UHuxleyUIEditBox::ProcessControlChar. History navigation: PrevText / NextText step through the
// stored chat lines (clamped, no wrap) and restore the entry's Prefix and input mode (the Text itself is not touched here).
UBOOL UHuxleyUIChatEditBox::ProcessControlChar(const FSubscribedInputEventParameters& EventParms)
{
	if (StringRenderComponent && EventParms.EventType != IE_Released && EventParms.EventType != IE_DoubleClick)
	{
		if (EventParms.InputAliasName == UIKEY_PrevText)
		{
			if (History.Num() > 0)
			{
				CurrentHistory--;
				CurrentHistory = (CurrentHistory <= 0) ? 0 : CurrentHistory;
				Prefix = History(CurrentHistory).Prefix;			// 0x10B84700 (FString assign), this+0x4B4
				iInputMode = History(CurrentHistory).Mode;			// this+0x4C0
			}
			return TRUE;
		}
		if (EventParms.InputAliasName == UIKEY_NextText)			// out-of-line FName == (0x10906830)
		{
			if (History.Num() > 0)
			{
				CurrentHistory++;
				INT LastIndex = History.Num() - 1;
				if (LastIndex <= CurrentHistory)
				{
					CurrentHistory = LastIndex;
				}
				Prefix = History(CurrentHistory).Prefix;
				iInputMode = History(CurrentHistory).Mode;
			}
			return TRUE;
		}
	}
	return UHuxleyUIEditBox::ProcessControlChar(EventParms);		// 0x111E85F0
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIQuestState   (0x111F0C90, 0x111F0CF0)
	IUIDataStoreSubscriber interface subobject at +0x450 (secondary vtable 0x11FB0160 slots 4 and 5).
-----------------------------------------------------------------------------*/

// 0x111F0C90  interface +16: GetBoundDataStores
void UHuxleyUIQuestState::GetBoundDataStores(TArray<UUIDataStore*>& out_BoundDataStores)
{
	HxEngine_UIObject_GetDefaultDataStores(this, out_BoundDataStores);		// 0x10D04B80
	if (DataSource.ResolvedDataStore)										// exe subobject +0x44 = object +0x494
	{
		out_BoundDataStores.AddItem(DataSource.ResolvedDataStore);			// plain add, not AddUniqueItem
	}
}

// 0x111F0CF0  interface +20: ClearBoundDataStores. Unlike the engine's version it does not clear the bindings first;
// it only tells every bound data store that this subscriber is gone.
void UHuxleyUIQuestState::ClearBoundDataStores()
{
	TArray<UUIDataStore*> DataStores;
	GetBoundDataStores(DataStores);											// interface vtable +16 (virtual)
	for (INT StoreIndex = 0; StoreIndex < DataStores.Num(); StoreIndex++)
	{
		TScriptInterface<IUIDataStoreSubscriber> Subscriber(this);
		DataStores(StoreIndex)->eventSubscriberDetached(Subscriber);		// FindFunctionChecked(SubscriberDetached) + ProcessEvent
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyUIDynamicFieldProvider   (0x111F0DC0; also reached through UHuxleyControlSettingsDataProvider)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F0DC0  slot 94 (+376), new virtual (name is a guess). Appends a field called FieldName unless one already exists for that
// (name, array index) pair; the index is not stored in the field (array elements are recognised by position among the
// same-named fields, see FindArrayElementFieldIndex, slot 95). In game the runtime array is used, in the editor the persistent one.
UBOOL UHuxleyUIDynamicFieldProvider::AddArrayElementField(FName FieldName, INT ArrayIndex, INT* out_FieldIndex)
{
	if (FieldName == NAME_None || FindArrayElementFieldIndex(FieldName, ArrayIndex) != -1)
	{
		return FALSE;
	}

	TArray<FUIProviderScriptFieldValue>& Fields = GIsGame ? RuntimeDataFields : PersistentDataFields;	// this+108 / this+96
	FUIProviderScriptFieldValue* NewField = new(Fields) FUIProviderScriptFieldValue(EC_EventParm);		// 60 bytes, zeroed
	NewField->PropertyTag = FieldName;
	NewField->PropertyType = DATATYPE_Property;							// byte +8 = 0
	if (out_FieldIndex)
	{
		*out_FieldIndex = Fields.Num() - 1;
	}
	return TRUE;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIImage   (0x111F0E80)   interface subobject at +0x44C (secondary vtable slot 4)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F0E80  interface +16: GetBoundDataStores
void UHuxleyUIImage::GetBoundDataStores(TArray<UUIDataStore*>& out_BoundDataStores)
{
	UUIImage::GetBoundDataStores(out_BoundDataStores);			// 0x10D05010
	if (CoordinateDataSource.ResolvedDataStore)							// exe subobject +0x78 = object +0x4C4 (matches Inc)
	{
		out_BoundDataStores.AddItem(CoordinateDataSource.ResolvedDataStore);
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIComboBox   (0x111F0ED0 - 0x111F1260)
	IUIDataStoreSubscriber/Publisher interface subobject at +0x46C. CaptionDataSource +0x4E8, StringRenderComponent +0x518,
	ComboDataSource +0x51C (ResolvedDataStore +0x548) - the regenerated header agrees.
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F0ED0  slot 109 (+436): UUIScreenObject::Initialize (the UUILabelButton pattern, with UUIEventButton as the super)
void UHuxleyUIComboBox::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	if (StringRenderComponent != NULL)
	{
		TScriptInterface<IUIDataStoreSubscriber> Subscriber(this);
		StringRenderComponent->InitializeComponent(&Subscriber);			// vtable +288
	}
	UUIEventButton::Initialize(inOwnerScene, inOwner);					// 0x111E8070
}

// 0x111F0F20  slot 161 (+644): UUIObject::InitializeStyleSubscribers
void UHuxleyUIComboBox::InitializeStyleSubscribers()
{
	UUIEventButton::InitializeStyleSubscribers();							// 0x10CFE4B0
	AddStyleSubscriber(StringRenderComponent);								// subscriber = comp + 0x80 (IUIStyleResolver), no NULL check
}

// 0x111F0F70  slot 19 (+76): UObject::PreEditChange(FEditPropertyChain&). The UUILabelButton one.
void UHuxleyUIComboBox::PreEditChange(FEditPropertyChain& PropertyThatChanged)
{
	UUIEventButton::PreEditChange(PropertyThatChanged);						// 0x10CFE500
	if (PropertyThatChanged.Num() > 0)
	{
		UProperty* MemberProperty = PropertyThatChanged.GetActiveMemberNode()->GetValue();	// 0x10A07550
		if (MemberProperty != NULL)
		{
			FName PropertyName = MemberProperty->GetFName();
			if (PropertyName == FName(TEXT("StringRenderComponent")))
			{
				UProperty* ModifiedProperty = PropertyThatChanged.GetTail()->GetValue();
				if (MemberProperty == ModifiedProperty && StringRenderComponent != NULL)
				{
					RemoveStyleSubscriber(StringRenderComponent);
				}
			}
		}
	}
}

// 0x111F1010  slot 21 (+84): UObject::PostEditChange(FEditPropertyChain&). The UUILabelButton one with CaptionDataSource /
// StringRenderComponent, with Huxley's own clip-mode test (see NOTES).
void UHuxleyUIComboBox::PostEditChange(FEditPropertyChain& PropertyThatChanged)
{
	if (PropertyThatChanged.Num() > 0)
	{
		UProperty* MemberProperty = PropertyThatChanged.GetActiveMemberNode()->GetValue();
		if (MemberProperty != NULL)
		{
			FName PropertyName = MemberProperty->GetFName();
			if (PropertyName == FName(TEXT("CaptionDataSource")))
			{
				if (RefreshSubscriberValue(-1))								// interface vtable +12
				{
					if (StringRenderComponent->IsAutoSizeEnabled(UIORIENT_Horizontal)	// comp+180 & 1
						|| StringRenderComponent->IsAutoSizeEnabled(UIORIENT_Vertical)	// comp+208 & 1
						|| (StringRenderComponent->GetWrapMode() != CLIP_Normal && StringRenderComponent->GetWrapMode() != CLIP_None))
					{
						RefreshPosition();									// vtable +488
					}
				}
			}
			else if (PropertyName == FName(TEXT("StringRenderComponent")))
			{
				UProperty* ModifiedProperty = PropertyThatChanged.GetTail()->GetValue();
				if (MemberProperty == ModifiedProperty && StringRenderComponent != NULL)
				{
					AddStyleSubscriber(StringRenderComponent);
					TScriptInterface<IUIDataStoreSubscriber> Subscriber(this);
					StringRenderComponent->InitializeComponent(&Subscriber);			// vtable +288
					StringRenderComponent->NotifyResolveStyle(GetActiveSkin(), FALSE, GetCurrentState(-1), NAME_None);	// iface vtable +12
					RefreshSubscriberValue(-1);
				}
			}
		}
	}
	UUIEventButton::PostEditChange(PropertyThatChanged);					// 0x10D1B670
}
#endif

// 0x111F11C0  interface +16: GetBoundDataStores
void UHuxleyUIComboBox::GetBoundDataStores(TArray<UUIDataStore*>& out_BoundDataStores)
{
	if (StringRenderComponent)												// subobject +0xAC = object +0x518
	{
		StringRenderComponent->GetResolvedDataStores(out_BoundDataStores);	// vtable +312
	}
	if (ComboDataSource.ResolvedDataStore)									// subobject +0xDC = object +0x548
	{
		out_BoundDataStores.AddItem(ComboDataSource.ResolvedDataStore);		// plain add
	}
	HxEngine_UIObject_GetDefaultDataStores(this, out_BoundDataStores);		// 0x10D04B80
	if (ToolTipString)														// subobject +0x38 = object +0x4A4: UUIEventButton::ToolTipString
	{
		HxEngine_UIString_GetResolvedDataStores(ToolTipString, out_BoundDataStores);	// 0x10E8B570
	}
}

// 0x111F1260  interface +24: SaveSubscriberValue. BindingIndex is ignored; only the caption binding is published.
UBOOL UHuxleyUIComboBox::SaveSubscriberValue(TArray<UUIDataStore*>& out_BoundDataStores, INT BindingIndex)
{
	TScriptInterface<IUIDataStoreSubscriber> Subscriber(this);
	if (!CaptionDataSource.ResolveMarkup(Subscriber))						// 0x10E8B5F0
	{
		return FALSE;
	}

	FUIProviderScriptFieldValue Value(EC_EventParm);						// 60 bytes zeroed, PropertyType = 0
	Value.PropertyType = DATATYPE_Property;
	Value.StringValue = StringRenderComponent->GetValue(TRUE);				// vtable +284, no NULL check
	CaptionDataSource.SetBindingValue(Value);								// 0x10E87D90
	return TRUE;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIScene   (0x111F1360)   also UHuxleyBattleInviteScene, UHuxleyDNTScene, UHuxleyUIScene_MessageBox
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F1360  slot 144 (+576): Tick. Runs the script Tick event in game, then ticks every child that implements the
// HuxleyUIWidget interface.
void UHuxleyUIScene::Tick(FLOAT DeltaSeconds)
{
	UUIScene::Tick(DeltaSeconds);											// 0x10CEB200
	if (GIsGame)
	{
		eventTick(DeltaSeconds);											// 0x111DC360
	}
	for (INT ChildIndex = 0; ChildIndex < Children.Num(); ChildIndex++)	// Children.Num() re-read every pass
	{
		IHxUIWidgetTick* Widget = (IHxUIWidgetTick*)Children(ChildIndex)->GetInterfaceAddress(HxStaticClass_HuxleyUIWidget());	// 0x109A3A10
		if (Widget)
		{
			Widget->TickWidget(DeltaSeconds);								// interface vtable +4
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIItemSlotButton   (0x111F13F0, 0x111F1440)
	HighlightImageComponent +0x504.
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F13F0  slot 161 (+644): UUIObject::InitializeStyleSubscribers
void UHuxleyUIItemSlotButton::InitializeStyleSubscribers()
{
	UUIEventButton::InitializeStyleSubscribers();							// 0x10CFE4B0
	AddStyleSubscriber(HighlightImageComponent);							// no NULL check on the component
}

// 0x111F1440  slot 110 (+440): UUIScreenObject::GetSupportedUIActionKeyNames
void UHuxleyUIItemSlotButton::GetSupportedUIActionKeyNames(TArray<FName>& out_KeyNames)
{
	UUIEventButton::GetSupportedUIActionKeyNames(out_KeyNames);			// 0x111F0670
	out_KeyNames.AddItem(UIKEY_QuickTransaction);
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUICommButton   (0x111F1490)
	Exe: NumberLabel +0x4A4, Number +0x4A8.
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F1490  slot 21 (+84): UObject::PostEditChange(FEditPropertyChain&). Editing Number refreshes the number label's caption.
void UHuxleyUICommButton::PostEditChange(FEditPropertyChain& PropertyThatChanged)
{
	if (PropertyThatChanged.Num() > 0)
	{
		UProperty* ChangedProperty = PropertyThatChanged.GetActiveMemberNode()->GetValue();	// 0x10A07550, unchecked
		if (ChangedProperty)
		{
			if (ChangedProperty->GetFName() == FName(TEXT("Number")))
			{
				NumberLabel->SetCaption(FString::Printf(TEXT("%d"), Number));	// vtable +708, no NULL check on the label
			}
		}
	}
	UUILabelButton::PostEditChange(PropertyThatChanged);					// 0x10D1B810
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIMeshWidget   (0x111F1570, 0x111F16D0)   also UHuxleyUIRandomAnimMeshWidget
	Called back to back by Render_Widget (0x111F7BC0) with the canvas.
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F1570  slot 196 (+784), new virtual (name is a guess). Works out how much of the canvas transform is scale: projects the
// canvas's top-right corner (W, H, 1) and the origin and stores the difference as the mesh scale (x, -y, depth).
// The multiplications by 0.0 are kept as the exe has them.
void UHuxleyUIMeshWidget::UpdateTransformedScale(FCanvas* Canvas)
{
	const FMatrix* M = HxCanvasTopTransform(Canvas);						// 0x10F87CD0 (TransformStack.Last())
	FLOAT OriginX = M->M[1][0] * 0.0f + M->M[0][0] * 0.0f + M->M[2][0] * 0.0f + M->M[3][0];
	FLOAT OriginY = 0.0f * M->M[2][1] + M->M[1][1] * 0.0f + M->M[0][1] * 0.0f + M->M[3][1];

	FRenderTarget* Target = HxCanvasRenderTarget(Canvas);					// Canvas+0x1C
	FLOAT Width = (FLOAT)(UINT)Target->GetSizeX();							// vtable +8
	FLOAT Height = (FLOAT)(UINT)Target->GetSizeY();						// vtable +12

	const FMatrix* M2 = HxCanvasTopTransform(Canvas);
	FLOAT CornerX = M2->M[0][0] * Width + M2->M[1][0] * Height + M2->M[2][0] + M2->M[3][0];
	FLOAT CornerY = M2->M[1][1] * Height + M2->M[0][1] * Width + M2->M[2][1] + M2->M[3][1];
	FLOAT CornerZ = M2->M[1][2] * Height + M2->M[0][2] * Width + M2->M[2][2] + M2->M[3][2];
	FLOAT CornerW = Width * M2->M[0][3] + Height * M2->M[1][3] + M2->M[2][3] + M2->M[3][3];

	FLOAT DeltaX = CornerX - OriginX;
	FLOAT DeltaY = CornerY - OriginY;
	TransformedScale.X = DeltaX / CornerW * 0.5f;
	TransformedScale.Y = 0.5f * (-DeltaY / CornerW);
	TransformedScale.Z = CornerZ / CornerW;
}

// 0x111F16D0  slot 197 (+788), new virtual (name is a guess). Projects the widget's anchor point (its top-left corner, or the
// centre on an axis whose bAlign...Center bit is set, whole-pixel arithmetic) through the canvas transform into viewport
// pixels and stores it as TransformedPosition (x px, y px, depth).
void UHuxleyUIMeshWidget::UpdateTransformedPosition(FCanvas* Canvas)
{
	INT AnchorX = (INT)RenderBounds[UIFACE_Left];
	FLOAT Top = RenderBounds[UIFACE_Top];
	INT AnchorY = (INT)Top;
	if (bAlginWidthCenter)
	{
		AnchorX = (INT)(RenderBounds[UIFACE_Left] + (DOUBLE)(INT)((RenderBounds[UIFACE_Right] - RenderBounds[UIFACE_Left]) * 0.5f));
	}
	if (bAlginHeightCenter)
	{
		AnchorY = (INT)(Top + (DOUBLE)(INT)(0.5f * (RenderBounds[UIFACE_Bottom] - Top)));
	}
	FLOAT X = (FLOAT)AnchorX;
	FLOAT Y = (FLOAT)AnchorY;

	const FMatrix* M = HxCanvasTopTransform(Canvas);
	FLOAT ProjX = M->M[2][0] * 0.0f + M->M[0][0] * X + M->M[1][0] * Y + M->M[3][0];
	FLOAT ProjY = M->M[0][1] * X + M->M[1][1] * Y + M->M[2][1] * 0.0f + M->M[3][1];
	FLOAT ProjZ = M->M[0][2] * X + M->M[1][2] * Y + M->M[2][2] * 0.0f + M->M[3][2];
	FLOAT ProjW = 0.0f * M->M[2][3] + Y * M->M[1][3] + X * M->M[0][3] + M->M[3][3];

	FRenderTarget* Target = HxCanvasRenderTarget(Canvas);
	TransformedPosition.X = (DOUBLE)(UINT)Target->GetSizeX() * (ProjX / ProjW * 0.5f + 0.5f);
	TransformedPosition.Y = (0.5f - ProjY / ProjW * 0.5f) * (DOUBLE)(UINT)Target->GetSizeY();
	TransformedPosition.Z = ProjZ / ProjW;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIDataStore_Options   (0x111F18A0)   IUIListElementProvider subobject at +0x80 (secondary vtable slot 7)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F18A0  interface +28: GetElementCellValueProvider(FieldName, ListIndex). Returns the ListIndex-th option provider
// registered under FieldName (OptionProviders is a multimap, +0xA4), as its list-element-cell interface (+0x6C in the provider).
TScriptInterface<IUIListElementCellProvider> UHuxleyUIDataStore_Options::GetElementCellValueProvider(FName FieldName, INT ListIndex)
{
	TScriptInterface<IUIListElementCellProvider> Result;				// {0, 0}
	TArray<UObject*> Providers;
	((TMultiMap<FName, UObject*>*)&OptionProviders)->MultiFind(FieldName, Providers);		// 0x111EC940
	if (ListIndex >= 0 && ListIndex < Providers.Num())
	{
		Result = TScriptInterface<IUIListElementCellProvider>(Cast<UUIResourceDataProvider>(Providers(ListIndex)));	// obj and obj+0x6C (NULL stays NULL)
	}
	return Result;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyProfileSettings   (0x111F1940)
-----------------------------------------------------------------------------*/

// 0x111F1940  slot 97 (+388): UpdateInputBindingsFrom. Mirrors the profile's KeyBindings into the live PlayerInput.Bindings and
// back into the profile settings:
//   1. for every KeyBinding that applies to this kind of input (city input skips the Battle/Quest ones, any other input skips
//      the City ones), write its (up to two) keys over the key bindings the PlayerInput already has for that Command, walking the
//      PlayerInput list backwards; extra keys get a new binding inserted next to the last one (copy of its Command);
//      leftover older bindings of the Command are cleared to None. A key that is already bound without modifiers elsewhere
//      further down the list is cleared first so a key never has two plain bindings.
//   2. for every KeyBinding write "KeyA,KeyB" (key names without the instance number) into the profile setting with its PID,
//      creating the setting when missing.
void UHuxleyProfileSettings::UpdateInputBindingsFrom(UPlayerInput* Input)
{
	enum { Key_Common = 0, Key_Battle = 1, Key_Quest = 2, Key_City = 3 };	// EKeyBindingCategory

	for (INT BindingIndex = 0; BindingIndex < KeyBindings.Num(); BindingIndex++)
	{
		FKeyBinding& KeyBinding = KeyBindings(BindingIndex);	// this+0x88 (data) / +0x8C (num), 48-byte elements

		// UHuxleyMMOPlayerInput = the city input. (A NULL class counts as "is".)
		UClass* CityInputClass = UHuxleyMMOPlayerInput::StaticClass();		// lazy class global 0x123F1354
		UBOOL bCityInput = CityInputClass == NULL || Input->GetClass()->IsChildOf(CityInputClass);
		if (bCityInput)
		{
			if (KeyBinding.Category == Key_Battle || KeyBinding.Category == Key_Quest)
			{
				continue;
			}
		}
		else if (KeyBinding.Category == Key_City)
		{
			continue;
		}

		INT StartIdx = -1;			// v63: where the next GetBindKeyFromCommand search starts / ended
		INT InsertIdx = -1;			// v67: index of the last binding written
		INT LastIdx = -1;			// v8
		UBOOL bReachedStart = FALSE;	// v68: the search got to index 0

		for (INT KeySlot = 0; KeySlot < 2; KeySlot++)
		{
			const FName Key = KeyBinding.Keys[KeySlot];
			if (Key == NAME_None)
			{
				continue;
			}

			// Is there (another) PlayerInput binding with this command below StartIdx?
			UBOOL bFound;
			if (bReachedStart)
			{
				bFound = FALSE;
			}
			else
			{
				FString CommandKey = GetBindKeyFromCommand(Input, KeyBinding.Command, StartIdx);	// virtual +384 (slot 96)
				bFound = TRUE;
				if (appStricmp(*CommandKey, TEXT("")) == 0)
				{
					bFound = FALSE;
				}
			}

			if (bFound)
			{
				for (INT OtherIdx = StartIdx + 1; OtherIdx < Input->Bindings.Num(); OtherIdx++)
				{
					FKeyBind& Other = Input->Bindings(OtherIdx);		// 24-byte elements at Input+0x74
					if (Other.Name == Key && !Other.Control && !Other.Shift && !Other.Alt)	// (flags & 7) == 0
					{
						Other.Name = NAME_None;
					}
				}
				Input->Bindings(StartIdx).Name = Key;
				LastIdx = StartIdx;
				InsertIdx = StartIdx;
				if (StartIdx == 0)
				{
					bReachedStart = TRUE;
				}
				StartIdx = StartIdx - 1;
			}
			else if (LastIdx > -1)
			{
				for (INT OtherIdx = LastIdx; OtherIdx < Input->Bindings.Num(); OtherIdx++)
				{
					FKeyBind& Other = Input->Bindings(OtherIdx);
					if (Other.Name == Key && !Other.Control && !Other.Shift && !Other.Alt)
					{
						Other.Name = NAME_None;
					}
				}
				// insert a new binding in front of the last one written and copy its command
				Input->Bindings.InsertZeroed(InsertIdx, 1);				// 0x1090A3F0
				Input->Bindings(InsertIdx).Command = Input->Bindings(InsertIdx + 1).Command;
				Input->Bindings(InsertIdx).Name = Key;
				LastIdx = InsertIdx;
				StartIdx = InsertIdx - 1;
			}
		}

		// clear the command's remaining (older) bindings
		if (!bReachedStart)
		{
			while (TRUE)
			{
				FString CommandKey = GetBindKeyFromCommand(Input, KeyBinding.Command, StartIdx);
				UBOOL bFoundBinding = appStricmp(*CommandKey, TEXT("")) != 0;
				if (!bFoundBinding)
				{
					break;
				}
				Input->Bindings(StartIdx).Name = NAME_None;
				if (StartIdx == 0)
				{
					break;
				}
				StartIdx--;
			}
		}
	}

	// Write every binding's key list into the profile settings as a string "KeyA,KeyB".
	for (INT BindingIndex = 0; BindingIndex < KeyBindings.Num(); BindingIndex++)
	{
		FKeyBinding& KeyBinding = KeyBindings(BindingIndex);
		FString KeyList;
		for (INT KeySlot = 0; KeySlot < 2; KeySlot++)
		{
			const FName Key = KeyBinding.Keys[KeySlot];
			if (Key != NAME_None)
			{
				if (appStricmp(*KeyList, TEXT("")) == 0)
				{
					KeyList = Key.ToString();									// 0x10996120
				}
				else
				{
					// the exe appends ",%s" built from the raw name-table entry, i.e. without the instance number
					KeyList += FString::Printf(TEXT(",%s"), FName::GetEntry(Key.GetIndex())->Name);	// GNames[Index] + 16, 0x1090B420 (+=)
				}
			}
		}

		// SetProfileSettingValueString(PID, KeyList), spelled out
		INT SettingIndex = 0;
		for (; SettingIndex < ProfileSettings.Num(); SettingIndex++)		// this+0x54 (data) / +0x58 (num), 24-byte elements
		{
			if (ProfileSettings(SettingIndex).ProfileSetting.PropertyId == KeyBinding.PID)
			{
				break;
			}
		}
		if (SettingIndex < ProfileSettings.Num())
		{
			ProfileSettings(SettingIndex).ProfileSetting.Data.SetData(*KeyList);		// 0x10AF9FD0
		}
		else
		{
			FOnlineProfileSetting NewSetting;
			NewSetting.Owner = 0;
			NewSetting.ProfileSetting.PropertyId = KeyBinding.PID;
			appMemzero(&NewSetting.ProfileSetting.Data, sizeof(NewSetting.ProfileSetting.Data));
			NewSetting.ProfileSetting.Data.SetData(*KeyList);
			ProfileSettings.AddItem(NewSetting);								// copy-constructs the element (0x10AFAE50)
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyUIProgressBar   (0x111F2090)
	Exe: bReverse is the bit at +0x524 (matches Inc), RangeAnimation +0x528, ProgressBarValue +0x50C.
-----------------------------------------------------------------------------*/

// 0x111F2090  slot 176 (+704): SetValue. After the normal progress bar SetValue it kicks off the range animation towards the
// new value.
UBOOL UHuxleyUIProgressBar::SetValue(FLOAT NewValue, UBOOL bPercentageValue)
{
	UBOOL bResult = UUIProgressBar::SetValue(NewValue, bPercentageValue);	// 0x10CF2DB0
	if (bResult)
	{
		if (RangeAnimation)
		{
			if (RangeAnimation->Datas.Num() < 1)
			{
				// QUIRK: the exe adds one element copied from an UNINITIALISED stack local (the contents are whatever was on the
				// stack); Start() overwrites the animation data afterwards.
				FRangeAnimationData Uninitialised;
				RangeAnimation->Datas.AddItem(Uninitialised);				// 0x111EC850
			}

			TArray<FUIRangeData> Ranges;
			Ranges.AddItem(ProgressBarValue);								// 0x111EC8D0
			TArray<UBOOL> Reverses;
			UBOOL bReverseBit = bReverse & 1;
			Reverses.AddItem(bReverseBit);									// 0x10C110F0
			RangeAnimation->Start(Ranges, Reverses);						// vtable +288
		}
	}
	return bResult;
}

/*-----------------------------------------------------------------------------
	UHuxleyUISpiderChart   (0x111F2190, 0x111F2340)
-----------------------------------------------------------------------------*/

// 0x111F2190  slot 176 (+704): PlayAnimation. Hands the current Values to the RangeAnimation.
void UHuxleyUISpiderChart::PlayAnimation()
{
	if (RangeAnimation)
	{
		// make sure the animation has an entry for every corner (the new entries are copies of an uninitialised stack
		// local, as in UHuxleyUIProgressBar::SetValue; Start() overwrites them)
		INT Missing = Values.Num() - RangeAnimation->Datas.Num();
		if (Missing > 0)
		{
			FRangeAnimationData Uninitialised;
			do
			{
				RangeAnimation->Datas.AddItem(Uninitialised);				// 0x111EC850
				Missing--;
			}
			while (Missing);
		}

		TArray<FUIRangeData> Ranges;
		TArray<UBOOL> Reverses;
		for (INT CornerIndex = 0; CornerIndex < Values.Num(); CornerIndex++)
		{
			Ranges.AddItem(Values(CornerIndex).RangeData);				// 0x111EC8D0 (bit-masked copy of bIntRange)
			Reverses.AddItem(Values(CornerIndex).bReverse & 1);
		}
		RangeAnimation->Start(Ranges, Reverses);							// vtable +288
	}
}

#if RECOMP_PENDING_DECLS
// 0x111F2340  slot 161 (+644): UUIObject::InitializeStyleSubscribers. No call to the super (the base is a no-op in the exe's
// UUIObject anyway), only the background image component subscribes.
void UHuxleyUISpiderChart::InitializeStyleSubscribers()
{
	AddStyleSubscriber(BackgroundImageComponent);							// BackgroundImageComponent +0x44C, no NULL check
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIInputBinder   (0x111F2380, 0x111F2E40)
	PressKeyText +0x4A4, BoundKey +0x4B0, bWaitingKeyInput bit at +0x4B8, KeyIndex +0x4BC; UUIObject delegates OnPressed +0x3A4,
	OnPressRepeat +0x3B0, OnPressRelease +0x3BC, OnClicked +0x3C8, OnDoubleClick +0x3D4 (all match the regenerated header).
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111F2380  slot 134 (+536): UUIScreenObject::ProcessInputKey. A copy of the (pre-hack) UUIButton::ProcessInputKey for the
// Clicked key, with one difference: on release the binder does not deactivate its pressed state but starts listening
// for the next raw key. NOTE the exe never calls the super and returns FALSE for every other key / event.
UBOOL UHuxleyUIInputBinder::ProcessInputKey(const FSubscribedInputEventParameters& EventParms)
{
	UUIScene* Scene = GetScene();											// vtable +384 (slot 96), kept in a register

	if (EventParms.InputAliasName != UIKEY_Clicked)
	{
		return FALSE;
	}

	if (EventParms.EventType == IE_Pressed || EventParms.EventType == IE_DoubleClick)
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
		ActivateStateByClass(UUIState_Pressed::StaticClass(), EventParms.PlayerIndex, NULL);		// 0x10CEFBC0
		if (bIsDoubleClickPress)
		{
			ActivateEventByClass(EventParms.PlayerIndex, UUIEvent_OnDoubleClick::StaticClass(), this, 0, 0, 0);	// 0x10CFCDF0
		}
		return TRUE;
	}

	if (EventParms.EventType == IE_Repeat)
	{
		PlayUISound(ClickedCue, EventParms.PlayerIndex);					// 0x10CEAB90
		if (DELEGATE_IS_SET(OnPressRepeat))
		{
			delegateOnPressRepeat(this, EventParms.PlayerIndex);
		}
		return TRUE;
	}

	if (EventParms.EventType == IE_Released)
	{
		if (DELEGATE_IS_SET(OnPressRelease))
		{
			delegateOnPressRelease(this, EventParms.PlayerIndex);
		}

		if (IsPressed(EventParms.PlayerIndex, NULL))						// 0x10CF02A0
		{
			PlayUISound(ClickedCue, EventParms.PlayerIndex);

			FVector2D MousePos(0, 0);
			if (!UUIRoot::IsCursorInputKey(EventParms.InputKeyName)			// 0x10CE9F10
				|| !UUIRoot::GetCursorPosition(MousePos, GetScene())		// 0x10CE9DA0
				|| ContainsPoint(MousePos))									// vtable +500
			{
				if (!DELEGATE_IS_SET(OnClicked) || !delegateOnClicked(this, EventParms.PlayerIndex))
				{
					ActivateEventByClass(EventParms.PlayerIndex, UUIEvent_OnClick::StaticClass(), this, 0, 0, 0);
				}
			}

			// Subscribe to every key so ProcessRawInputKey gets to see the next one.
			TArray<FName> AllKeys;
			for (INT KeyIndex = 0; KeyIndex < HX_KEY_NAME_COUNT; KeyIndex++)
			{
				AllKeys.AddItem(HxKeyNameTable[KeyIndex]);
			}
			for (INT KeyIndex = 0; KeyIndex < AllKeys.Num(); KeyIndex++)
			{
				Scene->SubscribeInputEvent(AllKeys(KeyIndex), this, EventParms.PlayerIndex);	// 0x10D0A690, early GetScene() result
			}
		}

		bWaitingKeyInput = TRUE;											// this+0x4B8 |= 1 (done for any release, pressed or not)
		SetCaption(PressKeyText);											// vtable +708
		return TRUE;
	}

	return FALSE;
}
#endif

// 0x111F2E40  slot 180 (+720), new virtual (header CHANGE: virtual): ProcessRawInputKey, bound as OnRawInputKey in
// Initialized. Called for raw keys while the binder is listening.
UBOOL UHuxleyUIInputBinder::ProcessRawInputKey(const FInputEventParameters& EventParms)
{
	if (!bWaitingKeyInput)													// this+0x4B8 & 1
	{
		return FALSE;
	}

	if (EventParms.EventType == IE_Released)
	{
		if (EventParms.InputKeyName != KEY_Escape)						// 8-byte compare with 0x123D90CC
		{
			// pressing the key that is already bound clears the binding, any other key becomes the binding
			if (BoundKey == EventParms.InputKeyName)
			{
				BoundKey = NAME_None;
			}
			else
			{
				BoundKey = EventParms.InputKeyName;							// (both remaining exe branches are the same assignment)
			}
		}
		bWaitingKeyInput = FALSE;											// this+0x4B8 &= ~1

		DeactivateStateByClass(UUIState_Pressed::StaticClass(), EventParms.PlayerIndex, NULL);	// 0x10CEFD40
		// OnKeyBound(KeyIndex, key) - note it reports the key that was pressed, not the resulting BoundKey
#if RECOMP_PENDING_DECLS
		delegateOnKeyBound(KeyIndex, EventParms.InputKeyName);				// 0x111DBEC0 (3 args: index + FName)
#endif

		if (GetScene())														// vtable +384
		{
			// QUIRK: the exe builds the full list of 142 key names here and then throws it away without using it; the
			// per-key subscriptions made by ProcessInputKey are never removed again by this function.
			TArray<FName> AllKeys;
			for (INT KeyIndex = 0; KeyIndex < HX_KEY_NAME_COUNT; KeyIndex++)
			{
				AllKeys.AddItem(HxKeyNameTable[KeyIndex]);
			}
		}
	}
	return TRUE;															// any event type is consumed while waiting
}

/*-----------------------------------------------------------------------------
	UHuxleyUIIndexImage   (0x111F3790)   also UHuxleyUIArrayImage, UHuxleyUIBattleFieldLink (same vtable pointer)
	IUIDataStoreSubscriber subobject at +0x44C (secondary vtable slot 4).
-----------------------------------------------------------------------------*/

// 0x111F3790  interface +16: GetBoundDataStores. UUIImage's version spelled out over GetDefaultDataStores.
void UHuxleyUIIndexImage::GetBoundDataStores(TArray<UUIDataStore*>& out_BoundDataStores)
{
	HxEngine_UIObject_GetDefaultDataStores(this, out_BoundDataStores);		// 0x10D04B80
	if (DataSource.ResolvedDataStore)									// subobject +0x30 = object +0x47C (DataSource at +0x450)
	{
		out_BoundDataStores.AddUniqueItem(DataSource.ResolvedDataStore);	// 0x10CE4C90
	}
}
