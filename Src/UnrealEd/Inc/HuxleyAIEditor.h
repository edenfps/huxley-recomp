/*=============================================================================
	HuxleyAIEditor.h: Huxley's "Huxley AI Editor" (exe source files HuxleyAIEditor.cpp, HuxleyAIEditorMenu.cpp and
	HuxleyEdMenu.cpp), reconstructed from the Huxley 3240 executable (HuxleyMMOGame.exe, base 0x10900000).
	Not part of the 2007 reference.

	The AI Editor is a copy of the 2007 Kismet editor (WxKismet) that Huxley's AI programmers forked: same base class
	(WxLinkedObjEd, retail constructor 0x114DAFF0), same Kismet sequence model, but with its own window, singleton map
	(one window per USequence), toolbar/status bar/tree/search/update windows, hard coded English strings and a few
	HuxleyGame specific behaviours (AI groups, parent sequence binding, AI proxies, quest proxies, key bindings from
	UHuxleyAIEditorBindings).

	Retail classes (RTTI names) and exe addresses of the vtables:
	  WxHuxleyAIEditor                     0x11F236D4 (648 bytes, constructor 0x110F2C90)
	  WxAIEditorToolBar                    0x11F2A594 (constructor 0x11100150, 528 bytes)
	  WxAIEditorStatusBar                  0x11F299F4 (constructor 0x110FEBB0, 348 bytes)
	  WxAIEditorSequenceTreeCtrl           0x11F2BA64
	  WxHuxleyAIEditorSearch               0x11F29E8C (constructor 0x11100980)
	  WxHuxleyAIEditorUpdate               0x11F2A20C (constructor 0x11101610)
	  WxMBHuxleyAIEditorNewObject          0x11F29CDC
	  WxMBHuxleyAIEditorObjectOptions      0x11F29D6C
	  WxMBHuxleyAIEDitorConnectorOptions   0x11F29DFC (sic, retail spelling)
	  WxMBGenericBrowserContext_HuxleyAIEditor 0x11F1E45C (constructor 0x110E82F0, one item "Huxley AI Editor", id 12514)
	  UGenericBrowserType_HuxleyAIEditor   0x11F1E5AC (Init 0x110E8780, ShowObjectEditor 0x110E8540)
	  WxHuxEditorFrame                     0x11F1E0CC (708 bytes, constructor 0x110E8600, WxEditorFrame + empty event table)
	  WxHuxMainContextMenu                 0x11F1E51C (constructor 0x110E8890)
=============================================================================*/

#ifndef __HUXLEYAIEDITOR_H__
#define __HUXLEYAIEDITOR_H__

#if GAMENAME == HUXLEYGAME

#include "UnrealEd.h"
#include "UnLinkedObjEditor.h"
#include "Kismet.h"			// FCopyConnInfo, FExposeVarLinkInfo (identical in the AI editor)

class WxHuxleyAIEditor;
class USequence;
class USequenceObject;
class USequenceOp;
class USequenceVariable;
class USequenceEvent;
class USeqAct_Interp;

/*-----------------------------------------------------------------------------
	Retail menu / event IDs of the AI editor (numeric values read from the retail event table built by the static
	initialiser at 0x11C76750; they differ from our ResourceIDs.h IDM_KISMET_* values, so the AI editor uses its own).
	Names follow the Kismet counterpart. Ranges are inclusive [START, END].
-----------------------------------------------------------------------------*/
enum EHuxleyAIEditorIDs
{
	IDM_HAI_NEW_SEQUENCE_OBJECT_START		= 8378,		// retail 0x110EF6A0 (OnContextNewScriptingObject)
	IDM_HAI_NEW_SEQUENCE_OBJECT_END			= 9378,
	IDM_HAI_NEW_SEQUENCE_EVENT_START		= 10387,	// retail 0x110EFDA0 (OnContextNewScriptingEventContext)
	IDM_HAI_NEW_SEQUENCE_EVENT_END			= 10487,
	IDM_HAI_BREAK_LINK_START				= 10596,	// retail 0x110F01D0 (OnContextBreakLink)
	IDM_HAI_BREAK_LINK_END					= 10696,
	IDM_HAI_EXPOSE_VARIABLE_START			= 10714,	// retail 0x110ECE70 (OnContextExposeVariable)
	IDM_HAI_EXPOSE_VARIABLE_END				= 10814,
	IDM_HAI_EXPOSE_OUTPUT_START				= 10816,	// retail 0x110EB0E0 (OnContextExposeOutput)
	IDM_HAI_EXPOSE_OUTPUT_END				= 10916,
	IDM_HAI_NEW_SEQUENCE_ACTION_START		= 28194,	// retail 0x110EC9D0 (new object from SeqObjClasses, action/variable menus)
	IDM_HAI_NEW_SEQUENCE_ACTION_END			= 29194,
	IDM_HAI_NEW_SEQUENCE_EVENTCLASS_START	= 30196,	// retail 0x110EC860 (new object from SeqObjClasses, event menu)
	IDM_HAI_NEW_SEQUENCE_EVENTCLASS_END		= 31196,

	IDM_HAI_REMOVE_OUTPUT					= 27134,	// 0x110EB140
	IDM_HAI_SET_OUTPUT_DELAY				= 27135,	// 0x110EB180
	IDM_HAI_UPDATE_ACTION					= 27136,	// 0x110EAD20
	IDM_HAI_NEW_VARIABLE_OBJ_CONTEXT		= 27137,	// 0x110EF830
	IDM_HAI_CREATE_LINKED_VARIABLE			= 27138,	// 0x110EFB90
	IDM_HAI_CLEAR_VARIABLE					= 27139,	// 0x110EAC30
	IDM_HAI_BREAK_LINK_ALL					= 27140,	// 0x110F01D0
	IDM_HAI_TOGGLE_DISABLE_LINK				= 27141,	// 0x110EACC0
	IDM_HAI_CUT_CONNECTIONS					= 27142,	// 0x110EF0B0 (same handler as copy)
	IDM_HAI_COPY_CONNECTIONS				= 27143,	// 0x110EF0B0
	IDM_HAI_PASTE_CONNECTIONS				= 27144,	// 0x110EF470
	IDM_HAI_RENAMESEQ						= 27145,	// menu 0x110ECB40, tool 0x110F1460
	IDM_HAI_DELETE_OBJECT					= 27146,	// 0x110F31B0
	IDM_HAI_SELECT_EVENT_ACTORS				= 27147,	// 0x110EADC0
	IDM_HAI_FIRE_EVENT						= 27148,	// retail handler is an empty function
	IDM_HAI_OPEN_INTERPEDIT					= 27149,	// 0x110EAE90
	IDM_HAI_SWITCH_ADD						= 27150,	// 0x110F0510
	IDM_HAI_SWITCH_REMOVE					= 27151,	// 0x110F34C0 (see OnConextSwitchRemove)
	IDM_HAI_BUTTON_ZOOMTOFIT				= 27152,	// 0x110EBFD0
	IDM_HAI_BREAK_ALL_OP_LINKS				= 27153,	// 0x110F08E0
	IDM_HAI_HIDE_CONNECTORS					= 27154,	// 0x110F0F30
	IDM_HAI_SHOW_CONNECTORS					= 27155,	// 0x110EB0B0
	IDM_HAI_FIND_NAMEDVAR_USES				= 27156,	// 0x110F32E0
	IDM_HAI_FIND_NAMEDVAR					= 27157,	// 0x110F3380
	IDM_HAI_CREATE_SEQUENCE					= 27158,	// 0x110F3990
	IDM_HAI_EXPORT_SEQUENCE					= 27159,	// 0x110F3F70
	IDM_HAI_IMPORT_SEQUENCE					= 27160,	// 0x110F4660
	IDM_HAI_PASTE_HERE						= 27161,	// 0x110F0F70
	IDM_HAI_LINK_ACTOR_TO_EVT				= 27162,	// 0x110F0F80
	IDM_HAI_LINK_ACTOR_TO_OBJ				= 27163,	// 0x110F31D0
	IDM_HAI_SELECT_ASSIGNED					= 27164,	// 0x110EAAC0
	IDM_HAI_INSERT_ACTOR_TO_OBJLIST			= 27165,	// 0x110F1280
	IDM_HAI_REMOVE_ACTOR_FROM_OBJLIST		= 27166,	// 0x110F1280
	IDM_HAI_PARENTSEQ						= 27167,	// 0x110F1450
	IDM_HAI_BUTTON_HIDE_CONNECTORS			= 27168,	// 0x110F0F50
	IDM_HAI_BUTTON_SHOW_CONNECTORS			= 27169,	// 0x110EB0C0
	IDM_HAI_BUTTON_SHOW_CURVES				= 27170,	// 0x110E97D0
	IDM_HAI_OPENSEARCH						= 27171,	// 0x110E9800
	IDM_HAI_OPENUPDATE						= 27172,	// 0x110E98C0
	IDM_HAI_TREE							= 27173,	// tree control (0x110EF650 / 0x110E9710 / 0x110E9750)
	IDM_HAI_DOSEARCH						= 27174,	// 0x110F16E0
	IDM_HAI_SEARCHENTRY						= 27175,	// 0x110F16E0
	IDM_HAI_SEARCHRESULT					= 27176,	// 0x110F1C70
	IDM_HAI_REMOVE_VARIABLE					= 27177,	// 0x110F35C0
	IDM_HAI_OPENNEWWINDOW					= 27179		// 0x110E97A0
};

/*-----------------------------------------------------------------------------
	PORT3240 (agent C): IDs that the retail AI editor popup menus (HuxleyAIEditorMenu.cpp) and child windows put on
	their items. In the exe these are NOT the IDM_HAI_* values the event table binds: the object/connector menus and
	the search/update/tree controls still use the old Kismet enum (values = our ResourceIDs.h IDM_KISMET_* + 1), while
	the editor's event table (0x11C76750) and toolbar were moved to 27134..27179. So in retail only the ranges
	(new object 8378.., new event 10387.., break link 10596.., expose variable 10714.., expose output 10816.., new
	object 28194../30196..) reach a handler from a context menu; the single items below do not match any table entry
	(listed for fidelity: the lead decides whether to bind them as well, they are the Kismet names).
-----------------------------------------------------------------------------*/
enum EHuxleyAIEditorMenuIDs
{
	IDM_HAIM_TREE							= 8375,		// tree control id passed by CreateTreeControl (0x110E9500); the table binds 27173 (see above)
	IDM_HAIM_UPDATE_ACTION					= 9379,
	IDM_HAIM_NEW_VARIABLE_OBJ_CONTEXT		= 10384,
	IDM_HAIM_CREATE_LINKED_VARIABLE			= 10385,
	IDM_HAIM_CLEAR_VARIABLE					= 10386,
	IDM_HAIM_TOGGLE_DISABLE_LINK			= 10593,
	IDM_HAIM_BREAK_LINK_ALL					= 10595,
	IDM_HAIM_BREAK_LINK_START				= 10596,	// + link index (bound: IDM_HAI_BREAK_LINK_START..END)
	IDM_HAIM_LINK_ACTOR_TO_OBJ				= 10698,
	IDM_HAIM_LINK_ACTOR_TO_EVT				= 10699,
	IDM_HAIM_SELECT_ASSIGNED				= 10700,
	IDM_HAIM_INSERT_ACTOR_TO_OBJLIST		= 10701,
	IDM_HAIM_REMOVE_ACTOR_FROM_OBJLIST		= 10702,
	IDM_HAIM_OPEN_INTERPEDIT				= 10704,
	IDM_HAIM_SWITCH_ADD						= 10705,
	IDM_HAIM_SWITCH_REMOVE					= 10706,
	IDM_HAIM_COPY_CONNECTIONS				= 10707,
	IDM_HAIM_CUT_CONNECTIONS				= 10708,
	IDM_HAIM_PASTE_CONNECTIONS				= 10709,
	IDM_HAIM_BREAK_LINK_MENU				= 10710,	// submenu id of "Break Link To"
	IDM_HAIM_BREAK_ALL_OP_LINKS				= 10711,
	IDM_HAIM_HIDE_CONNECTORS				= 10712,
	IDM_HAIM_SHOW_CONNECTORS				= 10713,
	IDM_HAIM_EXPOSE_VARIABLE_START			= 10714,	// + map id (bound: IDM_HAI_EXPOSE_VARIABLE_START..END)
	IDM_HAIM_REMOVE_VARIABLE				= 10815,
	IDM_HAIM_EXPOSE_OUTPUT_START			= 10816,	// + output index (bound: IDM_HAI_EXPOSE_OUTPUT_START..END)
	IDM_HAIM_REMOVE_OUTPUT					= 10917,	// "Hide Output"
	IDM_HAIM_CREATE_SEQUENCE				= 10918,
	IDM_HAIM_EXPORT_SEQUENCE				= 10919,
	IDM_HAIM_RENAMESEQ						= 11027,
	IDM_HAIM_FIND_NAMEDVAR					= 11036,
	IDM_HAIM_FIND_NAMEDVAR_USES				= 11037,
	IDM_HAIM_SEARCHENTRY					= 11033,	// search window text entry
	IDM_HAIM_DOSEARCH						= 11034,	// search window button
	IDM_HAIM_SEARCHRESULT					= 11035,	// search window result list
	IDM_HAIM_OPENSEARCH						= 11032,	// tool id WxHuxleyAIEditorSearch::OnClose un-toggles (the toolbar tool is IDM_HAI_OPENSEARCH)
	IDM_HAIM_DOUPDATE						= 11041,	// update window buttons / list
	IDM_HAIM_DOUPDATEALL					= 11042,
	IDM_HAIM_UPDATERESULT					= 11043,
	IDM_HAIM_SET_OUTPUT_DELAY				= 11044,	// "Set Activate Delay" (output connector menu)

	// New object popup (WxMBHuxleyAIEditorNewObject, retail 0x11107160)
	IDM_HAIM_NEW_THINK						= 27189,
	IDM_HAIM_NEW_ACTION						= 27190,
	IDM_HAIM_NEW_EVENT						= 27191,
	IDM_HAIM_NEW_VARIABLE					= 27192,
	IDM_HAIM_NEW_CATEGORY_START				= 27193,	// + Submenus.Num(): category submenus of the think/event/variable menus
	IDM_HAIM_NEW_ACTION_CATEGORY_START		= 29195,	// + Submenus.Num(): category submenus of the action menu
	// item ids: IDM_HAI_NEW_SEQUENCE_ACTION_START + SeqObjClasses index (think/event/variable items) and
	// IDM_HAI_NEW_SEQUENCE_EVENTCLASS_START + index (ACTION menu items; 0x110EC860); the "New Huxley AI Group" item is
	// IDM_HAI_NEW_SEQUENCE_OBJECT_START + index (0x110EF6A0).

	// Quest proxy additions to the Kismet menus (WxHuxleyMBKismetObjectOptions / WxHuxleyKismetNewObject)
	IDM_HAIM_QUEST_NEW_AIPROXY_VAR			= 31198,	// "New AIProxy Var(s) Using ..." (retail handler 0x11A84FC0)
	IDM_HAIM_QUEST_NEW_QUESTPROXY			= 31199,	// "New Quest Proxy for ..." (retail handler 0x11A85790)
	IDM_HAIM_QUEST_UPDATE_CONNECTORS		= 31200		// "Update Quest Proxy Connectors" (retail handler 0x11A84D60)
};

/*-----------------------------------------------------------------------------
	WxAIEditorToolBar (constructor 0x11100150)
-----------------------------------------------------------------------------*/

class WxAIEditorToolBar : public wxToolBar
{
public:
	WxAIEditorToolBar( wxWindow* InParent, wxWindowID InID );
	~WxAIEditorToolBar();

	WxMaskedBitmap ParentSequenceB, RenameSequenceB, HideB, ShowB, CurvesB, SearchB, ZoomToFitB, UpdateB, OpenB;

	DECLARE_EVENT_TABLE()
};

/*-----------------------------------------------------------------------------
	WxAIEditorStatusBar (constructor 0x110FEBB0)
-----------------------------------------------------------------------------*/

class WxAIEditorStatusBar : public wxStatusBar
{
public:
	WxAIEditorStatusBar( wxWindow* InParent, wxWindowID InID );
	~WxAIEditorStatusBar();

	void SetMouseOverObject( class USequenceObject* SeqObj );
};

/*-----------------------------------------------------------------------------
	WxAIEditorSequenceTreeCtrl (vtable 0x11F2BA64)
-----------------------------------------------------------------------------*/

class WxAIEditorSequenceTreeCtrl : public WxTreeCtrl, public FSerializableObject
{
	DECLARE_DYNAMIC_CLASS(WxAIEditorSequenceTreeCtrl)

public:
	WxAIEditorSequenceTreeCtrl();
	virtual ~WxAIEditorSequenceTreeCtrl();

	void Create( wxWindow* InParent, wxWindowID InID, class WxHuxleyAIEditor* InEditor, LONG InStyle = wxTR_HAS_BUTTONS );

	virtual void RefreshTree();
	void ClearTree();
	virtual void AddChildren( USequence* ParentSeq, wxTreeItemId ParentId );
	virtual void SelectObject( USequenceObject* SeqObj, UBOOL bSelect=TRUE );

	/** FSerializableObject interface */
	virtual void Serialize( FArchive& Ar );

protected:
	class WxHuxleyAIEditor* AIEditor;
	TMap<USequenceObject*, wxTreeItemId> TreeMap;

	// PORT3240: retail has no AddLevelToTree helper (RefreshTree 0x111064B0 walks all ULevel objects itself).

private:
	WxAIEditorSequenceTreeCtrl( wxWindow* parent, wxWindowID id, wxMenu* InMenu ) {}
};

/*-----------------------------------------------------------------------------
	WxHuxleyAIEditorSearch ("AI Editor Search", constructor 0x11100980)
-----------------------------------------------------------------------------*/

// PORT3240: retail derives from plain wxFrame (its destructor 0x110FED00 calls wxFrame::~wxFrame), not WxIconizedFrame,
// and has no LoadSearchSettings/SaveSearchSettings/search scope (removed from the draft).
class WxHuxleyAIEditorSearch : public wxFrame
{
public:
	WxHuxleyAIEditorSearch( WxHuxleyAIEditor* InEditor, wxWindowID InID );

	void ClearResultsList();
	void AppendResult(const TCHAR* ResultString, USequenceObject* SequenceObject);
	UBOOL SetResultListSelection(INT Index);
	USequenceObject* GetSelectedResult() const;
	INT GetNumResults() const;
	FString GetSearchString() const;
	void SetSearchString(const TCHAR* SearchString);
	INT GetSearchType() const;
	void SetSearchType(INT SearchType);

private:
	wxListBox*		ResultList;
	wxTextCtrl*		NameEntry;
	wxComboBox*		SearchTypeCombo;
	wxButton*		SearchButton;

	WxHuxleyAIEditor*	AIEditor;

	void OnClose(wxCloseEvent& In);

	DECLARE_EVENT_TABLE()
};

/*-----------------------------------------------------------------------------
	WxHuxleyAIEditorUpdate ("AI Editor Update", constructor 0x11101610)
-----------------------------------------------------------------------------*/

// PORT3240: retail derives from plain wxFrame (destructor 0x110FED80), not WxIconizedFrame.
class WxHuxleyAIEditorUpdate : public wxFrame
{
public:
	WxHuxleyAIEditorUpdate( WxHuxleyAIEditor* InEditor, wxWindowID InID );
	~WxHuxleyAIEditorUpdate();

	void OnClose( wxCloseEvent& In );

	wxListBox*		UpdateList;
	wxButton		*UpdateButton, *UpdateAllButton;

	WxHuxleyAIEditor*	AIEditor;

	void BuildUpdateList();
	void OnUpdateListChanged( wxCommandEvent &In );
	void OnContextUpdate( wxCommandEvent &In );
	void OnContextUpdateAll( wxCommandEvent &In );

	DECLARE_EVENT_TABLE()
};

/*-----------------------------------------------------------------------------
	WxHuxleyAIEditor (constructor 0x110F2C90, 648 bytes)
-----------------------------------------------------------------------------*/

class WxHuxleyAIEditor : public WxLinkedObjEd, public FCallbackEventDevice
{
public:
	WxHuxleyAIEditor( wxWindow* InParent, wxWindowID InID, class USequence* InSequence, const TCHAR* Title = TEXT("Huxley AI Editor") );
	virtual ~WxHuxleyAIEditor();

	// Initalization / Accessors
	virtual void		InitEditor();
	virtual void		CreateControls( UBOOL bTreeControl );
	virtual USequence*	GetRootSequence();
	virtual void		InitSeqObjClasses();

	/** retail 0x110EE670 */
	virtual const TCHAR* GetConfigName() const
	{
		return TEXT("AIEditor");
	}

	// LinkedObjEditor interface
	virtual void CreateTreeControl( wxWindow* TreeParent );
	virtual void OpenNewObjectMenu();
	virtual void OpenObjectOptionsMenu();
	virtual void OpenConnectorOptionsMenu();
	// PORT3240: retail has no ClickedLine/DoubleClickedLine/DoubleClickedConnector/ClickOnConnector/NotifyObjectsChanged overrides
	// (vtable slots point at the empty FLinkedObjEdNotifyInterface defaults), so they are not declared here.
	virtual void DoubleClickedObject(UObject* Obj);
	virtual UBOOL ClickOnBackground();
	virtual void DrawObjects(FViewport* Viewport, FCanvas* Canvas);
	virtual void UpdatePropertyWindow();

	virtual void EmptySelection();
	virtual void AddToSelection( UObject* Obj );
	virtual void RemoveFromSelection( UObject* Obj );
	virtual UBOOL IsInSelection( UObject* Obj ) const;
	virtual INT GetNumSelected() const;

	virtual void SetSelectedConnector( FLinkedObjectConnector& Connector );
	virtual FIntPoint GetSelectedConnLocation(FCanvas* Canvas);
	virtual INT GetSelectedConnectorType();
	virtual UBOOL ShouldHighlightConnector(FLinkedObjectConnector& Connector);
	virtual FColor GetMakingLinkColor();

	virtual void MakeConnectionToConnector( FLinkedObjectConnector& Connector );
	virtual void MakeConnectionToObject( UObject* EndObj );
	virtual void AltClickConnector(FLinkedObjectConnector& Connector);

	virtual void MoveSelectedObjects( INT DeltaX, INT DeltaY );
	virtual void PositionSelectedObjects();
	virtual void EdHandleKeyInput(FViewport* Viewport, FName Key, EInputEvent Event);
	virtual void OnMouseOver(UObject* Obj);
	virtual void ViewPosChanged();
	virtual void SpecialDrag( INT DeltaX, INT DeltaY, INT NewX, INT NewY, INT SpecialIndex );

	virtual void BeginTransactionOnSelected();
	virtual void EndTransactionOnSelected();

	// Static, initialiasation stuff

	/**
	 * Opens the AI editor on the sequence (retail 0x110F5420). One window per sequence: when the sequence is already
	 * being edited the editor shows the message box "AI Editor is already being edited.".
	 */
	static void OpenAIEditor(USequence* InSequence);

	// PORT3240: retail has no CloseAll/EnsureNoAIEditorEditingSequence (nothing but the destructor and OpenAIEditor touch the map).

	/** Window per sequence (retail global at 0x123718D4). */
	static TMap<USequence*, WxHuxleyAIEditor*> OpenEditors;

	virtual void ChangeActiveSequence(USequence *newSeq, UBOOL bNotifyTree=TRUE);
	void CenterViewOnSeqObj(USequenceObject* ViewObj);
	void ZoomSelection();
	void ZoomAll();
	void ZoomToBox(const FIntRect& Box);

	// Sequence Tools
	void OpenMatinee(class USeqAct_Interp* Interp);
	void DeleteSelected(UBOOL bSilent=FALSE);
	void MakeLogicConnection(class USequenceOp* OutOp, INT OutConnIndex, class USequenceOp* InOp, INT InConnIndex);
	void MakeVariableConnection(class USequenceOp* Op, INT OpConnIndex, class USequenceVariable* Var);
	USequenceObject* NewSequenceObject(UClass* NewSeqObjClass, INT NewPosX, INT NewPosY);	// retail 0x110EC1A0 (no bTransient)
	/** retail 0x110EC500: NewSequenceObject for the HuxleySeqAIAct_Group class (asks for the group name, sizes the group around the selection); called by OnContextNewScriptingObject for the group menu item. */
	USequenceObject* NewGroupObject(UClass* NewSeqObjClass, INT NewPosX, INT NewPosY);
	/** retail 0x110F50A0, called by OpenAIEditor right after the window is shown (implemented in the Commands file). */
	void InitNewSequenceContents();

	void AIEditorUndo();
	void AIEditorRedo();
	void AIEditorCopy();
	void AIEditorPaste(UBOOL bAtMousePos=FALSE);
	void ClearCopiedConnections();

	void RebuildTreeControl();

	/** retail 0x110F2B00: binds every HuxleyAIAct_Group of the sequence to its children (GroupParentSequence). */
	void ParentSequenceBinding();
	void BuildSelectedActorLists();
	FIntRect CalcBoundingBoxOfSelected();
	FIntRect CalcBoundingBoxOfAll();

	void DoSearch(const TCHAR* InText, INT SearchType, UBOOL bJumpToFirstResult);

	static void ShowConnectors(TArray<USequenceObject*> &objList);
	static void HideConnectors(USequence *Sequence,TArray<USequenceObject*> &objList);

	// Context menu functions.
	void OnContextUpdateAction( wxCommandEvent& In );
	void OnContextNewScriptingObject( wxCommandEvent& In );
	void OnContextNewScriptingObjVarContext( wxCommandEvent& In );
	void OnContextNewScriptingEventContext( wxCommandEvent& In );
	void OnContextCreateLinkedVariable( wxCommandEvent& In );
	void OnContextClearVariable( wxCommandEvent& In );
	void OnContextDelSeqObject( wxCommandEvent& In );
	void OnContextBreakLink( wxCommandEvent& In );
	void OnContextToggleLink( wxCommandEvent& In );
	void OnContextSelectEventActors( wxCommandEvent& In );
	void OnContextFireEvent( wxCommandEvent& In );
	void OnContextOpenInterpEdit( wxCommandEvent& In );
	void OnContextSwitchAdd( wxCommandEvent& In );
	void OnConextSwitchRemove( wxCommandEvent& In );
	void OnContextBreakAllOpLinks( wxCommandEvent& In );
	void OnContextHideConnectors( wxCommandEvent& In );
	void OnContextShowConnectors( wxCommandEvent& In );
	void OnContextFindNamedVarUses( wxCommandEvent& In );
	void OnContextFindNamedVarDefs( wxCommandEvent& In );
	void OnContextCreateSequence( wxCommandEvent& In );
	void OnContextExportSequence( wxCommandEvent& In );
	void OnContextImportSequence( wxCommandEvent& In );
	void OnContextPasteHere( wxCommandEvent& In );
	void OnContextLinkEvent( wxCommandEvent& In );
	void OnContextLinkObject( wxCommandEvent& In );
	void OnContextInsertIntoObjectList( wxCommandEvent& In );
	void OnContextRenameSequence( wxCommandEvent &In );
	void OnContextCopyConnections( wxCommandEvent &In );
	void OnContextPasteConnections( wxCommandEvent &In );
	void OnContextExposeVariable( wxCommandEvent &In );
	void OnContextRemoveVariable( wxCommandEvent &In );
	void OnContextExposeOutput( wxCommandEvent &In );
	void OnContextRemoveOutput( wxCommandEvent &In );
	void OnContextSetOutputDelay( wxCommandEvent &In );
	void OnContextSelectAssigned( wxCommandEvent &In );
	/** New object from SeqObjClasses[Id - IDM_HAI_NEW_SEQUENCE_ACTION_START] (retail 0x110EC9D0) / [Id - IDM_HAI_NEW_SEQUENCE_EVENTCLASS_START] (retail 0x110EC860). */
	void OnContextNewScriptingObjectA( wxCommandEvent& In );
	void OnContextNewScriptingObjectB( wxCommandEvent& In );

	void OnButtonParentSequence( wxCommandEvent &In );
	void OnButtonRenameSequence( wxCommandEvent &In );
	void OnButtonHideConnectors( wxCommandEvent &In );
	void OnButtonShowConnectors( wxCommandEvent &In );
	void OnButtonShowCurves( wxCommandEvent &In );
	void OnButtonZoomToFit( wxCommandEvent &In );

	void OnTreeItemSelected( wxTreeEvent &In );
	void OnTreeExpanding( wxTreeEvent &In );
	void OnTreeCollapsed( wxTreeEvent &In );

	void OnOpenSearch( wxCommandEvent &In );
	void OnOpenUpdate( wxCommandEvent &In );
	void OnDoSearch( wxCommandEvent &In );
	void OnSearchResultChanged( wxCommandEvent &In );
	void OnOpenNewWindow( wxCommandEvent &In );

	void OnClose( wxCloseEvent& In );

	//FCallbackEventDevice interface
	virtual void Send( ECallbackEventType InType );

	virtual void Serialize(FArchive& Ar);

	WxAIEditorToolBar*			ToolBar;
	WxAIEditorStatusBar*		StatusBar;
	WxHuxleyAIEditorSearch*		SearchWindow;

	// Sequence currently being edited
	class USequence* Sequence;

	// Previously edited sequence. Used for Ctrl-Tab.
	class USequence* OldSequence;

	// Currently selected SequenceObjects
	TArray<class USequenceObject*> SelectedSeqObjs;

	// Selected Connector
	class USequenceOp* ConnSeqOp;
	INT ConnType;
	INT ConnIndex;

	INT PasteCount;

	// Used for copying/pasting connections.
	INT CopyConnType;
	TArray<FCopyConnInfo>	CopyConnInfo;

	// When creating a new event, here are the options. Generated by WxMBHuxleyAIEditorNewObject each time its brought up.
	TArray<AActor*>		NewObjActors;
	TArray<UClass*>		NewEventClasses;
	UBOOL				bAttachVarsToConnector;

	/** Menu id of the group entry of WxMBHuxleyAIEditorNewObject (retail this[152]): OnContextNewScriptingObject creates a group instead of a plain object for it. */
	INT					NewGroupMenuID;

	/** retail this[153..157]: group SequenceObject -> itself, filled by AddToSelection / ParentSequenceBinding. */
	TMap<USequenceObject*,USequenceObject*> ParentSequenceBindingMap;

	/** retail this[158]: the group found in ParentSequenceBindingMap by the last AddToSelection of a group. */
	USequenceObject*	BoundGroup;

	/** retail this[159..161]: every non-group object added through AddToSelection since the active sequence changed. */
	TArray<USequenceObject*> SelectedActionObjs;

	// List of all SequenceObject classes.
	TArray<UClass*>		SeqObjClasses;

	/** List of properties that can be exposed for the currently selected action */
	TMap<INT,FExposeVarLinkInfo> OpExposeVarLinkMap;

protected:
	virtual UBOOL IsValidSequenceClass( UClass* SequenceClass ) const;

	DECLARE_EVENT_TABLE()
};

/*-----------------------------------------------------------------------------
	Menus (HuxleyAIEditorMenu.cpp)
-----------------------------------------------------------------------------*/

class WxMBHuxleyAIEditorNewObject : public wxMenu
{
public:
	WxMBHuxleyAIEditorNewObject(WxHuxleyAIEditor* SeqEditor);
	~WxMBHuxleyAIEditorNewObject();

	// PORT3240: retail members (menu offsets +136..+148): the four top level submenus of the menu.
	wxMenu *ActionMenu, *ThinkMenu, *EventMenu, *VariableMenu;

private:
	/** retail 0x11107160: fills the four submenus from SeqEditor->SeqObjClasses. */
	void BuildClassMenus(WxHuxleyAIEditor* SeqEditor);
};

class WxMBHuxleyAIEDitorConnectorOptions : public wxMenu
{
public:
	wxMenu *BreakLinkMenu;
	WxMBHuxleyAIEDitorConnectorOptions(WxHuxleyAIEditor* SeqEditor);
	~WxMBHuxleyAIEDitorConnectorOptions();
};

class WxMBHuxleyAIEditorObjectOptions : public wxMenu
{
public:
	WxMBHuxleyAIEditorObjectOptions(WxHuxleyAIEditor* SeqEditor);
	~WxMBHuxleyAIEditorObjectOptions();

	wxMenu *NewVariableMenu;
};

/*-----------------------------------------------------------------------------
	Quest proxy additions to the Kismet context menus (exe 0x11A84E70 / 0x11A85440, HuxleyEd).
	They subclass the 2007 Kismet menus; the lead's WxKismet subclass (retail event table 0x11C9B070 binds
	IDM_HAIM_QUEST_* to its handlers) creates them instead of WxMBKismetObjectOptions / WxMBKismetNewObject.
-----------------------------------------------------------------------------*/

class WxHuxleyMBKismetObjectOptions : public WxMBKismetObjectOptions
{
public:
	WxHuxleyMBKismetObjectOptions(WxKismet* SeqEditor);
};

class WxHuxleyKismetNewObject : public WxMBKismetNewObject
{
public:
	WxHuxleyKismetNewObject(WxKismet* SeqEditor);
};

/*-----------------------------------------------------------------------------
	WxHuxleyKismet (vtable 0x121D21D4, 608 bytes, constructor 0x11A84B90): the Kismet window that Huxley's OpenKismet creates
	(retail 0x114C1B70). WxKismet plus the AI / quest proxy menu commands and the Huxley object options menu.
-----------------------------------------------------------------------------*/

class WxHuxleyKismet : public WxKismet
{
public:
	WxHuxleyKismet( wxWindow* InParent, wxWindowID InID, class USequence* InSequence, const TCHAR* Title = TEXT("Kismet") );

	/** PORT3240: retail 0x11A853C0 (override of the notify interface slot 1): pops up WxHuxleyMBKismetObjectOptions. */
	virtual void OpenObjectOptionsMenu();

	/** PORT3240: retail 0x11A84FC0 (menu id 31198, "New AIProxy Var(s) Using ..."). */
	void OnContextCreateAIProxy( wxCommandEvent& In );
	/** PORT3240: retail 0x11A85790 (menu id 31199, "New Quest Proxy for ..."). */
	void OnContextCreateQuestProxy( wxCommandEvent& In );
	/** PORT3240: retail 0x11A84D60 (menu id 31200, "Update Quest Proxy Connectors"). */
	void OnContextUpdateQuestProxyConnectors( wxCommandEvent& In );

	DECLARE_EVENT_TABLE()
};

#endif	// GAMENAME == HUXLEYGAME

#endif	// __HUXLEYAIEDITOR_H__
