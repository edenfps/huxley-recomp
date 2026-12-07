/*=============================================================================
	Port3240_HuxleyInterpEd.cpp: Huxley's customised Matinee editor (HuxleyEd package source file of HuxWxInterpEd,
	exe 0x110DA8B0..0x110DCF50 plus the key command handlers 0x110DEDC0 / 0x110DEEE0 / 0x110E3010), reconstructed from the
	Huxley 3240 executable (HuxleyMMOGame.exe). Not part of the 2007 reference. See HuxleyInterpEd.h.

	The exe's Matinee editor differs from the stock one only here:
	  - the HuxleyEd editor engine creates HuxWxInterpEd instead of WxInterpEd (CreateInterpEditor),
	  - the popup of a selected key is HuxWxMBInterpEdKeyMenu: the stock items plus "Set Caption" / "Set Duration" when a
	    selected key belongs to a HuxleyGame.InterpTrackCaption and "Set StationName" / "Backward Run" when one belongs to a
	    HuxleyGame.InterpTrackStation,
	  - the handlers of those four items (event table of HuxWxInterpEd).
	The tracks' key structs (CaptionTrackKey 32 bytes, StationTrackKey 36 bytes) live in HuxleyGame, whose headers are not
	part of this module: the layouts are mirrored below and the key arrays found through the property system.

	PORT3240 notes (retail behaviours kept on purpose):
	  - the handlers run no transaction and do not redraw the viewport;
	  - OnUpdateBackwardRun does not check that a key is selected (the exe reads SelectedKeys(0) unchecked);
	  - a missing HuxleyGame class would make every track match (the exe's Cast with a NULL class returns its argument).
=============================================================================*/

#include "UnrealEd.h"
#include "EngineSequenceClasses.h"
#include "EngineInterpolationClasses.h"
#include "Properties.h"
#include "PropertyUtils.h"
#include "Dialogs.h"
#include "HuxleyEdMenu.h"
#include "HuxleyInterpEd.h"
#include "Port3240_HuxleyEdClasses.h"

#if GAMENAME == HUXLEYGAME

/*-----------------------------------------------------------------------------
	HuxleyGame track classes and key layouts.
-----------------------------------------------------------------------------*/

/** HuxleyGame's CaptionTrackKey (32 bytes, InterpTrackCaption.Texts). */
struct FHuxInterpEdCaptionKey
{
	FLOAT Time;
	FLOAT Duration;
	FString Text;
	FString LocalizedText;
};

/** HuxleyGame's StationTrackKey (36 bytes, InterpTrackStation.Stations). */
struct FHuxInterpEdStationKey
{
	FLOAT Time;
	FLOAT Duration;
	FString Text;
	DWORD bBackwardRun;
	FString LocalizedText;
};


/** Exe 0x110DB6A0-style Cast<> check of a track (0x110DB7D0 for the caption track, 0x110DB830 for the station track): NULL track -> FALSE, NULL class -> TRUE. */
static UBOOL HuxInterpTrackIsA( UInterpTrack* Track, UClass* TrackClass )
{
	if( !Track )
	{
		return FALSE;
	}
	return TrackClass ? Track->IsA( TrackClass ) : TRUE;
}

/** The track the selected key belongs to (the exe indexes InterpTracks unchecked). */
static UInterpTrack* HuxInterpGetKeyTrack( const FInterpEdSelKey& SelKey )
{
	return SelKey.Group->InterpTracks( SelKey.TrackIndex );
}

/** The caption key of a selected key, NULL when the key's track is not a caption track (exe 0x110DB7D0 then 36 + 32 * KeyIndex into the array at track + 96). */
static FHuxInterpEdCaptionKey* HuxInterpGetCaptionKey( const FInterpEdSelKey& SelKey )
{
	UInterpTrack* Track = HuxInterpGetKeyTrack( SelKey );
	if( !HuxInterpTrackIsA( Track, Port3240_SC_InterpTrackCaption() ) )
	{
		return NULL;
	}
	UArrayProperty* TextsProperty = FindField<UArrayProperty>( Track->GetClass(), TEXT("Texts") );
	// PORT3240: retail has no check here (unchecked reflection/offset access)
	FArray* Texts = (FArray*)((BYTE*)Track + TextsProperty->Offset);
	return (FHuxInterpEdCaptionKey*)((BYTE*)Texts->GetData() + SelKey.KeyIndex * sizeof(FHuxInterpEdCaptionKey));
}

/** The station key of a selected key, NULL when the key's track is not a station track (exe 0x110DB830, array at track + 96, 36 byte elements). */
static FHuxInterpEdStationKey* HuxInterpGetStationKey( const FInterpEdSelKey& SelKey )
{
	UInterpTrack* Track = HuxInterpGetKeyTrack( SelKey );
	if( !HuxInterpTrackIsA( Track, Port3240_SC_InterpTrackStation() ) )
	{
		return NULL;
	}
	UArrayProperty* StationsProperty = FindField<UArrayProperty>( Track->GetClass(), TEXT("Stations") );
	// PORT3240: retail has no check here (unchecked reflection/offset access)
	FArray* Stations = (FArray*)((BYTE*)Track + StationsProperty->Offset);
	return (FHuxInterpEdStationKey*)((BYTE*)Stations->GetData() + SelKey.KeyIndex * sizeof(FHuxInterpEdStationKey));
}

/*-----------------------------------------------------------------------------
	UHuxleyEdEngine::CreateInterpEditor (exe 0x110DAE10, vtable slot 215; the base is 0x114910C0).
-----------------------------------------------------------------------------*/

WxInterpEd* UHuxleyEdEngine::CreateInterpEditor( wxWindow* InParent, wxWindowID InID, class USeqAct_Interp* InInterp )
{
	// PORT3240: retail 0x110DAE10 allocates 572 bytes and runs 0x110DAD90 (a failed allocation returns NULL).
	return new HuxWxInterpEd( InParent, InID, InInterp );
}

/*-----------------------------------------------------------------------------
	HuxwxBitmapButton (exe vtable 0x11F174FC).
-----------------------------------------------------------------------------*/

// PORT3240: retail 0x110DA8B0. wx 2.6 -> 2.8: the exe's wxBitmapButton constructor takes the same (parent, id, bitmap, pos, size, style, validator, name).
HuxwxBitmapButton::HuxwxBitmapButton( UPropertyInputProxy* InProxy, WxPropertyWindow_Base* InItem, wxWindowID InID, const wxBitmap& InBitmap,
	const wxPoint& InPos, const wxSize& InSize, long InStyle, const wxValidator& InValidator, const wxString& InName )
	: wxBitmapButton( InItem, InID, InBitmap, InPos, InSize, InStyle, InValidator, InName )
{
	ButtonID = InID;
	Proxy = InProxy;
	Item = InItem;
}

// PORT3240: retail 0x110DA910. wx 2.6 -> 2.8: wxButton::MSWCommand keeps its (param, id) signature and still sends the wxEVT_COMMAND_BUTTON_CLICKED event.
bool HuxwxBitmapButton::MSWCommand( WXUINT param, WXWORD id )
{
	wxButton::MSWCommand( param, id );

	if( !GApp )
	{
		return FALSE;
	}

	// Note the current property window so that CALLBACK_ObjectPropertyChanged doesn't destroy the window out from under the proxy
	// (exe: GApp->CurrentPropertyWindow = Item->PropertyWindow, the field at item + 368).
	GApp->CurrentPropertyWindow = Item->GetPropertyWindow();
	if( Proxy )
	{
		// vtable slot 79 of the proxy
		Proxy->ButtonClick( Item, (UPropertyInputProxy::ePropButton)ButtonID );
	}
	GApp->CurrentPropertyWindow = NULL;
	return TRUE;
}

/*-----------------------------------------------------------------------------
	HuxWxMBInterpEdKeyMenu (exe vtable 0x11F187D4).
-----------------------------------------------------------------------------*/

// PORT3240: retail 0x110DCAB0. wx 2.6 -> 2.8: Append( id, text, help, checkable ) -> Append( id, text, help ), AppendCheckItem as is.
HuxWxMBInterpEdKeyMenu::HuxWxMBInterpEdKeyMenu( WxInterpEd* InInterpEd )
	: WxMBInterpEdKeyMenu( InInterpEd )
{
	UClass* CaptionClass = Port3240_SC_InterpTrackCaption();
	UClass* StationClass = Port3240_SC_InterpTrackStation();

	// do the selected keys belong to caption / station tracks?
	UBOOL bHasCaptionKey = FALSE;
	UBOOL bHasStationKey = FALSE;
	for( INT KeyIdx = 0; KeyIdx < InInterpEd->Opt->SelectedKeys.Num(); KeyIdx++ )
	{
		UInterpTrack* Track = HuxInterpGetKeyTrack( InInterpEd->Opt->SelectedKeys(KeyIdx) );
		if( !CaptionClass || Track->IsA( CaptionClass ) )
		{
			bHasCaptionKey = TRUE;
		}
		if( !StationClass || Track->IsA( StationClass ) )
		{
			bHasStationKey = TRUE;
		}
	}

	if( bHasCaptionKey )
	{
		Append( HUXINTERP_ID_SET_CAPTION, TEXT("Set Caption"), TEXT("") );
		Append( HUXINTERP_ID_SET_DURATION, TEXT("Set Duration"), TEXT("") );
	}
	if( bHasStationKey )
	{
		Append( HUXINTERP_ID_SET_STATIONNAME, TEXT("Set StationName"), TEXT("") );
		AppendCheckItem( HUXINTERP_ID_BACKWARD_RUN, TEXT("Backward Run"), TEXT("") );
	}
}

// PORT3240: retail 0x110DCDA0: runs the base destructor (0x114755A0) only.
HuxWxMBInterpEdKeyMenu::~HuxWxMBInterpEdKeyMenu()
{
}

/*-----------------------------------------------------------------------------
	HuxWxInterpEd (exe vtable 0x11F1787C).
-----------------------------------------------------------------------------*/

// PORT3240: the event table the exe builds in 0x11C765C0 (base table = WxInterpEd's, entries at 0x123EDF28).
BEGIN_EVENT_TABLE( HuxWxInterpEd, WxInterpEd )
	EVT_MENU( HUXINTERP_ID_SET_DURATION, HuxWxInterpEd::OnSetDuration )
	EVT_MENU( HUXINTERP_ID_SET_CAPTION, HuxWxInterpEd::OnSetCaption )
	EVT_MENU( HUXINTERP_ID_SET_STATIONNAME, HuxWxInterpEd::OnSetStationName )
	EVT_MENU( HUXINTERP_ID_BACKWARD_RUN, HuxWxInterpEd::OnBackwardRun )
	EVT_UPDATE_UI( HUXINTERP_ID_BACKWARD_RUN, HuxWxInterpEd::OnUpdateBackwardRun )
END_EVENT_TABLE()

// PORT3240: retail 0x110DAD90: base constructor 0x114359F0, then the five vtable pointers (primary + four secondary bases).
HuxWxInterpEd::HuxWxInterpEd( wxWindow* InParent, wxWindowID InID, class USeqAct_Interp* InInterp )
	: WxInterpEd( InParent, InID, InInterp )
{
}

// PORT3240: retail 0x110DCF50: base destructor 0x114336C0 only.
HuxWxInterpEd::~HuxWxInterpEd()
{
}

// PORT3240: retail 0x110DCDE0. A key hit proxy of an already selected key gets the Huxley popup (116 bytes), an unselected key none;
// every other hit goes to the base implementation (0x11432670).
wxMenu* HuxWxInterpEd::CreateContextMenu( FViewport* Viewport, const HHitProxy* HitResult )
{
	if( HitResult->IsA( HInterpTrackKeypointProxy::StaticGetType() ) )
	{
		const HInterpTrackKeypointProxy* KeyProxy = (const HInterpTrackKeypointProxy*)HitResult;
		if( KeyIsInSelection( KeyProxy->Group, KeyProxy->TrackIndex, KeyProxy->KeyIndex ) )
		{
			return new HuxWxMBInterpEdKeyMenu( this );
		}
		return NULL;
	}
	return WxInterpEd::CreateContextMenu( Viewport, HitResult );
}

// PORT3240: retail 0x110DEDC0. Asks for a new caption text of the single selected caption key; the cached localized text is dropped.
void HuxWxInterpEd::OnSetCaption( wxCommandEvent& In )
{
	if( Opt->SelectedKeys.Num() == 1 )
	{
		FHuxInterpEdCaptionKey* Key = HuxInterpGetCaptionKey( Opt->SelectedKeys(0) );
		if( Key )
		{
			WxDlgGenericStringEntry Dialog;
			if( Dialog.ShowModal( TEXT("NewCaptionKey"), TEXT("NewCaptionName"), Key->Text.Len() ? *Key->Text : TEXT("") ) == wxID_OK )
			{
				Key->Text = Dialog.GetEnteredString();
				Key->LocalizedText.Empty();
			}
		}
	}
}

// PORT3240: retail 0x110E3010. Asks for the duration (seconds, "%3.3f") of the single selected caption key; negative values are clamped to 0, text that is no number is ignored.
void HuxWxInterpEd::OnSetDuration( wxCommandEvent& In )
{
	if( Opt->SelectedKeys.Num() == 1 )
	{
		FHuxInterpEdCaptionKey* Key = HuxInterpGetCaptionKey( Opt->SelectedKeys(0) );
		if( Key )
		{
			const FString CurrentDuration = FString::Printf( TEXT("%3.3f"), Key->Duration );
			WxDlgGenericStringEntry Dialog;
			if( Dialog.ShowModal( TEXT("SetDuration"), TEXT("Duration"), *CurrentDuration ) == wxID_OK )
			{
				double NewDuration = 0.0;
				if( wxString( *Dialog.GetEnteredString() ).ToDouble( &NewDuration ) )
				{
					Key->Duration = Max( (FLOAT)NewDuration, 0.0f );
				}
			}
		}
	}
}

// PORT3240: retail 0x110DEEE0. Asks for a new station name of the single selected station key; the cached localized text is dropped.
void HuxWxInterpEd::OnSetStationName( wxCommandEvent& In )
{
	if( Opt->SelectedKeys.Num() == 1 )
	{
		FHuxInterpEdStationKey* Key = HuxInterpGetStationKey( Opt->SelectedKeys(0) );
		if( Key )
		{
			WxDlgGenericStringEntry Dialog;
			if( Dialog.ShowModal( TEXT("NewStationKey"), TEXT("NewStationName"), Key->Text.Len() ? *Key->Text : TEXT("") ) == wxID_OK )
			{
				Key->Text = Dialog.GetEnteredString();
				Key->LocalizedText.Empty();
			}
		}
	}
}

// PORT3240: retail 0x110DCEB0. Toggles bit 0 of bBackwardRun of the single selected station key.
void HuxWxInterpEd::OnBackwardRun( wxCommandEvent& In )
{
	if( Opt->SelectedKeys.Num() == 1 )
	{
		FHuxInterpEdStationKey* Key = HuxInterpGetStationKey( Opt->SelectedKeys(0) );
		if( Key )
		{
			Key->bBackwardRun ^= 1;
		}
	}
}

// PORT3240: retail 0x110DCF00. Shows bBackwardRun of the first selected key as the check state (the exe does not check the selection count).
void HuxWxInterpEd::OnUpdateBackwardRun( wxUpdateUIEvent& In )
{
	FHuxInterpEdStationKey* Key = HuxInterpGetStationKey( Opt->SelectedKeys(0) );
	if( Key )
	{
		In.Check( ( Key->bBackwardRun & 1 ) != 0 );
	}
}

#endif	// GAMENAME == HUXLEYGAME
