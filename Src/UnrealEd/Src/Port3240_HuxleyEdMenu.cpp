/*=============================================================================
	Port3240_HuxleyEdMenu.cpp: Huxley's HuxleyEdMenu.cpp (exe 0x110E80C0..0x110E8F70, assert lines 24..124).
	Not part of the 2007 reference. See HuxleyEdMenu.h for the class list and retail addresses.

	PORT3240 notes:
	  - the exe's UGenericBrowserType_HuxleyAIEditor::Init puts the "Huxley AI Editor" menu on the SAME class the
	    plain Sequence browser type uses (USequence, no callback), so every sequence gets both browser types; the
	    context menu item reuses the generic "open editor" id (12514 in the exe = IDMN_ObjectContext_Editor);
	  - WxHuxEditorFrame::LinkTransportPaths is unfinished in the exe (it only finds the selected HuxleyBusPath
	    actors and asserts when a second one is found); it is ported as is.
=============================================================================*/

#include "UnrealEd.h"
#include "HuxleyEdMenu.h"
#include "HuxleyAIEditor.h"
#include "Kismet.h"
#include "EngineSequenceClasses.h"
#include "Port3240_HuxleyEdClasses.h"

#if GAMENAME == HUXLEYGAME

/** Menu ids of the exe (HuxleyEdMenu.cpp): the browser menu item and the viewport context menu item. */
enum
{
	HUX_ID_BROWSER_AIEDITOR	= 12514,
	HUX_ID_LINK_TRANSPORT_PATHS	= ID_HUX_LINK_TRANSPORT_PATHS,	// 21009
};

// (ResourceIDs.h now carries the retail values: IDMN_ObjectContext_Editor = 12514, ID_HUX_LINK_TRANSPORT_PATHS = 21009)


/*-----------------------------------------------------------------------------
	WxMBGenericBrowserContext_HuxleyAIEditor (exe 0x110E82F0)
-----------------------------------------------------------------------------*/

WxMBGenericBrowserContext_HuxleyAIEditor::WxMBGenericBrowserContext_HuxleyAIEditor()
{
	// PORT3240: retail 0x110E82F0: Append( 12514, "Huxley AI Editor", "" ) then the shared object items (0x114BA4B0 = AppendObjectMenu)
	Append( IDMN_ObjectContext_Editor, TEXT("Huxley AI Editor"), TEXT("") );
	AppendObjectMenu();
}

/*-----------------------------------------------------------------------------
	UGenericBrowserType_HuxleyAIEditor (exe 0x110E8780, 0x110E8540)
-----------------------------------------------------------------------------*/

void UGenericBrowserType_HuxleyAIEditor::Init()
{
	// PORT3240: retail 0x110E8780: {USequence, FColor(255,128,64), new WxMBGenericBrowserContext_HuxleyAIEditor, no flags/type/callback}
	SupportInfo.AddItem( FGenericBrowserTypeInfo( USequence::StaticClass(), FColor(255,128,64), new WxMBGenericBrowserContext_HuxleyAIEditor ) );
}

UBOOL UGenericBrowserType_HuxleyAIEditor::ShowObjectEditor( UObject* InObject )
{
	// PORT3240: retail 0x110E8540
	USequence* Seq = Cast<USequence>( InObject );
	if( !Seq )
	{
		return FALSE;
	}

	UClass* StartupEventClass = Port3240_SC_HuxleySeqEvent_AIStartup();
	for( INT ObjIndex = 0 ; ObjIndex < Seq->SequenceObjects.Num() ; ObjIndex++ )
	{
		if( Seq->SequenceObjects(ObjIndex)->IsA( StartupEventClass ) )
		{
			// a sequence that holds the AI startup event is an AI sequence
			WxHuxleyAIEditor::OpenAIEditor( Seq );
			return TRUE;
		}
	}

	// anything else is a plain Kismet sequence
	WxKismet::OpenKismet( Seq, TRUE, GApp->EditorFrame );
	return TRUE;
}

/*-----------------------------------------------------------------------------
	WxHuxMainContextMenu (exe 0x110E8890)
-----------------------------------------------------------------------------*/

WxHuxMainContextMenu::WxHuxMainContextMenu()
{
	// PORT3240: retail 0x110E8890 (base constructor 0x114CF800 = WxMainContextMenu)
	UClass* BusPathClass = Port3240_SC_HuxleyBusPath();
	INT NumBusPaths = 0;
	for( FSelectionIterator It( GEditor->GetSelectedActorIterator() ) ; It ; ++It )
	{
		UObject* Selected = *It;
		if( Selected && Selected->IsA( BusPathClass ) )
		{
			NumBusPaths++;
		}
	}

	if( NumBusPaths >= 2 )
	{
		Append( HUX_ID_LINK_TRANSPORT_PATHS, TEXT("Link Transport Paths"), TEXT("") );
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyEdEngine::ShowUnrealEdContextMenu (exe 0x110E8B50)
-----------------------------------------------------------------------------*/

void UHuxleyEdEngine::ShowUnrealEdContextMenu()
{
	WxHuxMainContextMenu ContextMenu;
	FTrackPopupMenu tpm( GApp->EditorFrame, &ContextMenu );
	tpm.Show();
}

/*-----------------------------------------------------------------------------
	WxHuxEditorFrame (exe 0x110E8600, event table 0x11C766A0)
-----------------------------------------------------------------------------*/

IMPLEMENT_DYNAMIC_CLASS( WxHuxEditorFrame, WxEditorFrame )

BEGIN_EVENT_TABLE( WxHuxEditorFrame, WxEditorFrame )
	EVT_MENU( HUX_ID_LINK_TRANSPORT_PATHS, WxHuxEditorFrame::OnLinkTransportPaths )
END_EVENT_TABLE()

void WxHuxEditorFrame::OnLinkTransportPaths( wxCommandEvent& In )
{
	// PORT3240: retail 0x110E82C0 (mov eax,[ecx]; jmp [eax+384h])
	LinkTransportPaths();
}

void WxHuxEditorFrame::LinkTransportPaths()
{
	// PORT3240: retail 0x110E8A30: walks the selected actors for HuxleyBusPath ones; the exe asserts (HuxleyEdMenu.cpp:124,
	// expression "0") when it finds a second one and does nothing with the first (unfinished in the exe)
	UClass* BusPathClass = Port3240_SC_HuxleyBusPath();
	UObject* FirstBusPath = NULL;
	for( FSelectionIterator It( GEditor->GetSelectedActorIterator() ) ; It ; ++It )
	{
		UObject* Selected = *It;
		if( Selected && Selected->IsA( BusPathClass ) )
		{
			if( FirstBusPath )
			{
				check(0);
			}
			FirstBusPath = Selected;
		}
	}
}

/*-----------------------------------------------------------------------------
	WxHuxleyLevelViewportToolBar (exe vtable 0x121D26D4, constructor 0x11A85C60, event table 0x11C9B110)
-----------------------------------------------------------------------------*/

enum
{
	HUX_ID_SHOW_MONSTERAGGRO = 31197
};

/** The Huxley show flag bit (also toggled by the base toolbar's "Streamable" entry, id 21125). */
#define HX_TOOLBAR_SHOW_MonsterAggro	DECLARE_UINT64(0x0000000010000000)

BEGIN_EVENT_TABLE( WxHuxleyLevelViewportToolBar, WxLevelViewportToolBar )
	EVT_MENU( HUX_ID_SHOW_MONSTERAGGRO, WxHuxleyLevelViewportToolBar::OnHuxMonsterAggro )
END_EVENT_TABLE()

void WxHuxleyLevelViewportToolBar::OnHuxMonsterAggro( wxCommandEvent& In )
{
	// PORT3240: retail 0x11A85C30: flips the flag, then invalidates the viewport (hit proxies and display)
	FEditorLevelViewportClient* ViewportClient = GetViewportClientForGame();
	ViewportClient->ShowFlags ^= HX_TOOLBAR_SHOW_MonsterAggro;
	ViewportClient->Viewport->Invalidate();
}

void WxHuxleyLevelViewportToolBar::AppendGameShowFlagItems( wxMenu* Menu )
{
	// PORT3240: retail 0x11A85B60
	FEditorLevelViewportClient* ViewportClient = GetViewportClientForGame();
	Menu->AppendCheckItem( HUX_ID_SHOW_MONSTERAGGRO, TEXT("Huxley Monster Aggro"), TEXT("") );
	Menu->Check( HUX_ID_SHOW_MONSTERAGGRO, ( ViewportClient->ShowFlags & HX_TOOLBAR_SHOW_MonsterAggro ) != 0 );
}

#endif	// GAMENAME == HUXLEYGAME
