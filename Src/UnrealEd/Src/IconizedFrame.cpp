/*=============================================================================
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

/* WxIconizedFrame = WxIconizedFrame class with additional application icons */

#include "UnrealEd.h"

/** Resource ID of icon to use for Window */
extern INT GGameIcon;

#ifndef LoadIconIdX
#define LoadIconIdX(i,n) TCHAR_CALL_OS(LoadIconW(i,MAKEINTRESOURCEW(n)),LoadIconA(i,MAKEINTRESOURCEA(n)))
#endif

// Used for dynamic creation of the window. This must be declared for any
// subclasses of WxIconizedFrame
IMPLEMENT_DYNAMIC_CLASS(WxIconizedFrame,wxFrame);

BEGIN_EVENT_TABLE( WxIconizedFrame, wxFrame )
END_EVENT_TABLE()

////////////////////////////////////////////////////////////////////////////////////////////
/**
 * Default constructor. Construction is a 2 phase process: class creation
 * followed by a call to Create(). This is required for dynamically determining
 * which editor frame class to create for the editor's main dialog.
 */

WxIconizedFrame::WxIconizedFrame(): 
wxFrame()
{ 
}

/* overrided base contstructor because Create is not virtual in WxIconizedFrame */
WxIconizedFrame::WxIconizedFrame(wxWindow *parent,
           wxWindowID id,
           const wxString& title,
           const wxPoint& pos,
           const wxSize& size,
           long style,
           const wxString& name)
{
    Init();
    Create(parent, id, title, pos, size, style, name);
}

/**
 * Part 2 of the 2 phase creation process. First it loads the localized caption.
 * Then it creates the window with that caption. And finally finishes the
 * window initialization
 */
bool WxIconizedFrame::Create(wxWindow* parent, wxWindowID id, const wxString& title, const wxPoint& pos, const wxSize& size, long style, const wxString& name)
{
	// Assert if this fails
	const bool bSuccess = wxFrame::Create( parent, id, title, pos, size, style, name );
	check( bSuccess );

	// Set icons
	wxIconBundle AppIcons;		
	wxIcon Icon, SmallIcon;

	Icon.SetHICON( LoadIconIdX(hInstance,GGameIcon) );
	Icon.SetSize( ::GetSystemMetrics(SM_CXICON), ::GetSystemMetrics(SM_CYICON) );
	AppIcons.AddIcon( Icon );

	SmallIcon.SetHICON( LoadIconIdX(hInstance,GGameIcon) );
	SmallIcon.SetSize( ::GetSystemMetrics(SM_CXSMICON), ::GetSystemMetrics(SM_CYSMICON) );
	AppIcons.AddIcon( SmallIcon );

	SetIcons( AppIcons );

	return TRUE;	
}

WxIconizedFrame::~WxIconizedFrame()
{
}

