/*=============================================================================
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#ifndef __ICONEDFRAME_H__
#define __ICONEDFRAME_H__

/* WxIconizedFrame = WxIconizedFrame class with additional application icon */

class WxIconizedFrame : public wxFrame
{
	// Used for dynamic creation of the window. This must be declared for any
	// subclasses of WxIconizedFrame
	DECLARE_DYNAMIC_CLASS(WxIconizedFrame);

public:

	/**
	 * Default constructor. Construction is a 2 phase process: class creation
	 * followed by a call to Create(). This is required for dynamically determining
	 * which editor frame class to create for the editor's main frame.
	 */
	WxIconizedFrame();
    WxIconizedFrame(wxWindow *parent,
               wxWindowID id,
               const wxString& title,
               const wxPoint& pos = wxDefaultPosition,
               const wxSize& size = wxDefaultSize,
               long style = wxDEFAULT_FRAME_STYLE,
               const wxString& name = wxFrameNameStr);

	/**
	 * Part 2 of the 2 phase creation process. First it loads the localized caption.
	 * Then it creates the window with that caption. And finally finishes the
	 * window initialization
	 */
	virtual bool Create(wxWindow* parent, wxWindowID id, const wxString& title, const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize, long style = wxDEFAULT_FRAME_STYLE, const wxString& name = TEXT("frame"));
	
	virtual ~WxIconizedFrame();

	DECLARE_EVENT_TABLE();
};

#endif // __ICONEDFRAME_H__
