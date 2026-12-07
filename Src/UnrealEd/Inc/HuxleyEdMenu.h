/*=============================================================================
	HuxleyEdMenu.h: the HuxleyEd package's editor frame / menus (exe source file HuxleyEdMenu.cpp, assert line numbers
	24..124), reconstructed from the Huxley 3240 executable (HuxleyMMOGame.exe). Not part of the 2007 reference.

	  UHuxleyEdEngine                           vtable 0x11F1B86C (UUnrealEdEngine + ShowUnrealEdContextMenu override 0x110E8B50)
	  WxHuxEditorFrame                          vtable 0x11F1E0CC, 708 bytes, constructor 0x110E8600 (WxEditorFrame + one event
	                                            table entry EVT_MENU(21009, 0x110E82C0) and the new virtual LinkTransportPaths 0x110E8A30)
	  WxHuxMainContextMenu                      vtable 0x11F1E51C, constructor 0x110E8890
	  WxMBGenericBrowserContext_HuxleyAIEditor  vtable 0x11F1E45C, constructor 0x110E82F0
=============================================================================*/

#ifndef __HUXLEYEDMENU_H__
#define __HUXLEYEDMENU_H__

#if GAMENAME == HUXLEYGAME

#include "UnrealEd.h"
#include "../../HuxleyEd/Inc/HuxleyEDClasses.h"
#include "Menus.h"
#include "GenericBrowserContextMenus.h"
#include "LevelViewportToolBar.h"

/** HuxleyEd's editor engine (script class is noexport). */
class UHuxleyEdEngine : public UUnrealEdEngine
{
	DECLARE_CLASS(UHuxleyEdEngine,UUnrealEdEngine,CLASS_Transient|CLASS_Config|CLASS_NoExport,HuxleyEd)

	/** PORT3240: retail 0x110E8B50 (vtable slot 180): pops up WxHuxMainContextMenu instead of WxMainContextMenu. */
	virtual void ShowUnrealEdContextMenu();

	/** PORT3240: retail 0x110DAE10 (vtable slot 215; base 0x114910C0): creates HuxWxInterpEd (HuxleyInterpEd.h) instead of WxInterpEd (Port3240_HuxleyInterpEd.cpp). */
	virtual class WxInterpEd* CreateInterpEditor( wxWindow* InParent, wxWindowID InID, class USeqAct_Interp* InInterp );

	/** PORT3240: retail 0x110E3220 (FExec vtable 0x11F1B864 slot 0; base 0x114907C0): the "ADDPICKUPLIGHTS" editor command (Port3240_HuxleyDataTableWindow.cpp). */
	virtual UBOOL Exec( const TCHAR* Cmd, FOutputDevice& Ar = *GLog );
};

/** The editor's main frame (editor INI [EditorFrame] FrameClassName=WxHuxEditorFrame). */
class WxHuxEditorFrame : public WxEditorFrame
{
	DECLARE_DYNAMIC_CLASS(WxHuxEditorFrame);

public:
	WxHuxEditorFrame() {}

	/** PORT3240: retail 0x110E82C0 (event handler for menu id 21009, jumps through vtable slot 225 = LinkTransportPaths). */
	void OnLinkTransportPaths( wxCommandEvent& In );

	/** PORT3240: retail 0x110E8A30 (the exe's extra virtual of this frame; the body is unfinished in the exe). */
	virtual void LinkTransportPaths();

	DECLARE_EVENT_TABLE()
};

/** Right click menu of the level viewports: WxMainContextMenu plus "Link Transport Paths" when two or more HuxleyBusPath actors are selected. */
class WxHuxMainContextMenu : public WxMainContextMenu
{
public:
	WxHuxMainContextMenu();
};

/** Context menu of a HuxleyAIEditor browser entry (one item, "Huxley AI Editor"). */
class WxMBGenericBrowserContext_HuxleyAIEditor : public WxMBGenericBrowserContext
{
public:
	typedef WxMBGenericBrowserContext Super;
	WxMBGenericBrowserContext_HuxleyAIEditor();
};

/** The level viewports' toolbar (retail WxHuxleyLevelViewportToolBar, vtable 0x121D26D4): adds the "Huxley Monster Aggro" show flag item. */
class WxHuxleyLevelViewportToolBar : public WxLevelViewportToolBar
{
public:
	WxHuxleyLevelViewportToolBar( wxWindow* InParent, wxWindowID InID, FEditorLevelViewportClient* InViewportClient )
		: WxLevelViewportToolBar( InParent, InID, InViewportClient )
	{
	}

	/** PORT3240: retail 0x11A85C30 (event table 0x11C9B110, EVT_MENU(31197)) */
	void OnHuxMonsterAggro( wxCommandEvent& In );

protected:
	/** PORT3240: retail 0x11A85B60 (virtual slot 238) */
	virtual void AppendGameShowFlagItems( wxMenu* Menu );

	DECLARE_EVENT_TABLE()
};

#endif	// GAMENAME == HUXLEYGAME

#endif	// __HUXLEYEDMENU_H__
