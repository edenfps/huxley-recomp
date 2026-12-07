// HuxleyMisc_04.types.h - C++-only types used by huxleymisc slice 04 (UHuxleyUIComp_DrawStringEditboxMultiline).
// 3240 differs from the reference engine headers here, so the types are mirrored by size / offset.
#pragma once

#ifndef RECOMP_TYPE_FHxMultilineLineInfo
#define RECOMP_TYPE_FHxMultilineLineInfo
// One rendered line of the multi-line editbox, 44 bytes. The exe keeps these in a std::vector (MSVC 9 checked iterators:
// container proxy + first/last/end-of-capacity, element stride 44); copy constructor 0x1124C500, insert 0x1124C7E0,
// destructor loop 0x1124C590. Default-constructed by the code that pushes a fresh line inside 0x1124CD20:
// SelStart = SelEnd = -1, the four counters 0, Scale = (1,1), empty string.
struct FHxMultilineLineInfo
{
	INT			SelStart;	// +0x00  first selected char of this line (-1 = none)
	INT			SelEnd;		// +0x04  one past the last selected char of this line (-1 = none)
	INT			EndChar;	// +0x08  running character total up to the end of this line
	FLOAT		Width;		// +0x0C  summed node extents
	FLOAT		Height;		// +0x10  tallest node extent
	INT			Length;		// +0x14  characters on the line
	FVector2D	Scale;		// +0x18  auto-scale result (UUIString auto-scale helper 0x10E86AF0)
	FString		Text;		// +0x20  concatenated text of the line's text nodes

	FHxMultilineLineInfo()
		: SelStart(-1), SelEnd(-1), EndChar(0), Width(0.f), Height(0.f), Length(0), Scale(1.f, 1.f)
	{}
};
#endif
