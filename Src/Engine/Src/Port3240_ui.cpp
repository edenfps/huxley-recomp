/*=============================================================================
	Port3240_ui.cpp: UI engine code that exists only in Huxley's 3240 engine (absent or different in the 490 tree).

	Written for the HuxleyUI link wave. Every function here is the engine-side half of something HuxleyMMOGame.exe's
	Huxley code (recomp/Src/HuxleyUI) calls; the exe addresses are given so the bodies can be checked against IDA.
	Anything that touches a 3240-only member of a Gears class uses the exe's raw offset (the 3240 class layouts are not in
	the headers yet) and says so.
=============================================================================*/

#include "EnginePrivate.h"
#include "CanvasScene.h"
#include "EngineUserInterfaceClasses.h"
#include "EngineUIPrivateClasses.h"

// PORT3240: always-on compile time layout check (the raw offsets that the retail exe uses)
#ifndef HX_UI_LAYOUT_CHECK
	#define HX_UI_LAYOUT_CAT2(a,b) a##b
	#define HX_UI_LAYOUT_CAT(a,b) HX_UI_LAYOUT_CAT2(a,b)
	#define HX_UI_LAYOUT_CHECK(expr) typedef BYTE HX_UI_LAYOUT_CAT(HxUILayoutCheck_,__COUNTER__)[(expr) ? 1 : -1]
#endif

/*-----------------------------------------------------------------------------
	UI action key names added by Huxley (created by the name init 0x10C42EA0 next to UIKEY_Clicked, 0x123DC268).
	0x123DC270 AltClicked, 0x123DC278 QuickTransaction, 0x123DC280 ScrollUp, 0x123DC288 ScrollDown, 0x123DC290 PrevText,
	0x123DC298 NextText, 0x123DC2A0 ToggleIME, 0x123DC2C0 MoveCursorUp, 0x123DC2C8 MoveCursorDown, 0x123DC2F8 MouseSelect.
	They must be set by Port3240_InitUIKeyNames(); the 490 UUIInteraction::InitializeUIInputAliasNames does not know them,
	so it has to call it (header change: UnUIKeys.h should gain these names - see the link report).
-----------------------------------------------------------------------------*/

// PORT3240: the ten Huxley UIKEY_* names now live in UnUIKeys.h (defined in UnInteraction.cpp, initialised by
// UUIInteraction::InitializeUIInputAliasNames), so they no longer need to be defined here.

/**
 * The exe's global KEY_* name table: 142 contiguous FNames at 0x123D9064 (set by 0x10A90DA0), in declaration order of the
 * engine's UnKeys.h (UnKeys.h now ends with IME and SnapShot, like the exe).
 */
FName HxKeyNameTable[142];

void Port3240_InitUIKeyNames()
{
	INT KeyIndex = 0;
	#define DEFINE_KEY(Name, Unused) HxKeyNameTable[KeyIndex++] = KEY_##Name;
	#include "UnKeys.h"
	check(KeyIndex == 142);
}

/*-----------------------------------------------------------------------------
	3240 FUITextStyleOverride setters (the 3240 struct keeps TextAlignment as two floats at +0x28 and the override bits as
	one dword at +0x40; the 490 struct has BYTE alignments and per-bit setters).
-----------------------------------------------------------------------------*/

// 0x10E93560: copies the colour into the override, sets override bit 0. Returns whether the value or the flag changed.
UBOOL Port3240_UITextStyleOverride_SetDrawColor(void* This, const FLinearColor* Color)
{
	FLOAT* Floats = (FLOAT*)This;
	DWORD& Flags = *(DWORD*)((BYTE*)This + 0x40);
	const UBOOL bChanged = Floats[0] != Color->R || Floats[1] != Color->G || Floats[2] != Color->B || Floats[3] != Color->A;
	Floats[0] = Color->R;
	Floats[1] = Color->G;
	Floats[2] = Color->B;
	const DWORD OldFlags = Flags;
	Floats[3] = Color->A;
	Flags |= 1;
	return (OldFlags & 1) != 1 || bChanged;
}

// 0x10E93B90: TextAlignment[Orientation] (float at +0x28) = Alignment, sets override bit 8 (0x100).
UBOOL Port3240_UITextStyleOverride_SetAlignment(void* This, INT Orientation, FLOAT Alignment)
{
	FLOAT& Slot = *((FLOAT*)This + 10 + Orientation);
	DWORD& Flags = *(DWORD*)((BYTE*)This + 0x40);
	const FLOAT Old = Slot;
	Slot = Alignment;
	const DWORD OldFlags = Flags;
	Flags |= 0x100;
	return (OldFlags & 0x100) != 0x100 || Old != Alignment;
}

/*-----------------------------------------------------------------------------
	3240 FUICombinedStyleData (0x8C bytes)
-----------------------------------------------------------------------------*/

// 0x10E95DC0: FUICombinedStyleData::operator= - a field-wise copy that covers every byte of the 0x88 byte body and bit 0 of the
// trailing dword (the other bits of that dword are left alone).
void Port3240_CopyCombinedStyleData(void* Dest, const void* Source)
{
	appMemcpy(Dest, Source, 0x88);
	DWORD& DestFlags = *(DWORD*)((BYTE*)Dest + 0x88);
	const DWORD SourceFlags = *(const DWORD*)((const BYTE*)Source + 0x88);
	DestFlags ^= (DestFlags ^ SourceFlags) & 1;
}

// 0x10D4BD10 (stdcall on the component): applies the component's StyleCustomization (custom coordinates / colour / opacity /
// formatting) onto the style data passed in, which the caller default-constructed (0x10E95DA0). 490 name: CustomizeAppliedStyle.
void Port3240_DrawImage_GetImageStyle(UUIComp_DrawImage* Component, void* OutStyle)
{
	Component->CustomizeAppliedStyle(*(FUICombinedStyleData*)OutStyle);
}

/*-----------------------------------------------------------------------------
	FSettingsData (3240): Type byte at +0, the string value is a raw TCHAR pointer at +8 (the 490 struct keeps it in an FString).
-----------------------------------------------------------------------------*/

// 0x10AF9AC0: Type == 4 (string) with a non-NULL pointer -> copies it, otherwise the empty string.
void Port3240_SettingsData_GetStringValue(const void* SettingsData, FString& OutValue)
{
	const TCHAR* Value = *(const TCHAR* const*)((const BYTE*)SettingsData + 8);
	if (*(const BYTE*)SettingsData == 4 && Value != NULL)
	{
		OutValue = Value;
	}
	else
	{
		OutValue = TEXT("");
	}
}

/*-----------------------------------------------------------------------------
	3240 editbox string component: caret/selection (see the members in the section at the end of this file).
-----------------------------------------------------------------------------*/

// The raw-offset accessors that used to live here are gone: UUIComp_DrawStringEditbox now has the 3240 members
// (UserText +0x1A0, StringCaret.CaretPosition +0x1C0, SelectionRegion +0x1C8/+0x1CC). The free functions below stay as thin
// wrappers so the recomp call sites keep working.

// 0x10D4C730: -1 leaves that end alone. Returns whether either end was set.
UBOOL Port3240_UIEditbox_SetSelection(UUIComp_DrawStringEditbox* Comp, INT SelStart, INT SelEnd)
{
	return Comp->SetSelectionRange(SelStart, SelEnd);
}

// 0x10D53DE0: orders the two selection ends into OutStart/OutEnd and returns TRUE when a non-empty selection exists that fits
// the text.
UBOOL Port3240_UIEditbox_GetSelectionRange(UUIComp_DrawStringEditbox* Comp, INT* OutStart, INT* OutEnd)
{
	return Comp->GetSelectionRange(*OutStart, *OutEnd);
}

// 0x10D5AE80: UUIComp_DrawStringEditbox::SetCaretPosition(NewCaretPosition, bExtendSelection) in 3240.
UBOOL Port3240_UIEditbox_SetCaretPosition(UUIComp_DrawStringEditbox* Comp, INT NewCaretPosition, UBOOL bExtendSelection)
{
	return Comp->SetCaretPosition(NewCaretPosition, bExtendSelection);
}

// 0x10D5AF50: UUIComp_DrawStringEditbox::SetUserText in 3240 (case-insensitive "unchanged" test, clears the selection).
UBOOL Port3240_UIEditbox_SetUserText(UUIComp_DrawStringEditbox* Comp, const FString& NewValue)
{
	return Comp->SetUserText(NewValue);
}

/*-----------------------------------------------------------------------------
	UUIString (3240)
-----------------------------------------------------------------------------*/

// 0x10E89A70: height of the font's reference glyph - the '0' glyph, else the 'A' glyph; 0 when the string has no usable font.
// 3240 FFontCharacter is 24 bytes (StartU, StartV, USize, VSize, BYTE TextureIndex, ..., VerticalOffset).
struct FHxFontCharacter3240
{
	INT StartU, StartV, USize, VSize;
	BYTE TextureIndex;
	INT VerticalOffset;
};

// Resolves a glyph through the font's remap (or the 127 "null" glyph); returns the character entry when its texture page exists.
static const FHxFontCharacter3240* HxFont_FindGlyph(UFont* Font, TCHAR Glyph)
{
	WORD Code = 127;
	if (Font->IsRemapped)
	{
		const WORD* Mapped = Font->CharRemap.Find((WORD)Glyph);
		Code = Mapped ? *Mapped : 127;
	}
	else if (Font->Characters.Num() > Glyph)
	{
		Code = ((const FHxFontCharacter3240*)Font->Characters.GetData())[Glyph].VSize != 0 ? (WORD)Glyph : 127;
	}
	if (Code >= Font->Characters.Num())
	{
		return NULL;
	}
	const FHxFontCharacter3240* Char = &((const FHxFontCharacter3240*)Font->Characters.GetData())[Code];
	if (Char->TextureIndex >= Font->Textures.Num() || Font->Textures(Char->TextureIndex) == NULL)
	{
		return NULL;
	}
	return Char;
}

FLOAT Port3240_UIString_GetLineHeight(UUIString* This)
{
	UFont* Font = *(UFont**)((BYTE*)This + 0x88);			// StringStyleData.DrawFont
	if ((*(BYTE*)((BYTE*)This + 0xE0) & 1) == 0 || Font == NULL)
	{
		return 0.f;
	}
	const FHxFontCharacter3240* Zero = HxFont_FindGlyph(Font, TEXT('0'));
	if (Zero != NULL && Zero->USize != 0)
	{
		return (FLOAT)Zero->VSize;
	}
	const FHxFontCharacter3240* A = HxFont_FindGlyph(Font, TEXT('A'));
	return A != NULL ? (FLOAT)A->VSize : 0.f;
}

/*-----------------------------------------------------------------------------
	UUIComp_DrawString scroll position (3240): the string component of a multi-line editbox is clipped vertically so that the
	string is scrolled by Percent of its extent.
-----------------------------------------------------------------------------*/

// 0x10D4DD10
void Port3240_UIComp_DrawString_SetScrollPosition(UUIComp_DrawString* This, FLOAT Percent)
{
	UUIObject* OwnerWidget = *(UUIObject**)((BYTE*)This + 0x28);			// the owning widget
	UUIString* ValueStringObj = *(UUIString**)((BYTE*)This + 0x94);
	const FLOAT ClipStart = *(FLOAT*)((BYTE*)ValueStringObj + 0xEC) * Percent;	// StringExtent.Y * Percent

	typedef FLOAT (__thiscall *FGetPositionFn)(UUIObject*, INT Face, INT Format, UBOOL, UBOOL);
	FGetPositionFn GetPosition = *(FGetPositionFn*)(*(BYTE**)OwnerWidget + 364);	// UUIScreenObject::GetPosition(Face, Format, bIncludeParentPosition, bIgnoreDockPadding)
	const FLOAT Bottom = GetPosition(OwnerWidget, 3, 1, FALSE, FALSE);
	const FLOAT Top = GetPosition(OwnerWidget, 1, 1, FALSE, FALSE);
	const FLOAT Height = Bottom - Top;

	typedef void (__thiscall *FSetClipFn)(UUIString*, INT, INT);
	FSetClipFn SetClip = *(FSetClipFn*)(*(BYTE**)ValueStringObj + 276);			// 3240 UUIString virtual before SetValue: clips the string vertically
	SetClip(ValueStringObj, (INT)ClipStart, (INT)(Height + ClipStart));

	This->ReapplyFormatting(FALSE, TRUE, FALSE, FALSE);
}

/*-----------------------------------------------------------------------------
	UUIObject::StopAllUIAnimations (3240 virtual, vtable +524)
-----------------------------------------------------------------------------*/

// 0x10CF9080: stops every playing animation of the widget (eventStopUIAnimation(NAME_None, Seq, FALSE)), empties the AnimStack and
// then calls the same virtual on every child.
void UUIObject::StopAllUIAnimations()
{
	for (INT Index = 0; Index < AnimStack.Num(); Index++)
	{
		if (AnimStack(Index).bIsPlaying)
		{
			eventStopUIAnimation(NAME_None, AnimStack(Index).SeqRef, FALSE);
		}
	}
	AnimStack.Empty();

	for (INT ChildIndex = 0; ChildIndex < Children.Num(); ChildIndex++)
	{
		Children(ChildIndex)->StopAllUIAnimations();
	}
}

// 0x10CF0910 (UUIScreenObject slot 131): passes the call on to every child.
void UUIScreenObject::StopAllUIAnimations()
{
	for (INT ChildIndex = 0; ChildIndex < Children.Num(); ChildIndex++)
	{
		Children(ChildIndex)->StopAllUIAnimations();
	}
}

// 0x10B89E10 (UUIObject slot 173): the float properties flagged Interp.
void UUIObject::GetInterpFloatPropertyNames( TArray<FName>& OutNames )
{
	for ( TFieldIterator<UFloatProperty> It(GetClass()); It; ++It )
	{
		if ( It->PropertyFlags & CPF_Interp )
		{
			OutNames.AddItem(It->GetFName());
		}
	}
}

// 0x10B859D0 (UUIObject slot 174).
FLOAT* UUIObject::GetInterpFloatPropertyRef( FName InPropName )
{
	UProperty* Prop = FindField<UProperty>( GetClass(), *InPropName.ToString() );
	if ( Prop != NULL )
	{
		return (FLOAT*)((BYTE*)this + Prop->Offset);
	}

	GLog->Logf( TEXT("NULL == UUIObject::GetInterpFloatPropertyRef( '%s' )"), *InPropName.ToString() );
	return NULL;
}

// 0x10B7FA20 (UUIObject slot 175).
void UUIObject::RequestPositionsUpdate()
{
	RequestSceneUpdate( FALSE, TRUE, FALSE, FALSE );
}

/*-----------------------------------------------------------------------------
	Bug reporting (Core, 3240 only): the engine writes a tab separated report file and launches the external reporter.
-----------------------------------------------------------------------------*/

// 0x10A2F960: starts the external bug reporter ("-r report -l log -s screenshots -w wait -d dump").
UBOOL appLaunchBugReporter(const FString& BugReporterApp, const FString& ReportFilename, const FString& LogFilename, const FString& ScreenShotDir, INT WaitTime, const FString& DumpFilename)
{
	TCHAR CommandLine[600];	// exe 0x10A2F960: 600 characters
	appSprintf(CommandLine, TEXT("-r \"%s\" -l \"%s\" -s \"%s\" -w %i -d \"%s\""), *ReportFilename, *LogFilename, *ScreenShotDir, WaitTime, *DumpFilename);
	if (appCreateProc(*BugReporterApp, CommandLine))
	{
		return TRUE;
	}
	debugf(TEXT("Couldn't start up the Bug Reporting process!"));
	return FALSE;
}

// 0x10A2FA60: writes the bug report file - a UTF-16 text file of tab separated fields (each followed by a tab): the format version "1",
// computer name, user name, game name, platform "PC", the Engine.Engine Language (INT when empty), the local time, the engine version
// (GEngineVersion), the changelist (-AutomatedBenchmarkingChangelist= or GBuiltFromChangeList), the command line, the base directory,
// the error history, the run mode, processor counts, clock, physical / page file / virtual memory (KB), then the exe's argument order
// a4, a3, location X / Y / Z, a2. (The hook caller in Core passes (Description, MapName, PlayerName) as a2 / a3 / a4.)
UBOOL appCreateBugReport(const FString& Filename, const FString& Description, const FString& MapName, const FString& PlayerName, const FVector& PlayerLocation)
{
	FArchive* File = GFileManager->CreateFileWriter(*Filename, FILEWRITE_EvenIfReadOnly);
	if (File == NULL)
	{
		return FALSE;
	}

	TCHAR Machine[256], User[256], Game[256], Platform[32], Language[10], TimeOfReport[256], EngineVersion[32], Changelist[32], CommandLineText[0x800], BaseDir[0x104], Mode[64];
	appStrncpy(Machine, appComputerName(), ARRAY_COUNT(Machine));
	appStrncpy(User, appUserName(), ARRAY_COUNT(User));
	appStrncpy(Game, appGetGameName(), ARRAY_COUNT(Game));
	appStrncpy(Platform, TEXT("PC"), ARRAY_COUNT(Platform));
	{
		FString LanguageString;
		GConfig->GetString(TEXT("Engine.Engine"), TEXT("Language"), LanguageString, GEngineIni);
		if (LanguageString.Len() <= 0)
		{
			LanguageString = TEXT("INT");
		}
		appStrncpy(Language, *LanguageString, ARRAY_COUNT(Language));
	}
	appStrncpy(TimeOfReport, *appSystemTimeString(), ARRAY_COUNT(TimeOfReport));
	appStrncpy(EngineVersion, *FString::Printf(TEXT("%i"), GEngineVersion), ARRAY_COUNT(EngineVersion));
	{
		INT ChangelistNumber = 0;
		if (Parse(appCmdLine(), TEXT("-AutomatedBenchmarkingChangelist="), ChangelistNumber) != TRUE)
		{
			ChangelistNumber = GBuiltFromChangeList;
		}
		appStrncpy(Changelist, *FString::Printf(TEXT("%i"), ChangelistNumber), ARRAY_COUNT(Changelist));
	}
	appStrncpy(CommandLineText, appCmdLine(), ARRAY_COUNT(CommandLineText));
	appStrncpy(BaseDir, appBaseDir(), ARRAY_COUNT(BaseDir));
	if (GIsUCC)
	{
		appStrncpy(Mode, TEXT("Commandlet"), ARRAY_COUNT(Mode));
	}
	else if (GIsEditor)
	{
		appStrncpy(Mode, TEXT("Editor"), ARRAY_COUNT(Mode));
	}
	else if (!GIsServer || GIsClient)
	{
		appStrncpy(Mode, TEXT("Game"), ARRAY_COUNT(Mode));
	}
	else
	{
		appStrncpy(Mode, TEXT("Server"), ARRAY_COUNT(Mode));
	}

	SYSTEM_INFO SystemInfo;
	GetSystemInfo(&SystemInfo);
	TCHAR NumProcessors[32], NumProcessors2[32], Clock[32], PhysicalMemory[32], PageFileMemory[32], VirtualMemory[32], LocationX[32], LocationY[32], LocationZ[32];
	appSprintf(NumProcessors, TEXT("%i"), SystemInfo.dwNumberOfProcessors);
	appSprintf(NumProcessors2, TEXT("%i"), SystemInfo.dwNumberOfProcessors);
	appSprintf(Clock, TEXT("%f"), 0.000001 / GSecondsPerCycle);
	MEMORYSTATUS MemoryStatus;
	GlobalMemoryStatus(&MemoryStatus);
	appSprintf(PhysicalMemory, TEXT("%i"), MemoryStatus.dwTotalPhys >> 10);
	appSprintf(PageFileMemory, TEXT("%i"), MemoryStatus.dwTotalPageFile >> 10);
	appSprintf(VirtualMemory, TEXT("%i"), MemoryStatus.dwTotalVirtual >> 10);
	appSprintf(LocationX, TEXT("%.2f"), PlayerLocation.X);
	appSprintf(LocationY, TEXT("%.2f"), PlayerLocation.Y);
	appSprintf(LocationZ, TEXT("%.2f"), PlayerLocation.Z);

	const TCHAR Tab = TEXT('\t');
	const TCHAR* Fields[] = { TEXT("1"), Machine, User, Game, Platform, Language, TimeOfReport, EngineVersion, Changelist, CommandLineText, BaseDir, GErrorHist, Mode,
		NumProcessors, NumProcessors2, Clock, PhysicalMemory, PageFileMemory, VirtualMemory,
		*PlayerName, *MapName, LocationX, LocationY, LocationZ, *Description };
	for (INT FieldIndex = 0; FieldIndex < ARRAY_COUNT(Fields); FieldIndex++)
	{
		File->Serialize((void*)Fields[FieldIndex], appStrlen(Fields[FieldIndex]) * sizeof(TCHAR));
		File->Serialize((void*)&Tab, sizeof(TCHAR));
	}
	delete File;
	return TRUE;
}

/*=============================================================================
	3240 natives that exist in the exe but not in the 2007 source. Each one carries the exe address of its body.
=============================================================================*/

/*-----------------------------------------------------------------------------
	UUIComp_DrawString: rendering subregion (ClampRegion, +0xD4, 24 bytes per orientation: Size, Offset, Alignment, enabled bit)
-----------------------------------------------------------------------------*/

// 0x10D4C120
UBOOL UUIComp_DrawString::IsSubregionEnabled( BYTE Orientation ) const
{
	return ClampRegion[Orientation].bSubregionEnabled;
}

// 0x10D4DB40. The exe ignores OutputType and always evaluates in pixels (pushes a constant 0 for it).
FLOAT UUIComp_DrawString::GetSubregionSize( BYTE Orientation, BYTE OutputType/*=0*/ ) const
{
	return ClampRegion[Orientation].ClampRegionSize.GetValue(GetOuterUUIObject(), UIEXTENTEVAL_Pixels);
}

// 0x10D4DB60 (same OutputType behaviour as GetSubregionSize)
FLOAT UUIComp_DrawString::GetSubregionOffset( BYTE Orientation, BYTE OutputType/*=0*/ ) const
{
	return ClampRegion[Orientation].ClampRegionOffset.GetValue(GetOuterUUIObject(), UIEXTENTEVAL_Pixels);
}

// 0x10D4C140
BYTE UUIComp_DrawString::GetSubregionAlignment( BYTE Orientation ) const
{
	return ClampRegion[Orientation].ClampRegionAlignment;
}

// 0x10D4C160
void UUIComp_DrawString::EnableSubregion( BYTE Orientation, UBOOL bShouldEnable/*=TRUE*/ )
{
	if ( ClampRegion[Orientation].bSubregionEnabled != bShouldEnable )
	{
		ClampRegion[Orientation].bSubregionEnabled = bShouldEnable;
		ReapplyFormatting(FALSE, TRUE, FALSE, FALSE);
	}
}

// 0x10D4DB80. Like the exe, the "unchanged" test compares against the pixel value, whatever EvalType is.
void UUIComp_DrawString::SetSubregionSize( BYTE Orientation, FLOAT NewValue, BYTE EvalType )
{
	UUIObject* Owner = GetOuterUUIObject();
	if ( ClampRegion[Orientation].ClampRegionSize.GetValue(Owner, UIEXTENTEVAL_Pixels) != NewValue )
	{
		ClampRegion[Orientation].ClampRegionSize.SetValue(Owner, NewValue, static_cast<EUIExtentEvalType>(EvalType));
		if ( ClampRegion[Orientation].bSubregionEnabled )
		{
			ReapplyFormatting(FALSE, TRUE, FALSE, FALSE);
		}
	}
}

// 0x10D4DC00
void UUIComp_DrawString::SetSubregionOffset( BYTE Orientation, FLOAT NewValue, BYTE EvalType )
{
	UUIObject* Owner = GetOuterUUIObject();
	if ( ClampRegion[Orientation].ClampRegionOffset.GetValue(Owner, UIEXTENTEVAL_Pixels) != NewValue )
	{
		ClampRegion[Orientation].ClampRegionOffset.SetValue(Owner, NewValue, static_cast<EUIExtentEvalType>(EvalType));
		if ( ClampRegion[Orientation].bSubregionEnabled )
		{
			ReapplyFormatting(FALSE, TRUE, FALSE, FALSE);
		}
	}
}

// 0x10D4C1B0 (native exec 0x10A574B0): compare, assign, ReapplyFormatting(0,1,0,0) when the subregion is enabled - verified against the exe.
void UUIComp_DrawString::SetSubregionAlignment( BYTE Orientation, BYTE NewValue )
{
	if ( ClampRegion[Orientation].ClampRegionAlignment != NewValue )
	{
		ClampRegion[Orientation].ClampRegionAlignment = NewValue;
		if ( ClampRegion[Orientation].bSubregionEnabled )
		{
			ReapplyFormatting(FALSE, TRUE, FALSE, FALSE);
		}
	}
}

// 0x10D4C3E0 (the style-refresh tail is 0x10D4C030 == RefreshAppliedStyleData)
void UUIComp_DrawString::SetSpacingAdjust( BYTE Orientation, FLOAT NewSpacingAdjust )
{
	if ( Orientation < UIORIENT_MAX && TextStyleCustomization.SetCustomSpacingAdjust(static_cast<EUIOrientation>(Orientation), NewSpacingAdjust) )
	{
		RefreshAppliedStyleData();
	}
}

// 0x10D4DAC0: the min/max values are only applied when their eval type is valid (< UIEXTENTEVAL_MAX)
void UUIComp_DrawString::SetAutoSizeExtent( BYTE Orientation, FLOAT MinValue, FLOAT MaxValue, BYTE MinScaleType, BYTE MaxScaleType )
{
	UUIObject* Owner = GetOuterUUIObject();
	if ( MinScaleType < UIEXTENTEVAL_MAX )
	{
		AutoSizeParameters[Orientation].Extent.SetValue(UIAUTOSIZEREGION_Minimum, static_cast<EUIOrientation>(Orientation), Owner, MinValue, static_cast<EUIExtentEvalType>(MinScaleType));
	}
	if ( MaxScaleType < UIEXTENTEVAL_MAX )
	{
		AutoSizeParameters[Orientation].Extent.SetValue(UIAUTOSIZEREGION_Maximum, static_cast<EUIOrientation>(Orientation), Owner, MaxValue, static_cast<EUIExtentEvalType>(MaxScaleType));
	}
}

/*-----------------------------------------------------------------------------
	UUIComp_DrawStringEditbox: selection (SelectionRegion; -1 means "none")
-----------------------------------------------------------------------------*/

// 0x10D4C730: -1 leaves that end alone. Returns whether either end was set.
UBOOL UUIComp_DrawStringEditbox::SetSelectionRange( INT StartIndex, INT EndIndex )
{
	UBOOL bResult = FALSE;
	if ( StartIndex != INDEX_NONE )
	{
		SelectionRegion.SelectionStartCharIndex = StartIndex;
		bResult = TRUE;
	}
	if ( EndIndex != INDEX_NONE )
	{
		SelectionRegion.SelectionEndCharIndex = EndIndex;
		bResult = TRUE;
	}
	return bResult;
}

// 0x10D4C760
UBOOL UUIComp_DrawStringEditbox::SetSelectionStart( INT StartIndex )
{
	if ( StartIndex != INDEX_NONE )
	{
		SelectionRegion.SelectionStartCharIndex = StartIndex;
		return TRUE;
	}
	return FALSE;
}

// 0x10D4C780
UBOOL UUIComp_DrawStringEditbox::SetSelectionEnd( INT EndIndex )
{
	if ( EndIndex != INDEX_NONE )
	{
		SelectionRegion.SelectionEndCharIndex = EndIndex;
		return TRUE;
	}
	return FALSE;
}

// 0x10D4DDB0
UBOOL UUIComp_DrawStringEditbox::ClearSelection()
{
	SelectionRegion.SelectionEndCharIndex = INDEX_NONE;
	SelectionRegion.SelectionStartCharIndex = INDEX_NONE;
	return TRUE;
}

// 0x10D53DE0: orders the two selection ends into out_StartIndex/out_EndIndex and returns TRUE when a non-empty selection exists
// that fits the text.
UBOOL UUIComp_DrawStringEditbox::GetSelectionRange( INT& out_StartIndex, INT& out_EndIndex ) const
{
	const INT SelStart = SelectionRegion.SelectionStartCharIndex;
	const INT SelEnd = SelectionRegion.SelectionEndCharIndex;
	out_StartIndex = Min(SelStart, SelEnd);
	out_EndIndex = Max(SelStart, SelEnd);

	const INT Length = UserText.Len();
	UBOOL bResult = FALSE;
	if ( SelStart >= 0 && SelEnd >= 0 && SelStart != SelEnd )
	{
		const INT Span = Abs(SelEnd - SelStart);
		if ( Span > 0 )
		{
			bResult = TRUE;
			if ( Length > 0 && (Length < Max(SelStart, SelEnd) || Span > Length) )
			{
				bResult = FALSE;
			}
		}
	}
	return bResult;
}

// 0x10D53E70: substring of the display string (password mode returns the masked text) covered by the selection
FString UUIComp_DrawStringEditbox::GetSelectedText() const
{
	FString Result;
	const FString DisplayText = GetDisplayString();
	const INT Length = DisplayText.Len();
	const INT SelStart = SelectionRegion.SelectionStartCharIndex;
	const INT SelEnd = SelectionRegion.SelectionEndCharIndex;
	if ( SelStart >= 0 && SelEnd >= 0 && SelStart != SelEnd )
	{
		const INT Span = Abs(SelEnd - SelStart);
		if ( Span > 0 && (Length <= 0 || (Length >= Max(SelStart, SelEnd) && Span <= Length)) )
		{
			Result = DisplayText.Mid(Min(SelStart, SelEnd), Span);
		}
	}
	return Result;
}

/*-----------------------------------------------------------------------------
	UUIString
-----------------------------------------------------------------------------*/

// exe 0x10E86050 (UIString vtable 0x11E6DE28 slot 69; the native exec 0x10A56300 reads two ints and calls it): stores both ints.
// (Slots 70 SetValue 0x10E8E8D0, 71 GetCurrentMenuState 0x10E86AE0, 72 AdjustNodeExtents 0x10E88480 = empty, 60 AddReferencedObjects 0x10E86CC0 match UnUIStrings.cpp.)
void UUIString::SetClipPos( INT InClipStartPosY, INT InClipEndPosY )
{
	ClipStartPosY = InClipStartPosY;
	ClipEndPosY = InClipEndPosY;
}

// 0x10E86AF0: out_AutoScalePercent receives the X/Y scale to apply for the string's auto-scale mode.
void UUIString::GetAutoScaleValue( FVector2D BoundingRegionSize, FVector2D StringSize, FVector2D& out_AutoScalePercent ) const
{
	const BYTE AutoScaleMode = StringStyleData.TextAutoScaling.AutoScaleMode;
	const FLOAT MinScale = StringStyleData.TextAutoScaling.MinScale;
	if ( AutoScaleMode == UIAUTOSCALE_Normal || AutoScaleMode == UIAUTOSCALE_Justified )
	{
		out_AutoScalePercent.X = Max(BoundingRegionSize.X / StringSize.X, MinScale);
		out_AutoScalePercent.Y = Max(BoundingRegionSize.Y / StringSize.Y, MinScale);
		if ( AutoScaleMode == UIAUTOSCALE_Justified )
		{
			if ( out_AutoScalePercent.X * StringSize.Y <= BoundingRegionSize.Y )
			{
				out_AutoScalePercent.Y = out_AutoScalePercent.X;
			}
			else
			{
				out_AutoScalePercent.X = out_AutoScalePercent.Y;
			}
			out_AutoScalePercent.X = Clamp(out_AutoScalePercent.X, 0.f, 1.f);
			out_AutoScalePercent.Y = Clamp(out_AutoScalePercent.Y, 0.f, 1.f);
		}
	}
	else if ( AutoScaleMode == UIAUTOSCALE_ResolutionBased )
	{
		UUIScreenObject* OwnerWidget = Cast<UUIScreenObject>(GetOuter());
		const FLOAT Factor = OwnerWidget ? OwnerWidget->GetAspectRatioAutoScaleFactor(StringStyleData.DrawFont) : 1.f;
		out_AutoScalePercent.X = Factor;
		out_AutoScalePercent.Y = Factor;
	}
}

/*-----------------------------------------------------------------------------
	UUIScreenObject
-----------------------------------------------------------------------------*/

// 0x10CEA670. Falls back to the game viewport width (800 if there is none).
FLOAT UUIScreenObject::GetViewportWidth() const
{
	const UUIScene* Scene = GetScene();
	if ( Scene && Scene->SceneClient && Scene->SceneClient->IsSceneInitialized(Scene) )
	{
		return Scene->CurrentViewportSize.X;
	}
	if ( GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport )
	{
		return (FLOAT)GEngine->GameViewport->Viewport->GetSizeX();
	}
	return 800.f;
}

// 0x10CEA710. Falls back to the game viewport height (600 if there is none).
FLOAT UUIScreenObject::GetViewportHeight() const
{
	const UUIScene* Scene = GetScene();
	if ( Scene && Scene->SceneClient && Scene->SceneClient->IsSceneInitialized(Scene) )
	{
		return Scene->CurrentViewportSize.Y;
	}
	if ( GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport )
	{
		return (FLOAT)GEngine->GameViewport->Viewport->GetSizeY();
	}
	return 600.f;
}

// 0x10CF75F0: scale factor that makes a font authored for 800x600 (or for BaseFont's height at 4:3) fill the viewport.
FLOAT UUIScreenObject::GetAspectRatioAutoScaleFactor( UFont* BaseFont/*=NULL*/ ) const
{
	FVector2D ViewportSize(800.f, 600.f);
	if ( HasAnyFlags(RF_ClassDefaultObject) || !GetViewportSize(ViewportSize) )
	{
		ViewportSize.X = 800.f;
		ViewportSize.Y = 600.f;
	}

	FLOAT BaseWidth = 800.f;
	FLOAT BaseHeight = 600.f;
	if ( BaseFont != NULL )
	{
		BaseHeight = BaseFont->GetMaxCharHeight();
		BaseWidth = BaseHeight * 1.333333f;
	}

	return Min(ViewportSize.Y / BaseHeight, ViewportSize.X / BaseWidth);
}

// 0x10D031D0 (UIScreenObject version: only acts when bForce is set). Sets the enabled state of every descendant widget to match
// this widget's. Returns TRUE if there are no children or any child accepted the change.
// 0x10D02880 (used to collect the descendants) = UUIScreenObject::GetChildren(out, bRecurse, ExclusionSet): copies Children (+104) minus the exclusion set, recursing per child.
UBOOL UUIScreenObject::ConditionalPropagateEnabledState( INT PlayerIndex, UBOOL bForce/*=FALSE*/ )
{
	if ( !bForce )
	{
		return FALSE;
	}

	TArray<UUIObject*> Descendants;
	GetChildren(Descendants, TRUE);

	UBOOL bResult = Descendants.Num() == 0;
	const UBOOL bEnabled = HasActiveStateOfClass(UUIState_Enabled::StaticClass(), PlayerIndex);
	for ( INT ChildIndex = 0; ChildIndex < Descendants.Num(); ChildIndex++ )
	{
		UUIObject* Child = Descendants(ChildIndex);
		if ( Child != NULL && Child->IsInitialized() )
		{
			bResult = Child->SetEnabled(bEnabled, PlayerIndex) || bResult;
		}
	}
	return bResult;
}

// 0x10D04C80 (UIObject override: also acts when PRIVATE_PropagateState is set)
UBOOL UUIObject::ConditionalPropagateEnabledState( INT PlayerIndex, UBOOL bForce/*=FALSE*/ )
{
	if ( (PrivateFlags & UCONST_PRIVATE_PropagateState) != 0 || bForce )
	{
		return UUIScreenObject::ConditionalPropagateEnabledState(PlayerIndex, TRUE);
	}
	return FALSE;
}


// 0x10D11CB0: virtual wrapper around CreateWidget (exe 0x10D11090) with no widget name
UUIObject* UUIScreenObject::InternalCreateWidget( UUIScreenObject* WidgetOwner, UClass* WidgetClass, UObject* WidgetArchetype/*=NULL*/ )
{
	return CreateWidget(WidgetOwner, WidgetClass, WidgetArchetype, NAME_None);
}

/*-----------------------------------------------------------------------------
	UUIObject
-----------------------------------------------------------------------------*/

// 0x10CF19E0: assigns ToolTip.MarkupString (+0x2EC)
void UUIObject::SetToolTipValue( const FString& Value )
{
	ToolTip.MarkupString = Value;
}

// 0x10CEC000: empty in 3240
void UUIObject::AnimPrintText( FLOAT AnimTime )
{
}

// 0x10CEC010: forwards to GameUISceneClient::DoDragDrop (script event) with this widget as the source
void UUIObject::DoDragDrop( UObject* Data )
{
	UGameUISceneClient* GameSceneClient = GetSceneClient();
	if ( GameSceneClient != NULL )
	{
		GameSceneClient->eventDoDragDrop(this, Data);
	}
}

/**
 * Finds the style reference property whose name matches StyleProperty (case-insensitive) among this widget's style references
 * and those of its style subscribers. Shared by SetStyle/GetStyle (exe 0x10D16380 / 0x10D13600).
 */
static UBOOL Port3240_FindStyleReferenceId( UUIObject* Widget, FName StyleProperty, FStyleReferenceId& out_Id )
{
	TArray<FStyleReferenceId> StyleProperties;
	Widget->GetStyleReferenceProperties(StyleProperties, INVALID_OBJECT);

	const FString PropertyName = StyleProperty.ToString();
	for ( INT Idx = 0; Idx < StyleProperties.Num(); Idx++ )
	{
		if ( appStricmp(*StyleProperties(Idx).GetStyleReferenceName(!GIsGame), *PropertyName) == 0 )
		{
			out_Id = StyleProperties(Idx);
			return TRUE;
		}
	}
	return FALSE;
}

// 0x10D16380: assigns the style named StyleTag (from the active skin) to the style reference named StyleProperty and re-resolves it
void UUIObject::SetStyle( FName StyleProperty, FName StyleTag )
{
	FStyleReferenceId StyleId;
	if ( Port3240_FindStyleReferenceId(this, StyleProperty, StyleId) )
	{
		UUISkin* ActiveSkin = GetActiveSkin();
		UUIStyle* NewStyle = ActiveSkin ? ActiveSkin->FindStyle(StyleTag) : NULL;
		if ( SetWidgetStyle(NewStyle, StyleId, INDEX_NONE) )
		{
			ResolveStyles(TRUE, StyleId);
		}
	}
}

// 0x10D13600: returns the resolved style of the first style reference named StyleProperty, searching this widget and its style subscribers
UUIStyle* UUIObject::GetStyle( FName StyleProperty )
{
	FStyleReferenceId StyleId;
	if ( !Port3240_FindStyleReferenceId(this, StyleProperty, StyleId) )
	{
		return NULL;
	}

	TArray<UObject*> SearchObjects;
	SearchObjects.AddItem(this);
	for ( INT SubscriberIndex = 0; SubscriberIndex < StyleSubscribers.Num(); SubscriberIndex++ )
	{
		UObject* SubscriberObject = StyleSubscribers(SubscriberIndex).GetObject();
		if ( SubscriberObject != NULL && StyleSubscribers(SubscriberIndex).GetInterface() != NULL )
		{
			SearchObjects.AddItem(SubscriberObject);
		}
	}

	for ( INT ObjectIndex = 0; ObjectIndex < SearchObjects.Num(); ObjectIndex++ )
	{
		TMultiMap<FStyleReferenceId,FUIStyleReference*> StyleReferences;
		GetStyleReferences(StyleReferences, StyleId, SearchObjects(ObjectIndex));

		TArray<FUIStyleReference*> MatchingReferences;
		StyleReferences.MultiFind(StyleId, MatchingReferences);
		if ( MatchingReferences.Num() > 0 )
		{
			return MatchingReferences(0)->GetResolvedStyle();
		}
	}
	return NULL;
}

/*-----------------------------------------------------------------------------
	UUIEditBox / UUIScrollbar
-----------------------------------------------------------------------------*/

// 0x10D18C70: caret index under the mouse cursor, or INDEX_NONE (no string component, the widget is not in the Active state for the
// player, no cursor). The cursor is projected into the widget's own plane (0x10D17E70) before the point lookup.
INT UUIEditBox::CalculateCaretPositionFromCursorLocation( INT PlayerIndex/*=0*/ ) const
{
	// the retail code reads the string component from this+1152
	HX_UI_LAYOUT_CHECK(STRUCT_OFFSET(UUIEditBox, StringRenderComponent) == 1152);

	if ( StringRenderComponent == NULL || !IsActive(PlayerIndex) )
	{
		return INDEX_NONE;
	}

	// 0x10CE9DA0: the scene client's mouse position, else the render viewport's
	FVector2D CursorPosition(0.f, 0.f);
	UGameUISceneClient* GameSceneClient = (GEngine && GEngine->GameViewport && GEngine->GameViewport->UIController) ? GEngine->GameViewport->UIController->SceneClient : NULL;
	const UUIScene* Scene = GetScene();
	if ( GameSceneClient != NULL )
	{
		CursorPosition.X = (FLOAT)GameSceneClient->MousePosition.X;
		CursorPosition.Y = (FLOAT)GameSceneClient->MousePosition.Y;
	}
	else if ( Scene != NULL && Scene->SceneClient != NULL && Scene->SceneClient->RenderViewport != NULL )
	{
		CursorPosition.X = (FLOAT)Scene->SceneClient->RenderViewport->GetMouseX();
		CursorPosition.Y = (FLOAT)Scene->SceneClient->RenderViewport->GetMouseY();
	}
	else
	{
		return INDEX_NONE;
	}

	// 0x10D17E70
	extern FVector Port3240_UIObject_ProjectCursor( const UUIScreenObject* Widget, const FVector2D& ScreenPoint );
	const FVector ProjectedCursor = Port3240_UIObject_ProjectCursor(this, CursorPosition);
	return CalculateCaretPositionFromPoint(FVector2D(ProjectedCursor.X, ProjectedCursor.Y));
}

// 0x10CFEF40 (also the recomp's UHuxleyUIEditBox::GetCaretIndexAtPoint): the caret index for a point in the widget's plane.
// Walks the string's nodes: a leaf text node whose line contains the point's Y and whose X range contains the point's X is clipped
// (partial characters allowed) to the point, and the clipped length - without a line break the clip may have ended on - plus the
// characters of the nodes before it and the first visible character is the answer.  A point left of the node's line gives the
// characters before the node; a point right of the last node on its line (or below the last line) gives the end of that line.
INT UUIEditBox::CalculateCaretPositionFromPoint( FVector2D Point ) const
{
	// the retail code reads these raw offsets
	HX_UI_LAYOUT_CHECK(STRUCT_OFFSET(UUIEditBox, StringRenderComponent) == 1152);
	HX_UI_LAYOUT_CHECK(STRUCT_OFFSET(UUIComp_DrawString, ValueString) == 148 && STRUCT_OFFSET(UUIComp_DrawStringEditbox, FirstCharacterPosition) == 500);
	HX_UI_LAYOUT_CHECK(STRUCT_OFFSET(UUIString, Nodes) == 76);
	HX_UI_LAYOUT_CHECK(STRUCT_OFFSET(FUIStringNode, Extent) == 24 && STRUCT_OFFSET(FUIStringNode, Position) == 32 && STRUCT_OFFSET(FUIStringNode_Text, RenderedText) == 52);
	HX_UI_LAYOUT_CHECK(STRUCT_OFFSET(FUICombinedStyleData, DrawFont) == 48 && STRUCT_OFFSET(FUICombinedStyleData, TextAlignment) == 76);
	HX_UI_LAYOUT_CHECK(STRUCT_OFFSET(FUICombinedStyleData, TextAutoScaling) + STRUCT_OFFSET(FTextAutoScaleValue, AutoScaleMode) == 116);
	HX_UI_LAYOUT_CHECK(STRUCT_OFFSET(FUICombinedStyleData, TextScale) == 120 && STRUCT_OFFSET(FUICombinedStyleData, TextSpacingAdjust) == 128);
	HX_UI_LAYOUT_CHECK(sizeof(FRenderParameters) == 68 && STRUCT_OFFSET(FRenderParameters, Scaling) == 16 && STRUCT_OFFSET(FRenderParameters, TextAlignment) == 28 && STRUCT_OFFSET(FRenderParameters, SpacingAdjust) == 56 && STRUCT_OFFSET(FRenderParameters, ViewportHeight) == 64);

	if ( StringRenderComponent == NULL )
	{
		return INDEX_NONE;
	}

	UUIString* ValueString = StringRenderComponent->ValueString;
	INT CharsBefore = 0;
	FUIStringNode_Text* LastLineNode = NULL;
	for ( INT NodeIndex = 0; NodeIndex < ValueString->Nodes.Num(); NodeIndex++ )
	{
		FUIStringNode* StringNode = ValueString->Nodes(NodeIndex);
		if ( !StringNode->IsTextNode() || StringNode->IsFormattingParent() )
		{
			continue;
		}

		FUIStringNode_Text* TextNode = static_cast<FUIStringNode_Text*>(StringNode);
		const FLOAT NodeX = TextNode->Position.X;
		const FLOAT NodeY = TextNode->Position.Y;
		if ( NodeY > Point.Y )
		{
			// the point is above this line (and every following one)
			break;
		}

		if ( TextNode->Extent.Y + NodeY > Point.Y )
		{
			// the node is on the line of the point
			LastLineNode = TextNode;
			if ( NodeX > Point.X )
			{
				// the point is left of the node
				return CharsBefore;
			}

			if ( TextNode->Extent.X + NodeX > Point.X )
			{
				// the point is inside the node: clip the node's text to the point
				FUICombinedStyleData AppliedStyleData;
				verify(StringRenderComponent->GetFinalStringStyle(AppliedStyleData));
				check(AppliedStyleData.DrawFont);

				const FLOAT AutoScale = AppliedStyleData.TextAutoScaling.AutoScaleMode == UIAUTOSCALE_ResolutionBased
					? GetAspectRatioAutoScaleFactor(AppliedStyleData.DrawFont)
					: 1.f;

				FRenderParameters ClipParameters(NodeX, NodeY, Min(Point.X, NodeX + TextNode->Extent.X), NodeY + TextNode->Extent.Y, AppliedStyleData.DrawFont, GetViewportHeight());
				ClipParameters.Scaling.X = AppliedStyleData.TextScale.X * AutoScale;
				ClipParameters.Scaling.Y = AppliedStyleData.TextScale.Y * AutoScale;
				ClipParameters.SpacingAdjust = AppliedStyleData.TextSpacingAdjust;
				ClipParameters.TextAlignment[UIORIENT_Horizontal] = AppliedStyleData.TextAlignment[UIORIENT_Horizontal];
				ClipParameters.TextAlignment[UIORIENT_Vertical] = AppliedStyleData.TextAlignment[UIORIENT_Vertical];

				const FString NodeText = TextNode->GetValue(TRUE);
				FString ClippedText;
				UUIString::ClipString(ClipParameters, *NodeText, ClippedText, UIALIGN_Left, TRUE, TRUE);

				INT ClippedLength = ClippedText.Len();
				if ( appStrstr(*ClippedText, TEXT("\n")) != NULL )
				{
					// the clipped text ends in the line break; the caret goes in front of it
					ClippedLength = Max(0, ClippedLength - 1);
				}
				return ClippedLength + CharsBefore + StringRenderComponent->FirstCharacterPosition;
			}
		}

		CharsBefore += TextNode->RenderedText.Len();
	}

	if ( LastLineNode == NULL )
	{
		return INDEX_NONE;
	}

	// the point is past the end of the last line that it was on
	if ( appStrstr(*LastLineNode->RenderedText, TEXT("\n")) == NULL )
	{
		return CharsBefore;
	}
	return Max(0, CharsBefore - 1);
}

// 0x10CFA2E0: refreshes the displayed value when the data store field this editbox is bound to changes
void UUIEditBox::NotifyDataStoreValueUpdated( UUIDataStore* SourceDataStore, UBOOL bValuesInvalidated, FName PropertyTag, UUIDataProvider* SourceProvider, INT ArrayIndex )
{
	const UBOOL bBoundToUpdatedField = SourceDataStore == DataSource.ResolvedDataStore
		&& (PropertyTag == NAME_None || PropertyTag == DataSource.DataStoreField);
	// PORT3240: retail 0x10CFA2E0 logs every notification (NAME_DevUI)
	debugf( NAME_DevUI, TEXT("NotifyDataStoreUpdated %s (%s): SourceDataStore:%s bValuesInvalidated:%i PropertyTag:%s SourceProvider:%s ArrayIndex:%i"),
		bBoundToUpdatedField ? TEXT("True") : TEXT("False"), *GetPathName(), *SourceDataStore->GetName(), bValuesInvalidated, *PropertyTag.ToString(), *SourceProvider->GetPathName(), ArrayIndex );
	if ( bBoundToUpdatedField )
	{
		RefreshSubscriberValue(DataSource.BindingIndex);
	}
}

// 0x10CEC9B0
FLOAT UUIScrollbar::GetMarkerPosition()
{
	return MarkerPosPercent;
}

/*-----------------------------------------------------------------------------
	3240-only overrides found by the retail/recompiled vtable diff
-----------------------------------------------------------------------------*/

/**
 * UUIEditBox::ProcessInputAxis (3240 0x10CEC380)
 * UIKEY_MouseSelect: put the caret under the cursor, extending the selection. Everything else is UIScreenObject's (Consume, NavFocus*).
 */
UBOOL UUIEditBox::ProcessInputAxis( const FSubscribedInputEventParameters& EventParms )
{
	if ( EventParms.InputAliasName == UIKEY_MouseSelect )
	{
		const INT NewCaretPosition = CalculateCaretPositionFromCursorLocation(EventParms.PlayerIndex);
		if ( NewCaretPosition != INDEX_NONE )
		{
			StringRenderComponent->SetCaretPosition(NewCaretPosition, TRUE);
		}
		return TRUE;
	}

	return Super::ProcessInputAxis(EventParms);
}

/**
 * UUIEditBox::GainFocus (3240 0x10CF21C0)
 * After the normal focus change, an editbox without a selection selects its whole text; a caret at either end is moved to the end.
 */
UBOOL UUIEditBox::GainFocus( UUIObject* FocusedChild, INT PlayerIndex )
{
	const UBOOL bResult = Super::GainFocus(FocusedChild, PlayerIndex);
	if ( bResult && StringRenderComponent != NULL )
	{
		if ( !StringRenderComponent->SelectionRegion.IsValid() )
		{
			const INT TextLength = StringRenderComponent->GetUserTextLength();
			StringRenderComponent->SetSelectionRange(0, TextLength);
			if ( StringRenderComponent->StringCaret.CaretPosition <= 0 || StringRenderComponent->StringCaret.CaretPosition >= StringRenderComponent->GetUserTextLength() )
			{
				StringRenderComponent->SetCaretPosition(StringRenderComponent->GetUserTextLength(), TRUE);
			}
		}
	}
	return bResult;
}

/**
 * UUIButton::CanAcceptFocus (3240 0x10CFE5B0)
 */
UBOOL UUIButton::CanAcceptFocus( INT PlayerIndex/*=0*/ ) const
{
	const UUIScene* Scene = GetScene();
	if ( Scene != NULL && Scene->SceneInputMode == INPUTMODE_MatchingOnly )
	{
		return FALSE;
	}
	return Super::CanAcceptFocus(PlayerIndex);
}

/** retail 0x10D4DDD0: a region is valid when both ends are set and differ; with a StringLength > 0 the larger end and the
    length of the selection must also fit in the string. */
UBOOL FUIStringSelectionRegion::IsValid( INT StringLength/*=INDEX_NONE*/ ) const
{
	UBOOL bResult = FALSE;
	if ( SelectionStartCharIndex >= 0 && SelectionEndCharIndex >= 0 && SelectionStartCharIndex != SelectionEndCharIndex )
	{
		const INT SelectionLength = Abs(SelectionEndCharIndex - SelectionStartCharIndex);
		if ( SelectionLength > 0 )
		{
			bResult = TRUE;
			if ( StringLength > 0 )
			{
				const INT LastIndex = Max(SelectionStartCharIndex, SelectionEndCharIndex);
				if ( StringLength < LastIndex || SelectionLength > StringLength )
				{
					return FALSE;
				}
			}
		}
	}
	return bResult;
}

// 0x10CEC630: vtable slot 22, jmp UObject::PostEditChange - the exe skips UUIObject's override here
void UUIEditBox::PostEditChange( UProperty* PropertyThatChanged )
{
	UObject::PostEditChange( PropertyThatChanged );
}
