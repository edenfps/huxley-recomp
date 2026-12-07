/*=============================================================================
	D3D9DrvPrivate.h: Private D3D RHI definitions.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

// Definitions.
#define DEBUG_SHADERS 0

// Dependencies
#include "Engine.h"
#include "D3D9Drv.h"

/**
 * The D3D RHI stats.
 */
enum ED3D9RHIStats
{
	STAT_D3D9PresentTime = STAT_D3D9RHIFirstStat,
	STAT_D3D9DrawPrimitiveCalls,
	STAT_D3D9Triangles,
	STAT_D3D9Lines,
};
