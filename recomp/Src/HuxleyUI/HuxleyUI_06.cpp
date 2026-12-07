// HuxleyUI_06.cpp - huxleyui.cpp reconstruction, slice 06 (functions idx 254-309 of huxleyui.tags.tsv,
// 0x111EB820 - 0x111EE4A0, huxleyui.c lines 9126-11407). See HuxleyUI_06.NOTES.md.
//
// 56 functions. Hand-written here: UHuxleyUIRangeAnimation::{Reset,Start,Update}, UHuxleyUISpiderChart::{SetReverse,
// GetCornerPosition,Render_Widget}, three bug-report helpers, UHuxleyBugReportMenu::{CreateBugReportFile,MakeReport},
// the shared GetDataStoreBinding, UHuxleyUIEditBox_Chat::{ProcessInputChar,UpdateChatMode} and the property->field-value
// helper at 0x111EE3B0. Everything else (TArray/TMap template bodies, Cast<T>, struct dtors, destructors) is generated and
// only listed in the NOTES.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif

/*-----------------------------------------------------------------------------
	Engine routines called from this slice that live outside it (exe addresses; engine code, not Huxley code)
-----------------------------------------------------------------------------*/

// 0x10A2FA60  Writes the bug report file (opens GFileManager writer on Filename, dumps system info, map, player, location).
// __cdecl, every FString is passed by reference. Returns 0 if the file could not be created.
extern UBOOL appCreateBugReport(const FString& Filename, const FString& Description, const FString& MapName, const FString& PlayerName, const FVector& PlayerLocation);
// 0x10A2F960  Launches the external bug reporter: appCreateProc(App, "-r \"%s\" -l \"%s\" -s \"%s\" -w %i -d \"%s\"").
// Logs "Couldn't start up the Bug Reporting process!" and returns 0 on failure.
extern UBOOL appLaunchBugReporter(const FString& BugReporterApp, const FString& ReportFilename, const FString& LogFilename, const FString& ScreenShotDir, INT WaitTime, const FString& DumpFilename);

// 0x10CF8EF0  tail callee of the shared GetDataStoreBinding below: called with ecx unchanged (the subscriber pointer) and
// the two stack arguments of the caller. Handles BindingIndex 100 / 101 and "" otherwise. Not identified further
// (see NOTES). thiscall emulated with __fastcall (ecx = this, edx unused, callee pops 8 bytes).

/*-----------------------------------------------------------------------------
	UHuxleyUIRangeAnimation
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111EB820  vtable slot 71 +284 (Reset). Zeroes the animation window and every Datas element's start/end percentage.
void UHuxleyUIRangeAnimation::Reset()
{
	AnimationStartTime = 0.f;
	AnimationEndTime = 0.f;
	for (INT Index = 0; Index < Datas.Num(); Index++)
	{
		Datas(Index).AnimationStartPercentageValue = 0.f;
		Datas(Index).AnimationEndPercentageValue = 0.f;
	}
}

// 0x111EB860  vtable slot 72 +288 (Start; slot name inferred by the header from the exec thunk).
// NewValues and Reverses are indexed in parallel with Datas; when an array is too short the element's own value is kept.
void UHuxleyUIRangeAnimation::Start(const TArray<FUIRangeData>& NewValues, const TArray<UBOOL>& Reverses)
{
	Reset();	// virtual, vtable +284
	if (AnimationDuration > 0.f)
	{
		const FLOAT Now = GWorld ? GWorld->GetTimeSeconds() : 0.f;	// dword_123DA1FC = GWorld; 0x10AD2FD0 = GetTimeSeconds
		AnimationStartTime = Now;
		AnimationEndTime = AnimationDuration + Now;

		for (INT Index = 0; Index < Datas.Num(); Index++)
		{
			FRangeAnimationData& Data = Datas(Index);

			if (Index < Reverses.Num())
			{
				Data.bReverse = Reverses(Index) & 1;
			}

			// source of Min/Max: the caller's value when there is one, the old value otherwise
			const FUIRangeData& Source = (Index < NewValues.Num()) ? NewValues(Index) : Data.AnimationValue;
			Data.AnimationValue.MinValue = Source.MinValue;
			Data.AnimationValue.MaxValue = Source.MaxValue;

			if (Data.AnimationValue.MaxValue > Data.AnimationValue.MinValue)
			{
				FLOAT StartValue;
				if (bResetAnimation)
				{
					StartValue = Data.bReverse ? Data.AnimationValue.MaxValue : Data.AnimationValue.MinValue;
				}
				else
				{
					StartValue = Data.AnimationValue.GetCurrentValue();	// 0x10C32A50: rounds when bIntRange
				}
				const FLOAT EndValue = (Index >= NewValues.Num()) ? StartValue : NewValues(Index).GetCurrentValue();

				const FLOAT Span = Data.AnimationValue.MaxValue - Data.AnimationValue.MinValue;
				Data.AnimationStartPercentageValue = (StartValue - Data.AnimationValue.MinValue) / Span;
				Data.AnimationEndPercentageValue = (EndValue - Data.AnimationValue.MinValue) / Span;

				SetValue(Index, Data.AnimationStartPercentageValue, TRUE);	// virtual, vtable +280
			}
		}
	}
}

// 0x111EBA20  vtable slot 73 +292 (Update). Called every frame by the owner's render. Interpolation 0 = linear,
// 1 = hermite (HermitT1/HermitT2 tangents, negated for reversed entries); any other value changes nothing.
// When the animation reaches its end it calls Reset() (virtual, +284).
void UHuxleyUIRangeAnimation::Update()
{
	if (AnimationEndTime > AnimationStartTime)
	{
		FLOAT Alpha = GWorld ? GWorld->GetTimeSeconds() : 0.f;
		const FLOAT StartTime = AnimationStartTime;
		Alpha = (Alpha - StartTime) / (AnimationEndTime - StartTime);
		if (Alpha >= 0.f)
		{
			if (Alpha >= 1.f)
			{
				Alpha = 1.f;
			}
		}
		else
		{
			Alpha = 0.f;
		}

		if (Interpolation == 0)
		{
			for (INT Index = 0; Index < Datas.Num(); Index++)
			{
				const FLOAT StartPct = Datas(Index).AnimationStartPercentageValue;
				const FLOAT Value = (Datas(Index).AnimationEndPercentageValue - StartPct) * Alpha + StartPct;
				SetValue(Index, Value, TRUE);	// vtable +280
			}
		}
		else if (Interpolation == 1)
		{
			for (INT Index = 0; Index < Datas.Num(); Index++)
			{
				FLOAT Value;
				if (Datas(Index).bReverse)
				{
					const FLOAT Tangent1 = -HermitT1;
					const FLOAT Tangent2 = -HermitT2;
					Value = CubicInterp<FLOAT, FLOAT>(Datas(Index).AnimationStartPercentageValue, Tangent1, Datas(Index).AnimationEndPercentageValue, Tangent2, Alpha);	// 0x109F1E10
				}
				else
				{
					Value = CubicInterp<FLOAT, FLOAT>(Datas(Index).AnimationStartPercentageValue, HermitT1, Datas(Index).AnimationEndPercentageValue, HermitT2, Alpha);
				}
				SetValue(Index, Value, TRUE);	// vtable +280
			}
		}

		if (Alpha >= 1.f)
		{
			Reset();	// vtable +284
		}
	}
}

#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleyUISpiderChart
-----------------------------------------------------------------------------*/

// 0x111EBBF0  non-virtual; called by execSetReverse (0x11156540 family). Returns TRUE only when the flag actually changed.
// Quirk reproduced: bNewReverse is compared unmasked against the stored bit, so any value other than 0/1 reports a change
// every time (the stored bit is bNewReverse & 1).
UBOOL UHuxleyUISpiderChart::SetReverse(INT Corner, UBOOL bNewReverse)
{
	if (Corner >= 0 && Corner < Values.Num())
	{
		if ((INT)Values(Corner).bReverse != bNewReverse)
		{
			Values(Corner).bReverse = bNewReverse & 1;
			return TRUE;
		}
	}
	return FALSE;
}

#if RECOMP_PENDING_DECLS

// 0x111EBC40  (non-virtual helper, name mine) Screen position of the chart corner `Corner`: the widget centre moved out by
// the corner's current (possibly animated, reversed) value along the corner's angle. Out of range corner = the centre.
FVector2D* UHuxleyUISpiderChart::GetCornerPosition(FVector2D* OutPosition, INT Corner)
{
	// centre of RenderBounds (UUIObject +0x224: left, top, right, bottom)
	const FLOAT Width = RenderBounds[2] - RenderBounds[0];
	OutPosition->X = RenderBounds[0] + Width * 0.5f;
	const FLOAT Height = RenderBounds[3] - RenderBounds[1];
	OutPosition->Y = 0.5f * Height + RenderBounds[1];

	if (Corner >= 0 && Corner < Values.Num())
	{
		double Start = (double)StartAngle;
		if (!bRadian)
		{
			Start = Start * 3.141592741012573 / 180.0;	// PI as a float constant, exactly as compiled
		}
		const FLOAT Step = (FLOAT)(6.283185307179586 / (double)Values.Num());
		const FLOAT StartF = (FLOAT)Start;
		const FLOAT Angle = (FLOAT)((double)Corner * (double)Step + (double)StartF);

		FLOAT Value = GetAnimatedValue(Corner, TRUE);
		if (Values(Corner).bReverse)
		{
			Value = 1.f - Value;
		}
		const FLOAT Distance = (Radius - Offset) * Value + Offset;
		const FLOAT SinA = (FLOAT)sin((double)Angle);
		OutPosition->X = SinA * Distance + OutPosition->X;
		const FLOAT CosA = (FLOAT)cos((double)Angle);
		OutPosition->Y = OutPosition->Y - CosA * Distance;
	}
	return OutPosition;
}

// 0x111EBDB0  vtable slot 158 +632 (UUIObject::Render_Widget override). Draws the background image, then a triangle fan
// (corner[i-1], corner[i], centre) in LineColor for every corner.
void UHuxleyUISpiderChart::Render_Widget(FCanvas* Canvas)
{
	if (RangeAnimation != NULL)
	{
		RangeAnimation->Update();	// vtable +292
	}

	// RenderParameters for the background: the whole widget, scale 1, default alignment
	FRenderParameters Params(RenderBounds[0], RenderBounds[1], RenderBounds[2] - RenderBounds[0], RenderBounds[3] - RenderBounds[1]);

	if (BackgroundImageComponent != NULL)
	{
		BackgroundImageComponent->RenderComponent(Canvas, Params);	// vtable slot 70 (+280)
	}

	FVector2D Centre;
	Centre.X = RenderBounds[0] + (RenderBounds[2] - RenderBounds[0]) * 0.5f;
	Centre.Y = 0.5f * (RenderBounds[3] - RenderBounds[1]) + RenderBounds[1];

	FVector2D Previous;
	FVector2D Scratch;
	Previous = *GetCornerPosition(&Scratch, Values.Num() - 1);
	for (INT Corner = 0; Corner < Values.Num(); Corner++)
	{
		FVector2D Current = *GetCornerPosition(&Scratch, Corner);
		const FLinearColor Color(LineColor);	// 0x10A1E590: pow(c/255, 2.2) for RGB, linear alpha
		const FVector2D TexCoord(0.f, 0.f);
		DrawTriangle2D(Canvas, Previous, TexCoord, Current, TexCoord, Centre, TexCoord, Color, NULL, TRUE);	// 0x10CB86D0
		Previous = Current;
	}
}

#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	Bug report helpers (free functions of huxleyui.cpp; only used by UHuxleyBugReportMenu below)
-----------------------------------------------------------------------------*/

// 0x111EC000  name of the package of GWorld->CurrentLevel (the map name); "" without a world.
static FString GetBugReportMapName()
{
	if (GWorld != NULL && GWorld->CurrentLevel != NULL && GWorld->CurrentLevel->GetOutermost() != NULL)
	{
		return GWorld->CurrentLevel->GetOutermost()->GetName();
	}
	return FString(TEXT(""));
}

// 0x111EC110  PlayerName of the first player controller in WorldInfo->ControllerList that has a PlayerReplicationInfo; "" otherwise.
static FString GetBugReportPlayerName()
{
	if (GWorld != NULL && GWorld->GetWorldInfo() != NULL)
	{
		for (AController* Controller = GWorld->GetWorldInfo()->ControllerList; Controller != NULL; Controller = Controller->NextController)
		{
			APlayerController* PC = Controller->GetAPlayerController();	// 0x10AC12C0
			if (PC != NULL && PC->PlayerReplicationInfo != NULL)
			{
				return PC->PlayerReplicationInfo->PlayerName;
			}
		}
	}
	return FString(TEXT(""));
}

// 0x111EC1A0  Location of the Pawn of the first player controller that has one; zero vector otherwise.
static FVector GetBugReportPlayerLocation()
{
	if (GWorld != NULL && GWorld->GetWorldInfo() != NULL)
	{
		for (AController* Controller = GWorld->GetWorldInfo()->ControllerList; Controller != NULL; Controller = Controller->NextController)
		{
			APlayerController* PC = Controller->GetAPlayerController();
			if (PC != NULL && PC->Pawn != NULL)
			{
				return PC->Pawn->Location;
			}
		}
	}
	return FVector(0.f, 0.f, 0.f);
}

/*-----------------------------------------------------------------------------
	UHuxleyBugReportMenu
-----------------------------------------------------------------------------*/

// 0x111EC230  vtable slot 76 +304 (CreateBugReportFile, native string(string BugDescription)).
// Writes Logs\<BugReportDumpFilename> through the engine and returns its path ("" when that failed).
FString UHuxleyBugReportMenu::CreateBugReportFile(const FString& BugDescription)
{
	FString Filename = appGameLogDir() + BugReportDumpFilename;	// 0x10974490 = appGameDir() + "Logs\\"
	FString PlayerName = GetBugReportPlayerName();
	FString MapName = GetBugReportMapName();
	FVector Location = GetBugReportPlayerLocation();
	if (appCreateBugReport(Filename, BugDescription, MapName, PlayerName, Location))
	{
		return Filename;
	}
	return FString(TEXT(""));
}

// 0x111EC390  vtable slot 77 +308 (MakeReport, native void(string BugReportFilename, bool bTakeScreenShot, int WaitTime)).
// Flushes the log, then starts the external reporter; the screenshot directory (GSys->ScreenShotPath) is only handed over
// when a screenshot was requested.
void UHuxleyBugReportMenu::MakeReport(const FString& BugReportFilename, UBOOL bTakeScreenShot, INT WaitTime)
{
	GLog->Flush();	// vtable +8 of GLog
	if (bTakeScreenShot)
	{
		appLaunchBugReporter(BugReporterApp, BugReportFilename, LogFilename, GSys->ScreenShotPath, WaitTime, FString(TEXT("")));	// 0x10A2F960
	}
	else
	{
		appLaunchBugReporter(BugReporterApp, BugReportFilename, LogFilename, FString(TEXT("")), WaitTime, FString(TEXT("")));
	}
}

/*-----------------------------------------------------------------------------
	IUIDataStoreSubscriber::GetDataStoreBinding shared by UHuxleyUIIndexImage, UHuxleyUIArrayImage, UHuxleyUIBattleFieldLink
-----------------------------------------------------------------------------*/

// 0x111EC490  slot 2 (+8) of the secondary vtables ??_7UHuxleyUIIndexImage@@6B@_0 (0x11FB155C), ??_7UHuxleyUIArrayImage@@6B@_0
// (0x11FB1848) and ??_7UHuxleyUIBattleFieldLink@@6B@_0 (0x11FB1B38): the three classes share one folded body.
// `this` is the interface subobject (IUIDataStoreSubscriber) of the widget, NOT the UObject, which is why this is a free function
// (a __fastcall that mirrors thiscall with 2 stack args). Binding indices below 100 return the FString at interface+16; index >= 100
// is forwarded unchanged to 0x10CF8EF0.
// Unresolved: which member interface+16 is (the interface vptr sits at widget+0x44C, so it is widget+0x45C, the second FString
// of the FUIDataStoreBinding DataSource); and whose 0x10CF8EF0 this is (it reads +748/+752/+796 from the same pointer).
FString* __fastcall HuxleyUI_DataStoreSubscriber_GetDataStoreBinding(BYTE* Subscriber, void* Unused, FString* Result, INT BindingIndex)
{
	if (BindingIndex < 100)
	{
		new(Result) FString(*(const FString*)(Subscriber + 16));
		return Result;
	}
	new(Result) FString(((UUIObject*)(Subscriber - 0x44C))->GetDefaultDataBinding(BindingIndex));	// 0x10CF8EF0 on the widget (this - 1100)
	return Result;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIEditBox_Chat
	(exe offsets of the chat members are 4 below the header's, see HuxleyUI_03.NOTES.md; the code uses the member names)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x111EC500  vtable slot 136 +544 (UIScreenObject slot 136; ProcessInputChar(INT ControllerId, TCHAR Character) in 3240 -
// the parent's body switches on the low 16 bits of the second argument; name is a judgement).
// After the parent accepted a character and the string component exists, re-evaluates the chat mode from the typed text.
// Calls the parent through its fixed address 0x111E8EC0 (UHuxleyUIEditBox slot 136), not the vtable.
UBOOL UHuxleyUIEditBox_Chat::ProcessInputChar(INT ControllerId, TCHAR Character)
{
	if (!UHuxleyUIEditBox::ProcessInputChar(ControllerId, Character) || StringRenderComponent == NULL)	// StringRenderComponent = this+0x480
	{
		return FALSE;
	}
	UpdateChatMode();	// vtable +764 (slot 191)
	return TRUE;
}

// 0x111EC540  vtable slot 191 +764 (UpdateChatMode). TRUE only if the typed text starts with the chat separator
// (case-insensitive); then the whole text is handed to SetChatModeByText (vtable +760).
UBOOL UHuxleyUIEditBox_Chat::UpdateChatMode()
{
	// StringRenderComponent->UserText. The exe reads it at its own layout's offset; the raw +0xD0 used here before was not the
	// field in this engine's layout (garbage FString -> SECURE CRT invalid parameter on the first typed character in chat).
	struct FHxEditboxTextAccess : public UUIComp_DrawStringEditbox
	{
		static FString* Get( UUIComp_DrawStringEditbox* Comp ) { return &((FHxEditboxTextAccess*)Comp)->UserText; }
	};
	FString* UserText = FHxEditboxTextAccess::Get(StringRenderComponent);
	const INT PrefixLength = Separator.Len();	// exe: Num() ? Num()-1 : 0 (FString::Num is protected)
	FString TypedPrefix = UserText->Left(PrefixLength);	// 0x109030C0
	const UBOOL bMatches = appStricmp(*TypedPrefix, *Separator) == 0;
	if (bMatches)
	{
		return SetChatModeByText(*UserText);
	}
	return FALSE;
}

#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	0x111EE3B0  property -> UIProviderFieldValue (used by UHuxleyUIStructDataProvider, slots 70/71, via 0x111EF6E0 / 0x111EF8F0)
-----------------------------------------------------------------------------*/

// this (ecx) = the FUIProviderFieldValue to fill, then 4 stack args, callee pops 16 (`retn 10h`) - emulated with __fastcall.
// Parent = the owning object (passed through to ExportTextItem), Property = the struct member, Data = base address of the struct
// instance (so the value is at Data + Property->Offset), ArrayIndex = INDEX_NONE or the static/dynamic array element.
// Result kinds: Type 0 = plain value (StringValue, or ImageValue for Surface-typed object properties), Type 2 = UIRangeData
// (RangeValue copied, StringValue = "%.2f" of the current value), Type 3 = the sibling "<Name>Selection" INT array copied to
// ArrayValue. Returns FALSE (and leaves the struct alone) for a null property, or an array index outside a dynamic array.
struct FHxRawArray { void* Data; INT Num; INT Max; };	// raw dynamic array header (TArray layout)

UBOOL __fastcall HuxleyUI_FillProviderFieldValue(FUIProviderFieldValue* OutValue, void* Unused, UObject* Parent, UProperty* Property, BYTE* Data, INT ArrayIndex)
{
	if (Property == NULL)
	{
		return FALSE;
	}

	BYTE* ValueAddress = Data + Property->Offset;

	if (!Property->IsA(UArrayProperty::StaticClass()))
	{
		if (ArrayIndex != INDEX_NONE)
		{
			check(Property->ArrayDim>1);	// HuxleyUI.cpp:259
			ValueAddress += ArrayIndex * Property->ElementSize;
		}
	}
	else
	{
		// Dynamic array: either a "<Name>Selection" INT array sibling is exported as a collection, or one element is picked.
		UArrayProperty* ArrayProp = Cast<UArrayProperty>(Property);
		FString SelectionName = Property->GetName() + TEXT("Selection");
		UStruct* OwnerStruct = Cast<UStruct>(Property->GetOuter());
		UArrayProperty* SelectionProp = Cast<UArrayProperty>(FindField<UField>(OwnerStruct, *SelectionName));

		if (SelectionProp == NULL || !SelectionProp->Inner->IsA(UIntProperty::StaticClass()))
		{
			FHxRawArray* Array = (FHxRawArray*)ValueAddress;
			if (ArrayIndex < 0 || ArrayIndex >= Array->Num)
			{
				return FALSE;
			}
			Property = ArrayProp->Inner;
			ValueAddress = (BYTE*)Array->Data + ArrayIndex * Property->ArrayDim * Property->ElementSize;
		}
		else
		{
			OutValue->PropertyType = 3;
			FHxRawArray* Selection = (FHxRawArray*)(Data + SelectionProp->Offset);
			for (INT Index = 0; Index < Selection->Num; Index++)
			{
				OutValue->ArrayValue.AddItem(((INT*)Selection->Data)[Index]);	// 0x10957C10
			}
			return TRUE;
		}
	}

	// ---- one value (scalar, or the chosen array element) ----
	if (Property != NULL && (Property->GetClass()->ClassFlags & CLASS_IsAUObjectProperty)
		&& ((UObjectProperty*)Property)->PropertyClass->IsChildOf(USurface::StaticClass()))	// dword_123DCEE0 = USurface
	{
		// An object property whose class is a Surface: pass the pointer as ImageValue. The exe reads it as a float and stores
		// the 32 bits back (same bits).
		OutValue->ImageValue = *(USurface**)ValueAddress;
		OutValue->PropertyTag = Property->GetFName();
		OutValue->PropertyType = 0;
		return TRUE;
	}

	static UScriptStruct* UIRangeStruct = FindObject<UScriptStruct>(UUIRoot::StaticClass(), TEXT("UIRangeData"));	// dword_123F11FC, guarded static
	checkf(UIRangeStruct != NULL, TEXT("Unable to find UIRangeData struct within UIRoot!"));	// HuxleyUI.cpp:278

	if (Property != NULL && (Property->GetClass()->ClassFlags & CLASS_IsAUStructProperty)
		&& ((UStructProperty*)Property)->Struct->IsChildOf(UIRangeStruct))
	{
		OutValue->PropertyTag = Property->GetFName();
		OutValue->PropertyType = 2;
		appMemcpy(&OutValue->RangeValue, ValueAddress, sizeof(FUIRangeData));	// 5 dwords into +0x28
		OutValue->StringValue = FString::Printf(TEXT("%.2f"), ((FUIRangeData*)ValueAddress)->GetCurrentValue());	// 0x10C32A50, 0x10A03790
		return TRUE;
	}

	FString ValueString;
	if (Property->IsA(UFloatProperty::StaticClass()))	// dword_123D76B8 = UFloatProperty
	{
		ValueString = FString::Printf(TEXT("%.2f"), *(FLOAT*)ValueAddress);
	}
	else
	{
		// PortFlags = low bit of PropertyFlags (CPF_Edit). Quirk reproduced as compiled.
		Property->ExportTextItem(ValueString, ValueAddress, NULL, Parent, (INT)(Property->PropertyFlags & 1));
	}
	OutValue->PropertyTag = Property->GetFName();
	OutValue->PropertyType = 0;
	OutValue->StringValue = ValueString;
	return TRUE;
}
