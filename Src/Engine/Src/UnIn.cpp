/*=============================================================================
	UnIn.cpp: Unreal input system.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "EngineUserInterfaceClasses.h"

IMPLEMENT_CLASS(UInput);
IMPLEMENT_CLASS(UPlayerInput);

//
//	UInput::FindButtonName - Find a button.
//
BYTE* UInput::FindButtonName( const TCHAR* ButtonName )
{
	FName Button( ButtonName, FNAME_Find );
	if( Button == NAME_None )
		return NULL;

	BYTE* Ptr = (BYTE*) NameToPtr.FindRef( Button );
	if( Ptr == NULL )
	{
		for(const UObject* Object = this;Object;Object = Object->GetOuter())
		{
			for( UProperty* Property = Object->GetClass()->PropertyLink; Property; Property = Property->PropertyLinkNext )
			{
				if( (Property->PropertyFlags & CPF_Input) != 0 && Property->GetFName()==Button && Property->IsA(UByteProperty::StaticClass()) )
				{
					Ptr = (BYTE*)Object + Property->Offset;
					NameToPtr.Set( Button, Ptr );
					return Ptr;
				}
			}
		}
	}

	return Ptr;
}

//
//	UInput::FindAxisName - Find an axis.
//
FLOAT* UInput::FindAxisName( const TCHAR* ButtonName )
{
	FName Button( ButtonName, FNAME_Find );
	if( Button == NAME_None )
		return NULL;

	FLOAT* Ptr = (FLOAT*) NameToPtr.FindRef( Button );
	if( Ptr == NULL )
	{
		for(const UObject* Object = this;Object;Object = Object->GetOuter())
		{
			for ( UProperty* Property = Object->GetClass()->PropertyLink; Property; Property = Property->PropertyLinkNext )
			{
				if ( (Property->PropertyFlags&CPF_Input) != 0 && Property->GetFName() == Button && Property->IsA(UFloatProperty::StaticClass()) )
				{
					Ptr = (FLOAT*) ((BYTE*) Object + Property->Offset);
					NameToPtr.Set( Button, Ptr );
					return Ptr;
				}
			}
		}
	}

	return Ptr;
}

//
//	FindKeyBind - the 3240 exe has no script-visible UInput::GetBind(Name) any more: the lookup returns the
//	matching FKeyBind itself (exe 0x10C46CE0, used by InputKey 0x10C47B00 / IsSystemKey 0x10C46F70 and, with
//	the command string, by InputAxis 0x10C47770 via 0x10C47580).
//	PORT3240: kept as file-static helpers because the UInput cpptext lives in a header owned by another agent.
//
static const FKeyBind* FindKeyBind(const UInput* Input, FName Key)
{
	UBOOL	Control = Input->PressedKeys.FindItemIndex(KEY_LeftControl) != INDEX_NONE || Input->PressedKeys.FindItemIndex(KEY_RightControl) != INDEX_NONE,
			Shift = Input->PressedKeys.FindItemIndex(KEY_LeftShift) != INDEX_NONE || Input->PressedKeys.FindItemIndex(KEY_RightShift) != INDEX_NONE,
			Alt = Input->PressedKeys.FindItemIndex(KEY_LeftAlt) != INDEX_NONE || Input->PressedKeys.FindItemIndex(KEY_RightAlt) != INDEX_NONE;

	for(INT BindIndex = Input->Bindings.Num()-1; BindIndex >= 0; BindIndex--)
	{
		const FKeyBind&	Bind = Input->Bindings(BindIndex);
		if(Bind.Name == Key && (!Bind.Control || Control) && (!Bind.Shift || Shift) && (!Bind.Alt || Alt))
			return &Bind;
	}

	return NULL;
}

static FString GetKeyBindCommand(const UInput* Input, FName Key)
{
	const FKeyBind* Bind = FindKeyBind(Input, Key);
	return Bind ? FString(*Bind->Command) : FString(TEXT(""));
}

/**
 * PORT3240 (retail 0x10C482D0): TRUE when Name is one of the engine's input key names. The exe keeps every KEY_* name in a
 * TMap (0x12361C48, filled next to the KEY_* globals by 0x10A90DA0 and only read here and by 0x10A87320); a lookup in that
 * map is the same as testing the 142 KEY_* names of UnKeys.h.
 */
static UBOOL Port3240_IsInputKeyName(FName Name)
{
	#define DEFINE_KEY(KeyName, Unused) if( Name == KEY_##KeyName ) return TRUE;
	#include "UnKeys.h"
	return FALSE;
}

/**
 * Returns the Name of a bind using the bind's Command as the key.
 * PORT3240 (retail 0x10C482D0, Huxley's version; its only caller is UHuxleyProfileSettings::GetBindKeyFromCommand 0x111EB620):
 * the search command is trimmed; walking down from StartBindIndex (or the last bind), only binds whose Name is None or an input
 * key are looked at (alias binds such as Name="Fire" are skipped), and a bind matches when one of its '|'-separated commands,
 * trimmed, equals the search command case-insensitively. The later-UE3 "Command.InStr(KeyCommand)" substring test also matched
 * alias binds and commands like "OnRelease StopFire", so UHuxleyProfileSettings::UpdateInputBindingsFrom (0x111F1940) renamed or
 * cleared the wrong binds and LeftMouseButton lost its "Fire" bind (no player could fire on the port).
 */
FString UInput::GetBindNameFromCommand(const FString& KeyCommand, INT* StartBindIndex) const
{
	FString NameResult;
	FString SearchCommand = KeyCommand;
	SearchCommand.Trim();				// 0x1090B710 (in place)
	SearchCommand.TrimTrailing();		// 0x10C47460 (in place)

	// init the BindIndex based on whether one was passed in and whether it has a valid index assigned to it
	INT BindIndex = (!StartBindIndex || *StartBindIndex==-1) ? Bindings.Num()-1 : *StartBindIndex;

	if ( BindIndex > -1 && BindIndex < Bindings.Num() )
	{
		for( ; BindIndex >= 0; BindIndex-- )
		{
			const FKeyBind& Bind = Bindings(BindIndex);
			if( Bind.Name == NAME_None || Port3240_IsInputKeyName(Bind.Name) )
			{
				TArray<FString> Commands;
				Bind.Command.ParseIntoArray(&Commands, TEXT("|"), TRUE);
				for( INT CommandIndex = 0; CommandIndex < Commands.Num(); CommandIndex++ )
				{
					FString& Command = Commands(CommandIndex);
					Command.Trim();
					Command.TrimTrailing();
					if( appStricmp(*Command, *SearchCommand) == 0 )
					{
						NameResult = Bind.Name.ToString();
						break;
					}
				}
				if( NameResult.Len() )
				{
					break;
				}
			}
		}
	}

	// didn't find a bind so set the variables appropriately
	if ( BindIndex < 0 || BindIndex >= Bindings.Num() )
	{
		NameResult = TEXT("");
		if (StartBindIndex)
		{
			*StartBindIndex = -1;
		}
	}
	// found a bind so set the index in case one was passed in
	else if (StartBindIndex)
	{
		*StartBindIndex = BindIndex;
	}
	return NameResult;
}

// Checks to see if InKey is pressed down

UBOOL UInput::IsPressed( FName InKey ) const
{
	return ( PressedKeys.FindItemIndex( InKey ) != INDEX_NONE );
}

UBOOL UInput::IsCtrlPressed() const
{
	return ( IsPressed( KEY_LeftControl ) || IsPressed( KEY_RightControl ) );
}

UBOOL UInput::IsShiftPressed() const
{
	return ( IsPressed( KEY_LeftShift ) || IsPressed( KEY_RightShift ) );
}

UBOOL UInput::IsAltPressed() const
{
	return ( IsPressed( KEY_LeftAlt ) || IsPressed( KEY_RightAlt ) );
}

//
//	UInput::ExecInputCommands - Execute input commands.
//

void UInput::ExecInputCommands( const TCHAR* Cmd, FOutputDevice& Ar )
{
	INT CmdLen = appStrlen(Cmd);
	TCHAR* Line = (TCHAR*)appMalloc(sizeof(TCHAR)*(CmdLen+1));

	while( ParseLine( &Cmd, Line, CmdLen+1) )		// The ParseLine function expects the full array size, including the NULL character.
	{
		const TCHAR* Str = Line;
		if(CurrentEvent == IE_Pressed || (CurrentEvent == IE_Released && ParseCommand(&Str,TEXT("OnRelease"))))
		{
			APlayerController*	Actor = Cast<APlayerController>(GetOuter());

			if(ScriptConsoleExec(Str,Ar,this))
				continue;
			else if(Exec(Str,Ar))
				continue;
			else if(Actor && Actor->Player && Actor->Player->Exec(Str,Ar))
				continue;
		}
		else
			Exec(Str,Ar);
	}

	appFree(Line);
}

//
//	UInput::Exec - Execute a command.
//
UBOOL UInput::Exec(const TCHAR* Str,FOutputDevice& Ar)
{
	TCHAR Temp[256];
	static UBOOL InAlias=0;

	if( ParseCommand( &Str, TEXT("BUTTON") ) )
	{
		// Normal button.
		BYTE* Button;
		if( ParseToken( Str, Temp, ARRAY_COUNT(Temp), 0 ) )
		{
			if	( (Button=FindButtonName(Temp))!=NULL )
			{
				if( CurrentEvent == IE_Pressed )
					*Button = 1;
				else if( CurrentEvent == IE_Released && *Button )
					*Button = 0;
			}
			else Ar.Log( TEXT("Bad Button command") );
		}
		else Ar.Log( TEXT("Bad Button command") );
		return 1;
	}
	else if( ParseCommand( &Str, TEXT("PULSE") ) )
	{
		// Normal button.
		BYTE* Button;
		if( ParseToken( Str, Temp, ARRAY_COUNT(Temp), 0 ) )
		{
			if	( (Button=FindButtonName(Temp))!=NULL )
			{
				if( CurrentEvent == IE_Pressed )
					*Button = 1;
			}
			else Ar.Log( TEXT("Bad Button command") );
		}
		else Ar.Log( TEXT("Bad Button command") );
		return 1;
	}
	else if( ParseCommand( &Str, TEXT("TOGGLE") ) )
	{
		// Toggle button.
		BYTE* Button;
		if
		(	ParseToken( Str, Temp, ARRAY_COUNT(Temp), 0 )
		&&	((Button=FindButtonName(Temp))!=NULL) )
		{
			if( CurrentEvent == IE_Pressed )
				*Button ^= 0x80;
		}
		else Ar.Log( TEXT("Bad Toggle command") );
		return 1;
	}
	else if( ParseCommand( &Str, TEXT("AXIS") ) )
	{
		// Axis movement.
		FLOAT* Axis;
		if(	
			ParseToken( Str, Temp, ARRAY_COUNT(Temp), 0 ) 
		&& (Axis=FindAxisName(Temp))!=NULL )
		{
			if( CurrentEvent == IE_Axis )
			{
				FLOAT	Speed			= 1.f, 
						DeadZone		= 0.f,
						AbsoluteAxis	= 0.f;
				INT		InvertMultiplier= 1;

				Parse( Str, TEXT("SPEED=")			, Speed				);
				Parse( Str, TEXT("INVERT=")			, InvertMultiplier	);
				Parse( Str, TEXT("DEADZONE=")		, DeadZone			);
				Parse( Str, TEXT("ABSOLUTEAXIS=")	, AbsoluteAxis		);

				// Axis is expected to be in -1 .. 1 range if dead zone is used.
				if( DeadZone > 0.f && DeadZone < 1.f )
				{
					// We need to translate and scale the input to the +/- 1 range after removing the dead zone.
					if( CurrentDelta > 0 )
					{
						CurrentDelta = Max( 0.f, CurrentDelta - DeadZone ) / (1.f - DeadZone);
					}
					else
					{
						CurrentDelta = -Max( 0.f, -CurrentDelta - DeadZone ) / (1.f - DeadZone);
					}
				}
				
				// Absolute axis like joysticks need to be scaled by delta time in order to be framerate independent.
				if( AbsoluteAxis )
				{
					Speed *= CurrentDeltaTime * AbsoluteAxis;
				}

				UpdateAxisValue( Axis, Speed * InvertMultiplier * CurrentDelta );
			}
		}
		else Ar.Logf( TEXT("%s Bad Axis command"),Str );
		return 1;
	}
	else if ( ParseCommand( &Str, TEXT("COUNT") ) )
	{
		BYTE *Count;
		if
		(	ParseToken( Str, Temp, ARRAY_COUNT(Temp), 0 ) 
		&& (Count=FindButtonName(Temp))!=NULL )
		{
			*Count += 1;
		}
		else Ar.Logf( TEXT("%s Bad Count command"),Str );
		return 1;
	}
	else if( ParseCommand( &Str, TEXT("KEYBINDING") ) && ParseToken( Str, Temp, ARRAY_COUNT(Temp), 0 ) )
	{
		FName	KeyName(Temp,FNAME_Find);
		if(KeyName != NAME_None)
		{
			for(UINT BindIndex = 0;BindIndex < (UINT)Bindings.Num();BindIndex++)
			{
				if(Bindings(BindIndex).Name == KeyName)
				{
					Ar.Logf(TEXT("%s"),*Bindings(BindIndex).Command);
					break;
				}
			}
		}

		return 1;
	}
	else if( !InAlias && ParseToken( Str, Temp, ARRAY_COUNT(Temp), 0 ) )
	{
		FName	KeyName(Temp,FNAME_Find);
		if(KeyName != NAME_None)
		{
			for(INT BindIndex = Bindings.Num() - 1; BindIndex >= 0; BindIndex--)
			{
				if(Bindings(BindIndex).Name == KeyName)
				{
					InAlias = 1;
					ExecInputCommands(*Bindings(BindIndex).Command,Ar);
					InAlias = 0;
					return 1;
				}
			}
		}
	}

	return 0;
}

//
//	UInput::InputKey
//
UBOOL UInput::InputKey(INT ControllerId,FName Key,EInputEvent Event,FLOAT AmountDepressed,UBOOL bGamepad)
{
	switch(Event)
	{
	case IE_Pressed:
		if(PressedKeys.FindItemIndex(Key) != INDEX_NONE)
		{
			debugfSuppressed(NAME_Input, TEXT("Received pressed event for key %s that was already pressed (%s)"), *Key.ToString(), *GetFullName());
			return FALSE;
		}
		PressedKeys.AddUniqueItem(Key);
		break;

	case IE_Released:
		if(!PressedKeys.RemoveItem(Key))
		{
			debugfSuppressed(NAME_Input, TEXT("Received released event for key %s but key was never pressed (%s)"), *Key.ToString(), *GetFullName());
			return FALSE;
		}
		break;
	default:
		break;
	};

	CurrentEvent		= Event;
	CurrentDelta		= 0.0f;
	CurrentDeltaTime	= 0.0f;

	// exe 0x10C47B00: look up the bind; while the owning PlayerController is in cinematic mode (Outer flag
	// 0x8000) only binds with SystemKey execute, everything else is swallowed.
	const FKeyBind* Bind = FindKeyBind(this, Key);
	const FString Command = Bind ? FString(*Bind->Command) : FString(TEXT(""));
	APlayerController* PCOuter = Cast<APlayerController>(GetOuter());
	if( PCOuter && PCOuter->bCinematicMode && (!Bind || !Bind->SystemKey) )
	{
		return TRUE;
	}
	if(Command.Len())
	{
		ExecInputCommands(*Command,*GLog);
		return TRUE;
	}
	return FALSE;
}

/** PORT3240: exe 0x10C46F70 (UInteraction slot 74). */
UBOOL UInput::IsSystemKey(INT ControllerId,FName Key,EInputEvent Event,FLOAT AmountDepressed,UBOOL bGamepad)
{
	const FKeyBind* Bind = FindKeyBind(this, Key);
	return Bind != NULL && Bind->SystemKey;
}

//
//	UInput::InputAxis
//
UBOOL UInput::InputAxis(INT ControllerId,FName Key,FLOAT Delta,FLOAT DeltaTime, UBOOL bGamepad)
{
	CurrentEvent		= IE_Axis;
	CurrentDelta		= Delta;
	CurrentDeltaTime	= DeltaTime;

	// exe 0x10C47770: no Super call; returns whether a bind command was executed
	const FString Command = GetKeyBindCommand(this, Key);
	if(Command.Len())
	{
		ExecInputCommands(*Command,*GLog);
		return TRUE;
	}
	return FALSE;
}

/**
 * Webzen addition (UInput vtable slot 75, exe 0x10C47850): the best key bind whose command equals Command
 * (case-insensitive), preferring keyboard/mouse keys unless the gamepad is active.
 * The exe's gamepad-active test 0x10BB5270 always returns 0 on PC (keyboard mode); the boundary global 0x123D93BC is
 * FName(XboxTypeS_LeftX), set at 0x10A934D7.
 */
FName UInput::GetBestBindForCommand(const FString& Command)
{
	const UBOOL bGamepad = FALSE;
	const INT FirstGamepadKey = KEY_XboxTypeS_LeftX.GetIndex();
	for( INT BindIndex = 0; BindIndex < Bindings.Num(); BindIndex++ )
	{
		const FKeyBind& Bind = Bindings(BindIndex);
		if( appStricmp(*Bind.Command, *Command) != 0 )
		{
			continue;
		}
		if( bGamepad ? (Bind.Name.GetIndex() >= FirstGamepadKey) : (Bind.Name.GetIndex() < FirstGamepadKey) )
		{
			return Bind.Name;
		}
	}
	return NAME_None;
}

/** Directly apply delta to the axis */
void UInput::UpdateAxisValue( FLOAT* Axis, FLOAT Delta )
{
	*Axis += Delta;
}

//
//	UInput::Tick - Read input for the viewport.
//
void UInput::Tick(FLOAT DeltaTime)
{
	if(DeltaTime != -1.f)
	{
		// Update held keys with IE_Repeat.
		for(UINT PressedIndex = 0;PressedIndex < (UINT)PressedKeys.Num();PressedIndex++)
		{
			// calling InputAxis here is intentional - we just want to execute the same stuff that happens in InputAxis, even though the PressedKeys array
			// is only filled by InputKey.
			InputAxis(0,PressedKeys(PressedIndex),1,DeltaTime);
		}
	}
	else
	{
		// Initialize axis array if needed.
		if( !AxisArray.Num() )
		{
			for( UProperty* Property = GetClass()->PropertyLink; Property; Property = Property->PropertyLinkNext )
			{
				if( (Property->PropertyFlags & CPF_Input) != 0 && Property->IsA(UFloatProperty::StaticClass()) )
				{
					for ( INT ArrayIndex = 0; ArrayIndex < Property->ArrayDim; ArrayIndex++ )
					{
						AxisArray.AddUniqueItem( (FLOAT*) ((BYTE*)this + Property->Offset + ArrayIndex * Property->ElementSize) );
					}
				}
			}
		}

		// Reset axis.
		for( INT i=0; i<AxisArray.Num(); i++ )
		{
			*AxisArray(i) = 0;
		}
	}

	Super::Tick(DeltaTime);
}

//
//	UInput::ResetInput - Reset the input system's state.
//
void UInput::ResetInput()
{
	FlushPressedKeys();

	// Reset all input variables.
	for( UProperty* Property = GetClass()->PropertyLink; Property; Property = Property->PropertyLinkNext )
	{
		if ( (Property->PropertyFlags&CPF_Input) != 0 )
		{
			for ( INT ArrayIndex = 0; ArrayIndex < Property->ArrayDim; ArrayIndex++ )
			{
				Property->ClearValue( (BYTE*)this + Property->Offset + ArrayIndex * Property->ElementSize );
			}
		}
	}
}


/* ==========================================================================================================
	UPlayerInput
========================================================================================================== */
/**
 * Generates an IE_Released event for each key in the PressedKeys array, then clears the array.  Should be called when another
 * interaction which swallows some (but perhaps not all) input is activated.
 */
void UPlayerInput::FlushPressedKeys()
{
	APlayerController* PlayerOwner = GetOuterAPlayerController();
	ULocalPlayer* LocalPlayer = Cast<ULocalPlayer>(GetOuterAPlayerController()->Player);
	if ( LocalPlayer != NULL )
	{
		TArray<FName> PressedKeyCopy = PressedKeys;
		for ( INT KeyIndex = 0; KeyIndex < PressedKeyCopy.Num(); KeyIndex++ )
		{
			FName Key = PressedKeyCopy(KeyIndex);

			// simulate a release event for this key so that the PlayerInput code can perform any cleanup required
			if ( DELEGATE_IS_SET(OnReceivedNativeInputKey) )
			{
				delegateOnReceivedNativeInputKey(LocalPlayer->ControllerId, Key, IE_Released, 0);
			}

			InputKey(LocalPlayer->ControllerId, Key, IE_Released, 0);
		}
	}

	Super::FlushPressedKeys();
}

// Catch input from gamepad so we can choose to apply aim assist or not
UBOOL UPlayerInput::InputKey( INT ControllerId, FName Key, enum EInputEvent Event, FLOAT AmountDepressed, UBOOL bGamepad )
{
	if( Key != KEY_LeftShift	&& 
		Key != KEY_RightShift	&&
		Key != KEY_LeftControl	&&
		Key	!= KEY_RightControl	&&
		Key != KEY_LeftAlt		&&
		Key	!= KEY_RightAlt		)
	{
		bUsingGamepad = bGamepad;
	}

	return Super::InputKey( ControllerId, Key, Event, AmountDepressed, bGamepad );
}

// Store key name for this axis so we can use it on update
UBOOL UPlayerInput::InputAxis( INT ControllerId, FName Key, FLOAT Delta, FLOAT DeltaTime, UBOOL bGamepad )
{
	//@todo  there must be some way of directly getting the mouse sampling rate from directinput
	if ( Key == KEY_MouseX )
	{
		// calculate sampling time
		// make sure not first non-zero sample
		if ( SmoothedMouse[0] > 0 )
		{
			// not first non-zero
			MouseSamplingTotal += DeltaTime;
			MouseSamples++;
		}
	}

	LastAxisKeyName = Key;
	return Super::InputAxis( ControllerId, Key, Delta, DeltaTime, bGamepad );
}

void UPlayerInput::UpdateAxisValue( FLOAT* Axis, FLOAT Delta )
{
	if( Delta != 0.f )
	{
		// Catch input from gamepad so we can choose to apply aim assist or not
		if( LastAxisKeyName == KEY_XboxTypeS_LeftX	||
			LastAxisKeyName == KEY_XboxTypeS_LeftY	||
			LastAxisKeyName == KEY_XboxTypeS_RightX ||
			LastAxisKeyName == KEY_XboxTypeS_RightY	||
			// PORT3240: retail 0x10C4707D-0x10C470BB also counts the SIXAXIS motion axes as gamepad input
			LastAxisKeyName == KEY_SIXAXIS_AccelX	||
			LastAxisKeyName == KEY_SIXAXIS_AccelY	||
			LastAxisKeyName == KEY_SIXAXIS_AccelZ	||
			LastAxisKeyName == KEY_SIXAXIS_Gyro		)
		{
			bUsingGamepad = TRUE;
		}
		else
		{
			bUsingGamepad = FALSE;
		}
	}

	Super::UpdateAxisValue( Axis, Delta );
}


/// EOF



