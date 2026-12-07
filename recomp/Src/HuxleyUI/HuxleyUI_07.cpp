// HuxleyUI_07.cpp - huxleyui.cpp reconstruction, slice 07 (functions idx 310-341 of huxleyui.tags.tsv,
// 0x111EE8D0 - 0x111F08A0, huxleyui.c lines 11408-13163). See HuxleyUI_07.NOTES.md.
//
// 32 functions, all hand-written (no generated pieces in this slice): the data-provider helpers of HuxleyUI.cpp
// (field value <-> property conversion, sub-provider lookup), the UHuxleyUIDynamicDataProvider / UHuxleyUIStructDataProvider
// UIDataProvider overrides and their interface (IUIListElementProvider / IUIListElementCellProvider) bodies,
// UHuxleyUIGenericDataStore::AddDataProvider, UHuxleyUIWidgetList::RefreshElementWidgets, the list presenter template
// collector, UHuxleyUIBarGraph's edit/style hooks, UUIEventButton / UHuxleyUIEditBox hooks, and ChangeSceneOrder.
//
// Interface method bodies (IUIListElementCellProvider/-Provider, IUIDataStoreSubscriber) are entered by the exe with the
// INTERFACE sub-object pointer as `this` (MSVC merged the adjustor thunk into the body); here they are ordinary members and
// the compiler adds the adjustment, so the member names below stand for the exe bodies. The NOTES list each exe `this` offset.
//
// Member offsets used by name below are the ones in recomp/Inc; where the exe disagrees (UUIList::CellDataComponent,
// UGameUISceneClient::ActiveScenes, UUIEditBox's OnSubmitText delegate) the NOTES file lists both offsets.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif

/*-----------------------------------------------------------------------------
	Things this slice uses that live outside it (exe addresses)
-----------------------------------------------------------------------------*/

// script-name constants (AUTOGENERATE_NAME in the retail engine headers, filled by AutoGenerateNamesEngine)
extern FName UIKEY_AltClicked;		// 0x123DC270  "AltClicked" (Port3240_ui.cpp)
extern FName UIKEY_ToggleIME;		// 0x123DC2A0  "ToggleIME" (Port3240_ui.cpp)

// 0x10D2DB00  UUIDataProvider-level ParseNextDataTag(FString& MarkupString, FString& out_NextDataTag): splits MarkupString at the first
// ':' (L":" 0x11DFD000) or else '.' (L"." 0x11DFD004); returns TRUE and leaves the right part in MarkupString if a delimiter was
// found, otherwise moves the whole string into out_NextDataTag, empties MarkupString and returns FALSE. Engine code; __stdcall, `this` unused.

// 0x111EE3B0  (slice 06) property -> FUIProviderFieldValue, __fastcall(ecx = out value, edx unused)
extern UBOOL __fastcall HuxleyUI_FillProviderFieldValue(FUIProviderFieldValue* OutValue, void* Unused, UObject* Parent, UProperty* Property, BYTE* Data, INT ArrayIndex);

/*-----------------------------------------------------------------------------
	Free helpers of HuxleyUI.cpp
-----------------------------------------------------------------------------*/

// 0x111EE8D0  (HuxleyUI.cpp lines 341-358)  FUIProviderScriptFieldValue -> property (the "publish" direction).
// Calling convention: ecx = Value, edx = Property, stack Owner, Base, ArrayIndex (= __fastcall).
// Returns FALSE (0) for a "Selection" array write although it succeeds: the array branch ends in `return 0` (exe quirk, kept).
UBOOL __fastcall HuxleyUI_SetPropertyFromFieldValue(const FUIProviderScriptFieldValue* Value, UProperty* Property, UObject* Owner, BYTE* Base, INT ArrayIndex)
{
	if (Property == NULL)
	{
		return FALSE;
	}

	BYTE* Data = Base + Property->Offset;		// property +0x6C (108)
	if (ArrayIndex != INDEX_NONE)
	{
		check(Property->ArrayDim>1);		// HuxleyUI.cpp:341
		Data += ArrayIndex * Property->ElementSize;
	}

	// object property holding a USurface (CLASS_IsAUObjectProperty 0x10000, PropertyClass chain contains USurface 0x10D885F0)
	if (Property->GetClass()->ClassFlags & CLASS_IsAUObjectProperty)
	{
		UObjectProperty* ObjectProperty = (UObjectProperty*)Property;
		if (ObjectProperty->PropertyClass != NULL && ObjectProperty->PropertyClass->IsChildOf(USurface::StaticClass()))
		{
			*(USurface**)Data = Value->ImageValue;		// Value +0x18
			return TRUE;
		}
	}

	static UScriptStruct* UIRangeStruct = FindObject<UScriptStruct>(UUIRoot::StaticClass(), TEXT("UIRangeData"));
	checkf(UIRangeStruct != NULL, TEXT("Unable to find UIRangeData struct within UIRoot!"));		// HuxleyUI.cpp:358

	if (Property->GetClass()->ClassFlags & CLASS_IsAUStructProperty)
	{
		UStruct* PropertyStruct = ((UStructProperty*)Property)->Struct;
		if (PropertyStruct != NULL && PropertyStruct->IsChildOf(UIRangeStruct))
		{
			appMemcpy(Data, &Value->RangeValue, 5 * sizeof(INT));		// CurrentValue, MinValue, MaxValue, NudgeValue, bIntRange (Value +0x28..+0x3B)
			return TRUE;
		}
	}

	if (!Property->IsA(UArrayProperty::StaticClass()) || Value->PropertyType != DATATYPE_Collection)
	{
		// everything else is text: ImportText(StringValue, Data, PPF_Delimited, Owner, no error output)
		Property->ImportText(*Value->StringValue, Data, 1, Owner, NULL);
		return TRUE;
	}

	// DATATYPE_Collection onto an array property: the list selection goes into the sibling "<Name>Selection" int array
	FString SelectionName = Property->GetName() + TEXT("Selection");
	UStruct* PropertyOwner = Cast<UStruct>(Property->GetOuter());		// 0x111DB450
	UArrayProperty* SelectionProperty = Cast<UArrayProperty>((UObject*)FindField<UField>(PropertyOwner, *SelectionName));		// 0x10CE4390 + 0x1099CF60
	if (SelectionProperty != NULL && SelectionProperty->Inner->IsA(UIntProperty::StaticClass()))		// 0x1094B5F0 = UIntProperty class
	{
		TArray<INT>* Selection = (TArray<INT>*)(Base + SelectionProperty->Offset);		// note: Base, not Data
		Selection->Empty();
		Selection->AddZeroed(Value->ArrayValue.Num());
		for (INT Index = 0; Index < Value->ArrayValue.Num(); Index++)
		{
			(*Selection)(Index) = Value->ArrayValue(Index);
		}
	}
	return FALSE;
}

// 0x111EEC30  Appends to OutIndices the ArrayIndex of every sub-provider whose PropertyName matches the last component of FieldName.
// Register convention: edi = OutIndices, stack = FieldName.Index, FieldName.Number, &SubProviders.
// Name matching: FieldName.ToString() is cut with ParseNextDataTag until nothing is left; the LAST token is compared (_wcsicmp) with
// each entry's PropertyName.ToString().
UBOOL HuxleyUI_GetSubProviderElementIndices(TArray<INT>* OutIndices, FName FieldName, const TArray<FSubProvider>* SubProviders)
{
	FString LastToken;
	FString Markup = FieldName.ToString();
	while (UUIDataProvider::StaticClass()->GetDefaultObject<UUIDataProvider>()->ParseNextDataTag(Markup, LastToken))	// 0x10D2DB00 ignores its this
	{
	}

	for (INT Index = 0; Index < SubProviders->Num(); Index++)
	{
		UBOOL bMatch = appStricmp(*LastToken, *(*SubProviders)(Index).PropertyName.ToString()) == 0;
		if (bMatch)
		{
			OutIndices->AddItem((*SubProviders)(Index).ArrayIndex);		// entry +8
		}
	}
	return TRUE;
}

// 0x111EEDF0  GetElementCellSchemaProvider helper: first sub-provider whose PropertyName matches the last component of FieldName.
// Returns {Provider, Provider's IUIListElementCellProvider}. Exe quirk kept: the interface lookup (0x109A3A10 = GetInterfaceAddress) is
// NOT guarded against a NULL Provider.
void HuxleyUI_FindSubProviderSchema(TScriptInterface<IUIListElementCellProvider>* Out, FName FieldName, const TArray<FSubProvider>* SubProviders)
{
	Out->SetObject(NULL);		// *a2 = 0; a2[1] = 0
	Out->SetInterface(NULL);

	FString LastToken;
	FString Markup = FieldName.ToString();
	while (UUIDataProvider::StaticClass()->GetDefaultObject<UUIDataProvider>()->ParseNextDataTag(Markup, LastToken))	// 0x10D2DB00 ignores its this
	{
	}

	for (INT Index = 0; Index < SubProviders->Num(); Index++)
	{
		UBOOL bMatch = appStricmp(*LastToken, *(*SubProviders)(Index).PropertyName.ToString()) == 0;
		if (bMatch)
		{
			UObject* Provider = (*SubProviders)(Index).Provider;		// entry +12
			Out->SetObject(Provider);
			if (Provider == NULL)
			{
				Out->SetInterface(NULL);
			}
			static UClass* CellProviderClass = UUIListElementCellProvider::StaticClass();		// 0x10D213D0
			Out->SetInterface((IUIListElementCellProvider*)Provider->GetInterfaceAddress(CellProviderClass));
			break;
		}
	}
}

// 0x111EEFC0  GetElementCellValueProvider helper: like the schema one, but the entry must also have ArrayIndex == ListIndex.
// Register convention: esi = &SubProviders, ebp unused, stack = Out, FieldName.Index, FieldName.Number, ListIndex.
// Same unguarded GetInterfaceAddress as above.
void HuxleyUI_FindSubProviderValueProvider(const TArray<FSubProvider>* SubProviders, TScriptInterface<IUIListElementCellProvider>* Out, FName FieldName, INT ListIndex)
{
	Out->SetObject(NULL);
	Out->SetInterface(NULL);

	FString LastToken;
	FString Markup = FieldName.ToString();
	while (UUIDataProvider::StaticClass()->GetDefaultObject<UUIDataProvider>()->ParseNextDataTag(Markup, LastToken))	// 0x10D2DB00 ignores its this
	{
	}

	for (INT Index = 0; Index < SubProviders->Num(); Index++)
	{
		UBOOL bMatch = !appStricmp(*LastToken, *(*SubProviders)(Index).PropertyName.ToString()) && (*SubProviders)(Index).ArrayIndex == ListIndex;
		if (bMatch)
		{
			UObject* Provider = (*SubProviders)(Index).Provider;
			Out->SetObject(Provider);
			if (Provider == NULL)
			{
				Out->SetInterface(NULL);
			}
			static UClass* CellProviderClass = UUIListElementCellProvider::StaticClass();		// 0x10D213D0
			Out->SetInterface((IUIListElementCellProvider*)Provider->GetInterfaceAddress(CellProviderClass));
			break;
		}
	}
}

// 0x111EF1A0  (HuxleyUI.cpp ~517-540)  GetCellFieldType helper. __cdecl.
UBOOL HuxleyUI_GetCellFieldType(const FName* CellTag, BYTE* out_CellFieldType, UStruct* Struct)
{
	UProperty* Property = (UProperty*)FindField<UField>(Struct, *CellTag);		// 0x1098D710
	if (Property == NULL)
	{
		return FALSE;
	}

	*out_CellFieldType = DATATYPE_Property;
	if (Cast<UArrayProperty>(Property) != NULL)		// 0x1099CF60
	{
		*out_CellFieldType = DATATYPE_Collection;
		return TRUE;
	}

	if (!(Property->GetClass()->ClassFlags & CLASS_IsAUStructProperty))
	{
		return TRUE;
	}

	static UScriptStruct* UIRangeStruct = FindObject<UScriptStruct>(UUIRoot::StaticClass(), TEXT("UIRangeData"));
	checkf(UIRangeStruct != NULL, TEXT("Unable to find UIRangeData struct within UIRoot!"));		// HuxleyUI.cpp:530

	UStruct* PropertyStruct = ((UStructProperty*)Property)->Struct;
	if (PropertyStruct->IsChildOf(UIRangeStruct))		// exe: no NULL test on Struct here
	{
		*out_CellFieldType = DATATYPE_RangeProperty;
	}
	return TRUE;
}

// 0x111EF300  (HuxleyUI.cpp ~545-600)  GetCellFieldValue helper: looks CellTag up as a property of Struct and fills the field value.
// Calling convention: ecx = Out, edx unused, stack Struct, Owner, Base, CellTag, ArrayIndex (= __fastcall).
// PropertyTag is set to CellTag (not to the property's own name).
UBOOL __fastcall HuxleyUI_GetCellFieldValue(FUIProviderFieldValue* Out, void* Unused, UStruct* Struct, UObject* Owner, BYTE* Base, const FName* CellTag, INT ArrayIndex)
{
	UProperty* Property = FindField<UProperty>(Struct, *CellTag);		// TFieldIterator walk (0x10941A00), compares GetFName() with *CellTag
	if (Property == NULL)
	{
		return FALSE;
	}

	BYTE* Data = Base + Property->Offset;
	if (ArrayIndex != INDEX_NONE)
	{
		check(Property->ArrayDim>1);		// HuxleyUI.cpp:560
		Data += ArrayIndex * Property->ElementSize;
	}

	if (Property->GetClass()->ClassFlags & CLASS_IsAUObjectProperty)
	{
		UObjectProperty* ObjectProperty = (UObjectProperty*)Property;
		if (ObjectProperty->PropertyClass != NULL && ObjectProperty->PropertyClass->IsChildOf(USurface::StaticClass()))
		{
			Out->PropertyTag = *CellTag;
			Out->PropertyType = DATATYPE_Property;
			Out->ImageValue = *(USurface**)Data;
			return TRUE;
		}
	}

	static UScriptStruct* UIRangeStruct = FindObject<UScriptStruct>(UUIRoot::StaticClass(), TEXT("UIRangeData"));
	checkf(UIRangeStruct != NULL, TEXT("Unable to find UIRangeData struct within UIRoot!"));		// HuxleyUI.cpp:579

	if (Property->GetClass()->ClassFlags & CLASS_IsAUStructProperty)
	{
		UStruct* PropertyStruct = ((UStructProperty*)Property)->Struct;
		if (PropertyStruct != NULL && PropertyStruct->IsChildOf(UIRangeStruct))
		{
			Out->PropertyTag = *CellTag;
			Out->PropertyType = DATATYPE_RangeProperty;
			appMemcpy(&Out->RangeValue, Data, 5 * sizeof(INT));
			return TRUE;
		}
	}

	FString ValueText;
	Property->ExportTextItem(ValueText, Data, NULL, Owner, 1);		// property vtable +320; PortFlags 1 (PPF_Delimited)
	Out->PropertyTag = *CellTag;
	Out->PropertyType = DATATYPE_Property;
	Out->StringValue = ValueText;
	return TRUE;
}

// 0x111EFB50  Rewrites a data-store markup binding so it points at element ElementIndex of the list: Binding is the widget's current
// markup; ListMarkup is the list's own markup (".." / ">" already stripped by the caller). Returns the new binding string.
//   "<ListMarkup><Rest>"        with a '.' in Rest  ->  "<ListMarkup>;<ElementIndex>.<text after the '.'>"
//   "<ListMarkup><Rest>"        without a '.'       ->  "<ListMarkup>;<ElementIndex>>"
//   anything else (no/empty ListMarkup, or Binding does not contain ListMarkup)  ->  Binding unchanged.
// __cdecl, FString Binding passed by value (exe passes `Src` as 12 bytes on the stack, the result through a hidden pointer).
FString HuxleyUI_RebuildElementBinding(const FString& ListMarkup, INT ElementIndex, FString Binding)
{
	FString Rest;
	if (ListMarkup.Len() > 0 && Binding.Split(ListMarkup, NULL, &Rest, FALSE))		// 0x1090B610 (a5 = 0)
	{
		const TCHAR* Dot = appStrstr(*Rest, TEXT("."));
		if (Dot != NULL)
		{
			INT DotIndex = (INT)(Dot - *Rest);
			Binding = FString::Printf(TEXT("%s;%d.%s"), *ListMarkup, ElementIndex, *Rest.Mid(DotIndex + 1));		// 0x10CCA350
		}
		else
		{
			// the exe also passes Rest.Mid(0) as a third vararg; the format has no third conversion, so it is unused
			Binding = FString::Printf(TEXT("%s;%d>"), *ListMarkup, ElementIndex);
		}
	}
	return Binding;
}

// 0x111EFD60  (HuxleyUI.cpp:1509)  Re-targets every data-store binding of Widget and all its descendants to ListMarkup/ElementIndex
// (every IUIDataStoreSubscriber binding: the primary one (-1) and each bound store index).
// __cdecl(FString* ListMarkup, INT ElementIndex, UUIObject* Widget) - the decompiler's 4th parameter is not real (the caller only pushes 3).
void HuxleyUI_BindWidgetTree(const FString* ListMarkup, INT ElementIndex, UUIObject* Widget)
{
	check(Widget != NULL);		// "UIObject"

	TArray<UUIObject*> Widgets;
	Widget->GetChildren(Widgets, TRUE, NULL);		// 0x10D02880 (GetChildren(out, bRecurse=1, ExclusionSet=0))
	Widgets.AddItem(Widget);

	for (INT WidgetIndex = 0; WidgetIndex < Widgets.Num(); WidgetIndex++)
	{
		static UClass* SubscriberClass = UUIDataStoreSubscriber::StaticClass();		// 0x10D2ADB0
		IUIDataStoreSubscriber* Subscriber = (IUIDataStoreSubscriber*)Widgets(WidgetIndex)->GetInterfaceAddress(SubscriberClass);
		if (Subscriber != NULL)
		{
			// vtable +8 = GetDataStoreBinding(INDEX_NONE), +4 = SetDataStoreBinding (no virtual dtor in the 3240 interface vtable)
			Subscriber->SetDataStoreBinding(HuxleyUI_RebuildElementBinding(*ListMarkup, ElementIndex, Subscriber->GetDataStoreBinding(INDEX_NONE)), INDEX_NONE);

			TArray<UUIDataStore*> BoundDataStores;
			Subscriber->GetBoundDataStores(BoundDataStores);		// vtable +16
			for (INT BindingIndex = 0; BindingIndex < BoundDataStores.Num(); BindingIndex++)
			{
				Subscriber->SetDataStoreBinding(HuxleyUI_RebuildElementBinding(*ListMarkup, ElementIndex, Subscriber->GetDataStoreBinding(BindingIndex)), BindingIndex);
			}
		}
	}
}

// 0x111F0100  Calls RefreshSubscriberValue(INDEX_NONE) (interface vtable +12) on Widget and every descendant that is a data-store subscriber.
// __usercall: the widget pointer is the only real parameter (esi is junk).
void HuxleyUI_RefreshWidgetTree(UUIObject* Widget)
{
	if (Widget != NULL)
	{
		TArray<UUIObject*> Widgets;
		Widget->GetChildren(Widgets, TRUE, NULL);
		Widgets.AddItem(Widget);

		for (INT WidgetIndex = 0; WidgetIndex < Widgets.Num(); WidgetIndex++)
		{
			static UClass* SubscriberClass = UUIDataStoreSubscriber::StaticClass();
			IUIDataStoreSubscriber* Subscriber = (IUIDataStoreSubscriber*)Widgets(WidgetIndex)->GetInterfaceAddress(SubscriberClass);
			if (Subscriber != NULL)
			{
				Subscriber->RefreshSubscriberValue(INDEX_NONE);
			}
		}
	}
}

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleyUIDynamicDataProvider (shared by UHuxleyGraphicSettingsDataProvider / UHuxleySoundSettingsDataProvider)
-----------------------------------------------------------------------------*/

// 0x111EF6E0  vtable slot 70 +280 (UUIDataProvider::GetFieldValue override). DataSource = +0x70.
UBOOL UHuxleyUIDynamicDataProvider::GetFieldValue(const FString& FieldName, FUIProviderFieldValue& out_FieldValue, INT ArrayIndex)
{
	if (DataSource != NULL)
	{
		UProperty* Property = (UProperty*)FindField<UField>(DataSource->GetClass(), *FieldName);		// 0x10CE4390(DataSource->Class, name)
		if (Property != NULL)
		{
			return HuxleyUI_FillProviderFieldValue(&out_FieldValue, NULL, this, Property, (BYTE*)DataSource, ArrayIndex);		// 0x111EE3B0
		}
	}
	return FALSE;
}

// 0x111EF740  vtable slot 71 +284 (UUIDataProvider::SetFieldValue override).
UBOOL UHuxleyUIDynamicDataProvider::SetFieldValue(const FString& FieldName, const FUIProviderScriptFieldValue& FieldValue, INT ArrayIndex)
{
	if (DataSource != NULL)
	{
		UProperty* Property = (UProperty*)FindField<UField>(DataSource->GetClass(), *FieldName);
		if (Property != NULL)
		{
			return HuxleyUI_SetPropertyFromFieldValue(&FieldValue, Property, this, (BYTE*)DataSource, ArrayIndex);		// 0x111EE8D0
		}
	}
	return FALSE;
}

// 0x111EF7A0  IUIListElementCellProvider::GetCellFieldType (exe this = object + 0x74; DataClass is read at this-8 = +0x6C).
UBOOL UHuxleyUIDynamicDataProvider::GetCellFieldType(const FName& CellTag, BYTE& out_CellFieldType)
{
	return HuxleyUI_GetCellFieldType(&CellTag, &out_CellFieldType, DataClass);
}

// 0x111EF7C0  IUIListElementCellProvider::GetCellFieldValue (exe this = object + 0x74; DataSource at this-4).
UBOOL UHuxleyUIDynamicDataProvider::GetCellFieldValue(const FName& CellTag, INT ListIndex, FUIProviderFieldValue& out_FieldValue, INT ArrayIndex)
{
	if (DataSource != NULL)
	{
		return HuxleyUI_GetCellFieldValue(&out_FieldValue, NULL, DataClass, DataSource, (BYTE*)DataSource, &CellTag, ArrayIndex);		// 0x111EF300
	}
	return FALSE;
}

// 0x111EF7F0  IUIListElementProvider::GetElementCellValueProvider (exe this = object + 0x78; SubProviders at this+24 = +0x90).
TScriptInterface<IUIListElementCellProvider> UHuxleyUIDynamicDataProvider::GetElementCellValueProvider(FName FieldName, INT ListIndex)
{
	TScriptInterface<IUIListElementCellProvider> Result;
	HuxleyUI_FindSubProviderValueProvider(&SubProviders, &Result, FieldName, ListIndex);		// 0x111EEFC0
	return Result;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIStructDataProvider  (OwnerObject +0x80, StructProperty +0x84, StructArrayIndex +0x88, SubProviders +0x8C)
-----------------------------------------------------------------------------*/

// 0x111EF820  (non-virtual, HuxleyUI.cpp:1005)  Address of the named property inside the wrapped struct, or NULL.
// out_Property receives the property found (even when the struct address is NULL). Order of evaluation kept: the struct address
// first (0x111DD6E0), then the lookup in StructProperty->Struct (this dereferences StructProperty even when OwnerObject is NULL).
BYTE* UHuxleyUIStructDataProvider::GetPropertyAddress(const FString& FieldName, INT ArrayIndex, UProperty*& Property)
{
	BYTE* StructAddress = GetStructAddress();
	Property = (UProperty*)FindField<UField>(((UStructProperty*)StructProperty)->Struct, *FieldName);
	if (StructAddress == NULL || Property == NULL)
	{
		return NULL;
	}

	BYTE* Data = StructAddress + Property->Offset;
	if (ArrayIndex != INDEX_NONE)
	{
		check(Property->ArrayDim>1);		// HuxleyUI.cpp:1005
		Data += ArrayIndex * Property->ElementSize;
	}
	return Data;
}

// 0x111EF8F0  vtable slot 70 +280.
UBOOL UHuxleyUIStructDataProvider::GetFieldValue(const FString& FieldName, FUIProviderFieldValue& out_FieldValue, INT ArrayIndex)
{
	if (OwnerObject == NULL)
	{
		return FALSE;
	}

	UProperty* Property = (UProperty*)FindField<UField>(((UStructProperty*)StructProperty)->Struct, *FieldName);		// Struct = StructProperty +0x90
	BYTE* StructAddress = GetStructAddress();		// 0x111DD6E0
	return HuxleyUI_FillProviderFieldValue(&out_FieldValue, NULL, OwnerObject, Property, StructAddress, ArrayIndex);		// 0x111EE3B0 (owner = OwnerObject)
}

// 0x111EF960  vtable slot 71 +284.
UBOOL UHuxleyUIStructDataProvider::SetFieldValue(const FString& FieldName, const FUIProviderScriptFieldValue& FieldValue, INT ArrayIndex)
{
	UProperty* Property = (UProperty*)FindField<UField>(((UStructProperty*)StructProperty)->Struct, *FieldName);
	if (OwnerObject == NULL || Property == NULL)
	{
		return FALSE;
	}

	BYTE* StructAddress = GetStructAddress();
	return HuxleyUI_SetPropertyFromFieldValue(&FieldValue, Property, this, StructAddress, ArrayIndex);		// 0x111EE8D0 (owner = this provider)
}

// 0x111EF9D0  IUIListElementProvider::GetListElements (exe this = object + 0x6C; SubProviders at this+32 = +0x8C).
// The exe appends to out_Elements (no Empty first).
UBOOL UHuxleyUIStructDataProvider::GetListElements(FName FieldName, TArray<INT>& out_Elements)
{
	return HuxleyUI_GetSubProviderElementIndices(&out_Elements, FieldName, &SubProviders);		// 0x111EEC30
}

// 0x111EFA00  IUIListElementProvider::GetElementCellValueProvider (exe this = object + 0x6C).
TScriptInterface<IUIListElementCellProvider> UHuxleyUIStructDataProvider::GetElementCellValueProvider(FName FieldName, INT ListIndex)
{
	TScriptInterface<IUIListElementCellProvider> Result;
	HuxleyUI_FindSubProviderValueProvider(&SubProviders, &Result, FieldName, ListIndex);		// 0x111EEFC0
	return Result;
}

// 0x111EFA30  IUIListElementCellProvider::GetCellFieldType (exe this = object + 0x70; StructProperty at this+20 = +0x84).
UBOOL UHuxleyUIStructDataProvider::GetCellFieldType(const FName& CellTag, BYTE& out_CellFieldType)
{
	return HuxleyUI_GetCellFieldType(&CellTag, &out_CellFieldType, ((UStructProperty*)StructProperty)->Struct);		// 0x111EF1A0
}

// 0x111EFA50  IUIListElementCellProvider::GetCellFieldValue (exe this = object + 0x70; OwnerObject at this+16 = +0x80).
UBOOL UHuxleyUIStructDataProvider::GetCellFieldValue(const FName& CellTag, INT ListIndex, FUIProviderFieldValue& out_FieldValue, INT ArrayIndex)
{
	if (OwnerObject == NULL)
	{
		return FALSE;
	}

	BYTE* StructAddress = GetStructAddress();
	return HuxleyUI_GetCellFieldValue(&out_FieldValue, NULL, ((UStructProperty*)StructProperty)->Struct, OwnerObject, StructAddress, &CellTag, ArrayIndex);		// 0x111EF300
}

/*-----------------------------------------------------------------------------
	UHuxleyUIGenericDataStore / UHuxleySettingsDataStore
-----------------------------------------------------------------------------*/

// 0x111EFA90  vtable slot 85 +340 (new virtual, header already names it).  DataProviders at +0x8C.
// Replaces the DataProvider of the entry with this Tag, else appends {Tag, ProviderType = NULL, Provider}.
void UHuxleyUIGenericDataStore::AddDataProvider(FName ProviderTag, UUIDataProvider* Provider)
{
	for (INT Index = 0; Index < DataProviders.Num(); Index++)
	{
		if (DataProviders(Index).Tag == ProviderTag)
		{
			DataProviders(Index).DataProvider = Provider;		// entry +12
			return;
		}
	}

	INT NewIndex = DataProviders.Add(1);
	FDataProviderInfo& Info = DataProviders(NewIndex);
	Info.Tag = ProviderTag;
	Info.ProviderType = NULL;
	Info.DataProvider = Provider;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIWidgetList / UHuxleyUIComp_ListPresenterWidgets
-----------------------------------------------------------------------------*/

// 0x111F0200  vtable slot 205 +820 (new virtual, header already names it).
// Rebinds the widgets of one list element to that element: the list's own binding with ">" removed is the markup prefix.
// exe: the subscriber interface is at this+0x44C, the presenter at this+0x634 (header says UUIList::CellDataComponent is at +0x62C).
void UHuxleyUIWidgetList::RefreshElementWidgets(INT ElementIndex)
{
	FString ListMarkup = GetDataStoreBinding(INDEX_NONE).Replace(TEXT(">"), TEXT(""));		// 0x10970540

	TArray<UUIObject*> Widgets;
	((UHuxleyUIComp_ListPresenterWidgets*)CellDataComponent)->GetElementWidgets(ElementIndex, Widgets);		// vtable +380 (slot 95)
	for (INT WidgetIndex = 0; WidgetIndex < Widgets.Num(); WidgetIndex++)
	{
		HuxleyUI_BindWidgetTree(&ListMarkup, ElementIndex, Widgets(WidgetIndex));		// 0x111EFD60
		HuxleyUI_RefreshWidgetTree(Widgets(WidgetIndex));		// 0x111F0100
	}
}

// 0x111F0320  vtable slot 97 +388 (new virtual; name and the ignored INT parameter are mine - `retn 4`).
// In game: moves every child widget of the owning list (except its vertical scrollbar) into ElementTemplate, pinning its top edge to
// "pixels relative to owner" (ScaleType[UIFACE_Top] = EVALPOS_PixelOwner), removes it from the list, and drops the Elements array.
void UHuxleyUIComp_ListPresenterWidgets::CollectElementTemplates(INT Unused)
{
	if (GIsGame)
	{
		UUIList* OwnerList = (UUIList*)GetOuter();		// +0x28
		for (INT ChildIndex = 0; ChildIndex < OwnerList->Children.Num(); ChildIndex++)
		{
			UUIObject* Child = OwnerList->Children(ChildIndex);
			if (Child != OwnerList->VerticalScrollbar)		// list +0x490
			{
				// 0x10C32D00(&Child->Position, 1, 3): byte store at Position+16+Face (ScaleType[]) - the 3240 FUIScreenValue_Bounds at +0x44
				((BYTE*)&Child->Position)[16 + UIFACE_Top] = EVALPOS_PixelOwner;
				ElementTemplate.AddItem(Child);
				if (OwnerList->RemoveChild(Child, NULL))		// 0x10D07740
				{
					ChildIndex--;
				}
			}
		}
		Elements.Empty();
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyUIBarGraph
-----------------------------------------------------------------------------*/

// 0x111F0430  vtable slot 19 +76: PreEditChange(FEditPropertyChain&) (name by behaviour: it detaches the image components from the
// style-subscriber list before the edit; the Super call 0x1099DDE0 ends in the +80 virtual with the chain head's property).
void UHuxleyUIBarGraph::PreEditChange(FEditPropertyChain& PropertyThatChanged)
{
	Super::PreEditChange(PropertyThatChanged);		// UObject::PreEditChange(chain), 0x1099DDE0

	if (PropertyThatChanged.Num() > 0)		// chain +12 in 3240
	{
		UProperty* ActiveProperty = PropertyThatChanged.GetActiveMemberNode()->GetValue();		// 0x10A07550, chain +20 in 3240
		if (ActiveProperty != NULL)
		{
			FName ActiveName = ActiveProperty->GetFName();		// "<uninitialized>" when the object index is -1

			if (ActiveName == FName(TEXT("BackgroundImageComponent")) && ActiveProperty == PropertyThatChanged.GetHead()->GetValue() && BackgroundImageComponent != NULL)
			{
				TScriptInterface<IUIStyleResolver> Subscriber(BackgroundImageComponent);		// {obj, obj+0x80}
				RemoveStyleSubscriber(Subscriber);		// 0x10CF8ED0 (ecx = this)
			}

			if (ActiveName == FName(TEXT("BarImageComponent")))
			{
				// the exe compares the active property with the chain head once per section (the condition does not depend on the section)
				UProperty* HeadProperty = PropertyThatChanged.GetHead()->GetValue();
				for (INT SectionIndex = 0; SectionIndex < BarSections.Num(); SectionIndex++)		// 44-byte entries
				{
					if (ActiveProperty == HeadProperty)
					{
						if (BarSections(SectionIndex).BarImageComponent != NULL)
						{
							TScriptInterface<IUIStyleResolver> Subscriber(BarSections(SectionIndex).BarImageComponent);
							RemoveStyleSubscriber(Subscriber);
						}
					}
				}
			}
		}
	}
}

// 0x111F03F0  vtable slot 161 +644: InitializeStyleSubscribers. No Super call in the exe (the base is empty).
void UHuxleyUIBarGraph::InitializeStyleSubscribers()
{
	TScriptInterface<IUIStyleResolver> Subscriber(BackgroundImageComponent);		// {obj, obj ? obj+0x80 : 0}
	AddStyleSubscriber(Subscriber);		// 0x10CFDC30 (ecx = this): adds only if obj && interface && not already present
}

// 0x111F0570  vtable slot 162 +648: OnStyleResolved. The Super call is a nullsub in the exe (nullsub_15).
// Re-applies BarImageStyle (32 bytes at +0x47C) to every section's image component (ImageStyle at +0xDC), re-registering it as a subscriber.
void UHuxleyUIBarGraph::OnStyleResolved(UUIStyle* ResolvedStyle, const FStyleReferenceId& StyleProperty, INT ArrayIndex, UBOOL bInvalidateStyleData)
{
	Super::OnStyleResolved(ResolvedStyle, StyleProperty, ArrayIndex, bInvalidateStyleData);

	for (INT SectionIndex = 0; SectionIndex < BarSections.Num(); SectionIndex++)
	{
		UUIComp_DrawImage* ImageComponent = BarSections(SectionIndex).BarImageComponent;

		TScriptInterface<IUIStyleResolver> RemoveSubscriber(ImageComponent);
		RemoveStyleSubscriber(RemoveSubscriber);		// 0x10CF8ED0

		appMemcpy(&BarSections(SectionIndex).BarImageComponent->ImageStyle, &BarImageStyle, 8 * sizeof(DWORD));		// 32-byte FUIStyleReference copy

		TScriptInterface<IUIStyleResolver> AddSubscriber(BarSections(SectionIndex).BarImageComponent);
		AddStyleSubscriber(AddSubscriber);		// 0x10CFDC30
	}
}

/*-----------------------------------------------------------------------------
	UUIEventButton (also entered through UHuxleyUIComboBox / UHuxleyUILicenseButton, which inherit these)
-----------------------------------------------------------------------------*/

// 0x111F0670  vtable slot 110 +440: GetSupportedUIActionKeyNames. Super = 0x10D05060.
void UUIEventButton::GetSupportedUIActionKeyNames(TArray<FName>& out_KeyNames)
{
	Super::GetSupportedUIActionKeyNames(out_KeyNames);
	out_KeyNames.AddItem(UIKEY_AltClicked);		// 0x123DC270
}

// 0x111F06C0  IUIDataStoreSubscriber::ClearBoundDataStores (interface vtable +20; exe this = object + 0x46C).
// Tells every bound data store that this widget is no longer subscribed: eventSubscriberDetached(this-as-subscriber).
void UUIEventButton::ClearBoundDataStores()
{
	TArray<UUIDataStore*> BoundDataStores;
	GetBoundDataStores(BoundDataStores);		// interface vtable +16

	for (INT StoreIndex = 0; StoreIndex < BoundDataStores.Num(); StoreIndex++)
	{
		TScriptInterface<IUIDataStoreSubscriber> Subscriber((UUIEventButton*)this);		// {object, interface = object + 0x46C}
		BoundDataStores(StoreIndex)->eventSubscriberDetached(Subscriber);		// FindFunctionChecked(0x123D8E38 "SubscriberDetached") + ProcessEvent
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyGameUISceneClient
-----------------------------------------------------------------------------*/

// 0x111F0790  vtable slot 110 +440 (header already names it).  ActiveScenes: exe +0x108 (header says +0x100).
// Moves Scene so it follows NewPrevScene in ActiveScenes (to the front when NewPrevScene is NULL). Does nothing if either scene is not active.
void UHuxleyGameUISceneClient::ChangeSceneOrder(UUIScene* Scene, UUIScene* NewPrevScene)
{
	INT SceneIndex = ActiveScenes.FindItemIndex(Scene);
	if (SceneIndex == INDEX_NONE)
	{
		return;
	}

	INT InsertIndex = 0;
	if (NewPrevScene != NULL)
	{
		INT PrevIndex = ActiveScenes.FindItemIndex(NewPrevScene);
		if (PrevIndex == INDEX_NONE)
		{
			return;
		}
		InsertIndex = PrevIndex + 1;
	}

	ActiveScenes.RemoveItem(Scene);		// 0x111EC640: removes every occurrence
	if (SceneIndex < InsertIndex)
	{
		InsertIndex--;
	}
	ActiveScenes.Insert(InsertIndex, 1);		// 0x1090A3F0: the new slot is not zeroed
	ActiveScenes(InsertIndex) = Scene;

	SceneStackModified();		// vtable +396 (slot 99) - name is a guess (the only virtual the reference calls after reordering the stack)
}

/*-----------------------------------------------------------------------------
	UHuxleyUIEditBox
-----------------------------------------------------------------------------*/

// 0x111F0850  vtable slot 110 +440: GetSupportedUIActionKeyNames. Super = 0x10D05660 (UUIEditBox).
void UHuxleyUIEditBox::GetSupportedUIActionKeyNames(TArray<FName>& out_KeyNames)
{
	Super::GetSupportedUIActionKeyNames(out_KeyNames);
	out_KeyNames.AddItem(UIKEY_ToggleIME);		// 0x123DC2A0
}

// 0x111F08A0  vtable slot 181 +724: NotifySubmitText (reference UUIEditBox::NotifySubmitText, line for line).
// The OnSubmitText delegate is at +0x4A4 in the exe (Object +0x4A4, FunctionName +0x4A8); its call is 0x10CE8E60 =
// ProcessDelegate(OnSubmitText, &delegate, {Sender = this, PlayerIndex, ReturnValue}).
void UHuxleyUIEditBox::NotifySubmitText(INT PlayerIndex)
{
	UBOOL bClearValue = FALSE;

	if (PlayerIndex == INDEX_NONE)
	{
		PlayerIndex = GetBestPlayerIndex();		// 0x10CF7ED0
	}

	if (__OnSubmitText__Delegate.IsCallable(this))		// FunctionName != None && (Object ? !Object->IsPendingKill() : !this->IsPendingKill())
	{
		bClearValue = delegateOnSubmitText(this, PlayerIndex);		// 0x10CE8E60
	}

	TArray<UUIEvent*> SubmitTextEvents;
	ActivateEventByClass(PlayerIndex, UUIEvent_SubmitTextData::StaticClass(), this, FALSE, NULL, &SubmitTextEvents);		// 0x10CFCDF0
	for (INT EventIndex = 0; EventIndex < SubmitTextEvents.Num(); EventIndex++)
	{
		UUIEvent_SubmitTextData* TextEvent = CastChecked<UUIEvent_SubmitTextData>(SubmitTextEvents(EventIndex));		// 0x10CFC3D0
		TextEvent->Value = GetValue(TRUE);		// 0x10D05980; event Value at +0x128
		TextEvent->PopulateLinkedVariableValues();		// vtable +336

		if (TextEvent->bClearValue)		// event +0x134 bit 0
		{
			bClearValue = TRUE;
		}
	}

	if (bClearValue)
	{
		SetValue(TEXT(""), PlayerIndex);		// 0x10CEC5F0 (third argument 0 in the exe)
	}
}

#endif	// RECOMP_PENDING_DECLS
