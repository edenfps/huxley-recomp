/*=============================================================================
	Port3240_HuxleyAIEditorCommands.cpp: WxHuxleyAIEditor command handlers and sequence tools (see HuxleyAIEditor.h).

	PORT3240: reconstructed from the retail 2010 HuxleyMMOGame.exe (base 0x10900000), retail source file
	".\Src\HuxleyAIEditor.cpp", code range 0x110EED00..0x110F5420 plus the handlers in 0x110EAAC0..0x110EBFD0.
	The retail editor is a copy of the 2007 Kismet editor (WxKismet) from an earlier engine drop; the retail
	behaviour is ported (hard coded English strings, explicit GEditor->Trans Begin/End, explicit Modify() calls and
	no FScopedObjectStateChange / Localize()), the structure is copied from Kismet.cpp where it is identical.

	Menu/event IDs: the retail event table binds a private id range 27134..27179 to these handlers, the handlers themselves
	compare against the old Kismet enum values (10595/10596/10701/10708...). Both id sets are in HuxleyAIEditor.h
	(IDM_HAI_* = event table, IDM_HAIM_* = values the retail menus use).
=============================================================================*/

#include "UnrealEd.h"
#include "Factories.h"
#include "UnLinkedObjEditor.h"
#include "HuxleyAIEditor.h"
#include "EngineSequenceClasses.h"
#include "EnginePrefabClasses.h"
#include "UnLinkedObjDrawUtils.h"
#include "ScopedTransaction.h"
#include "Properties.h"
#include "DlgRename.h"
#include "Port3240_HuxleyEdClasses.h"

#if GAMENAME == HUXLEYGAME

// Retail statics dword_123718C4 / C8 / CC / D0 (same values as the Kismet ones).
static INT	AIMultiEventSpacing = 100;
static INT	AIPasteOffset = 30;
static INT	AIFitCommentToSelectedBorder = 15;
/** Maximum region that is valid for sequence objects to exist in. */
static INT	AIMaxSequenceSize = 10000;

/** Transaction helper that mirrors the retail GEditor->Trans->Begin()/End()/Cancel() pairs (retail has no scoped class). */
struct FAIEditorTrans
{
	FAIEditorTrans( const TCHAR* Name ) : Index( GEditor->Trans->Begin( Name ) ), bOpen( TRUE ) {}
	~FAIEditorTrans() { End(); }
	void End() { if( bOpen ) { bOpen = FALSE; GEditor->Trans->End(); } }
	void Cancel() { if( bOpen ) { bOpen = FALSE; GEditor->Trans->Cancel( Index ); } }
	INT Index;
	UBOOL bOpen;
};

/*-----------------------------------------------------------------------------
	Copy / paste of sequence objects
-----------------------------------------------------------------------------*/

/**
 * Takes the contents of the windows clipboard and uses USequenceFactory to create new SequenceObjects.
 * If bAtMousePos is TRUE the pasted objects are moved so the top left corner of their bounding box is at the
 * current mouse position.
 *
 * PORT3240: retail 0x110EED00 (AIEditorPaste). Differences to Kismet: no SeqObjPosIsValid check, the pasted objects are
 * offset by PasteOffset*PasteCount, the tree control is only rebuilt if a sequence was pasted, no OnPasted/NotifyObjectsChanged.
 */
void WxHuxleyAIEditor::AIEditorPaste(UBOOL bAtMousePos)
{
	UBOOL bPastedSequence = FALSE;

	{
		FAIEditorTrans Transaction( TEXT("Paste") );
		Sequence->Modify();

		PasteCount++;

		// Get pasted text.
		FString PasteString = appClipboardPaste();
		const TCHAR* Paste = *PasteString;

		USequenceFactory* Factory = new USequenceFactory;
		Factory->FactoryCreateText( NULL, Sequence, NAME_None, RF_Transactional, NULL, TEXT("paste"), Paste, Paste+appStrlen(Paste), GWarn );

		// Select the newly pasted stuff, and offset a bit.
		EmptySelection();

		for ( USelection::TObjectIterator It( GEditor->GetSelectedObjects()->ObjectItor() ) ; It ; ++It )
		{
			USequenceObject* NewSeqObj = Cast<USequenceObject>( *It );
			if ( NewSeqObj )
			{
				AddToSelection(NewSeqObj);

				NewSeqObj->ParentSequence = Sequence;
				NewSeqObj->ObjPosX += AIPasteOffset * PasteCount;
				NewSeqObj->ObjPosY += AIPasteOffset * PasteCount;

				if ( Cast<USequence>(NewSeqObj) )
				{
					bPastedSequence = TRUE;
				}
			}
		}

		// Update property window to reflect new selection.
		UpdatePropertyWindow();

		// If we want to paste the copied objects at the current mouse position and we actually pasted something...
		if(bAtMousePos && SelectedSeqObjs.Num() > 0)
		{
			// First calculate current bounding box of selection.
			FIntRect SelectedBox = CalcBoundingBoxOfSelected();
			if(SelectedBox.Area() > 0)
			{
				// Amount we need to move it by.
				INT DeltaX = (INT)((FLOAT)(LinkedObjVC->NewX - LinkedObjVC->Origin2D.X)/LinkedObjVC->Zoom2D) - SelectedBox.Min.X;
				INT DeltaY = (INT)((FLOAT)(LinkedObjVC->NewY - LinkedObjVC->Origin2D.Y)/LinkedObjVC->Zoom2D) - SelectedBox.Min.Y;

				// Apply to all selected objects.
				for(INT i=0; i<SelectedSeqObjs.Num(); i++)
				{
					SelectedSeqObjs(i)->ObjPosX += DeltaX;
					SelectedSeqObjs(i)->ObjPosY += DeltaY;
				}
			}
		}
	} // transaction

	if ( bPastedSequence )
	{
		RebuildTreeControl();
	}

	ClearCopiedConnections();

	// We may have pasted a variable with a VarName, so update status of SeqVar_Named
	GetRootSequence()->UpdateNamedVarStatus();
	GetRootSequence()->UpdateInterpActionConnectors();

	RefreshViewport();
}

/**
 * Exports the selected sequence objects to text and puts them into the windows clipboard.
 *
 * PORT3240: retail 0x110F3740 (AIEditorCopy). No clearing of the TagImp/TagExp flags (Kismet does).
 */
void WxHuxleyAIEditor::AIEditorCopy()
{
	USelection* SelectionSet = GEditor->GetSelectedObjects();

	// Add sequence objects selected in the editor to global selection so the USequenceExporterT3D knows which objects to export.
	SelectionSet->SelectNone( USequenceObject::StaticClass() );
	for(INT i=0; i<SelectedSeqObjs.Num(); i++)
	{
		// Check that we are not trying to copy a Matinee action while its open in the Matinee tool.
		USeqAct_Interp* Interp = Cast<USeqAct_Interp>( SelectedSeqObjs(i) );
		if( Interp && Interp->bIsBeingEdited )
		{
			appMsgf( AMT_OK, TEXT("Selected Matinee Action Is Being Edited - Please Close Before Doing This.") );
			return;
		}

		SelectionSet->Select( SelectedSeqObjs(i) );
	}

	FStringOutputDevice Ar;
	const FExportObjectInnerContext Context;
	UExporter::ExportToOutputDevice( &Context, Sequence, NULL, Ar, TEXT("copy"), 0, PPF_ExportsNotFullyQualified );
	appClipboardCopy( *Ar );

	PasteCount = 0;

	SelectionSet->SelectNone( USequenceObject::StaticClass() );
}

/** Invalidates any copied connections. (Inlined in the retail code, e.g. 0x110EEC10 / 0x110F2DF0.) */
void WxHuxleyAIEditor::ClearCopiedConnections()
{
	CopyConnInfo.Empty();
}

/** Handler for the 'Paste Here' context menu entry. PORT3240: retail 0x110F0F70. */
void WxHuxleyAIEditor::OnContextPasteHere(wxCommandEvent& In)
{
	AIEditorPaste(TRUE);
}

/*-----------------------------------------------------------------------------
	Copy / cut / paste of connections
-----------------------------------------------------------------------------*/

/**
 * Copies all links of the selected connector so they can be applied to a new connector (also 'Cut').
 *
 * PORT3240: retail 0x110EF0B0 (event table ids 27142 and 27143). The retail code compares the event id against
 * IDM_HAIM_CUT_CONNECTIONS (10708) to detect 'Cut'. No Modify()/transaction for the cut.
 */
void WxHuxleyAIEditor::OnContextCopyConnections( wxCommandEvent &In )
{
	CopyConnInfo.Empty();

	// FIRST ITEM IS ALWAYS THE COPIED CONNECTOR/INDEX
	CopyConnInfo.AddItem( FCopyConnInfo(ConnSeqOp, ConnIndex) );

	// If copying from an output - quite easy - just copy the contents of that connectors Links array.
	if(ConnType == LOC_OUTPUT)
	{
		CopyConnType = LOC_OUTPUT;

		FSeqOpOutputLink& OutLink = ConnSeqOp->OutputLinks(ConnIndex);
		for(INT i=0; i<OutLink.Links.Num(); i++)
		{
			CopyConnInfo.AddItem( FCopyConnInfo(OutLink.Links(i).LinkedOp, OutLink.Links(i).InputLinkIdx) );
		}

		// For CUT, just empty output links
		if( In.GetId() == IDM_HAIM_CUT_CONNECTIONS )
		{
			OutLink.Links.Empty();
		}
	}
	// If copying from an input - must find all places that link to us
	else if(ConnType == LOC_INPUT)
	{
		CopyConnType = LOC_INPUT;

		// iterate through all other objects, looking for output links that point to this op
		for (INT chkIdx = 0; chkIdx < Sequence->SequenceObjects.Num(); chkIdx++)
		{
			USequenceOp *ChkOp = Cast<USequenceOp>(Sequence->SequenceObjects(chkIdx));
			if (ChkOp != NULL)
			{
				// iterate through this op's output links
				for (INT linkIdx = 0; linkIdx < ChkOp->OutputLinks.Num(); linkIdx++)
				{
					FSeqOpOutputLink& OutLink = ChkOp->OutputLinks(linkIdx);

					// iterate through all the inputs linked to this output
					for (INT inputIdx = 0; inputIdx < OutLink.Links.Num(); inputIdx++)
					{
						if( OutLink.Links(inputIdx).LinkedOp == ConnSeqOp &&
							OutLink.Links(inputIdx).InputLinkIdx == ConnIndex )
						{
							CopyConnInfo.AddItem( FCopyConnInfo(ChkOp, linkIdx) );

							// For CUT, remove each link seperately
							if( In.GetId() == IDM_HAIM_CUT_CONNECTIONS )
							{
								OutLink.Links.Remove( inputIdx-- , 1 );
							}
						}
					}
				}
			}
		}
	}
	else
	if( ConnType == LOC_VARIABLE )
	{
		CopyConnType = LOC_VARIABLE;

		FSeqVarLink& VarLink = ConnSeqOp->VariableLinks(ConnIndex);
		for( INT VarIdx = 0; VarIdx < VarLink.LinkedVariables.Num(); VarIdx++ )
		{
			CopyConnInfo.AddItem( FCopyConnInfo(VarLink.LinkedVariables(VarIdx), -1) );
		}

		// For CUT, just empty variable links
		if( In.GetId() == IDM_HAIM_CUT_CONNECTIONS )
		{
			VarLink.LinkedVariables.Empty();
		}
	}
	else
	if( ConnType == LOC_EVENT )
	{
		CopyConnType = LOC_EVENT;

		FSeqEventLink& EventLink = ConnSeqOp->EventLinks(ConnIndex);
		for( INT EventIdx = 0; EventIdx < EventLink.LinkedEvents.Num(); EventIdx++ )
		{
			CopyConnInfo.AddItem( FCopyConnInfo(EventLink.LinkedEvents(EventIdx), -1) );
		}

		// For CUT, just empty event links
		if( In.GetId() == IDM_HAIM_CUT_CONNECTIONS )
		{
			EventLink.LinkedEvents.Empty();
		}
	}
}

/**
 * Applies the copied connections to the selected connector.
 *
 * PORT3240: retail 0x110EF470 (event table id 27144). No NotifyObjectsChanged at the end.
 */
void WxHuxleyAIEditor::OnContextPasteConnections( wxCommandEvent &In )
{
	// Must be something to paste
	if(	(CopyConnInfo.Num() == 0) )
	{
		return;
	}

	// If copying between matching connector types
	if( CopyConnType == ConnType )
	{
		// Make appropriate logic connections (SKIP FIRST ITEM - THAT IS THE COPIED CONNECTOR/INDEX)
		if( CopyConnType == LOC_INPUT )
		{
			for(INT i=1; i<CopyConnInfo.Num(); i++)
			{
				MakeLogicConnection( Cast<USequenceOp>(CopyConnInfo(i).SeqObject), CopyConnInfo(i).ConnIndex, ConnSeqOp, ConnIndex );
			}
		}
		else
		if( CopyConnType == LOC_OUTPUT )
		{
			for(INT i=1; i<CopyConnInfo.Num(); i++)
			{
				MakeLogicConnection( ConnSeqOp, ConnIndex, Cast<USequenceOp>(CopyConnInfo(i).SeqObject), CopyConnInfo(i).ConnIndex );
			}
		}
		else
		if( CopyConnType == LOC_VARIABLE )
		{
			for( INT i = 1; i < CopyConnInfo.Num(); i++ )
			{
				USequenceVariable* Var = Cast<USequenceVariable>(CopyConnInfo(i).SeqObject);
				if( Var )
				{
					MakeVariableConnection( ConnSeqOp, ConnIndex, Var );
				}
			}
		}
		else
		if( CopyConnType == LOC_EVENT )
		{
			for( INT i = 1; i < CopyConnInfo.Num(); i++ )
			{
				USequenceEvent* Event = Cast<USequenceEvent>(CopyConnInfo(i).SeqObject);
				if( Event )
				{
					MakeConnectionToObject( Event );
				}
			}
		}
	}
	else
	// Otherwise, if copying from input to output
	if( CopyConnType == LOC_INPUT &&
		ConnType == LOC_OUTPUT )
	{
		// Make the connection instead of copying all the links (Stored as the first item)
		MakeLogicConnection( ConnSeqOp, ConnIndex, Cast<USequenceOp>(CopyConnInfo(0).SeqObject), CopyConnInfo(0).ConnIndex );
	}
	else
	if( CopyConnType == LOC_OUTPUT &&
		ConnType == LOC_INPUT )
	{
		// Make the connection instead of copying all the links (Stored as the first item)
		MakeLogicConnection( Cast<USequenceOp>(CopyConnInfo(0).SeqObject), CopyConnInfo(0).ConnIndex, ConnSeqOp, ConnIndex );
	}
}

/*-----------------------------------------------------------------------------
	Deleting
-----------------------------------------------------------------------------*/

/**
 * Deletes the selected sequence objects.
 *
 * PORT3240: retail 0x110F2DF0. Differences to Kismet: transaction named "Delete Selected Keys" (sic), the confirmation
 * message is hard coded ("Are you sure you want to deleted the selected sequence(s)?"), non deletable objects are not
 * unselected first, no NotifyObjectsChanged.
 * (bSilent: not in the retail signature, only skips the confirmation message.)
 */
void WxHuxleyAIEditor::DeleteSelected(UBOOL bSilent)
{
	UBOOL bDeletingSequence = FALSE;
	TArray<USequenceObject*> DeletingSeqs;

	for(INT ObjIdx=0; ObjIdx<SelectedSeqObjs.Num(); ObjIdx++)
	{
		USequence* DelSeq = Cast<USequence>( SelectedSeqObjs(ObjIdx) );
		if(DelSeq)
		{
			bDeletingSequence = TRUE;
			DeletingSeqs.AddItem(DelSeq);
			DelSeq->FindSeqObjectsByClass(USequence::StaticClass(), DeletingSeqs, TRUE);
		}
	}

	// pop up a confirm when deleting sequences
	if (!bSilent && bDeletingSequence && !appMsgf(AMT_YesNo, TEXT("Are you sure you want to deleted the selected sequence(s)?")))
	{
		return;
	}

	if (LinkedObjVC != NULL && Cast<USequenceObject>(LinkedObjVC->MouseOverObject) != NULL &&
		SelectedSeqObjs.ContainsItem((USequenceObject*)(LinkedObjVC->MouseOverObject)))
	{
		LinkedObjVC->MouseOverObject = NULL;
	}

	{
		FAIEditorTrans Transaction( TEXT("Delete Selected Keys") );
		Sequence->RemoveObjects(SelectedSeqObjs);
	}

	// Ensure the SearchWindow (if up) doesn't contain references to deleted SequenceObjects.
	if(SearchWindow)
	{
		SearchWindow->ClearResultsList();
	}

	SelectedSeqObjs.Empty();
	UpdatePropertyWindow();

	// May have deleted a named variable, so update their global status.
	GetRootSequence()->UpdateNamedVarStatus();
	GetRootSequence()->UpdateInterpActionConnectors();

	// We see if there are any PrefabInstances referring to any Sequences we are removing.
	// If they do - set the pointer to NULL.
	for(TObjectIterator<APrefabInstance> It; It; ++It)
	{
		APrefabInstance* PrefabInst = *It;
		if( !PrefabInst->bDeleteMe &&
			!PrefabInst->IsPendingKill() &&
			PrefabInst->SequenceInstance &&
			DeletingSeqs.ContainsItem(PrefabInst->SequenceInstance) )
		{
			PrefabInst->SequenceInstance = NULL;
		}
	}

	// Reset connector 'copy' buffer.
	ClearCopiedConnections();

	// If we removed a subsequence, we need to rebuild the tree control.
	if(bDeletingSequence)
	{
		RebuildTreeControl();
	}

	RefreshViewport();
}

/** Delete the selected sequence objects. PORT3240: retail 0x110F31B0 (id 27146). */
void WxHuxleyAIEditor::OnContextDelSeqObject( wxCommandEvent& In )
{
	DeleteSelected();

	RefreshViewport();
}

/*-----------------------------------------------------------------------------
	Small context menu handlers
-----------------------------------------------------------------------------*/

/** Selects the actors assigned to the selected events / object variables. PORT3240: retail 0x110EAAC0 (id 27164). */
void WxHuxleyAIEditor::OnContextSelectAssigned( wxCommandEvent &In )
{
	GUnrealEd->SelectNone( FALSE, TRUE );
	for (INT Idx = 0; Idx < SelectedSeqObjs.Num(); Idx++)
	{
		USequenceEvent *Event = Cast<USequenceEvent>(SelectedSeqObjs(Idx));
		AActor *AssignedActor = NULL;
		if (Event != NULL)
		{
			AssignedActor = Event->Originator;
		}
		if (AssignedActor == NULL)
		{
			USeqVar_Object *ObjVar = Cast<USeqVar_Object>(SelectedSeqObjs(Idx));
			if (ObjVar != NULL)
			{
				AssignedActor = Cast<AActor>(ObjVar->ObjValue);
			}
		}
		if (AssignedActor != NULL)
		{
			GUnrealEd->SelectActor(AssignedActor, TRUE, NULL, TRUE);
		}
	}
}

/** Clears the values of all selected object variables. PORT3240: retail 0x110EAC30 (id 27139). */
void WxHuxleyAIEditor::OnContextClearVariable(wxCommandEvent &In)
{
	for (INT Idx = 0; Idx < SelectedSeqObjs.Num(); Idx++)
	{
		USeqVar_Object *objVar = Cast<USeqVar_Object>(SelectedSeqObjs(Idx));
		if (objVar != NULL)
		{
			objVar->ObjValue = NULL;
		}
	}
}

/** Toggle link disabled flag. PORT3240: retail 0x110EACC0 (id 27141). No transaction, no Modify(). */
void WxHuxleyAIEditor::OnContextToggleLink( wxCommandEvent& In )
{
	if( ConnType == LOC_OUTPUT )
	{
		ConnSeqOp->OutputLinks(ConnIndex).bDisabled = !ConnSeqOp->OutputLinks(ConnIndex).bDisabled;
	}
	else if( ConnType == LOC_INPUT )
	{
		ConnSeqOp->InputLinks(ConnIndex).bDisabled  = !ConnSeqOp->InputLinks(ConnIndex).bDisabled;
	}
}

/** Updates old actions to the latest version. PORT3240: retail 0x110EAD20 (id 27136). No transaction. */
void WxHuxleyAIEditor::OnContextUpdateAction( wxCommandEvent& In )
{
	for (INT Idx = 0; Idx < SelectedSeqObjs.Num(); Idx++)
	{
		USequenceOp *Op = Cast<USequenceOp>(SelectedSeqObjs(Idx));
		if (Op != NULL && Op->ObjClassVersion != Op->ObjInstanceVersion)
		{
			Op->UpdateObject();
		}
	}
}

/** For all selected events, select the actors that correspond to them. PORT3240: retail 0x110EADC0 (id 27147). */
void WxHuxleyAIEditor::OnContextSelectEventActors( wxCommandEvent& In )
{
	GUnrealEd->SelectNone( TRUE, TRUE );

	for(INT i=0; i<SelectedSeqObjs.Num(); i++)
	{
		USequenceEvent* SeqEvt = Cast<USequenceEvent>( SelectedSeqObjs(i) );
		if(SeqEvt && SeqEvt->Originator)
		{
			GUnrealEd->SelectActor( SeqEvt->Originator, 1, NULL, 0 );
		}
	}

	GUnrealEd->NoteSelectionChange();
}

/** Retail binds id 27148 (IDM_KISMET_FIRE_EVENT) to an empty function (nullsub_1132). */
void WxHuxleyAIEditor::OnContextFireEvent( wxCommandEvent& In )
{
}

/** Opens Matinee on the selected USeqAct_Interp. PORT3240: retail 0x110EAE90 (id 27149). */
void WxHuxleyAIEditor::OnContextOpenInterpEdit( wxCommandEvent& In )
{
	check( SelectedSeqObjs.Num() == 1 );

	USeqAct_Interp* Interp = Cast<USeqAct_Interp>( SelectedSeqObjs(0) );
	check(Interp);

	OpenMatinee(Interp);
}

/**
 * Opens the Matinee tool to edit the supplied SeqAct_Interp action.
 *
 * PORT3240: retail 0x110EABB0. Hard coded messages, no 'transaction is active' check (Kismet has one).
 */
void WxHuxleyAIEditor::OpenMatinee(USeqAct_Interp* Interp)
{
	UInterpData* Data = Interp->FindInterpDataFromVariable();
	if(!Data)
	{
		appMsgf( AMT_OK, TEXT("Matinee action must have Matinee Data attached before being edited.") );
		return;
	}

	// Make sure we can't open the same action twice in Matinee.
	if(Interp->bIsBeingEdited)
	{
		appMsgf( AMT_OK, TEXT("Selected Matinee Action Is Being Edited - Please Close Before Doing This.") );
		return;
	}

	// If already in Matinee mode, exit out before going back in with new Interpolation.
	if( GEditorModeTools().GetCurrentModeID() == EM_InterpEdit )
	{
		GEditorModeTools().SetCurrentMode( EM_Default );
	}

	GEditorModeTools().SetCurrentMode( EM_InterpEdit );

	FEdModeInterpEdit* InterpEditMode = (FEdModeInterpEdit*)GEditorModeTools().GetCurrentMode();

	InterpEditMode->InitInterpMode( Interp );
}

/** Handler for adding a switch connector. PORT3240: retail 0x110F0510 (id 27150). The retail code only knows SeqCond_SwitchClass. */
void WxHuxleyAIEditor::OnContextSwitchAdd( wxCommandEvent& In )
{
	check( SelectedSeqObjs.Num() == 1 );

	USeqCond_SwitchClass* Switch = Cast<USeqCond_SwitchClass>( SelectedSeqObjs(0) );
	check(Switch);

	// Insert item into the end of the list (but always keep "Default" switch last)
	INT Num	= Max<INT>( Switch->OutputLinks.Num() - 1, 0 );
	Switch->OutputLinks.InsertZeroed( Num );
	Switch->OutputLinks(Num).LinkDesc = FString(TEXT("None"));

	Switch->ClassArray.InsertZeroed( Num );
	Switch->ClassArray(Num).ClassName = NAME_None;
}

/** Handler for removing a switch connector. PORT3240: retail 0x110F34C0 (id 27151). */
void WxHuxleyAIEditor::OnConextSwitchRemove( wxCommandEvent& In )
{
	USeqCond_SwitchClass* Switch = Cast<USeqCond_SwitchClass>(ConnSeqOp);
	check(Switch);

	// Don't allow removal of the default node
	if( appStricmp( *Switch->OutputLinks(ConnIndex).LinkDesc, TEXT("Default") ) != 0 )
	{
		Switch->OutputLinks(ConnIndex).Links.Empty();
		Switch->OutputLinks.Remove( ConnIndex );
		Switch->ClassArray.Remove( ConnIndex );
	}
}

/*-----------------------------------------------------------------------------
	Connector visibility
-----------------------------------------------------------------------------*/

/**
 * Iterates through all specified sequence objects and sets bHidden for any connectors that have no links.
 * PORT3240: retail 0x110F06F0.
 */
void WxHuxleyAIEditor::HideConnectors(USequence *Sequence,TArray<USequenceObject*> &objList)
{
	for (INT Idx = 0; Idx < objList.Num(); Idx++)
	{
		USequenceOp *op = Cast<USequenceOp>(objList(Idx));
		if (op != NULL)
		{
			// first check all input connectors for active links
			for (INT linkIdx = 0; linkIdx < op->InputLinks.Num(); linkIdx++)
			{
				if (!op->InputLinks(linkIdx).bHidden)
				{
					// search for all output links pointing at this input link
					TArray<USequenceOp*> outputOps;
					TArray<INT> outputIndices;
					// PORT3240: the retail AI editor has its own identical copy of FindOutputLinkTo (0x110EDA50)
					if (!WxKismet::FindOutputLinkTo(Sequence,op,linkIdx,outputOps,outputIndices))
					{
						op->InputLinks(linkIdx).bHidden = 1;
					}
				}
			}
			// next check all output connectors...
			for (INT linkIdx = 0; linkIdx < op->OutputLinks.Num(); linkIdx++)
			{
				if (!op->OutputLinks(linkIdx).bHidden && op->OutputLinks(linkIdx).Links.Num() == 0)
				{
					op->OutputLinks(linkIdx).bHidden = 1;
				}
			}
			// variable connectors...
			for (INT linkIdx = 0; linkIdx < op->VariableLinks.Num(); linkIdx++)
			{
				if (!op->VariableLinks(linkIdx).bHidden && op->VariableLinks(linkIdx).LinkedVariables.Num() == 0)
				{
					op->VariableLinks(linkIdx).bHidden = 1;
				}
			}
			// and finally events
			for (INT linkIdx = 0; linkIdx < op->EventLinks.Num(); linkIdx++)
			{
				if (!op->EventLinks(linkIdx).bHidden && op->EventLinks(linkIdx).LinkedEvents.Num() == 0)
				{
					op->EventLinks(linkIdx).bHidden = 1;
				}
			}
		}
	}
}

/** Shows all connectors for each object passed in. PORT3240: retail 0x110EAF70. */
void WxHuxleyAIEditor::ShowConnectors(TArray<USequenceObject*> &objList)
{
	for (INT Idx = 0; Idx < objList.Num(); Idx++)
	{
		USequenceOp *op = Cast<USequenceOp>(objList(Idx));
		if (op != NULL)
		{
			for (INT linkIdx = 0; linkIdx < op->InputLinks.Num(); linkIdx++)
			{
				op->InputLinks(linkIdx).bHidden = 0;
			}
			for (INT linkIdx = 0; linkIdx < op->OutputLinks.Num(); linkIdx++)
			{
				op->OutputLinks(linkIdx).bHidden = 0;
			}
			for (INT linkIdx = 0; linkIdx < op->VariableLinks.Num(); linkIdx++)
			{
				op->VariableLinks(linkIdx).bHidden = 0;
			}
			for (INT linkIdx = 0; linkIdx < op->EventLinks.Num(); linkIdx++)
			{
				op->EventLinks(linkIdx).bHidden = 0;
			}
		}
	}
}

/** Hide unused connectors of the selected objects. PORT3240: retail 0x110F0F30 (id 27154). */
void WxHuxleyAIEditor::OnContextHideConnectors( wxCommandEvent& In )
{
	HideConnectors(Sequence,SelectedSeqObjs);
}

/** Hide unused connectors of all objects. PORT3240: retail 0x110F0F50 (tool id 27168). */
void WxHuxleyAIEditor::OnButtonHideConnectors(wxCommandEvent& In)
{
	HideConnectors(Sequence,Sequence->SequenceObjects);
}

/** Show all connectors of the selected objects. PORT3240: retail 0x110EB0B0 (id 27155). */
void WxHuxleyAIEditor::OnContextShowConnectors( wxCommandEvent& In )
{
	ShowConnectors(SelectedSeqObjs);
}

/** Show all connectors of all objects. PORT3240: retail 0x110EB0C0 (tool id 27169). */
void WxHuxleyAIEditor::OnButtonShowConnectors( wxCommandEvent& In )
{
	ShowConnectors(Sequence->SequenceObjects);
}

/** Unhide an output link. PORT3240: retail 0x110EB0E0 (id range IDM_HAI_EXPOSE_OUTPUT_START..END = 10816..10916). */
void WxHuxleyAIEditor::OnContextExposeOutput( wxCommandEvent& In )
{
	if (SelectedSeqObjs.Num() == 1)
	{
		const INT OutputLinkIdx = In.GetId() - IDM_HAI_EXPOSE_OUTPUT_START;
		USequenceOp *Op = Cast<USequenceOp>(SelectedSeqObjs(0));
		if (Op != NULL &&
			OutputLinkIdx >= 0 && OutputLinkIdx < Op->OutputLinks.Num())
		{
			Op->OutputLinks(OutputLinkIdx).bHidden = FALSE;
		}
	}
}

/** Hide an output link. PORT3240: retail 0x110EB140 (id 27134). No transaction. */
void WxHuxleyAIEditor::OnContextRemoveOutput( wxCommandEvent& In )
{
	if (ConnSeqOp != NULL && ConnType == LOC_OUTPUT &&
		ConnIndex >= 0 && ConnIndex < ConnSeqOp->OutputLinks.Num())
	{
		ConnSeqOp->OutputLinks(ConnIndex).bHidden = TRUE;
	}
}

/** Set the activation delay for an output link. PORT3240: retail 0x110EB180 (id 27135). No transaction. */
void WxHuxleyAIEditor::OnContextSetOutputDelay( wxCommandEvent& In )
{
	if (ConnSeqOp != NULL && ConnType == LOC_OUTPUT &&
		ConnIndex >= 0 && ConnIndex < ConnSeqOp->OutputLinks.Num())
	{
		WxDlgGenericStringEntry dlg;
		const INT Result = dlg.ShowModal( TEXT("SetOutputDelay"), TEXT("OutputDelayText"), TEXT("1.0") );
		if (Result == wxID_OK)
		{
			ConnSeqOp->OutputLinks(ConnIndex).ActivateDelay = appAtof(*dlg.GetEnteredString());
		}
	}
}

/*-----------------------------------------------------------------------------
	Bounding boxes
-----------------------------------------------------------------------------*/

/** Calculates the bounding box of the selected sequence objects. PORT3240: retail 0x110EB270. */
FIntRect WxHuxleyAIEditor::CalcBoundingBoxOfSelected()
{
	FIntRect Result(0, 0, 0, 0);
	UBOOL bResultValid = FALSE;

	for(INT i=0; i<SelectedSeqObjs.Num(); i++)
	{
		FIntRect ObjBox = SelectedSeqObjs(i)->GetSeqObjBoundingBox();

		if(bResultValid)
		{
			Result.Min.X = ::Min(Result.Min.X, ObjBox.Min.X);
			Result.Min.Y = ::Min(Result.Min.Y, ObjBox.Min.Y);

			Result.Max.X = ::Max(Result.Max.X, ObjBox.Max.X);
			Result.Max.Y = ::Max(Result.Max.Y, ObjBox.Max.Y);
		}
		else
		{
			Result = ObjBox;
			bResultValid = TRUE;
		}
	}

	return Result;
}

/** Calculates the bounding box of all sequence objects in the current sequence. PORT3240: retail 0x110EB340. */
FIntRect WxHuxleyAIEditor::CalcBoundingBoxOfAll()
{
	FIntRect Result(0, 0, 0, 0);
	UBOOL bResultValid = FALSE;

	for(INT i=0; i<Sequence->SequenceObjects.Num(); i++)
	{
		FIntRect ObjBox = Sequence->SequenceObjects(i)->GetSeqObjBoundingBox();

		if(bResultValid)
		{
			Result.Min.X = ::Min(Result.Min.X, ObjBox.Min.X);
			Result.Min.Y = ::Min(Result.Min.Y, ObjBox.Min.Y);

			Result.Max.X = ::Max(Result.Max.X, ObjBox.Max.X);
			Result.Max.Y = ::Max(Result.Max.Y, ObjBox.Max.Y);
		}
		else
		{
			Result = ObjBox;
			bResultValid = TRUE;
		}
	}

	return Result;
}

/** Handler for 'zoom to fit'. PORT3240: retail 0x110EBFD0 (id 27152); ZoomSelection (0x110EBF50)/ZoomAll are the Core owner's. */
void WxHuxleyAIEditor::OnButtonZoomToFit(wxCommandEvent &In)
{
	if(SelectedSeqObjs.Num() == 0)
	{
		ZoomAll();
	}
	else
	{
		ZoomSelection();
	}
}

/*-----------------------------------------------------------------------------
	Linking actors to events / object variables
-----------------------------------------------------------------------------*/

/**
 * Sets the currently selected actor as the originator of all selected events that the actor supports.
 *
 * PORT3240: retail 0x110F0F80 (id 27162). Transaction "Link Event"; Modify() instead of the state change notifier;
 * only checks SupportedEvents(i)->IsChildOf(EventClass) (Kismet also accepts the opposite direction).
 */
void WxHuxleyAIEditor::OnContextLinkEvent( wxCommandEvent& In )
{
	FAIEditorTrans Transaction( TEXT("Link Event") );

	USelection* SelectionSet = GEditor->GetSelectedActors();
	for( INT Idx = 0; Idx < SelectedSeqObjs.Num(); Idx++ )
	{
		USequenceEvent *Evt = Cast<USequenceEvent>(SelectedSeqObjs(Idx));
		if( Evt != NULL )
		{
			UBOOL bFoundMatch = FALSE;
			for( USelection::TObjectIterator It( SelectionSet->ObjectItor() ) ; It && !bFoundMatch ; ++It )
			{
				// if this actor supports this event
				AActor *actor = Cast<AActor>(*It);
				if( actor )
				{
					for( INT EvtIdx = 0; EvtIdx < actor->SupportedEvents.Num() && !bFoundMatch; EvtIdx++ )
					{
						if( actor->SupportedEvents(EvtIdx)->IsChildOf( Evt->GetClass() ) )
						{
							bFoundMatch = TRUE;
							Evt->Modify();

							Evt->Originator = actor;
							// reset the title bar
							Evt->ObjName = FString::Printf( TEXT("%s %s"), *actor->GetName(), *((USequenceObject*)Evt->GetClass()->GetDefaultObject())->ObjName );
						}
					}
				}
			}
		}
	}
}

/**
 * Sets the currently selected actor as the value for all selected object variables.
 *
 * PORT3240: retail 0x110F31D0 (id 27163).
 */
void WxHuxleyAIEditor::OnContextLinkObject( wxCommandEvent& In )
{
	FAIEditorTrans Transaction( TEXT("Link Object") );

	AActor* SelectedActor = GEditor->GetSelectedActors()->GetTop<AActor>();
	for (INT Idx = 0; Idx < SelectedSeqObjs.Num(); Idx++)
	{
		USeqVar_Object *objVar = Cast<USeqVar_Object>(SelectedSeqObjs(Idx));
		if (objVar != NULL)
		{
			objVar->Modify();
			objVar->ObjValue = SelectedActor;
		}
	}
}

/**
 * Adds / removes the selected actors to / from the selected object lists.
 *
 * PORT3240: retail 0x110F1280 (ids 27165 and 27166); compares against IDM_KISMET_INSERT/REMOVE_ACTOR_*_OBJLIST (10701/10702).
 */
void WxHuxleyAIEditor::OnContextInsertIntoObjectList( wxCommandEvent& In )
{
	TArray<AActor*> SelectedActors;
	GEditor->GetSelectedActors()->GetSelectedObjects<AActor>(SelectedActors);

	// ADD OBJECTS TO LIST
	if( In.GetId() == IDM_HAIM_INSERT_ACTOR_TO_OBJLIST )
	{
		for( INT ObjIdx = 0; ObjIdx < SelectedSeqObjs.Num(); ObjIdx++ )
		{
			USeqVar_ObjectList* objList = Cast<USeqVar_ObjectList>(SelectedSeqObjs(ObjIdx));
			if( objList )
			{
				for( INT ActorIdx = 0; ActorIdx < SelectedActors.Num(); ActorIdx++ )
				{
					if( SelectedActors(ActorIdx) )
					{
						objList->ObjList.AddItem( SelectedActors(ActorIdx) );
					}
				}
			}
		}
	}
	// REMOVE OBJECTS FROM LIST
	else if( In.GetId() == IDM_HAIM_REMOVE_ACTOR_FROM_OBJLIST )
	{
		for( INT ObjIdx = 0; ObjIdx < SelectedSeqObjs.Num(); ObjIdx++ )
		{
			USeqVar_ObjectList* objList = Cast<USeqVar_ObjectList>(SelectedSeqObjs(ObjIdx));
			if( objList )
			{
				for( INT ActorIdx = 0; ActorIdx < SelectedActors.Num(); ActorIdx++ )
				{
					if( SelectedActors(ActorIdx) )
					{
						ActorIdx -= objList->ObjList.RemoveItem( SelectedActors(ActorIdx) );
					}
				}
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	Breaking links
-----------------------------------------------------------------------------*/

/**
 * Breaks the link(s) of the selected connector (all links or the one picked from the 'Break Link To...' menu).
 *
 * PORT3240: retail 0x110F01D0 (id 27140 and the range IDM_HAI_BREAK_LINK_START..END = 10596..10696).
 * Retail compares the id with IDM_KISMET_BREAK_LINK_ALL (10595) and treats everything else as an index into the link
 * list; retail's own AltClickConnector (0x110F2960) sends the private id 27140 which would be an out-of-range index there,
 * so here every id outside the break link range means 'break all' (deviation, avoids a bad TArray::Remove).
 */
void WxHuxleyAIEditor::OnContextBreakLink( wxCommandEvent& In )
{
	const INT EventId = In.GetId();
	const UBOOL bBreakAll = (EventId < IDM_HAI_BREAK_LINK_START || EventId > IDM_HAI_BREAK_LINK_END);
	const INT BreakIdx = EventId - IDM_HAI_BREAK_LINK_START;

	{
		FAIEditorTrans Transaction( TEXT("Break Link") );

		if (ConnType == LOC_EVENT)
		{
			ConnSeqOp->Modify();
			ConnSeqOp->EventLinks(ConnIndex).LinkedEvents.Empty();
		}
		else
		if(ConnType == LOC_VARIABLE)
		{
			ConnSeqOp->Modify();

			if (bBreakAll)
			{
				// empty the linked vars array
				ConnSeqOp->VariableLinks(ConnIndex).LinkedVariables.Empty();
			}
			else
			{
				ConnSeqOp->VariableLinks(ConnIndex).LinkedVariables.Remove(BreakIdx,1);
			}
		}
		else
		if (ConnType == LOC_INPUT)
		{
			// find all ops that point to this
			TArray<USequenceOp*> outputOps;
			TArray<INT> outputIndices;
			WxKismet::FindOutputLinkTo(Sequence,ConnSeqOp,ConnIndex,outputOps,outputIndices);
			if (bBreakAll)
			{
				// break all the links individually
				for (INT Idx = 0; Idx < outputOps.Num(); Idx++)
				{
					outputOps(Idx)->Modify();

					for (INT linkIdx = 0; linkIdx < outputOps(Idx)->OutputLinks(outputIndices(Idx)).Links.Num(); linkIdx++)
					{
						// if this is the linked index
						if( outputOps(Idx)->OutputLinks(outputIndices(Idx)).Links(linkIdx).LinkedOp == ConnSeqOp &&
							outputOps(Idx)->OutputLinks(outputIndices(Idx)).Links(linkIdx).InputLinkIdx == ConnIndex )
						{
							// remove the entry
							outputOps(Idx)->OutputLinks(outputIndices(Idx)).Links.Remove(linkIdx--,1);
						}
					}
				}
			}
			else if (BreakIdx >= 0 && BreakIdx < outputOps.Num())
			{
				outputOps(BreakIdx)->Modify();

				// find the actual index of the link
				for (INT linkIdx = 0; linkIdx < outputOps(BreakIdx)->OutputLinks(outputIndices(BreakIdx)).Links.Num(); linkIdx++)
				{
					if (outputOps(BreakIdx)->OutputLinks(outputIndices(BreakIdx)).Links(linkIdx).LinkedOp == ConnSeqOp)
					{
						// remove the entry
						outputOps(BreakIdx)->OutputLinks(outputIndices(BreakIdx)).Links.Remove(linkIdx--,1);
					}
				}
			}
		}
		else
		if (ConnType == LOC_OUTPUT)
		{
			ConnSeqOp->Modify();

			if (bBreakAll)
			{
				// empty the links for this output
				ConnSeqOp->OutputLinks(ConnIndex).Links.Empty();
			}
			else if (BreakIdx >= 0 &&
				BreakIdx < ConnSeqOp->OutputLinks(ConnIndex).Links.Num())
			{
				// remove the link
				ConnSeqOp->OutputLinks(ConnIndex).Links.Remove(BreakIdx,1);
			}
		}
	} // transaction

	GetRootSequence()->UpdateInterpActionConnectors();

	RefreshViewport();
}

/**
 * Breaks all links going to or from the selected ops (and all links to the selected variables).
 *
 * PORT3240: retail 0x110F08E0 (id 27153). Transaction "Break All Links To Object(s)"; each object is Modify()ed once.
 */
void WxHuxleyAIEditor::OnContextBreakAllOpLinks( wxCommandEvent& In )
{
	FAIEditorTrans Transaction( TEXT("Break All Links To Object(s)") );

	TArray<UObject*> ModifiedObjs;
	#define AI_MODIFY_ONCE(Obj) if( !ModifiedObjs.ContainsItem(Obj) ) { (Obj)->Modify(); ModifiedObjs.AddItem(Obj); }

	// Iterate over all objects.
	for(INT i=0; i<SelectedSeqObjs.Num(); i++)
	{
		AI_MODIFY_ONCE( SelectedSeqObjs(i) );

		// If its an Op..
		USequenceOp* Op = Cast<USequenceOp>(SelectedSeqObjs(i));
		if(Op)
		{
			// ..first break all output links to other ops, variables and events
			for(INT OutIdx=0; OutIdx<Op->OutputLinks.Num(); OutIdx++)
			{
				Op->OutputLinks(OutIdx).Links.Empty();
			}

			for(INT VarIdx=0; VarIdx<Op->VariableLinks.Num(); VarIdx++)
			{
				Op->VariableLinks(VarIdx).LinkedVariables.Empty();
			}

			for(INT EventIdx=0; EventIdx<Op->EventLinks.Num(); EventIdx++)
			{
				Op->EventLinks(EventIdx).LinkedEvents.Empty();
			}

			// iterate through all other objects, looking for output links that point to this op
			for (INT chkIdx = 0; chkIdx < Sequence->SequenceObjects.Num(); chkIdx++)
			{
				USequenceOp *ChkOp = Cast<USequenceOp>(Sequence->SequenceObjects(chkIdx));
				if (ChkOp != NULL)
				{
					for (INT linkIdx = 0; linkIdx < ChkOp->OutputLinks.Num(); linkIdx++)
					{
						for (INT inputIdx = 0; inputIdx < ChkOp->OutputLinks(linkIdx).Links.Num(); inputIdx++)
						{
							if (ChkOp->OutputLinks(linkIdx).Links(inputIdx).LinkedOp == Op)
							{
								AI_MODIFY_ONCE( ChkOp );

								// remove the entry
								ChkOp->OutputLinks(linkIdx).Links.Remove(inputIdx--,1);
							}
						}
					}
				}
			}
		}

		// If this is a variable - check all ops to remove links to it.
		USequenceVariable* SeqVar = Cast<USequenceVariable>(SelectedSeqObjs(i));
		if(SeqVar)
		{
			for(INT ChkIdx=0; ChkIdx<Sequence->SequenceObjects.Num(); ChkIdx++)
			{
				USequenceOp* ChkOp = Cast<USequenceOp>( Sequence->SequenceObjects(ChkIdx) );
				if(ChkOp)
				{
					for(INT ChkLnkIdx=0; ChkLnkIdx < ChkOp->VariableLinks.Num(); ChkLnkIdx++)
					{
						for (INT varIdx = 0; varIdx < ChkOp->VariableLinks(ChkLnkIdx).LinkedVariables.Num(); varIdx++)
						{
							if (ChkOp->VariableLinks(ChkLnkIdx).LinkedVariables(varIdx) == SeqVar)
							{
								AI_MODIFY_ONCE( ChkOp );

								// Remove from list
								ChkOp->VariableLinks(ChkLnkIdx).LinkedVariables.Remove(varIdx--,1);
							}
						}
					}
				}
			}
		}
	}
	#undef AI_MODIFY_ONCE

	Transaction.End();

	RefreshViewport();
}

/*-----------------------------------------------------------------------------
	Variable links / named variables / sequence renaming
-----------------------------------------------------------------------------*/

/** Find the uses of the selected named variable. PORT3240: retail 0x110F32E0 (id 27156). */
void WxHuxleyAIEditor::OnContextFindNamedVarUses( wxCommandEvent& In )
{
	// Only works if only 1 thing selected
	if(SelectedSeqObjs.Num() == 1)
	{
		// Must be a SequenceVariable
		USequenceVariable* SeqVar = Cast<USequenceVariable>( SelectedSeqObjs(0) );
		if(SeqVar && SeqVar->VarName != NAME_None)
		{
			DoSearch( *(SeqVar->VarName.ToString()), 3 /*KST_VarNameUses*/, FALSE );
		}
	}
}

/** Find the variable(s) definition with the name used by the selected SeqVar_Named. PORT3240: retail 0x110F3380 (id 27157). */
void WxHuxleyAIEditor::OnContextFindNamedVarDefs( wxCommandEvent& In )
{
	// Only works if only 1 thing selected
	if(SelectedSeqObjs.Num() == 1)
	{
		// Must be a USeqVar_Named
		USeqVar_Named* NamedVar = Cast<USeqVar_Named>( SelectedSeqObjs(0) );
		if(NamedVar && NamedVar->FindVarName != NAME_None)
		{
			DoSearch( *(NamedVar->FindVarName.ToString()), 2 /*KST_VarName*/, TRUE );
		}
	}
}

/**
 * Exposes a property / a hidden variable link of the selected action.
 *
 * PORT3240: retail 0x110ECE70 (id range IDM_HAI_EXPOSE_VARIABLE_START..END = 10714..10814). No transaction.
 */
void WxHuxleyAIEditor::OnContextExposeVariable( wxCommandEvent& In )
{
	if (SelectedSeqObjs.Num() == 1)
	{
		INT Id = In.GetId() - IDM_HAI_EXPOSE_VARIABLE_START;
		USequenceOp *Op = Cast<USequenceOp>(SelectedSeqObjs(0));
		// grab the expose info
		const FExposeVarLinkInfo *ExposeInfo = OpExposeVarLinkMap.Find(Id);
		// if we're exposing a property
		if (ExposeInfo->Type == FExposeVarLinkInfo::TYPE_Property)
		{
			if (ExposeInfo->VariableClass != NULL && ExposeInfo->Property != NULL)
			{
				// create a new variable link
				INT VarIdx = Op->VariableLinks.AddZeroed();
				FSeqVarLink &VarLink = Op->VariableLinks(VarIdx);
				VarLink.LinkDesc = ExposeInfo->Property->GetName();
				VarLink.PropertyName = ExposeInfo->Property->GetFName();
				VarLink.ExpectedType = ExposeInfo->VariableClass;
				VarLink.MinVars = 0;
				VarLink.MaxVars = 255;
			}
		}
		else
		if (ExposeInfo->Type == FExposeVarLinkInfo::TYPE_HiddenLink)
		{
			// otherwise just unhide the existing link
			Op->VariableLinks(ExposeInfo->LinkIdx).bHidden = FALSE;
		}
	}
}

/**
 * Removes (property link) or hides the selected variable link.
 *
 * PORT3240: retail 0x110F35C0 (id 27177). No transaction/Modify().
 */
void WxHuxleyAIEditor::OnContextRemoveVariable( wxCommandEvent& In )
{
	if(ConnSeqOp != NULL && ConnType == LOC_VARIABLE &&
	   ConnIndex >= 0 && ConnIndex < ConnSeqOp->VariableLinks.Num())
	{
		// if this is linked to a property
		if (ConnSeqOp->VariableLinks(ConnIndex).PropertyName != NAME_None)
		{
			// then we can just remove the link
			ConnSeqOp->VariableLinks.Remove(ConnIndex,1);
		}
		else
		{
			// otherwise hide it
			ConnSeqOp->VariableLinks(ConnIndex).bHidden = TRUE;
		}
	}
}

/**
 * Pops up a rename dialog box for each currently selected sequence.
 *
 * PORT3240: retail 0x110ECB40 (id 27145). Hard coded strings, Modify() instead of the state change notifier.
 */
void WxHuxleyAIEditor::OnContextRenameSequence( wxCommandEvent& In )
{
	{
		FAIEditorTrans Transaction( TEXT("Rename Sequence") );
		for (INT Idx = 0; Idx < SelectedSeqObjs.Num(); Idx++)
		{
			USequence *Seq = Cast<USequence>(SelectedSeqObjs(Idx));
			if (Seq != NULL)
			{
				WxDlgGenericStringEntry dlg;
				INT Result = dlg.ShowModal( TEXT("NameSequence"), TEXT("SequenceName"), *Seq->GetName() );
				if (Result == wxID_OK)
				{
					FString NewSeqName = dlg.GetEnteredString();
					NewSeqName = NewSeqName.Replace(TEXT(" "),TEXT("_"));

					if (!Seq->Rename(*NewSeqName, Seq->GetOuter(), REN_Test))
					{
						appMsgf(AMT_OK, TEXT("An object named '%s' already exists.\n(If you renamed a Prefab there may be other objects causing the name conflict, like one of the archetypes.)"), *Seq->GetName());
					}
					else
					{
						Seq->Modify();

						Seq->Rename(*NewSeqName,Seq->GetOuter());
						Seq->ObjName = Seq->GetName();
					}
				}
			}
		}
	}

	RebuildTreeControl();
}

/**
 * Pops up a dialog box and renames the current sequence (toolbar button).
 *
 * PORT3240: retail 0x110F1460 (tool id 27145). The retail transaction is (copy/paste leftover) named "Link Object".
 */
void WxHuxleyAIEditor::OnButtonRenameSequence( wxCommandEvent &In )
{
	FAIEditorTrans Transaction( TEXT("Link Object") );

	WxDlgGenericStringEntry dlg;
	const INT Result = dlg.ShowModal( TEXT("NameSequence"), TEXT("SequenceName"), *Sequence->GetName() );

	if (Result == wxID_OK)
	{
		FString NewSeqName = dlg.GetEnteredString();
		NewSeqName = NewSeqName.Replace(TEXT(" "),TEXT("_"));

		if (!Sequence->Rename(*NewSeqName, Sequence->GetOuter(), REN_Test))
		{
			appMsgf(AMT_OK, TEXT("An object named '%s' already exists.\n(If you renamed a Prefab there may be other objects causing the name conflict, like one of the archetypes.)"), *Sequence->GetName());
		}
		else
		{
			Sequence->Modify();

			Sequence->Rename(*NewSeqName,Sequence->GetOuter());
			Sequence->ObjName = Sequence->GetName();

			// reactivate with new name
			ChangeActiveSequence(Sequence);
		}
	}

	Transaction.End();

	RebuildTreeControl();
}

/** Activates the outer sequence of the current sequence. PORT3240: retail 0x110F1450 (tool id 27167). */
void WxHuxleyAIEditor::OnButtonParentSequence( wxCommandEvent &In )
{
	CenterViewOnSeqObj(Sequence);
}

/*-----------------------------------------------------------------------------
	Creating new sequence objects (menu handlers)
-----------------------------------------------------------------------------*/

/** Sets an INT property of a HuxleyGame object by name (the HuxleyGame C++ classes are not linked into UnrealEd). */
static void AISetIntProperty( UObject* Object, const TCHAR* PropertyName, INT Value )
{
	UIntProperty* Property = FindField<UIntProperty>( Object->GetClass(), PropertyName );
	check( Property );
	*(INT*)((BYTE*)Object + Property->Offset) = Value;
}

/** Sets a bool property of a HuxleyGame object by name. */
static void AISetBoolProperty( UObject* Object, const TCHAR* PropertyName, UBOOL Value )
{
	UBoolProperty* Property = FindField<UBoolProperty>( Object->GetClass(), PropertyName );
	check( Property );
	BITFIELD* Field = (BITFIELD*)((BYTE*)Object + Property->Offset);
	if( Value )
	{
		*Field |= Property->BitMask;
	}
	else
	{
		*Field &= ~Property->BitMask;
	}
}

/** The retail code calls HuxleySeqAIAct_Group::StaticClass() (dword_123F0FA8); a lookup by name finds the registered class. */
static UClass* AIGetGroupClass()
{
	static UClass* GroupClass = NULL;
	if( GroupClass == NULL )
	{
		GroupClass = Port3240_SC_HuxleySeqAIAct_Group();
	}
	return GroupClass;
}

/**
 * Creates a new object of the given class in the current sequence; a HuxleySeqAIAct_Group asks for the group name first and
 * is created around the selection when something is selected. Identical to NewSequenceObject (0x110EC1A0) apart from
 * the group class instead of the comment class and the group's own size fields.
 *
 * PORT3240: retail 0x110EC500. Called from OnContextNewScriptingObject (0x110EF6A0) when the menu id is NewGroupMenuID.
 */
USequenceObject* WxHuxleyAIEditor::NewGroupObject(UClass* NewSeqObjClass, INT NewPosX, INT NewPosY)
{
	FAIEditorTrans Transaction( TEXT("New Object") );
	Sequence->Modify();

	UClass* GroupClass = AIGetGroupClass();

	// if creating a group ask for the initial name
	FString GroupText;
	if (GroupClass != NULL && NewSeqObjClass == GroupClass)
	{
		WxDlgGenericStringEntry dlg;
		INT Result = dlg.ShowModal( TEXT("NewGroup"), TEXT("GroupName"), TEXT("Group") );
		if (Result != wxID_OK)
		{
			// abort!
			Transaction.Cancel();
			return NULL;
		}
		GroupText = dlg.GetEnteredString();
	}

	USequenceObject* NewSeqObj = ConstructObject<USequenceObject>( NewSeqObjClass, Sequence, NAME_None, RF_Transactional );
	debugf(TEXT("Created new %s in sequence %s"),*NewSeqObj->GetName(),*Sequence->GetName());

	// the retail code does not check the class here, it only tests the cast result
	UBOOL bIsGroup = (GroupClass != NULL && NewSeqObj->IsA(GroupClass));
	if (bIsGroup)
	{
		NewSeqObj->ObjComment = GroupText;
	}

	// If creating a group and we have things selected, create the group around the selection.
	if (bIsGroup && SelectedSeqObjs.Num() > 0)
	{
		FIntRect SelectedRect = CalcBoundingBoxOfSelected();
		NewSeqObj->ObjPosX = SelectedRect.Min.X - AIFitCommentToSelectedBorder;
		NewSeqObj->ObjPosY = SelectedRect.Min.Y - AIFitCommentToSelectedBorder;
		NewSeqObj->SnapPosition(KISMET_GRIDSIZE, AIMaxSequenceSize);
		AISetIntProperty( NewSeqObj, TEXT("SizeX"), (SelectedRect.Max.X - SelectedRect.Min.X) + (2 * AIFitCommentToSelectedBorder) );
		AISetIntProperty( NewSeqObj, TEXT("SizeY"), (SelectedRect.Max.Y - SelectedRect.Min.Y) + (2 * AIFitCommentToSelectedBorder) );
		AISetBoolProperty( NewSeqObj, TEXT("bDrawBox"), TRUE );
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

		Transaction.End();

		RefreshViewport();
		UpdatePropertyWindow();
	}
	else
	{
		Transaction.Cancel();
		NewSeqObj = NULL;
	}

	return NewSeqObj;
}

/**
 * Handler for the menu option for creating an arbitrary new sequence object. Finds the class from the SeqObjClasses array
 * and the event id.
 *
 * PORT3240: retail 0x110EF6A0 (id range IDM_HAI_NEW_SEQUENCE_OBJECT_START..END = 8378..9378). When the menu id equals
 * NewGroupMenuID (this[152]) the object is created with NewGroupObject (0x110EC500), otherwise with NewSequenceObject.
 */
void WxHuxleyAIEditor::OnContextNewScriptingObject( wxCommandEvent& In )
{
	INT NewSeqObjIndex = In.GetId() - IDM_HAI_NEW_SEQUENCE_OBJECT_START;
	check( NewSeqObjIndex >= 0 && NewSeqObjIndex < SeqObjClasses.Num() );

	UClass* NewSeqObjClass = SeqObjClasses(NewSeqObjIndex);
	check( NewSeqObjClass->IsChildOf(USequenceObject::StaticClass()) );

	// Calculate position in sequence from mouse position.
	INT NewPosX = (INT)((FLOAT)(LinkedObjVC->NewX - LinkedObjVC->Origin2D.X)/LinkedObjVC->Zoom2D);
	INT NewPosY = (INT)((FLOAT)(LinkedObjVC->NewY - LinkedObjVC->Origin2D.Y)/LinkedObjVC->Zoom2D);

	if ( NewGroupMenuID != 0 && NewGroupMenuID == In.GetId() )
	{
		NewGroupObject(NewSeqObjClass, NewPosX, NewPosY);
	}
	else
	{
		NewSequenceObject(NewSeqObjClass, NewPosX, NewPosY);
	}
}

/**
 * Creates a new Object Variable and fills it in with the currently selected Actor. If multiple Actors are selected, creates an
 * Object Variable for each, offsetting them. If bAttachVarsToConnector is TRUE, the new variables are also connected to the
 * selected variable connector.
 *
 * PORT3240: retail 0x110EF830 (id 27137). Transaction "NewEvent" (sic); the variables are added directly to
 * Sequence->SequenceObjects (with ParentSequence set) instead of through AddSequenceObject; no level check, no tree rebuild.
 */
void WxHuxleyAIEditor::OnContextNewScriptingObjVarContext(wxCommandEvent& In)
{
	if (NewObjActors.Num() > 0)
	{
		FAIEditorTrans Transaction( TEXT("NewEvent") );
		Sequence->Modify();
		EmptySelection();

		for(INT i=0; i<NewObjActors.Num(); i++)
		{
			AActor* Actor = NewObjActors(i);
			USeqVar_Object* NewObjVar = ConstructObject<USeqVar_Object>( USeqVar_Object::StaticClass(), Sequence, NAME_None, RF_Transactional );
			debugf(TEXT("Created new %s in sequence %s"),*NewObjVar->GetName(),*Sequence->GetName());

			if(bAttachVarsToConnector && ConnSeqOp && (ConnType == LOC_VARIABLE))
			{
				FIntPoint ConnectorPos = ConnSeqOp->GetConnectionLocation(LOC_VARIABLE, ConnIndex);
				NewObjVar->ObjPosX = (AIMultiEventSpacing * i) + ConnectorPos.X - (LO_MIN_SHAPE_SIZE/2);
				NewObjVar->ObjPosY = ConnectorPos.Y + 10;
			}
			else
			{
				NewObjVar->ObjPosX = (INT)((FLOAT)(LinkedObjVC->NewX - LinkedObjVC->Origin2D.X)/LinkedObjVC->Zoom2D + (FLOAT)(i * AIMultiEventSpacing));
				NewObjVar->ObjPosY = (INT)((FLOAT)(LinkedObjVC->NewY - LinkedObjVC->Origin2D.Y)/LinkedObjVC->Zoom2D);
				NewObjVar->SnapPosition(KISMET_GRIDSIZE, AIMaxSequenceSize);
			}

			NewObjVar->ObjValue = Actor;
			NewObjVar->Modify();
			NewObjVar->ParentSequence = Sequence;
			Sequence->SequenceObjects.AddItem(NewObjVar);

			NewObjVar->OnCreated();

			AddToSelection(NewObjVar);

			// If desired, and we have a connector selected, attach to it now
			if(bAttachVarsToConnector && ConnSeqOp && (ConnType == LOC_VARIABLE))
			{
				MakeVariableConnection(ConnSeqOp, ConnIndex, NewObjVar);
			}
		}

		Transaction.End();

		RefreshViewport();
	}
}

/**
 * Creates a new variable at the selected connector and automatically links it.
 *
 * PORT3240: retail 0x110EFB90 (id 27138). Transaction "New Var"; direct add to SequenceObjects.
 */
void WxHuxleyAIEditor::OnContextCreateLinkedVariable(wxCommandEvent &In)
{
	if(ConnSeqOp != NULL && ConnType == LOC_VARIABLE)
	{
		UClass* varClass = ConnSeqOp->VariableLinks(ConnIndex).ExpectedType;
		if(varClass)
		{
			FAIEditorTrans Transaction( TEXT("New Var") );
			Sequence->Modify();

			USequenceVariable *var = ConstructObject<USequenceVariable>( varClass, Sequence, NAME_None, RF_Transactional );
			debugf(TEXT("Created new %s in sequence %s"),*var->GetName(),*Sequence->GetName());

			FIntPoint ConnectorPos = ConnSeqOp->GetConnectionLocation(LOC_VARIABLE, ConnIndex);
			var->ObjPosX = ConnectorPos.X - (LO_MIN_SHAPE_SIZE/2);
			var->ObjPosY = ConnectorPos.Y + 10;

			var->Modify();
			var->ParentSequence = Sequence;
			Sequence->SequenceObjects.AddItem(var);

			var->OnCreated();

			EmptySelection();
			AddToSelection(var);

			MakeVariableConnection(ConnSeqOp, ConnIndex, var);

			Transaction.End();

			RefreshViewport();
		}
	}
}

/**
 * Creates a new event using the selected actor(s), allowing only events that the actor(s) support.
 *
 * PORT3240: retail 0x110EFDA0 (id range IDM_HAI_NEW_SEQUENCE_EVENT_START..END = 10387..10487). Transaction "New Event";
 * no position validity / cross level checks; events are added directly to SequenceObjects.
 */
void WxHuxleyAIEditor::OnContextNewScriptingEventContext( wxCommandEvent& In )
{
	if (NewObjActors.Num() > 0)
	{
		FAIEditorTrans Transaction( TEXT("New Event") );
		Sequence->Modify();
		EmptySelection();

		INT NewSeqEvtIndex = In.GetId() - IDM_HAI_NEW_SEQUENCE_EVENT_START;
		check( NewSeqEvtIndex >= 0 && NewSeqEvtIndex < NewEventClasses.Num() );

		UClass* NewSeqEvtClass = NewEventClasses(NewSeqEvtIndex);

		for(INT i=0; i<NewObjActors.Num(); i++)
		{
			AActor* Actor = NewObjActors(i);
			USequenceEvent* NewSeqEvt = ConstructObject<USequenceEvent>( NewSeqEvtClass, Sequence, NAME_None, RF_Transactional );

			NewSeqEvt->ObjPosX = (INT)((FLOAT)(LinkedObjVC->NewX - LinkedObjVC->Origin2D.X)/LinkedObjVC->Zoom2D);
			NewSeqEvt->ObjPosY = (INT)((FLOAT)(LinkedObjVC->NewY - LinkedObjVC->Origin2D.Y)/LinkedObjVC->Zoom2D + (FLOAT)(i * AIMultiEventSpacing));
			NewSeqEvt->SnapPosition(KISMET_GRIDSIZE, AIMaxSequenceSize);

			NewSeqEvt->ObjName = FString::Printf( TEXT("%s %s"), *Actor->GetName(), *NewSeqEvt->ObjName );
			NewSeqEvt->Originator = Actor;
			NewSeqEvt->Modify();
			NewSeqEvt->ParentSequence = Sequence;
			Sequence->SequenceObjects.AddItem(NewSeqEvt);

			NewSeqEvt->OnCreated();

			AddToSelection(NewSeqEvt);
			debugf(TEXT("Created new %s in sequence %s [%s]"),*NewSeqEvt->GetName(),*Sequence->GetName(),*NewSeqEvt->ObjName);
		}

		Transaction.End();

		RefreshViewport();
	}
}

/*-----------------------------------------------------------------------------
	Sequences: create / export / import
-----------------------------------------------------------------------------*/

/**
 * Removes the selected sequence objects from their current sequence and places them in a new sub sequence.
 *
 * PORT3240: retail 0x110F3990 (id 27158). Much simpler than Kismet: no automatic SequenceActivated events / FinishSequence
 * actions are created for the links that leave the selection, only the selected objects are copied into the new sequence.
 */
void WxHuxleyAIEditor::OnContextCreateSequence( wxCommandEvent& In )
{
	// pop up an option to name the new sequence
	WxDlgGenericStringEntry dlg;
	INT Result = dlg.ShowModal( TEXT("NameSequence"), TEXT("SequenceName"), TEXT("Sub_Sequence") );
	if (Result == wxID_OK)
	{
		FString NewSeqName = dlg.GetEnteredString();
		NewSeqName = NewSeqName.Replace(TEXT(" "),TEXT("_"));

		USequence* ExistingSequence = FindObject<USequence>(Sequence, *NewSeqName);
		if (ExistingSequence)
		{
			appMsgf(AMT_OK, TEXT("An object named '%s' already exists.\n(If you renamed a Prefab there may be other objects causing the name conflict, like one of the archetypes.)"), *ExistingSequence->GetFullName());
		}
		else
		{
			FAIEditorTrans Transaction( TEXT("NewSequence") );
			Sequence->Modify();

			// create the new sequence
			USequence *NewSeq = ConstructObject<USequence>(USequence::StaticClass(), Sequence, *NewSeqName, RF_Transactional);
			check(NewSeq != NULL && "Failed to create new sub sequence");
			NewSeq->ObjName = NewSeqName;
			NewSeq->ObjPosX = (INT)((FLOAT)(LinkedObjVC->NewX - LinkedObjVC->Origin2D.X)/LinkedObjVC->Zoom2D);
			NewSeq->ObjPosY = (INT)((FLOAT)(LinkedObjVC->NewY - LinkedObjVC->Origin2D.Y)/LinkedObjVC->Zoom2D);
			NewSeq->DefaultViewX = LinkedObjVC->Origin2D.X;
			NewSeq->DefaultViewY = LinkedObjVC->Origin2D.Y;
			NewSeq->DefaultViewZoom = LinkedObjVC->Zoom2D;
			NewSeq->SnapPosition(KISMET_GRIDSIZE, AIMaxSequenceSize);

			// add the new sequence to this sequence
			NewSeq->Modify();
			NewSeq->ParentSequence = Sequence;
			Sequence->SequenceObjects.AddItem(NewSeq);

			// Now we have created our new sub-sequence, we basically cut and paste our selected objects into it.

			// Add current selection to the selection set.
			USelection* SelectionSet = GEditor->GetSelectedObjects();
			SelectionSet->SelectNone( USequenceObject::StaticClass() );
			for(INT i=0; i<SelectedSeqObjs.Num(); i++)
			{
				SelectionSet->Select( SelectedSeqObjs(i) );
			}

			// Export to text.
			FStringOutputDevice TempAr;
			const FExportObjectInnerContext Context;
			UExporter::ExportToOutputDevice( &Context, Sequence, NULL, TempAr, TEXT("copy"), 0, PPF_ExportsNotFullyQualified );

			SelectionSet->SelectNone( USequenceObject::StaticClass() );

			// Import into new sequence.
			const TCHAR* TempStr = *TempAr;
			USequenceFactory* Factory = new USequenceFactory;
			Factory->FactoryCreateText( NULL, NewSeq, NAME_None, RF_Transactional, NULL, TEXT(""), TempStr, TempStr+appStrlen(TempStr), GWarn );

			NewSeq->OnCreated();

			// May have disconnected some Matinee actions from their data...
			NewSeq->UpdateInterpActionConnectors();

			Transaction.End();

			// Delete the selected SequenceObjects that we copied into new sequence.
			// This is its own undo transaction.
			DeleteSelected();

			// Select just the newly created sequence.
			EmptySelection();
			AddToSelection(NewSeq);

			// Rebuild the tree control to show new sequence.
			RebuildTreeControl();

			ClearCopiedConnections();
		}
	}
}

/**
 * Initialises the sequence this editor was opened on (called by OpenAIEditor 0x110F5420 right after the window is shown):
 * names it, positions it at the mouse position, stores the current view and re-imports a copy export of itself.
 *
 * PORT3240: retail 0x110F50A0 (a retail copy of the second half of OnContextCreateSequence applied to this->Sequence).
 * The retail function has no name in the binary; the same source line (767) assert "Failed to create new sub sequence".
 */
void WxHuxleyAIEditor::InitNewSequenceContents()
{
	USequence* NewSeq = Sequence;

	FString NewSeqName = NewSeq->GetSeqObjFullName();
	NewSeqName = NewSeqName.Replace(TEXT(" "),TEXT("_"));

	FAIEditorTrans Transaction( TEXT("NewSequence") );

	check(NewSeq != NULL && "Failed to create new sub sequence");
	NewSeq->ObjName = NewSeqName;
	NewSeq->ObjPosX = (INT)((FLOAT)(LinkedObjVC->NewX - LinkedObjVC->Origin2D.X)/LinkedObjVC->Zoom2D);
	NewSeq->ObjPosY = (INT)((FLOAT)(LinkedObjVC->NewY - LinkedObjVC->Origin2D.Y)/LinkedObjVC->Zoom2D);
	NewSeq->DefaultViewX = LinkedObjVC->Origin2D.X;
	NewSeq->DefaultViewY = LinkedObjVC->Origin2D.Y;
	NewSeq->DefaultViewZoom = LinkedObjVC->Zoom2D;
	NewSeq->SnapPosition(KISMET_GRIDSIZE, AIMaxSequenceSize);
	NewSeq->Modify();

	// Export to text.
	FStringOutputDevice TempAr;
	const FExportObjectInnerContext Context;
	UExporter::ExportToOutputDevice( &Context, Sequence, NULL, TempAr, TEXT("copy"), 0, PPF_ExportsNotFullyQualified );

	// Import into the sequence.
	const TCHAR* TempStr = *TempAr;
	USequenceFactory* Factory = new USequenceFactory;
	Factory->FactoryCreateText( NULL, NewSeq, NAME_None, RF_Transactional, NULL, TEXT(""), TempStr, TempStr+appStrlen(TempStr), GWarn );

	NewSeq->OnCreated();
	NewSeq->UpdateInterpActionConnectors();

	Transaction.End();

	ClearCopiedConnections();
}

/**
 * Takes the currently selected sequences and exports them to a package.
 *
 * PORT3240: retail 0x110F3F70 (id 27159). Hard coded strings ("Export Sequence %s", "Must specify valid sequence name and package.").
 * The ClearFlags(RF_TagImp|RF_TagExp) loop of Kismet is not in the retail code.
 */
void WxHuxleyAIEditor::OnContextExportSequence( wxCommandEvent& In )
{
	// iterate through selected objects, looking for any sequences
	for (INT Idx = 0; Idx < SelectedSeqObjs.Num(); Idx++)
	{
		USequence *seq = Cast<USequence>(SelectedSeqObjs(Idx));
		if (seq != NULL)
		{
			// first get the package to export to
			WxDlgRename renameDlg;
			renameDlg.SetTitle(*FString::Printf(TEXT("Export Sequence %s"),*seq->GetName()));
			FString newPkg, newGroup, newName = seq->GetName();
			if (renameDlg.ShowModal(newPkg,newGroup,newName) == wxID_OK)
			{
				if (renameDlg.GetNewName().Len() == 0 ||
					renameDlg.GetNewPackage().Len() == 0)
				{
					appMsgf(AMT_OK, TEXT("Must specify valid sequence name and package."));
				}
				else
				{
					UPackage *pkg = GEngine->CreatePackage(NULL,*renameDlg.GetNewPackage());
					pkg->SetFlags(RF_Standalone);
					if (renameDlg.GetNewGroup().Len() != 0)
					{
						pkg = GEngine->CreatePackage(pkg,*renameDlg.GetNewGroup());
						pkg->SetFlags(RF_Standalone);
					}

					FStringOutputDevice TempAr;
					const FExportObjectInnerContext Context;
					UExporter::ExportToOutputDevice( &Context, seq, NULL, TempAr, TEXT("t3d"), 0, PPF_ExportsNotFullyQualified );

					// replace the Name=SequenceName with Name=PackageSequenceName
					// this is so that the factory will create the sequence on top of any existing sequence in the package properly
					FString OldStr(FString::Printf(TEXT("Name=%s"), *seq->GetName()));
					FString NewStr(FString::Printf(TEXT("Name=%s"), *renameDlg.GetNewName()));
					FString TextToImport = TempAr.Replace(*OldStr, *NewStr);

					const TCHAR* TempStr = *TextToImport;
					USequenceFactory* Factory = new USequenceFactory;
					UObject* NewObj = Factory->FactoryCreateText( NULL, pkg, NAME_None, RF_Transactional, NULL, TEXT(""), TempStr, TempStr+appStrlen(TempStr), GWarn );
					NewObj->SetFlags( RF_Public | RF_Standalone );

					check(NewObj->GetOuter() == pkg);
					check(renameDlg.GetNewName() == NewObj->GetName());

					USequence* NewSeq = CastChecked<USequence>(NewObj);

					// Set name of new sequence in package to desired name.
					NewSeq->ObjName = NewSeq->GetName();

					// and clear any unwanted properties
					NewSeq->OnExport();

					// Mark the package we exported this into as dirty
					NewSeq->MarkPackageDirty();
				}
			}
		}
	}
}

/**
 * Imports a USequence from a package: copies the first currently selected (generic browser) USequence into the current sequence.
 *
 * PORT3240: retail 0x110F4660 (id 27160). Transaction "Import Sequence"; no UpdatePropertyWindow / NotifyObjectsChanged.
 */
void WxHuxleyAIEditor::OnContextImportSequence( wxCommandEvent &In )
{
	USequence *seq = Cast<USequence>(GEditor->GetSelectedObjects()->GetTop(USequence::StaticClass()));
	// make a copy of the sequence
	if (seq != NULL)
	{
		{
			FAIEditorTrans Transaction( TEXT("Import Sequence") );
			Sequence->Modify();

			FStringOutputDevice TempAr;
			const FExportObjectInnerContext Context;
			UExporter::ExportToOutputDevice( &Context, seq, NULL, TempAr, TEXT("t3d"), 0, PPF_ExportsNotFullyQualified );

			const TCHAR* TempStr = *TempAr;
			USequenceFactory* Factory = new USequenceFactory;
			UObject* NewObj = Factory->FactoryCreateText( NULL, Sequence, NAME_None, RF_Transactional, NULL, TEXT("paste"), TempStr, TempStr+appStrlen(TempStr), GWarn );

			check(NewObj);
			USequence* NewSeq = CastChecked<USequence>(NewObj);

			// and set the object position
			NewSeq->ObjPosX = (INT)((FLOAT)(LinkedObjVC->NewX - LinkedObjVC->Origin2D.X)/LinkedObjVC->Zoom2D);
			NewSeq->ObjPosY = (INT)((FLOAT)(LinkedObjVC->NewY - LinkedObjVC->Origin2D.Y)/LinkedObjVC->Zoom2D);
			NewSeq->SnapPosition(KISMET_GRIDSIZE, AIMaxSequenceSize);

			EmptySelection();
			AddToSelection(NewSeq);
		} // transaction

		// Rebuild the tree to show new sequence.
		RebuildTreeControl();

		// Importing sequence may have changed named variable status, so update now.
		GetRootSequence()->UpdateNamedVarStatus();
		GetRootSequence()->UpdateInterpActionConnectors();
	}
}

/*-----------------------------------------------------------------------------
	Search
-----------------------------------------------------------------------------*/

/**
 * Handler for pressing the Search button (or Enter in the entry box) of the AI editor search tool. Searches the root
 * sequence recursively and puts the results into the result list box.
 *
 * PORT3240: retail 0x110F16E0 (ids 27174 and 27175). The search runs inline (there is no DoSilentSearch, no search scope,
 * only the first four search types, name lookup with FNAME_Add).
 */
void WxHuxleyAIEditor::OnDoSearch(wxCommandEvent &In)
{
	// Should not be able to call this if the Search dialog is not up!
	check(SearchWindow);

	TArray<USequenceObject*> Results;
	FString SearchString = SearchWindow->GetSearchString();
	if(SearchString.Len() > 0)
	{
		const INT SearchType = SearchWindow->GetSearchType();
		const FName SearchName = FName(*SearchString,FNAME_Add,TRUE);

		USequence* RootSeq = GetRootSequence();
		check(RootSeq);

		// Comment/Name
		if(SearchType == 0 /*KST_NameComment*/)
		{
			RootSeq->FindSeqObjectsByName(SearchString, TRUE, Results, TRUE);
		}
		// Reference Object
		else if(SearchType == 1 /*KST_ObjName*/)
		{
			RootSeq->FindSeqObjectsByObjectName(SearchName, Results, TRUE);
		}
		// Named Variable (uses and declarations)
		else if(SearchType == 2 /*KST_VarName*/ || SearchType == 3 /*KST_VarNameUses*/)
		{
			TArray<USequenceVariable*> ResultVars;
			RootSeq->FindNamedVariables(SearchName, (SearchType == 3), ResultVars, TRUE);

			// Copy results into Results array.
			for(INT i=0; i<ResultVars.Num(); i++)
			{
				Results.AddItem( ResultVars(i) );
			}
		}
	}

	// Update the list box with search results.
	SearchWindow->ClearResultsList();

	for(INT i=0; i<Results.Num(); i++)
	{
		check( Results(i) );

		FString ResultName;

		// If there is a comment, put it after the object name in brackets.
		if(Results(i)->ObjComment.Len() > 0)
		{
			ResultName = FString::Printf( TEXT("%s (%s)"),*Results(i)->GetSeqObjFullName(),*Results(i)->ObjComment );
		}
		else
		{
			ResultName = Results(i)->GetSeqObjFullName();
		}

		SearchWindow->AppendResult( *ResultName, Results(i) );
	}
}

/**
 * Called when the user clicks on a search result. Changes the active sequence and centers the view on the sequence object.
 *
 * PORT3240: retail 0x110F1C70 (id 27176); does not save the search settings.
 */
void WxHuxleyAIEditor::OnSearchResultChanged(wxCommandEvent &In)
{
	USequenceObject* SeqObj = SearchWindow->GetSelectedResult();
	if ( SeqObj )
	{
		CenterViewOnSeqObj( SeqObj );
	}
}

// DoSearch (retail 0x110F1D20): defined here (the core file only declares it).
/**
 * Runs a search now: opens the search window if needed, sets the text and type, runs the search and optionally jumps to the
 * first result.
 *
 * PORT3240: retail 0x110F1D20 (the retail signature has the type as plain INT).
 */
void WxHuxleyAIEditor::DoSearch(const TCHAR* InText, INT SearchType, UBOOL bJumpToFirstResult)
{
	// If search window is not currently open - open it now.
	if(!SearchWindow)
	{
		wxCommandEvent DummyEvent;
		OnOpenSearch( DummyEvent );
		check(SearchWindow);
	}

	// Enter the selected text into the search box, select the search type, and start the search.
	SearchWindow->SetSearchString( InText );
	SearchWindow->SetSearchType( SearchType );

	{
		wxCommandEvent DummyEvent;
		OnDoSearch( DummyEvent );
	}

	// If we had some valid results, select the first one and move to it.
	if( bJumpToFirstResult && SearchWindow->GetNumResults() > 0 )
	{
		SearchWindow->SetResultListSelection(0);

		wxCommandEvent DummyEvent;
		OnSearchResultChanged( DummyEvent );
	}
}




#endif	// GAMENAME == HUXLEYGAME
