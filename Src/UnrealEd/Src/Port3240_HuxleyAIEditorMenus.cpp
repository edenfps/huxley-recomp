/*=============================================================================
	Port3240_HuxleyAIEditorMenus.cpp: toolbar, status bar, popup menus, search/update windows and the sequence tree of
	the Huxley AI Editor (retail source file HuxleyAIEditorMenu.cpp, exe 0x110FEBB0..0x11107160 plus the quest proxy
	additions to the Kismet menus at 0x11A84E70/0x11A85440). See HuxleyAIEditor.h.

	The retail file is a copy of Kismet's KismetMenus.cpp: hard coded English strings, no search scope, no apply-comment
	-style / comment-to-front menu entries, Huxley classes in the "new object" menu. wx 2.6 -> 2.8 adaptations are noted
	where they occur.
=============================================================================*/

#include "UnrealEd.h"
#include "UnLinkedObjEditor.h"
#include "Kismet.h"
#include "EngineSequenceClasses.h"
#include "UnLinkedObjDrawUtils.h"
#include "HuxleyAIEditor.h"
#include "Port3240_HuxleyEdClasses.h"

#if GAMENAME == HUXLEYGAME

/** Defined in KismetMenus.cpp (hash of a menu pointer for TMap<wxMenu*,...>; retail uses appMemCrc of the pointer, 0x10966720). */
DWORD GetTypeHash(const wxMenu* A);

/** Defined in KismetMenus.cpp (no-op serialisation of a wxTreeItemId, the retail map serialiser 0x111018D0 serialises only the keys). */
FArchive& operator<<(FArchive &Ar, wxTreeItemId &Id);


/*-----------------------------------------------------------------------------
	WxAIEditorToolBar (retail 0x11100150).
-----------------------------------------------------------------------------*/

BEGIN_EVENT_TABLE( WxAIEditorToolBar, wxToolBar )
END_EVENT_TABLE()

WxAIEditorToolBar::WxAIEditorToolBar( wxWindow* InParent, wxWindowID InID )
	: wxToolBar( InParent, InID, wxDefaultPosition, wxDefaultSize, wxTB_HORIZONTAL | wxTB_3DBUTTONS )		// retail style 20
{
	ParentSequenceB.Load(TEXT("KIS_Parent"));
	RenameSequenceB.Load(TEXT("KIS_Rename"));
	HideB.Load(TEXT("KIS_HideConnectors"));
	ShowB.Load(TEXT("KIS_ShowConnectors"));
	CurvesB.Load(TEXT("KIS_DrawCurves"));
	SearchB.Load(TEXT("KIS_Search"));
	ZoomToFitB.Load(TEXT("KIS_ZoomToFit"));
	UpdateB.Load(TEXT("KIS_Search"));			// retail loads the search bitmap for the update tool as well
	OpenB.Load(TEXT("Save"));					// retail: the last tool is "Save AI Sequence", not Kismet's "open new window"

	SetToolBitmapSize( wxSize( 18, 18 ) );

	// PORT3240: wx 2.6 AddTool(id, bitmap, shortHelp, longHelp) -> wx 2.8 AddTool(id, bitmap, shortHelp) (the retail long help is empty).
	AddSeparator();
	AddTool(IDM_HAI_PARENTSEQ, ParentSequenceB, TEXT("Open Parent Sequence"));
	AddTool(IDM_HAI_RENAMESEQ, RenameSequenceB, TEXT("Rename Sequence"));
	AddSeparator();
	AddTool(IDM_HAI_BUTTON_ZOOMTOFIT, ZoomToFitB, TEXT("Zoom To Fit"));
	AddSeparator();
	AddTool(IDM_HAI_BUTTON_HIDE_CONNECTORS, HideB, TEXT("Hide Unused Connectors"));
	AddTool(IDM_HAI_BUTTON_SHOW_CONNECTORS, ShowB, TEXT("Show All Connectors"));
	AddSeparator();
	// retail passes an empty short help / long help to the check tools (the label is the first string)
	AddCheckTool(IDM_HAI_BUTTON_SHOW_CURVES, TEXT("Toggle Curved Connections"), CurvesB, wxNullBitmap, TEXT(""), TEXT(""));
	ToggleTool(IDM_HAI_BUTTON_SHOW_CURVES, true);
	AddSeparator();
	AddCheckTool(IDM_HAI_OPENSEARCH, TEXT("Search Tool"), SearchB, wxNullBitmap, TEXT(""), TEXT(""));
	AddCheckTool(IDM_HAI_OPENUPDATE, TEXT("Update List"), UpdateB, wxNullBitmap, TEXT(""), TEXT(""));
	AddSeparator();
	AddTool(IDM_HAI_OPENNEWWINDOW, OpenB, TEXT("Save AI Sequence"));

	Realize();
}

WxAIEditorToolBar::~WxAIEditorToolBar()
{
}

/*-----------------------------------------------------------------------------
	WxAIEditorStatusBar (retail 0x110FEBB0, SetMouseOverObject 0x11101EC0).
-----------------------------------------------------------------------------*/

WxAIEditorStatusBar::WxAIEditorStatusBar( wxWindow* InParent, wxWindowID InID )
	: wxStatusBar( InParent, InID, wxST_SIZEGRIP, TEXT("") )
{
	INT Widths[2] = {-1, 150};

	SetFieldsCount(2, Widths);

	SetStatusText( TEXT("Object: None"), 0 );
}

WxAIEditorStatusBar::~WxAIEditorStatusBar()
{
}

void WxAIEditorStatusBar::SetMouseOverObject(USequenceObject* SeqObj)
{
	FString ObjInfo(*LocalizeUnrealEd("ObjectNone"));
	if(SeqObj)
	{
		// PORT3240: retail does FString::Printf(Localize("Object_F"), *ObjName); our UnrealEd.int uses the {0} form, hence LocalizeSecure.
		ObjInfo = FString::Printf( LocalizeSecure(LocalizeUnrealEd("Object_F"), *SeqObj->ObjName) );
	}

	SetStatusText( *ObjInfo, 0 );
}

/*-----------------------------------------------------------------------------
	WxMBHuxleyAIEditorNewObject (constructor 0x11108780, class menu builder 0x11107160).
-----------------------------------------------------------------------------*/

typedef TMap<FString,wxMenu*> FHuxAISubmenuMap;
typedef TMap<wxMenu*,FHuxAISubmenuMap*> FHuxAIMenuSubmenuMap;

/** Menu registered for the first class of the map that SeqClass derives from (the retail loop over the map pairs), or NULL. */
static wxMenu* HuxAIFindMenuForClass( const TMap<UClass*,wxMenu*>& ClassMenuMap, UClass* SeqClass )
{
	for( TMap<UClass*,wxMenu*>::TConstIterator It(ClassMenuMap); It; ++It )
	{
		if( SeqClass->IsChildOf(It.Key()) )
		{
			return It.Value();
		}
	}
	return NULL;
}

/**
 * Adds an item creating SeqClass to Menu: in the submenu of its ObjCategory when it has one (created on demand), else
 * directly in the menu. The category submenu gets the id CategoryBase + (number of submenus), the item ItemBase + class index.
 * bVariableMenu applies the retail filter of the variable menu: only the categories "Huxley Var"/"Int"/"Float" and
 * the uncategorised "Bool" variable are listed.
 */
static void HuxAIAddNewObjectItem( wxMenu* Menu, FHuxAIMenuSubmenuMap& SubmenuMap, USequenceObject* SeqObjDefault, INT ClassIndex, INT CategoryBase, INT ItemBase, UBOOL bVariableMenu )
{
	const FString& OpName = SeqObjDefault->ObjName;
	const FString& CategoryName = SeqObjDefault->ObjCategory;
	if( CategoryName.Len() > 0 )
	{
		FHuxAISubmenuMap* Submenus = SubmenuMap.FindRef(Menu);
		if( Submenus == NULL )
		{
			return;
		}
		if( bVariableMenu && appStrcmp(*CategoryName, TEXT("Huxley Var")) != 0 && appStrcmp(*CategoryName, TEXT("Int")) != 0 && appStrcmp(*CategoryName, TEXT("Float")) != 0 )
		{
			return;
		}
		wxMenu* Submenu = Submenus->FindRef(CategoryName);
		if( Submenu == NULL )
		{
			Submenu = new wxMenu();
			Submenus->Set(*CategoryName, Submenu);
			Menu->Append(CategoryBase + Submenus->Num(), *CategoryName, Submenu, TEXT(""));
		}
		Submenu->Append(ItemBase + ClassIndex, *OpName, TEXT(""));
	}
	else
	{
		if( bVariableMenu && appStrcmp(*OpName, TEXT("Bool")) != 0 )
		{
			return;
		}
		Menu->Append(ItemBase + ClassIndex, *OpName, TEXT(""));
	}
}

/** retail 0x11107160 */
void WxMBHuxleyAIEditorNewObject::BuildClassMenus(WxHuxleyAIEditor* SeqEditor)
{
	// the four top level menus
	ThinkMenu = new wxMenu();
	Append( IDM_HAIM_NEW_THINK, TEXT("New Huxley AI Think"), ThinkMenu, TEXT("") );
	ActionMenu = new wxMenu();
	Append( IDM_HAIM_NEW_ACTION, TEXT("New Huxley AI Action"), ActionMenu, TEXT("") );
	EventMenu = new wxMenu();
	Append( IDM_HAIM_NEW_EVENT, TEXT("New Huxley AI Event"), EventMenu, TEXT("") );
	VariableMenu = new wxMenu();
	Append( IDM_HAIM_NEW_VARIABLE, TEXT("New Huxley AI Variable"), VariableMenu, TEXT("") );

	// map of sequence object classes to their menus
	TMap<UClass*,wxMenu*> ThinkMap, ActionMap, EventMap, VariableMap;
	UClass* ThinkClass = Port3240_SC_HuxleySequenceAIThink();
	UClass* ActionClass = Port3240_SC_HuxleySequenceAIAction();
	UClass* LatentClass = Port3240_SC_HuxleySeqAct_AILatent();
	UClass* EventClass = Port3240_SC_HuxleySequenceEvent_AIEditor();
	if( ThinkClass )	ThinkMap.Set(ThinkClass, ThinkMenu);
	if( ActionClass )	ActionMap.Set(ActionClass, ActionMenu);
	if( LatentClass )	ActionMap.Set(LatentClass, ActionMenu);
	if( EventClass )	EventMap.Set(EventClass, EventMenu);
	VariableMap.Set(USequenceVariable::StaticClass(), VariableMenu);

	// category submenus of every top level menu
	FHuxAISubmenuMap ThinkSubmenus, ActionSubmenus, EventSubmenus, VariableSubmenus;
	FHuxAIMenuSubmenuMap SubmenuMap;
	SubmenuMap.Set(ThinkMenu, &ThinkSubmenus);
	SubmenuMap.Set(ActionMenu, &ActionSubmenus);
	SubmenuMap.Set(EventMenu, &EventSubmenus);
	SubmenuMap.Set(VariableMenu, &VariableSubmenus);

	for( INT i=0; i<SeqEditor->SeqObjClasses.Num(); i++ )
	{
		UClass* SeqClass = SeqEditor->SeqObjClasses(i);
		if( SeqClass == NULL || SeqClass->IsChildOf(USequenceFrame::StaticClass()) )
		{
			continue;
		}
		USequenceObject* SeqObjDefault = (USequenceObject*)SeqClass->GetDefaultObject();

		// think menu
		if( wxMenu* Menu = HuxAIFindMenuForClass(ThinkMap, SeqClass) )
		{
			HuxAIAddNewObjectItem( Menu, SubmenuMap, SeqObjDefault, i, IDM_HAIM_NEW_CATEGORY_START, IDM_HAI_NEW_SEQUENCE_ACTION_START, FALSE );
		}
		// action menu (the only one with its own id ranges: category 29195+, item 30196+)
		if( wxMenu* Menu = HuxAIFindMenuForClass(ActionMap, SeqClass) )
		{
			HuxAIAddNewObjectItem( Menu, SubmenuMap, SeqObjDefault, i, IDM_HAIM_NEW_ACTION_CATEGORY_START, IDM_HAI_NEW_SEQUENCE_EVENTCLASS_START, FALSE );
		}
		// event menu
		if( wxMenu* Menu = HuxAIFindMenuForClass(EventMap, SeqClass) )
		{
			HuxAIAddNewObjectItem( Menu, SubmenuMap, SeqObjDefault, i, IDM_HAIM_NEW_CATEGORY_START, IDM_HAI_NEW_SEQUENCE_ACTION_START, FALSE );
		}
		// variable menu
		if( wxMenu* Menu = HuxAIFindMenuForClass(VariableMap, SeqClass) )
		{
			HuxAIAddNewObjectItem( Menu, SubmenuMap, SeqObjDefault, i, IDM_HAIM_NEW_CATEGORY_START, IDM_HAI_NEW_SEQUENCE_ACTION_START, TRUE );
		}
	}
}

WxMBHuxleyAIEditorNewObject::WxMBHuxleyAIEditorNewObject(WxHuxleyAIEditor* SeqEditor)
	: ActionMenu(NULL), ThinkMenu(NULL), EventMenu(NULL), VariableMenu(NULL)
{
	// index of the (last) AI group class in the editor's class list
	INT GroupIndex = INDEX_NONE;
	UClass* GroupClass = Port3240_SC_HuxleySeqAIAct_Group();
	for( INT i=0; i<SeqEditor->SeqObjClasses.Num(); i++ )
	{
		if( SeqEditor->SeqObjClasses(i) != NULL && GroupClass != NULL && SeqEditor->SeqObjClasses(i)->IsChildOf(GroupClass) )
		{
			GroupIndex = i;
		}
	}

	BuildClassMenus( SeqEditor );

	if( GroupIndex != INDEX_NONE )
	{
		AppendSeparator();
		Append( IDM_HAI_NEW_SEQUENCE_OBJECT_START+GroupIndex, TEXT("New Huxley AI Group"), TEXT("") );
		SeqEditor->NewGroupMenuID = IDM_HAI_NEW_SEQUENCE_OBJECT_START+GroupIndex;
	}

	// retail 0x110F1F20: refreshes NewObjActors/NewEventClasses of the editor
	SeqEditor->BuildSelectedActorLists();
}

WxMBHuxleyAIEditorNewObject::~WxMBHuxleyAIEditorNewObject()
{
}

/*-----------------------------------------------------------------------------
	WxMBHuxleyAIEditorObjectOptions (retail 0x11103F90).
-----------------------------------------------------------------------------*/

WxMBHuxleyAIEditorObjectOptions::WxMBHuxleyAIEditorObjectOptions(WxHuxleyAIEditor* SeqEditor)
{
	// look for actions that need to be updated
	USequenceOp *UpdateOp = NULL;
	for (INT idx = 0; idx < SeqEditor->SelectedSeqObjs.Num() && UpdateOp == NULL; idx++)
	{
		USequenceOp *Op = Cast<USequenceOp>(SeqEditor->SelectedSeqObjs(idx));
		if (Op != NULL && !Op->IsA(USequence::StaticClass()) && Op->ObjClassVersion != Op->ObjInstanceVersion)
		{
			UpdateOp = Op;
		}
	}
	if (UpdateOp != NULL)
	{
		Append(IDM_HAIM_UPDATE_ACTION, *FString::Printf(TEXT("Update '%s' to latest version"), *UpdateOp->ObjName), TEXT(""));
		AppendSeparator();
	}

	NewVariableMenu = NULL;

	// If one Op is selected, add the matinee / switch entries
	if(SeqEditor->SelectedSeqObjs.Num() == 1)
	{
		UBOOL bSeperate = FALSE;
		USequenceOp* SeqOp = Cast<USequenceOp>( SeqEditor->SelectedSeqObjs(0) );

		USeqAct_Interp* Interp = Cast<USeqAct_Interp>( SeqOp );
		if(Interp)
		{
			Append( IDM_HAIM_OPEN_INTERPEDIT, TEXT("Open Matinee"), TEXT("") );
			bSeperate = TRUE;
		}

		USeqCond_SwitchBase* Switch = Cast<USeqCond_SwitchBase>(SeqOp);
		if( Switch )
		{
			Append( IDM_HAIM_SWITCH_ADD, TEXT("Add Switch"), TEXT("") );
			bSeperate = TRUE;
		}

		if( bSeperate )
		{
			AppendSeparator();
		}
	}

	UBOOL bNeedsSeparator = FALSE;

	// search for the first selected event / object variable
	USequenceEvent *selectedEvt = NULL;
	USeqVar_Object *selectedObjVar = NULL;
	SeqEditor->SelectedSeqObjs.FindItemByClass<USequenceEvent>(&selectedEvt);
	SeqEditor->SelectedSeqObjs.FindItemByClass<USeqVar_Object>(&selectedObjVar);
	AActor *selectedActor = GEditor->GetSelectedActors()->GetTop<AActor>();
	AActor *AssignedActor = NULL;
	if(selectedEvt != NULL)
	{
		// add option to link selected actor to all selected events
		if (selectedActor != NULL)
		{
			// make sure the selected actor supports the event selected
			UBOOL bFoundMatch = 0;
			for (INT idx = 0; idx < selectedActor->SupportedEvents.Num() && !bFoundMatch; idx++)
			{
				if (selectedActor->SupportedEvents(idx)->IsChildOf(selectedEvt->GetClass()) ||
					selectedEvt->GetClass()->IsChildOf(selectedActor->SupportedEvents(idx)))
				{
					bFoundMatch = 1;
				}
			}
			if (bFoundMatch)
			{
				Append(IDM_HAIM_LINK_ACTOR_TO_EVT, *FString::Printf(TEXT("Assign %s To Event(s)"), *selectedActor->GetName()), TEXT(""));
				bNeedsSeparator = TRUE;
			}
		}
		if (selectedEvt->Originator != NULL)
		{
			AssignedActor = selectedEvt->Originator;
		}
	}
	if (selectedObjVar != NULL &&
		selectedActor != NULL)
	{
		bNeedsSeparator = TRUE;
		Append(IDM_HAIM_LINK_ACTOR_TO_OBJ, *FString::Printf(TEXT("Assign %s To Object Variable(s)"), *selectedActor->GetName()), TEXT(""));

		// If working with an object list
		USeqVar_ObjectList* ObjList = Cast<USeqVar_ObjectList>(selectedObjVar);
		if( ObjList )
		{
			TArray<AActor*> SelectedActors;
			GEditor->GetSelectedActors()->GetSelectedObjects<AActor>(SelectedActors);

			// Give option to insert selected actor into the list
			Append( IDM_HAIM_INSERT_ACTOR_TO_OBJLIST, *FString::Printf(TEXT("Insert %s Into Object List"), SelectedActors.Num() > 1 ? TEXT("Selected Actors") : *selectedActor->GetName()), TEXT(""));
			Append( IDM_HAIM_REMOVE_ACTOR_FROM_OBJLIST, *FString::Printf(TEXT("Remove %s From Object List"), SelectedActors.Num() > 1 ? TEXT("Selected Actors") : *selectedActor->GetName()), TEXT(""));
		}
	}

	if (AssignedActor == NULL &&
		selectedObjVar != NULL &&
		Cast<AActor>(selectedObjVar->ObjValue) != NULL)
	{
		AssignedActor = Cast<AActor>(selectedObjVar->ObjValue);
	}

	if (AssignedActor != NULL)
	{
		Append(IDM_HAIM_SELECT_ASSIGNED, *FString::Printf(TEXT("Select %s in viewports"), *AssignedActor->GetName()), TEXT(""));
		bNeedsSeparator = TRUE;
	}

	// if we have an object var selected, add an option to clear its contents
	if (selectedObjVar != NULL)
	{
		Append(IDM_HAIM_CLEAR_VARIABLE, TEXT("Clear Object Variable(s)"), TEXT(""));
		bNeedsSeparator = TRUE;
	}

	// Add options for finding definitions/uses of named variables, and for exposing variables/outputs.
	if( SeqEditor->SelectedSeqObjs.Num() == 1 )
	{
		USequenceVariable* SeqVar = Cast<USequenceVariable>( SeqEditor->SelectedSeqObjs(0) );
		if(SeqVar && SeqVar->VarName != NAME_None)
		{
			FString FindUsesString = FString::Printf( TEXT("Find Uses Of %s"), *(SeqVar->VarName.ToString()) );
			Append( IDM_HAIM_FIND_NAMEDVAR_USES, *FindUsesString, TEXT("") );
			bNeedsSeparator = TRUE;
		}

		USeqVar_Named* NamedVar = Cast<USeqVar_Named>( SeqEditor->SelectedSeqObjs(0) );
		if(NamedVar && NamedVar->FindVarName != NAME_None)
		{
			FString FindDefsString = FString::Printf( TEXT("Find Definition Of %s"), *(NamedVar->FindVarName.ToString()) );
			Append( IDM_HAIM_FIND_NAMEDVAR, *FindDefsString, TEXT("") );
			bNeedsSeparator = TRUE;
		}

		USequenceOp *Op = Cast<USequenceOp>(SeqEditor->SelectedSeqObjs(0));
		if (Op != NULL)
		{
			// build the list of variable classes
			TArray<UClass*> VariableClasses;
			for (TObjectIterator<UClass> It; It; ++It)
			{
				if (It->IsChildOf(USequenceVariable::StaticClass()))
				{
					VariableClasses.AddItem(*It);
				}
			}
			// get a list of all properties for this class
			TArray<UProperty*> OpProperties;
			SeqEditor->OpExposeVarLinkMap.Empty();
			UClass *SearchClass = Op->GetClass();
			while (SearchClass != NULL &&
				   SearchClass->IsChildOf(USequenceOp::StaticClass()))
			{
				for (TFieldIterator<UProperty,CLASS_None,FALSE> It(SearchClass); It; ++It)
				{
					if (It->PropertyFlags & CPF_Edit)
					{
						OpProperties.AddItem(*It);
					}
				}
				SearchClass = SearchClass->GetSuperClass();
			}
			// check each property to see if there is a variable link for it
			for (INT Idx = 0; Idx < OpProperties.Num(); Idx++)
			{
				for (INT VarIdx = 0; VarIdx < Op->VariableLinks.Num(); VarIdx++)
				{
					if (Op->VariableLinks(VarIdx).PropertyName == OpProperties(Idx)->GetFName())
					{
						// already has a link exposed, remove from the list
						OpProperties.Remove(Idx--,1);
						break;
					}
				}
			}
			// look for a list of variable links that are just hidden
			TArray<INT> HiddenVariableLinks;
			for (INT Idx = 0; Idx < Op->VariableLinks.Num(); Idx++)
			{
				if (Op->VariableLinks(Idx).bHidden)
				{
					HiddenVariableLinks.AddItem(Idx);
				}
			}
			UBOOL bAppendedMenu = FALSE;
			// if we still have properties left to expose
			if (OpProperties.Num() > 0 || HiddenVariableLinks.Num() > 0)
			{
				bAppendedMenu = TRUE;
				if ( bNeedsSeparator )
				{
					bNeedsSeparator = FALSE;
					AppendSeparator();
				}
				// create the submenu
				wxMenu *ExposeMenu = new wxMenu();
				INT MapId = 0;
				for (INT Idx = 0; Idx < OpProperties.Num(); Idx++)
				{
					for (INT VarIdx = 0; VarIdx < VariableClasses.Num(); VarIdx++)
					{
						USequenceVariable *DefaultVar = (USequenceVariable*)(VariableClasses(VarIdx)->GetDefaultObject());
						if (DefaultVar != NULL &&
							DefaultVar->SupportsProperty(OpProperties(Idx)))
						{
							// add a property expose entry
							SeqEditor->OpExposeVarLinkMap.Set(MapId,FExposeVarLinkInfo(OpProperties(Idx),VariableClasses(VarIdx)));
							// and add it to the menu
							ExposeMenu->Append(IDM_HAIM_EXPOSE_VARIABLE_START+MapId,*FString::Printf(TEXT("%s - %s"),*OpProperties(Idx)->GetName(),*DefaultVar->ObjName),TEXT(""));
							MapId++;
						}
					}
				}
				// add any hidden variable links
				for (INT Idx = 0; Idx < HiddenVariableLinks.Num(); Idx++)
				{
					INT VarLinkIdx = HiddenVariableLinks(Idx);
					USequenceVariable *DefaultVar = (USequenceVariable*)(Op->VariableLinks(VarLinkIdx).ExpectedType->GetDefaultObject());
					SeqEditor->OpExposeVarLinkMap.Set(MapId,FExposeVarLinkInfo(VarLinkIdx));
					ExposeMenu->Append(IDM_HAIM_EXPOSE_VARIABLE_START+MapId,*FString::Printf(TEXT("%s - %s *"),*Op->VariableLinks(VarLinkIdx).LinkDesc,*DefaultVar->ObjName),TEXT(""));
					MapId++;
				}
				Append(-1,TEXT("Expose Variable"),ExposeMenu,TEXT(""));
			}

			// check for output links to expose
			TArray<INT> OutputIndices;
			for (INT Idx = 0; Idx < Op->OutputLinks.Num(); Idx++)
			{
				if (Op->OutputLinks(Idx).bHidden)
				{
					OutputIndices.AddItem(Idx);
				}
			}
			if (OutputIndices.Num() > 0)
			{
				bAppendedMenu = TRUE;
				if ( bNeedsSeparator )
				{
					bNeedsSeparator = FALSE;
					AppendSeparator();
				}
				wxMenu *ExposeMenu = new wxMenu();
				for (INT Idx = 0; Idx < OutputIndices.Num(); Idx++)
				{
					ExposeMenu->Append(IDM_HAIM_EXPOSE_OUTPUT_START+OutputIndices(Idx),*(Op->OutputLinks(OutputIndices(Idx)).LinkDesc));
				}
				Append(-1,TEXT("Expose Output"),ExposeMenu,TEXT(""));
			}
			if (bAppendedMenu)
			{
				AppendSeparator();
			}
		}
	}

	Append(IDM_HAIM_BREAK_ALL_OP_LINKS,TEXT("Break All Links To Object(s)"),TEXT(""));

	AppendSeparator();

	// add options to hide unused connectors or show all connectors
	Append(IDM_HAIM_HIDE_CONNECTORS,TEXT("Hide Unused Connectors"),TEXT(""));
	Append(IDM_HAIM_SHOW_CONNECTORS,TEXT("Show All Connectors"),TEXT(""));

	AppendSeparator();

	// add option to create a new sequence
	Append(IDM_HAIM_CREATE_SEQUENCE,TEXT("Create New Sequence"),TEXT(""));
	if (SeqEditor->SelectedSeqObjs.Num() == 1 &&
		Cast<USequence>(SeqEditor->SelectedSeqObjs(0)) != NULL)
	{
		// and the option to rename
		Append(IDM_HAIM_RENAMESEQ,TEXT("Rename Selected Sequence"),TEXT(""));
		// if we have a sequence selected, add the option to export
		Append(IDM_HAIM_EXPORT_SEQUENCE,TEXT("Export Sequence To Package"),TEXT(""));
	}
	// PORT3240: retail has no apply-comment-style / comment-to-front / comment-to-back entries (no UKismetBindings presets in the AI editor).
}

WxMBHuxleyAIEditorObjectOptions::~WxMBHuxleyAIEditorObjectOptions()
{
}

/*-----------------------------------------------------------------------------
	WxMBHuxleyAIEDitorConnectorOptions (retail 0x11102150).
-----------------------------------------------------------------------------*/

WxMBHuxleyAIEDitorConnectorOptions::WxMBHuxleyAIEDitorConnectorOptions(WxHuxleyAIEditor* SeqEditor)
{
	USequenceOp* ConnSeqOp = SeqEditor->ConnSeqOp;
	INT ConnIndex = SeqEditor->ConnIndex;
	INT ConnType = SeqEditor->ConnType;
	INT ConnCount = 0;

	// Add menu option for breaking links. Only input and variable links actually store pointers.
	if( ConnType == LOC_OUTPUT )
	{
		Append( IDM_HAIM_BREAK_LINK_ALL, TEXT("Break All Links"), TEXT("") );
		BreakLinkMenu = new wxMenu();
		Append(IDM_HAIM_BREAK_LINK_MENU,TEXT("Break Link To"),BreakLinkMenu,TEXT(""));
		// add individual links
		for (INT idx = 0; idx < ConnSeqOp->OutputLinks(ConnIndex).Links.Num(); idx++)
		{
			FSeqOpOutputInputLink &link = ConnSeqOp->OutputLinks(ConnIndex).Links(idx);
			if (link.LinkedOp != NULL)
			{
				FString ObjName = link.LinkedOp->ObjName;
				FString OpName  = link.LinkedOp->GetName();
				// If object has a comment use that instead
				if( link.LinkedOp->ObjComment.Len() )
				{
					ObjName = *link.LinkedOp->ObjComment;
				}
				// If input link has a description, use it
				if( link.LinkedOp->InputLinks(link.InputLinkIdx).LinkDesc.Len() )
				{
					OpName = *link.LinkedOp->InputLinks(link.InputLinkIdx).LinkDesc;
				}

				BreakLinkMenu->Append(IDM_HAIM_BREAK_LINK_START+idx,*FString::Printf(TEXT("%s (%s)"), *ObjName, *OpName),TEXT(""));

				ConnCount++;
			}
		}

		// If the operation is a switch class, give options for removing a switch node
		USeqCond_SwitchBase* Switch = Cast<USeqCond_SwitchBase>(ConnSeqOp);
		if( Switch )
		{
			Append( IDM_HAIM_SWITCH_REMOVE, TEXT("Remove Switch"), TEXT("") );
		}

		// Connection copy/paste
		AppendSeparator();
		Append( IDM_HAIM_COPY_CONNECTIONS, TEXT("Copy Connections"), TEXT("") );
		if( ConnCount )
		{
			Append( IDM_HAIM_CUT_CONNECTIONS,  TEXT("Cut Connections"),  TEXT("") );
		}
		if( SeqEditor->CopyConnInfo.Num() )
		{
			Append( IDM_HAIM_PASTE_CONNECTIONS, TEXT("Paste Connections"), TEXT("") );
		}
		AppendSeparator();

		FString Toggle = TEXT("Toggle Link");
		if( ConnSeqOp->OutputLinks(ConnIndex).bDisabled )
		{
			Toggle += *FString::Printf( TEXT("  (%s)"), TEXT("Enable") );
		}
		else
		{
			Toggle += *FString::Printf( TEXT("  (%s)"), TEXT("Disable") );
		}
		Append( IDM_HAIM_TOGGLE_DISABLE_LINK, *Toggle, TEXT("") );

		// PORT3240: retail has no "Toggle Link PIE" entry.
		AppendSeparator();
		Append( IDM_HAIM_REMOVE_OUTPUT, TEXT("Hide Output"), TEXT("") );
		Append( IDM_HAIM_SET_OUTPUT_DELAY, TEXT("Set Activate Delay"), TEXT("") );
	}
	else if (ConnType == LOC_INPUT)
	{
		// figure out if there is a link to this connection
		TArray<USequenceOp*> outputOps;
		TArray<INT> outputIndices;
		UBOOL bAddedMenu = FALSE;
		// retail calls the AI editor's own copy of FindOutputLinkTo (0x110EDA50), identical to Kismet's
		if (WxKismet::FindOutputLinkTo(SeqEditor->Sequence,ConnSeqOp,ConnIndex,outputOps,outputIndices))
		{
			Append(IDM_HAIM_BREAK_LINK_ALL,TEXT("Break All Links"),TEXT(""));
			BreakLinkMenu = new wxMenu();
			Append(IDM_HAIM_BREAK_LINK_MENU,TEXT("Break Link To"),BreakLinkMenu,TEXT(""));
			for (INT idx = 0; idx < outputOps.Num(); idx++)
			{
				FString ObjName = *outputOps(idx)->ObjName;
				FString OpName  =  outputOps(idx)->GetName();
				// If object has a comment use that instead
				if( outputOps(idx)->ObjComment.Len() )
				{
					ObjName = *outputOps(idx)->ObjComment;
				}
				// If object link has a description, use it
				if( outputOps(idx)->OutputLinks(outputIndices(idx)).LinkDesc.Len() )
				{
					OpName = *outputOps(idx)->OutputLinks(outputIndices(idx)).LinkDesc;
				}

				BreakLinkMenu->Append(IDM_HAIM_BREAK_LINK_START+idx,*FString::Printf(TEXT("%s (%s)"), *ObjName, *OpName),TEXT(""));

				ConnCount++;
			}

			AppendSeparator();
			FString Toggle = TEXT("Toggle Link");
			if( ConnSeqOp->InputLinks(ConnIndex).bDisabled )
			{
				Toggle += *FString::Printf( TEXT("  (%s)"), TEXT("Enable") );
			}
			else
			{
				Toggle += *FString::Printf( TEXT("  (%s)"), TEXT("Disable") );
			}
			Append( IDM_HAIM_TOGGLE_DISABLE_LINK, *Toggle, TEXT("") );

			// PORT3240: retail has neither the "Toggle Link PIE" nor the input "Set Activate Delay" entry.
			bAddedMenu = TRUE;
		}

		// Connection copy/paste
		if( bAddedMenu )
		{
			AppendSeparator();
		}
		Append( IDM_HAIM_COPY_CONNECTIONS, TEXT("Copy Connections"), TEXT("") );
		if( ConnCount )
		{
			Append( IDM_HAIM_CUT_CONNECTIONS,  TEXT("Cut Connections"),  TEXT("") );
		}
		if( SeqEditor->CopyConnInfo.Num() )
		{
			Append( IDM_HAIM_PASTE_CONNECTIONS, TEXT("Paste Connections"), TEXT("") );
		}
	}
	else if( ConnType == LOC_VARIABLE )
	{
		if( ConnSeqOp->VariableLinks(ConnIndex).LinkedVariables.Num() > 0 )
		{
			Append( IDM_HAIM_BREAK_LINK_ALL, TEXT("Break All Links"), TEXT("") );
			BreakLinkMenu = new wxMenu();
			Append(IDM_HAIM_BREAK_LINK_MENU,TEXT("Break Link To"),BreakLinkMenu,TEXT(""));
			// add the individual variable links
			for (INT idx = 0; idx < ConnSeqOp->VariableLinks(ConnIndex).LinkedVariables.Num(); idx++)
			{
				USequenceVariable *var = ConnSeqOp->VariableLinks(ConnIndex).LinkedVariables(idx);

				FString ObjName =  var->GetName();
				FString OpName  = var->GetValueStr();
				// If variable has a name, use it instead of string value
				if( var->VarName != NAME_None )
				{
					ObjName = var->VarName.ToString();
				}
				// If object has a comment use that instead
				else if( var->ObjComment.Len() )
				{
					ObjName = *var->ObjComment;
				}
				BreakLinkMenu->Append(IDM_HAIM_BREAK_LINK_START+idx,*FString::Printf(TEXT("%s (%s)"), *ObjName, *OpName),TEXT(""));

				ConnCount++;
			}
		}
		FSeqVarLink &varLink = ConnSeqOp->VariableLinks(ConnIndex);
		// Do nothing if ExpectedType is NULL!
		if(varLink.ExpectedType != NULL)
		{
			Append(IDM_HAIM_CREATE_LINKED_VARIABLE, *FString::Printf(TEXT("Create New %s Variable"),*((USequenceVariable*)varLink.ExpectedType->GetDefaultObject())->ObjName), TEXT(""));

			// PORT3240: retail tests ExpectedType == USeqVar_Object (exact class) where Kismet uses SupportsVariableType.
			// If this expects an object variable - offer option of creating a SeqVar_Object for each selected Actor and connecting it.
			if( varLink.ExpectedType == USeqVar_Object::StaticClass() )
			{
				SeqEditor->BuildSelectedActorLists();

				if(SeqEditor->NewObjActors.Num() > 0)
				{
					FString NewObjVarString;
					FString FirstObjName = SeqEditor->NewObjActors(0)->GetName();
					if( SeqEditor->NewObjActors.Num() > 1 )
					{
						NewObjVarString = FString::Printf( TEXT("New Object Vars Using %s,..."), *FirstObjName );
					}
					else
					{
						NewObjVarString = FString::Printf( TEXT("New Object Var Using %s"), *FirstObjName );
					}

					Append( IDM_HAIM_NEW_VARIABLE_OBJ_CONTEXT, *NewObjVarString, TEXT("") );
					SeqEditor->bAttachVarsToConnector = TRUE;
				}
			}

			Append(IDM_HAIM_REMOVE_VARIABLE,TEXT("Remove variable connector"),TEXT(""));
		}

		AppendSeparator();
		Append( IDM_HAIM_COPY_CONNECTIONS, TEXT("Copy Connections"), TEXT("") );
		if( ConnCount )
		{
			Append( IDM_HAIM_CUT_CONNECTIONS,  TEXT("Cut Connections"),  TEXT("") );
		}
		if( SeqEditor->CopyConnInfo.Num() &&
			SeqEditor->CopyConnType == LOC_VARIABLE )
		{
			Append( IDM_HAIM_PASTE_CONNECTIONS, TEXT("Paste Connections"), TEXT("") );
		}
	}
	else if (ConnType == LOC_EVENT)
	{
		if( ConnSeqOp->EventLinks(ConnIndex).LinkedEvents.Num() > 0 )
		{
			Append(IDM_HAIM_BREAK_LINK_ALL, TEXT("Break Event Links"),TEXT(""));
			ConnCount = ConnSeqOp->EventLinks(ConnIndex).LinkedEvents.Num();
		}

		AppendSeparator();
		Append( IDM_HAIM_COPY_CONNECTIONS, TEXT("Copy Connections"), TEXT("") );
		if( ConnCount )
		{
			Append( IDM_HAIM_CUT_CONNECTIONS,  TEXT("Cut Connections"),  TEXT("") );
		}
		if( SeqEditor->CopyConnInfo.Num() &&
			SeqEditor->CopyConnType == LOC_EVENT )
		{
			Append( IDM_HAIM_PASTE_CONNECTIONS, TEXT("Paste Connections"), TEXT("") );
		}
	}
}

WxMBHuxleyAIEDitorConnectorOptions::~WxMBHuxleyAIEDitorConnectorOptions()
{
}

/*-----------------------------------------------------------------------------
	WxHuxleyAIEditor: popup menu entry points (retail 0x110E9120, 0x110E91A0, 0x110E9220).
-----------------------------------------------------------------------------*/

void WxHuxleyAIEditor::OpenNewObjectMenu()
{
	WxMBHuxleyAIEditorNewObject menu( this );
	FTrackPopupMenu tpm( this, &menu );
	tpm.Show();
}

void WxHuxleyAIEditor::OpenObjectOptionsMenu()
{
	WxMBHuxleyAIEditorObjectOptions menu( this );
	FTrackPopupMenu tpm( this, &menu );
	tpm.Show();
}

void WxHuxleyAIEditor::OpenConnectorOptionsMenu()
{
	WxMBHuxleyAIEDitorConnectorOptions menu( this );
	FTrackPopupMenu tpm( this, &menu );
	tpm.Show();
}

/*-----------------------------------------------------------------------------
	Quest proxy additions to the Kismet menus (retail 0x11A84E70 and 0x11A85440, the Kismet subclass of HuxleyEd).
-----------------------------------------------------------------------------*/

/** retail 0x11A84C90: the object as HuxleyQuestSequenceProxy, or NULL. */
static UBOOL HuxAIIsQuestProxy( UObject* Obj )
{
	UClass* ProxyClass = Port3240_SC_HuxleyQuestSequenceProxy();
	return Obj != NULL && ProxyClass != NULL && Obj->IsA(ProxyClass);
}

WxHuxleyMBKismetObjectOptions::WxHuxleyMBKismetObjectOptions(WxKismet* SeqEditor)
	: WxMBKismetObjectOptions(SeqEditor)
{
	if( SeqEditor->SelectedSeqObjs.Num() == 1 && HuxAIIsQuestProxy(SeqEditor->SelectedSeqObjs(0)) )
	{
		AppendSeparator();
		Append( IDM_HAIM_QUEST_UPDATE_CONNECTORS, TEXT("Update Quest Proxy Connectors"), TEXT("") );
	}
}

WxHuxleyKismetNewObject::WxHuxleyKismetNewObject(WxKismet* SeqEditor)
	: WxMBKismetNewObject(SeqEditor)
{
	// the base constructor has just refreshed NewObjActors / NewEventClasses
	if( SeqEditor->NewEventClasses.Num() > 0 )
	{
		FString FirstObjName = SeqEditor->NewObjActors(0)->GetName();
		AppendSeparator();
		FString NewProxyVarString;
		if( SeqEditor->NewObjActors.Num() <= 1 )
		{
			NewProxyVarString = FString::Printf( TEXT("New AIProxy Var Using %s..."), *FirstObjName );
		}
		else
		{
			NewProxyVarString = FString::Printf( TEXT("New AIProxy Vars Using %s..."), *FirstObjName );
		}
		Append( IDM_HAIM_QUEST_NEW_AIPROXY_VAR, *NewProxyVarString, TEXT("") );
	}

	// a quest proxy can be made for the selected sequence when it contains quest events
	USequence* SelectedSeq = Cast<USequence>(GEditor->GetSelectedObjects()->GetTop(USequence::StaticClass()));
	UClass* QuestEventClass = Port3240_SC_HuxleySeqEvent_QuestEvent();
	if( SelectedSeq != NULL && QuestEventClass != NULL )
	{
		TArray<USequenceObject*> QuestEvents;
		SelectedSeq->FindSeqObjectsByClass( QuestEventClass, QuestEvents, TRUE );
		if( QuestEvents.Num() > 0 )
		{
			Append( IDM_HAIM_QUEST_NEW_QUESTPROXY, *FString::Printf( TEXT("New Quest Proxy for %s"), *SelectedSeq->GetName() ), TEXT("") );
		}
	}
}

/*-----------------------------------------------------------------------------
	WxHuxleyAIEditorSearch (constructor 0x11100980, OnClose 0x11101510).
-----------------------------------------------------------------------------*/

static const INT HuxAIControlBorder = 5;

BEGIN_EVENT_TABLE( WxHuxleyAIEditorSearch, wxFrame )
	EVT_CLOSE( WxHuxleyAIEditorSearch::OnClose )
END_EVENT_TABLE()

WxHuxleyAIEditorSearch::WxHuxleyAIEditorSearch(WxHuxleyAIEditor* InEditor, wxWindowID InID)
	:	wxFrame( InEditor, InID, TEXT("AI Editor Search"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_FRAME_STYLE | wxFRAME_FLOAT_ON_PARENT | wxFRAME_NO_TASKBAR )	// retail style 541072970 == 0x20401E4A
	,	AIEditor( InEditor )
{
	SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_3DFACE));

	wxBoxSizer* TopSizerV = new wxBoxSizer( wxVERTICAL );
	SetSizer(TopSizerV);
	SetAutoLayout(true);

	// Result list box
	wxStaticText* ResultCaption = new wxStaticText( this, -1, TEXT("Results"), wxDefaultPosition, wxDefaultSize, 0 );
	TopSizerV->Add(ResultCaption, 0, wxALL, HuxAIControlBorder);

	ResultList = new wxListBox( this, IDM_HAIM_SEARCHRESULT, wxDefaultPosition, wxDefaultSize, 0, NULL, wxLB_SINGLE );
	TopSizerV->Add( ResultList, 1, wxGROW | wxALL, HuxAIControlBorder );

	wxFlexGridSizer* GridSizer = new wxFlexGridSizer( 2, 2, 0, 0 );
	GridSizer->AddGrowableCol(1);
	TopSizerV->Add( GridSizer, 0, wxGROW | wxALL, HuxAIControlBorder );

	// Name/Comment search entry
	wxStaticText* NameCaption = new wxStaticText( this, -1, TEXT("Search"), wxDefaultPosition, wxDefaultSize, 0 );
	GridSizer->Add(NameCaption, 0, wxALL, HuxAIControlBorder);

	NameEntry = new wxTextCtrl(this, IDM_HAIM_SEARCHENTRY, TEXT(""), wxDefaultPosition, wxDefaultSize, 0 );
	GridSizer->Add(NameEntry, 1, wxGROW | wxALL, HuxAIControlBorder);

	// Search type
	wxStaticText* SearchTypeCaption = new wxStaticText( this, -1, TEXT("Search Type"), wxDefaultPosition, wxDefaultSize, 0 );
	GridSizer->Add(SearchTypeCaption, 0, wxALL, HuxAIControlBorder);

	SearchTypeCombo = new WxComboBox(this, -1, TEXT(""), wxDefaultPosition, wxDefaultSize, 0, NULL, wxCB_READONLY);
	GridSizer->Add(SearchTypeCombo, 1, wxGROW | wxALL, HuxAIControlBorder);

	SearchTypeCombo->Append( TEXT("Comments/Names") );
	SearchTypeCombo->Append( TEXT("Referenced Object Name") );
	SearchTypeCombo->Append( TEXT("Named Variable") );
	SearchTypeCombo->Append( TEXT("Named Variable Use") );
	SearchTypeCombo->SetSelection( 0 );

	// Search button
	SearchButton = new wxButton( this, IDM_HAIM_DOSEARCH, TEXT("Search"), wxDefaultPosition, wxDefaultSize, 0 );
	TopSizerV->Add(SearchButton, 0, wxCENTER | wxALL, HuxAIControlBorder);

	FWindowUtil::LoadPosSize( TEXT("AI Editor Search"), this, 100, 100, 500, 300 );
}

/** Clears the results list. */
void WxHuxleyAIEditorSearch::ClearResultsList()
{
	ResultList->Clear();
}

/** Appends a result (display string and its sequence object). */
void WxHuxleyAIEditorSearch::AppendResult(const TCHAR* ResultString, USequenceObject* SequenceObject)
{
	ResultList->Append( ResultString, SequenceObject );
}

UBOOL WxHuxleyAIEditorSearch::SetResultListSelection(INT Index)
{
	UBOOL bResult = FALSE;
	if ( Index >= 0 && Index <= static_cast<INT>(ResultList->GetCount()) )
	{
		ResultList->SetSelection( Index, TRUE );
		bResult = TRUE;
	}
	return bResult;
}

/** @return the selected search result, or NULL if none is selected. */
USequenceObject* WxHuxleyAIEditorSearch::GetSelectedResult() const
{
	USequenceObject* SeqObj	= NULL;
	const INT SelIndex		= ResultList->GetSelection();
	if ( SelIndex != -1 )
	{
		SeqObj = (USequenceObject*)ResultList->GetClientData(SelIndex);
		check( SeqObj );
	}

	return SeqObj;
}

INT WxHuxleyAIEditorSearch::GetNumResults() const
{
	return ResultList->GetCount();
}

FString WxHuxleyAIEditorSearch::GetSearchString() const
{
	return (const TCHAR*)NameEntry->GetValue();
}

void WxHuxleyAIEditorSearch::SetSearchString(const TCHAR* SearchString)
{
	NameEntry->SetValue( SearchString );
}

INT WxHuxleyAIEditorSearch::GetSearchType() const
{
	return SearchTypeCombo->GetSelection();
}

void WxHuxleyAIEditorSearch::SetSearchType(INT SearchType)
{
	SearchTypeCombo->SetSelection( SearchType );
}

void WxHuxleyAIEditorSearch::OnClose(wxCloseEvent& In)
{
	// retail saves the position under "Editor Search" (not "AI Editor Search" as it loads it)
	FWindowUtil::SavePosSize( TEXT("Editor Search"), this );

	check(AIEditor->SearchWindow == this);
	AIEditor->SearchWindow = NULL;

	// retail un-toggles the old Kismet tool id 11032 (the AI editor toolbar tool is IDM_HAI_OPENSEARCH)
	AIEditor->ToolBar->ToggleTool(IDM_HAIM_OPENSEARCH, false);

	this->Destroy();
}

/*-----------------------------------------------------------------------------
	WxHuxleyAIEditorUpdate (constructor 0x11105C60).
-----------------------------------------------------------------------------*/

BEGIN_EVENT_TABLE( WxHuxleyAIEditorUpdate, wxFrame )
	EVT_CLOSE( WxHuxleyAIEditorUpdate::OnClose )
	EVT_LISTBOX( IDM_HAIM_UPDATERESULT, WxHuxleyAIEditorUpdate::OnUpdateListChanged )
	EVT_BUTTON( IDM_HAIM_DOUPDATE, WxHuxleyAIEditorUpdate::OnContextUpdate )
	EVT_BUTTON( IDM_HAIM_DOUPDATEALL, WxHuxleyAIEditorUpdate::OnContextUpdateAll )
END_EVENT_TABLE()

WxHuxleyAIEditorUpdate::WxHuxleyAIEditorUpdate(WxHuxleyAIEditor* InEditor, wxWindowID InID)
	: wxFrame( InEditor, InID, TEXT("AI Editor Update"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_FRAME_STYLE | wxFRAME_FLOAT_ON_PARENT | wxFRAME_NO_TASKBAR )	// retail style 541072970
{
	AIEditor = InEditor;

	SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_3DFACE));

	wxBoxSizer* TopSizerV = new wxBoxSizer( wxVERTICAL );
	this->SetSizer(TopSizerV);
	this->SetAutoLayout(true);

	// Result list box
	wxStaticText* ResultCaption = new wxStaticText( this, -1, TEXT("Update List"), wxDefaultPosition, wxDefaultSize, 0 );
	TopSizerV->Add(ResultCaption, 0, wxALL, HuxAIControlBorder);

	UpdateList = new wxListBox( this, IDM_HAIM_UPDATERESULT, wxDefaultPosition, wxDefaultSize, 0, NULL, wxLB_SINGLE );
	TopSizerV->Add( UpdateList, 1, wxGROW | wxALL, HuxAIControlBorder );

	wxFlexGridSizer* GridSizer = new wxFlexGridSizer( 2, 2, 0, 0 );
	GridSizer->AddGrowableCol(1);
	TopSizerV->Add( GridSizer, 0, wxGROW | wxALL, HuxAIControlBorder );

	wxBoxSizer *ButtonSizerV = new wxBoxSizer( wxHORIZONTAL );
	TopSizerV->Add( ButtonSizerV, 0, wxCENTER | wxGROW | wxALL, HuxAIControlBorder );

	UpdateButton = new wxButton( this, IDM_HAIM_DOUPDATE, TEXT("Update"), wxDefaultPosition, wxDefaultSize, 0 );
	ButtonSizerV->Add(UpdateButton, 0, wxALL, HuxAIControlBorder);

	UpdateAllButton = new wxButton( this, IDM_HAIM_DOUPDATEALL, TEXT("Update All"), wxDefaultPosition, wxDefaultSize, 0 );
	ButtonSizerV->Add(UpdateAllButton, 0, wxALIGN_RIGHT | wxALL, HuxAIControlBorder);

	FWindowUtil::LoadPosSize( TEXT("AI Editor Update"), this, 100, 100, 500, 300 );

	BuildUpdateList();
}

WxHuxleyAIEditorUpdate::~WxHuxleyAIEditorUpdate()
{
}

/** retail 0x111036E0: lists every sequence object (of the root sequence and its sub sequences) whose class version differs from its instance version. */
void WxHuxleyAIEditorUpdate::BuildUpdateList()
{
	if (AIEditor != NULL && UpdateList != NULL)
	{
		UpdateList->Clear();
		TArray<USequence*> Seqs;
		Seqs.AddItem( AIEditor->GetRootSequence() );

		for (INT SeqIdx = 0; SeqIdx < Seqs.Num(); SeqIdx++)
		{
			for (INT Idx = 0; Idx < Seqs(SeqIdx)->SequenceObjects.Num(); Idx++)
			{
				USequenceObject *Obj = Seqs(SeqIdx)->SequenceObjects(Idx);
				if (Obj != NULL)
				{
					if (Obj->IsA(USequence::StaticClass()))
					{
						Seqs.AddItem((USequence*)Obj);
					}
					else if (Obj->ObjClassVersion != Obj->ObjInstanceVersion)
					{
						UpdateList->Append(*Obj->GetSeqObjFullName(),Obj);
					}
				}
			}
		}
	}
}

/** retail 0x110FED30: centers the editor on the selected object. */
void WxHuxleyAIEditorUpdate::OnUpdateListChanged(wxCommandEvent &In)
{
	if (AIEditor != NULL)
	{
		INT SelIdx = UpdateList->GetSelection();
		if (SelIdx != -1)
		{
			USequenceObject* SeqObj = (USequenceObject*)UpdateList->GetClientData(SelIdx);
			AIEditor->CenterViewOnSeqObj(SeqObj);
		}
	}
}

/** retail 0x11106290: updates the selected object (no undo transaction in retail). */
void WxHuxleyAIEditorUpdate::OnContextUpdate(wxCommandEvent &In)
{
	if (AIEditor != NULL && UpdateList != NULL)
	{
		INT SelIdx = UpdateList->GetSelection();
		if (SelIdx != -1)
		{
			USequenceObject* SeqObj = (USequenceObject*)UpdateList->GetClientData(SelIdx);
			SeqObj->UpdateObject();
		}
	}
	BuildUpdateList();
}

/** retail 0x111062F0: updates every outdated object (no undo transaction in retail). */
void WxHuxleyAIEditorUpdate::OnContextUpdateAll(wxCommandEvent &In)
{
	if (AIEditor != NULL && UpdateList != NULL)
	{
		UpdateList->Clear();
		TArray<USequence*> Seqs;
		Seqs.AddItem( AIEditor->GetRootSequence() );
		for (INT SeqIdx = 0; SeqIdx < Seqs.Num(); SeqIdx++)
		{
			for (INT Idx = 0; Idx < Seqs(SeqIdx)->SequenceObjects.Num(); Idx++)
			{
				USequenceObject *Obj = Seqs(SeqIdx)->SequenceObjects(Idx);
				if (Obj != NULL)
				{
					if (Obj->IsA(USequence::StaticClass()))
					{
						Seqs.AddItem((USequence*)Obj);
					}
					else if (Obj->ObjClassVersion != Obj->ObjInstanceVersion)
					{
						Obj->UpdateObject();
					}
				}
			}
		}
	}
	BuildUpdateList();
}

/** retail 0x11101610 */
void WxHuxleyAIEditorUpdate::OnClose(wxCloseEvent& In)
{
	FWindowUtil::SavePosSize( TEXT("AIEditorUpdate"), this );

	this->Destroy();
}

/* ==========================================================================================================
	WxAIEditorSequenceTreeCtrl (vtable 0x11F2BA64, constructor 0x11106F70)
========================================================================================================== */
IMPLEMENT_DYNAMIC_CLASS(WxAIEditorSequenceTreeCtrl,WxTreeCtrl)

/** FSerializableObject interface (retail 0x11106490 -> 0x111039A0) */
void WxAIEditorSequenceTreeCtrl::Serialize( FArchive& Ar )
{
	Ar << TreeMap;
}

WxAIEditorSequenceTreeCtrl::WxAIEditorSequenceTreeCtrl()
: AIEditor(NULL)
{
}

WxAIEditorSequenceTreeCtrl::~WxAIEditorSequenceTreeCtrl()
{
}

/** retail 0x110FEDB0 */
void WxAIEditorSequenceTreeCtrl::Create( wxWindow* InParent, wxWindowID InID, WxHuxleyAIEditor* InEditor, LONG InStyle)
{
	AIEditor = InEditor;
	// retail passes wxTR_HAS_BUTTONS (1) regardless of InStyle
	const UBOOL bSuccess = WxTreeCtrl::Create(InParent,InID,NULL, wxTR_HAS_BUTTONS);
	check( bSuccess );
}

/**
 * Repopulates the tree with the root sequence of every ULevel object (retail 0x111064B0). Unlike Kismet's version this
 * does not use GWorld: it iterates all levels in memory, skipping those of the play-in-editor world, and the item
 * title has no object count.
 */
void WxAIEditorSequenceTreeCtrl::RefreshTree()
{
	DeleteAllItems();
	TreeMap.Empty();

	wxTreeItemId RootId = AddRoot( TEXT("Sequences"), 0, 0, NULL );

	for( TObjectIterator<ULevel> It; It; ++It )
	{
		ULevel* Level = *It;

		// PORT3240: the retail code skips levels contained in the Levels array of the object at GEditor+1292 (the PIE world, whose
		// objects the tree item data wrapper refuses to hold).
		if( GEditor->PlayWorld != NULL && GEditor->PlayWorld->Levels.ContainsItem(Level) )
		{
			continue;
		}

		if( Level->GameSequences.Num() > 0 )
		{
			USequence* RootSeq = Level->GameSequences(0);
			check(RootSeq);

			const FString SeqTitle = FString::Printf(TEXT("%s - %s"), *RootSeq->GetOutermost()->GetName(), *RootSeq->ObjName);
			const wxTreeItemId RootSeqId = AppendItem( RootId, *SeqTitle, 0, 0, new WxTreeObjectWrapper(RootSeq) );
			TreeMap.Set( RootSeq, RootSeqId );

			AddChildren(RootSeq, RootSeqId);
		}
	}

	Expand(RootId);
}

/** Deletes all tree items from the list and clears the Sequence-ItemId map (retail 0x111038F0). */
void WxAIEditorSequenceTreeCtrl::ClearTree()
{
	TreeMap.Empty();
	DeleteAllItems();
}

/** Recursively adds all subsequences of the specified sequence to the tree control (retail 0x111067D0). */
void WxAIEditorSequenceTreeCtrl::AddChildren( USequence* RootSeq, wxTreeItemId ParentId )
{
	check(RootSeq);

	// Find all sequences. The function will always return parents before children in the array.
	TArray<USequenceObject*> SeqObjs;
	RootSeq->FindSeqObjectsByClass( USequence::StaticClass(), SeqObjs, FALSE );

	for(INT i=0; i<SeqObjs.Num(); i++)
	{
		USequence* Seq = CastChecked<USequence>( SeqObjs(i) );

		// Only the root sequence should have an Outer that is not another Sequence (in the root case its the level).
		USequence* ParentSeq = CastChecked<USequence>( Seq->GetOuter() );
		wxTreeItemId* SeqParentId = TreeMap.Find(ParentSeq);

		// make sure that this sequence's Outer has the same ID that was passed in.
		check( *SeqParentId == ParentId );

		// retail title is just the sequence name
		wxTreeItemId NodeId = AppendItem( ParentId, *Seq->GetName(), 0, 0, new WxTreeObjectWrapper(Seq) );
		TreeMap.Set( Seq, NodeId );

		AddChildren( Seq, NodeId );
		SortChildren( ParentId );
	}
}

/** De/selects the tree item corresponding to the specified object (retail 0x11101680). */
void WxAIEditorSequenceTreeCtrl::SelectObject( USequenceObject* SeqObj, UBOOL bSelect/*=TRUE*/ )
{
	wxTreeItemId* TreeItemId = TreeMap.Find( SeqObj );
	if ( TreeItemId != NULL )
	{
		SelectItem( *TreeItemId, bSelect == TRUE );
		if ( bSelect )
		{
			EnsureVisible( *TreeItemId );
		}
	}
}

#endif	// GAMENAME == HUXLEYGAME
