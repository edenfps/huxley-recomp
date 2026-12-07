// HuxleyGap_24.cpp - unattributed functions idx 1949-2031 of decomp/huxleygap.tags.tsv (0x1126E7B0 .. 0x1127DE00,
// huxleygap.c lines 43624-52986; slices 24, 25, 26 and 27 of huxleygap.slices.tsv).
//
// What is in here:
//   * the Huxley particle classes (UHuxleyParticleSystemComponent FOV scaling, UHuxleyParticleModuleLocalSpaceAcceleration);
//   * a huge block (idx 1976-2012, 0x11273xxx-0x11279Bxx) that is engine code, not Huxley code: the memory profiler / FPS chart
//     commandlet from the engine's ChartCreation.cpp (UMemoryProfilerCommandlet, DumpFPSChartToHTML/CSV, DumpVideoMemoryChart...,
//     DumpSystemMemoryChart...). It is only listed in HuxleyGap_24.NOTES.md;
//   * 14 hand-written native replication lists, the GetOptimizedRepList overrides (vtable slot 82, +328) of the Huxley actor
//     classes, written with the engine's DOREP / DOREPARRAY macros (UnNet.h) exactly as the exe expands them; plus two small
//     IsNetRelevantFor-style virtuals and CacheNetObject.
//
// Everything that needs a declaration the generated headers do not have yet (HuxleyGap_24.decls) is inside
// RECOMP_PENDING_DECLS.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	UHuxleyParticleSystemComponent   (original source file: huxleyparticle code, no assert -> file unknown)
-----------------------------------------------------------------------------*/

// 0x112726C0   (free function; the exe passes &EmitterInstances = component this+460)
// Marks every FParticleMeshEmitterInstance (type check by walking the FParticleEmitterInstanceType::Super chain against
// "FParticleMeshEmitterInstance", name string at 0x11ED30B8) with a 1 in a dword of the instance.
// 3240 layout: the flag is the dword at instance +244 (0xF4); the 490 reference FParticleMeshEmitterInstance has no member there,
// the name is unknown (the first member of the mesh instance beyond the base is MeshTypeData in the reference). 64BIT: raw offset.
static void HuxMarkMeshEmitterInstances(TArray<FParticleEmitterInstance*>& EmitterInstances)
{
	for (INT Index = 0; Index < EmitterInstances.Num(); Index++)
	{
		FParticleEmitterInstance* Instance = EmitterInstances(Index);
		if (Instance)
		{
			FParticleEmitterInstanceType* Type = Instance->Type();		// vtable slot 1
			if (Type)
			{
				while (Type != &FParticleMeshEmitterInstance::StaticType)
				{
					Type = Type->Super;
					if (!Type)
					{
						goto NextInstance;
					}
				}
				*(INT*)((BYTE*)Instance + 244) = 1;
			}
		}
NextInstance:;
	}
}

// 0x11272B30   native body of execSetFOV (called directly by the thunk 0x11157660, not through the vtable)
// Stores the FOV and, when it is not 0, flags the mesh emitter instances that already exist.
void UHuxleyParticleSystemComponent::SetFOV(FLOAT NewFOV)
{
	FOV = NewFOV;
	if (NewFOV != 0.0f)
	{
		HuxMarkMeshEmitterInstances(EmitterInstances);
	}
}

#if RECOMP_PENDING_DECLS

// 0x11272710  vtable +444 (retail slot 111 = UPrimitiveComponent::SetTransformedToWorld, ours 110; Super = 0x10C72500, called directly.
//   vtable diff 2026-11-24: this was declared as UpdateTransform, which overrode ActorComponent slot 72 instead)
// First-person FOV correction for particle effects. When FOV is 0 it is the plain parent call. Otherwise: restore the saved
// Scale3D, run the parent (which rebuilds LocalToWorld and Scale3D), save Scale3D again, then re-project the whole transform from
// the component's own FOV to the owning player's FOV:
//   LocalToWorld = LocalToWorld * View * Persp(this FOV) * Inverse(Persp(player FOV)) * Inverse(View)
// and rebuild Scale3D from the lengths of the three matrix rows. EXE QUIRK: the topmost Owner of the owning actor must be a
// PlayerController or nothing at all is changed after the parent call.
void UHuxleyParticleSystemComponent::SetTransformedToWorld()
{
	if (FOV == 0.0f)
	{
		UPrimitiveComponent::SetTransformedToWorld();		// 0x10C72500
		return;
	}

	if (bHasSavedScale3D)
	{
		Scale3D = SavedScale3D;
	}
	UPrimitiveComponent::SetTransformedToWorld();		// 0x10C72500
	SavedScale3D = Scale3D;
	bHasSavedScale3D = 1;

	AActor* TopOwner = Owner;
	if (TopOwner)
	{
		for (AActor* Next = TopOwner->Owner; Next; Next = Next->Owner)
		{
			TopOwner = Next;
		}
		APlayerController* PC = Cast<APlayerController>(TopOwner);		// 0x10AC12C0
		if (PC)
		{
			FVector ViewLocation(0.0f, 0.0f, 0.0f);
			FRotator ViewRotation(0, 0, 0);
#if RECOMP_ENGINE_3240
			PC->eventGetPlayerViewPoint(ViewLocation, ViewRotation);		// exe 0x10AF0170 (direct call; this tree only has the event)
#else
			PC->eventGetPlayerViewPoint(ViewLocation, ViewRotation);
#endif
			FMatrix ViewMatrix = FTranslationMatrix(-ViewLocation) * FInverseRotationMatrix(ViewRotation)
				* FMatrix(FPlane(0, 0, 1, 0), FPlane(1, 0, 0, 0), FPlane(0, 1, 0, 0), FPlane(0, 0, 0, 1));

			// 0x10B36C60 = PC->GetFOVAngle(), direct native call. The constants are (double)(float)PI and 360.0: the half angle is
			// computed in double precision and rounded to float once.
#if RECOMP_ENGINE_3240
			FLOAT PlayerFOV = PC->eventGetFOVAngle();		// exe 0x10B36C60 (direct call; this tree only has the event)
#else
			FLOAT PlayerFOV = PC->eventGetFOVAngle();
#endif
			if (Port3240_IsLunarite())
			{
				// LUNARITE: correctness follow-up of the Field of View slider, NOT in the live patch: the scene is drawn with the
				// slider-scaled FOV (CalcSceneView), so the effect must be re-projected to that FOV too, or a weapon-FOV effect (muzzle
				// flash) drifts off the gun whenever the slider is not 80 (the live client has that drift). The Hor+ widening needs no
				// counterpart here: it multiplies the scene and the weapon projection alike and cancels out of this 1:1 re-projection.
				PlayerFOV = Port3240_LunariteScaleFOV(PlayerFOV);
			}
			const FLOAT PlayerHalfFOV = (FLOAT)((DOUBLE)PlayerFOV * 3.141592741012573 / 360.0);
			FPerspectiveMatrix PlayerPerspective(PlayerHalfFOV, 1.0f, 1.0f, NEAR_CLIPPING_PLANE);		// 0x10B36730
			const FLOAT ComponentHalfFOV = (FLOAT)((DOUBLE)FOV * 3.141592741012573 / 360.0);
			FPerspectiveMatrix ComponentPerspective(ComponentHalfFOV, 1.0f, 1.0f, NEAR_CLIPPING_PLANE);

			const FMatrix InverseView = ViewMatrix.Inverse();		// 0x10957040
			const FMatrix InversePlayerPerspective = PlayerPerspective.Inverse();
			LocalToWorld = LocalToWorld * ViewMatrix * ComponentPerspective * InversePlayerPerspective * InverseView;		// 0x10956CE0 x4
			LocalToWorldDeterminant = LocalToWorld.Determinant();		// 0x10B49D50

			FVector NewScale;
			for (INT Row = 0; Row < 3; Row++)
			{
				const FLOAT X = LocalToWorld.M[Row][0];
				const FLOAT Y = LocalToWorld.M[Row][1];
				const FLOAT Z = LocalToWorld.M[Row][2];
				NewScale[Row] = appSqrt(Z * Z + Y * Y + X * X);
			}
			Scale3D = NewScale;
		}
	}
}

// 0x11272B00  vtable +580 (slot 145; the last new virtual of UParticleSystemComponent in 3240, Super = 0x10D80940)
// NAME IS A GUESS (InitParticles): the parent builds the emitter instances, afterwards the Huxley override flags the mesh emitters
// when an FOV is set, the same helper that SetFOV runs on the already existing instances.
void UHuxleyParticleSystemComponent::InitParticles()
{
	UParticleSystemComponent::InitParticles();		// 0x10D80940
	if (FOV != 0.0f)
	{
		HuxMarkMeshEmitterInstances(EmitterInstances);
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyParticleModuleLocalSpaceAcceleration
-----------------------------------------------------------------------------*/

// 0x11272F30  vtable +280 (slot 70, UParticleModule::Update; base UParticleModuleAcceleration::Update only adds the payload vector)
// Same loop as UParticleModuleAcceleration::Update (reverse walk over the active particles, frozen particles skipped), but the
// per-particle acceleration payload is first multiplied component-wise by the normalised ActorStore location of the owning
// UHuxleyParticleSystemComponent ("local space").
// EXE QUIRK: the multiplication is written back into the payload, so it compounds every update (payload *= dir each frame).
// Particle offsets in 3240: Flags +92, BaseVelocity +32, Velocity +48 (the 490 reference layout differs).
void UHuxleyParticleModuleLocalSpaceAcceleration::Update(FParticleEmitterInstance* Owner, INT Offset, FLOAT DeltaTime)
{
	BEGIN_UPDATE_LOOP;
		PARTICLE_ELEMENT(FVector, UsedAcceleration);
		UHuxleyParticleSystemComponent* HuxleyComponent = Cast<UHuxleyParticleSystemComponent>(Owner->Component);		// 0x11272ED0
		if (HuxleyComponent)
		{
			AActor* ActorStore = HuxleyComponent->eventGetActorStore();		// 0x112723A0
			if (ActorStore)
			{
				const FVector Direction = ActorStore->Location.SafeNormal();		// SMALL_NUMBER = 1e-8, Newton-refined invsqrt
				UsedAcceleration.X *= Direction.X;
				UsedAcceleration.Y *= Direction.Y;
				UsedAcceleration.Z *= Direction.Z;
			}
		}
		Particle.Velocity += UsedAcceleration * DeltaTime;
		Particle.BaseVelocity += UsedAcceleration * DeltaTime;
	END_UPDATE_LOOP;
}

#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	Native replication.
	NEQ() overload the exe has for the TakeHit struct (0x1127A650); the other NEQ instances that appear in this slice
	(0x1127A600 FLinearColor, 0x1127A940 FString, the UObject* one) are the engine's own static inlines from UnNet.h.
-----------------------------------------------------------------------------*/

// 0x1127A650   static, cdecl, args (this's struct, Recent's struct)
static inline UBOOL NEQ(FTakeHitInfo& A, FTakeHitInfo& B, UPackageMap* Map, UActorChannel* Channel)
{
	return A.Damage != B.Damage
		|| A.HitLocation.X != B.HitLocation.X
		|| A.HitLocation.Y != B.HitLocation.Y
		|| A.HitLocation.Z != B.HitLocation.Z
		|| A.Momentum != B.Momentum					// 0x10AEEF30 (FVector operator!=)
		|| A.DamageType != B.DamageType
		|| A.HitBone != B.HitBone					// 0x1093A030 (FName operator!=)
		|| A.MaterialType != B.MaterialType;
}

// 0x1127A490  vtable +792 (slot 198, new native CacheNetObject, declared by the generated header; inherited by every
// AHuxleyBattlePlayerReplicationInfo subclass: Quest / RadarDom / CTF / Pickup / Macbeth ...). huxleygame.cpp
// Remembers up to 5 distinct objects (RepCachedObjects[5], +0x580; CachedObjectCount +0x57C) to be sent to the clients and marks the
// actor dirty. The count is compared UNSIGNED (a count of -1 never gets here) and a 6th object is silently dropped.
void AHuxleyBattlePlayerReplicationInfo::CacheNetObject(UObject* Resource)
{
	if (Resource)
	{
		const INT Count = CachedObjectCount;
		if ((UINT)Count < 5)
		{
			for (INT Index = 0; Index < Count; Index++)
			{
				if (RepCachedObjects[Index] == Resource)
				{
					return;
				}
			}
			RepCachedObjects[Count] = Resource;
			CachedObjectCount++;
			bNetDirty = 1;
		}
	}
}

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	AHuxleyPawn   (huxleypawn.cpp)
-----------------------------------------------------------------------------*/

// 0x1127ACC0  vtable +328 (slot 82, AActor::GetOptimizedRepList override; Super = 0x10B28590)
// bNetDirty group, then the initial-only group (ArmorColor, MsgBlendChild), then the owner-only BloodSplatter decal.
// The Huxley DOREP is the engine's: each case is `if (NEQ(v, Recent->v)) *Ptr++ = RepIndex of v` with the static property lookup.
INT* AHuxleyPawn::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (bNetDirty)
	{
		DOREP(HuxleyPawn, InnateShield);
		DOREP(HuxleyPawn, InnateShieldMax);
		DOREP(HuxleyPawn, bFeigningDeath);
		DOREP(HuxleyPawn, CurrentWeaponAttachmentClass);
		DOREP(HuxleyPawn, OverlayColor);
		DOREP(HuxleyPawn, bDrawHDamageOverlay);
		DOREP(HuxleyPawn, bDrawRageOverlay);
		DOREP(HuxleyPawn, bCloaking);
		DOREP(HuxleyPawn, ClientOverlayDuration);
		DOREP(HuxleyPawn, HeadScale);
		DOREP(HuxleyPawn, PawnAmbientSoundCue);
		DOREP(HuxleyPawn, WeaponAmbientSoundCue);
		DOREP(HuxleyPawn, ReplicatedSkinMaterial);
		DOREP(HuxleyPawn, WeaponOverlayFlags);
		DOREP(HuxleyPawn, bLadderDownAniPlaying);
		DOREP(HuxleyPawn, nSpecailAnimStart);
		DOREP(HuxleyPawn, ForceAnimationSeq);
		DOREP(HuxleyPawn, nWeaponEquipStat);
		DOREP(HuxleyPawn, BigTeleportCount);
		DOREP(HuxleyPawn, bIsInvisible);
		if (bNetOwner)
		{
			DOREP(HuxleyPawn, bRegenShield);
			DOREP(HuxleyPawn, bWaitRegenShield);
			DOREP(HuxleyPawn, InnateRegenTime);
			DOREP(HuxleyPawn, FireRateMultiplier);
		}
		if (LastTakeHitTimeout > WorldInfo->TimeSeconds)
		{
			DOREP(HuxleyPawn, LastTakeHitInfo);
		}
	}
	if (bNetDirty || bNetInitial)
	{
		DOREP(HuxleyPawn, ArmorColor);
		DOREP(HuxleyPawn, MsgBlendChild);
	}
	if (bNetOwner && bNetInitial)
	{
		DOREP(HuxleyPawn, bBloodSplatterDecal);
	}
	return Ptr;
}

/*-----------------------------------------------------------------------------
	AHuxleyCharacter   (huxleypawn.cpp)
-----------------------------------------------------------------------------*/

// 0x1127B9C0  vtable +328 (slot 82; Super = AHuxleyPawn::GetOptimizedRepList 0x1127ACC0, direct)
INT* AHuxleyCharacter::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = AHuxleyPawn::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (Role == ROLE_Authority)
	{
		if (!bNetOwner)
		{
			DOREP(HuxleyCharacter, Aim_X_forRep);
			DOREP(HuxleyCharacter, Aim_Y_forRep);
			DOREP(HuxleyCharacter, nLastDamage);
			DOREP(HuxleyCharacter, vLastDamageDir);
		}
		if (bNetInitial || bNetDirty)
		{
			DOREP(HuxleyCharacter, RepSocialAnimSwitch);
			DOREP(HuxleyCharacter, bEnableFootPlacement);
		}
	}
	return Ptr;
}

/*-----------------------------------------------------------------------------
	AHuxleyMultiCharacter   (huxleypawn.cpp)   also inherited by the Enemy/Hybrid/MMO/City characters
-----------------------------------------------------------------------------*/

// 0x1127D080  vtable +328 (slot 82; Super = AHuxleyCharacter::GetOptimizedRepList 0x1127B9C0, direct)
// EXE QUIRK: the whole list is guarded by `StaticClass()->ClassFlags & CLASS_NativeReplication` of AHuxleyMultiCharacter itself
// (0x11233D80, class var 0x123F1328), not of the object's class: subclasses without the flag still run it.
INT* AHuxleyMultiCharacter::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = AHuxleyCharacter::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if ((AHuxleyMultiCharacter::StaticClass()->ClassFlags & CLASS_NativeReplication) && Role == ROLE_Authority && bNetDirty)
	{
		// the exe unrolls this loop four vectors at a time; same result as DOREPARRAY
		DOREPARRAY(HuxleyMultiCharacter, ShotGunFlashLocation);
		DOREP(HuxleyMultiCharacter, bSquadBuff);
		DOREP(HuxleyMultiCharacter, bIsTackling);
		DOREP(HuxleyMultiCharacter, CurrentWeaponIndex);
		DOREP(HuxleyMultiCharacter, CurrentWeaponData);
		DOREP(HuxleyMultiCharacter, PawnShieldLightColor);
		DOREP(HuxleyMultiCharacter, bDoNotUseShieldLight);
		DOREP(HuxleyMultiCharacter, bCreateRAD);
		DOREP(HuxleyMultiCharacter, vRADLoc);
		DOREP(HuxleyMultiCharacter, bEnableInteract);
		DOREP(HuxleyMultiCharacter, bStigmatizedBy);
		DOREP(HuxleyMultiCharacter, VitalityAmount);
		if (bNetOwner)
		{
			DOREP(HuxleyMultiCharacter, AttributeCount);
			DOREP(HuxleyMultiCharacter, bRegenHealth);
			DOREP(HuxleyMultiCharacter, bRadarFirstToucher);
			DOREP(HuxleyMultiCharacter, RepAttributeActors);
		}
	}
	return Ptr;
}

/*-----------------------------------------------------------------------------
	AHuxleyBattleCharacter   (huxleypawn.cpp)   also AHuxleyMMOCharacter_Decoy
-----------------------------------------------------------------------------*/

// 0x1127DB90  vtable +328 (slot 82; Super = AHuxleyMultiCharacter::GetOptimizedRepList 0x1127D080, direct)
// Same quirk: guarded by AHuxleyBattleCharacter::StaticClass() (0x11234FC0, class var 0x123F1330) NativeReplication.
INT* AHuxleyBattleCharacter::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = AHuxleyMultiCharacter::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if ((AHuxleyBattleCharacter::StaticClass()->ClassFlags & CLASS_NativeReplication) && Role == ROLE_Authority && bNetDirty)
	{
		DOREP(HuxleyBattleCharacter, bAttachPickup);
		DOREP(HuxleyBattleCharacter, bAttachCorePickup);
		if (bNetOwner)
		{
			DOREP(HuxleyBattleCharacter, PickupPartsANum);
			DOREP(HuxleyBattleCharacter, PickupPartsBNum);
			DOREP(HuxleyBattleCharacter, InWaterTime);
		}
	}
	return Ptr;
}

/*-----------------------------------------------------------------------------
	AHuxleyWeapon   (huxleyweapon.cpp)
-----------------------------------------------------------------------------*/

// 0x1127BC80  vtable +328 (slot 82; Super = 0x10B2C600 = AWeapon::GetOptimizedRepList); also inherited by the multi / enemy / melee /
// rocket launcher weapons.
INT* AHuxleyWeapon::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (bNetDirty && bNetOwner)
	{
		DOREP(HuxleyWeapon, AmmoCount);
		DOREP(HuxleyWeapon, HitEnemy);
		DOREP(HuxleyWeapon, InventoryGroup);
		DOREP(HuxleyWeapon, CriticalHitEnemy);
		DOREP(HuxleyWeapon, ZoomedTargetFOV);
	}
	return Ptr;
}

/*-----------------------------------------------------------------------------
	AHuxleyVehicleWeapon   (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

// 0x1127BEB0  vtable +328 (slot 82; Super = AHuxleyWeapon::GetOptimizedRepList 0x1127BC80, direct)
INT* AHuxleyVehicleWeapon::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = AHuxleyWeapon::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (bNetOwner)
	{
		DOREP(HuxleyVehicleWeapon, SeatIndex);
		DOREP(HuxleyVehicleWeapon, MyVehicle);
		DOREP(HuxleyVehicleWeapon, YawMinLimit);
		DOREP(HuxleyVehicleWeapon, YawMaxLimit);
		DOREP(HuxleyVehicleWeapon, YawCenter);
	}
	return Ptr;
}

/*-----------------------------------------------------------------------------
	AHuxleyWeaponPawn   (huxleyvehicle.cpp)
-----------------------------------------------------------------------------*/

// 0x1127C120  vtable +328 (slot 82; Super = 0x10B29360, the AVehicleBase/AVehicle one AHuxleyVehicle also calls)
INT* AHuxleyWeaponPawn::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (bNetDirty)
	{
		DOREP(HuxleyWeaponPawn, MySeatIndex);
		DOREP(HuxleyWeaponPawn, MyVehicle);
		DOREP(HuxleyWeaponPawn, MyVehicleWeapon);
	}
	return Ptr;
}

/*-----------------------------------------------------------------------------
	AHuxleyGameObjective   (huxleygame.cpp)   also inherited by AHuxleyCTFBase
-----------------------------------------------------------------------------*/

// 0x1127C320  vtable +328 (slot 82; Super = 0x10B276B0 = AActor::GetOptimizedRepList / AObjective inherited)
INT* AHuxleyGameObjective::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (bNetDirty)
	{
		DOREP(HuxleyGameObjective, DefenderTeamIndex);
		DOREP(HuxleyGameObjective, bUnderAttack);
	}
	return Ptr;
}

/*-----------------------------------------------------------------------------
	AHuxleyPlayerReplicationInfo   (huxleygame.cpp)
-----------------------------------------------------------------------------*/

// 0x1127C440  vtable +328 (slot 82; Super = 0x10B300E0 = APlayerReplicationInfo::GetOptimizedRepList)
INT* AHuxleyPlayerReplicationInfo::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (bNetDirty)
	{
		if (bNetOwner)
		{
			DOREP(HuxleyPlayerReplicationInfo, StartObjective);
		}
		DOREP(HuxleyPlayerReplicationInfo, CustomReplicationInfo);
		DOREP(HuxleyPlayerReplicationInfo, bHolding);
		DOREP(HuxleyPlayerReplicationInfo, Squad);
	}
	return Ptr;
}

/*-----------------------------------------------------------------------------
	AHuxleyLinkedReplicationInfo   (huxleygame.cpp)
-----------------------------------------------------------------------------*/

// 0x1127C6E0  vtable +328 (slot 82; Super = 0x10B294F0 = AReplicationInfo::GetOptimizedRepList)
INT* AHuxleyLinkedReplicationInfo::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (bNetDirty)
	{
		DOREP(HuxleyLinkedReplicationInfo, NextReplicationInfo);
	}
	return Ptr;
}

/*-----------------------------------------------------------------------------
	AHuxleyVehicle   (huxleyvehicle.cpp)   also inherited by the air / multi / fighter / carrier / city vehicles
-----------------------------------------------------------------------------*/

// 0x1127C7E0  vtable +328 (slot 82; Super = 0x10B29360, the same AVehicle one AHuxleyWeaponPawn calls)
// EXE QUIRK: KillerController is guarded by `!KillerController || Map->CanSerializeObject(KillerController)` before the DOREP (so the
// "cannot serialise -> stay dirty" branch of NEQ is never taken for a non-NULL controller); CanSerializeObject is called twice.
INT* AHuxleyVehicle::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (bNetDirty)
	{
		if (!bNetOwner)
		{
			DOREP(HuxleyVehicle, WeaponRotation);
		}
		DOREP(HuxleyVehicle, bTeamLocked);
		DOREP(HuxleyVehicle, Team);
		DOREP(HuxleyVehicle, bDeadVehicle);
		DOREP(HuxleyVehicle, bPlayingSpawnEffect);
		DOREP(HuxleyVehicle, bIsDisabled);
		DOREP(HuxleyVehicle, SeatMask);
		DOREP(HuxleyVehicle, PassengerPRI);
		DOREP(HuxleyVehicle, LinkedToCount);
		DOREP(HuxleyVehicle, bKeyVehicle);
		DOREP(HuxleyVehicle, OverLayIntensity);
		DOREP(HuxleyVehicle, RepOverLayTime);
		DOREP(HuxleyVehicle, bNoTeamBeacon);
		if (!KillerController || Map->CanSerializeObject(KillerController))
		{
			DOREP(HuxleyVehicle, KillerController);
		}
		if (Role == ROLE_Authority)
		{
			DOREP(HuxleyVehicle, RepNumPassengers);
			DOREP(HuxleyVehicle, VehicleDamagePct);
			DOREP(HuxleyVehicle, nSpecailAnimStart);
			DOREPARRAY(HuxleyVehicle, SeatOccupyingPlayerName);
		}
	}
	return Ptr;
}

/*-----------------------------------------------------------------------------
	AHuxleyMultiPlayerReplicationInfo   (huxleygame.cpp)
-----------------------------------------------------------------------------*/

// 0x1127DE00  vtable +328 (slot 82; Super = AHuxleyPlayerReplicationInfo::GetOptimizedRepList 0x1127C440, direct)
// Only runs for the authority. The channel's viewer (Channel->Connection->Actor) PRI decides which private groups are sent:
//   * same Team as the viewer:                 HuxleySquadInfo, CombatStyle, bChatMessage, CurrentSquadLicenseRating, bNotSpawnable
//   * other PRI in the viewer's squad:         Health, Shield, ShieldMax, bSquadBuff, bMarcoChatMessage, MarcoIndex, OldMarcoIndex
// then the public group (Level ... PartsPickupCount) goes to everybody on bNetDirty.
INT* AHuxleyMultiPlayerReplicationInfo::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = AHuxleyPlayerReplicationInfo::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (Role == ROLE_Authority)
	{
		APlayerController* ViewerPC = Channel->Connection->Actor;
		AHuxleyMultiPlayerReplicationInfo* ViewerPRI = NULL;
		if (ViewerPC)
		{
			ViewerPRI = Cast<AHuxleyMultiPlayerReplicationInfo>(ViewerPC->PlayerReplicationInfo);		// 0x112522E0
		}

		if (bNetInitial)
		{
			if (bNetOwner)
			{
				DOREP(HuxleyMultiPlayerReplicationInfo, Species);
				DOREP(HuxleyMultiPlayerReplicationInfo, LicenseManager);
				DOREP(HuxleyMultiPlayerReplicationInfo, Money);
			}
			DOREP(HuxleyMultiPlayerReplicationInfo, Tribe);
		}

		if (!bNetDirty)
		{
			return Ptr;
		}

		if (bNetOwner)
		{
			DOREP(HuxleyMultiPlayerReplicationInfo, BP);
			DOREP(HuxleyMultiPlayerReplicationInfo, nPID);
			DOREP(HuxleyMultiPlayerReplicationInfo, LunarOreAmount);
			DOREP(HuxleyMultiPlayerReplicationInfo, GoodLunarOreAmount);
			DOREP(HuxleyMultiPlayerReplicationInfo, DefaultBP);
			DOREP(HuxleyMultiPlayerReplicationInfo, WinnerTeamBP);
			DOREP(HuxleyMultiPlayerReplicationInfo, RankingBP);
			DOREP(HuxleyMultiPlayerReplicationInfo, KillBP);
			DOREP(HuxleyMultiPlayerReplicationInfo, DeathBP);
			DOREPARRAY(HuxleyMultiPlayerReplicationInfo, LastWeaponDur);
			DOREPARRAY(HuxleyMultiPlayerReplicationInfo, LastArmorDur);
			DOREP(HuxleyMultiPlayerReplicationInfo, LevelBP);
			DOREP(HuxleyMultiPlayerReplicationInfo, SquadLevelBP);
			DOREP(HuxleyMultiPlayerReplicationInfo, bIsWinTeam);
			DOREP(HuxleyMultiPlayerReplicationInfo, SkillEnergy);
			DOREP(HuxleyMultiPlayerReplicationInfo, SkillEnergyMax);
			DOREP(HuxleyMultiPlayerReplicationInfo, SkillEnergyRegenTime);
			DOREP(HuxleyMultiPlayerReplicationInfo, AdditionalSkillEnergyRegenTime);
			DOREP(HuxleyMultiPlayerReplicationInfo, bMarcoChatMessage);
			DOREP(HuxleyMultiPlayerReplicationInfo, CurrentSocketSkillIdx);
			DOREP(HuxleyMultiPlayerReplicationInfo, bRegenWaitSkillEnergy);
			DOREP(HuxleyMultiPlayerReplicationInfo, BattleMedal);
			DOREP(HuxleyMultiPlayerReplicationInfo, LevelupGoalBP);
			DOREP(HuxleyMultiPlayerReplicationInfo, PrevLevelupGoalBP);
			DOREP(HuxleyMultiPlayerReplicationInfo, bLevelup);
			DOREP(HuxleyMultiPlayerReplicationInfo, QT);
			DOREP(HuxleyMultiPlayerReplicationInfo, PCRoomBonusBP);
			DOREP(HuxleyMultiPlayerReplicationInfo, PCRoomBonusPCR);
			DOREP(HuxleyMultiPlayerReplicationInfo, PersonalRespawn);
			DOREP(HuxleyMultiPlayerReplicationInfo, PCRoomValid);
			DOREPARRAY(HuxleyMultiPlayerReplicationInfo, WeaponName);
			DOREPARRAY(HuxleyMultiPlayerReplicationInfo, ArmorName);
		}

		if (ViewerPRI)
		{
			if (ViewerPRI->Team == Team)
			{
				DOREP(HuxleyMultiPlayerReplicationInfo, HuxleySquadInfo);
				DOREP(HuxleyMultiPlayerReplicationInfo, CombatStyle);
				DOREP(HuxleyMultiPlayerReplicationInfo, bChatMessage);
				DOREP(HuxleyMultiPlayerReplicationInfo, CurrentSquadLicenseRating);
				DOREP(HuxleyMultiPlayerReplicationInfo, bNotSpawnable);
			}
			if (ViewerPRI != this && ViewerPRI->HuxleySquadInfo == HuxleySquadInfo)
			{
				DOREP(HuxleyMultiPlayerReplicationInfo, Health);
				DOREP(HuxleyMultiPlayerReplicationInfo, Shield);
				DOREP(HuxleyMultiPlayerReplicationInfo, ShieldMax);
				DOREP(HuxleyMultiPlayerReplicationInfo, bSquadBuff);
				DOREP(HuxleyMultiPlayerReplicationInfo, bMarcoChatMessage);
				DOREP(HuxleyMultiPlayerReplicationInfo, MarcoIndex);
				DOREP(HuxleyMultiPlayerReplicationInfo, OldMarcoIndex);
			}
		}

		DOREP(HuxleyMultiPlayerReplicationInfo, Level);
		DOREP(HuxleyMultiPlayerReplicationInfo, Rank);
		DOREP(HuxleyMultiPlayerReplicationInfo, bSquadBoss);
		DOREP(HuxleyMultiPlayerReplicationInfo, RepKills);
		DOREP(HuxleyMultiPlayerReplicationInfo, LevelXP);
		DOREP(HuxleyMultiPlayerReplicationInfo, ClanName);
		DOREP(HuxleyMultiPlayerReplicationInfo, ClanGrade);
		DOREP(HuxleyMultiPlayerReplicationInfo, ClanMark);
		DOREP(HuxleyMultiPlayerReplicationInfo, RadarActivationCount);
		DOREP(HuxleyMultiPlayerReplicationInfo, RadarReleaseCount);
		DOREP(HuxleyMultiPlayerReplicationInfo, RadarDefenceCount);
		DOREP(HuxleyMultiPlayerReplicationInfo, CaptureFlagCount);
		DOREP(HuxleyMultiPlayerReplicationInfo, ReturnFlagCount);
		DOREP(HuxleyMultiPlayerReplicationInfo, GoalFlagCount);
		DOREP(HuxleyMultiPlayerReplicationInfo, PartsPickupCount);
	}
	return Ptr;
}

/*-----------------------------------------------------------------------------
	Net relevancy / net object cache
-----------------------------------------------------------------------------*/

// 0x1127A4E0  vtable +452 (slot 113, AActor::IsNetRelevantFor override; the base is 0x10AF0BA0, called directly)  huxleygame.cpp
// A squad info is only relevant to viewers on its own team: RealViewer->PlayerReplicationInfo->Team->TeamIndex must equal this->TeamIndex
// (SquadInfo +0x1DC); NULL PRI would crash in the exe (no check on RealViewer's PRI, only on its Team).
UBOOL AHuxleySquadInfo::IsNetRelevantFor(APlayerController* RealViewer, AActor* Viewer, const FVector& SrcLocation)
{
	ATeamInfo* ViewerTeam = RealViewer->PlayerReplicationInfo->Team;
	if (ViewerTeam && ViewerTeam->TeamIndex == TeamIndex)
	{
		return AActor::IsNetRelevantFor(RealViewer, Viewer, SrcLocation);		// 0x10AF0BA0
	}
	return 0;
}

// 0x1127A440  vtable +792 (slot 198, NEW virtual of AHuxleyMultiGameSkill, shared with AHuxleySocketSkill). NAME IS A GUESS.
// The (RealViewer, Viewer, FVector SrcLocation by value) shape and the final call to AActor::IsNetRelevantFor (0x10AF0BA0, direct)
// make it a relevancy check: relevant only while the owning controller's Pawn has bCachedRelevant (APawn +0x1E8 bit 10) set.
// No code calls slot 198 on these classes (byte scan for call [reg+0x318] finds nothing), so it is probably dead.
UBOOL AHuxleyMultiGameSkill::IsNetRelevantForOwnerPawn(APlayerController* RealViewer, AActor* Viewer, FVector SrcLocation)
{
	APawn* OwnerPawn = PlayerOwner->Pawn;
	if (OwnerPawn && OwnerPawn->bCachedRelevant)
	{
		return AActor::IsNetRelevantFor(RealViewer, Viewer, SrcLocation);		// 0x10AF0BA0
	}
	return 0;
}

#endif // RECOMP_PENDING_DECLS
