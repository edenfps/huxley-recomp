/*=============================================================================
	Port3240_HuxleyAIEditorCore.cpp: WxHuxleyAIEditor core (see HuxleyAIEditor.h).

	PORT3240: reconstructed from the retail 2010 HuxleyMMOGame.exe (base 0x10900000), retail source file
	".\Src\HuxleyAIEditor.cpp", code range 0x110E9380..0x110EEC90, 0x110F21E0..0x110F2DB0, 0x110F4940..0x110F4C30 and
	0x110F5420. The retail editor is a copy of the 2007 Kismet editor (WxKismet.cpp / Kismet.cpp) from an earlier
	engine drop: hard coded English strings, explicit GEditor->Trans Begin/End/Cancel pairs and Modify() calls (no
	FScopedTransaction / FScopedObjectStateChange), no search scope, no valid-region drawing. The structure is copied
	from Kismet.cpp where the retail code is identical, the retail behaviour is ported where it differs.

	Retail layout notes (object offsets of the 648 byte object, 4 byte units):
	  [120] FCallbackEventDevice, [121] ToolBar, [122] StatusBar, [123] SearchWindow, [124] Sequence, [125] OldSequence,
	  [126..128] SelectedSeqObjs, [129] ConnSeqOp, [130] ConnType, [131] ConnIndex, [132] PasteCount, [133] CopyConnType,
	  [134..136] CopyConnInfo, [137..139] NewObjActors, [140..142] NewEventClasses, [143] bAttachVarsToConnector,
	  [144..146] SeqObjClasses, [147..151] OpExposeVarLinkMap, [152] NewGroupMenuID, [153..157] ParentSequenceBindingMap,
	  [158] BoundGroup, [159..161] SelectedActionObjs.
	Retail statics: dword_123718C8 = 30 (paste offset), dword_123718CC = 15 (comment border), dword_123718D0 = 10000
	(MaxSequenceSize), dword_123718D4 = OpenEditors map.
=============================================================================*/

#include "UnrealEd.h"
#include "Factories.h"
#include "UnLinkedObjEditor.h"
#include "HuxleyAIEditor.h"
#include "EngineSequenceClasses.h"
#include "UnLinkedObjDrawUtils.h"
#include "Properties.h"
#include "Dialogs.h"
#include "../../HuxleyEd/Inc/HuxleyEDClasses.h"
#include "Port3240_HuxleyEdClasses.h"

#if GAMENAME == HUXLEYGAME

/** Retail dword_123718CC. */
static INT	AIFitCommentToSelectedBorder = 15;
/** Retail dword_123718D0: maximum region that is valid for sequence objects to exist in. */
static INT	AIMaxSequenceSize = 10000;

/** Window per sequence (retail global at 0x123718D4). */
TMap<USequence*, WxHuxleyAIEditor*> WxHuxleyAIEditor::OpenEditors;

/*-----------------------------------------------------------------------------
	Helpers for the HuxleyGame classes. The HuxleyGame headers are not part of the UnrealEd module, so the classes are
	looked up by name and their properties are reached through the property system (like Port3240_HuxleyEd.cpp).
-----------------------------------------------------------------------------*/

/** HuxleySeqAIAct_Group (retail dword_123F0FA8). */
static UClass* HuxGetGroupClass()
{
	static UClass* GroupClass = NULL;
	if( !GroupClass )
	{
		GroupClass = Port3240_SC_HuxleySeqAIAct_Group();
	}
	return GroupClass;
}

/** HuxleySequenceAction (retail dword_123F0F9C). */
static UClass* HuxGetActionClass()
{
	static UClass* ActionClass = NULL;
	if( !ActionClass )
	{
		ActionClass = Port3240_SC_HuxleySequenceAction();
	}
	return ActionClass;
}

/** HuxleySeqAIAct_Group::SequencesElement (retail +280). */
static TArray<USequenceObject*>& HuxGetGroupElements( UObject* Group )
{
	UArrayProperty* Property = FindField<UArrayProperty>( Group->GetClass(), TEXT("SequencesElement") );
	check( Property );
	return *(TArray<USequenceObject*>*)((BYTE*)Group + Property->Offset);
}

/** HuxleySequenceAction::GroupParentSequence (retail +232). */
static void HuxSetGroupParentSequence( UObject* Action, UObject* Group )
{
	UObjectProperty* Property = FindField<UObjectProperty>( Action->GetClass(), TEXT("GroupParentSequence") );
	check( Property );
	*(UObject**)((BYTE*)Action + Property->Offset) = Group;
}

/** HuxleySeqAIAct_Group::SizeX / SizeY (retail +248 / +252). */
static INT& HuxGetGroupSize( UObject* Group, const TCHAR* PropertyName )
{
	UIntProperty* Property = FindField<UIntProperty>( Group->GetClass(), PropertyName );
	check( Property );
	return *(INT*)((BYTE*)Group + Property->Offset);
}

/*-----------------------------------------------------------------------------
	Constructor / destructor
-----------------------------------------------------------------------------*/

/**
 * PORT3240: retail 0x110F2C90. The retail constructor passes the title straight to the WxLinkedObjEd constructor
 * (no LocalizeUnrealEd) and sets the sequence; everything else is zero (the controls are created by CreateControls).
 */
WxHuxleyAIEditor::WxHuxleyAIEditor( wxWindow* InParent, wxWindowID InID, class USequence* InSequence, const TCHAR* Title )
: WxLinkedObjEd( InParent, InID, Title ), Sequence(InSequence)
{
	ToolBar = NULL;
	StatusBar = NULL;
	SearchWindow = NULL;
	OldSequence = NULL;
	ConnSeqOp = NULL;
	ConnType = 0;
	ConnIndex = 0;
	PasteCount = 0;
	CopyConnType = INDEX_NONE;
	bAttachVarsToConnector = FALSE;
	NewGroupMenuID = 0;
	BoundGroup = NULL;
}

/**
 * PORT3240: retail 0x110EE440 (real destructor). Unlike the Kismet destructor there is no SaveProperties() call and the
 * editor is removed from the OpenEditors map (the entry whose value is this window) instead of GApp->KismetWindows.
 */
WxHuxleyAIEditor::~WxHuxleyAIEditor()
{
	GCallbackEvent->UnregisterAll(this);

	if( SearchWindow )
	{
		SearchWindow->Close();
	}

	USequence* const* OpenSequence = OpenEditors.FindKey( this );
	if( OpenSequence )
	{
		USequence* Key = *OpenSequence;
		OpenEditors.Remove( Key );
	}

	GEditor->Trans->Reset( TEXT("Quit AI Editor") );
}

/*-----------------------------------------------------------------------------
	Initialisation
-----------------------------------------------------------------------------*/

/** PORT3240: retail 0x110EA940: CreateControls(TRUE), LoadProperties(), RebuildTreeControl(). */
void WxHuxleyAIEditor::InitEditor()
{
	CreateControls(TRUE);

	LoadProperties();

	// Initialise the tree control.
	RebuildTreeControl();
}

/**
 * Creates the controls for this window.
 *
 * PORT3240: retail 0x110EE680. Differences to Kismet: also LinkedObjVC->SetRedrawInTick(TRUE), toolbar/status bar are the
 * AI editor ones, background HuxleyEditorResources.AIEditorBackground, ChangeActiveSequence runs before the tool/status
 * bars exist, no GApp->KismetWindows list (the window is registered in OpenEditors by OpenAIEditor).
 */
void WxHuxleyAIEditor::CreateControls( UBOOL bTreeControl )
{
	WxLinkedObjEd::CreateControls(bTreeControl);

	wxMenuBar* MenuBar = new wxMenuBar();
	AppendWindowMenu(MenuBar);
	SetMenuBar(MenuBar);

	LinkedObjVC->SetRedrawInTick( TRUE );

	OldSequence = NULL;
	bDrawCurves = TRUE;
	bAttachVarsToConnector = FALSE;
	SearchWindow = NULL;

	ConnSeqOp = NULL;
	ConnType = 0;
	ConnIndex = 0;

	PasteCount = 0;

	CopyConnType = INDEX_NONE;

	// activate the base sequence
	USequence* InitialActiveSequence = Sequence;
	Sequence = NULL;

	ChangeActiveSequence( InitialActiveSequence, TRUE );

	// Create toolbar
	ToolBar = new WxAIEditorToolBar( this, -1 );
	SetToolBar( ToolBar );

	// Create status bar
	StatusBar = new WxAIEditorStatusBar( this, -1 );
	SetStatusBar( StatusBar );

	// load the background texture
	BackgroundTexture = LoadObject<UTexture2D>(NULL, TEXT("HuxleyEditorResources.AIEditorBackground"), TEXT("HuxleyEditorResources.upk"), LOAD_None, NULL);

	InitSeqObjClasses();

	TreeImages->Add( WxBitmap( "KIS_SeqTreeClosed" ), wxColor( 192,192,192 ) ); // 0
	TreeImages->Add( WxBitmap( "KIS_SeqTreeOpen" ), wxColor( 192,192,192 ) ); // 1

	// Register the CALLBACK_RefreshEditor_Kismet event (retail value 20)
	GCallbackEvent->Register(CALLBACK_RefreshEditor_Kismet, this);

	NewGroupMenuID = 0;
}

/**
 * Creates the tree control for this linked object editor.
 *
 * PORT3240: retail 0x110E9500. NOTE: the retail code creates the tree with the id 8375 (IDM_HAIM_TREE, the engine's IDM_LINKEDOBJED_TREE of the retail build)
 * while its event table binds the tree events to its own id 27173 (IDM_HAI_TREE), so the retail tree events never fire.
 * Both ids are kept as in retail.
 */
void WxHuxleyAIEditor::CreateTreeControl( wxWindow* TreeParent )
{
	TreeImages = new wxImageList( 16, 15 );
	TreeControl = new WxAIEditorSequenceTreeCtrl;
	((WxAIEditorSequenceTreeCtrl*)TreeControl)->Create(TreeParent, IDM_HAIM_TREE, this);
	TreeControl->AssignImageList(TreeImages);
}

/** PORT3240: retail 0x110E9650. */
USequence* WxHuxleyAIEditor::GetRootSequence()
{
	return Sequence->GetRootSequence();
}

/** Sort predicate of InitSeqObjClasses (retail 0x110EBE90): category + name, case insensitive. */
IMPLEMENT_COMPARE_POINTER( UClass, HuxleyAIEditor_SequenceClass,
{
	USequenceObject* ADef = A->GetDefaultObject<USequenceObject>();
	USequenceObject* BDef = B->GetDefaultObject<USequenceObject>();

	return appStricmp( *(ADef->ObjCategory + ADef->ObjName), *(BDef->ObjCategory + BDef->ObjName) );
})

/**
 * Fills in array of all available USequenceObject classes and sorts them alphabetically.
 *
 * PORT3240: retail 0x110F29D0. Unlike Kismet there is no HiddenKismetClassNames check.
 */
void WxHuxleyAIEditor::InitSeqObjClasses()
{
	SeqObjClasses.Empty();

	// Construct list of non-abstract usable gameplay sequence object classes.
	for(TObjectIterator<UClass> It; It; ++It)
	{
		if ( It->IsChildOf(USequenceObject::StaticClass()) && IsValidSequenceClass(*It) )
		{
			SeqObjClasses.AddItem(*It);
		}
	}

	if( SeqObjClasses.Num() > 0 )
	{
		Sort<USE_COMPARE_POINTER( UClass,HuxleyAIEditor_SequenceClass)>(&SeqObjClasses(0), SeqObjClasses.Num() );
	}
}

/**
 * Returns whether the specified class can be displayed in the list of ops which are available to be placed.
 *
 * PORT3240: retail 0x110E9460: only the Abstract/Deprecated class flags are checked (retail does not call
 * IsValidLevelSequenceObject).
 */
UBOOL WxHuxleyAIEditor::IsValidSequenceClass( UClass* SequenceClass ) const
{
	return SequenceClass != NULL && !SequenceClass->HasAnyClassFlags(CLASS_Abstract|CLASS_Deprecated);
}

/*-----------------------------------------------------------------------------
	Opening
-----------------------------------------------------------------------------*/

/**
 * Opens the AI editor on the sequence. One window per sequence.
 *
 * PORT3240: retail 0x110F5420.
 */
void WxHuxleyAIEditor::OpenAIEditor(USequence* InSequence)
{
	WxHuxleyAIEditor** ExistingEditor = OpenEditors.Find(InSequence);
	check(InSequence);
	InSequence->UpdateNamedVarStatus();

	if( ExistingEditor )
	{
		appMsgf( AMT_OK, TEXT("AI Editor is already being edited.") );
		return;
	}

	InSequence->UpdateNamedVarStatus();

	WxHuxleyAIEditor* Editor = new WxHuxleyAIEditor( GApp->EditorFrame, -1, InSequence, TEXT("Huxley AI Editor") );
	OpenEditors.Set( InSequence, Editor );
	Editor->InitEditor();
	Editor->Show();
	Editor->InitNewSequenceContents();
	Editor->ParentSequenceBinding();
}

/**
 * Binds every group of the active sequence to its child actions.
 *
 * PORT3240: retail 0x110F2B00.
 */
void WxHuxleyAIEditor::ParentSequenceBinding()
{
	GEditor->Trans->Begin( TEXT("ParentSequenceBinding") );

	UClass* GroupClass = HuxGetGroupClass();
	UClass* ActionClass = HuxGetActionClass();

	for( INT ObjIdx = 0; ObjIdx < Sequence->SequenceObjects.Num(); ObjIdx++ )
	{
		USequenceObject* SeqObj = Sequence->SequenceObjects(ObjIdx);

		// retail: skipped when the group class exists and the object is not a group
		if( GroupClass && !SeqObj->IsA(GroupClass) )
		{
			continue;
		}

		ParentSequenceBindingMap.Set( SeqObj, SeqObj );

		TArray<USequenceObject*>& Elements = HuxGetGroupElements( SeqObj );
		for( INT ElementIdx = 0; ElementIdx < Elements.Num(); ElementIdx++ )
		{
			USequenceObject* Element = Elements(ElementIdx);
			if( Element && ( !ActionClass || Element->IsA(ActionClass) ) )
			{
				HuxSetGroupParentSequence( Element, SeqObj );
			}
		}
	}

	GEditor->Trans->End();
}

/**
 * Activates the passed in sequence for editing.
 *
 * PORT3240: retail 0x110EDEE0. Differences to Kismet: no named variable UpdateStatus, no level browser MakeLevelCurrent,
 * no RefreshTree (only SelectObject), SelectedActionObjs is cleared too, title "Huxley AI Editor: %s".
 */
void WxHuxleyAIEditor::ChangeActiveSequence(USequence *NewSeq, UBOOL bNotifyTree)
{
	if (NewSeq != NULL)
	{
		if (NewSeq != Sequence)
		{
			// clear all existing refs
			if (LinkedObjVC != NULL)
			{
				LinkedObjVC->MouseOverObject = NULL;
			}
			SelectedSeqObjs.Empty();
			SelectedActionObjs.Empty();
			// update any connectors on both sequences, to catch recent changes
			if (Sequence != NULL)
			{
				Sequence->UpdateConnectors();
			}
			NewSeq->UpdateConnectors();

			// remember the last sequence we were on.
			OldSequence = Sequence;

			// and set the new sequence
			Sequence = NewSeq;

			// Slight hack to ensure all Sequences and SequenceObjects are RF_Transactional
			Sequence->SetFlags( RF_Transactional );

			for (INT Idx = 0; Idx < Sequence->SequenceObjects.Num(); Idx++)
			{
				USequenceObject *Obj = Sequence->SequenceObjects(Idx);
				Obj->SetFlags( RF_Transactional );

				// Make sure all sequence objects have sane positions!
				Obj->ObjPosX = Clamp(Obj->ObjPosX, -AIMaxSequenceSize, AIMaxSequenceSize);
				Obj->ObjPosY = Clamp(Obj->ObjPosY, -AIMaxSequenceSize, AIMaxSequenceSize);
			}
		}

		const FString SequenceTitle = Sequence->GetSeqObjFullName();
		SetTitle( *FString::Printf( TEXT("Huxley AI Editor: %s"), *SequenceTitle ) );

		// Set position the last remember
		LinkedObjVC->Origin2D.X = Sequence->DefaultViewX;
		LinkedObjVC->Origin2D.Y = Sequence->DefaultViewY;
		LinkedObjVC->Zoom2D = Sequence->DefaultViewZoom;

		// When changing sequence, clear selection (don't want to have things selected that aren't in current sequence)
		EmptySelection();

		if(bNotifyTree)
		{
			WxAIEditorSequenceTreeCtrl* TreeCtrl = wxDynamicCast(TreeControl,WxAIEditorSequenceTreeCtrl);
			if ( TreeCtrl != NULL )
			{
				// If this is initial call to ChangeActiveSequence, we may not have built the tree at all yet...
				TreeCtrl->SelectObject(Sequence, TRUE);
			}
		}

		ClearCopiedConnections();

		RefreshViewport();
	}
}

/**
 * Switch the editor to the Sequence containing the supplied object and move view to center on it.
 *
 * PORT3240: retail 0x110EE1F0. No ParentSequence consistency warning and no UpdatePropertyWindow call.
 */
void WxHuxleyAIEditor::CenterViewOnSeqObj(USequenceObject* ViewObj)
{
	// Get the parent sequence of this object
	USequence* ParentSeq = Cast<USequence>(ViewObj->ParentSequence);

	// Can't do anything if this object has no parent...
	if(ParentSeq)
	{
		// Change view to that sequence
		ChangeActiveSequence(ParentSeq, TRUE);

		// Then adjust origin to put selected SequenceObject at the center.
		INT SizeX = LinkedObjVC->Viewport->GetSizeX();
		INT SizeY = LinkedObjVC->Viewport->GetSizeY();

		FLOAT DrawOriginX = (ViewObj->ObjPosX + 20)- ((SizeX*0.5f)/LinkedObjVC->Zoom2D);
		FLOAT DrawOriginY = (ViewObj->ObjPosY + 20)- ((SizeY*0.5f)/LinkedObjVC->Zoom2D);

		LinkedObjVC->Origin2D.X = -(DrawOriginX * LinkedObjVC->Zoom2D);
		LinkedObjVC->Origin2D.Y = -(DrawOriginY * LinkedObjVC->Zoom2D);
		ViewPosChanged();

		// Select object we are centering on.
		EmptySelection();
		AddToSelection(ViewObj);

		// Update view
		RefreshViewport();
	}
}

/** Change view to encompass selection. PORT3240: retail 0x110EBF50. */
void WxHuxleyAIEditor::ZoomSelection()
{
	FIntRect SelectedBox = CalcBoundingBoxOfSelected();
	if(SelectedBox.Area() > 0)
	{
		ZoomToBox(SelectedBox);
	}
}

/** Change view to encompass all objects in current sequence. PORT3240: retail 0x110EBF90. */
void WxHuxleyAIEditor::ZoomAll()
{
	FIntRect AllBox = CalcBoundingBoxOfAll();
	if(AllBox.Area() > 0)
	{
		ZoomToBox(AllBox);
	}
}

/** Change view to encompass the supplied box (zoom limited to 0.1 - 1.0). PORT3240: retail 0x110EA7B0. */
void WxHuxleyAIEditor::ZoomToBox(const FIntRect& Box)
{
	// Get center point and radius of supplied box.
	FIntPoint Center, Extent;
	Box.GetCenterAndExtents(Center, Extent);
	Extent += FIntPoint(20, 20); // A little padding around the outside of selection.

	// Calculate the zoom factor we need to fit the box onto the screen.
	INT SizeX = LinkedObjVC->Viewport->GetSizeX();
	INT SizeY = LinkedObjVC->Viewport->GetSizeY();

	FLOAT NewZoomX = ((FLOAT)SizeX)/((FLOAT)(2 * Extent.X));
	FLOAT NewZoomY = ((FLOAT)SizeY)/((FLOAT)(2 * Extent.Y));
	FLOAT NewZoom = ::Min(NewZoomX, NewZoomY);
	LinkedObjVC->Zoom2D = Clamp(NewZoom, 0.1f, 1.0f);

	// Set origin to center on box center.
	FLOAT DrawOriginX = Center.X - ((SizeX*0.5f)/LinkedObjVC->Zoom2D);
	FLOAT DrawOriginY = Center.Y - ((SizeY*0.5f)/LinkedObjVC->Zoom2D);

	LinkedObjVC->Origin2D.X = -(DrawOriginX * LinkedObjVC->Zoom2D);
	LinkedObjVC->Origin2D.Y = -(DrawOriginY * LinkedObjVC->Zoom2D);

	// Notify that view has changed.
	ViewPosChanged();
}

/*-----------------------------------------------------------------------------
	Events, serialization
-----------------------------------------------------------------------------*/

/** Called when the window closes (but may be some time before actually destroyed). PORT3240: retail 0x110EE9F0. */
void WxHuxleyAIEditor::OnClose( wxCloseEvent& In )
{
	// retail starts by exporting the sequence (virtual +280 = OnExport) and marking its package dirty
	Sequence->OnExport();
	Sequence->MarkPackageDirty( TRUE );

	if(SearchWindow)
	{
		SearchWindow->Close();
	}

	SeqObjClasses.Empty();
	ConnSeqOp = NULL;
	SelectedSeqObjs.Empty();
	SelectedActionObjs.Empty();
	Sequence = NULL;
	OldSequence = NULL;
	CopyConnInfo.Empty();
	OpExposeVarLinkMap.Empty();

	WxAIEditorSequenceTreeCtrl* TreeCtrl = wxDynamicCast(TreeControl,WxAIEditorSequenceTreeCtrl);
	if ( TreeCtrl != NULL )
	{
		TreeCtrl->ClearTree();
	}
	else
	{
		TreeControl->DeleteAllItems();
	}
	this->Destroy();
}

/** Handle global 'refresh Kismet' events (retail id 20). PORT3240: retail 0x110EA960. */
void WxHuxleyAIEditor::Send( ECallbackEventType InType )
{
	if(InType == CALLBACK_RefreshEditor_Kismet)
	{
		RebuildTreeControl();
		RefreshViewport();
	}
}

/** PORT3240: retail 0x110F2430 (same order as WxKismet::Serialize). */
void WxHuxleyAIEditor::Serialize(FArchive& Ar)
{
	WxLinkedObjEd::Serialize(Ar);

	Ar << SeqObjClasses;
	Ar << ConnSeqOp;
	Ar << SelectedSeqObjs;
	Ar << Sequence;
	Ar << OldSequence;
	Ar << CopyConnInfo;
	Ar << OpExposeVarLinkMap;
}

/** Refresh tree control showing heirarchy of Sequences. PORT3240: retail 0x110E9660. */
void WxHuxleyAIEditor::RebuildTreeControl()
{
	WxAIEditorSequenceTreeCtrl* TreeCtrl = wxDynamicCast(TreeControl,WxAIEditorSequenceTreeCtrl);
	check(TreeCtrl);

	TreeCtrl->RefreshTree();
	TreeCtrl->SelectObject(Sequence, TRUE);
}

/** PORT3240: retail 0x110EF650. No "already active" test (ChangeActiveSequence ignores NULL and the same sequence). */
void WxHuxleyAIEditor::OnTreeItemSelected( wxTreeEvent &In )
{
	wxTreeItemId TreeId				= In.GetItem();
	if ( TreeId.IsOk() )
	{
		WxTreeObjectWrapper* LeafData	= (WxTreeObjectWrapper*)TreeControl->GetItemData(TreeId);
		if( LeafData )
		{
			USequence* ClickedSeq		= LeafData->GetObject<USequence>();
			ChangeActiveSequence(ClickedSeq, FALSE);
		}
	}
}

/** Notification that a tree node expanded. Changes icon in tree view. PORT3240: retail 0x110E9710. */
void WxHuxleyAIEditor::OnTreeExpanding( wxTreeEvent& In )
{
	TreeControl->SetItemImage( In.GetItem(), 1 );
}

/** Notification that a tree node collapsed. Changes icon in tree view. PORT3240: retail 0x110E9750. */
void WxHuxleyAIEditor::OnTreeCollapsed( wxTreeEvent& In )
{
	TreeControl->SetItemImage( In.GetItem(), 0 );
}

/**
 * PORT3240: retail 0x110E9800. Opens the search window or closes it when it is already open. The retail code toggles the
 * tool with id 11032 (the engine's IDM_KISMET_OPENSEARCH), not the AI editor id 27171 the toolbar uses, so the toggle
 * state of the button is not updated in retail; kept as is.
 */
void WxHuxleyAIEditor::OnOpenSearch(wxCommandEvent &In)
{
	if(!SearchWindow)
	{
		SearchWindow = new WxHuxleyAIEditorSearch( this, -1 );
		SearchWindow->Show();

		ToolBar->ToggleTool(IDM_HAIM_OPENSEARCH, TRUE);
	}
	else
	{
		SearchWindow->Close();

		ToolBar->ToggleTool(IDM_HAIM_OPENSEARCH, FALSE);
	}
}

/** PORT3240: retail 0x110E98C0. */
void WxHuxleyAIEditor::OnOpenUpdate(wxCommandEvent &In)
{
	WxHuxleyAIEditorUpdate *UpdateWindow = new WxHuxleyAIEditorUpdate(this,-1);
	UpdateWindow->Show();
}

/**
 * PORT3240: retail 0x110E97A0 (toolbar id 27179, named IDM_KISMET_OPENNEWWINDOW in Kismet). The retail handler does not
 * open a window: it exports the active sequence (OnExport) and marks its package dirty.
 */
void WxHuxleyAIEditor::OnOpenNewWindow( wxCommandEvent &In )
{
	Sequence->OnExport();
	Sequence->MarkPackageDirty( TRUE );
}

/** PORT3240: retail 0x110E97D0 (toolbar "show curves" toggle). */
void WxHuxleyAIEditor::OnButtonShowCurves(wxCommandEvent &In)
{
	bDrawCurves = In.IsChecked();
	RefreshViewport();
}

/** Update the NewObjActors and NewEventClasses arrays based on currently selected Actors. PORT3240: retail 0x110F1F20. */
void WxHuxleyAIEditor::BuildSelectedActorLists()
{
	// add menu for context sensitive events using the selected actors
	UBOOL bHaveClasses = FALSE;
	NewEventClasses.Empty();
	NewObjActors.Empty();

	for ( FSelectionIterator It( GEditor->GetSelectedActorIterator() ) ; It ; ++It )
	{
		AActor* Actor = static_cast<AActor*>( *It );
		checkSlow( Actor->IsA(AActor::StaticClass()) );

		// If first actor - add all the events it supports.
		if(!bHaveClasses)
		{
			for(INT j=0; j<Actor->SupportedEvents.Num(); j++)
			{
				check( Actor->SupportedEvents(j)->IsChildOf(USequenceEvent::StaticClass()) );
				NewEventClasses.AddItem( Actor->SupportedEvents(j) );
			}

			bHaveClasses = TRUE;
		}
		else // If a subsequent actor, remove any events from NewEventClasses which are not in this actors list.
		{
			INT EvtIdx = 0;
			while( EvtIdx < NewEventClasses.Num() )
			{
				if( !Actor->SupportedEvents.ContainsItem( NewEventClasses(EvtIdx) ) )
					NewEventClasses.Remove( EvtIdx );
				else
					EvtIdx++;
			}
		}

		NewObjActors.AddItem( Actor );
	}
}

/*-----------------------------------------------------------------------------
	Sequence tools
-----------------------------------------------------------------------------*/

/**
 * Create a new USequenceObject in the currently active Sequence of the given class and at the given position.
 * Creating a USequenceFrame (comment) asks for the comment text and, with a selection, frames the selection.
 *
 * PORT3240: retail 0x110EC1A0. Differences to Kismet: no bTransient / position validity check, plain transaction
 * Begin/End/Cancel, Sequence->Modify() instead of the state change notifier, no RebuildTreeControl/NotifyObjectsChanged.
 */
USequenceObject* WxHuxleyAIEditor::NewSequenceObject(UClass* NewSeqObjClass, INT NewPosX, INT NewPosY)
{
	const INT TransIndex = GEditor->Trans->Begin( TEXT("New Object") );
	Sequence->Modify();

	// if creating a comment ask for the initial text
	FString CommentText;
	if (NewSeqObjClass == USequenceFrame::StaticClass())
	{
		WxDlgGenericStringEntry dlg;
		INT Result = dlg.ShowModal( TEXT("NewComment"), TEXT("CommentText"), TEXT("Comment") );
		if (Result != wxID_OK)
		{
			// abort!
			GEditor->Trans->Cancel( TransIndex );
			return NULL;
		}
		else
		{
			CommentText = dlg.GetEnteredString();
		}
	}

	USequenceObject* NewSeqObj = ConstructObject<USequenceObject>( NewSeqObjClass, Sequence, NAME_None, RF_Transactional );
	debugf(TEXT("Created new %s in sequence %s"),*NewSeqObj->GetName(),*Sequence->GetName());

	USequenceFrame* SeqFrame = Cast<USequenceFrame>(NewSeqObj);
	if (SeqFrame != NULL)
	{
		SeqFrame->ObjComment = CommentText;
	}
	// If creating a SequenceFrame (comment) object, and we have things selected, create frame around selection.
	if (SeqFrame != NULL && SelectedSeqObjs.Num() > 0)
	{
		FIntRect SelectedRect = CalcBoundingBoxOfSelected();
		SeqFrame->ObjPosX = SelectedRect.Min.X - AIFitCommentToSelectedBorder;
		SeqFrame->ObjPosY = SelectedRect.Min.Y - AIFitCommentToSelectedBorder;
		SeqFrame->SnapPosition(KISMET_GRIDSIZE, AIMaxSequenceSize);
		SeqFrame->SizeX = (SelectedRect.Max.X - SelectedRect.Min.X) + (2 * AIFitCommentToSelectedBorder);
		SeqFrame->SizeY = (SelectedRect.Max.Y - SelectedRect.Min.Y) + (2 * AIFitCommentToSelectedBorder);
		SeqFrame->bDrawBox = TRUE;
	}
	else
	{
		NewSeqObj->ObjPosX = NewPosX;
		NewSeqObj->ObjPosY = NewPosY;
		NewSeqObj->SnapPosition(KISMET_GRIDSIZE, AIMaxSequenceSize);
	}

	if ( Sequence->AddSequenceObject(NewSeqObj) )
	{
		NewSeqObj->OnCreated();
		NewSeqObj->Modify();

		EmptySelection();
		AddToSelection(NewSeqObj);

		GEditor->Trans->End();

		RefreshViewport();
		UpdatePropertyWindow();
	}
	else
	{
		GEditor->Trans->Cancel( TransIndex );
		NewSeqObj = NULL;
	}

	return NewSeqObj;
}

/** New object from the SeqObjClasses entry selected in the action menu (ids 28194..29194). PORT3240: retail 0x110EC9D0. */
void WxHuxleyAIEditor::OnContextNewScriptingObjectA( wxCommandEvent& In )
{
	const INT NewSeqObjIndex = In.GetId() - IDM_HAI_NEW_SEQUENCE_ACTION_START;
	check( NewSeqObjIndex >= 0 && NewSeqObjIndex < SeqObjClasses.Num() );

	UClass* NewSeqObjClass = SeqObjClasses(NewSeqObjIndex);
	check( NewSeqObjClass->IsChildOf(USequenceObject::StaticClass()) );

	NewSequenceObject( NewSeqObjClass, (INT)((FLOAT)(LinkedObjVC->NewX - LinkedObjVC->Origin2D.X)/LinkedObjVC->Zoom2D),
		(INT)((FLOAT)(LinkedObjVC->NewY - LinkedObjVC->Origin2D.Y)/LinkedObjVC->Zoom2D) );
}

/** New object from the SeqObjClasses entry selected in the event menu (ids 30196..31196). PORT3240: retail 0x110EC860. */
void WxHuxleyAIEditor::OnContextNewScriptingObjectB( wxCommandEvent& In )
{
	const INT NewSeqObjIndex = In.GetId() - IDM_HAI_NEW_SEQUENCE_EVENTCLASS_START;
	check( NewSeqObjIndex >= 0 && NewSeqObjIndex < SeqObjClasses.Num() );

	UClass* NewSeqObjClass = SeqObjClasses(NewSeqObjIndex);
	check( NewSeqObjClass->IsChildOf(USequenceObject::StaticClass()) );

	NewSequenceObject( NewSeqObjClass, (INT)((FLOAT)(LinkedObjVC->NewX - LinkedObjVC->Origin2D.X)/LinkedObjVC->Zoom2D),
		(INT)((FLOAT)(LinkedObjVC->NewY - LinkedObjVC->Origin2D.Y)/LinkedObjVC->Zoom2D) );
}

/**
 * Creates a link between the ouptut and input of two sequence operations.
 *
 * PORT3240: retail 0x110EC050. Plain transaction Begin/End and OutOp->Modify() (no FScopedObjectStateChange).
 */
void WxHuxleyAIEditor::MakeLogicConnection(USequenceOp* OutOp, INT OutConnIndex, USequenceOp* InOp, INT InConnIndex)
{
	// Check connector indices are within range before doing anything else.
	if( OutConnIndex >= OutOp->OutputLinks.Num() ||
		InConnIndex >= InOp->InputLinks.Num() )
	{
		return;
	}

	GEditor->Trans->Begin( TEXT("Make Logic Connection") );
	OutOp->Modify();

	// grab the output link
	FSeqOpOutputLink &outLink = OutOp->OutputLinks(OutConnIndex);
	// make sure the link doesn't already exist
	INT newIdx = -1;
	UBOOL bFoundEntry = 0;
	for (INT linkIdx = 0; linkIdx < outLink.Links.Num() && !bFoundEntry; linkIdx++)
	{
		// if it's an empty entry save the index
		if (outLink.Links(linkIdx).LinkedOp == NULL)
		{
			newIdx = linkIdx;
		}
		else
		// check for a match
		if (outLink.Links(linkIdx).LinkedOp == InOp &&
			outLink.Links(linkIdx).InputLinkIdx == InConnIndex)
		{
			bFoundEntry = 1;
		}
	}
	// if we didn't find an entry, add one
	if (!bFoundEntry)
	{
		// if we didn't find an empty entry, create a new one
		if (newIdx == -1)
		{
			newIdx = outLink.Links.AddZeroed();
		}
		// add the entry
		outLink.Links(newIdx).LinkedOp = InOp;
		outLink.Links(newIdx).InputLinkIdx = InConnIndex;
		// notify the op that it has connected to something
		OutOp->OnConnect(InOp,OutConnIndex);
	}

	GEditor->Trans->End();
}

/**
 * Checks to see if a particular variable connector may connect to a particular variable (retail 0x110EA980).
 * Looks at variable type and allowed type of connector.
 */
static UBOOL CanConnectVarToLink(FSeqVarLink* VarLink, USequenceVariable* Var)
{
	// In cases where variable connector has no type (eg. uninitialised external vars), disallow all connections
	if(VarLink->ExpectedType == NULL)
	{
		return FALSE;
	}

	// Check we are not trying to attach something new to a variable which is at capacity already.
	if(VarLink->LinkedVariables.Num() == VarLink->MaxVars)
	{
		return FALSE;
	}

	// Usual case - connecting normal variable to connector. Check class is as expected.
	if( VarLink->SupportsVariableType(Var->GetClass(),FALSE) )
	{
		return TRUE;
	}

	// Check cases where variables can change type (Named and External variables)
	USeqVar_External* ExtVar = Cast<USeqVar_External>(Var);
	if(ExtVar && (!ExtVar->ExpectedType || ExtVar->ExpectedType == VarLink->ExpectedType))
	{
		return TRUE;
	}

	USeqVar_Named* NamedVar = Cast<USeqVar_Named>(Var);
	if(NamedVar && (!NamedVar->ExpectedType || NamedVar->ExpectedType == VarLink->ExpectedType))
	{
		return TRUE;
	}

	return FALSE;
}

/**
 * Create a connection between the variable connector at index OpConnIndex on the SequenceOp Op to the variable Var.
 *
 * PORT3240: retail 0x110EEB10. Plain transaction Begin/End and Op->Modify().
 */
void WxHuxleyAIEditor::MakeVariableConnection(USequenceOp* Op, INT OpConnIndex, USequenceVariable* Var)
{
	FSeqVarLink* VarLink = &Op->VariableLinks(OpConnIndex);

	// Check the type is correct before making line.
	if( CanConnectVarToLink(VarLink, Var) )
	{
		GEditor->Trans->Begin( TEXT("Make Logic Connection") );
		Op->Modify();
		VarLink->LinkedVariables.AddItem(Var);
		Var->OnConnect(Op,OpConnIndex);
		GEditor->Trans->End();

		// If connection is of InterpData type, ensure all SeqAct_Interps are up to date.
		if(VarLink->ExpectedType == UInterpData::StaticClass())
		{
			GetRootSequence()->UpdateInterpActionConnectors();
		}
	}
}

/** Kismet-specific Undo (retail 0x110EEC10): no RebuildTreeControl / NotifyObjectsChanged. */
void WxHuxleyAIEditor::AIEditorUndo()
{
	GEditor->Trans->Undo();

	RefreshViewport();
	UpdatePropertyWindow();
	GetRootSequence()->UpdateNamedVarStatus(); // May have changed named variable status
	GetRootSequence()->UpdateInterpActionConnectors(); // May have changed SeqAct_Interp/InterpData connectedness.
	CopyConnInfo.Empty();
}

/** Kismet-specific Redo (retail 0x110EEC90): no RebuildTreeControl / UpdatePropertyWindow / NotifyObjectsChanged. */
void WxHuxleyAIEditor::AIEditorRedo()
{
	GEditor->Trans->Redo();

	RefreshViewport();
	GetRootSequence()->UpdateNamedVarStatus();
	GetRootSequence()->UpdateInterpActionConnectors();
	CopyConnInfo.Empty();
}

/*-----------------------------------------------------------------------------
	FLinkedObjEdNotifyInterface: drawing, selection, connectors
-----------------------------------------------------------------------------*/

/** PORT3240: retail 0x110EA540. No valid-region tiles (Kismet draws them). */
void WxHuxleyAIEditor::DrawObjects(FViewport* Viewport, FCanvas* Canvas)
{
	WxLinkedObjEd::DrawObjects( Viewport, Canvas );

	INT MouseOverIndex = INDEX_NONE;
	USequenceObject* MouseOverSeqObj = NULL;
	if(LinkedObjVC->MouseOverObject)
	{
		MouseOverSeqObj = Cast<USequenceObject>(LinkedObjVC->MouseOverObject);

		if (MouseOverSeqObj != NULL)
		{
			// See if its a SequenceOp.
			USequenceOp* MouseOverSeqOp = Cast<USequenceOp>(MouseOverSeqObj);
			if(MouseOverSeqOp)
			{
				// Need to convert from visible index to actual connector index.
				MouseOverIndex = MouseOverSeqOp->VisibleIndexToActualIndex(LinkedObjVC->MouseOverConnType, LinkedObjVC->MouseOverConnIndex);
			}
		}
	}

	if(Sequence)
	{
		Sequence->DrawSequence(Canvas, SelectedSeqObjs, MouseOverSeqObj, LinkedObjVC->MouseOverConnType, MouseOverIndex, appSeconds() - LinkedObjVC->MouseOverTime, bDrawCurves);
	}
}

/** PORT3240: retail 0x110EA620. */
void WxHuxleyAIEditor::UpdatePropertyWindow()
{
	PropertyWindow->SetObjectArray( SelectedSeqObjs, 1,1,0 );
}

/** PORT3240: retail 0x110EBDD0. */
void WxHuxleyAIEditor::EmptySelection()
{
	SelectedSeqObjs.Empty();
	if (PropertyWindow != NULL)
	{
		PropertyWindow->SetObject(NULL,FALSE,FALSE,FALSE);
	}
}

/**
 * Adds an object to the selection.
 *
 * PORT3240: retail 0x110F26F0. Non-group objects are added to SelectedSeqObjs and SelectedActionObjs. Selecting a group
 * (HuxleySeqAIAct_Group) looks it up in the ParentSequenceBindingMap; when it is already bound and actions are selected
 * the user is asked "Do you move to sequences?" and the selected actions are moved into the group.
 */
void WxHuxleyAIEditor::AddToSelection( UObject* Obj )
{
	UClass* GroupClass = HuxGetGroupClass();

	if( GroupClass && !Obj->IsA(GroupClass) )
	{
		if( Obj->IsA(USequenceObject::StaticClass()) )
		{
			SelectedSeqObjs.AddUniqueItem( (USequenceObject*)Obj );
			((USequenceObject*)Obj)->OnSelected();
			SelectedActionObjs.AddUniqueItem( (USequenceObject*)Obj );
			((USequenceObject*)Obj)->OnSelected();
		}
		return;
	}

	USequenceObject* GroupObj = (USequenceObject*)Obj;
	USequenceObject** BoundEntry = ParentSequenceBindingMap.Find( GroupObj );
	if( !BoundEntry )
	{
		ParentSequenceBindingMap.Set( GroupObj, GroupObj );
		return;
	}

	BoundGroup = *BoundEntry;
	if( SelectedActionObjs.Num() != 0 )
	{
		if( appMsgf( AMT_YesNo, TEXT("Do you move to sequences?") ) )
		{
			UClass* ActionClass = HuxGetActionClass();
			for( INT ObjIdx = 0; ObjIdx < SelectedActionObjs.Num(); ObjIdx++ )
			{
				USequenceObject* ActionObj = SelectedActionObjs(ObjIdx);
				if( ActionClass && ActionObj->IsA(ActionClass) )
				{
					HuxSetGroupParentSequence( ActionObj, BoundGroup );
				}
				HuxGetGroupElements( BoundGroup ).AddUniqueItem( ActionObj );
			}
		}
	}

	SelectedSeqObjs.AddUniqueItem( GroupObj );
	GroupObj->OnSelected();
}

/** PORT3240: retail 0x110EDC30. */
void WxHuxleyAIEditor::RemoveFromSelection( UObject* Obj )
{
	checkSlow( Obj->IsA(USequenceObject::StaticClass()) );
	if (Obj->IsA(USequenceObject::StaticClass()))
	{
		SelectedSeqObjs.RemoveItem( (USequenceObject*)Obj );
	}
}

/** PORT3240: retail 0x110EBE10. */
UBOOL WxHuxleyAIEditor::IsInSelection( UObject* Obj ) const
{
	checkSlow( Obj->IsA(USequenceObject::StaticClass()) );
	return (Obj->IsA(USequenceObject::StaticClass()) && SelectedSeqObjs.ContainsItem( (USequenceObject*)Obj ));
}

/** PORT3240: retail 0x110E92A0. */
INT WxHuxleyAIEditor::GetNumSelected() const
{
	return SelectedSeqObjs.Num();
}

/** PORT3240: retail 0x110E92B0. */
void WxHuxleyAIEditor::SetSelectedConnector( FLinkedObjectConnector& Connector )
{
	checkSlow( Connector.ConnObj->IsA(USequenceOp::StaticClass()) );
	if (Connector.ConnObj->IsA(USequenceOp::StaticClass()))
	{
		ConnSeqOp = (USequenceOp*)Connector.ConnObj;
		ConnType = Connector.ConnType;
		ConnIndex = ConnSeqOp->VisibleIndexToActualIndex(Connector.ConnType, Connector.ConnIndex);
	}
	else
	{
		ConnSeqOp = NULL;
	}
}

/** PORT3240: retail 0x110E9330. */
FIntPoint WxHuxleyAIEditor::GetSelectedConnLocation(FCanvas* Canvas)
{
	if (ConnSeqOp == NULL)
	{
		return FIntPoint(0,0);
	}
	else
	{
		return ConnSeqOp->GetConnectionLocation(ConnType, ConnIndex);
	}
}

/** PORT3240: retail 0x110E9370. */
INT WxHuxleyAIEditor::GetSelectedConnectorType()
{
	return ConnType;
}

/** PORT3240: retail 0x110E9380. No "can't link to yourself" test (Kismet has one). */
UBOOL WxHuxleyAIEditor::ShouldHighlightConnector(FLinkedObjectConnector& Connector)
{
	checkSlow( Connector.ConnObj->IsA(USequenceOp::StaticClass()) );
	if (Connector.ConnObj->IsA(USequenceOp::StaticClass()))
	{
		USequenceOp* SeqOp = (USequenceOp*)Connector.ConnObj;
		SeqOp->VisibleIndexToActualIndex(Connector.ConnType, Connector.ConnIndex);

		if(LinkedObjVC->bMakingLine)
		{
			// If making line from variable of event, can never link to another type of connector.
			if(ConnType == LOC_VARIABLE || ConnType == LOC_EVENT)
			{
				return FALSE;
			}

			// If making line from input/output, can't link to var/event connector, or to a connector of the same type.
			if(Connector.ConnType == LOC_VARIABLE || Connector.ConnType == LOC_EVENT || Connector.ConnType == ConnType)
			{
				return FALSE;
			}
		}
	}
	return TRUE;
}

/**
 * PORT3240: retail 0x110EA640. Only the disabled flag colours an input/output red (no disabled-in-PIE orange), the
 * event connector colour is (200,0,0).
 */
FColor WxHuxleyAIEditor::GetMakingLinkColor()
{
	if(!LinkedObjVC->bMakingLine)
	{
		// Shouldn't really be here!
		return FColor(0,0,0);
	}

	if( ConnType == LOC_INPUT )
	{
		return ConnSeqOp->InputLinks(ConnIndex).bDisabled ? FColor(255,0,0) : FColor(0,0,0);
	}
	else if( ConnType == LOC_OUTPUT )
	{
		return ConnSeqOp->OutputLinks(ConnIndex).bDisabled ? FColor(255,0,0) : FColor(0,0,0);
	}
	else if(ConnType == LOC_EVENT)
	{
		return FColor(200,0,0);
	}
	else // variable connector
	{
		return FColor( FLinearColor(ConnSeqOp->GetVarConnectorColor(ConnIndex)) * 0.8f );
	}
}

/** PORT3240: retail 0x110EDC90. No NotifyObjectsChanged. */
void WxHuxleyAIEditor::MakeConnectionToConnector( FLinkedObjectConnector& Connector )
{
	check( Connector.ConnObj->IsA(USequenceOp::StaticClass()) );
	USequenceOp* EndSeqOp = (USequenceOp*)Connector.ConnObj;
	INT ActualEndIndex = EndSeqOp->VisibleIndexToActualIndex(Connector.ConnType, Connector.ConnIndex);

	if(ConnType == LOC_INPUT && Connector.ConnType == LOC_OUTPUT)
		MakeLogicConnection((USequenceOp*)Connector.ConnObj, ActualEndIndex, ConnSeqOp, ConnIndex);
	else if(ConnType == LOC_OUTPUT && Connector.ConnType == LOC_INPUT)
		MakeLogicConnection(ConnSeqOp, ConnIndex, (USequenceOp*)Connector.ConnObj, ActualEndIndex);
}

/** PORT3240: retail 0x110F28D0. No FScopedObjectStateChange, no NotifyObjectsChanged. */
void WxHuxleyAIEditor::MakeConnectionToObject( UObject* EndObj )
{
	if (ConnType == LOC_VARIABLE)
	{
		USequenceVariable* SeqVar = Cast<USequenceVariable>(EndObj);
		if (SeqVar != NULL)
		{
			MakeVariableConnection(ConnSeqOp, ConnIndex, SeqVar);
		}
	}
	else
	if (ConnType == LOC_EVENT)
	{
		USequenceEvent *SeqEvt = Cast<USequenceEvent>(EndObj);
		if (SeqEvt != NULL)
		{
			ConnSeqOp->EventLinks(ConnIndex).LinkedEvents.AddUniqueItem(SeqEvt);
			SeqEvt->OnConnect(ConnSeqOp,ConnIndex);
		}
	}
}

/** Called when the user releases the mouse over a link connector holding ALT: breaks the connections. PORT3240: retail 0x110F2960. */
void WxHuxleyAIEditor::AltClickConnector(FLinkedObjectConnector& Connector)
{
	wxCommandEvent DummyEvent( 0, IDM_HAI_BREAK_LINK_ALL );
	OnContextBreakLink( DummyEvent );
}

/** Snaps the selected objects to the grid once the mouse is released. PORT3240: retail 0x110EA740 (no state change notifier). */
void WxHuxleyAIEditor::PositionSelectedObjects()
{
	for (INT Idx = 0; Idx < SelectedSeqObjs.Num(); Idx++)
	{
		USequenceObject *SeqObj = SelectedSeqObjs(Idx);
		SeqObj->SnapPosition(KISMET_GRIDSIZE, AIMaxSequenceSize);
	}
}

/**
 * Updates the position of all objects selected with mouse movement.
 *
 * PORT3240: retail 0x110EDDA0. With CTRL held and exactly one group selected the child actions of the bound group
 * (BoundGroup, set by AddToSelection) are added to the selection first, so the whole group moves.
 */
void WxHuxleyAIEditor::MoveSelectedObjects( INT DeltaX, INT DeltaY )
{
	FViewport* Viewport = LinkedObjVC->Viewport;
	UBOOL bCtrlDown = Viewport->KeyState(KEY_LeftControl) || Viewport->KeyState(KEY_RightControl);
	if( bCtrlDown && SelectedSeqObjs.Num() == 1 )
	{
		UClass* GroupClass = HuxGetGroupClass();
		if( ( !GroupClass || SelectedSeqObjs(0)->IsA(GroupClass) ) && BoundGroup )
		{
			TArray<USequenceObject*>& Elements = HuxGetGroupElements( BoundGroup );
			for( INT ElementIdx = 0; ElementIdx < Elements.Num(); ElementIdx++ )
			{
				SelectedSeqObjs.AddUniqueItem( Elements(ElementIdx) );
				Elements(ElementIdx)->OnSelected();
			}
		}
	}

	for(INT i=0; i<SelectedSeqObjs.Num(); i++)
	{
		USequenceObject* SeqObj = SelectedSeqObjs(i);

		SeqObj->ObjPosX += DeltaX;
		SeqObj->ObjPosY += DeltaY;
	}
}

/** PORT3240: retail 0x110EDEB0. */
void WxHuxleyAIEditor::OnMouseOver(UObject* Obj)
{
	USequenceObject* SeqObj = NULL;
	if(Obj)
	{
		SeqObj = CastChecked<USequenceObject>(Obj);
	}

	StatusBar->SetMouseOverObject( SeqObj );
}

/** PORT3240: retail 0x110EA770. */
void WxHuxleyAIEditor::BeginTransactionOnSelected()
{
	GEditor->Trans->Begin( TEXT("LinkedObject Modify") );

	for(INT i=0; i<SelectedSeqObjs.Num(); i++)
	{
		USequenceObject* SeqObj = SelectedSeqObjs(i);
		SeqObj->Modify();
	}
}

/** PORT3240: retail 0x110E9420. */
void WxHuxleyAIEditor::EndTransactionOnSelected()
{
	GEditor->Trans->End();
}

/** Take the current view position and store it in the sequence object. PORT3240: retail 0x110E9610. */
void WxHuxleyAIEditor::ViewPosChanged()
{
	Sequence->DefaultViewX = LinkedObjVC->Origin2D.X;
	Sequence->DefaultViewY = LinkedObjVC->Origin2D.Y;
	Sequence->DefaultViewZoom = LinkedObjVC->Zoom2D;
}

/**
 * Handling for dragging on 'special' hit proxies: the resizing handle of comment (USequenceFrame) and group
 * (HuxleySeqAIAct_Group) objects. Only handles SpecialIndex 1 with exactly one selected object.
 *
 * PORT3240: retail 0x110EA9E0.
 */
void WxHuxleyAIEditor::SpecialDrag( INT DeltaX, INT DeltaY, INT NewX, INT NewY, INT SpecialIndex )
{
	// Can only 'special drag' one object at a time.
	if(SelectedSeqObjs.Num() != 1)
	{
		return;
	}

	USequenceObject* SelectedObj = SelectedSeqObjs(0);
	USequenceFrame* SeqFrame = Cast<USequenceFrame>(SelectedObj);
	UClass* GroupClass = HuxGetGroupClass();
	UBOOL bIsGroup = GroupClass && SelectedObj->IsA(GroupClass);

	if( (SeqFrame || bIsGroup) && SpecialIndex == 1 )
	{
		if( SeqFrame )
		{
			SeqFrame->SizeX += DeltaX;
			SeqFrame->SizeX = ::Max<INT>(SeqFrame->SizeX, 64);

			SeqFrame->SizeY += DeltaY;
			SeqFrame->SizeY = ::Max<INT>(SeqFrame->SizeY, 64);
		}
		else
		{
			INT& GroupSizeX = HuxGetGroupSize( SelectedObj, TEXT("SizeX") );
			INT& GroupSizeY = HuxGetGroupSize( SelectedObj, TEXT("SizeY") );
			GroupSizeX += DeltaX;
			GroupSizeX = ::Max<INT>(GroupSizeX, 64);
			GroupSizeY += DeltaY;
			GroupSizeY = ::Max<INT>(GroupSizeY, 64);
		}
	}
}

/**
 * Double click on an object: comment edit, matinee, actor select, sub sequence.
 *
 * PORT3240: retail 0x110F24B0. The AI editor has no variable/remote event/helper class handling and uses the plain
 * string entry dialog with the fixed default text "Comment".
 */
void WxHuxleyAIEditor::DoubleClickedObject(UObject* Obj)
{
	if ( Obj->IsA(USequenceFrame::StaticClass()) )
	{
		USequenceFrame* Comment = (USequenceFrame*)(Obj);
		WxDlgGenericStringEntry dlg;
		INT Result = dlg.ShowModal( TEXT("EditComment"), TEXT("CommentText"), TEXT("Comment") );
		if (Result == wxID_OK)
		{
			Comment->ObjComment = dlg.GetEnteredString();
		}
	}
	else if ( Obj->IsA(USeqAct_Interp::StaticClass()) )
	{
		USeqAct_Interp* InterpAct = (USeqAct_Interp*)(Obj);
		// Release the mouse before we pop up the Matinee window.
		LinkedObjVC->Viewport->LockMouseToWindow(FALSE);
		LinkedObjVC->Viewport->Invalidate();

		// Open matinee to edit the selected Interp action.
		OpenMatinee(InterpAct);
	}
	else if ( Obj->IsA(USeqVar_Object::StaticClass()) )
	{
		USeqVar_Object *objVar = (USeqVar_Object*)Obj;
		if (objVar->ObjValue != NULL &&
			objVar->ObjValue->IsA(AActor::StaticClass()))
		{
			AActor *Actor = (AActor*)(objVar->ObjValue);
			// Select the actor and move the camera to a view of this actor.
			GEditor->SelectNone( FALSE, TRUE );
			GEditor->SelectActor( Actor, TRUE, NULL, TRUE );
			GEditor->MoveViewportCamerasToActor( *Actor, FALSE );
		}
	}
	else if ( Obj->IsA(USequenceEvent::StaticClass()) )
	{
		// select the associated actor and move the camera
		USequenceEvent *evt = (USequenceEvent*)(Obj);
		AActor* EvtOriginator = evt->Originator;
		if (EvtOriginator != NULL)
		{
			GEditor->SelectNone( FALSE, TRUE );
			GEditor->SelectActor( EvtOriginator, TRUE, NULL, TRUE );
			GEditor->MoveViewportCamerasToActor( *EvtOriginator, FALSE );
		}
	}
	else if ( Obj->IsA(USequence::StaticClass()) )
	{
		// make it the active sequence
		ChangeActiveSequence((USequence*)Obj, TRUE);
		GEditor->Trans->Reset( TEXT("Open AI Editor") );
	}
}

/**
 * Executed when user clicks and releases on background without moving mouse much. The Huxley AI editor key bindings
 * (UHuxleyAIEditorBindings) decide whether an object is spawned now. If we return 'TRUE' the current selection is released.
 *
 * PORT3240: retail 0x110F4940. Replaces Kismet's NewShorcutObject/ClickOnBackground pair: no IsValidSequenceClass test,
 * a missing/invalid class clears BoundGroup and SelectedActionObjs, any valid class returns FALSE even if no object was created.
 */
UBOOL WxHuxleyAIEditor::ClickOnBackground()
{
	UClass* NewSeqObjClass = NULL;

	// Use default object (properties set from ..Editor.ini) for bindings.
	UHuxleyAIEditorBindings* Bindings = (UHuxleyAIEditorBindings*)(UHuxleyAIEditorBindings::StaticClass()->GetDefaultObject());
	UBOOL bCtrlDown = (LinkedObjVC->Viewport->KeyState(KEY_LeftControl) || LinkedObjVC->Viewport->KeyState(KEY_RightControl));

	// Iterate over each bind and see if we are holding those keys down.
	for(INT i=0; i<Bindings->Bindings.Num() && !NewSeqObjClass; i++)
	{
		FHuxleyAIEditorKeyBind& Bind = Bindings->Bindings(i);
		UBOOL bKeyCorrect = LinkedObjVC->Viewport->KeyState( Bind.Key );
		UBOOL bCtrlCorrect = (bCtrlDown == Bind.bControl);
		if(bKeyCorrect && bCtrlCorrect)
		{
			NewSeqObjClass = FindObject<UClass>(ANY_PACKAGE, *Bind.SeqObjClassName.ToString());
		}
	}

	if( NewSeqObjClass && NewSeqObjClass->IsChildOf(USequenceObject::StaticClass()) )
	{
		// Slight hack special case for creating subsequences from selected...
		if( NewSeqObjClass == USequence::StaticClass() )
		{
			// Unlock mouse from viewport so you can move cursor to 'New Sequence Name' diaog.
			LinkedObjVC->Viewport->LockMouseToWindow(FALSE);

			wxCommandEvent DummyEvent;
			OnContextCreateSequence( DummyEvent );
		}
		else
		{
			INT NewPosX = (LinkedObjVC->NewX - LinkedObjVC->Origin2D.X)/LinkedObjVC->Zoom2D;
			INT NewPosY = (LinkedObjVC->NewY - LinkedObjVC->Origin2D.Y)/LinkedObjVC->Zoom2D;

			NewSequenceObject(NewSeqObjClass, NewPosX, NewPosY);
		}
		return FALSE;
	}

	BoundGroup = NULL;
	SelectedActionObjs.Empty();
	return TRUE;
}

/**
 * Handles keyboard input in the viewport.
 *
 * PORT3240: retail 0x110F4C30. Only key presses are handled (no PageUp/PageDown and no remote event shortcut).
 */
void WxHuxleyAIEditor::EdHandleKeyInput(FViewport* Viewport, FName Key, EInputEvent Event)
{
	UBOOL bCtrlDown = Viewport->KeyState(KEY_LeftControl) || Viewport->KeyState(KEY_RightControl);
	UBOOL bShiftDown = Viewport->KeyState(KEY_LeftShift) || Viewport->KeyState(KEY_RightShift);

	if( Event == IE_Pressed )
	{
		if( Key == KEY_Delete )
		{
			DeleteSelected();
		}
		else if( (bCtrlDown && Key == KEY_W) || (bShiftDown && Key == KEY_D) )
		{
			AIEditorCopy();
			AIEditorPaste();
		}
		else if( Key == KEY_BackSpace )
		{
			CenterViewOnSeqObj(Sequence);
		}
		else if( bCtrlDown && Key == KEY_C )
		{
			AIEditorCopy();
		}
		else if( bCtrlDown && Key == KEY_V )
		{
			AIEditorPaste();
		}
		else if( bCtrlDown && Key == KEY_X )
		{
			AIEditorCopy();
			DeleteSelected();
		}
		else if( bCtrlDown && Key == KEY_Z )
		{
			AIEditorUndo();
		}
		else if( bCtrlDown && Key == KEY_Y )
		{
			AIEditorRedo();
		}
		else if( Key == KEY_C )
		{
			if(SelectedSeqObjs.Num() > 0)
			{
				NewSequenceObject( USequenceFrame::StaticClass(), 0, 0 );
			}
		}
		else if( Key == KEY_A )
		{
			wxCommandEvent DummyEvent;
			OnButtonZoomToFit( DummyEvent );
		}
		else if( bCtrlDown && Key == KEY_Tab )
		{
			if(OldSequence)
			{
				ChangeActiveSequence(OldSequence, TRUE);
			}
		}
		else if (Key == KEY_Equals || Key == KEY_Add)
		{
			if (SelectedSeqObjs.Num() > 0)
			{
				ShowConnectors(SelectedSeqObjs);
			}
			else
			{
				ShowConnectors(Sequence->SequenceObjects);
			}
		}
		else if (Key == KEY_Underscore || Key == KEY_Subtract)
		{
			if (SelectedSeqObjs.Num() > 0)
			{
				HideConnectors(Sequence,SelectedSeqObjs);
			}
			else
			{
				HideConnectors(Sequence,Sequence->SequenceObjects);
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	Event table (retail static initialiser 0x11C76750, base table wxFrame::sm_eventTable)
-----------------------------------------------------------------------------*/

// PORT3240: the retail table has no EVT_SIZE entry (OnSize was not ported: the Kismet OnSize only refreshed the viewport)
// and no entries for IDM_SEARCH_REMOTEEVENTS, IDM_KISMET_TOGGLE_DISABLE_LINK_PIE, IDM_KISMET_SET_INPUT_DELAY and the comment
// style items. The tool entries share their ids with the menu entries (EVT_TOOL == EVT_MENU in wx), so the second
// IDM_HAI_RENAMESEQ entry never gets called (as in retail).
BEGIN_EVENT_TABLE( WxHuxleyAIEditor, WxIconizedFrame )
	EVT_CLOSE( WxHuxleyAIEditor::OnClose )
	EVT_MENU_RANGE( IDM_HAI_NEW_SEQUENCE_OBJECT_START, IDM_HAI_NEW_SEQUENCE_OBJECT_END, WxHuxleyAIEditor::OnContextNewScriptingObject )
	EVT_MENU_RANGE( IDM_HAI_NEW_SEQUENCE_EVENT_START, IDM_HAI_NEW_SEQUENCE_EVENT_END, WxHuxleyAIEditor::OnContextNewScriptingEventContext )
	EVT_MENU( IDM_HAI_UPDATE_ACTION, WxHuxleyAIEditor::OnContextUpdateAction )
	EVT_MENU( IDM_HAI_NEW_VARIABLE_OBJ_CONTEXT, WxHuxleyAIEditor::OnContextNewScriptingObjVarContext )
	EVT_MENU( IDM_HAI_CREATE_LINKED_VARIABLE, WxHuxleyAIEditor::OnContextCreateLinkedVariable )
	EVT_MENU( IDM_HAI_CLEAR_VARIABLE, WxHuxleyAIEditor::OnContextClearVariable )
	EVT_MENU( IDM_HAI_BREAK_LINK_ALL, WxHuxleyAIEditor::OnContextBreakLink )
	EVT_MENU( IDM_HAI_TOGGLE_DISABLE_LINK, WxHuxleyAIEditor::OnContextToggleLink )
	EVT_MENU( IDM_HAI_COPY_CONNECTIONS, WxHuxleyAIEditor::OnContextCopyConnections )
	EVT_MENU( IDM_HAI_CUT_CONNECTIONS, WxHuxleyAIEditor::OnContextCopyConnections )
	EVT_MENU( IDM_HAI_PASTE_CONNECTIONS, WxHuxleyAIEditor::OnContextPasteConnections )
	EVT_MENU_RANGE( IDM_HAI_BREAK_LINK_START, IDM_HAI_BREAK_LINK_END, WxHuxleyAIEditor::OnContextBreakLink )
	EVT_MENU( IDM_HAI_RENAMESEQ, WxHuxleyAIEditor::OnContextRenameSequence )
	EVT_MENU( IDM_HAI_DELETE_OBJECT, WxHuxleyAIEditor::OnContextDelSeqObject )
	EVT_MENU( IDM_HAI_SELECT_EVENT_ACTORS, WxHuxleyAIEditor::OnContextSelectEventActors )
	EVT_MENU( IDM_HAI_FIRE_EVENT, WxHuxleyAIEditor::OnContextFireEvent )
	EVT_MENU( IDM_HAI_OPEN_INTERPEDIT, WxHuxleyAIEditor::OnContextOpenInterpEdit )
	EVT_MENU( IDM_HAI_SWITCH_ADD, WxHuxleyAIEditor::OnContextSwitchAdd )
	EVT_MENU( IDM_HAI_SWITCH_REMOVE, WxHuxleyAIEditor::OnConextSwitchRemove )
	EVT_MENU( IDM_HAI_BUTTON_ZOOMTOFIT, WxHuxleyAIEditor::OnButtonZoomToFit )
	EVT_MENU( IDM_HAI_BREAK_ALL_OP_LINKS, WxHuxleyAIEditor::OnContextBreakAllOpLinks )
	EVT_MENU( IDM_HAI_HIDE_CONNECTORS, WxHuxleyAIEditor::OnContextHideConnectors )
	EVT_MENU( IDM_HAI_SHOW_CONNECTORS, WxHuxleyAIEditor::OnContextShowConnectors )
	EVT_MENU( IDM_HAI_FIND_NAMEDVAR_USES, WxHuxleyAIEditor::OnContextFindNamedVarUses )
	EVT_MENU( IDM_HAI_FIND_NAMEDVAR, WxHuxleyAIEditor::OnContextFindNamedVarDefs )
	EVT_MENU( IDM_HAI_CREATE_SEQUENCE, WxHuxleyAIEditor::OnContextCreateSequence )
	EVT_MENU( IDM_HAI_EXPORT_SEQUENCE, WxHuxleyAIEditor::OnContextExportSequence )
	EVT_MENU( IDM_HAI_IMPORT_SEQUENCE, WxHuxleyAIEditor::OnContextImportSequence )
	EVT_MENU( IDM_HAI_PASTE_HERE, WxHuxleyAIEditor::OnContextPasteHere )
	EVT_MENU( IDM_HAI_LINK_ACTOR_TO_EVT, WxHuxleyAIEditor::OnContextLinkEvent )
	EVT_MENU( IDM_HAI_LINK_ACTOR_TO_OBJ, WxHuxleyAIEditor::OnContextLinkObject )
	EVT_MENU( IDM_HAI_SELECT_ASSIGNED, WxHuxleyAIEditor::OnContextSelectAssigned )
	EVT_MENU( IDM_HAI_INSERT_ACTOR_TO_OBJLIST, WxHuxleyAIEditor::OnContextInsertIntoObjectList )
	EVT_MENU( IDM_HAI_REMOVE_ACTOR_FROM_OBJLIST, WxHuxleyAIEditor::OnContextInsertIntoObjectList )
	EVT_TOOL( IDM_HAI_PARENTSEQ, WxHuxleyAIEditor::OnButtonParentSequence )
	EVT_TOOL( IDM_HAI_RENAMESEQ, WxHuxleyAIEditor::OnButtonRenameSequence )
	EVT_TOOL( IDM_HAI_BUTTON_HIDE_CONNECTORS, WxHuxleyAIEditor::OnButtonHideConnectors )
	EVT_TOOL( IDM_HAI_BUTTON_SHOW_CONNECTORS, WxHuxleyAIEditor::OnButtonShowConnectors )
	EVT_TOOL( IDM_HAI_BUTTON_SHOW_CURVES, WxHuxleyAIEditor::OnButtonShowCurves )
	EVT_TOOL( IDM_HAI_OPENSEARCH, WxHuxleyAIEditor::OnOpenSearch )
	EVT_TOOL( IDM_HAI_OPENUPDATE, WxHuxleyAIEditor::OnOpenUpdate )
	EVT_TOOL( IDM_HAI_OPENNEWWINDOW, WxHuxleyAIEditor::OnOpenNewWindow )
	EVT_TREE_SEL_CHANGED( IDM_HAI_TREE, WxHuxleyAIEditor::OnTreeItemSelected )
	EVT_TREE_ITEM_EXPANDING( IDM_HAI_TREE, WxHuxleyAIEditor::OnTreeExpanding )
	EVT_TREE_ITEM_COLLAPSED( IDM_HAI_TREE, WxHuxleyAIEditor::OnTreeCollapsed )
	EVT_BUTTON( IDM_HAI_DOSEARCH, WxHuxleyAIEditor::OnDoSearch )
	EVT_TEXT_ENTER( IDM_HAI_SEARCHENTRY, WxHuxleyAIEditor::OnDoSearch )
	EVT_LISTBOX( IDM_HAI_SEARCHRESULT, WxHuxleyAIEditor::OnSearchResultChanged )
	EVT_MENU_RANGE( IDM_HAI_EXPOSE_VARIABLE_START, IDM_HAI_EXPOSE_VARIABLE_END, WxHuxleyAIEditor::OnContextExposeVariable )
	EVT_MENU( IDM_HAI_REMOVE_VARIABLE, WxHuxleyAIEditor::OnContextRemoveVariable )
	EVT_MENU_RANGE( IDM_HAI_EXPOSE_OUTPUT_START, IDM_HAI_EXPOSE_OUTPUT_END, WxHuxleyAIEditor::OnContextExposeOutput )
	EVT_MENU( IDM_HAI_REMOVE_OUTPUT, WxHuxleyAIEditor::OnContextRemoveOutput )
	EVT_MENU( IDM_HAI_SET_OUTPUT_DELAY, WxHuxleyAIEditor::OnContextSetOutputDelay )
	EVT_MENU_RANGE( IDM_HAI_NEW_SEQUENCE_ACTION_START, IDM_HAI_NEW_SEQUENCE_ACTION_END, WxHuxleyAIEditor::OnContextNewScriptingObjectA )
	EVT_MENU_RANGE( IDM_HAI_NEW_SEQUENCE_EVENTCLASS_START, IDM_HAI_NEW_SEQUENCE_EVENTCLASS_END, WxHuxleyAIEditor::OnContextNewScriptingObjectB )
END_EVENT_TABLE()

#endif
