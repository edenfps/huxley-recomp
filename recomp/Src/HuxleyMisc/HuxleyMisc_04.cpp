// HuxleyMisc_04.cpp - huxleymisc slice 04, the last (functions idx 205-248 of huxleymisc.tags.tsv,
// huxleymisc.c lines 7680-9359, 0x1124CAF0 - 0x11285810). See HuxleyMisc_04.NOTES.md.
// Source files of HuxleyMMOGame.exe in this slice:
//   uhuxleyuicomp_drawstringeditboxmultiline.cpp   1 real (the multi-line editbox string renderer), the rest generated
//   huxleyturret.cpp / huxleyparticle.cpp           one generated IMPLEMENT_CLASS piece each (turret: 1, particle: 2)
//   huxleymmogame.cpp                               5 real (UpdateOp x3, UpdateDynamicLinks x2) + generated class/dtor/ctor pieces
// Generated pieces (IMPLEMENT_CLASS, ctors/dtors, TArray helpers, std::vector helpers) are only listed in the NOTES.
// Definitions that need a declaration the generated headers do not have yet are inside RECOMP_PENDING_DECLS
// (declarations in HuxleyMisc_04.decls).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyMisc_04.types.h"
#include <vector>

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	Engine / unidentified code called from this slice (not part of these source files).
	__fastcall(ecx, edx_unused, ...) stands in for __thiscall on a free declaration. Nothing is linked.
-----------------------------------------------------------------------------*/

// 3240-only engine code (C:\HuxleyEngine3240\Src\Engine\Src\Port3240_r3.cpp): UUIString::StringSize with the extra trailing-spacing flag.
extern void Port3240_UIString_StringSize(FRenderParameters& Params, const TCHAR* Text, const TCHAR* EOL, UBOOL bNoTrailingSpacing);	// 0x10E887F0 (cdecl)

// Source-location strings of the check()s, exactly as in the exe.
// ".\\Src\\UHuxleyUIComp_DrawStringEditboxMultiline.cpp" lines 495 and 563.

/*=============================================================================
	uhuxleyuicomp_drawstringeditboxmultiline.cpp
=============================================================================*/

#if RECOMP_PENDING_DECLS
// 0x1124CD20 [UHuxleyUIComp_DrawStringEditboxMultiline vtable +328, slot 82 = UUIComp_DrawString::InternalRender_String]
// Renders the string like the single-line editbox but lays the text out as lines: selection rectangles per line and a
// caret node drawn with the string's line height. Only active when the Multiline bit (+0x200) is set; otherwise it is
// the single-line editbox renderer (0x10D54290 = UUIComp_DrawStringEditbox::InternalRender_String).
//
// EXE QUIRKS (kept, see NOTES): after a selection pass the code that restores DrawX / DrawY for the caret reads two stack
// slots the selection pass has reused, so DrawY becomes the bit pattern of the freed scratch pointer read as a float (about
// 1e-30 or less, effectively 0) and DrawX becomes 0 if any line used the "text before the selection" measurement.
void UHuxleyUIComp_DrawStringEditboxMultiline::InternalRender_String(FCanvas* Canvas, FRenderParameters& Parameters)
{
	FRenderParameters& Params = Parameters;

	if (!Multiline)
	{
		UUIComp_DrawStringEditbox::InternalRender_String(Canvas, Parameters);	// 0x10D54290
		return;
	}

	UUIEditBox* EditboxOwner = (UUIEditBox*)GetOuter();	// this+0x28, no class check

	UUIComp_DrawString::InternalRender_String(Canvas, Parameters);	// 0x10D4C5B0 (the plain string renderer, not the editbox one)

	// the editbox is only drawn for a player that has it focused (UUIInteraction::GetPlayerCount 0x10C42E30, UUIObject::IsFocused 0x10CF0220)
	const INT NumPlayers = UUIInteraction::GetPlayerCount();
	INT PlayerIndex = 0;
	UBOOL bIsFocused = FALSE;
	for (; PlayerIndex < NumPlayers; PlayerIndex++)
	{
		if (EditboxOwner->IsFocused(PlayerIndex, NULL))
		{
			bIsFocused = TRUE;
			break;
		}
	}
	if (!bIsFocused || ValueString == NULL)
	{
		return;
	}

	// stack slots the exe keeps for the caret restore (see the quirk note above)
	FLOAT CaretDrawX = Params.DrawX;	// var_170
	FLOAT CaretDrawY = Params.DrawY;	// var_1A8

	INT SelMin = -1;
	INT SelMax = -1;
	if (GetSelectionRange(SelMin, SelMax))	// 0x10D53DE0
	{
		// scratch array, one default FRenderParameters per node after the first; allocated, constructed (0x1124AE10) and freed
		// again without ever being read
		const INT NumNodes = ValueString->Nodes.Num() - 1;
		FRenderParameters* Scratch = (FRenderParameters*)appMalloc((DWORD)(sizeof(FRenderParameters) * NumNodes), 8);
		if (Scratch != NULL)
		{
			for (INT ScratchIndex = 0; ScratchIndex < NumNodes; ScratchIndex++)
			{
				new(&Scratch[ScratchIndex]) FRenderParameters();
			}
		}

		// ---- 1: split the nodes into lines (node 0 is skipped; every node with bForceWrap starts a new line) ----
		std::vector<FHxMultilineLineInfo> Lines;	// exe: std::vector (checked iterators), see types.h
		INT LineNum = 0;	// index of the line the next node goes to
		for (INT NodeIndex = 0; NodeIndex < NumNodes; NodeIndex++)
		{
			FUIStringNode* Node = ValueString->Nodes(NodeIndex + 1);
			if (Node->bForceWrap)	// +0x30 & 1
			{
				LineNum++;
			}
			while ((INT)Lines.size() <= LineNum)
			{
				Lines.push_back(FHxMultilineLineInfo());
			}
			FHxMultilineLineInfo& Line = Lines[LineNum];
			Line.Width = Node->Extent.X + Line.Width;
			Line.Height = (Node->Extent.Y < Line.Height) ? Line.Height : Node->Extent.Y;
			if (Node->IsTextNode())	// vtable +32
			{
				FUIStringNode_Text* TextNode = (FUIStringNode_Text*)Node;
				Line.Length += TextNode->RenderedText.Len();	// Num ? Num - 1 : 0, ArrayNum at node +0x38
				Line.Text += *TextNode->RenderedText;	// 0x1090B420 (FString += const TCHAR*)
			}
		}

		// ---- 2: auto-scale every line, number its characters, intersect the selection with it ----
		const INT TotalLines = LineNum + 1;
		INT CharPos = 0;
		for (INT LineIndex = 0; LineIndex < TotalLines; LineIndex++)
		{
			if (LineIndex >= (INT)Lines.size())
			{
				break;
			}
			FHxMultilineLineInfo& Line = Lines[LineIndex];
			ValueString->GetAutoScaleValue(FVector2D(Params.DrawXL, Params.DrawYL), FVector2D(Line.Width, Line.Height), Line.Scale);	// 0x10E86AF0
			const INT LineStart = CharPos;
			CharPos += Line.Length;
			Line.EndChar = CharPos;
			if (LineStart < SelMin && SelMin < CharPos)
			{
				Line.SelStart = SelMin - LineStart;
				Line.SelEnd = Line.Length - 1;
			}
			if (LineStart < SelMax && SelMax < CharPos)
			{
				Line.SelEnd = SelMax - LineStart;
			}
			if (SelMin <= LineStart && CharPos <= SelMax)
			{
				Line.SelStart = 0;
				Line.SelEnd = Line.Length - 1;
			}
		}

		// ---- 3: draw the selection background of every line that touches the selection ----
		UBOOL bUsedPrefixMeasure = FALSE;	// true once the exe's temporary FString that overlays DrawX's slot was built
		for (INT LineIndex = 0; LineIndex < TotalLines; LineIndex++)
		{
			if (LineIndex >= (INT)Lines.size())
			{
				break;
			}
			FHxMultilineLineInfo& Line = Lines[LineIndex];

			FRenderParameters LineParams = Params;	// 68-byte copy
			FUICombinedStyleData Style;			// 0x10E95DA0
			const UBOOL bHasStyle = GetFinalStringStyle(Style);	// 0x10D4D920
			check(bHasStyle);	// "GetFinalStringStyle(CombinedStyleData)", line 495
			LineParams.Scaling.X = Style.TextScale.X * Line.Scale.X;
			LineParams.Scaling.Y = Line.Scale.Y * Style.TextScale.Y;
			LineParams.DrawFont = Style.DrawFont;
			LineParams.SpacingAdjust = Style.TextSpacingAdjust;				// +0x80 / +0x84

			if (Line.SelStart != -1)
			{
				FLOAT PrefixWidth = 0.f;
				FLOAT SelectionYOffset = 0.f;
				if (Line.SelStart > 0)
				{
					FRenderParameters PrefixParams = LineParams;
					const FString SelectedText = GetSelectedText();	// 0x10D53E70
					bUsedPrefixMeasure = TRUE;
					FString Prefix = Line.Text.Mid(0, Line.SelStart);	// 0x10903120
					const TCHAR* SelChars = *SelectedText;	// exe reads Data[0] without a NULL check (FString::operator* is the safe equivalent)
					const UBOOL bSelStartsWithBlank = (SelChars[0] == 32 || SelChars[0] == 9);
					Port3240_UIString_StringSize(PrefixParams, *Prefix, NULL, bSelStartsWithBlank);	// 0x10E887F0
					PrefixWidth = PrefixParams.DrawXL;
				}

				FRenderParameters SelParams = LineParams;
				const FString SelectedText2 = GetSelectedText();
				FString SelectedPart = Line.Text.Mid(Line.SelStart, Line.SelEnd - Line.SelStart);
				const TCHAR* SelChars2 = *SelectedText2;	// same, no NULL check in the exe
				const UBOOL bSelStartsWithBlank2 = (SelChars2[0] == 32 || SelChars2[0] == 9);
				Port3240_UIString_StringSize(SelParams, *SelectedPart, NULL, bSelStartsWithBlank2);
				const FLOAT SelectionWidth = SelParams.DrawXL;

				// Y offset of the line: the exe adds THIS line's height once per preceding line (it reads the height of the
				// current line in every step, not of the line it passes over)
				for (INT PrecedingLine = 0; PrecedingLine < LineIndex; PrecedingLine++)
				{
					SelectionYOffset = SelectionYOffset + Line.Height;
				}

				// global DrawTile 0x10CB8400, colour = this+0x1E0 (SelectionBackgroundColor)
				::DrawTile(Canvas, LineParams.DrawX + PrefixWidth, LineParams.DrawY + SelectionYOffset, SelectionWidth, Line.Height,
					0.f, 0.f, 0.f, 0.f, *(FLinearColor*)((BYTE*)this + 0x1E0), NULL, TRUE);	// 64BIT: SelectionBackgroundColor by offset (3240 layout; not in the 490 header)
			}
		}

		appFree(Scratch);	// GMalloc->Free; the lines vector and its strings are destroyed by scope exit

		// the stack-slot reuse of the exe (see the function comment): DrawY slot now holds the freed scratch pointer's bits
		appMemcpy(&CaretDrawY, &Scratch, sizeof(FLOAT));	// 64BIT: reads the low 32 bits of the pointer
		if (bUsedPrefixMeasure)
		{
			CaretDrawX = 0.f;	// the temporary FString (ArrayMax == 0 after its destructor) overlays the DrawX slot
		}
	}

	// ---- caret: only for a node that exists, when the caret is on and the editbox is not read-only ----
	if (CaretNode != NULL && StringCaret.bDisplayCaret && !EditboxOwner->bReadOnly)	// +0x1F0, +0x1AC & 1, owner +0x494 & 1
	{
		Params.DrawX = CaretDrawX;
		Params.DrawY = Params.DrawYL * 0.0 + CaretDrawY;	// the exe multiplies by 0.0 (dbl 0x11CAD6B8)
		Params.DrawXL = StringCaret.CaretWidth;	// +0x1B4
		Params.ImageExtent.X = CaretNode->Extent.X;	// +0x18 / +0x1C of the node
		Params.ImageExtent.Y = CaretNode->Extent.Y;

		FUICombinedStyleData CaretStyle;
		const UBOOL bHasCaretStyle = GetFinalStringStyle(CaretStyle);	// 0x10D4D920
		check(bHasCaretStyle);	// line 563
		Params.DrawYL = (FLOAT)CaretStyle.DrawFont->Characters(32).VSize * CaretStyle.TextScale.Y;	// the space glyph's height	// fild / fmul / fstp
		CaretNode->Render_Node(Canvas, Parameters);	// vtable +20
	}
}
#endif

/*=============================================================================
	huxleymmogame.cpp  (the Kismet actions that open dialogue / quest windows)
=============================================================================*/

#if RECOMP_PENDING_DECLS
// 0x11284710 [UHuxleySeqAct_OpenDialogueDialogBox vtable +368, slot 92 = USequenceOp::UpdateDynamicLinks]
// Keeps one output link per button: OutputLinks = 1 ("closed") + Buttons.Num(), the button links described "Button %d".
void UHuxleySeqAct_OpenDialogueDialogBox::UpdateDynamicLinks()
{
	const INT Excess = OutputLinks.Num() - Buttons.Num() - 1;
	if (Excess <= 0)
	{
		if (Excess < 0)
		{
			OutputLinks.AddZeroed(1 - (OutputLinks.Num() - Buttons.Num()));	// 0x10902410 + memset 52 per element
			// the exe re-labels the button links only when it has just added links
			for (INT ButtonIndex = 0; ButtonIndex < Buttons.Num(); ButtonIndex++)
			{
				OutputLinks(ButtonIndex + 1).LinkDesc = FString::Printf(TEXT("Button %d"), ButtonIndex);	// 0x1093FF10
			}
		}
	}
	else
	{
		OutputLinks.Remove(Buttons.Num() + 1, Excess);	// 0x10AEA870
	}
}

// 0x11284850 [UHuxleySeqAct_OpenQuestDialogueBox vtable +368, slot 92 = USequenceOp::UpdateDynamicLinks]
// Identical code to the dialogue box version (same members, same layout).
void UHuxleySeqAct_OpenQuestDialogueBox::UpdateDynamicLinks()
{
	const INT Excess = OutputLinks.Num() - Buttons.Num() - 1;
	if (Excess <= 0)
	{
		if (Excess < 0)
		{
			OutputLinks.AddZeroed(1 - (OutputLinks.Num() - Buttons.Num()));
			for (INT ButtonIndex = 0; ButtonIndex < Buttons.Num(); ButtonIndex++)
			{
				OutputLinks(ButtonIndex + 1).LinkDesc = FString::Printf(TEXT("Button %d"), ButtonIndex);
			}
		}
	}
	else
	{
		OutputLinks.Remove(Buttons.Num() + 1, Excess);
	}
}

// 0x11284C80 [UHuxleySeqAct_OpenDialogueDialogBox vtable +344, slot 86 = USequenceOp::UpdateOp]
// While the action is latent: a second impulse on the second input ("close") re-runs the script's Activated, which closes the
// dialogue. Done once the player closed the dialogue.
UBOOL UHuxleySeqAct_OpenDialogueDialogBox::UpdateOp(FLOAT DeltaTime)
{
	if (InputLinks.Num() > 1 && InputLinks(1).bHasImpulse)	// +0x94 > 1, link 1 +12 & 1
	{
		eventActivated();	// FindFunctionChecked(ENGINE_Activated) 0x123D8804 + ProcessEvent
	}
	return bDialogClosed;	// +0x118 bit 1
}

// 0x11284DD0 [UHuxleySeqAct_OpenQuestCompleteMenu vtable +344, slot 86 = USequenceOp::UpdateOp]
// Re-runs Activated while the first input has impulse (no Num check on InputLinks, as in the exe); done once the menu closed.
UBOOL UHuxleySeqAct_OpenQuestCompleteMenu::UpdateOp(FLOAT DeltaTime)
{
	if (InputLinks(0).bHasImpulse)	// link 0 +12 & 1, unchecked index
	{
		eventActivated();
	}
	return bMenuClosed;	// +0xEC & 1
}

// 0x11284EC0 [UHuxleySeqAct_OpenQuestDialogueBox vtable +344, slot 86 = USequenceOp::UpdateOp]
// Same as the dialogue box version.
UBOOL UHuxleySeqAct_OpenQuestDialogueBox::UpdateOp(FLOAT DeltaTime)
{
	if (InputLinks.Num() > 1 && InputLinks(1).bHasImpulse)
	{
		eventActivated();
	}
	return bDialogClosed;
}
#endif
