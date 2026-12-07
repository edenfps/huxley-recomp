// HuxleyUI_11.cpp - huxleyui.cpp reconstruction, slice 11 (functions idx 482-557 of huxleyui.tags.tsv,
// 0x111F9000 - 0x111FBE60 + body, decomp/huxleyui.c lines 18751-21237). See HuxleyUI_11.NOTES.md.
//
// 76 functions; 9 are source (below), the rest is generated (internal constructors, static class / IMPLEMENT_CLASS pieces,
// Cast / ConstructObject / TArray template instances, destructors) and is listed in NOTES only.
// Source: the GetElementCellTags interface thunks of the dynamic / struct data providers (one shared helper), the
// ListPresenterWidgets::ClearElementInstances, execSetFieldEx, UHuxleyUIDynamicFieldProvider::GetFieldValue and the two
// static helpers of HuxleyUI.cpp that build the sub providers (CreateSubProvider at line 82, AddStructFields).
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
	Static helper: cell tags of a struct's properties
-----------------------------------------------------------------------------*/

// 0x111F9630  (static; the exe passes Struct in ecx, OutCellTags and Provider on the stack)
// Empties the map, then for every property of Struct (and its super structs) that the provider accepts
// (UUIPropertyDataProvider::IsValidProperty, vtable +312 = slot 78) adds property name -> property name.
// Note: the Empty() is inlined in the exe (map element array Empty(0), hash HashCount = 8, hash freed).
static void HxGetCellTagsOfStruct(UStruct* Struct, TMap<FName,FString>& OutCellTags, UUIPropertyDataProvider* Provider)
{
	OutCellTags.Empty();

	for (TFieldIterator<UProperty> It(Struct); It; ++It)
	{
		UProperty* Property = *It;
		if (Provider->IsValidProperty(Property))
		{
			OutCellTags.Set(Property->GetFName(), *Property->GetName());
		}
	}
}

/*-----------------------------------------------------------------------------
	IUIListElementCellProvider::GetElementCellTags (secondary vtable thunks)
-----------------------------------------------------------------------------*/

// 0x111F9780  interface thunk at +0x74 (also in the Graphic / Sound settings providers' vtables): the struct is DataClass (+0x6C).
void UHuxleyUIDynamicDataProvider::GetElementCellTags(TMap<FName,FString>& out_CellTags)
{
	HxGetCellTagsOfStruct(DataClass, out_CellTags, this);
}

// 0x111F98A0  interface thunk at +0x70: the struct is StructProperty->Struct (UStructProperty +0x90), StructProperty at +0x84.
void UHuxleyUIStructDataProvider::GetElementCellTags(TMap<FName,FString>& out_CellTags)
{
	UStructProperty* Property = (UStructProperty*)StructProperty;
	HxGetCellTagsOfStruct(Property->Struct, out_CellTags, this);
}

/*-----------------------------------------------------------------------------
	UHuxleyUIComp_ListPresenterWidgets
-----------------------------------------------------------------------------*/

// 0x111F99E0  vtable +372 (slot 93)  (execClearElementInstances calls it). Removes every element container from the owner list,
// then empties the element array, the owner list's Items array (+0x618, same as the header) and this presenter's ListItems (+0x5C).
void UHuxleyUIComp_ListPresenterWidgets::ClearElementInstances()
{
	UUIList* OwnerList = *(UUIList**)((BYTE*)this + 0x28);	// UUIComp_ListComponentBase owner list, not a header member

	for (INT ElementIndex = 0; ElementIndex < Elements.Num(); ElementIndex++)
	{
		OwnerList->RemoveChild(Elements(ElementIndex), NULL);	// 0x10D07740 (ecx = owner list; same call as slice 04)
	}
	Elements.Empty();
	OwnerList->Items.Empty();
	ListItems.Empty();
}

/*-----------------------------------------------------------------------------
	UHuxleyUIDynamicFieldProvider
-----------------------------------------------------------------------------*/

// 0x111F9AA0  UHuxleyUIDynamicFieldProvider::execSetFieldEx
// native bool SetFieldEx(string FieldName, const out UIProviderScriptFieldValue FieldValue, optional int ArrayIndex = INDEX_NONE).
// The body of SetFieldEx is inlined in this thunk (no separate function in the exe). The value is first copied into a 64 byte
// FUIProviderFieldValue temporary (0x10D38A60), then the field is added (AddField, vtable +368, slot 92) and set
// (SetFieldValue, vtable +284, slot 71).
void UHuxleyUIDynamicFieldProvider::execSetFieldEx(FFrame& Stack, RESULT_DECL)
{
	P_GET_STR(FieldName);
	P_GET_STRUCT_INIT_REF(FUIProviderScriptFieldValue, FieldValue);
	P_GET_INT_OPTX(ArrayIndex, INDEX_NONE);
	P_FINISH;

	FUIProviderFieldValue ValueCopy(FieldValue);
	AddField(FName(*FieldName), DATATYPE_Property, FALSE, NULL);
	*(UBOOL*)Result = SetFieldValue(FieldName, ValueCopy, ArrayIndex);
}

#if RECOMP_PENDING_DECLS
// 0x111F9CA0  vtable +280 (slot 70, UUIDataProvider::GetFieldValue override; also UHuxleyControlSettingsDataProvider).
// Looks the field up through FindArrayElementFieldIndex (vtable +380) and copies the stored value out. Runtime fields in game,
// persistent fields otherwise. The 3240 FUIProviderFieldValue is 64 bytes (CustomStringNode at +0x3C), the stored value 60.
UBOOL UHuxleyUIDynamicFieldProvider::GetFieldValue(const FString& FieldName, FUIProviderFieldValue& out_FieldValue, INT ArrayIndex)
{
	if (FieldName.Len() <= 0)
	{
		return FALSE;
	}

	INT FieldIndex = FindArrayElementFieldIndex(FName(*FieldName), ArrayIndex);
	if (FieldIndex == INDEX_NONE)
	{
		return FALSE;
	}

	TArray<FUIProviderScriptFieldValue>& Fields = (GIsGame == 1) ? RuntimeDataFields : PersistentDataFields;
	FUIProviderFieldValue Value(Fields(FieldIndex));
	out_FieldValue = Value;
	return TRUE;
}
#endif

/*-----------------------------------------------------------------------------
	HuxleyUI.cpp statics: sub provider creation
-----------------------------------------------------------------------------*/

// 0x111FBA40  static (HuxleyUI.cpp ~line 82; __usercall, ProviderClass in eax).
// Returns the sub provider of (PropertyName, ArrayIndex), creating and registering it if it does not exist. ProviderClass may be
// NULL: it is then taken from the property (object property: the first class of the SceneDataStore's config DataProviderClasses
// whose DataClass the property's class derives from; struct property: UHuxleyUIStructDataProvider).
//   Owner       the provider that owns the sub providers (outer of the new one, WriteAccessType is copied from it)
//   OwnerObject the object the data lives in
//   Container   base address the property's Offset is relative to (may be NULL)
static UUIPropertyDataProvider* HxCreateSubProvider(UClass* ProviderClass, UObject* Owner, UObject* OwnerObject, BYTE* Container,
	FName PropertyName, UProperty* Property, TArray<FSubProvider>& SubProviders, INT ArrayIndex)
{
	for (INT SubIndex = 0; SubIndex < SubProviders.Num(); SubIndex++)
	{
		if (SubProviders(SubIndex).PropertyName == PropertyName && SubProviders(SubIndex).ArrayIndex == ArrayIndex)
		{
			return SubProviders(SubIndex).Provider;
		}
	}

	UUIPropertyDataProvider* NewProvider = NULL;

	if (ProviderClass == NULL)
	{
		if (Property->IsA(UObjectProperty::StaticClass()))
		{
			UHuxleySceneDataStore* SceneStore = (UHuxleySceneDataStore*)UHuxleySceneDataStore::StaticClass()->GetDefaultObject();
			if (SceneStore->DataProviderClasses.Num() <= 0)
			{
				return NULL;
			}

			UClass* FoundClass = NULL;
			for (INT ClassIndex = 0; ClassIndex < SceneStore->DataProviderClasses.Num(); ClassIndex++)
			{
				// LoadClass<UObject>(NULL, *Name, NULL, LOAD_None, NULL); 0x109AE090 = StaticLoadObject
				UClass* Candidate = (UClass*)UObject::StaticLoadObject(UClass::StaticClass(), NULL, *SceneStore->DataProviderClasses(ClassIndex), NULL, LOAD_None, NULL, TRUE);
				UObject* CandidateDefault = Candidate->GetDefaultObject();		// exe does not test Candidate for NULL
				if (CandidateDefault == NULL || !CandidateDefault->IsA(UHuxleyUIDynamicDataProvider::StaticClass()))
				{
					continue;
				}

				UClass* PropertyClass = ((UObjectProperty*)Property)->PropertyClass;		// +0x90
				if (PropertyClass == NULL)
				{
					continue;
				}
				UClass* WantedDataClass = ((UHuxleyUIDynamicDataProvider*)CandidateDefault)->DataClass;	// +0x6C
				UBOOL bDerives = FALSE;
				for (UStruct* Walk = PropertyClass; Walk; Walk = Walk->GetSuperStruct())
				{
					if (Walk == WantedDataClass)
					{
						bDerives = TRUE;
						break;
					}
				}
				if (bDerives)
				{
					FoundClass = Candidate;
					break;
				}
			}
			if (FoundClass == NULL)
			{
				return NULL;
			}
			ProviderClass = FoundClass;
		}
		else
		{
			if (!Property->IsA(UStructProperty::StaticClass()))
			{
				return NULL;
			}
			ProviderClass = UHuxleyUIStructDataProvider::StaticClass();
		}
	}

	if (ProviderClass->IsChildOf(UHuxleyUIDynamicDataProvider::StaticClass()))
	{
		UHuxleyUIDynamicDataProvider* DynamicProvider = ConstructObject<UHuxleyUIDynamicDataProvider>(ProviderClass, Owner);	// 0x111FABD0
		NewProvider = DynamicProvider;
		if (Container != NULL && DynamicProvider != NULL)
		{
			// Property->Offset (+0x6C) + ArrayIndex * ArrayDim * ElementSize: the exe multiplies by ArrayDim too (1 for array inners)
			UObject* DataSourceInstance = *(UObject**)(Container + Property->Offset + ArrayIndex * Property->ArrayDim * Property->ElementSize);
			DynamicProvider->BindProviderInstance(DataSourceInstance);		// 0x10D25D00
		}
	}
	else if (ProviderClass->IsChildOf(UHuxleyUIStructDataProvider::StaticClass()))
	{
		UHuxleyUIStructDataProvider* StructProvider = ConstructObject<UHuxleyUIStructDataProvider>(ProviderClass, Owner);	// 0x111FACB0
		NewProvider = StructProvider;
		if (StructProvider != NULL)
		{
			StructProvider->OwnerObject = OwnerObject;				// +0x80
			StructProvider->StructProperty = Cast<UStructProperty>(Property);	// +0x84 (0x109FC410)
			StructProvider->StructArrayIndex = ArrayIndex;				// +0x88
		}
	}

	if (NewProvider == NULL)
	{
		appFailAssert("Provider", ".\\Src\\HuxleyUI.cpp", 82);			// check(Provider)
		return NULL;
	}

	// WriteAccessType (UUIDataProvider +0x44, matches EngineLayouts3240)
	*(BYTE*)((BYTE*)NewProvider + 0x44) = *(BYTE*)((BYTE*)Owner + 0x44);

	INT AddedIndex = SubProviders.Add(1);
	SubProviders(AddedIndex).PropertyName = PropertyName;
	SubProviders(AddedIndex).ArrayIndex = ArrayIndex;
	SubProviders(AddedIndex).Provider = NewProvider;
	return NewProvider;
}

/*-----------------------------------------------------------------------------
	HuxleyUI.cpp statics: supported data fields of a struct
-----------------------------------------------------------------------------*/

static UBOOL HxHasField(const TArray<FUIDataProviderField>& Fields, FName FieldTag, BYTE FieldType)
{
	for (INT FieldIndex = 0; FieldIndex < Fields.Num(); FieldIndex++)
	{
		if (Fields(FieldIndex).FieldTag == FieldTag && Fields(FieldIndex).FieldType == FieldType)
		{
			return TRUE;
		}
	}
	return FALSE;
}

// 0x111FBE60  static (called by the GetSupportedDataFields overrides, vtable slot 72, of the dynamic / struct providers and
// the scene store's own).
// Adds a property field for every data bound property of Struct, and a provider (object / struct property) or a provider
// collection (array of those) field with the sub providers created through HxCreateSubProvider. Fields already in
// OutFields are not added twice.
//   Owner / OwnerObject / Container as in HxCreateSubProvider; ProviderTypes = SubProviderTypes, SubProviders = SubProviders.
void HxAddStructFields(UObject* Owner, TArray<FUIDataProviderField>& OutFields, UObject* OwnerObject, BYTE* Container,
	UStruct* Struct, TArray<FProviderType>& ProviderTypes, TArray<FSubProvider>& SubProviders)
{
	for (TFieldIterator<UProperty> It(Struct); It; ++It)
	{
		UProperty* Property = *It;
		if ((Property->PropertyFlags & CPF_DataBinding) == 0)
		{
			continue;
		}

		UArrayProperty* ArrayProperty = Cast<UArrayProperty>(Property);				// 0x1099CF60
		UProperty* ValueProperty = Property;
		if (ArrayProperty != NULL)
		{
			ValueProperty = ArrayProperty->Inner;							// +0x90
		}

		if (!HxHasField(OutFields, Property->GetFName(), DATATYPE_Property))
		{
			new(OutFields) FUIDataProviderField(Property->GetFName(), DATATYPE_Property, NULL);	// 0x10D2D9F0
		}

		if (!ValueProperty->IsA(UObjectProperty::StaticClass()) && !ValueProperty->IsA(UStructProperty::StaticClass()))
		{
			continue;
		}

		UClass* ProviderClass = NULL;
		for (INT TypeIndex = 0; TypeIndex < ProviderTypes.Num(); TypeIndex++)
		{
			if (ProviderTypes(TypeIndex).PropertyName == Property->GetFName())
			{
				ProviderClass = ProviderTypes(TypeIndex).ProviderClass;
				break;
			}
		}

		if (ArrayProperty != NULL)
		{
			if (HxHasField(OutFields, Property->GetFName(), DATATYPE_ProviderCollection))
			{
				continue;
			}

			TArray<UUIDataProvider*> Providers;
			BYTE* Data = Container;
			INT Count = 1;
			if (Container != NULL)
			{
				FArray* Array = (FArray*)(Container + ArrayProperty->Offset);		// +0x6C
				Data = (BYTE*)Array->GetData();
				Count = Array->Num();
			}

			for (INT ElementIndex = 0; ElementIndex < Count; ElementIndex++)
			{
				UUIPropertyDataProvider* Provider = HxCreateSubProvider(ProviderClass, Owner, OwnerObject, Data, Property->GetFName(), ValueProperty, SubProviders, ElementIndex);
				if (Provider != NULL && Provider->IsA(UUIPropertyDataProvider::StaticClass()))
				{
					Providers.AddItem(Provider);
				}
			}

			// drop the cached sub providers of this property beyond the current element count
			for (INT SubIndex = 0; SubIndex < SubProviders.Num(); SubIndex++)
			{
				if (SubProviders(SubIndex).PropertyName == Property->GetFName() && SubProviders(SubIndex).ArrayIndex >= Count)
				{
					SubProviders.Remove(SubIndex--);						// 0x111E6330
				}
			}

			new(OutFields) FUIDataProviderField(Property->GetFName(), Providers);		// 0x10D35870 (type 4 = ProviderCollection)
		}
		else
		{
			if (HxHasField(OutFields, Property->GetFName(), DATATYPE_Provider))
			{
				continue;
			}

			UUIPropertyDataProvider* Provider = HxCreateSubProvider(ProviderClass, Owner, OwnerObject, Container, Property->GetFName(), Property, SubProviders, 0);
			if (Provider != NULL && Provider->IsA(UUIPropertyDataProvider::StaticClass()))
			{
				new(OutFields) FUIDataProviderField(Property->GetFName(), DATATYPE_Provider, Provider);
			}
		}
	}
}
