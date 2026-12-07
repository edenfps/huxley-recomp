/*=============================================================================
	HuxleyInterpEd.h: the HuxleyEd package's customised Matinee editor, reconstructed from the Huxley 3240 executable
	(HuxleyMMOGame.exe). Not part of the 2007 reference. Implementation: Port3240_HuxleyInterpEd.cpp.

	Huxley adds two Matinee track types in HuxleyGame (InterpTrackCaption: subtitle texts, InterpTrackStation: station name
	texts with a "backward run" flag). Their keys get extra entries in the key popup menu, handled by the editor:

	  HuxWxInterpEd            vtable 0x11F1787C (+ 4 secondary vtables), constructor 0x110DAD90, 572 bytes (= WxInterpEd, no
	                           new fields). Overrides the destructor (0x110DCF50), CreateContextMenu (0x110DCDE0) and has its
	                           own event table (0x11C765C0: menu ids 20972..20975 and the update-ui of 20975).
	                           Created by UHuxleyEdEngine::CreateInterpEditor (exe vtable slot 215, 0x110DAE10).
	  HuxWxMBInterpEdKeyMenu   vtable 0x11F187D4, constructor 0x110DCAB0, 116 bytes: the stock key menu plus the Huxley items.
	  HuxwxBitmapButton        vtable 0x11F174FC, constructor 0x110DA8B0, 424 bytes: wxBitmapButton that forwards the click
	                           to the property input proxy that created it.
=============================================================================*/

#ifndef __HUXLEYINTERPED_H__
#define __HUXLEYINTERPED_H__

#if GAMENAME == HUXLEYGAME

#include "UnrealEd.h"
#include "InterpEditor.h"

/** Menu ids of the key popup menu (literal numbers in the exe, 0x110DCAB0 / event table 0x11C765C0). */
#define HUXINTERP_ID_SET_CAPTION		20972
#define HUXINTERP_ID_SET_DURATION		20973
#define HUXINTERP_ID_SET_STATIONNAME	20974
#define HUXINTERP_ID_BACKWARD_RUN		20975

/** Matinee editor of the Huxley editor: adds the caption / station key commands. */
class HuxWxInterpEd : public WxInterpEd
{
public:
	/** PORT3240: retail 0x110DAD90 */
	HuxWxInterpEd( wxWindow* InParent, wxWindowID InID, class USeqAct_Interp* InInterp );
	/** PORT3240: retail 0x110DCF50 (scalar deleting destructor; the body only runs the base destructor). */
	virtual ~HuxWxInterpEd();

	/** PORT3240: retail 0x110DCDE0 (vtable slot 252): the key popup becomes HuxWxMBInterpEdKeyMenu. */
	virtual wxMenu* CreateContextMenu( FViewport* Viewport, const HHitProxy* HitResult );

	/** PORT3240: retail 0x110DEDC0 ("Set Caption", menu id 20972). */
	void OnSetCaption( wxCommandEvent& In );
	/** PORT3240: retail 0x110E3010 ("Set Duration", menu id 20973). */
	void OnSetDuration( wxCommandEvent& In );
	/** PORT3240: retail 0x110DEEE0 ("Set StationName", menu id 20974). */
	void OnSetStationName( wxCommandEvent& In );
	/** PORT3240: retail 0x110DCEB0 ("Backward Run", menu id 20975). */
	void OnBackwardRun( wxCommandEvent& In );
	/** PORT3240: retail 0x110DCF00 (update-ui of menu id 20975). */
	void OnUpdateBackwardRun( wxUpdateUIEvent& In );

	DECLARE_EVENT_TABLE()
};

/** The key popup of the Huxley Matinee editor. */
class HuxWxMBInterpEdKeyMenu : public WxMBInterpEdKeyMenu
{
public:
	/** PORT3240: retail 0x110DCAB0 */
	HuxWxMBInterpEdKeyMenu( WxInterpEd* InInterpEd );
	/** PORT3240: retail 0x110DCDA0 (scalar deleting destructor, only the base destructor runs). */
	virtual ~HuxWxMBInterpEdKeyMenu();
};

/** Bitmap button of the property window array buttons: the click is passed on to the proxy that created the button. */
class HuxwxBitmapButton : public wxBitmapButton
{
public:
	/** PORT3240: retail 0x110DA8B0 (the exe passes its own pos/size/style/validator/name arguments through). */
	HuxwxBitmapButton( class UPropertyInputProxy* InProxy, class WxPropertyWindow_Base* InItem, wxWindowID InID, const wxBitmap& InBitmap,
		const wxPoint& InPos = wxDefaultPosition, const wxSize& InSize = wxDefaultSize, long InStyle = wxBU_AUTODRAW,
		const wxValidator& InValidator = wxDefaultValidator, const wxString& InName = wxButtonNameStr );

	/** PORT3240: retail 0x110DA910 (vtable slot 161). */
	virtual bool MSWCommand( WXUINT param, WXWORD id );

private:
	/** exe +412: the input proxy whose ButtonClick is called */
	class UPropertyInputProxy* Proxy;
	/** exe +416: the property item (also the wx parent) */
	class WxPropertyWindow_Base* Item;
	/** exe +420: wx id of the button, passed to ButtonClick as the button */
	INT ButtonID;
};

#endif	// GAMENAME == HUXLEYGAME

#endif	// __HUXLEYINTERPED_H__
