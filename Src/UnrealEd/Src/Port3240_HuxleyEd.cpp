/*=============================================================================
	Port3240_HuxleyEd.cpp: the native classes of Huxley's HuxleyEd script package.

	HuxleyEd.u is loaded in game mode too (it is a native script package), so every class it declares native must
	bind to a registered C++ class or the engine fails with "Can't bind to native class HuxleyEd.<Class>".
	The exe (AutoInitializeRegistrantsHuxleyEd, 0x110E7780) registers 21 classes under package "HuxleyEd":
	  - 7 that HuxleyEd.u declares native (GenericBrowserType_*, HuxleyAIEditorBindings, HuxleyEdEngine,
	    InterpTrackStationHelper);
	  - 4 content-maintenance commandlets (CheckLoc, ConvertINI, ConvertText, FixReference): their code is part of the
	    Huxley recomp (huxleydevserver/recomp/Src/HuxleyCommandlet), registered through RegisterHuxleyEdCommandletClasses();
	  - 10 C++-only editor tools declared in this file: HuxInterpTrackCaptionHelper, HuxleyAITemplateFactoryNew,
	    HuxleyDataTableFactory, HuxleyDataTableFactoryXML, HuxleyMapMusicInfoFactoryNew, HuxleySequenceFactoryNew,
	    HuxObjectExporterXML, HuxPropertyInputArrayItem, HuxPropertyInputClass, HuxPropertyInputEditInline.
	Sizes from the exe's GetPrivateStaticClass functions: GenericBrowserType_* 96, HuxleyAIEditorBindings 80
	(config Editor), InterpTrackStationHelper 68, HuxleyEdEngine 1460 (= UUnrealEdEngine, adds no fields); the others
	are listed at their HuxEdSizeIs checks below.

	The Huxley* script classes these tools work on (HuxleyDataTable, HuxleyMapMusicInfo, HuxleySeqEvent_AIStartup,
	InterpTrackCaption) live in the HuxleyGame package, whose headers are not part of this module: the code finds
	their UClass by name at run time and reaches their fields through the property system instead of C++ members.
=============================================================================*/

#include "UnrealEd.h"
#include "../../HuxleyEd/Inc/HuxleyEDClasses.h"
#include "HuxleyEdMenu.h"
#include "PropertyUtils.h"
#include "Properties.h"
#include "PropertyWindowManager.h"
#include "EngineSequenceClasses.h"
#include "Port3240_HuxleyEdClasses.h"

#if GAMENAME == HUXLEYGAME

/** The commandlet classes of HuxleyEd (recomp/Src/HuxleyCommandlet/HuxleyCommandlet_02.cpp). Resolved at the final link. */
extern void RegisterHuxleyEdCommandletClasses();

/** HuxleyEd's editor engine: declared in HuxleyEdMenu.h (it overrides ShowUnrealEdContextMenu, Port3240_HuxleyEdMenu.cpp). */

/*-----------------------------------------------------------------------------
	Helpers for the HuxleyGame classes (see the file comment).
-----------------------------------------------------------------------------*/


/** Sets an object/class valued property of a HuxleyGame object by name (no C++ member available here). */
static void HuxSetObjectProperty( UObject* Object, const TCHAR* PropertyName, UObject* Value )
{
	UObjectProperty* Property = FindField<UObjectProperty>( Object->GetClass(), PropertyName );
	check( Property );
	*(UObject**)((BYTE*)Object + Property->Offset) = Value;
}

/** "name=\"<object name>\" class=\"<class path>\"": the attribute list of an <Object> tag (exe 0x110E1580; the class path comes from GetPathName of the object's class). */
static FString HuxXMLObjectAttributes( UObject* Object )
{
	return FString::Printf( TEXT("name=\"%s\" class=\"%s\""), *Object->GetName(), *Object->GetClass()->GetPathName() );
}

/*-----------------------------------------------------------------------------
	HuxInterpTrackCaptionHelper (exe 0x110DEA40, HuxleyEd.cpp:1427). Matinee helper of HuxleyGame.InterpTrackCaption: asks
	for the caption text when a key is added and stores it (5 second duration) in the new key.
-----------------------------------------------------------------------------*/

/** The caption entered in PreCreateKeyframe and not yet stored in a key (global at exe 0x123EE020). */
static FString GHuxCaptionString;

/** Layout of HuxleyGame's FCaptionTrackKey (32 bytes; the track's Texts array holds them). */
struct FHuxCaptionKey
{
	FLOAT Time;
	FLOAT Duration;
	FString Text;
	FString LocalizedText;
};

class UHuxInterpTrackCaptionHelper : public UInterpTrackHelper
{
	DECLARE_CLASS(UHuxInterpTrackCaptionHelper,UInterpTrackHelper,CLASS_Intrinsic,HuxleyEd)

	/** vtable slot 72 (0x110DEB40): asks for the caption text; adding the key is cancelled when the dialog is. */
	virtual UBOOL PreCreateKeyframe( UInterpTrack* Track, FLOAT KeyTime ) const;
	/** vtable slot 73 (0x110E2DD0): stores the caption in the new key. */
	virtual void PostCreateKeyframe( UInterpTrack* Track, INT KeyIndex ) const;
};

UBOOL UHuxInterpTrackCaptionHelper::PreCreateKeyframe( UInterpTrack* Track, FLOAT KeyTime ) const
{
	WxDlgGenericStringEntry Dialog;
	if( Dialog.ShowModal( TEXT("NewCaptionKey"), TEXT("NewCaptionName"), TEXT("") ) == wxID_OK )
	{
		GHuxCaptionString = Dialog.GetEnteredString();
		return TRUE;
	}
	return FALSE;
}

void UHuxInterpTrackCaptionHelper::PostCreateKeyframe( UInterpTrack* Track, INT KeyIndex ) const
{
	UClass* CaptionTrackClass = Port3240_SC_InterpTrackCaption();
	if( !Track || !CaptionTrackClass || !Track->IsA( CaptionTrackClass ) )
	{
		// retail Cast<UInterpTrackCaption> is not checked
		return;
	}
	UArrayProperty* TextsProperty = FindField<UArrayProperty>( Track->GetClass(), TEXT("Texts") );
	// PORT3240: retail has no check here (unchecked reflection/offset access)
	FArray* Texts = (FArray*)((BYTE*)Track + TextsProperty->Offset);
	FHuxCaptionKey* Key = (FHuxCaptionKey*)((BYTE*)Texts->GetData() + KeyIndex * sizeof(FHuxCaptionKey));

	Key->Text = GHuxCaptionString;
	Key->Duration = 5.0f;
	GHuxCaptionString = TEXT("");
}

/*-----------------------------------------------------------------------------
	InterpTrackStationHelper (HuxleyEd package class; same job as the caption helper for HuxleyGame.InterpTrackStation).
-----------------------------------------------------------------------------*/

/** The station name entered in PreCreateKeyframe and not yet stored in a key (global at exe 0x123EDFD4). */
static FString GHuxStationString;

// PORT3240: retail 0x110DAD80 (vtable slot 70)
UBOOL UInterpTrackStationHelper::PreCreateTrack( const UInterpTrack* TrackDef, UBOOL bDuplicatingTrack ) const
{
	return TRUE;
}

// PORT3240: retail 0x110DED00 (vtable slot 72). Asks for the station name; adding the key is cancelled with the dialog.
UBOOL UInterpTrackStationHelper::PreCreateKeyframe( UInterpTrack* Track, FLOAT KeyTime ) const
{
	WxDlgGenericStringEntry Dialog;
	if( Dialog.ShowModal( TEXT("NewStationKey"), TEXT("NewStationName"), TEXT("") ) == wxID_OK )
	{
		GHuxStationString = Dialog.GetEnteredString();
		return TRUE;
	}
	return FALSE;
}

// PORT3240: retail 0x110E2EF0 (vtable slot 73). Stores the name in the new 36 byte StationTrackKey (Text at +8, Duration at +4 = 5.0).
void UInterpTrackStationHelper::PostCreateKeyframe( UInterpTrack* Track, INT KeyIndex ) const
{
	UClass* StationTrackClass = Port3240_SC_InterpTrackStation();
	if( !Track || !StationTrackClass || !Track->IsA( StationTrackClass ) )
	{
		return;
	}
	UArrayProperty* StationsProperty = FindField<UArrayProperty>( Track->GetClass(), TEXT("Stations") );
	// PORT3240: retail has no check here (unchecked reflection/offset access)
	FArray* Stations = (FArray*)((BYTE*)Track + StationsProperty->Offset);
	BYTE* Key = (BYTE*)Stations->GetData() + KeyIndex * 36;

	*(FLOAT*)(Key + 4) = 5.0f;
	*(FString*)(Key + 8) = GHuxStationString;
	GHuxStationString = TEXT("");
}

/*-----------------------------------------------------------------------------
	HuxleyAITemplateFactoryNew (exe 0x110E69E0, HuxleyEd.cpp:1708): "New AIEditor" Kismet sequence with the
	HuxleySeqEvent_AIStartup event already in it.
-----------------------------------------------------------------------------*/

class UHuxleyAITemplateFactoryNew : public UFactory
{
	DECLARE_CLASS(UHuxleyAITemplateFactoryNew,UFactory,0,HuxleyEd)

	/** exe 0x110DF000: only hides the Object category. */
	void StaticConstructor();
	/** exe 0x110DAEA0 */
	void InitializeIntrinsicPropertyValues();
	/** vtable slot 72 (0x110DF050) */
	virtual UObject* FactoryCreateNew( UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn );
};

void UHuxleyAITemplateFactoryNew::StaticConstructor()
{
	new(GetClass()->HideCategories) FName(TEXT("Object"));
}

void UHuxleyAITemplateFactoryNew::InitializeIntrinsicPropertyValues()
{
	SupportedClass = USequence::StaticClass();
	bCreateNew = TRUE;
	Description = TEXT("AIEditor");
}

UObject* UHuxleyAITemplateFactoryNew::FactoryCreateNew( UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn )
{
	USequence* NewSequence = Cast<USequence>( ConstructObject<UObject>( InClass, InParent, InName, Flags ) );
	UClass* StartupEventClass = Port3240_SC_HuxleySeqEvent_AIStartup();
	if( NewSequence && StartupEventClass )
	{
		UObject* StartupEvent = ConstructObject<UObject>( StartupEventClass, NewSequence );
		NewSequence->AddSequenceObject( CastChecked<USequenceObject>( StartupEvent ), FALSE );
	}
	return NewSequence;
}

/*-----------------------------------------------------------------------------
	HuxleyDataTableFactory (exe 0x110E66B0, HuxleyEd.cpp:128): "New Huxley DataTable"; the class of the entries is the
	editable property ObjectClass.
-----------------------------------------------------------------------------*/

class UHuxleyDataTableFactory : public UFactory
{
	DECLARE_CLASS(UHuxleyDataTableFactory,UFactory,0,HuxleyEd)

	/** Class of the entries of the new table (the table's EntryClass). */
	UClass* ObjectClass;

	/** exe 0x110DE3A0: the ObjectClass property and the hidden Object category. */
	void StaticConstructor();
	/** exe 0x110DA730 */
	void InitializeIntrinsicPropertyValues();
	/** vtable slot 72 (0x110DE4A0) */
	virtual UObject* FactoryCreateNew( UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn );
};

void UHuxleyDataTableFactory::StaticConstructor()
{
	new(GetClass(),TEXT("ObjectClass"),RF_Public) UClassProperty( CPP_PROPERTY(ObjectClass), TEXT(""), CPF_Edit, UObject::StaticClass() );
	new(GetClass()->HideCategories) FName(TEXT("Object"));
}

void UHuxleyDataTableFactory::InitializeIntrinsicPropertyValues()
{
	SupportedClass = Port3240_SC_HuxleyDataTable();
	bCreateNew = TRUE;
	Description = TEXT("Huxley DataTable");
}

UObject* UHuxleyDataTableFactory::FactoryCreateNew( UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn )
{
	if( !ObjectClass )
	{
		appMsgf( AMT_OK, TEXT("ObjectClass not specified") );
		return NULL;
	}
	// the class is always HuxleyDataTable, InClass is not used
	UClass* TableClass = Port3240_SC_HuxleyDataTable();
	check( TableClass );
	UObject* NewTable = ConstructObject<UObject>( TableClass, InParent, InName, Flags );
	HuxSetObjectProperty( NewTable, TEXT("EntryClass"), ObjectClass );
	return NewTable;
}

/*-----------------------------------------------------------------------------
	XML import: Xerces-C 2.7 access and FXMLObjectImport / FXMLDataTableImport.

	The exe uses the Xerces-C 2.7 C++ classes (xercesc_2_7 namespace) exported by xerces-c_2_7.dll, which ships next to
	the exe (they are imports of the exe, not statically linked). The Xerces headers and import library are not part of
	this engine tree, so the DLL is loaded at run time and the few functions the exe uses are bound by their exported
	(mangled) names. The DOM objects are used the way the exe does: through the raw virtual table slots of the DOM
	interfaces (the slot numbers are the exe's):
	  DOMNode:     1 getNodeName, 3 getNodeType, 6 getFirstChild, 9 getNextSibling, 32 getTextContent
	  DOMElement:  40 getAttribute, 42 getElementsByTagName
	  DOMNodeList: 1 item, 2 getLength          DOMDocument: 12 getDocumentElement
-----------------------------------------------------------------------------*/

typedef void* HuxDOMNode;
typedef void* HuxDOMNodeList;

template<class R> static inline R HuxDOMCall0( void* Object, INT Slot )
{
	typedef R (__thiscall *FnType)( void* );
	return ((FnType)(*(void***)Object)[Slot])( Object );
}
template<class R, class A> static inline R HuxDOMCall1( void* Object, INT Slot, A Arg )
{
	typedef R (__thiscall *FnType)( void*, A );
	return ((FnType)(*(void***)Object)[Slot])( Object, Arg );
}

static inline const TCHAR*	HuxDOMGetNodeName( HuxDOMNode Node )								{ return HuxDOMCall0<const TCHAR*>( Node, 1 ); }
static inline WORD			HuxDOMGetNodeType( HuxDOMNode Node )								{ return HuxDOMCall0<WORD>( Node, 3 ); }
static inline HuxDOMNode	HuxDOMGetFirstChild( HuxDOMNode Node )								{ return HuxDOMCall0<HuxDOMNode>( Node, 6 ); }
static inline HuxDOMNode	HuxDOMGetNextSibling( HuxDOMNode Node )								{ return HuxDOMCall0<HuxDOMNode>( Node, 9 ); }
static inline const TCHAR*	HuxDOMGetTextContent( HuxDOMNode Node )								{ return HuxDOMCall0<const TCHAR*>( Node, 32 ); }
static inline const TCHAR*	HuxDOMGetAttribute( HuxDOMNode Element, const TCHAR* Name )			{ return HuxDOMCall1<const TCHAR*,const TCHAR*>( Element, 40, Name ); }
static inline HuxDOMNodeList HuxDOMGetElementsByTagName( HuxDOMNode Element, const TCHAR* Name )	{ return HuxDOMCall1<HuxDOMNodeList,const TCHAR*>( Element, 42, Name ); }
static inline HuxDOMNode	HuxDOMListItem( HuxDOMNodeList List, UINT Index )					{ return HuxDOMCall1<HuxDOMNode,UINT>( List, 1, Index ); }
static inline UINT			HuxDOMListLength( HuxDOMNodeList List )								{ return HuxDOMCall0<UINT>( List, 2 ); }
static inline HuxDOMNode	HuxDOMGetDocumentElement( void* Document )							{ return HuxDOMCall0<HuxDOMNode>( Document, 12 ); }

/** The Xerces-C 2.7 entry points the exe's FactoryCreateBinary uses (bound at run time, see above). */
struct FHuxXerces
{
	typedef void	(__cdecl *InitializeFn)( const char*, const char*, void*, void*, bool );
	typedef void	(__cdecl *TerminateFn)();
	typedef void*	(__cdecl *NewFn)( size_t );
	typedef void*	(__thiscall *ParserCtorFn)( void*, void*, void*, void* );
	typedef void	(__thiscall *InputSourceCtorFn)( void*, const BYTE*, UINT, const TCHAR*, bool, void* );
	typedef void	(__thiscall *InputSourceDtorFn)( void* );
	typedef void	(__thiscall *ParseFn)( void*, const void* );
	typedef void*	(__thiscall *GetDocumentFn)( void* );

	InitializeFn		Initialize;
	TerminateFn			Terminate;
	NewFn				XMemoryNew;
	ParserCtorFn		ParserCtor;
	InputSourceCtorFn	InputSourceCtor;
	InputSourceDtorFn	InputSourceDtor;
	ParseFn				Parse;
	GetDocumentFn		GetDocument;
	const char*			DefaultLocale;
	void*				MemoryManager;

	/** @return TRUE when xerces-c_2_7.dll is loaded and every entry point was found */
	UBOOL Load()
	{
		static HMODULE Module = NULL;
		static UBOOL bTried = FALSE;
		if( !bTried )
		{
			bTried = TRUE;
			Module = LoadLibraryW( TEXT("xerces-c_2_7.dll") );
		}
		if( !Module )
		{
			return FALSE;
		}
		Initialize		= (InitializeFn)GetProcAddress( Module, "?Initialize@XMLPlatformUtils@xercesc_2_7@@SAXQBD0QAVPanicHandler@2@QAVMemoryManager@2@_N@Z" );
		Terminate		= (TerminateFn)GetProcAddress( Module, "?Terminate@XMLPlatformUtils@xercesc_2_7@@SAXXZ" );
		XMemoryNew		= (NewFn)GetProcAddress( Module, "??2XMemory@xercesc_2_7@@SAPAXI@Z" );
		ParserCtor		= (ParserCtorFn)GetProcAddress( Module, "??0XercesDOMParser@xercesc_2_7@@QAE@QAVXMLValidator@1@QAVMemoryManager@1@QAVXMLGrammarPool@1@@Z" );
		InputSourceCtor	= (InputSourceCtorFn)GetProcAddress( Module, "??0MemBufInputSource@xercesc_2_7@@QAE@QBEIQBG_NQAVMemoryManager@1@@Z" );
		InputSourceDtor	= (InputSourceDtorFn)GetProcAddress( Module, "??1MemBufInputSource@xercesc_2_7@@UAE@XZ" );
		Parse			= (ParseFn)GetProcAddress( Module, "?parse@AbstractDOMParser@xercesc_2_7@@QAEXABVInputSource@2@@Z" );
		GetDocument		= (GetDocumentFn)GetProcAddress( Module, "?getDocument@AbstractDOMParser@xercesc_2_7@@QAEPAVDOMDocument@2@XZ" );
		const char* const* Locale = (const char* const*)GetProcAddress( Module, "?fgXercescDefaultLocale@XMLUni@xercesc_2_7@@2QBDB" );
		void** Manager = (void**)GetProcAddress( Module, "?fgMemoryManager@XMLPlatformUtils@xercesc_2_7@@2PAVMemoryManager@2@A" );
		if( !Initialize || !Terminate || !XMemoryNew || !ParserCtor || !InputSourceCtor || !InputSourceDtor || !Parse || !GetDocument || !Locale || !Manager )
		{
			return FALSE;
		}
		DefaultLocale = *Locale;
		MemoryManager = *Manager;
		return TRUE;
	}
};

/**
 * FXMLObjectImport (exe vftable 0x11F1781C, ctor/dtor 0x110DAA60): imports the properties of an object / struct / array from a DOM node,
 * the counterpart of HuxExportXMLProperties. Slot 0 is GetNodeText (0x110DAA00), slot 2 ImportObject (0x110E0D10).
 * The importer's only member is the type alias map of the exe's FXMLDataTableImport (exe +4, a map of user friendly
 * names to classes with case-insensitive keys; FString comparison and hashing are case-insensitive).
 */
class FHuxXMLObjectImport
{
public:
	/** exe +4: <Type> names to class (registered from HuxleyDataTable.TypeAlias, 0x110E4EB0, looked up with 0x110DD350) */
	TMap<FString,UClass*> TypeAliases;

	virtual ~FHuxXMLObjectImport() {}

	/** exe 0x110DAA00: the value of the first text child of Node, NULL when there is none */
	virtual const TCHAR* GetNodeText( HuxDOMNode Node )
	{
		for( HuxDOMNode Child = HuxDOMGetFirstChild( Node ); Child; Child = HuxDOMGetNextSibling( Child ) )
		{
			if( HuxDOMGetNodeType( Child ) == 3 )	// TEXT_NODE
			{
				return HuxDOMGetTextContent( Child );
			}
		}
		return NULL;
	}

	/**
	 * exe 0x110E0D10 (slot 2). Imports Node into the object/struct/array/value at Data.
	 *
	 * @param Owner		the object owning the data (-1: the transient package)
	 * @param Data		address of the value; for an object reference the address of the UObject* slot
	 * @param Property	the property the value belongs to (may be NULL for a root object)
	 * @param Struct	the declared class of an object value, NULL for a value that is not (yet) known to be an object
	 * @param Node		the DOM element
	 */
	virtual void ImportObject( UObject* Owner, BYTE* Data, UProperty* Property, UStruct* Struct, HuxDOMNode Node );

	/** exe 0x110E13C0: finds the class of a new object (class="" attribute or a <Type> alias element), creates it, then runs the base ImportObject */
	void ImportObjectWithTypeAlias( UObject* Owner, BYTE* Data, UProperty* Property, UStruct* Struct, HuxDOMNode Node );

	/** exe 0x110DD7F0: StaticConstructObject, with the transient package for an Owner of -1 */
	static UObject* ConstructImportedObject( UClass* Class, UObject* Owner )
	{
		// PORT3240: retail has no check here (unchecked reflection/offset access)
		if( Owner == (UObject*)-1 )
		{
			Owner = UObject::GetTransientPackage();
		}
		return UObject::StaticConstructObject( Class, Owner, NAME_None, 0, NULL, GError, NULL, NULL );
	}
};

void FHuxXMLObjectImport::ImportObject( UObject* Owner, BYTE* Data, UProperty* Property, UStruct* Struct, HuxDOMNode Node )
{
	UStruct* DataStruct = NULL;	// exe v62: the struct whose properties the child elements set
	UObject* Object = NULL;

	if( !Struct && Property )
	{
		UObjectProperty* ObjectProperty = Cast<UObjectProperty>( Property, CLASS_IsAUObjectProperty );
		if( ObjectProperty )
		{
			Struct = ObjectProperty->PropertyClass;
		}
	}

	if( Struct )
	{
		// ---- an object value: <... class="Package.Class"> or the path of an existing object as text ----
		UClass* ObjectClass = (UClass*)UObject::StaticLoadObject( UClass::StaticClass(), NULL, HuxDOMGetAttribute( Node, TEXT("class") ), NULL, 0, NULL, TRUE );
		UObject*& Slot = *(UObject**)Data;
		if( !ObjectClass )
		{
			const TCHAR* Text = GetNodeText( Node );
			if( Text )
			{
				Slot = UObject::StaticLoadObject( UObject::StaticClass(), NULL, Text, NULL, 0, NULL, TRUE );
				return;
			}
			if( !Slot )
			{
				return;
			}
		}
		else if( !Slot )
		{
			Slot = ConstructImportedObject( ObjectClass, Owner );
			if( !Slot )
			{
				return;
			}
		}
		Object = Slot;
		Owner = Object;
		Data = (BYTE*)Object;
		DataStruct = Object->GetClass();
	}
	else if( Property && Cast<UStructProperty>( Property, CLASS_IsAUStructProperty ) )
	{
		DataStruct = ((UStructProperty*)Property)->Struct;
	}

	if( !DataStruct )
	{
		UArrayProperty* ArrayProperty = Property ? Cast<UArrayProperty>( Property ) : NULL;
		if( !ArrayProperty )
		{
			// ---- a plain value: its text is handed to ImportText. Everything from the last quote on is cut off, then leading blanks and the quotes are dropped ----
			const TCHAR* Text = GetNodeText( Node );
			if( Property && Text && appStrlen( Text ) > 0 )
			{
				FString Value( Text );
				const INT QuoteIndex = Value.InStr( TEXT("\""), TRUE, FALSE );
				if( QuoteIndex != INDEX_NONE )
				{
					Value = Value.Left( QuoteIndex );
				}
				FString Trimmed = Value.Trim();
				FString Unquoted = Trimmed.TrimQuotes( NULL );
				Property->ImportText( *Unquoted, Data, 0, NULL, NULL );
			}
			return;
		}

		// ---- an array: one element per descendant tag named like the property, "index" selects the element ----
		UProperty* Inner = ArrayProperty->Inner;
		FArray* Array = (FArray*)Data;
		HuxDOMNodeList List = HuxDOMGetElementsByTagName( Node, *Property->GetName() );
		for( UINT ListIndex = 0; ListIndex < HuxDOMListLength( List ); ListIndex++ )
		{
			HuxDOMNode Element = HuxDOMListItem( List, ListIndex );
			check( Element );	// exe HuxleyEd.cpp:752 "EntryElement"

			const TCHAR* IndexText = HuxDOMGetAttribute( Element, TEXT("index") );
			const INT ElementIndex = ( IndexText && appStrlen( IndexText ) > 0 ) ? appAtoi( IndexText ) : Array->Num();
			if( ElementIndex >= 0 )
			{
				if( ElementIndex >= Array->Num() )
				{
					const INT Count = ElementIndex - Array->Num() + 1;
					const INT OldNum = Array->Add( Count, Inner->ElementSize, 8 );
					appMemzero( (BYTE*)Array->GetData() + OldNum * Inner->ElementSize, Count * Inner->ElementSize );
				}
				ImportObject( Owner, (BYTE*)Array->GetData() + ElementIndex * Inner->ElementSize, Inner, NULL, Element );
			}
		}
		return;
	}

	// ---- the members of an object or struct: every child element named like a property (an object's "Name" element is skipped) ----
	for( HuxDOMNode Child = HuxDOMGetFirstChild( Node ); Child; Child = HuxDOMGetNextSibling( Child ) )
	{
		if( HuxDOMGetNodeType( Child ) != 1 )	// ELEMENT_NODE
		{
			continue;
		}
		const TCHAR* ChildName = HuxDOMGetNodeName( Child );
		if( !ChildName || ( Struct && appStricmp( ChildName, TEXT("Name") ) == 0 ) )
		{
			continue;
		}
		for( TFieldIterator<UProperty> It( DataStruct ); It; ++It )
		{
			UProperty* Member = *It;
			if( appStricmp( ChildName, *Member->GetName() ) != 0 )
			{
				continue;
			}
			INT MemberIndex = 0;
			const TCHAR* IndexText = HuxDOMGetAttribute( Child, TEXT("index") );
			if( !IndexText || appStrlen( IndexText ) <= 0 || ( MemberIndex = appAtoi( IndexText ) ) < Member->ArrayDim )
			{
				ImportObject( Owner, Data + Member->Offset + MemberIndex * Member->ElementSize, Member, NULL, Child );
			}
			break;
		}
	}

	// exe tail: an object whose archetype's class is not derived from the object's class gets the declared class' default object as archetype
	if( Struct && Object )
	{
		UClass* ArchetypeClass = Object->GetArchetype()->GetClass();
		if( !ArchetypeClass->IsChildOf( Object->GetClass() ) )
		{
			Object->SetArchetype( ((UClass*)Struct)->GetDefaultObject( FALSE ), FALSE, NULL );
		}
	}
}

void FHuxXMLObjectImport::ImportObjectWithTypeAlias( UObject* Owner, BYTE* Data, UProperty* Property, UStruct* Struct, HuxDOMNode Node )
{
	UStruct* NewStruct = Struct;
	UBOOL bObjectValue = Struct != NULL;
	if( !bObjectValue && Property && Cast<UObjectProperty>( Property, CLASS_IsAUObjectProperty ) )
	{
		bObjectValue = TRUE;
	}

	if( bObjectValue && !*(UObject**)Data )
	{
		UClass* ObjectClass = (UClass*)UObject::StaticLoadObject( UClass::StaticClass(), NULL, HuxDOMGetAttribute( Node, TEXT("class") ), NULL, 0, NULL, TRUE );
		if( !ObjectClass )
		{
			// no class attribute: a <Type> element names a registered alias
			HuxDOMNodeList TypeList = HuxDOMGetElementsByTagName( Node, TEXT("Type") );
			if( HuxDOMListLength( TypeList ) )
			{
				const TCHAR* TypeText = GetNodeText( HuxDOMListItem( TypeList, 0 ) );
				FString TypeName( TypeText ? TypeText : TEXT("") );
				TypeName.Trim();
				UClass** Found = TypeAliases.Find( *TypeName );
				ObjectClass = Found ? *Found : NULL;
			}
		}
		if( ObjectClass )
		{
			*(UObject**)Data = ConstructImportedObject( ObjectClass, Owner );
			NewStruct = ObjectClass;
		}
	}
	// the exe calls the base class' import directly here (0x110E0D10), not the virtual
	FHuxXMLObjectImport::ImportObject( Owner, Data, Property, NewStruct, Node );
}

/** FXMLDataTableImport (exe vftable 0x11F1BBE8): FXMLObjectImport that knows the Table array of a HuxleyDataTable (ImportObject 0x110E2750). */
class FHuxXMLDataTableImport : public FHuxXMLObjectImport
{
public:
	virtual void ImportObject( UObject* Owner, BYTE* Data, UProperty* Property, UStruct* Struct, HuxDOMNode Node );

	/** registers the entries of the default object's TypeAlias array (exe loop at 0x110E7ED9 in FactoryCreateBinary, Set = 0x110E4EB0) */
	void RegisterTypeAliases( UClass* TableClass );
};

void FHuxXMLDataTableImport::RegisterTypeAliases( UClass* TableClass )
{
	// HuxleyDataTable.TypeAlias: array of struct TypeAliasInfo { name name; string ClassType; } (20 bytes)
	UArrayProperty* AliasArray = FindField<UArrayProperty>( TableClass, TEXT("TypeAlias") );
	check( AliasArray );
	UStructProperty* AliasStruct = Cast<UStructProperty>( AliasArray->Inner, CLASS_IsAUStructProperty );
	check( AliasStruct );
	UProperty* NameMember = FindField<UProperty>( AliasStruct->Struct, TEXT("name") );
	UProperty* TypeMember = FindField<UProperty>( AliasStruct->Struct, TEXT("ClassType") );
	// PORT3240: retail has no check here (unchecked reflection/offset access)

	UObject* DefaultObject = TableClass->GetDefaultObject( FALSE );
	FArray* Aliases = (FArray*)((BYTE*)DefaultObject + AliasArray->Offset);
	for( INT Index = 0; Index < Aliases->Num(); Index++ )
	{
		BYTE* Entry = (BYTE*)Aliases->GetData() + Index * AliasArray->Inner->ElementSize;
		const FName AliasName = *(FName*)( Entry + NameMember->Offset );
		const FString& ClassType = *(FString*)( Entry + TypeMember->Offset );
		if( AliasName != NAME_None )
		{
			UClass* AliasClass = UObject::StaticLoadClass( UObject::StaticClass(), NULL, *ClassType, NULL, 0, NULL );
			check( AliasClass );		// exe HuxleyEd.cpp:1298 "Class"
			TypeAliases.Set( *AliasName.ToString(), AliasClass );
		}
	}
}

void FHuxXMLDataTableImport::ImportObject( UObject* Owner, BYTE* Data, UProperty* Property, UStruct* Struct, HuxDOMNode Node )
{
	UClass* TableClass = Port3240_SC_HuxleyDataTable();
	check( TableClass );

	// only the Table array of a HuxleyDataTable is special (exe 0x110E2750)
	UArrayProperty* TableProperty = NULL;
	if( Owner->IsA( TableClass ) && Property && appStricmp( *Property->GetName(), TEXT("Table") ) == 0 )
	{
		TableProperty = Cast<UArrayProperty>( Property );
	}
	if( !TableProperty )
	{
		ImportObjectWithTypeAlias( Owner, Data, Property, Struct, Node );
		return;
	}

	// Table entries are DataEntry structs { int Index; name EntryInfo; HuxleyTableEntryData Object; HuxleyDataTable Owner; name ObjectName; } (28 bytes)
	UProperty* EntryProperty = TableProperty->Inner;
	UStructProperty* EntryStruct = Cast<UStructProperty>( EntryProperty, CLASS_IsAUStructProperty );
	check( EntryStruct );
	UProperty* IndexMember = FindField<UProperty>( EntryStruct->Struct, TEXT("Index") );
	UProperty* ObjectMember = FindField<UProperty>( EntryStruct->Struct, TEXT("Object") );
	// PORT3240: retail has no check here (unchecked reflection/offset access)
	UClass* EntryDataClass = Port3240_SC_HuxleyTableEntryData();
	check( EntryDataClass );
	const INT EntrySize = EntryProperty->ElementSize;
	FArray* Table = (FArray*)Data;

	HuxDOMNodeList List = HuxDOMGetElementsByTagName( Node, *Property->GetName() );
	for( UINT ListIndex = 0; ListIndex < HuxDOMListLength( List ); ListIndex++ )
	{
		HuxDOMNode EntryElement = HuxDOMListItem( List, ListIndex );
		check( EntryElement );		// exe HuxleyEd.cpp:1125 "EntryElement"

		// where the entry goes: the index= attribute, else the existing entry with the <Index> value, else a new entry
		INT EntryIndex = Table->Num();
		const TCHAR* IndexText = HuxDOMGetAttribute( EntryElement, TEXT("index") );
		if( IndexText && appStrlen( IndexText ) > 0 )
		{
			EntryIndex = appAtoi( IndexText );
		}
		else
		{
			HuxDOMNodeList IndexList = HuxDOMGetElementsByTagName( EntryElement, TEXT("Index") );
			if( IndexList && HuxDOMListLength( IndexList ) )
			{
				const TCHAR* IdText = GetNodeText( HuxDOMListItem( IndexList, 0 ) );
				if( IdText && appStrlen( IdText ) > 0 )
				{
					const INT Id = appAtoi( IdText );
					for( INT TableIndex = 0; TableIndex < Table->Num(); TableIndex++ )
					{
						if( *(INT*)((BYTE*)Table->GetData() + TableIndex * EntrySize + IndexMember->Offset) == Id )
						{
							EntryIndex = TableIndex;
							break;
						}
					}
				}
			}
		}

		// an <Object> element describes the entry's data object; an entry whose object evaluates to the index of an existing entry replaces that entry
		UObject* NewObject = NULL;
		HuxDOMNodeList ObjectList = HuxDOMGetElementsByTagName( EntryElement, TEXT("Object") );
		if( ObjectList && HuxDOMListLength( ObjectList ) )
		{
			ImportObjectWithTypeAlias( (UObject*)-1, (BYTE*)&NewObject, NULL, UObject::StaticClass(), HuxDOMListItem( ObjectList, 0 ) );
		}
		if( NewObject && NewObject->IsA( EntryDataClass ) )
		{
			INT NewIndex = 0;
			NewObject->ProcessEvent( NewObject->FindFunctionChecked( FName(TEXT("EvaluateIndex")) ), &NewIndex );
			if( NewIndex != 0 )
			{
				for( INT TableIndex = 0; TableIndex < Table->Num(); TableIndex++ )
				{
					UObject* ExistingObject = *(UObject**)((BYTE*)Table->GetData() + TableIndex * EntrySize + ObjectMember->Offset);
					if( ExistingObject && ExistingObject->IsA( EntryDataClass ) )
					{
						INT ExistingIndex = 0;
						ExistingObject->ProcessEvent( ExistingObject->FindFunctionChecked( FName(TEXT("EvaluateIndex")) ), &ExistingIndex );
						if( ExistingIndex != 0 && ExistingIndex == NewIndex )
						{
							EntryIndex = TableIndex;
							break;
						}
					}
				}
			}
		}

		if( EntryIndex >= 0 )
		{
			if( EntryIndex >= Table->Num() )
			{
				const INT Count = EntryIndex - Table->Num() + 1;
				const INT OldNum = Table->Add( Count, EntrySize, 8 );
				appMemzero( (BYTE*)Table->GetData() + OldNum * EntrySize, Count * EntrySize );
			}
			ImportObject( Owner, (BYTE*)Table->GetData() + EntryIndex * EntrySize, EntryProperty, NULL, EntryElement );

			// exe: virtual slot 7 (UObject::PostLoad) of the entry's object
			UObject* EntryObject = *(UObject**)((BYTE*)Table->GetData() + EntryIndex * EntrySize + ObjectMember->Offset);
			if( EntryObject )
			{
				EntryObject->PostLoad();
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	HuxleyDataTableFactoryXML (exe 0x110E61F0, HuxleyEd.cpp:1203): imports a HuxleyDataTable from an XML file
	(format "XML;Huxley DataTable"), the counterpart of HuxObjectExporterXML.
-----------------------------------------------------------------------------*/

class UHuxleyDataTableFactoryXML : public UFactory
{
	DECLARE_CLASS(UHuxleyDataTableFactoryXML,UFactory,0,HuxleyEd)

	/** exe 0x110DE900 */
	void InitializeIntrinsicPropertyValues();
	/** vtable slot 71 (0x110E7C10) */
	virtual UObject* FactoryCreateBinary( UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, const TCHAR* Type, const BYTE*& Buffer, const BYTE* BufferEnd, FFeedbackContext* Warn );
};

void UHuxleyDataTableFactoryXML::InitializeIntrinsicPropertyValues()
{
	SupportedClass = Port3240_SC_HuxleyDataTable();
	new(Formats) FString( TEXT("XML;Huxley DataTable") );
	// bCreateNew = FALSE, bEditAfterNew = FALSE, bEditorImport = TRUE, bText = FALSE (the exe does flags = (flags & ~9) | 4)
	bCreateNew = FALSE;
	bText = FALSE;
	bEditorImport = TRUE;
}

UObject* UHuxleyDataTableFactoryXML::FactoryCreateBinary( UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, const TCHAR* Type, const BYTE*& Buffer, const BYTE* BufferEnd, FFeedbackContext* Warn )
{
	UClass* TableClass = Port3240_SC_HuxleyDataTable();
	check( TableClass );

	UObject* Table = UObject::StaticFindObject( TableClass, InParent, *InName.ToString(), FALSE );
	if( Table )
	{
		// an existing table is loaded completely first, so that the XML only overwrites the values it contains
		if( !appMsgf( AMT_YesNo, TEXT("This may overwrite values into %s.%s. proceed anyway?"), *InParent->GetPathName(), *InName.ToString() ) )
		{
			return NULL;
		}
		UFunction* LoadAllEntries = Table->FindFunctionChecked( FName(TEXT("LoadAllEntries")) );	// HuxleyDataTable::LoadAllEntries, exe vtable slot 70 (0x1117E440)
		Table->ProcessEvent( LoadAllEntries, NULL );
	}
	else
	{
		Table = ConstructObject<UObject>( InClass, InParent, InName, Flags );
		if( !Table || !Table->IsA( TableClass ) )
		{
			return NULL;
		}
	}

	// ---- exe 0x110E7D72-0x110E8066: parse the buffer with Xerces-C 2.7 and import the DOM into the table ----
	FHuxXerces Xerces;
	if( !Xerces.Load() )
	{
		Warn->Logf( TEXT("HuxleyDataTableFactoryXML: xerces-c_2_7.dll could not be loaded") );
		return NULL;
	}
	// PORT3240: retail 0x110E80AC: an exception out of XMLPlatformUtils::Initialize is logged ("Error during Xerces-c Initialization : %s",
	// the XMLException message) and the import returns NULL. The XMLException type is not available here (the DLL is bound at run time),
	// so the message text cannot be read and is left empty.
	try
	{
		Xerces.Initialize( Xerces.DefaultLocale, NULL, NULL, NULL, false );
	}
	catch( ... )
	{
		Warn->Logf( TEXT("Error during Xerces-c Initialization : %s"), TEXT("") );
		return NULL;
	}

	void* Parser = Xerces.XMemoryNew( 0x74 );
	Xerces.ParserCtor( Parser, NULL, Xerces.MemoryManager, NULL );

	// MemBufInputSource (40 bytes in the exe) named "HuxleyXML" over the file buffer, not adopting it
	BYTE InputSource[64];
	Xerces.InputSourceCtor( InputSource, Buffer, (UINT)(BufferEnd - Buffer), TEXT("HuxleyXML"), false, Xerces.MemoryManager );
	// PORT3240: retail 0x110E8087: an exception out of AbstractDOMParser::parse logs "Failed in parsing XML" and returns NULL
	// (the input source is destroyed by unwinding; the parser is left as it is, like the exe)
	try
	{
		Xerces.Parse( Parser, InputSource );
	}
	catch( ... )
	{
		Warn->Logf( TEXT("Failed in parsing XML") );
		return NULL;
	}
	Xerces.InputSourceDtor( InputSource );

	void* Document = Xerces.GetDocument( Parser );
	HuxDOMNode Root = Document ? HuxDOMGetDocumentElement( Document ) : NULL;
	if( !Root )
	{
		// the exe leaves the parser and the Xerces platform as they are here
		Warn->Logf( TEXT("XML contains no data") );
		return NULL;
	}

	// the importer knows the aliases of HuxleyDataTable.TypeAlias (the default object's array)
	FHuxXMLDataTableImport Import;
	Import.RegisterTypeAliases( TableClass );
	UObject* TablePtr = Table;
	Import.ImportObject( Table, (BYTE*)&TablePtr, NULL, Table->GetClass(), Root );

	// HuxleyDataTable.Processor.ProcessTable( Table )
	UObjectProperty* ProcessorProperty = FindField<UObjectProperty>( TableClass, TEXT("Processor") );
	check( ProcessorProperty );
	UObject* Processor = *(UObject**)((BYTE*)Table + ProcessorProperty->Offset);
	if( Processor )
	{
		UObject* ProcessTableParms = Table;
		Processor->ProcessEvent( Processor->FindFunctionChecked( FName(TEXT("ProcessTable")) ), &ProcessTableParms );
	}

	// scalar deleting destructor of the parser (virtual slot 0), then the platform is shut down
	typedef void (__thiscall *DeleteFn)( void*, UINT );
	((DeleteFn)(*(void***)Parser)[0])( Parser, 1 );
	Xerces.Terminate();
	return Table;
}

/*-----------------------------------------------------------------------------
	HuxleyMapMusicInfoFactoryNew (exe 0x110E65B0, HuxleyEd.cpp:108)
-----------------------------------------------------------------------------*/

class UHuxleyMapMusicInfoFactoryNew : public UFactory
{
	DECLARE_CLASS(UHuxleyMapMusicInfoFactoryNew,UFactory,0,HuxleyEd)

	/** exe +120: the class is 124 bytes (UClass ctor arg at 0x110E65B0). Verified: the exe's constructor 0x110E64E0 only runs UFactory's constructor and sets the vftable, and neither the
	intrinsic initializer 0x110DA550 nor FactoryCreateNew 0x110DA590 touches +120 - an unreferenced source member, kept for the layout. */
	INT UnusedField;

	/** exe 0x110DE350: only hides the Object category. */
	void StaticConstructor();
	/** exe 0x110DA550 */
	void InitializeIntrinsicPropertyValues();
	/** vtable slot 72 (0x110DA590) */
	virtual UObject* FactoryCreateNew( UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn );
};

void UHuxleyMapMusicInfoFactoryNew::StaticConstructor()
{
	new(GetClass()->HideCategories) FName(NAME_Object);
}

void UHuxleyMapMusicInfoFactoryNew::InitializeIntrinsicPropertyValues()
{
	SupportedClass = Port3240_SC_HuxleyMapMusicInfo();
	bCreateNew = TRUE;
	bEditAfterNew = TRUE;
	Description = TEXT("Huxley Map Music");
}

UObject* UHuxleyMapMusicInfoFactoryNew::FactoryCreateNew( UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn )
{
	return ConstructObject<UObject>( InClass, InParent, InName, Flags );
}

/*-----------------------------------------------------------------------------
	HuxleySequenceFactoryNew (exe 0x110E6AE0, HuxleyEd.cpp:1732): "New Kismet Sequence"
-----------------------------------------------------------------------------*/

class UHuxleySequenceFactoryNew : public UFactory
{
	DECLARE_CLASS(UHuxleySequenceFactoryNew,UFactory,0,HuxleyEd)

	/** exe 0x110DF0F0: only hides the Object category. */
	void StaticConstructor();
	/** exe 0x110DB040 */
	void InitializeIntrinsicPropertyValues();
	/** vtable slot 72 (0x110DD0F0) */
	virtual UObject* FactoryCreateNew( UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn );
};

void UHuxleySequenceFactoryNew::StaticConstructor()
{
	new(GetClass()->HideCategories) FName(TEXT("Object"));
}

void UHuxleySequenceFactoryNew::InitializeIntrinsicPropertyValues()
{
	SupportedClass = USequence::StaticClass();
	bCreateNew = TRUE;
	Description = TEXT("Kismet Sequence");
}

UObject* UHuxleySequenceFactoryNew::FactoryCreateNew( UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn )
{
	return Cast<USequence>( ConstructObject<UObject>( InClass, InParent, InName, Flags ) );
}

/*-----------------------------------------------------------------------------
	HuxObjectExporterXML (exe 0x110E68E0, HuxleyEd.cpp:1319): exports a HuxleyDataTable as XML ("XML", "Unreal object XML").
-----------------------------------------------------------------------------*/

class UHuxObjectExporterXML : public UExporter
{
	DECLARE_CLASS(UHuxObjectExporterXML,UExporter,0,HuxleyEd)

	/** exe 0x110DE980 */
	void InitializeIntrinsicPropertyValues();
	/** vtable slot 69 (0x110E2CE0) */
	virtual UBOOL ExportText( const FExportObjectInnerContext* Context, UObject* Object, const TCHAR* Type, FOutputDevice& Ar, FFeedbackContext* Warn, DWORD PortFlags=0 );
};

void UHuxObjectExporterXML::InitializeIntrinsicPropertyValues()
{
	SupportedClass = UObject::StaticClass();
	bText = TRUE;
	new(FormatExtension) FString( TEXT("XML") );
	new(FormatDescription) FString( TEXT("Unreal object XML") );
}

/**
 * The XML form of one property value (exe 0x110E1640). Appends "<indent> <Name [index='i'] [name=.. class=..]>" + the value
 * (nested tags for edit-inline objects, arrays and structs, text for everything else) + "<indent> </Name>\r\n" to Out.
 *
 * @param Property			the property
 * @param Index				static array index (or the array element index when Property is an array's inner property)
 * @param Out				receives the text
 * @param Data				address of the object / struct / array data holding the property
 * @param Diff				the same address in the object the values are compared with, or NULL
 * @param Parent			object passed on to ExportTextItem
 * @param PortFlags			export flags
 * @param Indent			number of spaces
 * @param bArrayElement		TRUE for the element of an array: the tag always carries index=
 * @param bAlwaysExport		TRUE to skip the "identical to Diff" test
 * @return					FALSE when the value is not exported
 */
static UBOOL HuxExportXMLProperty( UProperty* Property, INT Index, FString& Out, BYTE* Data, BYTE* Diff, UObject* Parent, DWORD PortFlags, INT Indent, UBOOL bArrayElement, UBOOL bAlwaysExport )
{
	const INT ElementOffset = Index * Property->ElementSize + Property->Offset;
	BYTE* Value = Data + ElementOffset;
	BYTE* DiffValue = Diff ? Diff + ElementOffset : NULL;

	FString Attributes;
	FString Body;

	// uneditable properties are only exported when they differ from the comparison object
	if( !bAlwaysExport && Data != Diff && !(Property->PropertyFlags & CPF_Edit) )
	{
		if( Property->Identical( Value, DiffValue, PortFlags ) )
		{
			return FALSE;
		}
	}

	FString Name = Property->GetName();
	UArrayProperty* ArrayProperty = Cast<UArrayProperty>( Property );
	UObjectProperty* ObjectProperty = Cast<UObjectProperty>( Property, CLASS_IsAUObjectProperty );

	if( Property->ArrayDim > 1 || bArrayElement )
	{
		Attributes += *FString::Printf( TEXT("index='%i' "), Index );
	}

	if( ObjectProperty && (ObjectProperty->PropertyFlags & CPF_EditInline) )
	{
		// an edit-inline object is written out with all its properties
		UObject* Object = *(UObject**)Value;
		if( !Object )
		{
			return FALSE;
		}
		Attributes += *HuxXMLObjectAttributes( Object );
		Body += TEXT("\r\n");
		for( UProperty* Member = Object->GetClass()->PropertyLink; Member; Member = Member->PropertyLinkNext )
		{
			if( Member->Port( 0 ) && !( Member->GetFName() == NAME_Name ) )
			{
				for( INT MemberIndex = 0; MemberIndex < Member->ArrayDim; MemberIndex++ )
				{
					FString MemberText;
					if( HuxExportXMLProperty( Member, MemberIndex, MemberText, (BYTE*)Object, (BYTE*)Object->GetClass()->GetDefaultObject(), Parent, PortFlags | PPF_Delimited, Indent + 1, FALSE, FALSE ) )
					{
						Body += *MemberText;
					}
				}
			}
		}
	}
	else if( ArrayProperty )
	{
		FArray* Array = (FArray*)Value;
		FArray* DiffArray = (FArray*)DiffValue;
		Body += TEXT("\r\n");
		for( INT ElementIndex = 0; ElementIndex < Array->Num(); ElementIndex++ )
		{
			// PORT3240 note: the exe advances the diff pointer by the ARRAY property's ElementSize (12), not the inner one's, and
			// compares ElementIndex with <= against the diff array's Num; both reproduced as in the exe.
			BYTE* DiffElement = NULL;
			if( DiffArray && DiffArray->Num() >= ElementIndex )
			{
				DiffElement = (BYTE*)DiffArray->GetData() + ElementIndex * Property->ElementSize;
			}
			FString ElementText;
			if( HuxExportXMLProperty( ArrayProperty->Inner, ElementIndex, ElementText, (BYTE*)Array->GetData(), DiffElement, Parent, PortFlags | PPF_Delimited, Indent + 1, TRUE, TRUE ) )
			{
				Body += *ElementText;
			}
		}
	}
	else if( Cast<UStructProperty>( Property, CLASS_IsAUStructProperty ) )
	{
		UStructProperty* StructProperty = (UStructProperty*)Property;
		Body += TEXT("\r\n");
		for( UProperty* Member = StructProperty->Struct->PropertyLink; Member; Member = Member->PropertyLinkNext )
		{
			if( Member->Port( 0 ) )
			{
				for( INT MemberIndex = 0; MemberIndex < Member->ArrayDim; MemberIndex++ )
				{
					FString MemberText;
					if( HuxExportXMLProperty( Member, MemberIndex, MemberText, Value, DiffValue, Parent, PortFlags | PPF_Delimited, Indent + 1, FALSE, FALSE ) )
					{
						Body += *MemberText;
					}
				}
			}
		}
	}
	else
	{
		FString ValueText;
		Property->ExportTextItem( ValueText, Value, DiffValue, Parent, PortFlags );
		Body += *FString::Printf( TEXT("%s"), *ValueText );
	}

	Out += *FString::Printf( TEXT("%s <%s %s>"), appSpc(Indent), *Name, *Attributes );
	Out += *Body;
	Out += *FString::Printf( TEXT("%s </%s>\r\n"), appSpc(Indent), *Name );
	return TRUE;
}

/**
 * XML counterpart of UObject::ExportProperties (exe 0x110E1F20, __thiscall on ObjectClass): same parameters, but every property is
 * written as a tag by HuxExportXMLProperty, arrays as a <Name> ... </Name> block of element tags, and exported sub-objects in
 * the "XML" format.
 */
static void HuxExportXMLProperties( const FExportObjectInnerContext* Context, FOutputDevice& Out, UClass* ObjectClass, BYTE* Object, INT Indent, UClass* DiffClass, BYTE* Diff, UObject* Parent, DWORD PortFlags )
{
	check( ObjectClass != NULL );

	// class default objects are real UObjects now: a UClass parent stands for its default object
	if( Parent->GetClass() == UClass::StaticClass() )
	{
		Parent = ((UClass*)Parent)->GetDefaultObject( TRUE );
	}

	for( UProperty* Property = ObjectClass->PropertyLink; Property; Property = Property->PropertyLinkNext )
	{
		if( !Property->Port( 0 ) )
		{
			continue;
		}

		UArrayProperty* ArrayProperty = Cast<UArrayProperty>( Property );
		UBOOL bExportObject = (Property->PropertyFlags & CPF_ExportObject) && Cast<UObjectProperty>( Property, CLASS_IsAUObjectProperty );
		const DWORD ExportFlags = PortFlags | PPF_Delimited;

		if( !ArrayProperty )
		{
			for( INT PropertyArrayIndex = 0; PropertyArrayIndex < Property->ArrayDim; PropertyArrayIndex++ )
			{
				FString Text;
				BYTE* DiffBase = ( DiffClass && Property->Offset < DiffClass->GetPropertiesSize() ) ? Diff : NULL;
				if( HuxExportXMLProperty( Property, PropertyArrayIndex, Text, Object, DiffBase, Parent, ExportFlags, Indent + 1, FALSE, FALSE ) )
				{
					if( bExportObject )
					{
						UObject* Obj = *(UObject**)(Object + Property->Offset + PropertyArrayIndex * Property->ElementSize);
						if( Obj && !Obj->HasAnyFlags( RF_TagImp ) )
						{
							if( Property->GetClass() == UComponentProperty::StaticClass() )
							{
								if( Obj->GetOuter() == Parent )
								{
									// Don't export more than once.
									Obj->SetFlags( RF_TagImp );
									UExporter::ExportToOutputDevice( Context, Obj, NULL, Out, TEXT("XML"), Indent + 1, PortFlags, FALSE );
								}
								else
								{
									// the calling code wants to know this object was needed
									Obj->SetFlags( RF_TagExp );
								}
							}
							else
							{
								Obj->SetFlags( RF_TagImp );
								UExporter::ExportToOutputDevice( Context, Obj, NULL, Out, TEXT("XML"), Indent + 1, PortFlags, FALSE );
							}
						}
					}
					Out.Log( (EName)760, *Text );	// NAME_Log
				}
			}
		}
		else
		{
			Out.Logf( TEXT("%s <%s>\r\n"), appSpc(Indent), *Property->GetName() );

			UProperty* InnerProperty = ArrayProperty->Inner;
			bExportObject = (Property->PropertyFlags & CPF_ExportObject) && InnerProperty && Cast<UObjectProperty>( InnerProperty, CLASS_IsAUObjectProperty );

			for( INT PropertyArrayIndex = 0; PropertyArrayIndex < Property->ArrayDim; PropertyArrayIndex++ )
			{
				FArray* Array = (FArray*)(Object + Property->Offset + PropertyArrayIndex * Property->ElementSize);
				FArray* DiffArray = NULL;
				if( DiffClass && Property->Offset < DiffClass->GetPropertiesSize() )
				{
					DiffArray = (FArray*)(Diff + Property->Offset + PropertyArrayIndex * Property->ElementSize);
				}

				for( INT ElementIndex = 0; ElementIndex < Array->Num(); ElementIndex++ )
				{
					FString Text;
					BYTE* DiffData = ( DiffArray && ElementIndex < DiffArray->Num() ) ? (BYTE*)DiffArray->GetData() : NULL;
					if( HuxExportXMLProperty( InnerProperty, ElementIndex, Text, (BYTE*)Array->GetData(), DiffData, Parent, ExportFlags, Indent + 1, TRUE, FALSE ) )
					{
						if( bExportObject )
						{
							UObject* Obj = ((UObject**)Array->GetData())[ElementIndex];
							if( Obj && !Obj->HasAnyFlags( RF_TagImp ) )
							{
								if( InnerProperty->GetClass() == UComponentProperty::StaticClass() )
								{
									if( Obj->GetOuter() == Parent )
									{
										Obj->SetFlags( RF_TagImp );
										UExporter::ExportToOutputDevice( Context, Obj, NULL, Out, TEXT("XML"), Indent + 1, PortFlags, FALSE );
									}
									else
									{
										Obj->SetFlags( RF_TagExp );
									}
								}
								else
								{
									Obj->SetFlags( RF_TagImp );
									UExporter::ExportToOutputDevice( Context, Obj, NULL, Out, TEXT("XML"), Indent + 1, PortFlags, FALSE );
								}
							}
						}
						Out.Log( (EName)760, *Text );	// NAME_Log
					}
				}
			}

			Out.Logf( TEXT("%s </%s>\r\n"), appSpc(Indent), *Property->GetName() );
		}
	}
}

UBOOL UHuxObjectExporterXML::ExportText( const FExportObjectInnerContext* Context, UObject* Object, const TCHAR* Type, FOutputDevice& Ar, FFeedbackContext* Warn, DWORD PortFlags )
{
	// the table's entries are loaded before they are written (HuxleyDataTable::LoadAllEntries, exe vtable slot 70)
	UFunction* LoadAllEntries = Object->FindFunctionChecked( FName(TEXT("LoadAllEntries")) );
	Object->ProcessEvent( LoadAllEntries, NULL );

	Ar.Logf( TEXT("%s <Object %s>\r\n"), appSpc(TextIndent), *HuxXMLObjectAttributes( Object ) );
	HuxExportXMLProperties( Context, Ar, Object->GetClass(), (BYTE*)Object, TextIndent + 3, Object->GetArchetype()->GetClass(), (BYTE*)Object->GetArchetype(), Object, PortFlags & ~8 );
	Ar.Logf( TEXT("%s </Object>\r\n"), appSpc(TextIndent) );
	return TRUE;
}

/*-----------------------------------------------------------------------------
	Property input proxies of the HuxleyDataTable editor.

	The Huxley buttons use wx ids that the property window hands to ButtonClick as the button (the stock buttons arrive as
	ePropButton values 0..10).
	The ids are defined in ResourceIDs.h; WxPropertyWindow_Base's event table (Properties.cpp) routes them to OnPropItemButton,
	which passes the id on to ButtonClick like the exe does.
-----------------------------------------------------------------------------*/


/*-----------------------------------------------------------------------------
	HuxPropertyInputArrayItem (exe 0x110E5670, HuxleyEd.cpp:310): array element input with extra buttons to move the element.
-----------------------------------------------------------------------------*/

class UHuxPropertyInputArrayItem : public UPropertyInputArrayItem
{
	DECLARE_CLASS(UHuxPropertyInputArrayItem,UPropertyInputArrayItem,0,HuxleyEd)

	/** vtable slot 71 (0x110E07D0): the stock buttons plus the three move buttons. */
	virtual void CreateControls( WxPropertyWindow_Base* InItem, UClass* InBaseClass, const wxRect& InRC, const TCHAR* InValue );
	/** vtable slot 79 (0x110DE5C0) */
	virtual void ButtonClick( WxPropertyWindow_Base* InItem, ePropButton InButton );

private:
	void AddMoveButton( WxPropertyWindow_Base* InItem, const wxRect& InRC, INT ID, const wxBitmap& Bitmap, const TCHAR* ToolTipKey );
};

void UHuxPropertyInputArrayItem::AddMoveButton( WxPropertyWindow_Base* InItem, const wxRect& InRC, INT ID, const wxBitmap& Bitmap, const TCHAR* ToolTipKey )
{
	wxBitmapButton* Button = new wxBitmapButton( InItem, ID, Bitmap );
	Button->SetToolTip( *LocalizeUnrealEd( ToolTipKey ) );
	Buttons.AddItem( Button );

	// Notify the parent.
	ParentResized( InItem, InRC );
}

void UHuxPropertyInputArrayItem::CreateControls( WxPropertyWindow_Base* InItem, UClass* InBaseClass, const wxRect& InRC, const TCHAR* InValue )
{
	// 0x1146EA10: the proxy's button creation
	UPropertyInputProxy::CreateControls( InItem, InBaseClass, InRC, InValue );

	// the large arrows are loaded the first time (exe statics 0x123EE02C / 0x123EDFC8)
	static WxMaskedBitmap UpArrowLarge;
	static WxMaskedBitmap MoveArrowLarge;
	static UBOOL bBitmapsLoaded = FALSE;
	if( !bBitmapsLoaded )
	{
		UpArrowLarge.Load( TEXT("UpArrowLarge") );
		MoveArrowLarge.Load( TEXT("MoveArrowLarge") );
		bBitmapsLoaded = TRUE;
	}

	if( GUnrealEd )
	{
		AddMoveButton( InItem, InRC, HUXPROP_ID_MOVE_DOWN_ITEM, GPropertyWindowManager->ArrowDownB, TEXT("MoveDownItem") );
		AddMoveButton( InItem, InRC, HUXPROP_ID_MOVE_UP_ITEM, UpArrowLarge, TEXT("MoveUpItem") );
		AddMoveButton( InItem, InRC, HUXPROP_ID_MOVE_ITEM, MoveArrowLarge, TEXT("MoveItem") );
	}
}

void UHuxPropertyInputArrayItem::ButtonClick( WxPropertyWindow_Base* InItem, ePropButton InButton )
{
	// the stock buttons (insert, delete, duplicate) are handled by the parent classes
	UPropertyInputArrayItem::ButtonClick( InItem, InButton );

	INT NewIndex;
	if( (INT)InButton == HUXPROP_ID_MOVE_ITEM )
	{
		// ask for the new index of the element
		WxDlgGenericStringEntry Dialog;
		const FString CurrentIndex = FString::Printf( TEXT("%i"), InItem->ArrayIndex );
		if( Dialog.ShowModal( TEXT("NewValue"), TEXT("NewValue"), *CurrentIndex ) != wxID_OK )
		{
			return;
		}
		long Entered = 0;
		if( !wxString( *Dialog.GetEnteredString() ).ToLong( &Entered, 10 ) )
		{
			return;
		}
		NewIndex = (INT)Entered;
	}
	else if( (INT)InButton == HUXPROP_ID_MOVE_UP_ITEM )
	{
		NewIndex = InItem->ArrayIndex - 1;
	}
	else if( (INT)InButton == HUXPROP_ID_MOVE_DOWN_ITEM )
	{
		NewIndex = InItem->ArrayIndex + 1;
	}
	else
	{
		return;
	}

	// move the element inside the array of the parent item
	TArray<BYTE*> Addresses;
	WxPropertyWindow_Base* ParentItem = InItem->ParentItem;
	if( ParentItem->GetReadAddress( ParentItem, ParentItem->bSingleSelectOnly, Addresses, TRUE, FALSE, FALSE ) && Addresses.Num() > 0 && Addresses(0) )
	{
		FArray* Array = (FArray*)Addresses(0);
		const INT OldIndex = InItem->ArrayIndex;
		if( OldIndex >= 0 && NewIndex != OldIndex && NewIndex >= 0 && NewIndex < Array->Num() )
		{
			// 0x1143D130 / 0x1143D150: NotifyPreChange / NotifyPostChange of the parent item, called with (NULL, NULL) around the move
			ParentItem->NotifyPreChange( NULL, NULL );

			const INT ElementSize = InItem->Property->ElementSize * InItem->Property->ArrayDim;
			INT SourceIndex = OldIndex;
			INT InsertIndex = NewIndex;
			// make room, swap the element into the new slot (0x109CEF30 swaps the two slots bitwise; copying the element over the
			// still empty new slot gives the same array) and remove the old slot without destructing it
			if( InsertIndex >= SourceIndex )
			{
				InsertIndex++;
			}
			else
			{
				SourceIndex++;
			}
			Array->Insert( InsertIndex, 1, ElementSize, DEFAULT_ALIGNMENT );
			appMemcpy( (BYTE*)Array->GetData() + InsertIndex * ElementSize, (BYTE*)Array->GetData() + SourceIndex * ElementSize, ElementSize );
			Array->Remove( SourceIndex, 1, ElementSize, DEFAULT_ALIGNMENT );

			ParentItem->Collapse();
			ParentItem->Expand();
			ParentItem->NotifyPostChange( NULL, NULL );
		}
	}
}

/*-----------------------------------------------------------------------------
	HuxPropertyInputEditInline (exe 0x110E5770, HuxleyEd.cpp:449): the "new object" button of an edit-inline entry of a
	HuxleyDataTable lists the edit-inline-new classes derived from the table's EntryClass.
-----------------------------------------------------------------------------*/

class UHuxPropertyInputEditInline : public UPropertyInputEditInline
{
	DECLARE_CLASS(UHuxPropertyInputEditInline,UPropertyInputEditInline,0,HuxleyEd)

	/** vtable slot 79 (0x110E40B0) */
	virtual void ButtonClick( WxPropertyWindow_Base* InItem, ePropButton InButton );
};

void UHuxPropertyInputEditInline::ButtonClick( WxPropertyWindow_Base* InItem, ePropButton InButton )
{
	if( InButton != PB_NewObject )
	{
		UPropertyInputEditInline::ButtonClick( InItem, InButton );
		return;
	}

	// (exe 0x1128B3B0, called on the editor engine here: (re)loads the EditPackages so that classes added since are known)
	if( GEditor )
	{
		BeginLoad();
		for( INT PackageIndex = 0; PackageIndex < GEditor->EditPackages.Num(); PackageIndex++ )
		{
			if( !LoadPackage( NULL, *GEditor->EditPackages(PackageIndex), LOAD_NoWarn ) )
			{
				debugf( LocalizeSecure( LocalizeUnrealEd("Error_CantFindEditPackage"), *GEditor->EditPackages(PackageIndex) ) );
			}
		}
		EndLoad();
	}

	// the first edited object is the data table whose EntryClass restricts the classes
	typedef WxPropertyWindow_Objects::TObjectIterator TPropObjectIterator;
	WxPropertyWindow_Objects* ObjectNode = InItem->FindObjectItemParent();
	check( ObjectNode );
	UObject* DataTable = NULL;
	{
		TPropObjectIterator Itor( ObjectNode->ObjectIterator() );
		if( Itor )
		{
			DataTable = *Itor;
		}
	}
	UClass* DataTableClass = Port3240_SC_HuxleyDataTable();
	// PORT3240: retail has no check here (unchecked reflection/offset access)
	UObjectProperty* EntryClassProperty = FindField<UObjectProperty>( DataTableClass, TEXT("EntryClass") );
	check( EntryClassProperty );
	UClass* EntryClass = *(UClass**)((BYTE*)DataTable + EntryClassProperty->Offset);

	wxMenu Menu;

	// a popup menu of the edit-inline-new classes derived from EntryClass; InItem->OnEditInlineNewClass picks the class with ClassMap
	INT id = ID_PROP_CLASSBASE_START;
	InItem->ClassMap.Empty();
	for( TObjectIterator<UClass> It; It; ++It )
	{
		if( It->IsChildOf( EntryClass ) && (It->ClassFlags & CLASS_EditInlineNew) && !(It->ClassFlags & (CLASS_Hidden|CLASS_Abstract|CLASS_Deprecated)) )
		{
			InItem->ClassMap.Set( id, *It );
			Menu.Append( id, *It->GetName() );
			++id;
		}
	}

	FTrackPopupMenu tpm( InItem, &Menu );
	tpm.Show();
}

/*-----------------------------------------------------------------------------
	HuxPropertyInputClass (exe 0x110E5870, HuxleyEd.cpp:509): the combo box of a class property: UPropertyInputCombo::CreateControls
	of the 2007 engine, without the alternate enum display names and with its own class filter.
-----------------------------------------------------------------------------*/

class UHuxPropertyInputClass : public UPropertyInputCombo
{
	DECLARE_CLASS(UHuxPropertyInputClass,UPropertyInputCombo,0,HuxleyEd)

	/** vtable slot 71 (0x110E43F0) */
	virtual void CreateControls( WxPropertyWindow_Base* InItem, UClass* InBaseClass, const wxRect& InRC, const TCHAR* InValue );
};

void UHuxPropertyInputClass::CreateControls( WxPropertyWindow_Base* InItem, UClass* InBaseClass, const wxRect& InRC, const TCHAR* InValue )
{
	FString CurrentTextValue = InValue;

	UByteProperty* ByteProperty = Cast<UByteProperty>( InItem->Property );
	const long style = ByteProperty ? wxCB_READONLY : (wxCB_READONLY|wxCB_SORT);
	ComboBox = new WxComboBox( InItem, ID_PROPWINDOW_COMBOBOX, TEXT(""), wxDefaultPosition, wxDefaultSize, 0, NULL, style );

	if( ByteProperty )
	{
		// Names.Num() - 1, because the last item in an enum is the _MAX item
		for( INT i = 0; i < ByteProperty->Enum->NumEnums() - 1; i++ )
		{
			ComboBox->Append( *ByteProperty->Enum->GetEnum(i).ToString() );
		}
	}
	else if( InItem->Property->IsA( UNameProperty::StaticClass() ) && InItem->Property->GetFName() == NAME_InitialState )
	{
		TArray<FName> States;
		if( InBaseClass )
		{
			for( TFieldIterator<UState> StateIt( InBaseClass ) ; StateIt ; ++StateIt )
			{
				if( StateIt->StateFlags & STATE_Editable )
				{
					States.AddUniqueItem( StateIt->GetFName() );
				}
			}
		}

		ComboBox->Append( *FName(NAME_None).ToString() );
		for( INT i = 0 ; i < States.Num() ; i++ )
		{
			ComboBox->Append( *States(i).ToString() );
		}
	}
	else if( UClassProperty* ClassProp = Cast<UClassProperty>( InItem->Property ) )
	{
		ComboBox->Append( TEXT("None") );
		for( TObjectIterator<UClass> It; It; ++It )
		{
			if( It->IsChildOf( ClassProp->MetaClass ) && !(It->ClassFlags & (CLASS_Hidden|CLASS_HideDropDown|CLASS_Deprecated)) )
			{
				ComboBox->Append( *It->GetName() );
			}
		}
	}

	// A class value is written Class'Package.Name': the combo box lists the plain names.
	if( CurrentTextValue.Left( 6 ) == TEXT("Class'") )
	{
		CurrentTextValue = CurrentTextValue.Mid( 6, CurrentTextValue.Len()-7 );
		CurrentTextValue = CurrentTextValue.Right( CurrentTextValue.Len() - CurrentTextValue.InStr( ".", 1 ) - 1 );
	}

	INT Index = 0;
	TArray<BYTE*> Addresses;
	if( InItem->GetReadAddress( InItem, InItem->bSingleSelectOnly, Addresses, TRUE, FALSE, FALSE ) )
	{
		Index = ComboBox->FindString( *CurrentTextValue );
	}

	ComboBox->Select( Index >= 0 ? Index : 0 );

	// Create any buttons for the control (0x1146EA10).
	UPropertyInputProxy::CreateControls( InItem, InBaseClass, InRC, InValue );

	ParentResized( InItem, InRC );
}

/*-----------------------------------------------------------------------------
	Class registration and size checks.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(UGenericBrowserType_HuxleyAIEditor);
IMPLEMENT_CLASS(UGenericBrowserType_HuxleyDataTable);
IMPLEMENT_CLASS(UGenericBrowserType_HuxleyMapMusicInfo);
IMPLEMENT_CLASS(UGenericBrowserType_ObjectRedirector);
IMPLEMENT_CLASS(UHuxInterpTrackCaptionHelper);
IMPLEMENT_CLASS(UHuxleyAIEditorBindings);
IMPLEMENT_CLASS(UHuxleyAITemplateFactoryNew);
IMPLEMENT_CLASS(UHuxleyDataTableFactory);
IMPLEMENT_CLASS(UHuxleyDataTableFactoryXML);
IMPLEMENT_CLASS(UHuxleyEdEngine);
IMPLEMENT_CLASS(UHuxleyMapMusicInfoFactoryNew);
IMPLEMENT_CLASS(UHuxleySequenceFactoryNew);
IMPLEMENT_CLASS(UHuxObjectExporterXML);
IMPLEMENT_CLASS(UHuxPropertyInputArrayItem);
IMPLEMENT_CLASS(UHuxPropertyInputClass);
IMPLEMENT_CLASS(UHuxPropertyInputEditInline);
IMPLEMENT_CLASS(UInterpTrackStationHelper);

template<int Ours, int Exe> struct HuxEdSizeIs { static_assert(Ours == Exe, "HuxleyEd class size differs from the exe"); };
template struct HuxEdSizeIs<sizeof(UGenericBrowserType_HuxleyAIEditor), 96>;
template struct HuxEdSizeIs<sizeof(UGenericBrowserType_HuxleyDataTable), 96>;
template struct HuxEdSizeIs<sizeof(UGenericBrowserType_HuxleyMapMusicInfo), 96>;
template struct HuxEdSizeIs<sizeof(UGenericBrowserType_ObjectRedirector), 96>;
template struct HuxEdSizeIs<sizeof(UHuxInterpTrackCaptionHelper), 68>;
template struct HuxEdSizeIs<sizeof(UHuxleyAIEditorBindings), 80>;
template struct HuxEdSizeIs<sizeof(UHuxleyAITemplateFactoryNew), 120>;
template struct HuxEdSizeIs<sizeof(UHuxleyDataTableFactory), 124>;
template struct HuxEdSizeIs<sizeof(UHuxleyDataTableFactoryXML), 120>;
template struct HuxEdSizeIs<sizeof(UHuxleyEdEngine), 1460>;
template struct HuxEdSizeIs<sizeof(UHuxleyMapMusicInfoFactoryNew), 124>;
template struct HuxEdSizeIs<sizeof(UHuxleySequenceFactoryNew), 120>;
template struct HuxEdSizeIs<sizeof(UHuxObjectExporterXML), 108>;
template struct HuxEdSizeIs<sizeof(UHuxPropertyInputArrayItem), 84>;
template struct HuxEdSizeIs<sizeof(UHuxPropertyInputClass), 88>;
template struct HuxEdSizeIs<sizeof(UHuxPropertyInputEditInline), 84>;
template struct HuxEdSizeIs<sizeof(UInterpTrackStationHelper), 68>;

/**
 * HuxleyEd package registrants (exe 0x110E7780). The exe calls it twice from InitializeRegistrantsAndRegisterNames
 * (after Editor and last); it registers no native function lookups and HuxleyEd has no AutoGenerateNames. The 21 classes
 * are registered in the exe's order (the second half of the exe's function repeats the guarded calls and does nothing).
 */
void AutoInitializeRegistrantsHuxleyEd( INT& Lookup )
{
	// CheckLoc, ConvertINI, ConvertText, FixReference: recomp classes (huxleydevserver/recomp/Src/HuxleyCommandlet)
	RegisterHuxleyEdCommandletClasses();

	UGenericBrowserType_HuxleyAIEditor::StaticClass();
	UGenericBrowserType_HuxleyDataTable::StaticClass();
	UGenericBrowserType_HuxleyMapMusicInfo::StaticClass();
	UGenericBrowserType_ObjectRedirector::StaticClass();
	UHuxInterpTrackCaptionHelper::StaticClass();
	UHuxleyAIEditorBindings::StaticClass();
	UHuxleyAITemplateFactoryNew::StaticClass();
	UHuxleyDataTableFactory::StaticClass();
	UHuxleyDataTableFactoryXML::StaticClass();
	UHuxleyEdEngine::StaticClass();
	UHuxleyMapMusicInfoFactoryNew::StaticClass();
	UHuxleySequenceFactoryNew::StaticClass();
	UHuxObjectExporterXML::StaticClass();
	UHuxPropertyInputArrayItem::StaticClass();
	UHuxPropertyInputClass::StaticClass();
	UHuxPropertyInputEditInline::StaticClass();
	UInterpTrackStationHelper::StaticClass();
}

#endif	// GAMENAME == HUXLEYGAME
