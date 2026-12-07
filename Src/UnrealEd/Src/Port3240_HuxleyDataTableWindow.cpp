/*=============================================================================
	Port3240_HuxleyDataTableWindow.cpp: the data table editing parts of the HuxleyEd package, reconstructed from the
	Huxley 3240 executable (HuxleyMMOGame.exe, source file HuxleyEd.cpp):

	  - WxHuxDataTablePropertyWindow (HuxleyDataTableWindow.h): the floating property window of a HuxleyDataTable.
	  - the browser type overrides of UGenericBrowserType_HuxleyDataTable / _HuxleyMapMusicInfo / _ObjectRedirector
	    (vtable slot 69 = Init, slot 71 = ShowObjectEditor( UObject* )),
	  - WxCustomPropertyItem_LazyLoad (HuxleyDataTableWindow.h),
	  - UHuxleyEdEngine::Exec: the "ADDPICKUPLIGHTS" command.

	HuxleyGame classes are not visible to UnrealEd: they are found by name at run time and their fields reached through
	the property system, like in Port3240_HuxleyEd.cpp.
=============================================================================*/

#include "UnrealEd.h"
#include "../../HuxleyEd/Inc/HuxleyEDClasses.h"
#include "HuxleyEdMenu.h"
#include "HuxleyDataTableWindow.h"
#include "Port3240_HuxleyEdClasses.h"

#if GAMENAME == HUXLEYGAME

/*-----------------------------------------------------------------------------
	Helpers for the HuxleyGame classes.
-----------------------------------------------------------------------------*/


/** A bool property of a HuxleyGame object by name (the bitfields of UHuxleyDataTable). */
static UBOOL HuxDTGetBoolProperty( UObject* Object, const TCHAR* PropertyName )
{
	UBoolProperty* Property = FindField<UBoolProperty>( Object->GetClass(), PropertyName );
	check( Property );
	return ( *(BITFIELD*)((BYTE*)Object + Property->Offset) & Property->BitMask ) != 0;
}

/** An object valued property of a HuxleyGame object by name. */
static UObject* HuxDTGetObjectProperty( UObject* Object, const TCHAR* PropertyName )
{
	UObjectProperty* Property = FindField<UObjectProperty>( Object->GetClass(), PropertyName );
	check( Property );
	return *(UObject**)((BYTE*)Object + Property->Offset);
}

/** An int valued property of a HuxleyGame object by name. */
static INT HuxDTGetIntProperty( UObject* Object, const TCHAR* PropertyName )
{
	UIntProperty* Property = FindField<UIntProperty>( Object->GetClass(), PropertyName );
	check( Property );
	return *(INT*)((BYTE*)Object + Property->Offset);
}

/** Runs a script function without parameters (the exe's ProcessEvent through vtable slot 61 with FindFunctionChecked( HUXLEYGAME_<Name> )). */
static void HuxDTCallScriptFunction( UObject* Object, const TCHAR* FunctionName, void* Parms = NULL )
{
	Object->ProcessEvent( Object->FindFunctionChecked( FName( FunctionName ) ), Parms );
}

/**
 * CastChecked<UHuxleyDataTable>( Object ) of the exe (0x110DF590): NULL and other classes both fail with the Casts.h error
 * (the exe prints the object's full name and the class' name).
 */
static UObject* HuxDTCastCheckedToTable( UObject* Object )
{
	UClass* TableClass = Port3240_SC_HuxleyDataTable();
	if( !Object || !TableClass || !Object->IsA( TableClass ) )
	{
		appErrorf( TEXT("Cast of %s to %s failed"), Object ? *Object->GetFullName() : TEXT("NULL"), TableClass ? *TableClass->GetName() : TEXT("HuxleyDataTable") );
	}
	return Object;
}

/*-----------------------------------------------------------------------------
	WxHuxDataTablePropertyWindow (exe class info 0x11C76480, event table 0x11C764B0 / 0x11C764D0)
-----------------------------------------------------------------------------*/

IMPLEMENT_DYNAMIC_CLASS( WxHuxDataTablePropertyWindow, WxPropertyWindowFrame )

BEGIN_EVENT_TABLE( WxHuxDataTablePropertyWindow, WxPropertyWindowFrame )
	// PORT3240: retail 0x11C764D0: wxEventTableEntry( wxEVT_CLOSE_WINDOW, -1, -1, 0x110DA790 )
	EVT_CLOSE( WxHuxDataTablePropertyWindow::OnClose )
END_EVENT_TABLE()

void WxHuxDataTablePropertyWindow::OnClose( wxCloseEvent& In )
{
	// PORT3240: retail 0x110DA790. The members of the table are the exe's offsets 108 (bitfields), 96 (Processor) and 104 (CopyIndex).
	check( Table );

	// bForcedProperty: the table's script code forces its property values
	if( HuxDTGetBoolProperty( Table, TEXT("bForcedProperty") ) )
	{
		HuxDTCallScriptFunction( Table, TEXT("ForcedProperty") );
	}

	// Processor.ProcessTable( Table )
	UObject* Processor = HuxDTGetObjectProperty( Table, TEXT("Processor") );
	if( Processor )
	{
		struct { UObject* Table; } ProcessTableParms;
		ProcessTableParms.Table = Table;
		HuxDTCallScriptFunction( Processor, TEXT("ProcessTable"), &ProcessTableParms );
	}

	// AutoSortEnable: bit 1 of the exe's bitfield (the test is "(bits & 2) == 2")
	if( HuxDTGetBoolProperty( Table, TEXT("AutoSortEnable") ) )
	{
		HuxDTCallScriptFunction( Table, TEXT("SortByIndex") );
	}

	// HuxleyDataTable::CopyEntry( CopyIndex ), vtable slot 73 (the exe calls the virtual directly)
	const INT CopyIndex = HuxDTGetIntProperty( Table, TEXT("CopyIndex") );
	if( CopyIndex )
	{
		struct { INT Index; } CopyEntryParms;
		CopyEntryParms.Index = CopyIndex;
		HuxDTCallScriptFunction( Table, TEXT("CopyEntry"), &CopyEntryParms );
	}

	// the frame's own handling (0x11438950): destroy notification when closing is allowed, hide otherwise
	WxPropertyWindowFrame::OnClose( In );
}

/*-----------------------------------------------------------------------------
	UGenericBrowserType_HuxleyDataTable (exe vtable 0x11F19C4C)
-----------------------------------------------------------------------------*/

void UGenericBrowserType_HuxleyDataTable::Init()
{
	// PORT3240: retail 0x110E05D0: {HuxleyDataTable, FColor( -1 ), no flags / menu / type / callback} appended to SupportInfo
	UClass* TableClass = Port3240_SC_HuxleyDataTable();
	check( TableClass );
	SupportInfo.AddItem( FGenericBrowserTypeInfo( TableClass, FColor( 255, 255, 255, 255 ), NULL ) );
}

UBOOL UGenericBrowserType_HuxleyDataTable::ShowObjectEditor( UObject* InObject )
{
	// PORT3240: retail 0x110E0680
	UObject* Table = HuxDTCastCheckedToTable( InObject );

	// HuxleyDataTable::LoadAllEntries (vtable slot 70): the entries are objects loaded on demand and the editor shows all of them
	HuxDTCallScriptFunction( Table, TEXT("LoadAllEntries") );

	// a new window every time (the exe never reuses or deletes it): a property frame parented to the editor frame,
	// with the toolbar and the editor engine as notify hook (the same arguments as the generic property window)
	WxHuxDataTablePropertyWindow* Window = new WxHuxDataTablePropertyWindow;
	Window->Table = Table;
	Window->Create( GApp->EditorFrame, -1, TRUE, GUnrealEd );
	// the 5th argument 3 is wxSIZE_AUTO (wx 2.6.2 and 2.8 use the same default)
	Window->SetSize( 64, 64, 350, 600, wxSIZE_AUTO );
	// expand categories, sorted, show categories, no non-editable properties (0x11441E80 = WxPropertyWindow::SetObject)
	Window->SetObject( Table, TRUE, TRUE, TRUE, FALSE );
	Window->Show( TRUE );

	// 0x110E078C..0x110E07A8: PropertyWindow->SetCustomControlSupport( TRUE ), which also tells the root item (0x11438E30 recurses
	// through the child items)
	Window->EnableCustomControls();
	return TRUE;
}

/*-----------------------------------------------------------------------------
	UGenericBrowserType_HuxleyMapMusicInfo (exe vtable 0x11F19D9C)
-----------------------------------------------------------------------------*/

void UGenericBrowserType_HuxleyMapMusicInfo::Init()
{
	// PORT3240: retail 0x110E3170: {HuxleyMapMusicInfo, FColor 0xFFC88080 (200,128,128), no flags / menu / type / callback}
	UClass* MusicInfoClass = Port3240_SC_HuxleyMapMusicInfo();
	check( MusicInfoClass );
	SupportInfo.AddItem( FGenericBrowserTypeInfo( MusicInfoClass, FColor( 200, 128, 128, 255 ), NULL ) );
}

/*-----------------------------------------------------------------------------
	UGenericBrowserType_ObjectRedirector (exe vtable 0x11F19EEC)
-----------------------------------------------------------------------------*/

void UGenericBrowserType_ObjectRedirector::Init()
{
	// PORT3240: retail 0x110E0480: {Core.ObjectRedirector (dword_123D7738 = UObjectRedirector::StaticClass()), FColor( -1 ), no flags / menu / type / callback}
	SupportInfo.AddItem( FGenericBrowserTypeInfo( UObjectRedirector::StaticClass(), FColor( 255, 255, 255, 255 ), NULL ) );
}

UBOOL UGenericBrowserType_ObjectRedirector::ShowObjectEditor( UObject* InObject )
{
	// PORT3240: retail 0x110DA780: jmp [vtable + 0x124] (slot 73, ShowObjectProperties( UObject* )), the same code as the base class' 0x110E5180
	return ShowObjectProperties( InObject );
}

/*-----------------------------------------------------------------------------
	WxCustomPropertyItem_LazyLoad (exe class info 0x11C76550)
-----------------------------------------------------------------------------*/

IMPLEMENT_DYNAMIC_CLASS( WxCustomPropertyItem_LazyLoad, WxPropertyWindow_Item )

void WxCustomPropertyItem_LazyLoad::Create(	wxWindow* InParent,
											WxPropertyWindow_Base* InParentItem,
											WxPropertyWindow* InTopPropertyWindow,
											UProperty* InProperty,
											INT InPropertyOffset,
											INT InArrayIdx,
											UBOOL bInSupportsCustomControls )
{
	// PORT3240: retail 0x110DE830 (vtable slot 176; the base call is 0x11439FA0)
	WxPropertyWindow_Item::Create( InParent, InParentItem, InTopPropertyWindow, InProperty, InPropertyOffset, InArrayIdx, bInSupportsCustomControls );

	// GetReadAddress( this, FALSE, Addresses, FALSE, FALSE, FALSE ) (vtable slot 178): the addresses of the property in every
	// edited object
	TArray<BYTE*> Addresses;
	if( GetReadAddress( this, FALSE, Addresses, FALSE, FALSE, FALSE ) )
	{
		for( INT AddressIndex = 0 ; AddressIndex < Addresses.Num() ; AddressIndex++ )
		{
			// the exe reads the object the address points to and calls vtable slot 69 on it (HuxleyLazyLoadObject::LoadObject)
			UObject* LazyObject = Addresses(AddressIndex) ? *(UObject**)Addresses(AddressIndex) : NULL;
			if( LazyObject )
			{
				// LoadObject is a native script function of HuxleyLazyLoadObject (execLoadObject): the lookup replaces the direct virtual call
				UFunction* LoadObject = LazyObject->FindFunction( FName( TEXT("LoadObject") ) );
				if( LoadObject )
				{
					LazyObject->ProcessEvent( LoadObject, NULL );
				}
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyEdEngine::Exec (exe 0x110E3220)
-----------------------------------------------------------------------------*/

UBOOL UHuxleyEdEngine::Exec( const TCHAR* Cmd, FOutputDevice& Ar )
{
	// PORT3240: retail 0x110E3220 (the FExec secondary vtable of the engine, slot 0)
	const TCHAR* Str = Cmd;
	if( !ParseCommand( &Str, TEXT("ADDPICKUPLIGHTS") ) )
	{
		// 0x114907C0: UUnrealEdEngine::Exec
		return UUnrealEdEngine::Exec( Cmd, Ar );
	}

	// ADDPICKUPLIGHTS: rebuilds the lights of the pickup factories of the level. Every HuxleyPickupLight is deleted, then the
	// ammo chargers (HuxleyWeaponAmmoChargerBase) and the power pickups (HuxleyPowerPickupFactoryBase) get a new light actor.
	UClass* PickupLightClass = Port3240_SC_HuxleyPickupLight();
	UClass* PickupFactoryClass = Port3240_SC_HuxleyPickupFactory();
	UClass* AmmoChargerBaseClass = Port3240_SC_HuxleyWeaponAmmoChargerBase();
	UClass* PowerPickupBaseClass = Port3240_SC_HuxleyPowerPickupFactoryBase();
	UClass* AmmoChargerLightClass = Port3240_SC_HuxleyAmmoChargerLight();
	UClass* HDamageLightClass = Port3240_SC_HuxleyHDamageLight();

	UBOOL bModified = FALSE;
	TArray<AActor*> PickupFactories;

	// 0x10AD0490 / 0x10AD0650: FActorIterator over GWorld
	for( FActorIterator It; It; ++It )
	{
		AActor* Actor = *It;
		if( Actor->IsA( PickupLightClass ) )
		{
			// 0x10B78E40: UWorld::EditorDestroyActor( Actor, TRUE )
			GWorld->EditorDestroyActor( Actor, TRUE );
			bModified = TRUE;
		}
		else if( Actor->IsA( PickupFactoryClass ) )
		{
			PickupFactories.AddItem( Actor );
		}
	}

	for( INT FactoryIndex = 0 ; FactoryIndex < PickupFactories.Num() ; FactoryIndex++ )
	{
		AActor* Factory = PickupFactories( FactoryIndex );
		FVector LightLocation = Factory->Location;

		UClass* LightClass = NULL;
		if( Factory->IsA( AmmoChargerBaseClass ) )
		{
			// the charger's light hangs 32 units below the factory
			LightLocation.Z -= 32.f;
			LightClass = AmmoChargerLightClass;
		}
		else if( Factory->IsA( PowerPickupBaseClass ) )
		{
			LightClass = HDamageLightClass;
		}

		if( LightClass )
		{
			// 0x10B7C8E0: UWorld::SpawnActor( Class, NAME_None, Location, FRotator(0,0,0) ) with no template, owner or flags
			AActor* Light = GWorld->SpawnActor( LightClass, NAME_None, LightLocation, FRotator( 0, 0, 0 ) );
			// like a newly placed actor: 0x10BC1C50 (AActor::InvalidateLightingCache), PostEditMove( TRUE ) (vtable slot 94),
			// 0x109A81B0 (MarkPackageDirty( TRUE ))
			Light->InvalidateLightingCache();
			Light->PostEditMove( TRUE );
			Light->MarkPackageDirty( TRUE );
			bModified = TRUE;
		}
	}

	if( bModified )
	{
		// vtable slot 109 of the editor engine (RedrawLevelEditingViewports), then GCallbackEvent->Send( 5 ) and Send( 13 )
		RedrawLevelEditingViewports( TRUE );
		GCallbackEvent->Send( CALLBACK_LevelDirtied );
		GCallbackEvent->Send( CALLBACK_RefreshEditor_LevelBrowser );
	}
	return TRUE;
}

#endif	// GAMENAME == HUXLEYGAME
