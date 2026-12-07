/**
*
* Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
*/

#include "GameFramework.h"
#include "EngineParticleClasses.h"
#include "EngineDecalClasses.h"

FVector AGameBreakableActor::GetOffsetToWorld(FVector Offset)
{
	FVector WorldOffset;
	FMatrix LTW  = LocalToWorld();
	WorldOffset  = LTW.GetAxis(0) * Offset.X;
	WorldOffset += LTW.GetAxis(1) * Offset.Y;
	WorldOffset += LTW.GetAxis(2) * Offset.Z;
	return WorldOffset; 
}

void  AGameBreakableActor::SetParticlesLighting(class AEmitter* Emit)
{
	Emit->ParticleSystemComponent->bAcceptsLights        = bParticlesAcceptLights;
	Emit->ParticleSystemComponent->bAcceptsDynamicLights = bParticlesAcceptDynamicLights;
	ParticleLightingChannels.bInitialized                = TRUE;
	Emit->ParticleSystemComponent->LightingChannels      = ParticleLightingChannels;
}

// PORT3240: RemoveDecals is gone from the 3240 script; the exe's GameBreakableActor.cpp only registers the class.

IMPLEMENT_CLASS(AGameBreakableActor);
