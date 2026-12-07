// HuxleyVehicle_04.cpp - huxleyvehicle.cpp reconstruction, slice 04 (idx 126-163, 0x11217AE0 - 0x1121A660, huxleyvehicle.c lines 6993-8803).
// 14 functions are real source; the other 24 are generated (dtors, deleting dtors, one ctor, TArray::Remove) and only listed in NOTES.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyVehicle_04.types.h"

#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	Seat property accessors (AHuxleyVehicle, vtable slots 267-270)

	The four accessors read or write a script property of the vehicle (named in the seat: WeaponRotationName,
	FlashLocationName, FlashCountName, FiringModeName) and cache the resolved UProperty in the seat. The shared lookup
	below is the common part of the four bodies (the exe has four copies with different strings).
-----------------------------------------------------------------------------*/

// Finds PropName in the vehicle's class and checks its type: ExpectedClass must be the property's exact class and,
// for struct properties (ExpectedStructName != NAME_None), its struct must be named ExpectedStructName.
// On a mismatch logs ErrFmt (name 767 gate as the exe) and returns NULL.
static UField* HxV_FindSeatProperty(AHuxleyVehicle* Vehicle, FName PropName, UClass* ExpectedClass, EName ExpectedStructName, const TCHAR* ErrFmt)
{
	UField* Found = FindField<UField>(Vehicle->GetClass(), PropName);	// 0x10A036C0
	if (!Found)
	{
		return NULL;
	}
	const UBOOL bClassMatches = (Found->GetClass() == ExpectedClass);
	if (bClassMatches)
	{
		if (ExpectedStructName == NAME_None || HXV_STRUCTPROP_STRUCT(Found)->GetFName() == FName(ExpectedStructName))
		{
			return Found;
		}
	}
	if (!FName::SafeSuppressed((EName)767))						// 0x10908450
	{
		FString TypeName;
		if (bClassMatches && ExpectedStructName != NAME_None)
		{
			TypeName = HXV_STRUCTPROP_STRUCT(Found)->GetName();
		}
		else
		{
			TypeName = Found->GetClass()->GetName();
		}
		GLog->Logf((EName)767, ErrFmt, *PropName.ToString(), *TypeName);	// 0x1096C490
	}
	return NULL;
}

// 0x11217AE0  vtable +1068 (slot 267)  native rotator SeatWeaponRotation(int SeatIndex, optional rotator NewRot, optional bool bReadValue)
FRotator AHuxleyVehicle::SeatWeaponRotation(INT SeatIndex, FRotator NewRot, UBOOL bReadValue)
{
	FRotator Result(0, 0, 0);
	if (SeatIndex >= 0 && SeatIndex < Seats.Num())
	{
		FVehicleSeat& Seat = Seats(SeatIndex);
		if (!Seat.WeaponRotationProperty)
		{
			UField* Found = HxV_FindSeatProperty(this, Seat.WeaponRotationName, UStructProperty::StaticClass(), NAME_Rotator,
				TEXT("WeaponRotation property type mismatch: %s is %s, expected Rotator"));
			if (!Found)
			{
				return Result;
			}
			Seat.WeaponRotationProperty = Found;
		}
		UProperty* Prop = (UProperty*)Seat.WeaponRotationProperty;
		BYTE* PropAddr = (BYTE*)this + HXV_PROP_OFFSET(Prop);
		if (bReadValue)
		{
			Prop->CopyCompleteValue(&Result, PropAddr, NULL, NULL, NULL);	// vtable +336
		}
		else
		{
			Prop->CopyCompleteValue(PropAddr, &NewRot, NULL, NULL, NULL);
			bNetDirty = TRUE;
		}
	}
	return Result;
}

// 0x11217D80  vtable +1072 (slot 268)  native vector SeatFlashLocation(int SeatIndex, optional vector NewLoc, optional bool bReadValue)
FVector AHuxleyVehicle::SeatFlashLocation(INT SeatIndex, FVector NewLoc, UBOOL bReadValue)
{
	FVector Result(0, 0, 0);
	if (SeatIndex >= 0 && SeatIndex < Seats.Num())
	{
		FVehicleSeat& Seat = Seats(SeatIndex);
		if (!Seat.FlashLocationProperty)
		{
			UField* Found = HxV_FindSeatProperty(this, Seat.FlashLocationName, UStructProperty::StaticClass(), NAME_Vector,
				TEXT("FlashLocation property type mismatch: %s is %s, expected Vector"));
			if (!Found)
			{
				return Result;
			}
			Seat.FlashLocationProperty = Found;
		}
		UProperty* Prop = (UProperty*)Seat.FlashLocationProperty;
		BYTE* PropAddr = (BYTE*)this + HXV_PROP_OFFSET(Prop);
		if (bReadValue)
		{
			Prop->CopyCompleteValue(&Result, PropAddr, NULL, NULL, NULL);
		}
		else
		{
			Prop->CopyCompleteValue(PropAddr, &NewLoc, NULL, NULL, NULL);
			bNetDirty = TRUE;
		}
	}
	return Result;
}

// 0x11218020  vtable +1076 (slot 269)  native byte SeatFlashCount(int SeatIndex, optional byte NewCount, optional bool bReadValue)
BYTE AHuxleyVehicle::SeatFlashCount(INT SeatIndex, BYTE NewCount, UBOOL bReadValue)
{
	BYTE Result = 0;
	if (SeatIndex >= 0 && SeatIndex < Seats.Num())
	{
		FVehicleSeat& Seat = Seats(SeatIndex);
		if (!Seat.FlashCountProperty)
		{
			UField* Found = HxV_FindSeatProperty(this, Seat.FlashCountName, UByteProperty::StaticClass(), NAME_None,	// 0x1097FFF0
				TEXT("FlashCount property type mismatch: %s is %s, expected ByteProperty"));
			if (!Found)
			{
				return Result;
			}
			Seat.FlashCountProperty = Found;
		}
		UProperty* Prop = (UProperty*)Seat.FlashCountProperty;
		BYTE* PropAddr = (BYTE*)this + HXV_PROP_OFFSET(Prop);
		if (bReadValue)
		{
			Prop->CopyCompleteValue(&Result, PropAddr, NULL, NULL, NULL);
		}
		else
		{
			Prop->CopyCompleteValue(PropAddr, &NewCount, NULL, NULL, NULL);
			bNetDirty = TRUE;
		}
	}
	return Result;
}

// 0x112181D0  vtable +1080 (slot 270)  native byte SeatFiringMode(int SeatIndex, optional byte NewFireMode, optional bool bReadValue)
BYTE AHuxleyVehicle::SeatFiringMode(INT SeatIndex, BYTE NewFireMode, UBOOL bReadValue)
{
	BYTE Result = 0;
	if (SeatIndex >= 0 && SeatIndex < Seats.Num())
	{
		FVehicleSeat& Seat = Seats(SeatIndex);
		if (!Seat.FiringModeProperty)
		{
			UField* Found = HxV_FindSeatProperty(this, Seat.FiringModeName, UByteProperty::StaticClass(), NAME_None,
				TEXT("FiringMode property type mismatch: %s is %s, expected ByteProperty"));
			if (!Found)
			{
				return Result;
			}
			Seat.FiringModeProperty = Found;
		}
		UProperty* Prop = (UProperty*)Seat.FiringModeProperty;
		BYTE* PropAddr = (BYTE*)this + HXV_PROP_OFFSET(Prop);
		if (bReadValue)
		{
			Prop->CopyCompleteValue(&Result, PropAddr, NULL, NULL, NULL);
		}
		else
		{
			Prop->CopyCompleteValue(PropAddr, &NewFireMode, NULL, NULL, NULL);
			bNetDirty = TRUE;
		}
	}
	return Result;
}

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	AHuxleyAirVehicle
-----------------------------------------------------------------------------*/

// 0x11218380  vtable +444 (slot 111)  AActor::TickSpecial override
// Scales the exhaust effects with speed and drives the ground-effect particle/sound/gear animation from a line check
// straight down from each ground effect's socket.
void AHuxleyAirVehicle::TickSpecial(FLOAT DeltaSeconds)
{
	AHuxleyVehicle::TickSpecial(DeltaSeconds);							// 0x112164E0

	if (WorldInfo->NetMode != NM_DedicatedServer && bDriving && Mesh && !bDeadVehicle)
	{
		FLOAT ExhaustScale = Velocity.Size() / MaxSpeed;					// 0x109F24C0
		ExhaustScale = Clamp(ExhaustScale, 0.1f, 1.0f);						// 0x10957360

		for (INT i = 0; i < ExaustEffectIndices.Num(); i++)
		{
			const INT EffIdx = ExaustEffectIndices(i);
			if (EffIdx < VehicleEffects.Num() && VehicleEffects(EffIdx).EffectRef)
			{
				VehicleEffects(EffIdx).EffectRef->SetFloatParameter(FName(TEXT("Exhaust"), FNAME_Add), ExhaustScale);	// 0x10D7D070
			}
		}

		for (INT i = 0; i < GroundEffectIndices.Num(); i++)
		{
			const INT EffIdx = GroundEffectIndices(i);
			if (EffIdx >= VehicleEffects.Num())
			{
				continue;
			}
			if (!VehicleEffects(EffIdx).EffectRef || VehicleEffects(EffIdx).EffectSocket == NAME_None)
			{
				continue;
			}

			FVector Start;
			Mesh->GetSocketWorldLocationAndRotation(VehicleEffects(EffIdx).EffectSocket, Start, NULL);	// 0x10B61020
			const FVector End = Start + FVector(0.f, 0.f, -1.f) * MaxGroundEffectDist;

			// What is under the effect: a physics volume (water) or a Huxley physical material gives the surface name
			FName Surface = NAME_None;
			FCheckResult SurfaceHit(1.f);
			FVector Extent(0.f, 0.f, 0.f);
			GWorld->SingleLineCheck(SurfaceHit, this, End, Start, TRACE_World | TRACE_Material | TRACE_PhysicsVolumes, Extent, NULL);	// 0x10B7BA00, flags 0xA886
			if (SurfaceHit.Actor)
			{
				APhysicsVolume* HitVolume = Cast<APhysicsVolume>(SurfaceHit.Actor);					// 0x10B763B0
				if (HitVolume && HitVolume->bWaterVolume)
				{
					Surface = WaterEffectType;
				}
				else
				{
					// 0x10BBF0D0 (physical material resolver of the hit, result discarded by the exe; SurfaceHit.Material is read directly below)
					// is dropped: the engine's line check already fills FCheckResult::Material (TRACE_Material).
					if (SurfaceHit.Material)
					{
						UMaterial* HitMaterial = SurfaceHit.Material->GetMaterial();					// vtable +308
						if (HitMaterial && HitMaterial->PhysMaterial)
						{
							UHuxleyPhysicalMaterialProperty* MatProp = Cast<UHuxleyPhysicalMaterialProperty>(HitMaterial->PhysMaterial->PhysicalMaterialProperty);	// 0x1120FF00
							if (MatProp && MatProp->MaterialType != NAME_None)
							{
								Surface = MatProp->MaterialType;
							}
						}
					}
				}
			}

			if (Surface != CurrentTireMaterial)
			{
				if (GroundEffectSound)
				{
					if (HXV_AC_WASPLAYING(GroundEffectSound))
					{
						GroundEffectSound->FadeOut(0.3f, 0.f);						// 0x10B069B0
					}
					GroundEffectSound = NULL;
				}
				if (TireSoundList.Num() > 0)
				{
					USoundCue* Cue = NULL;
					if (Surface == NAME_None)
					{
						Cue = TireSoundList(0).Sound;
					}
					else
					{
						for (INT j = 0; j < TireSoundList.Num(); j++)
						{
							if (TireSoundList(j).MaterialType == Surface)
							{
								Cue = TireSoundList(j).Sound;
								break;
							}
						}
					}
					if (Cue)
					{
						// bUseLocation is FALSE; the exe passes its (then stale) Extent stack slot as SourceLocation
						GroundEffectSound = CreateAudioComponent(Cue, FALSE, TRUE, FALSE, Extent, TRUE);		// 0x10BB5300
						if (GroundEffectSound)
						{
							GroundEffectSound->Play();								// 0x10B081B0
						}
					}
				}
				CurrentTireMaterial = Surface;
			}

			// The ground-contact check proper
			FCheckResult GroundHit(1.f);
			if (!GWorld->SingleLineCheck(GroundHit, this, End, Start, TRACE_World, Extent, NULL))				// flags 0x2086
			{
				// hit: place the effect at the ground and scale it by the distance
				UParticleSystemComponent* Effect = VehicleEffects(EffIdx).EffectRef;
				const FVector Delta = GroundHit.Location - Start;
				HXV_PC_TRANSLATION(Effect) = Delta;
				FLOAT DistRatio = appSqrt(Delta.X * Delta.X + Delta.Y * Delta.Y + Delta.Z * Delta.Z) / MaxGroundEffectDist;
				Effect->SetFloatParameter(GroundEffectDistParameterName, 1.f - DistRatio);

				if (HXV_PC_HIDDENGAME(VehicleEffects(EffIdx).EffectRef))
				{
					VehicleEffects(EffIdx).EffectRef->SetHiddenGame(FALSE);									// vtable +476
					if (GroundEffectSound && !HXV_AC_WASPLAYING(GroundEffectSound))
					{
						GroundEffectSound->Play();
					}
				}
				if (GroundEffectSound)
				{
					GroundEffectSound->AdjustVolume(0.02f, 1.3f - DistRatio);			// 0x10B00660
				}
				if (bFlying)
				{
					bFlying = FALSE;
					eventPlayVehicleAnimation(GearsDownAnimSeq);									// 0x1120B680
				}
			}
			else
			{
				// no ground in range: hide the effect, stop the sound, retract the gear once
				if (!HXV_PC_HIDDENGAME(VehicleEffects(EffIdx).EffectRef))
				{
					VehicleEffects(EffIdx).EffectRef->SetHiddenGame(TRUE);
					if (GroundEffectSound)
					{
						GroundEffectSound->Stop();									// 0x10B06140
					}
					if (!bFlying)
					{
						bFlying = TRUE;
						eventPlayVehicleAnimation(GearsUpAnimSeq);
					}
				}
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyCityPersonalVehicle
-----------------------------------------------------------------------------*/

// 0x11218A70  vtable +444 (slot 111)  AActor::TickSpecial override
// Thruster effects follow the sideways speed; the driver's camera scale follows the forward speed.
// NOTE: Cast<AHuxleyPawn>(Driver) is dereferenced unchecked, as in the exe.
void AHuxleyCityPersonalVehicle::TickSpecial(FLOAT DeltaSeconds)
{
	AHuxleyAirVehicle::TickSpecial(DeltaSeconds);							// 0x11218380

	if (WorldInfo->NetMode != NM_DedicatedServer && bDriving && Mesh && !bDeadVehicle)
	{
		if (Driver)
		{
			FRotationMatrix RotMat(Rotation);								// 0x10957170
			FLOAT Lateral = Velocity.Y * RotMat.M[1][1] + RotMat.M[1][0] * Velocity.X + Velocity.Z * RotMat.M[1][2];
			FLOAT Forward = Velocity.Y * RotMat.M[0][1] + RotMat.M[0][0] * Velocity.X + Velocity.Z * RotMat.M[0][2];
			const UBOOL bMovingRight = Lateral > 0.f;

			FLOAT LateralScale = Clamp(Abs(Lateral) / MaxSpeed, 0.1f, 1.0f);
			FLOAT ForwardScale = Clamp(Abs(Forward) / MaxSpeed, 0.f, 1.0f);

			if (ForwardScale > 0.05f)
			{
				Cast<AHuxleyPawn>(Driver)->CameraScale = ForwardScale + GetInCameraScale;			// 0x111BE440
			}
			else
			{
				Cast<AHuxleyPawn>(Driver)->CameraScale = GetInCameraScale;
			}

			const INT ThrusterIdx = bMovingRight ? LeftThrusterEffectIndex : RightThrusterEffectIndex;
			if (ThrusterIdx < VehicleEffects.Num() && VehicleEffects(ThrusterIdx).EffectRef)
			{
				VehicleEffects(ThrusterIdx).EffectRef->SetFloatParameter(FName(TEXT("Exhaust"), FNAME_Add), LateralScale);
			}

			// the vehicle is pinned to its driver (direct write, no move)
			Location = Driver->Location;
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyMultiVehicle
-----------------------------------------------------------------------------*/

// 0x11218C80  vtable +1024 (slot 256)  AVehicle::GetMaxRiseForce override (base 0x10C01AA0 returns 100.0)
// Reads MaxRiseForce (+0xB0 of UHuxleyVehicleSimChopper) when the sim object is a chopper sim.
FLOAT AHuxleyMultiVehicle::GetMaxRiseForce()
{
	UHuxleyVehicleSimChopper* ChopperSim = Cast<UHuxleyVehicleSimChopper>(SimObj);		// 0x112161D0
	if (ChopperSim)
	{
		return ChopperSim->MaxRiseForce;
	}
	return 100.f;
}

// 0x11218CB0  vtable +444 (slot 111)  AActor::TickSpecial override
// Water wave effects: a downward line check from each wave socket decides whether the effect shows (over water) or hides.
void AHuxleyMultiVehicle::TickSpecial(FLOAT DeltaSeconds)
{
	AHuxleyVehicle::TickSpecial(DeltaSeconds);							// 0x112164E0

	if (VehicleEffects.Num() != 0)
	{
		if (WorldInfo->NetMode != NM_DedicatedServer && bDriving && Mesh && !bDeadVehicle)
		{
			UBOOL bOnWater = FALSE;
			for (INT i = 0; i < WaterWaveEffIndices.Num(); i++)
			{
				const INT EffIdx = WaterWaveEffIndices(i);
				if (EffIdx >= VehicleEffects.Num())
				{
					continue;
				}
				if (!VehicleEffects(EffIdx).EffectRef)
				{
					continue;
				}
				if (VehicleEffects(EffIdx).EffectSocket == NAME_None)
				{
					continue;
				}

				FVector Start;
				Mesh->GetSocketWorldLocationAndRotation(VehicleEffects(EffIdx).EffectSocket, Start, NULL);	// 0x10B61020
				const FLOAT WaveHeight = WaterWaveHeights(i);
				const FVector End = Start + FVector(0.f, 0.f, -1.f) * WaveHeight;

				FCheckResult Hit(1.f);										// 0x10AEFFC0
				FVector Extent(0.f, 0.f, 0.f);
				if (!GWorld->SingleLineCheck(Hit, this, End, Start, TRACE_World, Extent, NULL))				// 0x10B7BA00, flags 0x2086
				{
					// NOTE: Hit.PhysMaterial is dereferenced unchecked, as in the exe.
					const FString WaterMatName(ANSI_TO_TCHAR("WaterPhysMat"));						// 0x10902ED0
					if (Hit.PhysMaterial->GetName() == WaterMatName)								// 0x109024F0 (case-insensitive ==)
					{
						if (!HXV_PSC_ISACTIVE(VehicleEffects(EffIdx).EffectRef))
						{
							VehicleEffects(EffIdx).EffectRef->ActivateSystem();							// 0x10D85A80
						}
						bOnWater = TRUE;
						const FVector Delta = Hit.Location - Start;
						HXV_PC_TRANSLATION(VehicleEffects(EffIdx).EffectRef) = Delta;
						if (HXV_PC_HIDDENGAME(VehicleEffects(EffIdx).EffectRef))
						{
							VehicleEffects(EffIdx).EffectRef->SetHiddenGame(FALSE);
						}
						if (GroundDustEffIndex >= 0)
						{
							UParticleSystemComponent* Dust = VehicleEffects(GroundDustEffIndex).EffectRef;	// no Num() check in the exe
							if (Dust && !HXV_PC_HIDDENGAME(Dust))
							{
								Dust->SetHiddenGame(TRUE);
							}
						}
					}
					else
					{
						UParticleSystemComponent* Wave = VehicleEffects(EffIdx).EffectRef;
						if (HXV_PSC_ISACTIVE(Wave))
						{
							Wave->SetHiddenGame(TRUE);
						}
					}
				}
				else
				{
					UParticleSystemComponent* Wave = VehicleEffects(EffIdx).EffectRef;
					if (!HXV_PC_HIDDENGAME(Wave))
					{
						Wave->SetHiddenGame(TRUE);
					}
				}
			}

			// the ground dust effect is hidden exactly while the vehicle is over water
			if (GroundDustEffIndex >= 0)
			{
				UParticleSystemComponent* Dust = VehicleEffects(GroundDustEffIndex).EffectRef;			// no Num() check in the exe
				if (Dust && bOnWater == (UBOOL)HXV_PC_HIDDENGAME(Dust))
				{
					Dust->SetHiddenGame(bOnWater);
				}
			}

			if (bOnWater)
			{
				for (INT i = 0; i < Wheels.Num(); i++)
				{
					UParticleSystemComponent* WheelPSC = Wheels(i)->WheelParticleComp;					// USVehicleWheel +0x110
					if (WheelPSC && HXV_PSC_ISACTIVE(WheelPSC))
					{
						WheelPSC->DeactivateSystem();									// 0x10D79F50
					}
				}
			}
			else
			{
				if (GroundDustEffIndex >= 0)
				{
					const FLOAT DustSpeed = Velocity.Size() / 1000.0;
					VehicleEffects(GroundDustEffIndex).EffectRef->SetFloatParameter(FName(TEXT("GroundDust"), FNAME_Add), DustSpeed);	// unchecked EffectRef
				}
				for (INT i = 0; i < Wheels.Num(); i++)
				{
					UParticleSystemComponent* WheelPSC = Wheels(i)->WheelParticleComp;
					if (WheelPSC && !HXV_PSC_ISACTIVE(WheelPSC))
					{
						WheelPSC->ActivateSystem();										// 0x10D85A80
					}
				}
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyMultiVehicle_BattleBuggy
-----------------------------------------------------------------------------*/

// 0x11219150  vtable +444 (slot 111)  AActor::TickSpecial override
// Rocket boosters (start, timeout, charge time), steering limit release and the booster force; headlight material.
void AHuxleyMultiVehicle_BattleBuggy::TickSpecial(FLOAT DeltaSeconds)
{
	AHuxleyMultiVehicle::TickSpecial(DeltaSeconds);						// 0x11218CB0

	if (!SelfDestructInstigator)
	{
		if (bActivateSkill && ForwardVel > 500.f && !bBoostersActivated
			&& WorldInfo->TimeSeconds - BoostChargeTime > BoostChargeDuration)
		{
			eventActivateRocketBoosters();								// 0x1120B7D0
			bBoostersActivated = TRUE;
			BoostStartTime = WorldInfo->TimeSeconds;
		}
		bActivateSkill = FALSE;
		if (Role == ROLE_Authority || IsLocallyControlled())						// 0x10B69910
		{
			if (bBoostersActivated)
			{
				if (WorldInfo->TimeSeconds - BoostStartTime > MaxBoostDuration)
				{
					eventDeactivateRocketBoosters();							// 0x1120B7A0
					bBoostersActivated = FALSE;
					BoostChargeTime = WorldInfo->TimeSeconds;
				}
				if (Throttle <= 0.f)
				{
					eventDeactivateRocketBoosters();
					bBoostersActivated = FALSE;
					BoostChargeTime = WorldInfo->TimeSeconds;
				}
			}
			else if (bSteeringLimited)
			{
				const FLOAT SpeedSq = Velocity.Y * Velocity.Y + Velocity.X * Velocity.X + Velocity.Z * Velocity.Z;
				if (AirSpeed * AirSpeed > SpeedSq)
				{
					eventEnableFullSteering();								// 0x1120B770
				}
			}
		}
	}

	if (bBoostersActivated)
	{
		UBOOL bWheelOnGround = FALSE;
		for (INT i = 0; i < Wheels.Num(); i++)
		{
			if (Wheels(i)->bWheelOnGround)
			{
				bWheelOnGround = TRUE;
				break;
			}
		}
		FVector BoostDir = Rotation.Vector();								// 0x10A1D7C0
		if (!bWheelOnGround)
		{
			BoostDir.Z = -Abs(BoostDir.Z);
		}
		const FLOAT SpeedSq = Velocity.Y * Velocity.Y + Velocity.X * Velocity.X + Velocity.Z * Velocity.Z;
		FVector Force;
		if (BoostPowerSpeed * BoostPowerSpeed <= SpeedSq)
		{
			// already at boost speed: only a quarter of the force, along the plain facing direction
			const FVector Facing = Rotation.Vector();
			const FLOAT Quarter = BoosterForceMagnitude * 0.25f;
			Force = FVector(Facing.X * Quarter, Facing.Y * Quarter, Quarter * Facing.Z);
		}
		else if (BoostDir.Z <= 0.7f)
		{
			Force = FVector(BoostDir.X * BoosterForceMagnitude, BoostDir.Y * BoosterForceMagnitude, BoosterForceMagnitude * BoostDir.Z);
		}
		else
		{
			const FLOAT Scaled = (1.f - BoostDir.Z) * BoosterForceMagnitude;
			Force = FVector(BoostDir.X * Scaled, BoostDir.Y * Scaled, BoostDir.Z * Scaled);
		}
		AddForce(Force);										// vtable +1048 (slot 262), ASVehicle::AddForce 0x10C10840
	}

	// headlights follow whether a player is in the vehicle
	if (bHeadlightsOn)
	{
		if (!PlayerReplicationInfo)
		{
			bHeadlightsOn = FALSE;
			if (MatInst)
			{
				MatInst->SetScalarParameterValue(FName(TEXT("Head_Light"), FNAME_Add), 0.f);			// vtable +392
			}
		}
	}
	else if (PlayerReplicationInfo)
	{
		bHeadlightsOn = TRUE;
		if (MatInst)
		{
			MatInst->SetScalarParameterValue(FName(TEXT("Head_Light"), FNAME_Add), 100.f);
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyMultiVehicle_Tank
-----------------------------------------------------------------------------*/

// 0x1121A660  vtable +444 (slot 111)  AActor::TickSpecial override
// Scrolls the tread materials with the track speeds and spins the wheel skel controls.
void AHuxleyMultiVehicle_Tank::TickSpecial(FLOAT DeltaSeconds)
{
	AHuxleyMultiVehicle::TickSpecial(DeltaSeconds);						// 0x11218CB0

	if (WorldInfo->NetMode != NM_DedicatedServer && !bDeadVehicle)
	{
		if (Cast<USVehicleSimTank>(SimObj))							// 0x1120FE40
		{
			const FLOAT LeftSpeed = Cast<USVehicleSimTank>(SimObj)->LeftTrackVel * Wheels(0)->WheelRadius;
			const FLOAT RightSpeed = Cast<USVehicleSimTank>(SimObj)->RightTrackVel * Wheels(0)->WheelRadius;
			LeftTreadSpeed = LeftSpeed * 0.001f + LeftTreadSpeed;
			RightTreadSpeed = 0.001f * RightSpeed + RightTreadSpeed;
			if (LeftTreadMaterialInstance)
			{
				LeftTreadMaterialInstance->SetScalarParameterValue(TreadSpeedParameterName, LeftTreadSpeed);	// vtable +392
			}
			if (RightTreadMaterialInstance)
			{
				RightTreadMaterialInstance->SetScalarParameterValue(TreadSpeedParameterName, RightTreadSpeed);
			}

			const FLOAT SpeedSq = Velocity.Y * Velocity.Y + Velocity.X * Velocity.X + Velocity.Z * Velocity.Z;
			if (SpeedSq > 0.01)
			{
				// left side follows wheel 3, right side wheel 0 (as compiled)
				const FLOAT LeftRot = Wheels(3)->CurrentRotation;
				USkelControlWheel* Ctrl = Cast<USkelControlWheel>(Mesh->FindSkelControl(LeftBigWheel));	// 0x10B5DE50, 0x1120FEA0
				if (Ctrl)
				{
					Ctrl->UpdateWheelControl(0.f, LeftRot, 0.f);						// 0x10B49A00
				}
				for (INT i = 0; i < 3; i++)
				{
					Ctrl = Cast<USkelControlWheel>(Mesh->FindSkelControl(LeftSmallWheels[i]));
					if (Ctrl)
					{
						Ctrl->UpdateWheelControl(0.f, LeftRot, 0.f);
					}
				}
				const FLOAT RightRot = Wheels(0)->CurrentRotation;
				Ctrl = Cast<USkelControlWheel>(Mesh->FindSkelControl(RightBigWheel));
				if (Ctrl)
				{
					Ctrl->UpdateWheelControl(0.f, RightRot, 0.f);
				}
				for (INT i = 0; i < 3; i++)
				{
					Ctrl = Cast<USkelControlWheel>(Mesh->FindSkelControl(RightSmallWheels[i]));
					if (Ctrl)
					{
						Ctrl->UpdateWheelControl(0.f, RightRot, 0.f);
					}
				}
			}
		}
	}
}

#endif // RECOMP_PENDING_DECLS
