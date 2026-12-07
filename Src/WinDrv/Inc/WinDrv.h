/*=============================================================================
	WinDrv.h: Unreal Windows viewport and platform driver.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#ifndef _INC_WINDRV
#define _INC_WINDRV

#define WITH_PCCOMPAT 1//SHIPPING_PC_GAME

// PORT3240: compile-time switch for the in-process autotest hooks (Port3240_Autotest.cpp). With 0 WinDrv is exactly retail.

/**
 * The joystick support is hardcoded to either handle an Xbox 1 Type S controller or
 * a PlayStation 2 Dual Shock controller plugged into a PC.
 *
 * See http://www.redcl0ud.com/xbcd.html for Windows drivers for Xbox 1 Type S.
 */

/** This is how many joystick buttons are supported. Must be less than 256 */
#define MAX_JOYSTICK_BUTTONS		16

#define SAFE_RELEASE(p) { if(p) { (p)->Release(); (p)=NULL; } }

// Unreal includes.
#include "Engine.h"

// Windows includes.
#pragma pack (push,8)
#define DIRECTINPUT_VERSION 0x800
#include "../../../External/DirectX10/Include/dinput.h"
#include "../../../External/DirectX10/Include/xinput.h"
#pragma pack (pop)

// Forward declarations.
class FWindowsViewport;

/**
 * Joystick types supported by console controller emulation.	
 */
enum EJoystickType
{
	JOYSTICK_None,
	JOYSTICK_PS2_Old_Converter,
	JOYSTICK_PS2_New_Converter,
	JOYSTICK_X360,
	JOYSTICK_Xbox_Type_S
};

#define JOYSTICK_NUM_XINPUT_CONTROLLERS	4

/**
 * Information about a joystick.
 */
struct FJoystickInfo
{
	/** The DirectInput interface to this Joystick. NULL for XInput controllers or if it's unplugged. */
	LPDIRECTINPUTDEVICE8 DirectInput8Joystick;

	/** The joystick's type. */
	EJoystickType JoystickType;

	/** The joystick's controller ID. All XInput controllers are set to JOYSTICK_X360. */
	INT ControllerId;

	/** Last frame's joystick button states, so we only send events on edges */
	UBOOL JoyStates[MAX_JOYSTICK_BUTTONS];

	/** Next time a IE_Repeat event should be generated for each button */
	DOUBLE NextRepeatTime[MAX_JOYSTICK_BUTTONS];

	/** Store previous joy state. Sometimes DInput fails to query joystick, we don't want to have negative impacts such as zero acceleration */
	DIJOYSTATE2 PreviousState;

	/** Device GUID */
	GUID DeviceGUID;
};

//
//	UWindowsClient - Windows-specific client code.
//
class UWindowsClient : public UClient
{
	DECLARE_CLASS(UWindowsClient,UClient,CLASS_Transient|CLASS_Config,WinDrv)

	// Static variables.
	static TArray<FWindowsViewport*>	Viewports;
	static LPDIRECTINPUT8				DirectInput8;
	static LPDIRECTINPUTDEVICE8			DirectInput8Mouse;
	static TArray<FJoystickInfo>		Joysticks;

	// Variables.
	UEngine*							Engine;
	FString								WindowClassName;

	TMap<BYTE,FName>					KeyMapVirtualToName;
	TMap<FName,BYTE>					KeyMapNameToVirtual;

	/** A quick lookup to map PS2 controller button indices to Xbox controller button indices */
	BYTE					PS2ToXboxControllerMapping[MAX_JOYSTICK_BUTTONS];
	/** A quick lookup to map X360 XInput controller button indices to Xbox controller button indices */
	BYTE					X360ToXboxControllerMapping[MAX_JOYSTICK_BUTTONS];
	/** An array of FNames that are sent to the input system. Maps Xbox button indices to FNames */
	FName					JoyNames[MAX_JOYSTICK_BUTTONS];

	/** Whether attached viewports process windows messages or not */
	UBOOL								ProcessWindowsMessages;

	// Audio device.
	UClass*								AudioDeviceClass;
	UAudioDevice*						AudioDevice;

	// Accessibility shortcut keys. Retail 0x10938310 (ctor) reads the user's settings into the Startup* structs
	// (SPI_GETSTICKYKEYS / SPI_GETTOGGLEKEYS / SPI_GETFILTERKEYS, 0x10939038-0x10939052) for AllowAccessibilityShortcutKeys;
	// Init (0x109378E0) also saves the sticky keys in SavedStickyKeys and switches them off until shutdown.
	STICKYKEYS							StartupStickyKeys;		// +328
	TOGGLEKEYS							StartupToggleKeys;		// +336
	FILTERKEYS							StartupFilterKeys;		// +344
	STICKYKEYS							SavedStickyKeys;		// +368

	// Constructors.
	UWindowsClient();
	void StaticConstructor();

	// UObject interface.
	virtual void Serialize(FArchive& Ar);
	virtual void FinishDestroy();
	virtual void ShutdownAfterError();

	// UClient interface.
	virtual void Init(UEngine* InEngine);
	virtual void Tick( FLOAT DeltaTime );

	/**
	 * PC only, debugging only function to prevent the engine from reacting to OS messages. Used by e.g. the script
	 * debugger to avoid script being called from within message loop (input).
	 *
	 * @param InValue	If FALSE disallows OS message processing, otherwise allows OS message processing (default)
	 */
	virtual void AllowMessageProcessing( UBOOL InValue ) { ProcessWindowsMessages = InValue; }

	virtual FViewportFrame* CreateViewportFrame(FViewportClient* ViewportClient,const TCHAR* InName,UINT SizeX,UINT SizeY,UBOOL Fullscreen = 0);
	virtual FViewport* CreateWindowChildViewport(FViewportClient* ViewportClient,void* ParentWindow,UINT SizeX=0,UINT SizeY=0,INT InPosX = -1, INT InPosY = -1);
	virtual void CloseViewport(FViewport* Viewport);

	virtual class UAudioDevice* GetAudioDevice() { return AudioDevice; }
		
	/** Function to immediately stop any force feedback vibration that might be going on this frame. */
	virtual void ForceClearForceFeedback();

	/**
	 * Toggles accessibility shortcut keys on and off
	 * 
	 * @param State - TRUE to enable shortcuts, FALSE to disable
	 */
	void AllowAccessibilityShortcutKeys( UBOOL AllowKeys );

	/**
	 * Retrieves the name of the key mapped to the specified character code.
	 *
	 * @param	KeyCode	the key code to get the name for; should be the key's ANSI value
	 */
	virtual FName GetVirtualKeyName( INT KeyCode ) const;
	virtual void GetSupportedResolutions( TArray<FClientDisplayMode>& OutModes );	// PORT3240: slot 78


	// Window message handling.
	static LONG APIENTRY StaticWndProc( HWND hWnd, UINT Message, UINT wParam, LONG lParam );
};

/**
 * A Windows implementation of FViewport and FViewportFrame.
 */
class FWindowsViewport : public FViewportFrame, public FViewport
{
public:

	enum EForceCapture		{EC_ForceCapture};

	/**
	 * Minimal initialization constructor.
	 */
	FWindowsViewport(
		UWindowsClient* InClient,
		FViewportClient* InViewportClient,
		const TCHAR* InName,
		UINT InSizeX,
		UINT InSizeY,
		UBOOL InFullscreen,
		HWND InParentWindow,
		INT InPosX = -1,
		INT InPosY = -1
		);

	/** Destructor. */
	~FWindowsViewport();

	// FViewport interface.
	virtual void* GetWindow() { return Window; }

	virtual UBOOL CaptureMouseInput(UBOOL Capture,UBOOL bLockMouse=TRUE);
	virtual void LockMouseToWindow(UBOOL bLock);
	virtual UBOOL KeyState(FName Key) const;

	virtual UBOOL CaptureJoystickInput(UBOOL Capture);

	virtual INT GetMouseX();
	virtual INT GetMouseY();
	virtual void GetMousePos( FIntPoint& MousePosition );
	virtual void SetMouse(INT x, INT y);

	virtual UBOOL MouseHasMoved() { return bMouseHasMoved; }

	virtual void InvalidateDisplay();

	virtual FViewportFrame* GetViewportFrame();
	virtual void ProcessInput( FLOAT DeltaTime );

	// FViewportFrame interface.
	virtual FViewport* GetViewport() { return this; }
	virtual void Resize(UINT NewSizeX,UINT NewSizeY,UBOOL NewFullscreen,INT InPosX = -1, INT InPosY = -1);

	// FWindowsViewport interface.
	void Destroy();
	void ShutdownAfterError();	
	LONG ViewportWndProc(UINT Message,UINT wParam,LONG lParam);
	/** Retail 0x10939E00 (FViewport vtable slot 27): clears the IME composition string and flags that the next WM_IME_COMPOSITION is to be ignored. */
	virtual void CancelIMEComposition();

private:

	// Viewport state.
	UWindowsClient*			Client;
	HWND					Window,
							ParentWindow;

	FString					Name;

	UBOOL					Minimized;
	UBOOL					Maximized;
	UBOOL					Resizing;			// TRUE when the user is resizing by dragging
	UBOOL					PreventCapture;
	UBOOL					bPerformingSize;	// TRUE when the game is resizing insde Resize()

	UBOOL					KeyStates[256];
	UBOOL					bMouseHasMoved;

	// Info saved during captures and fullscreen sessions.
	POINT					PreCaptureMousePos;
	RECT					PreCaptureCursorClipRect;
	UBOOL					bCapturingMouseInput;
	UBOOL					bCapturingJoystickInput;
	UBOOL					bLockingMouseToWindow;

	/** Last time in ms (arbitrarily based) we received an input event for mouse x axis */
	DWORD					LastMouseXEventTime;
	/** Last time in ms (arbitrarily based) we received an input event for mouse y axis */
	DWORD					LastMouseYEventTime;

	/** If TRUE, an UpdateModifierState() is enqueued. */
	UBOOL					bUpdateModifierStateEnqueued;

#if WITH_IME
	/** Whether or not the OS supports IME */
	UBOOL					bSupportsIME;
	INT						CurrentIMESize;
#endif

	void	HandlePossibleSizeChange( UBOOL bReposition );
	void	UpdateModifierState();
	void	UpdateModifierState( INT VirtKey );
};

// PORT3240: retail FWindowsViewport is 1264 bytes (ctor 0x1093DA30 zeroes dword 315, vtable slot 27 = CancelIMEComposition).
typedef char Port3240_Chk_FWindowsViewport[(sizeof(FWindowsViewport)==1264)?1:-1];

#include "XnaForceFeedbackManager.h"

/*-----------------------------------------------------------------------------
	Unicode support.
-----------------------------------------------------------------------------*/

#define SetClassLongX(a,b,c)						TCHAR_CALL_OS(SetClassLongW(a,b,c),SetClassLongA(a,b,c))
#define GetClassLongX(a,b)							TCHAR_CALL_OS(GetClassLongW(a,b),GetClassLongA(a,b))
#define RemovePropX(a,b)							TCHAR_CALL_OS(RemovePropW(a,b),RemovePropA(a,TCHAR_TO_ANSI(b)))
#define DispatchMessageX(a)							TCHAR_CALL_OS(DispatchMessageW(a),DispatchMessageA(a))
#define PeekMessageX(a,b,c,d,e)						TCHAR_CALL_OS(PeekMessageW(a,b,c,d,e),PeekMessageA(a,b,c,d,e))
#define PostMessageX(a,b,c,d)						TCHAR_CALL_OS(PostMessageW(a,b,c,d),PostMessageA(a,b,c,d))
#define SendMessageX(a,b,c,d)						TCHAR_CALL_OS(SendMessageW(a,b,c,d),SendMessageA(a,b,c,d))
#define SendMessageLX(a,b,c,d)						TCHAR_CALL_OS(SendMessageW(a,b,c,(LPARAM)d),SendMessageA(a,b,c,(LPARAM)(TCHAR_TO_ANSI((TCHAR *)d))))
#define SendMessageWX(a,b,c,d)						TCHAR_CALL_OS(SendMessageW(a,b,(WPARAM)c,d),SendMessageA(a,b,(WPARAM)(TCHAR_TO_ANSI((TCHAR *)c)),d))
#define DefWindowProcX(a,b,c,d)						TCHAR_CALL_OS(DefWindowProcW(a,b,c,d),DefWindowProcA(a,b,c,d))
#define CallWindowProcX(a,b,c,d,e)					TCHAR_CALL_OS(CallWindowProcW(a,b,c,d,e),CallWindowProcA(a,b,c,d,e))
#define GetWindowLongX(a,b)							TCHAR_CALL_OS(GetWindowLongW(a,b),GetWindowLongA(a,b))
#define SetWindowLongX(a,b,c)						TCHAR_CALL_OS(SetWindowLongW(a,b,c),SetWindowLongA(a,b,c))
#define LoadMenuIdX(i,n)							TCHAR_CALL_OS(LoadMenuW(i,MAKEINTRESOURCEW(n)),LoadMenuA(i,MAKEINTRESOURCEA(n)))
#define LoadCursorIdX(i,n)							TCHAR_CALL_OS(LoadCursorW(i,MAKEINTRESOURCEW(n)),LoadCursorA(i,MAKEINTRESOURCEA(n)))
#ifndef LoadIconIdX
#define LoadIconIdX(i,n)							TCHAR_CALL_OS(LoadIconW(i,MAKEINTRESOURCEW(n)),LoadIconA(i,MAKEINTRESOURCEA(n)))
#endif
#define CreateWindowExX(a,b,c,d,e,f,g,h,i,j,k,l)	TCHAR_CALL_OS(CreateWindowEx(a,b,c,d,e,f,g,h,i,j,k,l),CreateWindowExA(a,TCHAR_TO_ANSI(b),TCHAR_TO_ANSI(c),d,e,f,g,h,i,j,k,l))
#define SetWindowTextX(a,b)							TCHAR_CALL_OS(SetWindowTextW(a,b),SetWindowTextA(a,TCHAR_TO_ANSI(b)))

#endif //_INC_WINDRV
