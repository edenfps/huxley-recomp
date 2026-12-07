// HuxleyUI_04.cpp - huxleyui.cpp reconstruction, slice 04 (functions idx 194-223 of huxleyui.tags.tsv,
// 0x111E66C0 - 0x111E8A00; decomp/huxleyui.c lines 5382-7314). See HuxleyUI_04.NOTES.md.
//
// The first ten functions are TArray<T>::Remove template instances (generated, listed in the NOTES only). The rest is real
// source: the scene/generic data stores' field lists, the widget list refresh, the bar graph, the editbox input path
// (ProcessInputKey / ProcessControlChar), and the scene client's InputKey / viewport-resize callback.
//
// Declarations the generated headers lack are in HuxleyUI_04.decls; definitions that need them are inside
// RECOMP_PENDING_DECLS.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// 64BIT: raw access to a member at its 32-bit exe offset, for members the layouts do not name.
#define HXUI_RAW(T, Obj, Off) (*(T*)((BYTE*)(Obj) + (Off)))

/*-----------------------------------------------------------------------------
	Engine / unidentified code called from this slice (not part of huxleyui.cpp).
	__fastcall(ecx, edx_unused, ...) stands in for __thiscall on a free declaration. Nothing is linked.
-----------------------------------------------------------------------------*/

// UUIComp_DrawStringEditbox members whose 3240 signature differs from the 490 reference
// UUIComp_DrawString setters (3240 / reference names)
extern UBOOL HxIsWhitespaceChar(TCHAR C);																					// 0x10906710 (cdecl-style single argument)
// UUIComp_DrawImage: SetImage / SetColor (reference names)
// UUIObject / scene client
extern UBOOL __fastcall HxUI_CanAcceptDrop(UUIObject* Target, void* Edx, UUIObject* Dragging, UObject* Data);					// 0x111DB580 (earlier slice of this file)
extern void  __fastcall HxUI_DropOnNothing(UUIObject* Dragging, void* Edx, UObject* Data);										// 0x111DB6C0 (earlier slice of this file)
extern void  __fastcall HxUI_DropOnTarget(UUIObject* Dragging, void* Edx, UObject* TargetInfo, UObject* Data);					// 0x111DB700 (earlier slice of this file)
// Skin-context chain used when UUIEventButton builds its tooltip string (0x10CEB4D0 -> 0x10CEF9F0(-1) -> 0x10E9F0B0 -> 0x10D1F470)

// FName globals (exe 0x123D....). Names verified from the name-table init at 0x10C42EA0.
// Huxley-added UI action keys (Port3240_ui.cpp); the others come from the engine headers (UIKEY_*) / UnKeys.h (KEY_*)
// 3240-only engine code (C:\HuxleyEngine3240\Src\Engine\Src\Port3240_ui.cpp)
extern UBOOL Port3240_UIEditbox_SetCaretPosition(UUIComp_DrawStringEditbox* Comp, INT NewCaretPosition, UBOOL bExtendSelection);	// 0x10D5AE80
extern UBOOL Port3240_UIEditbox_SetSelection(UUIComp_DrawStringEditbox* Comp, INT SelStart, INT SelEnd);							// 0x10D4C730 (-1 = leave that end alone)
extern UBOOL Port3240_UIEditbox_GetSelectionRange(UUIComp_DrawStringEditbox* Comp, INT* OutStart, INT* OutEnd);					// 0x10D53DE0 (TRUE = a non-empty selection)
extern UBOOL Port3240_UIEditbox_SetUserText(UUIComp_DrawStringEditbox* Comp, const FString& NewValue);							// 0x10D5AF50
extern FName UIKEY_ToggleIME;			// 0x123DC2A0
extern FName UIKEY_MoveCursorUp;			// 0x123DC2C0
extern FName UIKEY_MoveCursorDown;		// 0x123DC2C8
// Input key names (engine KEY_ names; which key each is was not resolved)

/*-----------------------------------------------------------------------------
	UHuxleySceneDataStore
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E72A0 [UHuxleySceneDataStore vtable +288, slot 72 = GetSupportedDataFields]
void UHuxleySceneDataStore::GetSupportedDataFields(TArray<FUIDataProviderField>& out_Fields)
{
	if (OwnerScene)
	{
		// 0x10D36070 = USceneDataStore::GetSupportedDataFields (adds the "ParentScene" field and forwards to SceneDataProvider)
		USceneDataStore::GetSupportedDataFields(out_Fields);
	}
	for (INT ProviderIndex = 0; ProviderIndex < DataProviders.Num(); ProviderIndex++)
	{
		UHuxleyUIDynamicDataProvider* Provider = DataProviders(ProviderIndex);
		new(out_Fields) FUIDataProviderField(Provider->Tag, DATATYPE_Provider, Provider);		// 0x10D2D9F0
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIGenericDataStore
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E7330 [vtable +320, slot 80 = InitializeDataStore; UHuxleySettingsDataStore inherits it]
void UHuxleyUIGenericDataStore::InitializeDataStore()
{
	Super::InitializeDataStore();			// nullsub_668
	for (INT ProviderIndex = 0; ProviderIndex < DefaultDataProviders.Num(); ProviderIndex++)
	{
		// 0x111E5250 = ConstructObject<UUIDataProvider>(Class, Outer, NAME_None, 0, NULL)
		UUIDataProvider* NewProvider = ConstructObject<UUIDataProvider>(DefaultDataProviders(ProviderIndex).ProviderType, this);
		AddDataProvider(DefaultDataProviders(ProviderIndex).Tag, NewProvider);	// vtable +340, slot 85
	}
}

// 0x111E7430 [vtable +288, slot 72 = GetSupportedDataFields]
void UHuxleyUIGenericDataStore::GetSupportedDataFields(TArray<FUIDataProviderField>& out_Fields)
{
	for (INT ProviderIndex = 0; ProviderIndex < DataProviders.Num(); ProviderIndex++)
	{
		FDataProviderInfo& Info = DataProviders(ProviderIndex);
		new(out_Fields) FUIDataProviderField(Info.Tag, DATATYPE_Provider, Info.DataProvider);	// 0x10D2D9F0
	}
}

// 0x111E74C0 [vtable +332, slot 83 = ResolveListElementProvider, returns the interface pair through a hidden pointer]
TScriptInterface<IUIListElementProvider> UHuxleyUIGenericDataStore::ResolveListElementProvider(const FString& PropertyName)
{
	TScriptInterface<IUIListElementProvider> Result;
	UUIDataProvider* FieldOwner = NULL;
	FString FieldTag;
	INT ArrayIndex = 0;
	if (ParseDataStoreReference(PropertyName, FieldOwner, FieldTag, ArrayIndex))		// 0x10D35DE0
	{
		Result.SetObject(FieldOwner);
		// QUIRK: FieldOwner->GetInterfaceAddress (0x109A3A10) is called with no NULL check even when
		// ParseDataStoreReference reported success with a NULL owner.
		Result.SetInterface((IUIListElementProvider*)FieldOwner->GetInterfaceAddress(UUIListElementProvider::StaticClass()));
	}
	return Result;
}
#endif

// 0x111E73B0 [vtable +344, slot 86 = GetDataProvider(const FString&), declared in the generated header]
UUIDataProvider* UHuxleyUIGenericDataStore::GetDataProvider(const FString& Markup)
{
	UUIDataProvider* FieldOwner = NULL;
	FString FieldTag;
	INT ArrayIndex = 0;
	ParseDataStoreReference(Markup, FieldOwner, FieldTag, ArrayIndex);		// 0x10D35DE0 (result ignored)
	return FieldOwner;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIWidgetList
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E7580 [vtable +744, slot 186 = RefreshListData(UBOOL bResolveDataSource); Huxley's version never clears the list: it grows or
// shrinks it to the provider's element count and refreshes each element's widgets]
UBOOL UHuxleyUIWidgetList::RefreshListData(UBOOL bResolveDataSource)
{
	// exe +0x610/+0x614 = DataProvider (FScriptInterface), +0x604/+0x608 = DataSource.DataStoreField (FName); the
	// generated layout hides both inside UUIList's 168-byte UnknownData block.
	FScriptInterface& ListProvider = HXUI_RAW(FScriptInterface, this, 0x610);			// 64BIT: object + interface pointer
	FName& DataStoreField = HXUI_RAW(FName, this, 0x604);

	if (!ListProvider.GetObject() || !ListProvider.GetInterface() || bResolveDataSource)
	{
		TScriptInterface<IUIListElementProvider> Resolved = ResolveListElementProvider();		// vtable +740, slot 185
		ListProvider.SetObject(Resolved.GetObject());
		ListProvider.SetInterface(Resolved.GetInterface());
	}
	if (!ListProvider.GetObject() || !ListProvider.GetInterface() || !GIsGame)
	{
		return FALSE;
	}

	TArray<INT> NewElements;
	IUIListElementProvider* Provider = ListProvider.GetObject() ? (IUIListElementProvider*)ListProvider.GetInterface() : NULL;
	if (!Provider->GetListElements(DataStoreField, NewElements))		// interface vtable +12
	{
		return FALSE;
	}

	const INT CurrentCount = GetItemCount();									// vtable +708, slot 177
	if (CurrentCount < NewElements.Num())
	{
		for (INT ElementIndex = CurrentCount; ElementIndex < NewElements.Num(); ElementIndex++)
		{
			InsertElement(ElementIndex, INDEX_NONE, FALSE);						// vtable +752, slot 188
		}
	}
	else if (CurrentCount > NewElements.Num())
	{
		for (INT ElementIndex = CurrentCount - 1; ElementIndex >= NewElements.Num(); ElementIndex--)
		{
			RemoveElement(ElementIndex);										// vtable +704, slot 176
		}
	}
	for (INT ElementIndex = 0; ElementIndex < NewElements.Num(); ElementIndex++)
	{
		RefreshElementWidgets(ElementIndex);									// vtable +820, slot 205
	}
	return TRUE;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIComp_ListPresenterWidgets
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E7710 [vtable +284, slot 71 = RemoveElement(INT RemovalIndex)]
INT UHuxleyUIComp_ListPresenterWidgets::RemoveElement(INT RemovalIndex)
{
	// OwnerList = this+0x28; exe +1564 (0x61C) in the list is its element count
	UUIList* OwnerList = HXUI_RAW(UUIList*, this, 0x28);	// exe +0x28 (3240 UUIComp_ListComponentBase owner)
	if (OwnerList && RemovalIndex >= 0 && RemovalIndex < Elements.Num() && RemovalIndex < HXUI_RAW(INT, OwnerList, 0x61C))
	{
		// 0x10D07740: GUESS UUIScreenObject::RemoveChild(Widget, NULL) on the owner list (ecx lost by the decompiler)
		OwnerList->RemoveChild(Elements(RemovalIndex), NULL);
		Elements.Remove(RemovalIndex, 1);										// 0x111E66C0 family
	}
	return Super::RemoveElement(RemovalIndex);									// 0x10D5CD70
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIBarGraph
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E7770 [vtable +728, slot 182 = new virtual, NAME IS A GUESS]: remembers each section's configured image/opacity so
// UpdateBarGrade can fall back to them.
void UHuxleyUIBarGraph::StoreDefaultBarState()
{
	for (INT SectionIndex = 0; SectionIndex < BarSections.Num(); SectionIndex++)
	{
		FBarSection& Section = BarSections(SectionIndex);
		// QUIRK: 0x10D4BBF0 (GetImage) runs on the component with no NULL check; the loop never skips an empty slot.
		USurface* Image = Section.BarImageComponent->GetImage();
		Section.DefaultTexture = Cast<UTexture2D>(Image);						// class 0x10F68E80 = UTexture2D
		Section.DefaultOpacity = Section.Opacity;
	}
}

// 0x111E7830 [vtable +632, slot 158 = UUIObject::Render_Widget]
void UHuxleyUIBarGraph::Render_Widget(FCanvas* Canvas)
{
	if (BackgroundImageComponent)
	{
		FRenderParameters Parameters(RenderBounds[0], RenderBounds[1], RenderBounds[2] - RenderBounds[0], RenderBounds[3] - RenderBounds[1]);
		BackgroundImageComponent->RenderComponent(Canvas, Parameters);			// vtable +280; the exe's FRenderParameters is 68 bytes
	}
	for (INT SectionIndex = 0; SectionIndex < BarSections.Num(); SectionIndex++)
	{
		FBarSection& Section = BarSections(SectionIndex);
		if (Section.BarImageComponent && Section.bRender)
		{
			FRenderParameters Parameters(Section.BarRenderBounds[0], Section.BarRenderBounds[1],
				Section.BarRenderBounds[2] - Section.BarRenderBounds[0], Section.BarRenderBounds[3] - Section.BarRenderBounds[1]);
			Section.BarImageComponent->SetColor(FLinearColor(1.f, 1.f, 1.f, Section.Opacity));		// 0x10D57340
			Section.BarImageComponent->RenderComponent(Canvas, Parameters);
		}
	}
}

// 0x111E7AB0 [vtable +736, slot 184 = new virtual, NAME IS A GUESS]: positions each section's render rectangle for Value/MaxValue
void UHuxleyUIBarGraph::UpdateBarSections(const FLOAT* Bounds, FLOAT Value, FLOAT MaxValue)
{
	FLOAT BarWidth = 0.f, BarHeight = 0.f;
	GetBarExtents(Bounds, BarWidth, BarHeight);									// vtable +748, slot 187

	FLOAT Ratio = 0.f;
	if (MaxValue > 0.f)
	{
		const FLOAT Quotient = Value / MaxValue;
		Ratio = (Quotient > 1.f) ? 1.f : Quotient;								// no lower clamp
	}

	for (INT SectionIndex = 0; SectionIndex < BarSections.Num(); SectionIndex++)
	{
		FBarSection& Section = BarSections(SectionIndex);
		const FLOAT EndRange = Section.EndRange;
		if (Ratio < EndRange)
		{
			const FLOAT StartRange = Section.StartRange;
			if (Ratio < StartRange || EndRange < Ratio)
			{
				if (StartRange >= Ratio)
				{
					Section.bRender = FALSE;
				}
			}
			else
			{
				Section.bRender = TRUE;
				switch (BarType)
				{
				case 0:		Section.BarRenderBounds[2] = BarWidth * Ratio + Bounds[0];		break;
				case 1:		Section.BarRenderBounds[0] = Bounds[2] - BarWidth * Ratio;		break;
				case 2:		Section.BarRenderBounds[3] = BarHeight * Ratio + Bounds[1];	break;
				case 3:		Section.BarRenderBounds[1] = Bounds[3] - BarHeight * Ratio;	break;
				default:	break;
				}
			}
		}
		else
		{
			Section.bRender = TRUE;
		}
		if (Section.BarRenderBounds[2] > Bounds[2])		Section.BarRenderBounds[2] = Bounds[2];
		if (Bounds[0] > Section.BarRenderBounds[0])		Section.BarRenderBounds[0] = Bounds[0];
		if (Bounds[1] > Section.BarRenderBounds[1])		Section.BarRenderBounds[1] = Bounds[1];
		if (Section.BarRenderBounds[3] > Bounds[3])		Section.BarRenderBounds[3] = Bounds[3];
	}
}

// 0x111E7D00 [vtable +740, slot 185 = new virtual, NAME IS A GUESS]: lays each section out from its Start/End ranges
void UHuxleyUIBarGraph::LayoutBarSections(const FLOAT* Bounds)
{
	FLOAT BarWidth = 0.f, BarHeight = 0.f;
	GetBarExtents(Bounds, BarWidth, BarHeight);									// vtable +748, slot 187

	for (INT SectionIndex = 0; SectionIndex < BarSections.Num(); SectionIndex++)
	{
		FBarSection& Section = BarSections(SectionIndex);
		switch (BarType)
		{
		case 0:
		{
			const FLOAT Offset = Section.StartRange * BarWidth;
			const FLOAT Extent = BarWidth * Section.EndRange;
			Section.BarRenderBounds[1] = Bounds[1];
			Section.BarRenderBounds[3] = Bounds[3];
			Section.BarRenderBounds[0] = Bounds[0] + Offset;
			Section.BarRenderBounds[2] = Section.BarRenderBounds[0] + Extent;
			break;
		}
		case 1:
		{
			const FLOAT Offset = Section.StartRange * BarWidth;
			const FLOAT Extent = BarWidth * Section.EndRange;
			Section.BarRenderBounds[1] = Bounds[1];
			Section.BarRenderBounds[3] = Bounds[3];
			Section.BarRenderBounds[2] = Bounds[2] - Offset;
			Section.BarRenderBounds[0] = Section.BarRenderBounds[2] - Extent;
			break;
		}
		case 2:
		{
			const FLOAT Offset = Section.StartRange * BarHeight;
			const FLOAT Extent = BarHeight * Section.EndRange;
			Section.BarRenderBounds[0] = Bounds[0];
			Section.BarRenderBounds[2] = Bounds[2];
			Section.BarRenderBounds[3] = Bounds[3] - Offset;
			Section.BarRenderBounds[1] = Section.BarRenderBounds[3] - Extent;
			break;
		}
		case 3:
		{
			const FLOAT Offset = Section.StartRange * BarHeight;
			const FLOAT Extent = BarHeight * Section.EndRange;
			Section.BarRenderBounds[0] = Bounds[0];
			Section.BarRenderBounds[2] = Bounds[2];
			Section.BarRenderBounds[1] = Bounds[1] + Offset;
			Section.BarRenderBounds[3] = Section.BarRenderBounds[1] + Extent;
			break;
		}
		default:
			break;
		}
	}
}

// 0x111E7F20 [vtable +744, slot 186 = new virtual, NAME IS A GUESS]: picks the highest grade whose Ratio is reached and applies its
// opacity/texture to every section, or the section's stored defaults when no grade is reached
void UHuxleyUIBarGraph::UpdateBarGrade()
{
	const FLOAT ValueRatio = CurrentValue / MaxValue;
	INT GradeIndex = -1;
	for (INT Index = 0; Index < BarGrades.Num(); Index++)
	{
		if (ValueRatio >= BarGrades(Index).Ratio)
		{
			GradeIndex = Index;
		}
	}
	for (INT SectionIndex = 0; SectionIndex < BarSections.Num(); SectionIndex++)
	{
		FBarSection& Section = BarSections(SectionIndex);
		if (GradeIndex >= 0)
		{
			Section.Opacity = BarGrades(GradeIndex).Opacity;
			SetBarImage(SectionIndex, BarGrades(GradeIndex).BarTexture);			// vtable +716, slot 179
		}
		else
		{
			Section.Opacity = Section.DefaultOpacity;
			SetBarImage(SectionIndex, Section.DefaultTexture);
		}
	}
}
#endif

// 0x111E8040 [vtable +716, slot 179 = SetBarImage, declared in the generated header]
void UHuxleyUIBarGraph::SetBarImage(INT SectionIdx, USurface* NewBarImage)
{
	if (BarSections(SectionIdx).BarImageComponent)								// no bounds check in the exe
	{
		BarSections(SectionIdx).BarImageComponent->SetImage(NewBarImage);		// 0x10D515B0
	}
}

/*-----------------------------------------------------------------------------
	UUIEventButton (also used by UHuxleyUILicenseButton)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E8070 [UUIEventButton vtable +436, slot 109 = UUIObject::Initialize]
void UUIEventButton::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	Super::Initialize(inOwnerScene, inOwner);									// 0x10D0E4B0
	if (!ToolTipString)															// exe reads +0x4A4 here
	{
		// 0x10CEB4D0 (UUIObject::GetActiveSkin, check(OwnerScene)), 0x10CEF9F0 (GetCurrentState(INDEX_NONE)), 0x10E9F0B0 (the tooltip style's
		// resolved style -> GetStyleForState), 0x10D1F470 (Cast<UUIStyle_Combo>), then UUIString::SetStringStyle (0x10E8E3C0)
		GetActiveSkin();
		UUIState* CurrentState = GetCurrentState(INDEX_NONE);
		UUIStyle* ResolvedToolTipStyle = ToolTipStyle.GetResolvedStyle();
		UUIStyle_Combo* ToolTipStyleData = (ResolvedToolTipStyle && CurrentState) ? Cast<UUIStyle_Combo>(ResolvedToolTipStyle->GetStyleForState(CurrentState)) : NULL;
		ToolTipString = ConstructObject<UUIString>(UUIString::StaticClass(), this);	// class 0x10E8A9A0 = UUIString
		ToolTipString->SetStringStyle(ToolTipStyleData);
		ToolTipString->StringStyleData.TextClipMode = 3;						// exe UUIString +0xA6 = StringStyleData.TextClipMode (ours: StringStyleData +0x58, TextClipMode +78)
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyGameUISceneClient
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E8180 [vtable +324, slot 81 = UGameUISceneClient::InputKey]
UBOOL UHuxleyGameUISceneClient::InputKey(INT ControllerId, FName Key, EInputEvent Event, FLOAT AmountDepressed, UBOOL bGamepad)
{
	UBOOL bResult = Super::InputKey(ControllerId, Key, Event, AmountDepressed, bGamepad);	// 0x10C38DD0

	// exe +0x254 / +0x258 hold the dragged widget and its data (the header puts DraggingObject/DragData at +0x24C/+0x250)
	UUIObject* Dragged = HXUI_RAW(UUIObject*, this, 0x254);
	UObject* DragPayload = HXUI_RAW(UObject*, this, 0x258);
	if (Dragged)
	{
		if (!Dragged->IsPressed(0))											// 0x10CEFA50 with UUIState_Pressed (class 0x10C3F220)
		{
			UObject* DropTarget = HXUI_RAW(UObject*, this, 0x16C);
			if (DropTarget == (UObject*)Dragged)
			{
				HxUI_DropOnNothing(Dragged, NULL, DragPayload);
			}
			else if (DropTarget == NULL)
			{
				// PORT3240: retail 0x111E8208-0x111E8228: with no hovered object the drop takes the drop-on-target path,
				// DragCompleted(None, Data); DragCancelled is only for the hover == dragged widget case or a failed parent walk.
				HxUI_DropOnTarget(Dragged, NULL, Cast<UUIObject>(DropTarget), DragPayload);
			}
			else
			{
				while (DropTarget)
				{
					if (HxUI_CanAcceptDrop((UUIObject*)DropTarget, NULL, Dragged, DragPayload))
					{
						break;
					}
					DropTarget = (UObject*)((UUIScreenObject*)DropTarget)->GetParent();		// vtable +376 (slot 94)
				}
				if (DropTarget)
				{
					HxUI_DropOnTarget(Dragged, NULL, Cast<UUIObject>(DropTarget), DragPayload);
				}
				else
				{
					HxUI_DropOnNothing(Dragged, NULL, DragPayload);
				}
			}
			CancelDragDrop();													// vtable +432, slot 108
		}
	}

	if (!bResult
		&& (HXUI_RAW(BYTE, this, 280) & 1)
		&& (Event == IE_Pressed || Event == IE_DoubleClick)
		&& (Key == KEY_LeftMouseButton || Key == KEY_RightMouseButton || Key == KEY_MiddleMouseButton || Key == KEY_MouseScrollUp || Key == KEY_MouseScrollDown))
	{
		return TRUE;
	}
	return bResult;
}
#endif

#if RECOMP_PENDING_DECLS
// 0x111E8310 [FCallbackEventDevice::Send(ECallbackEventType, FViewport*, UINT) override; the exe 'this' is the interface subobject
// at UGameUISceneClient+0x48, so the scene client is this-0x48. Written as a free function on the scene client.]
void HuxleyGameUISceneClient_SendViewportCallback(UHuxleyGameUISceneClient* Client, INT InType, FViewport* InViewport, UINT InMessage)
{
	enum { HX_CALLBACK_ViewportResized = 41 };		// 3240 numbering (the 490 enum differs)
	if (InType != HX_CALLBACK_ViewportResized)
	{
		return;
	}
	// The viewport the scene client was created for sits in the dword after the interface vtable (client +0x4C)
	if (HXUI_RAW(FViewport*, Client, 0x4C) != InViewport || !InViewport)
	{
		return;
	}

	Client->UpdateCanvasToScreen();								// vtable +320, slot 80 (the engine's own virtual; not overridden by Huxley)
	const FLOAT ViewportWidth = (FLOAT)InViewport->GetSizeX();
	const FLOAT ViewportHeight = (FLOAT)InViewport->GetSizeY();
	FVector2D NewSize;
	// exe: client +0x278/+0x27C and +0x280/+0x284 (header MinCanvasWidth.. at +0x270..)
	NewSize.X = Clamp<FLOAT>(ViewportWidth, (FLOAT)Client->MinCanvasWidth, (FLOAT)Client->MaxCanvasWidth);
	NewSize.Y = Clamp<FLOAT>(ViewportHeight, (FLOAT)Client->MinCanvasHeight, (FLOAT)Client->MaxCanvasHeight);

	for (INT SceneIndex = 0; SceneIndex < Client->ActiveScenes.Num(); SceneIndex++)
	{
		UUIScene* Scene = Client->ActiveScenes(SceneIndex);
		FVector2D OldSize(HXUI_RAW(FLOAT, Scene, 0x1F0), HXUI_RAW(FLOAT, Scene, 0x1F4));	// scene's current viewport size
		HXUI_RAW(FLOAT, Scene, 0x1F0) = NewSize.X;
		HXUI_RAW(FLOAT, Scene, 0x1F4) = NewSize.Y;
		Scene->NotifyResolutionChanged(OldSize, NewSize);						// vtable +496, slot 124 (the exe passes &NewSize that way)
		if (Scene->__NotifyResolutionChanged__Delegate.IsCallable(Scene))		// 0x10B00B10
		{
			Scene->delegateNotifyResolutionChanged(OldSize, NewSize);			// 0x10C31890
		}
	}

	UHuxleyGameEngine* HuxEngine = Cast<UHuxleyGameEngine>(GEngine);			// 0x11160060
	if (HuxEngine)
	{
		// FullScreen is bit 0 of the dword at SystemSettings+0x88; written with the xor-mask idiom, i.e. a plain bit assign
		HuxEngine->SystemSettings->FullScreen = InViewport->IsFullscreen();		// viewport vtable +68
	}
}

#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIEditBox (and UHuxleyUIChatEditBox / UHuxleyUIEditBox_Chat / UHuxleyUIEditBoxMultiline by inheritance)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111E84C0 [vtable +88, slot 22 = PostEditChange(UProperty*)]
void UHuxleyUIEditBox::PostEditChange(UProperty* PropertyThatChanged)
{
	const UBOOL bIsMultiLine = appStricmp(*PropertyThatChanged->GetName(), TEXT("bMultiLine")) == 0;
	if (bIsMultiLine)
	{
		if (bMultiLine)															// exe reads the byte at +0x4B0, bit 1
		{
			StringRenderComponent->SetWrapMode(3);				// 0x10D4C2F0
			StringRenderComponent->SetAlignment(0, 0);			// 0x10D4C2B0 (horizontal)
			StringRenderComponent->SetAlignment(1, 0);			// vertical
			StringRenderComponent->SetClipAlignment(0);			// 0x10D4C320
		}
		else
		{
			StringRenderComponent->DisableCustomClipMode();		// 0x10D4C4F0
			StringRenderComponent->DisableCustomAlignment();		// 0x10D4C4C0
			StringRenderComponent->DisableCustomClipAlignment();	// 0x10D4C520
		}
	}
	UObject::PostEditChange(PropertyThatChanged);								// 0x1099F910 (UProperty* overload; UUIEditBox only has the chain overload)
}

// 0x111E8590 [vtable +536, slot 134 = ProcessInputKey]
UBOOL UHuxleyUIEditBox::ProcessInputKey(const FSubscribedInputEventParameters& EventParms)
{
	UBOOL bResult = FALSE;
	const BYTE EventType = EventParms.EventType;
	if (EventType == IE_Pressed || EventType == IE_Repeat || EventType == IE_Released || EventType == IE_DoubleClick)
	{
		bResult = ProcessControlChar(EventParms);								// vtable +728, slot 182
	}
	// Only when the control-char path consumed nothing: the base class, whose result is what gets returned.
	if (!bResult)
	{
		bResult = UUIEditBox::ProcessInputKey(EventParms);						// 0x10D16C60
	}
	if (bResult && bMultiLine)
	{
		UpdateScrollBar();													// 0x111DFC70
	}
	return bResult;
}

// 0x111E85F0 [vtable +728, slot 182 = ProcessControlChar]. Huxley's version of UUIEditBox::ProcessControlChar: drag selection,
// shift-extend caret moves, up/down in multi-line boxes, word selection on double click.
UBOOL UHuxleyUIEditBox::ProcessControlChar(const FSubscribedInputEventParameters& EventParms)
{
	UBOOL bResult = FALSE;
	if (!StringRenderComponent)
	{
		return FALSE;
	}

	// QUIRK: a read-only box also treats SubmitText as a click.
	if (EventParms.InputAliasName == UIKEY_Clicked || (bReadOnly && EventParms.InputAliasName == UIKEY_SubmitText))
	{
		switch (EventParms.EventType)
		{
		case IE_Pressed:
		case IE_DoubleClick:
			if (DELEGATE_IS_SET(OnPressed))											// 3240: FScriptDelegate::IsCallable(this) = 0x10B00B10
			{
				delegateOnPressed(this, EventParms.PlayerIndex);					// 0x10CE8A50
			}
			if (EventParms.EventType == IE_DoubleClick)
			{
				if (bPasswordMode)
				{
					Port3240_UIEditbox_SetSelection(StringRenderComponent, 0, StringRenderComponent->GetUserTextLength());	// 0x10D4C730
				}
				else
				{
					const INT CaretPosition = StringRenderComponent->StringCaret.CaretPosition;
					INT WordStart = FindPreviousCaretJumpPosition(CaretPosition);		// vtable +736, slot 184
					INT WordEnd = FindNextCaretJumpPosition(CaretPosition);			// vtable +740, slot 185
					const FString& UserText = StringRenderComponent->GetUserTextRef();
					if (UserText.Len() > 0)
					{
						while (WordStart < UserText.Len() && WordStart < WordEnd && (UserText[WordStart] == 32 || UserText[WordStart] == 9))
						{
							WordStart++;
						}
						if (HxIsWhitespaceChar(UserText[CaretPosition]))
						{
							INT Back = WordEnd - 1;
							const TCHAR* Cursor = &UserText[WordEnd - 1];
							while (Back > WordStart && Back > 0 && HxIsWhitespaceChar(*Cursor))
							{
								Cursor--;
								Back--;
								WordEnd--;
							}
						}
					}
					Port3240_UIEditbox_SetSelection(StringRenderComponent, WordStart, WordEnd);
					Port3240_UIEditbox_SetCaretPosition(StringRenderComponent, WordEnd, TRUE);	// 0x10D5AE80
				}
				if (DELEGATE_IS_SET(OnDoubleClick))
				{
					delegateOnDoubleClick(this, EventParms.PlayerIndex);				// 0x10CE8940
				}
			}
			else
			{
				const INT HitIndex = CalculateCaretPositionFromCursorLocation(EventParms.PlayerIndex);		// vtable +704, slot 176
				if (HitIndex != -1)
				{
					if (IsFocused(EventParms.PlayerIndex))								// 0x10CF0220, UUIState_Focused
					{
						Port3240_UIEditbox_SetCaretPosition(StringRenderComponent, HitIndex, IsHoldingShift(EventParms.PlayerIndex));	// vtable +320, slot 80
					}
					else
					{
						Port3240_UIEditbox_SetCaretPosition(StringRenderComponent, HitIndex, FALSE);
						Port3240_UIEditbox_SetSelection(StringRenderComponent, 0, StringRenderComponent->GetUserTextLength());
					}
				}
			}
			ActivateStateByClass(UUIState_Pressed::StaticClass(), EventParms.PlayerIndex);		// 0x10CEFBC0
			if (EventParms.EventType == IE_DoubleClick)
			{
				ActivateEventByClass(EventParms.PlayerIndex, UUIEvent_OnDoubleClick::StaticClass(), this);	// 0x10CFCDF0
			}
			return TRUE;

		case IE_Released:
			if (DELEGATE_IS_SET(OnPressRelease))
			{
				delegateOnPressRelease(this, EventParms.PlayerIndex);					// 0x10CE89D0
			}
			if (IsPressed(EventParms.PlayerIndex))									// 0x10CF02A0, UUIState_Pressed
			{
				FVector2D MousePos(0.f, 0.f);
				if (!IsCursorInputKey(EventParms.InputKeyName) || !GetCursorPosition(MousePos, GetScene()) || ContainsPoint(MousePos))
				{
					UBOOL bInputConsumed = FALSE;
					if (DELEGATE_IS_SET(OnClicked))
					{
						bInputConsumed = delegateOnClicked(this, EventParms.PlayerIndex);	// 0x10CE8980
					}
					if (!bInputConsumed)
					{
						ActivateEventByClass(EventParms.PlayerIndex, UUIEvent_OnClick::StaticClass(), this);
					}
				}
				DeactivateStateByClass(UUIState_Pressed::StaticClass(), EventParms.PlayerIndex);	// 0x10CEFD40
			}
			return TRUE;

		case IE_Repeat:
			if (DELEGATE_IS_SET(OnPressRepeat))
			{
				delegateOnPressRepeat(this, EventParms.PlayerIndex);					// 0x10CE8A10
			}
			return TRUE;

		default:
			return FALSE;
		}
	}

	if (EventParms.EventType == IE_Released || EventParms.EventType == IE_DoubleClick)
	{
		return FALSE;
	}

	const INT UserTextLength = StringRenderComponent->GetUserTextLength();			// 0x10D4C710
	if (bMultiLine && EventParms.InputKeyName == KEY_Enter)
	{
		return TRUE;
	}

	INT NewCaret = 0;
	if (EventParms.InputAliasName == UIKEY_SubmitText)
	{
		NotifySubmitText(EventParms.PlayerIndex);									// vtable +724, slot 181
		return TRUE;
	}
	else if (EventParms.InputAliasName == UIKEY_MoveCursorLeft)
	{
		const INT CaretPosition = StringRenderComponent->StringCaret.CaretPosition;
		if (CaretPosition > 0)
		{
			NewCaret = CaretPosition - 1;
			if (!bPasswordMode && IsHoldingCtrl(EventParms.PlayerIndex))				// vtable +312, slot 78
			{
				NewCaret = FindPreviousCaretJumpPosition(-1);
			}
			Port3240_UIEditbox_SetCaretPosition(StringRenderComponent, NewCaret, IsHoldingShift(EventParms.PlayerIndex));
		}
		return TRUE;
	}
	else if (EventParms.InputAliasName == UIKEY_MoveCursorRight)
	{
		const INT CaretPosition = StringRenderComponent->StringCaret.CaretPosition;
		if (CaretPosition < UserTextLength)
		{
			NewCaret = CaretPosition + 1;
			if (!bPasswordMode && IsHoldingCtrl(EventParms.PlayerIndex))
			{
				NewCaret = FindNextCaretJumpPosition(-1);
			}
			Port3240_UIEditbox_SetCaretPosition(StringRenderComponent, NewCaret, IsHoldingShift(EventParms.PlayerIndex));
		}
		return TRUE;
	}
	else if (EventParms.InputAliasName == UIKEY_MoveCursorUp)
	{
		if (!bMultiLine)
		{
			return TRUE;
		}
		// CaretNode at comp +0x1F0: node +28 = line height, +32 = x, +36 = y (3240 node struct, not in the layouts)
		FUIStringNode* CaretNode = StringRenderComponent->CaretNode;
		const FLOAT PointX = CaretNode->Position.X;		// exe node +32
		const FLOAT PointY = CaretNode->Position.Y - CaretNode->Extent.Y * 0.5f;	// +36 / +28
		const INT HitIndex = CalculateCaretPositionFromPoint(FVector2D(PointX, PointY));	// vtable +708, slot 177 (engine UUIEditBox, 0x10CFEF40)
		if (HitIndex == -1)
		{
			Port3240_UIEditbox_SetCaretPosition(StringRenderComponent, 0, IsHoldingShift(EventParms.PlayerIndex));
		}
		else
		{
			Port3240_UIEditbox_SetCaretPosition(StringRenderComponent, HitIndex, IsHoldingShift(EventParms.PlayerIndex));
		}
		return TRUE;
	}
	else if (bMultiLine && EventParms.InputAliasName == UIKEY_MoveCursorDown)
	{
		FUIStringNode* CaretNode = StringRenderComponent->CaretNode;
		const FLOAT PointX = CaretNode->Position.X;
		const FLOAT PointY = CaretNode->Extent.Y * 1.5f + CaretNode->Position.Y;
		const INT HitIndex = CalculateCaretPositionFromPoint(FVector2D(PointX, PointY));
		if (HitIndex == -1)
		{
			Port3240_UIEditbox_SetCaretPosition(StringRenderComponent, UserTextLength, IsHoldingShift(EventParms.PlayerIndex));
		}
		else
		{
			Port3240_UIEditbox_SetCaretPosition(StringRenderComponent, HitIndex, IsHoldingShift(EventParms.PlayerIndex));
		}
		return TRUE;
	}
	// (a non-multi-line box skips the down-arrow test and continues with the chain below)

	if (EventParms.InputAliasName == UIKEY_MoveCursorToLineStart)
	{
		INT Position = StringRenderComponent->StringCaret.CaretPosition;
		if (Position > 0)
		{
			const FString& UserText = StringRenderComponent->GetUserTextRef();
			const TCHAR* Cursor = &UserText[Position - 1];
			do
			{
				if (*Cursor == 10)
				{
					break;
				}
				Position--;
				Cursor--;
			}
			while (Position > 0);
		}
		Port3240_UIEditbox_SetCaretPosition(StringRenderComponent, Position, IsHoldingShift(EventParms.PlayerIndex));
		return TRUE;
	}
	if (EventParms.InputAliasName == UIKEY_MoveCursorToLineEnd)
	{
		INT Position = StringRenderComponent->StringCaret.CaretPosition;
		if (Position < UserTextLength)
		{
			const FString& UserText = StringRenderComponent->GetUserTextRef();
			const TCHAR* Cursor = &UserText[Position];
			do
			{
				if (*Cursor == 10)
				{
					break;
				}
				Position++;
				Cursor++;
			}
			while (Position < UserTextLength);
		}
		Port3240_UIEditbox_SetCaretPosition(StringRenderComponent, Position, IsHoldingShift(EventParms.PlayerIndex));
		return TRUE;
	}
	if (EventParms.InputAliasName == UIKEY_ToggleIME)
	{
		eventToggleIMEConversionMode();												// 0x111DC240 (native wrapper of the script event)
		return TRUE;
	}

	if (bReadOnly)
	{
		return FALSE;
	}
	if (EventParms.InputAliasName == UIKEY_Char || EventParms.InputAliasName == UIKEY_Backspace)
	{
		return TRUE;															// consumed; the work happens elsewhere
	}
	if (EventParms.InputAliasName != UIKEY_DeleteCharacter)
	{
		return FALSE;
	}

	// DeleteCharacter: delete the selection, or the character after the caret
	const FString& UserText = StringRenderComponent->GetUserTextRef();
	INT SelectionStart = 0, SelectionEnd = 0;
	if (Port3240_UIEditbox_GetSelectionRange(StringRenderComponent, &SelectionStart, &SelectionEnd))	// 0x10D53DE0
	{
		FString NewText = UserText.Left(SelectionStart) + UserText.Mid(SelectionEnd);
		SetValue(NewText, EventParms.PlayerIndex, FALSE);						// 0x10CEC5F0
		Port3240_UIEditbox_SetCaretPosition(StringRenderComponent, SelectionStart, FALSE);
	}
	else
	{
		const INT CaretPosition = StringRenderComponent->StringCaret.CaretPosition;
		if (CaretPosition < UserText.Len())
		{
			FString NewText = UserText.Left(CaretPosition) + UserText.Mid(CaretPosition + 1);
			SetValue(NewText, EventParms.PlayerIndex, FALSE);
		}
	}
	return TRUE;
}
#endif
