/*=============================================================================
	Port3240_object.cpp: UObject natives that 3240's Object.uc adds.
	Port of HuxleyMMOGame.exe (EngineVersion 3240) behaviour onto the 2007 tree.
=============================================================================*/

#include "CorePrivate.h"
#include "UnPropertyTag.h"
#include "UnLazyLoad3240.h"

/** static native function string LocalizeNoWarn(string SectionName, string KeyName, string PackageName) */
void UObject::execLocalizeNoWarn( FFrame& Stack, RESULT_DECL )
{
	P_GET_STR(SectionName);
	P_GET_STR(KeyName);
	P_GET_STR(PackageName);
	P_FINISH;

	*(FString*)Result = Localize( *SectionName, *KeyName, *PackageName, NULL, TRUE );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execLocalizeNoWarn );



/*-----------------------------------------------------------------------------
	Webzen PropertyLazyLoad (Object.uc //{{HuxleyEngine {{PropertyLazyLoad).

	A script property marked lazyload{Info} (CPF_LazyLoad) is serialized like any other tagged property, but in the game
	UStruct::SerializeTaggedProperties does not read it: it stores where the tags are (archive, offset of the first tag, size)
	in the LazyLoadPropertyInfo struct property named Info (UProperty::LazyLoadInfo, FLazyLoadPropertyInfo) and skips the data.
	LoadLazyLoadable reads the tags later, synchronously or as a request of the FAsyncLoadManager (UnLazyLoad3240.h);
	UnloadLazyLoadable only forgets that the data is loaded and tells the script (the event drops the references).
-----------------------------------------------------------------------------*/

extern UBOOL GIncrementalSerializeTimeExceeded;		// Port3240_engine.cpp

/**
 * The request FAsyncLoadObject-derived object of 0x109ACC80, 36 bytes, vtable 0x11D00794:
 * 0x1099DF90 deleting destructor, 0x1099BA70 Tick, 0x1099BB10 Finish, 0x1099BA50 GetOwner, 0x1099BA60 ShouldDelete.
 */
struct FPropertyLazyLoadRequest : public FAsyncLoadObject
{
	UObject*				Owner;				// +0x10 the object that owns the property
	UObject*				CallbackOwner;		// +0x14 object that gets PropertyLoaded (NULL: Owner)
	UProperty*				Property;			// +0x18 the lazyload{} property
	FLazyLoadPropertyInfo*	Info;				// +0x1C its LazyLoadPropertyInfo inside Owner
	INT						CallbackParam;		// +0x20

	FPropertyLazyLoadRequest( UObject* InOwner, UObject* InCallbackOwner, UProperty* InProperty, FLazyLoadPropertyInfo* InInfo )
	:	Owner( InOwner )
	,	CallbackOwner( InCallbackOwner )
	,	Property( InProperty )
	,	Info( InInfo )
	,	CallbackParam( 0 )
	{
		Context.SavedPos = 0;
		Context.SavedIndex = 0;
		Group = NULL;
	}

	/** 0x1099BA70: read the tags of the property from where SerializeTaggedProperties found them. */
	virtual UBOOL Tick( DOUBLE TimeLimit )
	{
		FArchive* Ar = (FArchive*)Info->Archive;
		Ar->Seek( Info->Offset );
		const FName PropertyName = Property->GetFName();
		while( 1 )
		{
			FPropertyTag Tag;
			(*Ar) << Tag;
			if( Tag.Name != PropertyName )
			{
				break;
			}
			Tag.SerializeTaggedProperty( *Ar, Property, (BYTE*)Owner + Property->Offset + Tag.ArrayIndex * Property->ElementSize, Tag.Size, NULL );
		}
		return TRUE;
	}

	/** 0x1099BB10: the data is in, tell the callback owner (or the object itself). */
	virtual void Finish()
	{
		Info->LoadObject = NULL;
		Info->bLoaded = TRUE;
		UObject* Target = CallbackOwner ? CallbackOwner : Owner;
		Target->PropertyLoaded( Property->GetFName(), CallbackParam );
	}

	virtual UObject* GetOwner()
	{
		return Owner;
	}
};

/** Finds a property of the object's class by name and returns it and its info struct, NULL when it is not a lazyload{} property. */
static UProperty* FindLazyLoadProperty( UObject* Object, FName PropertyName, FLazyLoadPropertyInfo*& OutInfo )
{
	OutInfo = NULL;
	for( UProperty* Property = Object->GetClass()->PropertyLink; Property; Property = Property->PropertyLinkNext )
	{
		if( Property->GetFName() == PropertyName )
		{
			UProperty* InfoProperty = (UProperty*)Property->LazyLoadInfo;
			if( InfoProperty )
			{
				OutInfo = (FLazyLoadPropertyInfo*)((BYTE*)Object + InfoProperty->Offset);
				return Property;
			}
			return NULL;
		}
	}
	return NULL;
}

/** 0x109A56A0: the default implementation of the script event PropertyLoaded (UObject vtable slot 14). */
void UObject::PropertyLoaded( FName PropertyName, INT Param )
{
	struct { FName PropertyName; INT Param; } Parms;
	Parms.PropertyName = PropertyName;
	Parms.Param = Param;
	ProcessEvent( FindFunctionChecked(NAME_PropertyLoaded), &Parms );
}

/** 0x109A56C0: the default implementation of the script event PropertyUnloaded (UObject vtable slot 15). */
void UObject::PropertyUnloaded( FName PropertyName, INT Param )
{
	struct { FName PropertyName; INT Param; } Parms;
	Parms.PropertyName = PropertyName;
	Parms.Param = Param;
	ProcessEvent( FindFunctionChecked(NAME_PropertyUnloaded), &Parms );
}

/**
 * 0x109ACC80: load the data of a lazyload{} property. Nothing happens when the property is already loaded or a request is pending.
 * bAsync queues a request on the async manager (grouped by FAsyncLoadManager::BeginBatch/EndBatch); otherwise the tags are read
 * at once. PropertyLoaded(PropertyName, CallbackParam) is sent to CallbackOwner (this when NULL) when the data is available.
 */
void UObject::LoadLazyLoadable( FName PropertyName, UBOOL bAsync, UObject* CallbackOwner, INT CallbackParam )
{
	FLazyLoadPropertyInfo* Info;
	UProperty* Property = FindLazyLoadProperty( this, PropertyName, Info );
	if( Property == NULL || Info == NULL )
	{
		return;
	}
	if( Info->bLoaded || Info->LoadObject != NULL )
	{
		return;
	}

	FPropertyLazyLoadRequest* Request = new FPropertyLazyLoadRequest( this, CallbackOwner, Property, Info );
	if( bAsync && Info->Archive != NULL )
	{
		Request->CallbackParam = CallbackParam;
		Info->LoadObject = Request;
		GLazyLoadAsyncManager.QueueRead( Request, Info->Archive, Info->Offset, Info->Size, 0 );		// 0x109D6620
		return;
	}
	if( Info->Archive != NULL )
	{
		// synchronous: BeginLoad (flushes the async loaders), read the tags, EndLoad (loads what they reference)
		BeginLoad();
		Request->Tick( 0.0 );
		EndLoad();
	}
	delete Request;

	Info->bLoaded = TRUE;
	UObject* Target = CallbackOwner ? CallbackOwner : this;
	Target->PropertyLoaded( PropertyName, CallbackParam );
}

/**
 * 0x1099DFD0: the data of a lazyload{} property is no longer needed. Game only, never on templates. A request that has not
 * been started is cancelled (when it is already being read nothing happens). The memory itself is released by the script
 * event PropertyUnloaded(PropertyName, CallbackParam), sent to CallbackOwner (this when NULL).
 * The exe takes one more argument than the script native, it is never read (callers pass TRUE).
 */
void UObject::UnloadLazyLoadable( FName PropertyName, UBOOL bUnused, UObject* CallbackOwner, INT CallbackParam )
{
	if( !GIsGame || GIsEditor )
	{
		return;
	}
	for( UObject* TemplateCheck = this; TemplateCheck; TemplateCheck = TemplateCheck->GetOuter() )
	{
		if( TemplateCheck->HasAnyFlags(RF_ClassDefaultObject|RF_ArchetypeObject) )
		{
			return;
		}
	}

	FLazyLoadPropertyInfo* Info;
	UProperty* Property = FindLazyLoadProperty( this, PropertyName, Info );
	if( Property == NULL || Info == NULL )
	{
		return;
	}
	if( Info->LoadObject != NULL )
	{
		if( !GLazyLoadAsyncManager.CancelRequest( (FAsyncLoadObject*)Info->LoadObject ) )		// 0x109D0D00
		{
			return;
		}
		Info->LoadObject = NULL;
	}
	Info->bLoaded = FALSE;
	UObject* Target = CallbackOwner ? CallbackOwner : this;
	Target->PropertyUnloaded( PropertyName, CallbackParam );
}

/** 0x1099BBA0: TRUE when the property is not a lazyload{} property or its data is in memory. */
UBOOL UObject::IsPropertyLoaded( FName PropertyName )
{
	FLazyLoadPropertyInfo* Info;
	FindLazyLoadProperty( this, PropertyName, Info );
	return Info ? Info->bLoaded : TRUE;
}

/** native function LoadLazyLoadable(name PropertyName, bool bAsync, optional Object CallbackOwner, optional int CallbackParam) (exec 0x109ACE60) */
void UObject::execLoadLazyLoadable( FFrame& Stack, RESULT_DECL )
{
	P_GET_NAME(PropertyName);
	P_GET_UBOOL(bAsync);
	P_GET_OBJECT_OPTX(UObject, CallbackOwner, NULL);
	P_GET_INT_OPTX(CallbackParam, 0);
	P_FINISH;
	LoadLazyLoadable( PropertyName, bAsync, CallbackOwner, CallbackParam );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execLoadLazyLoadable );

/**
 * native function UnloadLazyLoadable(...) (exec 0x1099E0C0). The exe's exec reads FOUR parameters: the property name, a bool
 * (passed on as bUnused), then the optional callback owner and parameter, and never writes Result (Object.uc of this tree
 * declares three parameters and a bool return; no script calls it - the compiled retail script decides what is on the stack).
 */
void UObject::execUnloadLazyLoadable( FFrame& Stack, RESULT_DECL )
{
	P_GET_NAME(PropertyName);
	P_GET_UBOOL(bUnused);
	P_GET_OBJECT_OPTX(UObject, CallbackOwner, NULL);
	P_GET_INT_OPTX(CallbackParam, 0);
	P_FINISH;
	UnloadLazyLoadable( PropertyName, bUnused, CallbackOwner, CallbackParam );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execUnloadLazyLoadable );

/** native function bool IsPropertyLoaded(name PropertyName) (exec 0x1099BC10) */
void UObject::execIsPropertyLoaded( FFrame& Stack, RESULT_DECL )
{
	P_GET_NAME(PropertyName);
	P_FINISH;
	*(UBOOL*)Result = IsPropertyLoaded( PropertyName );
}
IMPLEMENT_FUNCTION( UObject, INDEX_NONE, execIsPropertyLoaded );

/*-----------------------------------------------------------------------------
	Webzen IncrementalSerialization (Object.uc //{{HuxleyEngine {{IncrementalSerialization, exe UnObj.cpp:1343).
	An object that is loaded in time slices keeps its resume point in UObject::SerializationState and the flag
	RF_IncrementalSerializing until the last slice has been run.
-----------------------------------------------------------------------------*/

/** 0x1099B8E0: begin an incremental load: resume at the start of the object's export data. */
void UObject::StartIncrementalSerialize()
{
	SerializationState.LastArchiveOffset = INDEX_NONE;
	SerializationState.Stage = 0;
	if( _Linker )
	{
		SerializationState.LastArchiveOffset = _Linker->ExportMap( _LinkerIndex ).SerialOffset;
	}
	SetFlags( RF_IncrementalSerializing );
}

/** Helper of SerializeIncremental overrides: IncrementalSerializeTick (0x1099B800) on SerializationState. */
UBOOL UObject::IncrementalSerializeStage( FArchive& Ar, INT Stage, DOUBLE TimeLimit )
{
	return IncrementalSerializeTick( (FHuxleyAsyncLazyLoad*)&SerializationState, &Ar, Stage, TimeLimit );
}

/**
 * 0x1099B920: run one slice of the incremental load: seek to the resume point and let the object serialize until the slice is
 * over (SerializeIncremental, which polls IncrementalSerializeTick). Returns TRUE once the object is completely loaded.
 */
UBOOL UObject::IncrementalSerialize( FArchive* Ar, DOUBLE TimeLimit, INT Unused )
{
	checkf( HasAnyFlags(RF_IncrementalSerializing), TEXT("HasAnyFlags(RF_IncrementalSerializing)") );		// UnObj.cpp:1343
	IncrementalSerializeStartSlice( TimeLimit > 0.0 );
	Ar->Seek( SerializationState.LastArchiveOffset );
	SerializeIncremental( *Ar, TimeLimit, Unused );
	if( GIncrementalSerializeTimeExceeded )
	{
		return FALSE;
	}
	ClearFlags( RF_IncrementalSerializing );
	return TRUE;
}
