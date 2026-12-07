/*=============================================================================
	DynamicRHI.cpp: Dynamically bound Render Hardware Interface implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"

#if USE_DYNAMIC_RHI

// External dynamic RHI factory functions.
extern FDynamicRHI* NullCreateRHI();

#if _WINDOWS
extern FDynamicRHI* D3D9CreateRHI();
#endif

// Globals.
FDynamicRHI* GDynamicRHI = NULL;

// PORT3240: retail FBoundShaderStateRHIRef is 16 bytes with the shader platform at +12 (RHICreateBoundShaderState 0x110D140C).
static_assert( sizeof(FBoundShaderStateRHIRef) == 16, "PORT3240: retail bound shader state reference is 16 bytes (0x110D1360)" );

TDynamicRHIResourceReference<RRT_BoundShaderState>::TDynamicRHIResourceReference(ReferenceType InReference):
	Reference(InReference),
	Platform(GRHIShaderPlatform)
{
	Unused[0] = Unused[1] = 0;
	if(Reference)
	{
		GDynamicRHI->AddResourceRef(Reference);
	}
}

TDynamicRHIResourceReference<RRT_BoundShaderState>& TDynamicRHIResourceReference<RRT_BoundShaderState>::operator=(ReferenceType InReference)
{
	SetReference(InReference);
	if(InReference)
	{
		Platform = GRHIShaderPlatform;
	}
	return *this;
}

void RHIInit()
{
	// PORT3240: the retail exe has only the D3D9 RHI: no D3D10 RHI (no D3D10/DXGI imports) and no -nullrhi switch (no such string).
	if(!GDynamicRHI)
	{
#if _WINDOWS
		GDynamicRHI = D3D9CreateRHI();
#else
		GDynamicRHI = NullCreateRHI();
#endif
		check(GDynamicRHI);
	}
}

void RHIExit()
{
	// Destruct the dynamic RHI.
	delete GDynamicRHI;
	GDynamicRHI = NULL;
}

#endif
