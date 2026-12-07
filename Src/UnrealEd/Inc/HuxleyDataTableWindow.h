/*=============================================================================
	HuxleyDataTableWindow.h: the HuxleyEd package's property window of a HuxleyDataTable, reconstructed from the Huxley
	3240 executable (HuxleyMMOGame.exe). Not part of the 2007 reference. Implementation: Port3240_HuxleyDataTableWindow.cpp.

	  WxHuxDataTablePropertyWindow       wx class info 0x11C76480 (name string 0x11F133B4), vtable 0x11F18884 (+ secondary
	                                     0x11F18878 for FDeferredInitializationWindow), 440 bytes = WxPropertyWindowFrame
	                                     (436 bytes) + the table at +436. Overrides nothing but the wx plumbing (GetClassInfo
	                                     0x110DA870, destructor 0x110DE580, GetEventTable 0x110DA880, GetEventHashTable 0x110DA890);
	                                     its event table (0x11C764D0) handles EVT_CLOSE with OnClose (0x110DA790).
	  WxCustomPropertyItem_LazyLoad      wx class info 0x11C76550, vtable 0x11F1ACC4 (+ 0x11F1ACBC), 456 bytes = WxPropertyWindow_Item;
	                                     overrides Create (vtable slot 176, 0x110DE830).
=============================================================================*/

#ifndef __HUXLEYDATATABLEWINDOW_H__
#define __HUXLEYDATATABLEWINDOW_H__

#if GAMENAME == HUXLEYGAME

#include "UnrealEd.h"
#include "Properties.h"

/**
 * The floating property window that the Huxley generic browser opens for a HuxleyDataTable (the table is edited through the
 * normal property window; closing the window runs the table's post-processing).
 */
class WxHuxDataTablePropertyWindow : public WxPropertyWindowFrame
{
public:
	DECLARE_DYNAMIC_CLASS(WxHuxDataTablePropertyWindow);

	/** PORT3240: retail 0x110E0530 (the wx dynamic creator) / 0x110DE53D (vtable setup): the exe's constructor adds nothing to the base class'. */
	WxHuxDataTablePropertyWindow() {}

	/**
	 * PORT3240: retail 0x110DA790 (EVT_CLOSE). Runs the script side of the table before the window goes away: ForcedProperty (when
	 * bForcedProperty is set), Processor.ProcessTable( Table ), SortByIndex (when AutoSortEnable is set) and CopyEntry( CopyIndex )
	 * (when CopyIndex is not 0), then the frame's own close handling (0x11438950).
	 */
	void OnClose( wxCloseEvent& In );

	/**
	 * PORT3240: the tail of retail 0x110E0680 (0x110E078C..0x110E07A8), which reaches into the frame's property window:
	 * PropertyWindow->SetCustomControlSupport( TRUE ) (the exe inlines the setter and the recursion over the root item, 0x11438E30).
	 */
	void EnableCustomControls()
	{
		PropertyWindow->SetCustomControlSupport( TRUE );
	}

	/** exe +436: the HuxleyGame.HuxleyDataTable shown by this window (UHuxleyDataTable is not visible to UnrealEd). */
	UObject* Table;

	DECLARE_EVENT_TABLE()
};

/**
 * Property item that loads the lazy-load objects (HuxleyGame.HuxleyLazyLoadObject) the property refers to as soon as the item is
 * created, so that their contents can be shown. Selected through the editor INI's custom property item bindings by its wx class name.
 */
class WxCustomPropertyItem_LazyLoad : public WxPropertyWindow_Item
{
public:
	DECLARE_DYNAMIC_CLASS(WxCustomPropertyItem_LazyLoad);

	/** PORT3240: retail 0x110E67B0 (the wx dynamic creator): the exe's constructor adds nothing to WxPropertyWindow_Item's. */
	WxCustomPropertyItem_LazyLoad() {}

	/** PORT3240: retail 0x110DE830 (vtable slot 176): WxPropertyWindow_Item::Create, then LoadObject on every object the property holds. */
	virtual void Create(	wxWindow* InParent,
							WxPropertyWindow_Base* InParentItem,
							WxPropertyWindow* InTopPropertyWindow,
							UProperty* InProperty,
							INT InPropertyOffset,
							INT InArrayIdx,
							UBOOL bInSupportsCustomControls=FALSE );
};

#endif	// GAMENAME == HUXLEYGAME

#endif	// __HUXLEYDATATABLEWINDOW_H__
