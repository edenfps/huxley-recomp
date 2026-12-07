/*=============================================================================
	Port3240_physics2.cpp: 3240-only physics overrides (retail vtable diff).
	Written from the 3240 executable (HuxleyMMOGame.exe 2010-06-21), not part of the 2007 reference.
	Each function carries the exe address it was ported from.
=============================================================================*/

#include "EnginePrivate.h"
#include "EnginePhysicsClasses.h"

/**
 * APawn::setPhysics (3240 0x10BC7A90, vtable slot 121)
 * Switching to PHYS_Walking from another mode forces a floor check on the next walk move.
 */
void APawn::setPhysics(BYTE NewPhysics, AActor *NewFloor, FVector NewFloorV)
{
	if( Physics != PHYS_Walking && NewPhysics == PHYS_Walking )
	{
		bForceFloorCheck = TRUE;
	}
	AActor::setPhysics(NewPhysics, NewFloor, NewFloorV);
}

/**
 * AProjectile::physProjectile (3240 0x10BCE7F0, vtable slot 123)
 * Runs the AActor projectile move, then (bRotationFollowsVelocity) turns the projectile to face its velocity.
 * Retail has no AProjectile::TickSpecial: this replaces the 2007 TickSpecial rotation update.
 */
void AProjectile::physProjectile(FLOAT DeltaTime, INT Iterations)
{
	AActor::physProjectile(DeltaTime, Iterations);
	if( bRotationFollowsVelocity )
	{
		Rotation = Velocity.Rotation();
	}
}

/*-----------------------------------------------------------------------------
	ARB_ForceFieldExcludeVolume (3240): global registry of exclude volumes
-----------------------------------------------------------------------------*/

INT AddConvexVolumes(UBrushComponent* BrushComp, TArray<FConvexVolume>& ConvexVolumes, UBOOL bConvertToWorldSpace);	// UnPhysActor.cpp

/** Parallel arrays (retail 0x123DC070 / 0x123DC07C / 0x123DC088): one entry per registered convex exclude volume. */
TArray<FConvexVolume>	GRBConvexExcludeVolumes;
TArray<FBox>			GRBConvexExcludeBounds;
TArray<INT>				GRBConvexExcludeChannels;

/** One registered exclude volume actor and its [Start, Start+Count) range in the arrays above (retail 0x123DC064). */
struct FRBExcludeVolumeRange
{
	ARB_ForceFieldExcludeVolume*	Actor;
	INT								Start;
	INT								Count;
};
static TArray<FRBExcludeVolumeRange> GRBExcludeVolumeRanges;

/**
 * ARB_ForceFieldExcludeVolume::InitRBPhys (3240 0x10BEB960, vtable slot 143)
 * After the normal actor rigid-body setup, appends the world-space convex volumes of the actor's brush components (with their
 * bounds and ForceFieldChannel) to the global exclude lists and remembers the range.
 */
void ARB_ForceFieldExcludeVolume::InitRBPhys()
{
	Super::InitRBPhys();

	const INT StartIndex = GRBConvexExcludeVolumes.Num();
	for( UINT ComponentIndex = 0; ComponentIndex < (UINT)Components.Num(); ComponentIndex++ )
	{
		UActorComponent* ActorComp = Components(ComponentIndex);
		if( ActorComp )
		{
			UBrushComponent* BrushComp = CastChecked<UBrushComponent>(ActorComp);
			const INT BeforeCount = GRBConvexExcludeVolumes.Num();
			AddConvexVolumes( BrushComp, GRBConvexExcludeVolumes, TRUE );
			const INT VolumeCount = GRBConvexExcludeVolumes.Num() - BeforeCount;
			for( INT i = 0; i < VolumeCount; i++ )
			{
				GRBConvexExcludeBounds.AddItem( BrushComp->Bounds.GetBox() );
				GRBConvexExcludeChannels.AddItem( ForceFieldChannel );
			}
		}
	}

	if( GRBConvexExcludeVolumes.Num() != StartIndex )
	{
		FRBExcludeVolumeRange& Range = GRBExcludeVolumeRanges( GRBExcludeVolumeRanges.AddZeroed() );
		Range.Actor = this;
		Range.Start = StartIndex;
		Range.Count = GRBConvexExcludeVolumes.Num() - StartIndex;
	}
}

/**
 * ARB_ForceFieldExcludeVolume::TermRBPhys (3240 0x10BE7B60, vtable slot 144)
 * Removes this actor's range from the global exclude lists and shifts the ranges registered after it.
 */
void ARB_ForceFieldExcludeVolume::TermRBPhys(FRBPhysScene* Scene)
{
	Super::TermRBPhys(Scene);

	for( UINT ComponentIndex = 0; ComponentIndex < (UINT)Components.Num(); ComponentIndex++ )
	{
		if( Components(ComponentIndex) )
		{
			INT FoundIndex = INDEX_NONE;
			INT RemovedCount = 0;
			for( INT RangeIndex = 0; RangeIndex < GRBExcludeVolumeRanges.Num(); RangeIndex++ )
			{
				if( FoundIndex == INDEX_NONE )
				{
					FRBExcludeVolumeRange& Range = GRBExcludeVolumeRanges(RangeIndex);
					if( Range.Actor == this )
					{
						GRBConvexExcludeBounds.Remove( Range.Start, Range.Count );
						GRBConvexExcludeChannels.Remove( Range.Start, Range.Count );
						GRBConvexExcludeVolumes.Remove( Range.Start, Range.Count );
						RemovedCount = Range.Count;
						FoundIndex = RangeIndex;
					}
				}
				else
				{
					GRBExcludeVolumeRanges(RangeIndex).Start -= RemovedCount;
				}
			}
			if( FoundIndex != INDEX_NONE )
			{
				GRBExcludeVolumeRanges.Remove( FoundIndex, 1 );
			}
		}
	}
}

/**
 * ARB_LineImpulseActor::EditorApplyScale (3240 0x10BE2270, vtable slot 90)
 * Scaling the actor in the editor grows / shrinks ImpulseRange (50 units per unit of scale delta, never below 0).
 */
void ARB_LineImpulseActor::EditorApplyScale(const FVector& DeltaScale, const FMatrix& ScaleMatrix, const FVector* PivotLocation, UBOOL bAltDown, UBOOL bShiftDown, UBOOL bCtrlDown)
{
	const FVector ModifiedScale = DeltaScale * 50.0f;
	const FLOAT Multiplier = ( DeltaScale.X > 0.0f || DeltaScale.Y > 0.0f || DeltaScale.Z > 0.0f ) ? 1.0f : -1.0f;
	ImpulseRange += Multiplier * ModifiedScale.Size();
	ImpulseRange = Max( 0.0f, ImpulseRange );
	PostEditChange( NULL );
}
