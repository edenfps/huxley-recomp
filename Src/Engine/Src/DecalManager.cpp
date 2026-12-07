/*=============================================================================
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "EngineDecalClasses.h"

// PORT3240: in 3240 the decal manager is a pure script actor (ADecalManager: pooling, ActiveDecals, SpawnDecal);
// the 2007 UDecalManager/UDecalLifetime* C++ policy classes are gone (exe decalmanager.cpp holds only the class registration).
IMPLEMENT_CLASS(ADecalManager);

/** @return whether dynamic decals are enabled. Exe: exec thunk 0x10A55270 -> 0x10E6E7D0 returns the dynamic-decal flag of GSystemSettings (0x123DA2C4). */
UBOOL ADecalManager::AreDynamicDecalsEnabled()
{
	return GSystemSettings.bAllowDynamicDecals;
}

/**
 * ADecalManager::TickSpecial (3240 0x10E6EAA0)
 * Runs the lifetime of the pooled decals: entries whose decal is gone are dropped; a decal without receivers, or whose lifetime
 * ran out, is reported to script (DecalFinished) and dropped.
 */
void ADecalManager::TickSpecial( FLOAT DeltaSeconds )
{
	Super::TickSpecial( DeltaSeconds );

	for( INT DecalIndex = 0; DecalIndex < ActiveDecals.Num(); DecalIndex++ )
	{
		UDecalComponent* Decal = ActiveDecals(DecalIndex).Decal;
		if( Decal && !Decal->IsPendingKill() )
		{
			if( Decal->DecalReceivers.Num() != 0 )
			{
				ActiveDecals(DecalIndex).LifetimeRemaining -= DeltaSeconds;
				if( ActiveDecals(DecalIndex).LifetimeRemaining > 0.f )
				{
					continue;
				}
			}
			eventDecalFinished( Decal );
		}
		ActiveDecals.Remove( DecalIndex--, 1 );
	}
}
