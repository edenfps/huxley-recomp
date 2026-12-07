/*=============================================================================
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#ifndef __ICONIZEDDIALOG_H__
#define __ICONIZEDDIALOG_H__

/* WxIconizedDialog = WxIconizedFrame class with additional application icon */

class WxIconizedDialog : public wxDialog
{
	// Used for dynamic creation of the window. This must be declared for any
	// subclasses of WxIconizedDialog
	DECLARE_DYNAMIC_CLASS(WxIconizedDialog);

public:

	/**
	 * Default constructor. Construction is a 2 phase process: class creation
	 * followed by a call to Create(). This is required for dynamically determining
	 * which editor frame class to create for the editor's main frame.
	 */
	WxIconizedDialog();
    WxIconizedDialog(wxWindow *parent, wxWindowID id,
             const wxString& title,
             const wxPoint& pos = wxDefaultPosition,
             const wxSize& size = wxDefaultSize,
             long style = wxDEFAULT_DIALOG_STYLE,
             const wxString& name = wxDialogNameStr);

	/**
	 * Part 2 of the 2 phase creation process. First it loads the localized caption.
	 * Then it creates the window with that caption. And finally finishes the
	 * window initialization
	 */
    virtual bool Create(wxWindow *parent, wxWindowID id,
                const wxString& title,
                const wxPoint& pos = wxDefaultPosition,
                const wxSize& size = wxDefaultSize,
                long style = wxDEFAULT_DIALOG_STYLE,
                const wxString& name = wxDialogNameStr);

	virtual ~WxIconizedDialog();

	DECLARE_EVENT_TABLE();
};

#endif // __ICONIZEDDIALOG_H__
