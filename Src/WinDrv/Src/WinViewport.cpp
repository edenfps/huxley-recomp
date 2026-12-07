/*=============================================================================
	WinViewport.cpp: FWindowsViewport code.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.

	PORT3240: this file follows the retail HuxleyMMOGame.exe (UE3 3240 + Webzen Huxley) function by function. Retail addresses
	are given at each function. Retail has no deferred message queue, no GGameWindow startup-window reuse, no WTS session
	notification and no GSystemSettings resolution override: all of that (Gears code) is gone.
=============================================================================*/

#include "WinDrv.h"
#include <Windows.h>
#include <imm.h>
#include "EngineUserInterfaceClasses.h"

#pragma comment( lib, "imm32.lib" )

// PORT3240: in-process test driver (-AUTOTEST=<script>, Port3240_Autotest.cpp). In an autotest run the game window is never
// activated or shown on screen, the real mouse/keyboard/cursor clip are never touched, and input comes only from the script.
// Compiled out with PORT3240_TESTHOOKS=0 (then this file is exactly retail).
#if PORT3240_TESTHOOKS
extern UBOOL appPort3240IsAutotest();
extern void appPort3240AutotestTick( FViewport* Viewport, FViewportClient* ViewportClient, FLOAT DeltaTime );
extern FIntPoint GPort3240AutotestMouse;
#endif

/** If TRUE, FWindowsViewport::UpdateModifierState() will enqueue rather than process immediately. (retail 0x1239A750) */
UBOOL GShouldEnqueueModifierStateUpdates = FALSE;

// PORT3240: kept only because Core/UnVcWin32.cpp (appPlatformPostInit / appShowGameWindow, a Gears startup window that retail
// does not have) still references them. FWindowsViewport never uses them.
HWND GGameWindow = NULL;
UBOOL GGameWindowUsingStartupWindowProc = FALSE;
UBOOL GUseGameWindowUponResize = TRUE;
DWORD GGameWindowStyle = 0;
INT GGameWindowPosX = 0;
INT GGameWindowPosY = 0;
INT GGameWindowWidth = 100;
INT GGameWindowHeight = 100;

/** Result of the last WM_NCHITTEST (retail 0x1235CE88, initially HTCLIENT). ProcessInput does nothing and the engine's mouse
	capture update (UGameViewportClient::UpdateMouseCapture, retail 0x10B36A40) only captures while it is HTCLIENT. */
INT GPort3240LastNCHitTest = HTCLIENT;

/** Retail 0x123994FC: set by the engine loop's message-pump timer (FEngineLoop::Tick, TimerFunc 20 ms); ProcessInput is skipped while it is 1. */
UBOOL GPort3240EngineLoopTimerActive = FALSE;

/** Retail 0x1239A75C: TRUE after CancelIMEComposition / any key down (ignores the following WM_IME_COMPOSITION). */
static UBOOL GIMEIgnoreComposition = TRUE;

/** Window position that Resize / HandlePossibleSizeChange remember between calls (retail globals 0x1239A754 X / 0x1239A758 Y). */
static INT GViewportPosX = 0;
static INT GViewportPosY = 0;

// Retail logs these through GLog->Logf (no category).
#define VIEWPORT_RESIZE_LOG GLog->Logf

//
//	FWindowsViewport::FWindowsViewport - retail 0x1093DA30
//
FWindowsViewport::FWindowsViewport(UWindowsClient* InClient,FViewportClient* InViewportClient,const TCHAR* InName,UINT InSizeX,UINT InSizeY,UBOOL InFullscreen,HWND InParentWindow,INT InPosX, INT InPosY)
	:	FViewport(InViewportClient)
	,	bUpdateModifierStateEnqueued( FALSE )
	,	PreventCapture(FALSE)
{
	Client					= InClient;

	Name					= InName;
	Window					= NULL;
	ParentWindow			= InParentWindow;

	bCapturingMouseInput	= 0;
	bCapturingJoystickInput = 1;
	bLockingMouseToWindow	= 0;

	Minimized				= 0;
	Maximized				= 0;
	Resizing				= 0;
	bPerformingSize			= FALSE;

	LastMouseXEventTime		= 0;
	LastMouseYEventTime		= 0;

	bSupportsIME			= TRUE;
	CurrentIMESize			= 0;

	Client->Viewports.AddItem(this);

	// if win positions are default, attempt to read from cmdline
	if (InPosX == -1)
	{
		Parse(appCmdLine(),TEXT("PosX="),InPosX);
	}
	if (InPosY == -1)
	{
		Parse(appCmdLine(),TEXT("PosY="),InPosY);
	}

	// Creates the viewport window.
	Resize(InSizeX,InSizeY,InFullscreen,InPosX,InPosY);

	// Set as active window.
#if PORT3240_TESTHOOKS
	if ( !appPort3240IsAutotest() )
#endif
	{
		::SetActiveWindow(Window);
	}

	// Set initial key state.
	for(UINT KeyIndex = 0;KeyIndex < 256;KeyIndex++)
	{
		if ( Client->KeyMapVirtualToName.HasKey((BYTE)KeyIndex) )
		{
			KeyStates[KeyIndex] = ::GetKeyState(KeyIndex) & 0x8000;
		}
	}
}

//
//	FWindowsViewport::~FWindowsViewport - retail 0x1093DC70 (FString + FViewport destructors only)
//
FWindowsViewport::~FWindowsViewport()
{
}

//
//	FWindowsViewport::Destroy - retail 0x10939870
//
void FWindowsViewport::Destroy()
{
	ViewportClient = NULL;

	// Destroy the IME context of the window.
	HIMC IMEContext = ImmGetContext(Window);
	if ( IMEContext )
	{
		ImmAssociateContext(Window,NULL);
		ImmDestroyContext(IMEContext);
	}

	// Release the viewport RHI.
	UpdateViewportRHI(TRUE,0,0,FALSE);

	// Release the mouse capture.
	CaptureMouseInput(FALSE);

	// Destroy the viewport's window.
	DestroyWindow(Window);
}

//
//	FWindowsViewport::Resize - retail 0x1093A4C0
//
void FWindowsViewport::Resize(UINT NewSizeX,UINT NewSizeY,UBOOL NewFullscreen,INT InPosX, INT InPosY)
{
	VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize ( %d, %d, %d, %d, %d )"), NewSizeX, NewSizeY, InPosX, InPosY, NewFullscreen );

	if( bPerformingSize )
	{
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 1") );
		debugf(NAME_Error,TEXT("bPerformingSize == 1, FWindowsViewport::Resize"));
		appDebugBreak();
		return;
	}

	// This makes sure that the Play From Here window in the editor can't go fullscreen
	if (NewFullscreen && appStricmp(*Name, PLAYWORLD_VIEWPORT_NAME) == 0)
	{
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 2") );
		return;
	}

	if ( GIsGame )
	{
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 3") );
		::InvalidateRect( NULL, NULL, TRUE );
	}

#if PORT3240_TESTHOOKS
	// autotest: the window is never fullscreen (it must never take over the user's display)
	const UBOOL bAutotest = appPort3240IsAutotest();
	if ( bAutotest )
	{
		NewFullscreen = FALSE;
	}
#endif

	bPerformingSize = TRUE;

	// Make sure we're using a supported fullscreen resolution.
	if ( NewFullscreen && !ParentWindow )
	{
		RHIGetSupportedResolution(NewSizeX,NewSizeY);
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 4, %d, %d"), NewSizeX, NewSizeY );
	}

	DWORD	WindowStyle;
	INT		PhysWidth		= NewSizeX;
	INT		PhysHeight		= NewSizeY;

	if( ParentWindow )
	{
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 5, %d, %d"), NewSizeX, NewSizeY );
		WindowStyle			= WS_CHILD | WS_CLIPSIBLINGS;
		NewFullscreen		= 0;
	}
	else
	{
		RECT WindowRect;
		WindowRect.left		= GViewportPosX;
		WindowRect.top		= GViewportPosY;
		WindowRect.right	= NewSizeX + GViewportPosX;
		WindowRect.bottom	= NewSizeY + GViewportPosY;

		// Figure out window style
		if (NewFullscreen)
		{
			WindowStyle		= WS_POPUP;
			WindowRect.left		= 0;
			WindowRect.top		= 0;
			WindowRect.right	= ::GetSystemMetrics( SM_CXSCREEN );
			WindowRect.bottom	= ::GetSystemMetrics( SM_CYSCREEN );
		}
		else if (GIsGame)
		{
			WindowStyle		= WS_OVERLAPPED | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_BORDER | WS_CAPTION;
		}
		else
		{
			WindowStyle		= WS_OVERLAPPED | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_THICKFRAME | WS_CAPTION;
		}

		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Style 1 %d"), WindowStyle );
		SetWindowLongX(Window, GWL_STYLE, WindowStyle);

		// Figure out physical window size we must specify to get appropriate client area.
		::AdjustWindowRect(&WindowRect,WindowStyle,0);
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Style 2 %d"), WindowStyle );
		PhysWidth			= WindowRect.right  - WindowRect.left;
		PhysHeight			= WindowRect.bottom - WindowRect.top;
		::SetWindowPos( Window, NULL, WindowRect.left, WindowRect.top, PhysWidth, PhysHeight, SWP_NOZORDER | SWP_NOSENDCHANGING );
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 6, %d, %d, %d, %d"), WindowRect.left, WindowRect.top, GViewportPosX, GViewportPosY );
	}

	if( Window )
	{
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Style 3 %d"), WindowStyle );
		SetWindowLongX(Window, GWL_STYLE, WindowStyle);
	}
	else
	{
		// Obtain width and height of primary monitor.
		INT ScreenWidth  = ::GetSystemMetrics( SM_CXSCREEN );
		INT ScreenHeight = ::GetSystemMetrics( SM_CYSCREEN );

		INT WindowPosX = InPosX;
		if (InPosX == -1)
		{
			if (!Parse(appCmdLine(), TEXT("WindowPosX="), WindowPosX))
			{
				WindowPosX = (ScreenWidth - PhysWidth) / 6;
			}
		}

		INT WindowPosY = InPosY;
		if (InPosY == -1)
		{
			if (!Parse(appCmdLine(), TEXT("WindowPosY="), WindowPosY))
			{
				WindowPosY = (ScreenHeight - PhysHeight) / 6;
			}
		}

#if PORT3240_TESTHOOKS
		// autotest: no taskbar button, never activated, off-screen
		DWORD WindowExStyle = WS_EX_APPWINDOW;
		if ( bAutotest && !ParentWindow )
		{
			WindowExStyle = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
			WindowPosX = -20000;
			WindowPosY = -20000;
		}
		Window = CreateWindowExX( WindowExStyle, *Client->WindowClassName, *Name, WindowStyle, WindowPosX, WindowPosY, PhysWidth, PhysHeight, ParentWindow, NULL, hInstance, this );
#else
		// Create the window
		Window = CreateWindowExX( WS_EX_APPWINDOW, *Client->WindowClassName, *Name, WindowStyle, WindowPosX, WindowPosY, PhysWidth, PhysHeight, ParentWindow, NULL, hInstance, this );
#endif
		verify( Window );
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 7, %d, %d, %d, %d"), WindowPosX, WindowPosY, PhysWidth, PhysHeight );
	}

	// Initialize the viewport's render device.
	if( NewSizeX )
	{
		if( !NewSizeY )
		{
			// #19088: when all viewports are destroyed the D3D device would be freed; D3D does not handle zero height.
			NewSizeY = 1;
			UpdateViewportRHI(FALSE,NewSizeX,NewSizeY,NewFullscreen);
			VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 9, %d, %d"), NewSizeX, NewSizeY );
		}
		else
		{
			UpdateViewportRHI(FALSE,NewSizeX,NewSizeY,NewFullscreen);
			VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 8, %d, %d"), NewSizeX, NewSizeY );
		}
	}
	else if( NewSizeY )
	{
		NewSizeX = 1;
		UpdateViewportRHI(FALSE,NewSizeX,NewSizeY,NewFullscreen);
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 10, %d, %d"), NewSizeX, NewSizeY );
	}
	else
	{
		UpdateViewportRHI(TRUE,0,0,NewFullscreen);
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 11, %d, %d"), NewSizeX, NewSizeY );
	}

	if( !ParentWindow && !NewFullscreen )
	{
		RECT WindowRect;
		::GetWindowRect( Window, &WindowRect );

		// Clamp against the screen
		RECT ScreenRect;
		ScreenRect.left		= ::GetSystemMetrics( SM_XVIRTUALSCREEN );
		ScreenRect.top		= ::GetSystemMetrics( SM_YVIRTUALSCREEN );
		ScreenRect.right	= ::GetSystemMetrics( SM_CXVIRTUALSCREEN );
		ScreenRect.bottom	= ::GetSystemMetrics( SM_CYVIRTUALSCREEN );

		if( WindowRect.left >= ScreenRect.right-4 || WindowRect.left < ScreenRect.left - 4 )
		{
			WindowRect.left = ScreenRect.left;
		}
		if( WindowRect.top >= ScreenRect.bottom-4 || WindowRect.top < ScreenRect.top - 4 )
		{
			WindowRect.top = ScreenRect.top;
		}

		// Remember the position of the client area for the next resize (retail: window position + frame offset).
		GViewportPosY = WindowRect.top + 29;
		GViewportPosX = WindowRect.left + 3;
		::SetWindowPos( Window, NULL, WindowRect.left + 3, WindowRect.top + 29, PhysWidth, PhysHeight, SWP_NOZORDER | SWP_NOSENDCHANGING );
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 12, %d, %d, %d, %d"), WindowRect.left, WindowRect.top, PhysWidth, PhysHeight );

		if ( GIsGame )
		{
			::InvalidateRect( NULL, NULL, FALSE );
			VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 13") );
		}
	}

#if PORT3240_TESTHOOKS
	if ( bAutotest && !ParentWindow )
	{
		// never take focus or appear on screen: no taskbar button, bottom of the z-order, off-screen
		LONG ExStyle = GetWindowLongX(Window, GWL_EXSTYLE);
		SetWindowLongX(Window, GWL_EXSTYLE, (ExStyle & ~WS_EX_APPWINDOW) | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE);
		::SetWindowPos( Window, HWND_BOTTOM, -20000, -20000, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED );
		::ShowWindow( Window, SW_SHOWNOACTIVATE );
	}
	else
#endif
	{
		::ShowWindow( Window, SW_SHOW );
		::UpdateWindow( Window );
		::SetForegroundWindow( Window );
	}

	bPerformingSize = FALSE;
	VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== Resize : Step 14 End") );
}

//
//	FWindowsViewport::ShutdownAfterError - Minimalist shutdown. Retail 0x109399C0
//
void FWindowsViewport::ShutdownAfterError()
{
	if(Window)
	{
		::DestroyWindow(Window);
		Window = NULL;
	}
}

//
//	FWindowsViewport::CaptureMouseInput - retail 0x109399E0
//
UBOOL FWindowsViewport::CaptureMouseInput(UBOOL Capture,UBOOL bLockMouse/*=TRUE*/)
{
#if PORT3240_TESTHOOKS
	if ( appPort3240IsAutotest() )
	{
		bCapturingMouseInput = 0;
		return FALSE;
	}
#endif

	HWND FocusWindow = (IsFullscreen() || GIsGame) ? ::GetForegroundWindow() : ::GetFocus();
	Capture = Capture && FocusWindow == Window;
	bLockMouse = bLockMouse || IsFullscreen();

	if( !Capture )
	{
		if ( bCapturingMouseInput )
		{
			// turning off mouse capture
			bCapturingMouseInput = 0;
			::ReleaseCapture();
			::ClipCursor( NULL );

			// Show mouse cursor.
			while( ::ShowCursor(TRUE)<0 );
		}
		LockMouseToWindow( FALSE );
		return bCapturingMouseInput;
	}

	if( !bCapturingMouseInput )
	{
		// turning on mouse capture
		bCapturingMouseInput = 1;

		// Hide mouse cursor.
		while( ::ShowCursor(FALSE)>=0 );

		::SetCapture(Window);

		// Clip mouse to window.
		if ( bLockMouse )
		{
			LockMouseToWindow(TRUE);
		}

		// Clear mouse input buffer.
		UWindowsClient::DirectInput8Mouse->Unacquire();
		UWindowsClient::DirectInput8Mouse->SetCooperativeLevel(GetForegroundWindow(),DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
		if( SUCCEEDED( UWindowsClient::DirectInput8Mouse->Acquire() ) )
		{
			DIDEVICEOBJECTDATA	Event;
			DWORD				Elements = 1;
			while( SUCCEEDED( UWindowsClient::DirectInput8Mouse->GetDeviceData(sizeof(DIDEVICEOBJECTDATA),&Event,&Elements,0) ) && (Elements > 0) );
		}
	}

	LockMouseToWindow( bLockMouse );
	return bCapturingMouseInput;
}

//
//	FWindowsViewport::LockMouseToWindow - retail 0x10939B50
//
void FWindowsViewport::LockMouseToWindow(UBOOL bLock)
{
#if PORT3240_TESTHOOKS
	if ( appPort3240IsAutotest() )
	{
		return;		// never touch the user's cursor clip
	}
#endif
	if(bLock)
	{
		if(!bLockingMouseToWindow)
		{
			// Store the old cursor clip rectangle.
			::GetClipCursor(&PreCaptureCursorClipRect);

			RECT R;
			::GetClientRect( Window, &R );
			::MapWindowPoints( Window, NULL, (POINT*)&R, 2 );
			::ClipCursor(&R);

			bLockingMouseToWindow = TRUE;
			return;
		}
	}
	else if(bLockingMouseToWindow)
	{
		::ClipCursor( NULL );

		bLockingMouseToWindow = FALSE;
		return;
	}

	// Make REALLY sure Windows is set up the way bLockingMouseToWindow thinks.
	RECT WindowClipRect, ActualClipRect;
	::GetClientRect( Window, &WindowClipRect );
	::MapWindowPoints( Window, NULL, (POINT*)&WindowClipRect, 2 );
	::GetClipCursor(&ActualClipRect);
	if ( IsFullscreen() && bLock )
	{
		RECT FullscreenClipRect;
		FullscreenClipRect.left		= 0;
		FullscreenClipRect.top		= 0;
		FullscreenClipRect.right	= GetSizeX() - 5;
		FullscreenClipRect.bottom	= GetSizeY() - 5;
		::ClipCursor( &FullscreenClipRect );
	}
	else
	{
		UBOOL bIsLocked =
			(WindowClipRect.left == ActualClipRect.left) &&
			(WindowClipRect.top == ActualClipRect.top) &&
			(WindowClipRect.right == ActualClipRect.right) &&
			(WindowClipRect.bottom == ActualClipRect.bottom);
		if ( bIsLocked != bLockingMouseToWindow )
		{
			::ClipCursor( bLockingMouseToWindow ? &WindowClipRect : NULL );
		}
	}
}

//
//	FWindowsViewport::CaptureJoystickInput - retail 0x10939CC0
//
UBOOL FWindowsViewport::CaptureJoystickInput(UBOOL Capture)
{
	bCapturingJoystickInput	= Capture;

	return bCapturingJoystickInput;
}

//
//	FWindowsViewport::KeyState - retail 0x1093ACE0
//
UBOOL FWindowsViewport::KeyState(FName Key) const
{
	BYTE* VirtualKey = Client->KeyMapNameToVirtual.Find(Key);

	if( VirtualKey )
	{
		return ::GetKeyState(*VirtualKey) & 0x8000 ? TRUE : FALSE;
	}
	else
	{
		return 0;
	}
}

//
//	FWindowsViewport::GetMouseX - retail 0x10939CD0
//
INT FWindowsViewport::GetMouseX()
{
#if PORT3240_TESTHOOKS
	if ( appPort3240IsAutotest() ) return GPort3240AutotestMouse.X;
#endif
	POINT P;
	::GetCursorPos( &P );
	::ScreenToClient( Window, &P );
	return P.x;
}

//
//	FWindowsViewport::GetMouseY - retail 0x10939D00
//
INT FWindowsViewport::GetMouseY()
{
#if PORT3240_TESTHOOKS
	if ( appPort3240IsAutotest() ) return GPort3240AutotestMouse.Y;
#endif
	POINT P;
	::GetCursorPos( &P );
	::ScreenToClient( Window, &P );
	return P.y;
}

//
//	FWindowsViewport::GetMousePos - retail 0x10939D30
//
void FWindowsViewport::GetMousePos( FIntPoint& MousePosition )
{
#if PORT3240_TESTHOOKS
	if ( appPort3240IsAutotest() ) { MousePosition = GPort3240AutotestMouse; return; }
#endif
	POINT P;
	::GetCursorPos( &P );
	::ScreenToClient( Window, &P );
	MousePosition.X = P.x;
	MousePosition.Y = P.y;
}

//
//	FWindowsViewport::SetMouse - retail 0x10939D70
//
void FWindowsViewport::SetMouse(INT x, INT y)
{
#if PORT3240_TESTHOOKS
	if ( appPort3240IsAutotest() ) { return; }	// like the retail harness (SetCursorPos is a no-op there): only script move/click set the fake mouse
#endif
	POINT	P;
	P.x = x;
	P.y = y;
	::ClientToScreen(Window, &P);
	::SetCursorPos(P.x, P.y);
}

//
//	FWindowsViewport::InvalidateDisplay - retail 0x10939DB0
//
void FWindowsViewport::InvalidateDisplay()
{
	::InvalidateRect(Window,NULL,0);
}

//
//	FWindowsViewport::GetViewportFrame - retail 0x10939DD0
//
FViewportFrame* FWindowsViewport::GetViewportFrame()
{
	return ParentWindow ? NULL : this;
}

//
//	retail 0x10939E00 (FViewport vtable slot 27)
//
void FWindowsViewport::CancelIMEComposition()
{
	HIMC IMEContext = ImmGetContext(Window);
	if ( IMEContext )
	{
		ImmSetCompositionStringW(IMEContext, SCS_SETSTR, NULL, 0, NULL, 0);
		ImmReleaseContext(Window, IMEContext);
	}
	GIMEIgnoreComposition = TRUE;
}

/**
 * Helper structure for keeping track of polled mouse events.
 */
struct FMouseEvent
{
	/**
	 * Constructor, initializing all member variables to passed in ones.
	 *
	 * @param InTimeStamp	Time stamp of event
	 * @param InDelta		Movement delta of event
	 */
	FMouseEvent( DWORD InTimeStamp, INT InDelta )
	:	TimeStamp( InTimeStamp )
	,	Delta( InDelta )
	{}
	/** Time stamp of event in ms (arbitrarily based) */
	DWORD	TimeStamp;
	/** Movement delta of event */
	INT		Delta;
};


//
//	FWindowsViewport::ProcessInput - retail 0x1093B390
//
void FWindowsViewport::ProcessInput( FLOAT DeltaTime )
{
#if PORT3240_TESTHOOKS
	if ( appPort3240IsAutotest() )
	{
		// script input only (no DirectInput mouse, joysticks or GetKeyState polling)
		if ( ViewportClient )
		{
			appPort3240AutotestTick( this, ViewportClient, DeltaTime );
		}
		return;
	}
#endif

	// Retail: nothing is polled while the engine loop's message-pump timer is active, while the cursor is not over the client
	// area (last WM_NCHITTEST) or while there is no viewport client.
	if( GPort3240EngineLoopTimerActive == TRUE || GPort3240LastNCHitTest != HTCLIENT || !ViewportClient )
	{
		return;
	}

	HWND FocusWindow = ::GetFocus();

	// Process mouse input.

	if( bCapturingMouseInput || ViewportClient->RequiresUncapturedAxisInput() )
	{
		// Focus issues with Viewports: Force mouse input
		UWindowsClient::DirectInput8Mouse->Unacquire();
		UWindowsClient::DirectInput8Mouse->SetCooperativeLevel(GetForegroundWindow(),DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
		if( SUCCEEDED( UWindowsClient::DirectInput8Mouse->Acquire() ) )
		{
			UWindowsClient::DirectInput8Mouse->Poll();

			TArray<FMouseEvent>	MouseXEvents;
			TArray<FMouseEvent>	MouseYEvents;
			DIDEVICEOBJECTDATA	Event;
			DWORD				Elements = 1;
			while( SUCCEEDED( UWindowsClient::DirectInput8Mouse->GetDeviceData(sizeof(DIDEVICEOBJECTDATA),&Event,&Elements,0) ) && (Elements > 0) )
			{
				switch( Event.dwOfs )
				{
				case DIMOFS_X:
					{
						MouseXEvents.AddItem( FMouseEvent( Event.dwTimeStamp, (INT)Event.dwData ) );
						bMouseHasMoved = 1;
						break;
					}
				case DIMOFS_Y:
					{
						MouseYEvents.AddItem( FMouseEvent( Event.dwTimeStamp, -(INT)Event.dwData ) );
						bMouseHasMoved = 1;
						break;
					}
				case DIMOFS_Z:
					if ( bCapturingMouseInput )
					{
						if( ((INT)Event.dwData) < 0 )
						{
							ViewportClient->InputKey(this,0,KEY_MouseScrollDown,IE_Pressed);
							ViewportClient->InputKey(this,0,KEY_MouseScrollDown,IE_Released);
						}
						else if( ((INT)Event.dwData) > 0)
						{
							ViewportClient->InputKey(this,0,KEY_MouseScrollUp,IE_Pressed);
							ViewportClient->InputKey(this,0,KEY_MouseScrollUp,IE_Released);
						}
						break;
					}
				default:
					break;
				}
			}

			// Route mouse events to input.
			for( INT EventIndex=0; EventIndex<MouseXEvents.Num(); EventIndex++ )
			{
				FMouseEvent MouseEvent	= MouseXEvents( EventIndex );
				DWORD		DeltaTicks	= MouseEvent.TimeStamp - LastMouseXEventTime;
				ViewportClient->InputAxis( this, 0, KEY_MouseX, (FLOAT)MouseEvent.Delta, (FLOAT)((DOUBLE)DeltaTicks * 0.001) );
				LastMouseXEventTime = MouseEvent.TimeStamp;
			}
			for( INT EventIndex=0; EventIndex<MouseYEvents.Num(); EventIndex++ )
			{
				FMouseEvent MouseEvent	= MouseYEvents( EventIndex );
				DWORD		DeltaTicks	= MouseEvent.TimeStamp - LastMouseYEventTime;
				ViewportClient->InputAxis( this, 0, KEY_MouseY, (FLOAT)MouseEvent.Delta, (FLOAT)((DOUBLE)DeltaTicks * 0.001) );
				LastMouseYEventTime = MouseEvent.TimeStamp;
			}
		}
	}

	if( (bCapturingJoystickInput || ViewportClient->RequiresUncapturedAxisInput()) && FocusWindow == Window )
	{
		for(INT JoystickIndex = 0;JoystickIndex < UWindowsClient::Joysticks.Num();JoystickIndex++)
		{
			DIJOYSTATE2 State;
			XINPUT_STATE XIstate;
			FJoystickInfo& JoystickInfo = UWindowsClient::Joysticks(JoystickIndex);
			UBOOL bIsConnected = FALSE;

			ZeroMemory( &XIstate, sizeof(XIstate) );
			ZeroMemory( &State, sizeof(State) );

			if ( JoystickInfo.DirectInput8Joystick )
			{
				// Focus issues with Viewports: Force gamepad input
				JoystickInfo.DirectInput8Joystick->Unacquire();
				JoystickInfo.DirectInput8Joystick->SetCooperativeLevel(GetForegroundWindow(),DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
				bIsConnected = ( SUCCEEDED(JoystickInfo.DirectInput8Joystick->Acquire()) && SUCCEEDED(JoystickInfo.DirectInput8Joystick->Poll()) );
				if( bIsConnected && SUCCEEDED(JoystickInfo.DirectInput8Joystick->GetDeviceState(sizeof(DIJOYSTATE2), &State)) )
				{
					// Store state
					JoystickInfo.PreviousState = State;
				}
				else
				{
					// if failed to get device state, use previous one.
					State = JoystickInfo.PreviousState;
				}
			}
			else if ( JoystickIndex < JOYSTICK_NUM_XINPUT_CONTROLLERS )
			{
				// Simply get the state of the controller from XInput.
				bIsConnected = ( XInputGetState( JoystickIndex, &XIstate ) == ERROR_SUCCESS ) ? TRUE : FALSE;
			}

			if ( bIsConnected )
			{
				// see the UWindowsClient::UWindowsClient calls for which slots in this array map to which names
				// 1 means pressed, 0 means not pressed
				UBOOL CurrentStates[MAX_JOYSTICK_BUTTONS] = {0};

				if( JoystickInfo.JoystickType == JOYSTICK_Xbox_Type_S )
				{
					// record our current button pressed state
					for (INT ButtonIndex = 0; ButtonIndex < 12; ButtonIndex++)
					{
						CurrentStates[ButtonIndex] = State.rgbButtons[ButtonIndex];
					}
					CurrentStates[12] = State.rgdwPOV[0] == 0;
					CurrentStates[13] = State.rgdwPOV[0] == 18000;
					CurrentStates[14] = State.rgdwPOV[0] == 27000;
					CurrentStates[15] = State.rgdwPOV[0] == 9000;

					// Axis, convert range 0..65536 set up in EnumAxesCallback to +/- 1.
					ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_LeftX	, (State.lX  - 32768.f) / 32768.f, DeltaTime, TRUE );
					ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_LeftY	, -(State.lY  - 32768.f) / 32768.f, DeltaTime, TRUE );
					ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_RightX	, (State.lRx - 32768.f) / 32768.f, DeltaTime, TRUE );
					ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_RightY	, (State.lRy - 32768.f) / 32768.f, DeltaTime, TRUE );
				}
				// Support X360 controller
				else if( JoystickInfo.JoystickType == JOYSTICK_X360 )
				{
					CurrentStates[Client->X360ToXboxControllerMapping[0]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_A;
					CurrentStates[Client->X360ToXboxControllerMapping[1]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_B;
					CurrentStates[Client->X360ToXboxControllerMapping[2]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_X;
					CurrentStates[Client->X360ToXboxControllerMapping[3]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_Y;
					CurrentStates[Client->X360ToXboxControllerMapping[4]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER;
					CurrentStates[Client->X360ToXboxControllerMapping[5]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER;
					CurrentStates[Client->X360ToXboxControllerMapping[6]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_BACK;
					CurrentStates[Client->X360ToXboxControllerMapping[7]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_START;
					CurrentStates[Client->X360ToXboxControllerMapping[8]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_LEFT_THUMB;
					CurrentStates[Client->X360ToXboxControllerMapping[9]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_RIGHT_THUMB;

					CurrentStates[Client->X360ToXboxControllerMapping[10]] = XIstate.Gamepad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
					CurrentStates[Client->X360ToXboxControllerMapping[11]] = XIstate.Gamepad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD;

					// record our current button pressed state
					CurrentStates[Client->X360ToXboxControllerMapping[12]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_UP;
					CurrentStates[Client->X360ToXboxControllerMapping[13]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN;
					CurrentStates[Client->X360ToXboxControllerMapping[14]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT;
					CurrentStates[Client->X360ToXboxControllerMapping[15]] = XIstate.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT;

					// Axis, convert range -32768..+32767 set up in EnumAxesCallback to +/- 1.
					ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_LeftX	, XIstate.Gamepad.sThumbLX / 32768.f, DeltaTime, TRUE );
					ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_LeftY	, XIstate.Gamepad.sThumbLY / 32768.f, DeltaTime, TRUE );
					ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_RightX, XIstate.Gamepad.sThumbRX / 32768.f, DeltaTime, TRUE );
					// this needs to be inverted as the XboxTypeS axis are flipped from the "norm"
					ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_RightY, -XIstate.Gamepad.sThumbRY / 32768.f, DeltaTime, TRUE );

					// Now update any waveform data
					UForceFeedbackManager* Manager = ViewportClient->GetForceFeedbackManager(JoystickIndex);
					if (Manager != NULL)
					{
						Manager->ApplyForceFeedback(JoystickIndex,DeltaTime);
					}
				}
				else if( JoystickInfo.JoystickType == JOYSTICK_PS2_Old_Converter || JoystickInfo.JoystickType == JOYSTICK_PS2_New_Converter )
				{
					// PS2 controller has to be mapped funny, since we use Xbox button mapping below
					for (INT ButtonIndex = 0; ButtonIndex < 12; ButtonIndex++)
					{
						CurrentStates[Client->PS2ToXboxControllerMapping[ButtonIndex]] = State.rgbButtons[ButtonIndex];
					}

					CurrentStates[12] = State.rgdwPOV[0] == 0;
					CurrentStates[13] = State.rgdwPOV[0] == 18000;
					CurrentStates[14] = State.rgdwPOV[0] == 27000;
					CurrentStates[15] = State.rgdwPOV[0] == 9000;

					// Axis, convert range 0..65536 set up in EnumAxesCallback to +/- 1.
					// Retail 0x1093BDF0..: the axes are taken from different DIJOYSTATE2 fields than the Gears code (lZ for LeftY,
					// first slider / lZ for the old converter's right stick, lRx / lRz for the new one).
					ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_LeftX			, (State.lX  - 32768.f) / 32768.f, DeltaTime, TRUE );
					ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_LeftY			, (State.lZ  - 32768.f) / 32768.f, DeltaTime, TRUE );
					if( JoystickInfo.JoystickType == JOYSTICK_PS2_Old_Converter )
					{
						ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_RightX, (State.rglSlider[0] - 32768.f) / 32768.f, DeltaTime, TRUE );
						ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_RightY, (State.lZ  - 32768.f) / 32768.f, DeltaTime, TRUE );
					}
					else
					{
						ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_RightX, (State.lRx - 32768.f) / 32768.f, DeltaTime, TRUE );
						ViewportClient->InputAxis( this, JoystickInfo.ControllerId, KEY_XboxTypeS_RightY, (State.lRz - 32768.f) / 32768.f, DeltaTime, TRUE );
					}
				}

				const DOUBLE CurrentTime = appSeconds();

				// Buttons (treated as digital buttons).
				for (INT ButtonIndex = 0; ButtonIndex < MAX_JOYSTICK_BUTTONS; ButtonIndex++)
				{
					if (CurrentStates[ButtonIndex] != JoystickInfo.JoyStates[ButtonIndex])
					{
						ViewportClient->InputKey(this, JoystickInfo.ControllerId, Client->JoyNames[ButtonIndex], CurrentStates[ButtonIndex] ? IE_Pressed : IE_Released, 1.f, TRUE );
						if ( CurrentStates[ButtonIndex] != 0 )
						{
							// this button was pressed - set the button's NextRepeatTime to the InitialButtonRepeatDelay
							JoystickInfo.NextRepeatTime[ButtonIndex] = CurrentTime + Client->InitialButtonRepeatDelay;
						}
					}
					else if ( CurrentStates[ButtonIndex] != 0 && JoystickInfo.NextRepeatTime[ButtonIndex] <= CurrentTime )
					{
						// it is time to generate an IE_Repeat event for this joystick button
						ViewportClient->InputKey(this, JoystickInfo.ControllerId, Client->JoyNames[ButtonIndex], IE_Repeat, 1.f, TRUE );

						// set the button's NextRepeatTime to the ButtonRepeatDelay
						JoystickInfo.NextRepeatTime[ButtonIndex] = CurrentTime + Client->ButtonRepeatDelay;
					}
				}

				// update last frames state
				appMemcpy(JoystickInfo.JoyStates, CurrentStates, sizeof(JoystickInfo.JoyStates));
			}
		}
	}

	// Process keyboard input.

	for( UINT KeyIndex = 0;KeyIndex < 256;KeyIndex++ )
	{
		FName* KeyName = Client->KeyMapVirtualToName.Find((BYTE)KeyIndex);

		if(  KeyName )
		{
			UBOOL NewKeyState = ::GetKeyState(KeyIndex) & 0x8000;

			// wxWindows does not let you tell the left and right shift apart, so the problem is pressing the right shift
			// results in a left shift event. Then this code looks to see if left shift is down, and it isn't, so it calls
			// a Released event straight away. This code means that both shift have to be up to generate a Release event.
			if(KeyIndex == VK_RSHIFT)
			{
				NewKeyState = NewKeyState || ::GetKeyState(VK_LSHIFT) & 0x8000;
			}
			else if(KeyIndex == VK_LSHIFT)
			{
				NewKeyState = NewKeyState || ::GetKeyState(VK_RSHIFT) & 0x8000;
			}

			if (*KeyName != KEY_LeftMouseButton
			&&  *KeyName != KEY_RightMouseButton
			&&  *KeyName != KEY_MiddleMouseButton
			&&	*KeyName != KEY_ThumbMouseButton)
			{
				if( !NewKeyState && KeyStates[KeyIndex] )
				{
					ViewportClient->InputKey(this,0,*KeyName,IE_Released);
					KeyStates[KeyIndex] = 0;
				}
			}
			else if ( GIsGame && KeyStates[KeyIndex] )
			{
				ViewportClient->InputKey(this, 0, *KeyName, IE_Repeat);
			}
		}
	}

	// Make sure the window has an IME context (retail creates one when it has none) and remember whether it has one.
	HIMC IMEContext = ImmGetContext(Window);
	if ( IMEContext )
	{
		ImmReleaseContext(Window,IMEContext);
	}
	else
	{
		IMEContext = ImmCreateContext();
		if ( IMEContext )
		{
			ImmAssociateContext(Window,IMEContext);
		}
	}
	bSupportsIME = IMEContext != NULL;
}

//
//	FWindowsViewport::HandlePossibleSizeChange - retail 0x1093AD20
//
void FWindowsViewport::HandlePossibleSizeChange( UBOOL bReposition )
{
	if ( bReposition )
	{
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== HandlePossibleSizeChange : %d, %d, %d, %d"), GViewportPosX, GViewportPosY, GetSizeX(), GetSizeY() );
		::SetWindowPos( Window, NULL, GViewportPosX, GViewportPosY, GetSizeX(), GetSizeY(), 0 );
	}

	RECT WindowClientRect;
	::GetClientRect( Window, &WindowClientRect );

	INT NewSizeX = WindowClientRect.right - WindowClientRect.left;
	INT NewSizeY = WindowClientRect.bottom - WindowClientRect.top;

	if(!IsFullscreen() && ((UINT)NewSizeX != GetSizeX() || (UINT)NewSizeY != GetSizeY()))
	{
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== HandlePossibleSizeChange : Resize( %d, %d, 0 )"), NewSizeX, NewSizeY );
		Resize( NewSizeX, NewSizeY, 0 );

		if(ViewportClient)
		{
			ViewportClient->ReceivedFocus(this);
		}
	}

	RECT WindowRect;
	::GetWindowRect( Window, &WindowRect );
	GViewportPosY = WindowRect.top;
	GViewportPosX = WindowRect.left;
	VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== HandlePossibleSizeChange : ClientRect( %d, %d, %d, %d )"), WindowRect.left, WindowRect.right, WindowRect.top, WindowRect.bottom );
}

/** Helper class that sends the Pre/PostWindowsMessage callbacks around a message (retail 0x10939E40 / 0x10939E70). */
class FCallbackHelper
{
	FViewport* Viewport;
public:
	FCallbackHelper(FViewport* InViewport, UINT InMessage)
	:	Viewport( InViewport )
	{
		GCallbackEvent->Send( CALLBACK_PreWindowsMessage, Viewport, InMessage );
	}
	~FCallbackHelper()
	{
		GCallbackEvent->Send( CALLBACK_PostWindowsMessage, Viewport, 0 );
	}
};

/** Retail's mapping of VK_PROCESSKEY (IME) back to the key the scan code stands for (num pad keys when not extended). */
static UINT MapIMEProcessKey( LONG lParam )
{
	INT ScanCode = (lParam >> 16) & 0x1FF;
	UINT KeyCode = MapVirtualKeyW( (BYTE)ScanCode, MAPVK_VSC_TO_VK );
	UBOOL bExtended = (ScanCode & 0x100) != 0;
	switch( KeyCode )
	{
	case VK_PRIOR:	return bExtended ? VK_PRIOR  : VK_NUMPAD9;
	case VK_NEXT:	return bExtended ? VK_NEXT   : VK_NUMPAD3;
	case VK_END:	return bExtended ? VK_END    : VK_NUMPAD1;
	case VK_HOME:	return bExtended ? VK_HOME   : VK_NUMPAD7;
	case VK_LEFT:	return bExtended ? VK_LEFT   : VK_NUMPAD4;
	case VK_UP:		return bExtended ? VK_UP     : VK_NUMPAD8;
	case VK_RIGHT:	return bExtended ? VK_RIGHT  : VK_NUMPAD6;
	case VK_DOWN:	return bExtended ? VK_DOWN   : VK_NUMPAD2;
	case VK_INSERT:	return bExtended ? VK_INSERT : VK_NUMPAD0;
	}
	return KeyCode;
}

//
//	FWindowsViewport::ViewportWndProc - Main viewport window function. Retail 0x1093C310
//
LONG FWindowsViewport::ViewportWndProc( UINT Message, UINT wParam, LONG lParam )
{
	// Process any enqueued UpdateModifierState requests.
	if ( bUpdateModifierStateEnqueued )
	{
		UpdateModifierState();
	}

	if( !Client->ProcessWindowsMessages || Client->Viewports.FindItemIndex(this) == INDEX_NONE )
	{
		return DefWindowProcX(Window,Message,wParam,lParam);
	}

	switch(Message)
	{
	case WM_DESTROY:
		Window = NULL;
		return 0;

	case WM_SIZE:
		VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== WM_SIZE Step 1") );
		if ( !bPerformingSize )
		{
			if(bCapturingMouseInput)
			{
				CaptureMouseInput(FALSE);
				CaptureMouseInput(TRUE);
			}
			switch( wParam )
			{
			case SIZE_MINIMIZED:
				// Show mouse cursor if we're being minimized.
				CaptureMouseInput( FALSE );
				Minimized = true;
				Maximized = false;
				VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== WM_SIZE Step 2") );
				break;
			case SIZE_MAXIMIZED:
				Minimized = false;
				Maximized = true;
				VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== WM_SIZE Step 3") );
				break;
			case SIZE_RESTORED:
				if( Maximized )
				{
					Maximized = false;
					HandlePossibleSizeChange( FALSE );
					VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== WM_SIZE Step 4") );
				}
				else if( Minimized )
				{
					Minimized = false;
					HandlePossibleSizeChange( FALSE );
					VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== WM_SIZE Step 5") );
				}
				else if( !Resizing )
				{
					if( GIsEditor )
					{
						HandlePossibleSizeChange( GIsGame );
					}
					VIEWPORT_RESIZE_LOG( TEXT(" ==== ViewportResize ==== WM_SIZE Step 6") );
				}
				break;
			}
		}
		return DefWindowProcX(Window,Message,wParam,lParam);

	case WM_SETFOCUS:
		UWindowsClient::DirectInput8Mouse->Unacquire();
		UWindowsClient::DirectInput8Mouse->SetCooperativeLevel(Window,DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
		for(INT JoystickIndex = 0;JoystickIndex < UWindowsClient::Joysticks.Num();JoystickIndex++)
		{
			FJoystickInfo& JoystickInfo = UWindowsClient::Joysticks(JoystickIndex);
			if ( JoystickInfo.DirectInput8Joystick )
			{
				JoystickInfo.DirectInput8Joystick->Unacquire();
				JoystickInfo.DirectInput8Joystick->SetCooperativeLevel(Window,DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
			}
		}
		if(ViewportClient && !PreventCapture)
		{
			ViewportClient->ReceivedFocus(this);
		}
		UpdateModifierState();
		return 0;

	case WM_KILLFOCUS:
		if(ViewportClient)
		{
			ViewportClient->LostFocus(this);
		}
		return 0;

	case WM_PAINT:
		if(ViewportClient)
		{
			ViewportClient->RedrawRequested(this);
		}
		return DefWindowProcX(Window,Message,wParam,lParam);

	case WM_CLOSE:
		if(ViewportClient)
		{
			ViewportClient->CloseRequested(this);
		}
		return 0;

	case WM_ERASEBKGND:
		return 1;

	case WM_SETCURSOR:
		{
			if( IsFullscreen() )
			{
				SetCursor( NULL );
				return 1;
			}

			INT MouseX = GetMouseX();
			INT MouseY = GetMouseY();
			RECT ClientRect;
			::GetClientRect( Window, &ClientRect );

			EMouseCursor Cursor = MC_Arrow;
			if(ViewportClient)
			{
				Cursor = ViewportClient->GetCursor(this,MouseX,MouseY);
				if ( Cursor == MC_None )
				{
					SetCursor(NULL);
					return 1;
				}
				else if(Cursor == MC_NoChange)
				{
					// Intentionally do not set the cursor.
					return 1;
				}
			}

			LPCWSTR	CursorResource = IDC_ARROW;
			switch(Cursor)
			{
			case MC_Arrow:				CursorResource = IDC_ARROW; break;
			case MC_Cross:				CursorResource = IDC_CROSS; break;
			case MC_SizeAll:			CursorResource = IDC_SIZEALL; break;
			case MC_SizeUpRightDownLeft:CursorResource = IDC_SIZENESW; break;
			case MC_SizeUpLeftDownRight:CursorResource = IDC_SIZENWSE; break;
			case MC_SizeLeftRight:		CursorResource = IDC_SIZEWE; break;
			case MC_SizeUpDown:			CursorResource = IDC_SIZENS; break;
			case MC_Hand:				CursorResource = IDC_HAND; break;
			};
			::SetCursor(::LoadCursorW(NULL,CursorResource));
			return 1;
		}

	case WM_MOUSEACTIVATE:
		if(LOWORD(lParam) != HTCLIENT)
		{
			// The activation was the result of a mouse click outside of the client area of the window.
			// Prevent the mouse from being captured to allow the user to drag the window around.
			PreventCapture = 1;
		}
		return MA_ACTIVATE;

	case WM_GETMINMAXINFO:
		((MINMAXINFO*)lParam)->ptMinTrackSize.x = 160;
		((MINMAXINFO*)lParam)->ptMinTrackSize.y = 120;
		return DefWindowProcX(Window,Message,wParam,lParam);

	case WM_POWER:
		if( PWR_SUSPENDREQUEST == wParam )
		{
			debugf( NAME_Log, TEXT("Received WM_POWER suspend") );
			return PWR_FAIL;
		}
		debugf( NAME_Log, TEXT("Received WM_POWER") );
		return DefWindowProcX(Window,Message,wParam,lParam);

	case WM_DISPLAYCHANGE:
		if(bCapturingMouseInput)
		{
			CaptureMouseInput(FALSE);
			CaptureMouseInput(TRUE);
		}
		return 0;

	case WM_NCHITTEST:
		// Prevent the user from selecting the menu in fullscreen mode.
		if( IsFullscreen() )
		{
			return HTCLIENT;
		}
		GPort3240LastNCHitTest = DefWindowProcX((HWND)GetWindow(),Message,wParam,lParam);
		return GPort3240LastNCHitTest;

	case WM_GETDLGCODE:
		return DLGC_WANTALLKEYS;

	case WM_NCMOUSEMOVE:
		// The mouse is above the client area (title bar) when its client Y is negative.
		if( IsFullscreen() )
		{
			return HTCLIENT;
		}
		if( GetMouseY() < 0 )
		{
			GPort3240LastNCHitTest = HTCAPTION;
		}
		return GPort3240LastNCHitTest;

	case WM_IME_COMPOSITION:
		{
			if ( GIMEIgnoreComposition
			||	::GetKeyState(VK_LEFT) < 0 || ::GetKeyState(VK_RIGHT) < 0 || ::GetKeyState(VK_UP) < 0 || ::GetKeyState(VK_DOWN) < 0
			||	::GetKeyState(VK_HOME) < 0 || ::GetKeyState(VK_END) < 0 || ::GetKeyState(VK_TAB) < 0 || ::GetKeyState(VK_RETURN) < 0 )
			{
				CurrentIMESize = 0;
				return 0;
			}
			else if ( lParam & GCS_RESULTSTR )
			{
				HIMC IMEContext = ImmGetContext(Window);
				if ( !IMEContext )
				{
					appErrorf( TEXT("No IME context") );
				}
				LONG StringBytes = ImmGetCompositionStringW(IMEContext, GCS_RESULTSTR, NULL, 0);
				TCHAR* CompositionString = (TCHAR*)appMalloc( sizeof(TCHAR) * (StringBytes + 1) );
				appMemzero( CompositionString, sizeof(TCHAR) * (StringBytes + 1) );
				INT NumChars = ImmGetCompositionStringW(IMEContext, GCS_RESULTSTR, CompositionString, StringBytes) / sizeof(TCHAR);

				// remove the characters of the composition that was displayed so far
				for ( INT i = 0; i < CurrentIMESize; i++ )
				{
					ViewportClient->InputChar(this, 0, 8);
				}
				for ( INT i = 0; i < NumChars; i++ )
				{
					if ( ViewportClient )
					{
						ViewportClient->InputChar(this, 0, CompositionString[i]);
					}
				}
				appFree( CompositionString );
				ImmReleaseContext(Window, IMEContext);
				CurrentIMESize = 0;
				return 0;
			}
			else if ( lParam & GCS_COMPSTR )
			{
				HIMC IMEContext = ImmGetContext(Window);
				if ( !IMEContext )
				{
					appErrorf( TEXT("No IME context") );
				}
				LONG StringBytes = ImmGetCompositionStringW(IMEContext, GCS_COMPSTR, NULL, 0);
				TCHAR* CompositionString = (TCHAR*)appMalloc( sizeof(TCHAR) * (StringBytes + 1) );
				appMemzero( CompositionString, sizeof(TCHAR) * (StringBytes + 1) );
				INT NumChars = ImmGetCompositionStringW(IMEContext, GCS_COMPSTR, CompositionString, StringBytes) / sizeof(TCHAR);

				for ( INT i = 0; i < CurrentIMESize; i++ )
				{
					ViewportClient->InputChar(this, 0, 8);
				}
				for ( INT i = 0; i < NumChars; i++ )
				{
					if ( ViewportClient )
					{
						ViewportClient->InputChar(this, 0, CompositionString[i]);
					}
				}
				appFree( CompositionString );
				ImmReleaseContext(Window, IMEContext);
				CurrentIMESize = NumChars;
				return 0;
			}
			return DefWindowProcX(Window,WM_IME_COMPOSITION,wParam,lParam);
		}

	case WM_KEYDOWN:
	case WM_SYSKEYDOWN:
		{
			FCallbackHelper CallbackHelper(this, Message);

			// Distinguish between left/right control/shift/alt.
			UBOOL ExtendedKey = (lParam & (1 << 24)) != 0;
			UINT KeyCode = wParam;
			switch( wParam )
			{
			case VK_SHIFT:		KeyCode = (::GetKeyState(VK_RSHIFT) & 0x8000) ? VK_RSHIFT : VK_LSHIFT; break;
			case VK_CONTROL:	KeyCode = ExtendedKey ? VK_RCONTROL : VK_LCONTROL; break;
			case VK_MENU:		KeyCode = ExtendedKey ? VK_RMENU : VK_LMENU; break;
			}

			GIMEIgnoreComposition = FALSE;

			if ( KeyCode == VK_PROCESSKEY )
			{
				KeyCode = MapIMEProcessKey( lParam );
			}

			// Get key code.
			FName* Key = Client->KeyMapVirtualToName.Find((BYTE)KeyCode);
			if(!Key)
			{
				return DefWindowProcX(Window,Message,wParam,lParam);
			}

			// Update the cached key state.
			UBOOL OldKeyState = KeyStates[KeyCode];
			KeyStates[KeyCode] = TRUE;

			// Send key to input system.
			if( *Key==KEY_Enter && (::GetKeyState(VK_MENU) < 0) )
			{
				Resize(GetSizeX(),GetSizeY(),!IsFullscreen());
				CaptureMouseInput(TRUE);
				return 0;
			}
			if( !ViewportClient )
			{
				return 0;
			}
			return ViewportClient->InputKey(this,0,*Key,OldKeyState ? IE_Repeat : IE_Pressed) ? 0 : 1;
		}

	case WM_KEYUP:
	case WM_SYSKEYUP:
		{
			FCallbackHelper CallbackHelper(this, Message);

			// Distinguish between left/right control/shift/alt.
			UBOOL ExtendedKey = (lParam & (1 << 24)) != 0;
			UINT KeyCode = wParam;
			switch( wParam )
			{
			case VK_SHIFT:
				KeyCode = ( (::GetKeyState(VK_RSHIFT) < 0) || !KeyStates[VK_RSHIFT] ) ? VK_LSHIFT : VK_RSHIFT;
				break;
			case VK_CONTROL:	KeyCode = ExtendedKey ? VK_RCONTROL : VK_LCONTROL; break;
			case VK_MENU:		KeyCode = ExtendedKey ? VK_RMENU : VK_LMENU; break;
			}

			if ( KeyCode == VK_PROCESSKEY )
			{
				KeyCode = MapIMEProcessKey( lParam );
			}

			// Get key code.
			FName* Key = Client->KeyMapVirtualToName.Find((BYTE)KeyCode);
			if( !Key )
			{
				return DefWindowProcX(Window,Message,wParam,lParam);
			}

			// The print screen key only sends a key up message.
			if( KeyCode == VK_SNAPSHOT && ViewportClient )
			{
				ViewportClient->InputKey(this,0,*Key,IE_Pressed);
			}

			// Update the cached key state.
			KeyStates[KeyCode] = FALSE;

			// Send key to input system.
			if( !ViewportClient )
			{
				return 0;
			}
			return ViewportClient->InputKey(this,0,*Key,IE_Released) ? 0 : 1;
		}

	case WM_CHAR:
		{
			FCallbackHelper CallbackHelper(this, Message);

			if(ViewportClient)
			{
				ViewportClient->InputChar(this,0,(TCHAR)wParam);
			}
			return 0;
		}

	case WM_MOUSEMOVE:
		if( !bCapturingMouseInput )
		{
			FCallbackHelper CallbackHelper(this, Message);

			if(ViewportClient)
			{
				ViewportClient->MouseMove(this,(SHORT)LOWORD(lParam),(SHORT)HIWORD(lParam));
			}
			bMouseHasMoved = 1;
		}
		return DefWindowProcX(Window,Message,wParam,lParam);

	case WM_LBUTTONDOWN:
	case WM_RBUTTONDOWN:
	case WM_MBUTTONDOWN:
	case WM_XBUTTONDOWN:
	case WM_LBUTTONUP:
	case WM_RBUTTONUP:
	case WM_MBUTTONUP:
	case WM_XBUTTONUP:
	case WM_LBUTTONDBLCLK:
	case WM_RBUTTONDBLCLK:
	case WM_MBUTTONDBLCLK:
	case WM_XBUTTONDBLCLK:
		{
			FCallbackHelper CallbackHelper(this, Message);

			FName Key;
			EInputEvent Event;
			switch( Message )
			{
			case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:	Key = KEY_LeftMouseButton; break;
			case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:	Key = KEY_RightMouseButton; break;
			case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK:	Key = KEY_MiddleMouseButton; break;
			default:														Key = KEY_ThumbMouseButton; break;
			}

			if( Message == WM_LBUTTONDOWN || Message == WM_RBUTTONDOWN || Message == WM_MBUTTONDOWN || Message == WM_XBUTTONDOWN )
			{
				Event = IE_Pressed;
				if ( Client )
				{
					BYTE* KeyIndex = Client->KeyMapNameToVirtual.Find(Key);
					if ( KeyIndex )
					{
						KeyStates[*KeyIndex] = TRUE;
					}
				}
				if(ViewportClient)
				{
					::SetFocus( Window );			// Focus issues with Viewports: Force focus on Window
					ViewportClient->InputKey(this,0,Key,Event);
				}
				bMouseHasMoved = 0;
			}
			else if( Message == WM_LBUTTONUP || Message == WM_RBUTTONUP || Message == WM_MBUTTONUP || Message == WM_XBUTTONUP )
			{
				Event = IE_Released;
				// allow mouse capture to resume after resizing
				PreventCapture = 0;
				if ( Client )
				{
					BYTE* KeyIndex = Client->KeyMapNameToVirtual.Find(Key);
					if ( KeyIndex )
					{
						KeyStates[*KeyIndex] = FALSE;
					}
				}
				if(ViewportClient)
				{
					ViewportClient->InputKey(this,0,Key,Event);
				}
			}
			else
			{
				Event = IE_DoubleClick;
				if(ViewportClient)
				{
					::SetFocus( Window );			// Focus issues with Viewports: Force focus on Window
					ViewportClient->InputKey(this,0,Key,Event);
				}
				bMouseHasMoved = 0;
			}
			return 0;
		}

	case WM_MOUSEWHEEL:
		if( !bCapturingMouseInput )
		{
			FCallbackHelper CallbackHelper(this, Message);

			if(ViewportClient)
			{
				SWORD zDelta = (SWORD)HIWORD(wParam);
				if(zDelta > 0)
				{
					ViewportClient->InputKey(this, 0, KEY_MouseScrollUp, IE_Pressed);
					ViewportClient->InputKey(this, 0, KEY_MouseScrollUp, IE_Released);
				}
				else if(zDelta < 0)
				{
					ViewportClient->InputKey(this, 0, KEY_MouseScrollDown, IE_Pressed);
					ViewportClient->InputKey(this, 0, KEY_MouseScrollDown, IE_Released);
				}
			}
		}
		return DefWindowProcX(Window,Message,wParam,lParam);

	case WM_SYSCOMMAND:
		// Prevent moving/sizing and power loss in fullscreen mode.
		switch( wParam & 0xfff0 )
		{
			case SC_SCREENSAVE:
				return 1;

			case SC_MOVE:
			case SC_SIZE:
			case SC_MAXIMIZE:
			case SC_KEYMENU:
			case SC_MONITORPOWER:
				if( IsFullscreen() )
					return 1;
				break;
			case SC_RESTORE:
				if( IsIconic(Window) )
				{
					::ShowWindow(Window,SW_RESTORE);
					return 0;
				}
		}
		return DefWindowProcX(Window,Message,wParam,lParam);

	case WM_SIZING:
		// Flush the rendering command queue to ensure that there aren't pending viewport draw commands for the old viewport size.
		FlushRenderingCommands();
		return DefWindowProcX(Window,Message,wParam,lParam);

	case WM_ENTERSIZEMOVE:
		Resizing = 1;
		CaptureMouseInput(FALSE);
		return DefWindowProcX(Window,Message,wParam,lParam);

	case WM_EXITSIZEMOVE:
		Resizing = 0;
		HandlePossibleSizeChange( FALSE );
		return DefWindowProcX(Window,Message,wParam,lParam);

	default:
		return DefWindowProcX(Window,Message,wParam,lParam);
	};
}

/*
 * Resends the state of the modifier keys (Ctrl, Shift, Alt).
 * Used when receiving focus, otherwise these keypresses may
 * be lost to some other process in the system. (retail 0x1093B1F0)
 */
void FWindowsViewport::UpdateModifierState()
{
	if ( GShouldEnqueueModifierStateUpdates )
	{
		bUpdateModifierStateEnqueued = TRUE;
	}
	else
	{
		// Clear any enqueued UpdateModifierState requests.
		bUpdateModifierStateEnqueued = FALSE;
		UpdateModifierState( VK_LCONTROL );
		UpdateModifierState( VK_RCONTROL );
		UpdateModifierState( VK_LSHIFT );
		UpdateModifierState( VK_RSHIFT );
		UpdateModifierState( VK_LMENU );
		UpdateModifierState( VK_RMENU );
	}
}

/*
 * Resends the state of the specified key to the viewport client. (retail 0x1093AE80)
 */
void FWindowsViewport::UpdateModifierState( INT VirtKey )
{
	if ( !ViewportClient || !Client )
	{
		return;
	}

	FName* Key = Client->KeyMapVirtualToName.Find( (BYTE)VirtKey );
	if (!Key)
	{
		return;
	}

	KeyStates[VirtKey] = FALSE;
	INT bDown = (::GetKeyState(VirtKey) & 0x8000) ? TRUE : FALSE;
	ViewportClient->InputKey(this, 0, *Key, bDown ? IE_Pressed : IE_Released );
}
