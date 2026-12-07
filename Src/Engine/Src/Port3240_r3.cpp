/*=============================================================================
	Port3240_r3.cpp: engine-side 3240 text/UI routines that HuxleyMMOGame.exe's Huxley code calls and the engine did not have in
	this form. Added for the recomp link wave R3; every function gives the exe address it was ported from.

	  * Port3240_UIObject_ProjectCursor     0x10D17E70  (screen point -> point in the widget's own plane)
	  * Port3240_DrawString                 0x10CB8820  (DrawString with horizontal spacing adjust + viewport height override)
	  * Port3240_UIString_StringSize        0x10E887F0  (UUIString::StringSize with font resolution pages, spacing adjust and a
	                                                     trailing-spacing flag)
	  * Port3240_UIString_ClipString        0x10E88A70  (UUIString::ClipString with the same, plus partial-character mode)
=============================================================================*/

#include "EnginePrivate.h"
#include "EngineUserInterfaceClasses.h"
#include "EngineUIPrivateClasses.h"

/*-----------------------------------------------------------------------------
	Widget plane projection
-----------------------------------------------------------------------------*/

/**
 * 0x10D17E70: converts a pixel position into the position on the widget's own plane (the plane Z=0 of canvas space) that lies
 * under it. Un-projects the pixel at depth 0 and depth 1, takes the ray through both and intersects it with Z=0; the result is
 * shifted by half a pixel in X and Y.
 */
FVector Port3240_UIObject_ProjectCursor( const UUIScreenObject* Widget, const FVector2D& ScreenPoint )
{
	const FVector Near = Widget->DeProject(FVector(ScreenPoint.X, ScreenPoint.Y, 0.f));
	const FVector Far1 = Widget->DeProject(FVector(ScreenPoint.X, ScreenPoint.Y, 1.f));

	const FVector Direction = (Far1 - Near).SafeNormal();
	const FVector Far = Near + Direction * 1.7014117e38f;

	// intersection of Near..Far with the plane (0,0,1,0)
	const FLOAT Time = (-Near.Z) / (Far.Z - Near.Z);
	return FVector((Far.X - Near.X) * Time + Near.X - 0.5f, (Far.Y - Near.Y) * Time + Near.Y - 0.5f, (Far.Z - Near.Z) * Time + Near.Z);
}

/*-----------------------------------------------------------------------------
	Font helpers shared by the text routines below
-----------------------------------------------------------------------------*/

// the height the font's resolution page / scaling factor are chosen for when the caller gives none: the game viewport, else 768
static FLOAT Port3240_GetFontResolutionTest()
{
	if ( GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport )
	{
		return (FLOAT)GEngine->GameViewport->Viewport->GetSizeY();
	}
	return 768.f;
}

// 0x10E88680: size of a typical character: '0', or 'A' when the font has no '0'; zero when neither exists
static void Port3240_GetDefaultCharSize( UFont* Font, INT PageIndex, FLOAT& out_Width, FLOAT& out_Height )
{
	Font->GetCharSize(TCHAR('0'), out_Width, out_Height, PageIndex);
	if ( out_Width == 0.f )
	{
		Font->GetCharSize(TCHAR('A'), out_Width, out_Height, PageIndex);
	}
}

/*-----------------------------------------------------------------------------
	DrawString
-----------------------------------------------------------------------------*/

/**
 * 0x10CB8820: DrawString (cdecl). Differs from the 490 DrawString: the font resolution is taken from *ViewportHeight when that is
 * given and non-zero, the spacing between characters is (Kerning + HorizSpacingAdjust) scaled, every glyph is placed at a whole pixel
 * X and Y (Y includes the glyph's vertical offset), and the glyph pages are looked up through the resolution page index.
 *
 * @return	the width of the drawn text, in whole pixels
 */
INT Port3240_DrawString( FCanvas* Canvas, FLOAT StartX, FLOAT StartY, const TCHAR* Text, UFont* Font, const FLinearColor& Color, FLOAT XScale, FLOAT YScale, FLOAT HorizSpacingAdjust, FLOAT* ViewportHeight )
{
	if ( Font == NULL || Text == NULL )
	{
		return 0;
	}

	const FLOAT FontResolutionTest = (ViewportHeight == NULL || *ViewportHeight == 0.f) ? (FLOAT)Canvas->GetRenderTarget()->GetSizeY() : *ViewportHeight;
	const INT PageIndex = Font->GetResolutionPageIndex(FontResolutionTest);
	const FLOAT FontScale = Font->GetScalingFactor(FontResolutionTest);

	XScale *= FontScale;
	YScale *= FontScale;
	const FLOAT CharSpacing = ((FLOAT)Font->Kerning + HorizSpacingAdjust) * XScale;

	FLOAT LineX = 0.f;
	for ( INT Index = 0; Text[Index]; Index++ )
	{
		const INT FontIndex = (TCHARU)Font->RemapChar(Text[Index]) + PageIndex;
		if ( FontIndex < 0 || FontIndex >= Font->Characters.Num() )
		{
			continue;
		}

		const FFontCharacter& Char = Font->Characters(FontIndex);
		if ( !Font->Textures.IsValidIndex(Char.TextureIndex) )
		{
			continue;
		}
		UTexture2D* Tex = Font->Textures(Char.TextureIndex);
		if ( Tex == NULL || Tex->Resource == NULL )
		{
			continue;
		}

		const FLOAT SizeX = (FLOAT)Tex->SizeX;
		const FLOAT SizeY = (FLOAT)Tex->SizeY;
		const FLOAT ScaledSizeU = (FLOAT)Char.USize * XScale;
		const FLOAT ScaledSizeV = (FLOAT)Char.VSize * YScale;

		DrawTile(Canvas,
			(FLOAT)appTrunc(LineX + StartX),
			(FLOAT)appTrunc((FLOAT)Char.VerticalOffset * YScale + StartY),
			ScaledSizeU, ScaledSizeV,
			(FLOAT)Char.StartU / SizeX, (FLOAT)Char.StartV / SizeY,
			(FLOAT)Char.USize / SizeX, (FLOAT)Char.VSize / SizeY,
			Color, Tex->Resource, TRUE);

		// spacing is added after the glyph only when another non-whitespace character follows
		if ( Text[Index + 1] == 0 || appIsWhitespace(Text[Index + 1]) )
		{
			LineX += ScaledSizeU;
		}
		else
		{
			LineX += ScaledSizeU + CharSpacing;
		}
	}

	return appTrunc(LineX);
}

/*-----------------------------------------------------------------------------
	UUIString::StringSize / ClipString
-----------------------------------------------------------------------------*/

/**
 * 0x10E887F0: UUIString::StringSize (cdecl, static) as 3240 has it. Measures with the font's resolution page and scaling factor for
 * the game viewport height, and uses (Kerning + Parameters.SpacingAdjust.X) as the spacing between characters.
 *
 * @param	bNoTrailingSpacing	when TRUE no spacing is added after the last character of the text
 */
void Port3240_UIString_StringSize( FRenderParameters& Parameters, const TCHAR* pText, const TCHAR* EOL, UBOOL bNoTrailingSpacing )
{
	Parameters.DrawXL = 0.f;
	Parameters.DrawYL = 0.f;

	UFont* Font = Parameters.DrawFont;
	if ( Font == NULL )
	{
		return;
	}

	const FLOAT FontResolutionTest = Port3240_GetFontResolutionTest();
	const INT PageIndex = Font->GetResolutionPageIndex(FontResolutionTest);
	const FLOAT FontScale = Font->GetScalingFactor(FontResolutionTest);

	FLOAT DefaultCharWidth, DefaultCharHeight;
	Port3240_GetDefaultCharSize(Font, PageIndex, DefaultCharWidth, DefaultCharHeight);

	const FLOAT ScaleX = Parameters.Scaling.X * FontScale;
	const FLOAT ScaleY = Parameters.Scaling.Y * FontScale;
	const FLOAT CharSpacing = ((FLOAT)Font->Kerning + Parameters.SpacingAdjust.X) * ScaleX;
	const FLOAT EmptyLineHeight = (Parameters.SpacingAdjust.Y + DefaultCharHeight) * ScaleY;

	const TCHAR* pCurrentPos = pText;
	while ( *pCurrentPos )
	{
		// each EOL character is an empty line
		if ( EOL != NULL )
		{
			while ( *pCurrentPos == *EOL )
			{
				Parameters.DrawYL = Max<FLOAT>(Parameters.DrawYL, EmptyLineHeight);
				pCurrentPos++;
			}
			if ( *pCurrentPos == 0 )
			{
				break;
			}
		}

		const TCHAR CurrentChar = *pCurrentPos++;
		FLOAT CharWidth, CharHeight;
		Font->GetCharSize(CurrentChar, CharWidth, CharHeight, PageIndex);
		if ( CharHeight == 0.f && CurrentChar == TCHAR('\n') )
		{
			CharHeight = DefaultCharHeight;
		}

		CharWidth *= ScaleX;
		CharHeight *= ScaleY;
		if ( *pCurrentPos != TCHAR(' ') && *pCurrentPos != TCHAR('\t') && (*pCurrentPos != 0 || !bNoTrailingSpacing) )
		{
			CharWidth += CharSpacing;
		}

		Parameters.DrawXL += CharWidth;
		Parameters.DrawYL = Max<FLOAT>(Parameters.DrawYL, Parameters.SpacingAdjust.Y * ScaleY + CharHeight);
	}
}

/**
 * 0x10E88A70: UUIString::ClipString (cdecl, static) as 3240 has it. Same contract as the 490 version (DrawX / DrawXL give the bounding
 * region, the characters that fit are returned, DrawXL / DrawYL receive the size of the result) with these differences: the font's
 * resolution page and scaling factor are used (for Parameters.ViewportHeight, else the game viewport, else 768), the character
 * spacing is (Kerning + SpacingAdjust.X) scaled, the result height includes SpacingAdjust.Y and the height of a typical character is
 * the minimum, and the two trailing flags below.
 *
 * @param	ClipAlignment			UIALIGN_Left or UIALIGN_Right (the latter keeps the end of the string); UIALIGN_Center acts as Left
 * @param	bSpacingBetweenOnly		when TRUE spacing is only added between two characters that are both inside the string
 * @param	bAllowPartialCharacter	when TRUE a character that overflows the region is still taken if at least half of it fits
 */
void Port3240_UIString_ClipString( FRenderParameters& Parameters, const TCHAR* pText, FString& out_ResultString, BYTE ClipAlignment, INT bSpacingBetweenOnly, INT bAllowPartialCharacter )
{
	check(pText != NULL);
	check(Parameters.DrawFont != NULL);

	if ( *pText == 0 )
	{
		return;
	}

	if ( ClipAlignment == UIALIGN_Center )
	{
		debugf(NAME_Warning, TEXT("UUIString::ClipString: Only left and right alignment is supported.  Changing ClipAlignment from UIALIGN_Center to UIALIGN_Left."));
		ClipAlignment = UIALIGN_Left;
	}

	UFont* Font = Parameters.DrawFont;
	const FLOAT FontResolutionTest = Parameters.ViewportHeight > 0.f ? Parameters.ViewportHeight : Port3240_GetFontResolutionTest();
	const INT PageIndex = Font->GetResolutionPageIndex(FontResolutionTest);
	const FLOAT FontScale = Font->GetScalingFactor(FontResolutionTest);

	const FLOAT ScaleX = Parameters.Scaling.X * FontScale;
	const FLOAT ScaleY = Parameters.Scaling.Y * FontScale;
	const FLOAT CharSpacing = ((FLOAT)Font->Kerning + Parameters.SpacingAdjust.X) * ScaleX;
	const FLOAT LineSpacingY = Parameters.SpacingAdjust.Y * ScaleY;

	FLOAT DefaultCharWidth, DefaultCharHeight;
	Port3240_GetDefaultCharSize(Font, PageIndex, DefaultCharWidth, DefaultCharHeight);
	DefaultCharHeight *= ScaleY;

	const INT SourceStringLength = appStrlen(pText);
	const FLOAT ClipX = Parameters.DrawXL - Parameters.DrawX;
	Parameters.DrawXL = 0.f;
	Parameters.DrawYL = 0.f;
	out_ResultString.Empty(SourceStringLength);

	FLOAT LineXL = 0.f;
	FLOAT LineYL = LineSpacingY + DefaultCharHeight;

	const TCHAR* FirstCharacter = pText;
	const TCHAR* LastCharacter = &pText[SourceStringLength];
	const INT CharIncrement = ClipAlignment == UIALIGN_Left ? 1 : -1;
	const TCHAR* pChar = (ClipAlignment == UIALIGN_Left || SourceStringLength == 0) ? FirstCharacter : LastCharacter - 1;

	while ( pChar >= FirstCharacter )
	{
		const TCHAR CurrentCharacter = *pChar;
		pChar += CharIncrement;
		if ( pChar > LastCharacter )
		{
			break;
		}

		FLOAT CharWidth, CharHeight;
		Font->GetCharSize(CurrentCharacter, CharWidth, CharHeight, PageIndex);
		if ( CharHeight == 0.f && CurrentCharacter == TCHAR('\n') )
		{
			CharHeight = DefaultCharHeight;		// already scaled: the exe scales it a second time below
		}
		CharWidth *= ScaleX;
		CharHeight *= ScaleY;

		const UBOOL bOverflow = CharWidth + LineXL > ClipX;
		if ( bOverflow && (!bAllowPartialCharacter || (DOUBLE)ClipX + 0.0001 <= (DOUBLE)CharWidth * 0.5 + (DOUBLE)LineXL) )
		{
			break;
		}

		UBOOL bSkipSpacing;
		if ( CharIncrement <= 0 )
		{
			bSkipSpacing = CurrentCharacter == TCHAR(' ') || CurrentCharacter == TCHAR('\t');
		}
		else
		{
			bSkipSpacing = *pChar == TCHAR(' ') || *pChar == TCHAR('\t');
		}
		if ( !bSkipSpacing && (!bSpacingBetweenOnly || (pChar > FirstCharacter && pChar < LastCharacter && *pChar)) )
		{
			CharWidth += CharSpacing;
		}

		LineXL += CharWidth;
		LineYL = Max<FLOAT>(LineYL, CharHeight + LineSpacingY);

		if ( CurrentCharacter != 0 )
		{
			out_ResultString += CurrentCharacter;
		}

		if ( bOverflow || pChar < FirstCharacter )
		{
			break;
		}
	}

	if ( ClipAlignment == UIALIGN_Right )
	{
		out_ResultString.ReverseString();
	}

	Parameters.DrawXL = LineXL;
	Parameters.DrawYL = LineYL;
}
