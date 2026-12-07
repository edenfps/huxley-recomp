/*=============================================================================
	WinClient.cpp: UWindowsClient code.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "WinDrv.h"
#include "EngineAudioDeviceClasses.h"
#include "..\..\Launch\Resources\resource.h"
#pragma pack(push,8)
#include <OleAuto.h>
#include <WbemIdl.h>
#include "../../../External/DirectX10/Include/d3d9.h"
#pragma pack(pop)

/**
 * Exported function used inside wxWindows to see whether the window handle is used by Unreal
 * or not.
 *
 * @param	hWnd	Window handle to check whether it is a handle used for rendering
 * @return	TRUE if we created the window, FALSE otherwise
 */
bool IsUnrealWindowHandle( HWND hWnd )
{
	bool KnownWindowHandle = false;
	if( GEngine && GEngine->Client )
	{
		UWindowsClient* Client = CastChecked<UWindowsClient>(GEngine->Client);
		for( INT ViewportIndex=0; ViewportIndex<Client->Viewports.Num(); ViewportIndex++ )
		{
			FWindowsViewport* Viewport = Client->Viewports(ViewportIndex);
			if( Viewport && Viewport->GetWindow() == hWnd )
			{
				KnownWindowHandle = true;
				break;
			}
		}
	}
	return KnownWindowHandle;
}

#define PORT_JOIN2(a,b) a##b
#define PORT_JOIN(a,b) PORT_JOIN2(a,b)
#define PORT_ASSERT(e) typedef char PORT_JOIN(PortAssert_,__LINE__)[(e)?1:-1]
// PORT3240: layout of the retail UWindowsClient (exe size 376; ctor 0x10938310, Serialize 0x10935630, Init 0x109378E0).
PORT_ASSERT( STRUCT_OFFSET(UWindowsClient, Engine) == 100 );
PORT_ASSERT( STRUCT_OFFSET(UWindowsClient, WindowClassName) == 104 );
PORT_ASSERT( STRUCT_OFFSET(UWindowsClient, KeyMapVirtualToName) == 116 );
PORT_ASSERT( STRUCT_OFFSET(UWindowsClient, PS2ToXboxControllerMapping) == 156 );
PORT_ASSERT( STRUCT_OFFSET(UWindowsClient, X360ToXboxControllerMapping) == 172 );
PORT_ASSERT( STRUCT_OFFSET(UWindowsClient, JoyNames) == 188 );
PORT_ASSERT( STRUCT_OFFSET(UWindowsClient, ProcessWindowsMessages) == 316 );
PORT_ASSERT( STRUCT_OFFSET(UWindowsClient, AudioDeviceClass) == 320 );
PORT_ASSERT( STRUCT_OFFSET(UWindowsClient, AudioDevice) == 324 );
PORT_ASSERT( STRUCT_OFFSET(UWindowsClient, StartupStickyKeys) == 328 );
PORT_ASSERT( STRUCT_OFFSET(UWindowsClient, SavedStickyKeys) == 368 );
PORT_ASSERT( sizeof(UWindowsClient) == 376 );
// NOTE: our FViewport is 84 bytes, retail 132 (FWindowsViewport 1264 in the exe); the 48 missing bytes are in Engine UnClient.h.

/*-----------------------------------------------------------------------------
	Class implementation.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(UWindowsClient);

/*-----------------------------------------------------------------------------
	UWindowsClient implementation.
-----------------------------------------------------------------------------*/

//
// UWindowsClient constructor.
//
UWindowsClient::UWindowsClient()
{
	// PORT3240: class default objects keep empty key maps. UObject::InitClassDefaultObject byte-copies the parent CDO over a
	// subclass CDO (UHuxleyWindowsClient), so a filled map in UWindowsClient's CDO ended up owned by two objects and was
	// freed twice at exit (heap corruption -> crash in FConfigCacheIni::Flush). Instances still fill their own maps here.
	if ( !HasAnyFlags(RF_ClassDefaultObject) )
	{
		KeyMapVirtualToName.Set(VK_LBUTTON,KEY_LeftMouseButton);
		KeyMapVirtualToName.Set(VK_RBUTTON,KEY_RightMouseButton);
		KeyMapVirtualToName.Set(VK_MBUTTON,KEY_MiddleMouseButton);
	
		KeyMapVirtualToName.Set(VK_XBUTTON1,KEY_ThumbMouseButton);
		KeyMapVirtualToName.Set(VK_XBUTTON2,KEY_ThumbMouseButton);

		KeyMapVirtualToName.Set(VK_BACK,KEY_BackSpace);
		KeyMapVirtualToName.Set(VK_TAB,KEY_Tab);
		KeyMapVirtualToName.Set(VK_RETURN,KEY_Enter);
		KeyMapVirtualToName.Set(VK_PAUSE,KEY_Pause);

		KeyMapVirtualToName.Set(VK_CAPITAL,KEY_CapsLock);
		KeyMapVirtualToName.Set(VK_ESCAPE,KEY_Escape);
		KeyMapVirtualToName.Set(VK_SPACE,KEY_SpaceBar);
		KeyMapVirtualToName.Set(VK_PRIOR,KEY_PageUp);
		KeyMapVirtualToName.Set(VK_NEXT,KEY_PageDown);
		KeyMapVirtualToName.Set(VK_END,KEY_End);
		KeyMapVirtualToName.Set(VK_HOME,KEY_Home);

		KeyMapVirtualToName.Set(VK_LEFT,KEY_Left);
		KeyMapVirtualToName.Set(VK_UP,KEY_Up);
		KeyMapVirtualToName.Set(VK_RIGHT,KEY_Right);
		KeyMapVirtualToName.Set(VK_DOWN,KEY_Down);

		KeyMapVirtualToName.Set(VK_INSERT,KEY_Insert);
		KeyMapVirtualToName.Set(VK_DELETE,KEY_Delete);

		KeyMapVirtualToName.Set(0x30,KEY_Zero);
		KeyMapVirtualToName.Set(0x31,KEY_One);
		KeyMapVirtualToName.Set(0x32,KEY_Two);
		KeyMapVirtualToName.Set(0x33,KEY_Three);
		KeyMapVirtualToName.Set(0x34,KEY_Four);
		KeyMapVirtualToName.Set(0x35,KEY_Five);
		KeyMapVirtualToName.Set(0x36,KEY_Six);
		KeyMapVirtualToName.Set(0x37,KEY_Seven);
		KeyMapVirtualToName.Set(0x38,KEY_Eight);
		KeyMapVirtualToName.Set(0x39,KEY_Nine);

		KeyMapVirtualToName.Set(0x41,KEY_A);
		KeyMapVirtualToName.Set(0x42,KEY_B);
		KeyMapVirtualToName.Set(0x43,KEY_C);
		KeyMapVirtualToName.Set(0x44,KEY_D);
		KeyMapVirtualToName.Set(0x45,KEY_E);
		KeyMapVirtualToName.Set(0x46,KEY_F);
		KeyMapVirtualToName.Set(0x47,KEY_G);
		KeyMapVirtualToName.Set(0x48,KEY_H);
		KeyMapVirtualToName.Set(0x49,KEY_I);
		KeyMapVirtualToName.Set(0x4A,KEY_J);
		KeyMapVirtualToName.Set(0x4B,KEY_K);
		KeyMapVirtualToName.Set(0x4C,KEY_L);
		KeyMapVirtualToName.Set(0x4D,KEY_M);
		KeyMapVirtualToName.Set(0x4E,KEY_N);
		KeyMapVirtualToName.Set(0x4F,KEY_O);
		KeyMapVirtualToName.Set(0x50,KEY_P);
		KeyMapVirtualToName.Set(0x51,KEY_Q);
		KeyMapVirtualToName.Set(0x52,KEY_R);
		KeyMapVirtualToName.Set(0x53,KEY_S);
		KeyMapVirtualToName.Set(0x54,KEY_T);
		KeyMapVirtualToName.Set(0x55,KEY_U);
		KeyMapVirtualToName.Set(0x56,KEY_V);
		KeyMapVirtualToName.Set(0x57,KEY_W);
		KeyMapVirtualToName.Set(0x58,KEY_X);
		KeyMapVirtualToName.Set(0x59,KEY_Y);
		KeyMapVirtualToName.Set(0x5A,KEY_Z);

		KeyMapVirtualToName.Set(VK_NUMPAD0,KEY_NumPadZero);
		KeyMapVirtualToName.Set(VK_NUMPAD1,KEY_NumPadOne);
		KeyMapVirtualToName.Set(VK_NUMPAD2,KEY_NumPadTwo);
		KeyMapVirtualToName.Set(VK_NUMPAD3,KEY_NumPadThree);
		KeyMapVirtualToName.Set(VK_NUMPAD4,KEY_NumPadFour);
		KeyMapVirtualToName.Set(VK_NUMPAD5,KEY_NumPadFive);
		KeyMapVirtualToName.Set(VK_NUMPAD6,KEY_NumPadSix);
		KeyMapVirtualToName.Set(VK_NUMPAD7,KEY_NumPadSeven);
		KeyMapVirtualToName.Set(VK_NUMPAD8,KEY_NumPadEight);
		KeyMapVirtualToName.Set(VK_NUMPAD9,KEY_NumPadNine);

		KeyMapVirtualToName.Set(VK_MULTIPLY,KEY_Multiply);
		KeyMapVirtualToName.Set(VK_ADD,KEY_Add);
		KeyMapVirtualToName.Set(VK_SUBTRACT,KEY_Subtract);
		KeyMapVirtualToName.Set(VK_DECIMAL,KEY_Decimal);
		KeyMapVirtualToName.Set(VK_DIVIDE,KEY_Divide);

		KeyMapVirtualToName.Set(VK_F1,KEY_F1);
		KeyMapVirtualToName.Set(VK_F2,KEY_F2);
		KeyMapVirtualToName.Set(VK_F3,KEY_F3);
		KeyMapVirtualToName.Set(VK_F4,KEY_F4);
		KeyMapVirtualToName.Set(VK_F5,KEY_F5);
		KeyMapVirtualToName.Set(VK_F6,KEY_F6);
		KeyMapVirtualToName.Set(VK_F7,KEY_F7);
		KeyMapVirtualToName.Set(VK_F8,KEY_F8);
		KeyMapVirtualToName.Set(VK_F9,KEY_F9);
		KeyMapVirtualToName.Set(VK_F10,KEY_F10);
		KeyMapVirtualToName.Set(VK_F11,KEY_F11);
		KeyMapVirtualToName.Set(VK_F12,KEY_F12);

		KeyMapVirtualToName.Set(VK_NUMLOCK,KEY_NumLock);

		KeyMapVirtualToName.Set(VK_SCROLL,KEY_ScrollLock);

		KeyMapVirtualToName.Set(VK_LSHIFT,KEY_LeftShift);
		KeyMapVirtualToName.Set(VK_RSHIFT,KEY_RightShift);
		KeyMapVirtualToName.Set(VK_LCONTROL,KEY_LeftControl);
		KeyMapVirtualToName.Set(VK_RCONTROL,KEY_RightControl);
		KeyMapVirtualToName.Set(VK_LMENU,KEY_LeftAlt);
		KeyMapVirtualToName.Set(VK_RMENU,KEY_RightAlt);

		KeyMapVirtualToName.Set(VK_OEM_1,KEY_Semicolon);
		KeyMapVirtualToName.Set(VK_OEM_PLUS,KEY_Equals);
		KeyMapVirtualToName.Set(VK_OEM_COMMA,KEY_Comma);
		KeyMapVirtualToName.Set(VK_OEM_MINUS,KEY_Underscore);
		KeyMapVirtualToName.Set(VK_OEM_PERIOD,KEY_Period);
		KeyMapVirtualToName.Set(VK_OEM_2,KEY_Slash);
		KeyMapVirtualToName.Set(VK_OEM_3,KEY_Tilde);
		KeyMapVirtualToName.Set(VK_OEM_4,KEY_LeftBracket);
		KeyMapVirtualToName.Set(VK_OEM_5,KEY_Backslash);
		KeyMapVirtualToName.Set(VK_OEM_6,KEY_RightBracket);
		KeyMapVirtualToName.Set(VK_OEM_7,KEY_Quote);
		KeyMapVirtualToName.Set(0x15,KEY_IME);				// PORT3240: retail 0x10938CF2 (VK_KANA / VK_HANGUL)
		KeyMapVirtualToName.Set(VK_SNAPSHOT,KEY_SnapShot);	// PORT3240: retail 0x10938D08

		for(UINT KeyIndex = 0;KeyIndex < 256;KeyIndex++)
			if(KeyMapVirtualToName.Find(KeyIndex))
				KeyMapNameToVirtual.Set(KeyMapVirtualToName.FindRef(KeyIndex),KeyIndex);
	}

	// set up the Windows joystick mappings
	PS2ToXboxControllerMapping[0] = 3;		// triangle
	PS2ToXboxControllerMapping[1] = 1;		// circle
	PS2ToXboxControllerMapping[2] = 0;		// cross
	PS2ToXboxControllerMapping[3] = 2;		// square
	PS2ToXboxControllerMapping[4] = 10;		// L2
	PS2ToXboxControllerMapping[5] = 11;		// R2
	PS2ToXboxControllerMapping[6] = 4;		// L1 
	PS2ToXboxControllerMapping[7] = 5;		// R1
	PS2ToXboxControllerMapping[8] = 7;		// start
	PS2ToXboxControllerMapping[9] = 6;		// select
	PS2ToXboxControllerMapping[10] = 8;		// Left stick push
	PS2ToXboxControllerMapping[11] = 9;		// Righ stick down
	PS2ToXboxControllerMapping[12] = 12;
	PS2ToXboxControllerMapping[13] = 13;
	PS2ToXboxControllerMapping[14] = 14;
	PS2ToXboxControllerMapping[15] = 15;

	// Support X360 Controller on PC
	X360ToXboxControllerMapping[0] = 0;		// A
	X360ToXboxControllerMapping[1] = 1;		// B
	X360ToXboxControllerMapping[2] = 2;		// X
	X360ToXboxControllerMapping[3] = 3;		// Y
	X360ToXboxControllerMapping[4] = 4;		// L1
	X360ToXboxControllerMapping[5] = 5;		// R1
	X360ToXboxControllerMapping[6] = 7;		// Back 
	X360ToXboxControllerMapping[7] = 6;		// Start
	X360ToXboxControllerMapping[8] = 8;		// Left thumbstick
	X360ToXboxControllerMapping[9] = 9;		// Right thumbstick
	X360ToXboxControllerMapping[10] = 10;	// L2
	X360ToXboxControllerMapping[11] = 11;	// R2
	X360ToXboxControllerMapping[12] = 12;	// Dpad up
	X360ToXboxControllerMapping[13] = 13;	// Dpad down
	X360ToXboxControllerMapping[14] = 14;	// Dpad left
	X360ToXboxControllerMapping[15] = 15;	// Dpad right

	JoyNames[0] = KEY_XboxTypeS_A;
	JoyNames[1] = KEY_XboxTypeS_B;
	JoyNames[2] = KEY_XboxTypeS_X;
	JoyNames[3] = KEY_XboxTypeS_Y;
	JoyNames[4] = KEY_XboxTypeS_LeftShoulder;
	JoyNames[5] = KEY_XboxTypeS_RightShoulder;
	JoyNames[6] = KEY_XboxTypeS_Start;
	JoyNames[7] = KEY_XboxTypeS_Back;
	JoyNames[8] = KEY_XboxTypeS_LeftThumbstick;
	JoyNames[9] = KEY_XboxTypeS_RightThumbstick;
	JoyNames[10] = KEY_XboxTypeS_LeftTrigger;
	JoyNames[11] = KEY_XboxTypeS_RightTrigger;
	JoyNames[12] = KEY_XboxTypeS_DPad_Up;
	JoyNames[13] = KEY_XboxTypeS_DPad_Down;
	JoyNames[14] = KEY_XboxTypeS_DPad_Left;
	JoyNames[15] = KEY_XboxTypeS_DPad_Right;

	// PORT3240: retail 0x10938FED-0x10939052: the user's StickyKeys/ToggleKeys/FilterKeys are read from the OS here, so that
	// AllowAccessibilityShortcutKeys(FALSE) only clears their hotkey bits and AllowAccessibilityShortcutKeys(TRUE) puts them back.
	appMemzero( &StartupStickyKeys, sizeof(StartupStickyKeys) );
	StartupStickyKeys.cbSize = sizeof(STICKYKEYS);
	appMemzero( &StartupToggleKeys, sizeof(StartupToggleKeys) );
	StartupToggleKeys.cbSize = sizeof(TOGGLEKEYS);
	appMemzero( &StartupFilterKeys, sizeof(StartupFilterKeys) );
	StartupFilterKeys.cbSize = sizeof(FILTERKEYS);
	SystemParametersInfo( SPI_GETSTICKYKEYS, sizeof(STICKYKEYS), &StartupStickyKeys, 0 );
	SystemParametersInfo( SPI_GETTOGGLEKEYS, sizeof(TOGGLEKEYS), &StartupToggleKeys, 0 );
	SystemParametersInfo( SPI_GETFILTERKEYS, sizeof(FILTERKEYS), &StartupFilterKeys, 0 );

	AudioDevice				= NULL;
	ProcessWindowsMessages	= 1;
}

//
// Static init.
//
void UWindowsClient::StaticConstructor()
{
	new(GetClass(),TEXT("AudioDeviceClass")	,RF_Public)UClassProperty(CPP_PROPERTY(AudioDeviceClass)	,TEXT("Audio")	,CPF_Config,UAudioDevice::StaticClass());

	UClass* TheClass = GetClass();
	TheClass->EmitObjectReference( STRUCT_OFFSET( UWindowsClient, Engine ) );
	TheClass->EmitObjectReference( STRUCT_OFFSET( UWindowsClient, AudioDeviceClass ) );
	TheClass->EmitObjectReference( STRUCT_OFFSET( UWindowsClient, AudioDevice ) );
}

//
// Initialize the platform-specific viewport manager subsystem.
// Must be called after the Unreal object manager has been initialized.
// Must be called before any viewports are created.
//
BOOL CALLBACK EnumJoystickChangesCallback( LPCDIDEVICEINSTANCE Instance, LPVOID Context );
BOOL CALLBACK EnumAxesCallback( LPCDIDEVICEOBJECTINSTANCE Instance, LPVOID Context );


#if PORT3240_TESTHOOKS
/*-----------------------------------------------------------------------------
	PORT3240 autotest: stand-in DirectInput mouse. A machine without a mouse attached (remote session, unplugged) makes
	CreateDevice(GUID_SysMouse) fail and the client assert at startup. Only in autotest mode (the in-engine driver feeds
	all input itself), and only when the real device cannot be created, the client gets this device: it accepts every
	call and never reports any input.
-----------------------------------------------------------------------------*/
class FPort3240NullMouse : public IDirectInputDevice8W
{
	LONG RefCount;
public:
	FPort3240NullMouse() : RefCount(1) {}
	STDMETHOD(QueryInterface)(REFIID, LPVOID* Out) { if( Out ) *Out = NULL; return E_NOINTERFACE; }
	STDMETHOD_(ULONG,AddRef)() { return InterlockedIncrement(&RefCount); }
	STDMETHOD_(ULONG,Release)() { const LONG Count = InterlockedDecrement(&RefCount); if( Count == 0 ) delete this; return Count; }
	STDMETHOD(GetCapabilities)(LPDIDEVCAPS) { return DI_OK; }
	STDMETHOD(EnumObjects)(LPDIENUMDEVICEOBJECTSCALLBACKW, LPVOID, DWORD) { return DI_OK; }
	STDMETHOD(GetProperty)(REFGUID, LPDIPROPHEADER) { return DI_OK; }
	STDMETHOD(SetProperty)(REFGUID, LPCDIPROPHEADER) { return DI_OK; }
	STDMETHOD(Acquire)() { return DI_OK; }
	STDMETHOD(Unacquire)() { return DI_OK; }
	STDMETHOD(GetDeviceState)(DWORD Size, LPVOID Data) { if( Data ) appMemzero(Data, Size); return DI_OK; }
	STDMETHOD(GetDeviceData)(DWORD, LPDIDEVICEOBJECTDATA, LPDWORD InOut, DWORD) { if( InOut ) *InOut = 0; return DI_OK; }
	STDMETHOD(SetDataFormat)(LPCDIDATAFORMAT) { return DI_OK; }
	STDMETHOD(SetEventNotification)(HANDLE) { return DI_OK; }
	STDMETHOD(SetCooperativeLevel)(HWND, DWORD) { return DI_OK; }
	STDMETHOD(GetObjectInfo)(LPDIDEVICEOBJECTINSTANCEW, DWORD, DWORD) { return E_NOTIMPL; }
	STDMETHOD(GetDeviceInfo)(LPDIDEVICEINSTANCEW) { return E_NOTIMPL; }
	STDMETHOD(RunControlPanel)(HWND, DWORD) { return DI_OK; }
	STDMETHOD(Initialize)(HINSTANCE, DWORD, REFGUID) { return DI_OK; }
	STDMETHOD(CreateEffect)(REFGUID, LPCDIEFFECT, LPDIRECTINPUTEFFECT*, LPUNKNOWN) { return E_NOTIMPL; }
	STDMETHOD(EnumEffects)(LPDIENUMEFFECTSCALLBACKW, LPVOID, DWORD) { return DI_OK; }
	STDMETHOD(GetEffectInfo)(LPDIEFFECTINFOW, REFGUID) { return E_NOTIMPL; }
	STDMETHOD(GetForceFeedbackState)(LPDWORD) { return E_NOTIMPL; }
	STDMETHOD(SendForceFeedbackCommand)(DWORD) { return E_NOTIMPL; }
	STDMETHOD(EnumCreatedEffectObjects)(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK, LPVOID, DWORD) { return DI_OK; }
	STDMETHOD(Escape)(LPDIEFFESCAPE) { return E_NOTIMPL; }
	STDMETHOD(Poll)() { return DI_OK; }
	STDMETHOD(SendDeviceData)(DWORD, LPCDIDEVICEOBJECTDATA, LPDWORD, DWORD) { return DI_OK; }
	STDMETHOD(EnumEffectsInFile)(LPCWSTR, LPDIENUMEFFECTSINFILECALLBACK, LPVOID, DWORD) { return DI_OK; }
	STDMETHOD(WriteEffectToFile)(LPCWSTR, DWORD, LPDIFILEEFFECT, DWORD) { return E_NOTIMPL; }
	STDMETHOD(BuildActionMap)(LPDIACTIONFORMATW, LPCWSTR, DWORD) { return E_NOTIMPL; }
	STDMETHOD(SetActionMap)(LPDIACTIONFORMATW, LPCWSTR, DWORD) { return E_NOTIMPL; }
	STDMETHOD(GetImageInfo)(LPDIDEVICEIMAGEINFOHEADERW) { return E_NOTIMPL; }
};

#endif // PORT3240_TESTHOOKS

/** Resource ID of icon to use for Window */
extern INT GGameIcon;

//
// UWindowsClient::Init - retail 0x109378E0
//
void UWindowsClient::Init( UEngine* InEngine )
{
	Engine = InEngine;

	// Register windows class.
	WindowClassName = FString(GPackage) + TEXT("Unreal") + TEXT("UWindowsClient");
#if UNICODE
	if( GUnicodeOS )
	{
		WNDCLASSEXW Cls;
		appMemzero( &Cls, sizeof(Cls) );
		Cls.cbSize			= sizeof(Cls);
		// disable dbl-click messages in the game as the dbl-click event is sent instead of the key pressed event, which causes issues with e.g. rapid firing
		Cls.style			= GIsGame ? (CS_OWNDC) : (CS_DBLCLKS|CS_OWNDC);
		Cls.lpfnWndProc		= StaticWndProc;
		Cls.hInstance		= hInstance;
		Cls.hIcon			= LoadIconIdX(hInstance,GGameIcon);
		Cls.lpszClassName	= *WindowClassName;
		Cls.hIconSm			= LoadIconIdX(hInstance,GGameIcon);
		verify(RegisterClassExW( &Cls ));
	}
	else
#endif
	{
		WNDCLASSEXA Cls;
		// dupe the memory for the string since we can't hold a pointer to the result of a TCHAR_TO_ANSI
		INT WindowClassNameLen = appStrlen(*WindowClassName);
		ANSICHAR* WindowClassNameAnsi = appStrncpyANSI(
			(ANSICHAR*)appMalloc((WindowClassNameLen+1)*sizeof(ANSICHAR)),
			TCHAR_TO_ANSI(*WindowClassName),
			WindowClassNameLen+1 );
		appMemzero( &Cls, sizeof(Cls) );
		Cls.cbSize			= sizeof(Cls);
		Cls.style			= GIsGame ? (CS_OWNDC) : (CS_DBLCLKS|CS_OWNDC);
		Cls.lpfnWndProc		= StaticWndProc;
		Cls.hInstance		= hInstance;
		Cls.hIcon			= LoadIconIdX(hInstance,GGameIcon);
		Cls.lpszClassName	= WindowClassNameAnsi;
		Cls.hIconSm			= LoadIconIdX(hInstance,GGameIcon);
		verify(RegisterClassExA( &Cls ));
		free(WindowClassNameAnsi);
	}

	// Initialize the audio device.
	if( GEngine->bUseSound )
	{
		AudioDevice = ConstructObject<UAudioDevice>( AudioDeviceClass );
		if( !AudioDevice->Init() )
		{
			AudioDevice = NULL;
		}
	}

#if PORT3240_TESTHOOKS
	// PORT3240: an -AUTOTEST run must not touch the machine: no system accessibility changes
	extern UBOOL appPort3240IsAutotest();
	const UBOOL bAutotest = appPort3240IsAutotest();
	if ( !bAutotest )
#endif
	{
		// Disable accessibility shortcuts
		AllowAccessibilityShortcutKeys( FALSE );
	}

	// Initialize shared DirectInput mouse interface.
	verify( SUCCEEDED( DirectInput8Create( hInstance, DIRECTINPUT_VERSION, IID_IDirectInput8, (VOID**)&DirectInput8, NULL ) ) );
#if PORT3240_TESTHOOKS
	if( FAILED( DirectInput8->CreateDevice( GUID_SysMouse, &DirectInput8Mouse, NULL ) ) )
	{
		// PORT3240 autotest: no mouse attached - use the stand-in device (see FPort3240NullMouse); otherwise fail as before
		check( bAutotest );
		debugf( TEXT("AUTOTEST: no DirectInput mouse on this machine - using a stand-in device") );
		DirectInput8Mouse = new FPort3240NullMouse();
	}
#else
	verify( SUCCEEDED( DirectInput8->CreateDevice( GUID_SysMouse, &DirectInput8Mouse, NULL ) ) );
#endif
	verify( SUCCEEDED( DirectInput8Mouse->SetDataFormat(&c_dfDIMouse) ) );

	DIPROPDWORD Property;
	Property.diph.dwSize		= sizeof(DIPROPDWORD);
	Property.diph.dwHeaderSize	= sizeof(DIPROPHEADER);
	Property.diph.dwObj			= 0;
	Property.diph.dwHow			= DIPH_DEVICE;
	Property.dwData				= 1023;	// buffer size
	verify( SUCCEEDED( DirectInput8Mouse->SetProperty(DIPROP_BUFFERSIZE,&Property.diph) ) );
 	Property.dwData				= DIPROPAXISMODE_REL;
	verify( SUCCEEDED( DirectInput8Mouse->SetProperty(DIPROP_AXISMODE,&Property.diph) ) );

	// Pre-create 4 joysticks for XInput controllers.
	for ( INT JoystickIndex=0; JoystickIndex < 4; ++JoystickIndex )
	{
		FJoystickInfo *JoystickInfo = new(Joysticks) FJoystickInfo;
		appMemzero( JoystickInfo, sizeof(*JoystickInfo) );
		JoystickInfo->ControllerId = JoystickIndex;
		JoystickInfo->JoystickType = JOYSTICK_X360;
	}

	DirectInput8->EnumDevices( DI8DEVCLASS_GAMECTRL, EnumJoystickChangesCallback, NULL, DIEDFL_ATTACHEDONLY );

	// Save the user's sticky keys setting and switch the sticky keys off (retail 0x10938006..0x1093802E).
	SavedStickyKeys.cbSize = sizeof(STICKYKEYS);
#if PORT3240_TESTHOOKS
	if ( !bAutotest )
#endif
	{
		SystemParametersInfo( SPI_GETSTICKYKEYS, sizeof(STICKYKEYS), &SavedStickyKeys, 0 );
		STICKYKEYS NoStickyKeys;
		NoStickyKeys.cbSize = sizeof(STICKYKEYS);
		NoStickyKeys.dwFlags = 0;
		SystemParametersInfo( SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &NoStickyKeys, 0 );
	}

	// Success.
	debugf( NAME_Init, TEXT("Client initialized") );
}

//
//	UWindowsClient::Serialize - Make sure objects the client reference aren't garbage collected.
//
void UWindowsClient::Serialize(FArchive& Ar)
{
	Super::Serialize(Ar);

	Ar << Engine << AudioDeviceClass << AudioDevice;
}

//
//	UWindowsClient::FinishDestroy - Shut down the platform-specific viewport manager subsystem. Retail 0x10937080
//
void UWindowsClient::FinishDestroy()
{
	if ( !HasAnyFlags(RF_ClassDefaultObject) )
	{
		if( GFullScreenMovie )
		{
			// force movie playback to stop
			GFullScreenMovie->GameThreadStopMovie(0,FALSE,TRUE);
		}

		// Close all viewports.
		for(INT ViewportIndex = 0;ViewportIndex < Viewports.Num();ViewportIndex++)
		{
			Viewports(ViewportIndex)->Destroy();
			delete Viewports(ViewportIndex);
		}
		Viewports.Empty();

		// Stop capture.
		SetCapture( NULL );
		ClipCursor( NULL );

#if PORT3240_TESTHOOKS
		extern UBOOL appPort3240IsAutotest();
		const UBOOL bAutotest = appPort3240IsAutotest();
		if ( !bAutotest )
#endif
		{
			SystemParametersInfo( SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &SavedStickyKeys, 0 );
		}

		for(INT JoystickIndex = 0;JoystickIndex < Joysticks.Num();JoystickIndex++)
		{
			SAFE_RELEASE( Joysticks(JoystickIndex).DirectInput8Joystick );
		}
		Joysticks.Empty();

		SAFE_RELEASE( DirectInput8Mouse );
		SAFE_RELEASE( DirectInput8 );

#if PORT3240_TESTHOOKS
		if ( !bAutotest )
#endif
		{
			// Restore accessibility shortcuts
			AllowAccessibilityShortcutKeys( TRUE );
		}

		debugf( NAME_Exit, TEXT("Windows client shut down") );
	}
	Super::FinishDestroy();
}

//
// Failsafe routine to shut down viewport manager subsystem
// after an error has occured. Not guarded. Retail 0x10936980
//
void UWindowsClient::ShutdownAfterError()
{
	debugf( NAME_Exit, TEXT("Executing UWindowsClient::ShutdownAfterError") );

	SetCapture( NULL );
	ClipCursor( NULL );
#if PORT3240_TESTHOOKS
	extern UBOOL appPort3240IsAutotest();
	const UBOOL bAutotest = appPort3240IsAutotest();
	if ( !bAutotest )
#endif
	{
		SystemParametersInfo( SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &SavedStickyKeys, 0 );
	}
	while( ShowCursor(TRUE)<0 );
	for(UINT ViewportIndex = 0;ViewportIndex < (UINT)Viewports.Num();ViewportIndex++)
		Viewports(ViewportIndex)->ShutdownAfterError();

#if PORT3240_TESTHOOKS
	if ( !bAutotest )
#endif
	{
		// Restore accessibility shortcuts
		AllowAccessibilityShortcutKeys( TRUE );
	}

	Super::ShutdownAfterError();
}

//
//	UWindowsClient::Tick - Perform timer-tick processing on all visible viewports. Retail 0x109390A0
//
void UWindowsClient::Tick( FLOAT DeltaTime )
{
	{
		SCOPE_CYCLE_COUNTER(STAT_InputTime);

		// Process input.
		for(UINT ViewportIndex = 0;ViewportIndex < (UINT)Viewports.Num();ViewportIndex++)
		{
			GCallbackEvent->Send( CALLBACK_PreWindowsMessage, Viewports(ViewportIndex), 0 );
			Viewports(ViewportIndex)->ProcessInput( DeltaTime );
			GCallbackEvent->Send( CALLBACK_PostWindowsMessage, Viewports(ViewportIndex), 0 );
		}
	}

	// Cleanup viewports that have been destroyed.
	for(INT ViewportIndex = 0;ViewportIndex < Viewports.Num();ViewportIndex++)
	{
		if(!Viewports(ViewportIndex)->GetWindow())
		{
			delete Viewports(ViewportIndex);
			Viewports.Remove(ViewportIndex--);
		}
	}
}

/** Function to immediately stop any force feedback vibration that might be going on this frame. Retail 0x10935670 */
void UWindowsClient::ForceClearForceFeedback()
{
	for(UINT ViewportIndex = 0;ViewportIndex < (UINT)Viewports.Num();ViewportIndex++)
	{
		if(Viewports(ViewportIndex) && Viewports(ViewportIndex)->GetClient())
		{
			for(INT JoystickIndex = 0; JoystickIndex < UWindowsClient::Joysticks.Num(); JoystickIndex++)
			{
				UForceFeedbackManager* Manager = Viewports(ViewportIndex)->GetClient()->GetForceFeedbackManager(JoystickIndex);
				if(Manager)
				{
					Manager->ForceClearWaveformData(JoystickIndex);
				}
			}
		}
	}
}

//
//	UWindowsClient::CreateViewportFrame - retail 0x109356E0
//
FViewportFrame* UWindowsClient::CreateViewportFrame(FViewportClient* ViewportClient,const TCHAR* InName,UINT SizeX,UINT SizeY,UBOOL Fullscreen)
{
	return new FWindowsViewport(this,ViewportClient,InName,SizeX,SizeY,Fullscreen,NULL);
}

//
//	UWindowsClient::CreateWindowChildViewport - retail 0x10935790
//
FViewport* UWindowsClient::CreateWindowChildViewport(FViewportClient* ViewportClient,void* ParentWindow,UINT SizeX,UINT SizeY,INT InPosX,INT InPosY)
{
	return new FWindowsViewport(this,ViewportClient,TEXT(""),SizeX,SizeY,0,(HWND)ParentWindow,InPosX,InPosY);
}

//
//	UWindowsClient::CloseViewport - retail 0x10934930
//
void UWindowsClient::CloseViewport(FViewport* Viewport)
{
	// Shutdown any rumbling.
	ForceClearForceFeedback();

	FWindowsViewport* WindowsViewport = (FWindowsViewport*)Viewport;
	WindowsViewport->Destroy();
}

/**
 * Retrieves the name of the key mapped to the specified character code. Retail 0x10936A60
 *
 * @param	KeyCode	the key code to get the name for; should be the key's ANSI value
 */
FName UWindowsClient::GetVirtualKeyName( INT KeyCode ) const
{
	if ( KeyCode < 255 )
	{
		const FName* VirtualName = KeyMapVirtualToName.Find((BYTE)KeyCode);
		if ( VirtualName != NULL )
		{
			return *VirtualName;
		}
	}

	return NAME_None;
}

/**
 * PORT3240: exe 0x109391D0 (UClient slot 78). Enumerates the default adapter's X8R8G8B8 display modes into a unique list
 * of {Width, Height, 32}. The exe keeps its IDirect3D9 in a WinDrv global and creates it on first use.
 */
void UWindowsClient::GetSupportedResolutions( TArray<FClientDisplayMode>& OutModes )
{
	static IDirect3D9* D3D = NULL;
	if( D3D == NULL )
	{
		D3D = Direct3DCreate9( D3D_SDK_VERSION );
		if( D3D == NULL )
		{
			appErrorf( TEXT("Please install DirectX 9.0c or later (see Release Notes for instructions on how to obtain it)") );
			return;
		}
	}
	const UINT NumModes = D3D->GetAdapterModeCount( D3DADAPTER_DEFAULT, D3DFMT_X8R8G8B8 );
	for( UINT ModeIndex = 0; ModeIndex < NumModes; ModeIndex++ )
	{
		D3DDISPLAYMODE Mode;
		D3D->EnumAdapterModes( D3DADAPTER_DEFAULT, D3DFMT_X8R8G8B8, ModeIndex, &Mode );
		FClientDisplayMode Entry;
		Entry.Width = Mode.Width;
		Entry.Height = Mode.Height;
		Entry.BitDepth = 32;
		OutModes.AddUniqueItem( Entry );
	}
}

//
//	UWindowsClient::StaticWndProc - retail 0x10935850
//
LONG APIENTRY UWindowsClient::StaticWndProc( HWND hWnd, UINT Message, UINT wParam, LONG lParam )
{
	INT i;
	for( i=0; i<Viewports.Num(); i++ )
	{
		FWindowsViewport* Viewport = Viewports(i);
		if( Viewport && Viewport->GetWindow()==hWnd )
		{
			break;
		}
	}

	if( i==Viewports.Num() || GIsCriticalError )
	{
		return DefWindowProcX( hWnd, Message, wParam, lParam );
	}
	return Viewports(i)->ViewportWndProc( Message, wParam, lParam );
}

//
//	UWindowsClient::AllowAccessibilityShortcutKeys - retail 0x10934960
//
void UWindowsClient::AllowAccessibilityShortcutKeys( UBOOL AllowKeys )
{
	if( AllowKeys )
	{
		// Restore StickyKeys/etc to original state and enable Windows key      
		SystemParametersInfo( SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &StartupStickyKeys, 0 );
		SystemParametersInfo( SPI_SETTOGGLEKEYS, sizeof(TOGGLEKEYS), &StartupToggleKeys, 0 );
		SystemParametersInfo( SPI_SETFILTERKEYS, sizeof(FILTERKEYS), &StartupFilterKeys, 0 );
	}
	else
	{
		// Disable StickyKeys/etc shortcuts but if the accessibility feature is on, 
		// then leave the settings alone as its probably being usefully used

		STICKYKEYS skOff = StartupStickyKeys;
		if( (skOff.dwFlags & SKF_STICKYKEYSON) == 0 )
		{
			// Disable the hotkey and the confirmation
			skOff.dwFlags &= ~SKF_HOTKEYACTIVE;
			skOff.dwFlags &= ~SKF_CONFIRMHOTKEY;

			SystemParametersInfo( SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &skOff, 0 );
		}

		TOGGLEKEYS tkOff = StartupToggleKeys;
		if( (tkOff.dwFlags & TKF_TOGGLEKEYSON) == 0 )
		{
			// Disable the hotkey and the confirmation
			tkOff.dwFlags &= ~TKF_HOTKEYACTIVE;
			tkOff.dwFlags &= ~TKF_CONFIRMHOTKEY;

			SystemParametersInfo( SPI_SETTOGGLEKEYS, sizeof(TOGGLEKEYS), &tkOff, 0 );
		}

		FILTERKEYS fkOff = StartupFilterKeys;
		if( (fkOff.dwFlags & FKF_FILTERKEYSON) == 0 )
		{
			// Disable the hotkey and the confirmation
			fkOff.dwFlags &= ~FKF_HOTKEYACTIVE;
			fkOff.dwFlags &= ~FKF_CONFIRMHOTKEY;

			SystemParametersInfo( SPI_SETFILTERKEYS, sizeof(FILTERKEYS), &fkOff, 0 );
		}
	}
}

//
//	Joystick callbacks.
//

/** This function is taken from the DirectX documentation. Complain to Microsoft... */
UBOOL IsXInputDevice( const GUID* DeviceGUID )
{
    IWbemLocator*           pIWbemLocator  = NULL;
    IEnumWbemClassObject*   pEnumDevices   = NULL;
    IWbemClassObject*       pDevices[20]   = {0};
    IWbemServices*          pIWbemServices = NULL;
    BSTR                    bstrNamespace  = NULL;
    BSTR                    bstrDeviceID   = NULL;
    BSTR                    bstrClassName  = NULL;
    DWORD                   uReturned      = 0;
    UBOOL                   bIsXinputDevice= FALSE;
    UINT                    iDevice        = 0;
    VARIANT                 var;
    HRESULT                 hr;

    // CoInit if needed
    hr = CoInitialize(NULL);
    bool bCleanupCOM = SUCCEEDED(hr);

    // Create WMI
    hr = CoCreateInstance( __uuidof(WbemLocator),
                           NULL,
                           CLSCTX_INPROC_SERVER,
                           __uuidof(IWbemLocator),
                           (LPVOID*) &pIWbemLocator);
    if( FAILED(hr) || pIWbemLocator == NULL )
        goto LCleanup;

    bstrNamespace = SysAllocString( TEXT("\\\\.\\root\\cimv2") );if( bstrNamespace == NULL ) goto LCleanup;        
    bstrClassName = SysAllocString( TEXT("Win32_PNPEntity") );   if( bstrClassName == NULL ) goto LCleanup;        
    bstrDeviceID  = SysAllocString( TEXT("DeviceID") );          if( bstrDeviceID == NULL )  goto LCleanup;        
    
    // Connect to WMI 
    hr = pIWbemLocator->ConnectServer( bstrNamespace, NULL, NULL, 0L, 
                                       0L, NULL, NULL, &pIWbemServices );
    if( FAILED(hr) || pIWbemServices == NULL )
        goto LCleanup;

    // Switch security level to IMPERSONATE. 
    CoSetProxyBlanket( pIWbemServices, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, NULL, 
                       RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE );                    

    hr = pIWbemServices->CreateInstanceEnum( bstrClassName, 0, NULL, &pEnumDevices ); 
    if( FAILED(hr) || pEnumDevices == NULL )
        goto LCleanup;

    // Loop over all devices
    for( ;; )
    {
        // Get 20 at a time
        hr = pEnumDevices->Next( 10000, 20, pDevices, &uReturned );
        if( FAILED(hr) )
            goto LCleanup;
        if( uReturned == 0 )
            break;

        for( iDevice=0; iDevice<uReturned; iDevice++ )
        {
            // For each device, get its device ID
			check(pDevices[iDevice]);
            hr = pDevices[iDevice]->Get( bstrDeviceID, 0L, &var, NULL, NULL );
            if( SUCCEEDED( hr ) && var.vt == VT_BSTR && var.bstrVal != NULL )
            {
                // Check if the device ID contains "IG_".  If it does, then it's an XInput device
				    // This information can not be found from DirectInput 
                if( appStrstr( var.bstrVal, TEXT("IG_") ) )
                {
                    // If it does, then get the VID/PID from var.bstrVal
                    DWORD dwPid = 0, dwVid = 0;
					WCHAR* strVid = appStrstr( var.bstrVal, TEXT("VID_") );
                    if( strVid && appSSCANF( strVid, TEXT("VID_%4X"), &dwVid ) != 1 )
                        dwVid = 0;
					WCHAR* strPid = appStrstr( var.bstrVal, TEXT("PID_") );
                    if( strPid && appSSCANF( strPid, TEXT("PID_%4X"), &dwPid ) != 1 )
                        dwPid = 0;

                    // Compare the VID/PID to the DInput device
                    DWORD dwVidPid = MAKELONG( dwVid, dwPid );
                    if( dwVidPid == DeviceGUID->Data1 )
                    {
                        bIsXinputDevice = TRUE;
                        goto LCleanup;
                    }
                }
            }   
            SAFE_RELEASE( pDevices[iDevice] );
        }
    }

LCleanup:
    if(bstrNamespace)
        SysFreeString(bstrNamespace);
    if(bstrDeviceID)
        SysFreeString(bstrDeviceID);
    if(bstrClassName)
        SysFreeString(bstrClassName);
    for( iDevice=0; iDevice<20; iDevice++ )
        SAFE_RELEASE( pDevices[iDevice] );
    SAFE_RELEASE( pEnumDevices );
    SAFE_RELEASE( pIWbemLocator );
    SAFE_RELEASE( pIWbemServices );

    if( bCleanupCOM )
        CoUninitialize();

    return bIsXinputDevice;
}

/** This is a looping number between 0 and JOYSTICK_NUM_XINPUT_CONTROLLERS - 1*/
INT GXInputGUIDIndex = 0;

BOOL CALLBACK EnumJoystickChangesCallback( LPCDIDEVICEINSTANCE Instance, LPVOID Context )
{
	// Check if this device is already known to us.
	INT NumJoysticks = UWindowsClient::Joysticks.Num();
	INT ReplaceDeviceIndex = -1;
	for ( INT JoystickIndex=0; JoystickIndex < NumJoysticks; ++JoystickIndex )
	{
		FJoystickInfo& JoystickInfo = UWindowsClient::Joysticks( JoystickIndex );
		if ( Instance->guidInstance == JoystickInfo.DeviceGUID )
		{
			return DIENUM_CONTINUE;
		}

		// See if we have any devices we can replace.
		if ( ReplaceDeviceIndex < 0 && JoystickInfo.DirectInput8Joystick == NULL )
		{
			ReplaceDeviceIndex = JoystickIndex;
		}
	}

	// Don't add XInput controllers like this (they're pre-created).
	if ( IsXInputDevice(&Instance->guidProduct) )
	{
		// Use a FIFO among the XInput controllers to store this GUID.
		// It doesn't have to match the any particular controller, just so it gets caught
		// by the loop above. Calling IsXInputDevice() is really slow. :(
		UWindowsClient::Joysticks( GXInputGUIDIndex++ ).DeviceGUID = Instance->guidInstance;
		GXInputGUIDIndex = GXInputGUIDIndex % JOYSTICK_NUM_XINPUT_CONTROLLERS;
		return DIENUM_CONTINUE;
	}

	// Add a new device.
	LPDIRECTINPUTDEVICE8 DirectInput8Joystick = NULL;
	if( SUCCEEDED( UWindowsClient::DirectInput8->CreateDevice( Instance->guidInstance, &DirectInput8Joystick, NULL ) ) ) 
	{
		DIDEVCAPS JoystickCaps;
		JoystickCaps.dwSize = sizeof(JoystickCaps);

		verify( SUCCEEDED( DirectInput8Joystick->SetDataFormat( &c_dfDIJoystick2 ) ) );
		verify( SUCCEEDED( DirectInput8Joystick->GetCapabilities( &JoystickCaps ) ) );
		verify( SUCCEEDED( DirectInput8Joystick->EnumObjects( EnumAxesCallback, DirectInput8Joystick, DIDFT_AXIS ) ) );
	
		EJoystickType JoystickType = JOYSTICK_None;

		// Support X360 controller
		if( JoystickCaps.dwAxes			== 5
			&&	JoystickCaps.dwButtons	== 10
			&&	JoystickCaps.dwPOVs		== 1 )
		{
			debugf(TEXT("Found X360 controller"));
			JoystickType = JOYSTICK_X360;
		}

		// Xbox Type S controller with old drivers.
		if( JoystickCaps.dwAxes		== 4 
		&&	JoystickCaps.dwButtons	== 16 
		&&	JoystickCaps.dwPOVs		== 1 )
		{
			debugf(TEXT("Found Xbox Type S controller with old drivers"));
			JoystickType = JOYSTICK_Xbox_Type_S;
		}

		// Xbox Type S controller with new drivers.
		if( JoystickCaps.dwAxes		== 7
		&&	JoystickCaps.dwButtons	== 24 
		&&	JoystickCaps.dwPOVs		== 1
		)
		{
			debugf(TEXT("Found Xbox Type S controller with new drivers"));
			JoystickType = JOYSTICK_Xbox_Type_S;
		}

		// PS2 controller (old converter).
		if( JoystickCaps.dwAxes		== 5
		&&	JoystickCaps.dwButtons	== 16 
		&&	JoystickCaps.dwPOVs		== 1
		)
		{
			debugf(TEXT("Found PS2 controller with old converter"));
			JoystickType = JOYSTICK_PS2_Old_Converter;
		}

		// PS2 controller (new converter).
		if( JoystickCaps.dwAxes		== 4
		&&	JoystickCaps.dwButtons	== 12
		&&	JoystickCaps.dwPOVs		== 1
		)
		{
			debugf(TEXT("Found PS2 controller with new converter"));
			JoystickType = JOYSTICK_PS2_New_Converter;
		}

		if(JoystickType != JOYSTICK_None)
		{
			// Is this replacing another (disconnected device)?
			FJoystickInfo* JoystickInfo;
			if ( ReplaceDeviceIndex >= 0 )
			{
				JoystickInfo = &UWindowsClient::Joysticks(ReplaceDeviceIndex);
				JoystickInfo->ControllerId = ReplaceDeviceIndex;
			}
			else
			{
				JoystickInfo = new(UWindowsClient::Joysticks) FJoystickInfo;
				JoystickInfo->ControllerId = UWindowsClient::Joysticks.Num() - 1;
			}
			JoystickInfo->DirectInput8Joystick = DirectInput8Joystick;
			JoystickInfo->JoystickType = JoystickType;
			JoystickInfo->DeviceGUID = Instance->guidInstance;

			appMemzero(JoystickInfo->JoyStates, sizeof(JoystickInfo->JoyStates));
			appMemzero(JoystickInfo->NextRepeatTime, sizeof(JoystickInfo->NextRepeatTime));
		}
		else
		{
			DirectInput8Joystick->Release();
			DirectInput8Joystick = NULL;
		}
	}

	return DIENUM_CONTINUE;
}


BOOL CALLBACK EnumAxesCallback( LPCDIDEVICEOBJECTINSTANCE Instance, LPVOID Context )
{
	LPDIRECTINPUTDEVICE8 DirectInput8Joystick = (LPDIRECTINPUTDEVICE8)Context;
	check(DirectInput8Joystick);

	DIPROPRANGE Range; 
	Range.diph.dwSize       = sizeof(DIPROPRANGE); 
	Range.diph.dwHeaderSize = sizeof(DIPROPHEADER); 
	Range.diph.dwHow        = DIPH_BYOFFSET; 
	Range.diph.dwObj        = Instance->dwOfs; // Specify the enumerated axis

	// Ideally we'd like a range of +/- 1 though sliders can't go negative so we'll map 0..65535 to +/- 1 when polling.
	Range.lMin              = 0;
	Range.lMax              = 65535;

	// Set the range for the axis
	DirectInput8Joystick->SetProperty( DIPROP_RANGE, &Range.diph );

	return DIENUM_CONTINUE;
}


//
//	Static variables.
//
TArray<FWindowsViewport*>	UWindowsClient::Viewports;
LPDIRECTINPUT8				UWindowsClient::DirectInput8;
LPDIRECTINPUTDEVICE8		UWindowsClient::DirectInput8Mouse;
TArray<FJoystickInfo>		UWindowsClient::Joysticks;
