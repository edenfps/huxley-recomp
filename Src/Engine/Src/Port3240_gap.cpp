/*=============================================================================
	Port3240_gap.cpp: 3240-only Engine code the Huxley recomp (HuxleyGap / HuxleyVehicle / HuxleyAnimNodes) calls.
	Written from the 3240 executable (HuxleyMMOGame.exe), not part of the 2007 reference.
=============================================================================*/

#include "EnginePrivate.h"
#include "EngineGameEngineClasses.h"

/**
 * FixedTurn (3240 0x10BC7AE0): moves a 16 bit angle Current towards Desired by at most |DeltaRate|, the short way round,
 * and returns the new angle masked to 16 bits. DeltaRate == 0 returns the (masked) Current unchanged.
 */
INT FixedTurn( INT Current, INT Desired, INT DeltaRate )
{
	Current &= 65535;
	Desired &= 65535;

	if( DeltaRate == 0 )
	{
		return Current;
	}

	const INT Step = Abs(DeltaRate);
	if( Current > Desired )
	{
		const INT Distance = Current - Desired;
		if( Distance < 32768 )
		{
			Current -= Min(Distance, Step);
		}
		else
		{
			Current += Min(Desired + 65536 - Current, Step);
		}
	}
	else
	{
		const INT Distance = Desired - Current;
		if( Distance < 32768 )
		{
			Current += Min(Distance, Step);
		}
		else
		{
			Current -= Min(Current + 65536 - Desired, Step);
		}
	}
	return Current & 65535;
}

/**
 * 3240 0x10CE9D00: GEngine->GameViewport->(+100)->(+128): the object whose ints at +84/+88 are the cursor position (the UI code reads
 * them with no NULL check). The 3240 object is not modelled in this engine tree, so a scratch block with the cursor position at
 * +84 / +88 is refreshed from the game viewport and returned; NULL without a game viewport, as in the exe.
 */
BYTE* HxEngine_GetCursorSource()
{
	static BYTE CursorSource[128];
	UGameEngine* GameEngine = Cast<UGameEngine>(GEngine);
	if( GameEngine && GameEngine->GameViewport && GameEngine->GameViewport->Viewport )
	{
		*(INT*)(CursorSource + 84) = GameEngine->GameViewport->Viewport->GetMouseX();
		*(INT*)(CursorSource + 88) = GameEngine->GameViewport->Viewport->GetMouseY();
		return CursorSource;
	}
	return NULL;
}
