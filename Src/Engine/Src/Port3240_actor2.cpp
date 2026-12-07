/*=============================================================================
	Port3240_actor2.cpp: 3240-only Actor / Pawn / Sequence / Physics member bodies.
	Written from the 3240 executable (HuxleyMMOGame.exe 2010-06-21), not part of the 2007 reference.
	Each function carries the exe address it was ported from.
=============================================================================*/

#include "EnginePrivate.h"
#include "EnginePhysicsClasses.h"
#include "EngineSequenceClasses.h"
#include "EngineAnimClasses.h"

#if WITH_NOVODEX
	#include "UnNovodexSupport.h"
#endif

/**
 * AActor::MovingWhichWay (3240 0x10B10BE0, vtable slot 71)
 * Projects Velocity onto the rows of LocalToWorld and returns the dominant direction (forward/left/up pairs),
 * Amount receives the signed speed along that axis.
 */
BYTE AActor::MovingWhichWay( FLOAT& Amount )
{
	const FMatrix M = LocalToWorld();
	const FLOAT VX = Velocity.X;
	const FLOAT VY = Velocity.Y;
	const FLOAT VZ = Velocity.Z;

	const FLOAT Fwd   = M.M[0][1] * VY + M.M[0][2] * VZ + VX * M.M[0][0];
	const FLOAT Side  = M.M[1][0] * VX + M.M[1][1] * VY + M.M[1][2] * VZ;
	const FLOAT Up    = M.M[2][0] * VX + M.M[2][1] * VY + M.M[2][2] * VZ;

	const FLOAT AbsFwd  = Abs(Fwd);
	const FLOAT AbsSide = Abs(Side);

	BYTE Result;
	if( AbsFwd < AbsSide )
	{
		Result = (Side > 0.f) ? MD_Left : MD_Right;
		Amount = Side;
	}
	else
	{
		Result = (Fwd > 0.f) ? MD_Forward : MD_Backward;
		Amount = Fwd;
	}

	const FLOAT AbsUp = Abs(Up);
	if( AbsUp > AbsFwd && AbsUp > AbsSide )
	{
		Result = (Up > 0.f) ? MD_Up : MD_Down;
		Amount = Up;
	}
	return Result;
}

/**
 * AActor::execPointCheckComponent (3240 0x10BB6F00, noexport native)
 * Point check against a single primitive component; TRUE if it hits.
 */
void AActor::execPointCheckComponent( FFrame& Stack, RESULT_DECL )
{
	P_GET_OBJECT(UPrimitiveComponent,InComponent);
	P_GET_VECTOR(PointLocation);
	P_GET_VECTOR(PointExtent);
	P_FINISH;

	FCheckResult Hit(1.f);
	UBOOL bMiss = TRUE;
	if( InComponent && InComponent->IsAttached() )
	{
		bMiss = InComponent->PointCheck( Hit, PointLocation, PointExtent, 0 );
	}
	*(UBOOL*)Result = (bMiss == 0);
}

/** APawn::ForceProcessFootToFloor (3240 vtable slot 209 = 0x10B69E30): empty in the exe (a nullsub). */
void APawn::ForceProcessFootToFloor()
{
}

/**
 * APawn::GetBoundingCylinder (3240 0x10B71220)
 * Only the archetype / class default object (or anything inside one) reports the CylinderComponent size, everything
 * else (and pawns whose CylinderComponent is the CollisionComponent) falls back to AActor::GetBoundingCylinder.
 */
void APawn::GetBoundingCylinder( FLOAT& CollisionRadius, FLOAT& CollisionHeight ) const
{
	UCylinderComponent* Cylinder = CylinderComponent;
	if( (UObject*)Cylinder == (UObject*)CollisionComponent )
	{
		AActor::GetBoundingCylinder( CollisionRadius, CollisionHeight );
		return;
	}

	for( const UObject* Obj = this; ; Obj = Obj->GetOuter() )
	{
		if( Obj->HasAnyFlags( RF_ClassDefaultObject | RF_ArchetypeObject ) )
		{
			break;
		}
		if( Obj->GetOuter() == NULL )
		{
			AActor::GetBoundingCylinder( CollisionRadius, CollisionHeight );
			return;
		}
	}

	if( Cylinder == NULL )
	{
		AActor::GetBoundingCylinder( CollisionRadius, CollisionHeight );
		return;
	}

	CollisionRadius = Cylinder->CollisionRadius;
	CollisionHeight = Cylinder->CollisionHeight;
}

/** ANavigationPoint::GetBoundingCylinder (3240 0x10BEBD90): the CylinderComponent size when there is one. */
void ANavigationPoint::GetBoundingCylinder( FLOAT& CollisionRadius, FLOAT& CollisionHeight ) const
{
	if( CylinderComponent == NULL )
	{
		AActor::GetBoundingCylinder( CollisionRadius, CollisionHeight );
		return;
	}
	CollisionRadius = CylinderComponent->CollisionRadius;
	CollisionHeight = CylinderComponent->CollisionHeight;
}

/** APlayerController::SetControllerTiltDesiredIfAvailable (3240 vtable slot 245 = 0x10BD7CA0): empty in the exe (a nullsub). */
void APlayerController::SetControllerTiltDesiredIfAvailable( UBOOL bActive )
{
}

/** ASkeletalMeshActor::ForceSequencePlay (3240 0x10E4C000): hands the forced AnimNodeSequence to the mesh as its animation tree. */
void ASkeletalMeshActor::ForceSequencePlay()
{
	SkeletalMeshComponent->Animations = ForceAnimationSeq;
}

/**
 * USequenceEvent::ForceActivateEvent (3240 0x10B7F2E0): activates the event right now, bypassing CheckActivate.
 * (vtable slot 100 = ActivateEvent(Originator, Instigator, NULL, FALSE, FALSE))
 */
void USequenceEvent::ForceActivateEvent( AActor* InOriginator, AActor* InInstigator )
{
	ActivateEvent( InOriginator, InInstigator, NULL, FALSE, FALSE );
}

/**
 * USequenceEvent::Restore (script exec thunk 0x10A7CF20 -> vtable slot 99 = 0x10B97080).
 * The slot 99 virtual is Webzen's (godbrush) and is missing from the generated vtable here, so the body is inlined:
 * slot 83 (USequenceObject::CleanUp, empty in the exe), RegisterEvent (slot 98), then the script event RestoreEvent.
 */
void USequenceEvent::Restore()
{
	RestoreEventImpl();
}

/** USequenceEvent vtable slot 99 (0x10B97080). */
void USequenceEvent::RestoreEventImpl()
{
	CleanUp();
	RegisterEvent();
	eventRestoreEvent();
}

/**
 * USeqEvent_Used::CheckActivateEx (3240 0x10B7F5B0): the activation test of CheckActivate without activating.
 */
UBOOL USeqEvent_Used::CheckActivateEx( AActor* InOriginator, AActor* InInstigator )
{
	if( GWorld->HasBegunPlay() && !IsPendingKill() && (ParentSequence == NULL || ParentSequence->IsEnabled()) )
	{
		if( (InOriginator->Location - InInstigator->Location).Size() <= InteractDistance &&
			InOriginator != NULL &&
			(!bPlayerOnly || (InInstigator && InInstigator->IsPlayerOwned())) &&
			(MaxTriggerCount == 0 || TriggerCount < MaxTriggerCount) &&
			(ReTriggerDelay == 0.f || TriggerCount == 0 || (GWorld->GetTimeSeconds() - ActivationTime) > ReTriggerDelay) )
		{
			return TRUE;
		}
	}
	return FALSE;
}

/**
 * ATrigger::SetEnableInterAct (3240 0x10B108A0 via exec 0x10A6CC30).
 * Changing the flag marks the actor net dirty and reattaches the components.
 */
void ATrigger::SetEnableInterAct( UBOOL bNewEnableSeqEvent )
{
	if( (UBOOL)bEnableInteract != bNewEnableSeqEvent )
	{
		bNetDirty = TRUE;
		bEnableInteract = bNewEnableSeqEvent;
		MarkComponentsAsDirty( FALSE );
	}
}

/**
 * UPhysicsAssetInstance::SetNamedBodiesOnlyCollideWithPawns (3240 0x10C62F70 via exec 0x10A88DC0).
 * In the exe the body loop is gone (URB_BodyInstance::SetOnlyCollideWithPawns is empty), only the sanity log remains.
 */
void UPhysicsAssetInstance::SetNamedBodiesOnlyCollideWithPawns( UBOOL bNewOnlyPawns, const TArray<FName>& BoneNames, USkeletalMeshComponent* SkelMesh, UBOOL bSetOtherBodiesToComplement )
{
	if( !SkelMesh || !SkelMesh->PhysicsAsset || !SkelMesh->PhysicsAssetInstance )
	{
		debugf( TEXT("UPhysicsAssetInstance::SetNamedBodiesOnlyCollideWithPawns No SkeletalMesh or PhysicsAssetInstance for %s"), SkelMesh ? *SkelMesh->GetName() : TEXT("None") );
	}
}

/**
 * URB_BodyInstance::EnableCollisionResponse (3240 0x10C5F6D0).
 * Toggles NX_AF_DISABLE_RESPONSE (2) on the PhysX actor and remembers the setting in bEnableCollisionResponse.
 */
void URB_BodyInstance::EnableCollisionResponse( UBOOL bEnableResponse )
{
#if WITH_NOVODEX
	NxActor* nActor = (NxActor*)BodyData;
	if( nActor )
	{
		const UBOOL bResponseDisabled = nActor->readActorFlag( NX_AF_DISABLE_RESPONSE );
		if( bEnableResponse )
		{
			if( bResponseDisabled )
			{
				nActor->clearActorFlag( NX_AF_DISABLE_RESPONSE );
			}
		}
		else if( !bResponseDisabled )
		{
			nActor->raiseActorFlag( NX_AF_DISABLE_RESPONSE );
		}
	}
#endif
	bEnableCollisionResponse = bEnableResponse;
}

/** URB_BodyInstance::SetOnlyCollideWithPawns (3240 0x10A7C036 target = nullsub_392): empty in the exe. */
void URB_BodyInstance::SetOnlyCollideWithPawns( UBOOL bNewOnlyPawns )
{
}
