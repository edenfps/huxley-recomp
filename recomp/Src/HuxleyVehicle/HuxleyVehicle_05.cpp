// HuxleyVehicle_05.cpp - huxleyvehicle.cpp reconstruction, slice 05 (functions idx 164-246 of huxleyvehicle.tags.tsv,
// 0x1121A920 - 0x1121E5D0, huxleyvehicle.c lines 8804-11554). See HuxleyVehicle_05.NOTES.md for the 83-function table.
//
// 83 functions: 78 are generated (inline ctors, TArray template instantiations, GetPrivateStaticClass /
// InitializePrivateStaticClass / HasParentClassChanged pieces, Cast<> templates, destructors) and are only listed in
// the NOTES; 5 are real source and are below.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// Engine-local code called from this slice (not part of huxleyvehicle.cpp). __fastcall(ecx, edx_unused, ...) stands in
// for __thiscall on a free declaration; nothing here is linked.
// 0x10D687B0 = UAnimTree member: Out.Empty(), then every control of every SkelControlLists[i].ControlHead chain
// (following NextControl, +0x8C) is added once (AddUniqueItem).

/*-----------------------------------------------------------------------------
	AHuxleyVehicleBase
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1121CA40 [AHuxleyVehicleBase vtable +876, slot 219 = APawn::ReachedDesiredRotation]  retn 0
//   The Super (0x10B6A280, shared by APawn/AVehicle/ASVehicle) compares the yaw difference with AllowedYawError.
//   A vehicle whose current weapon is an AHuxleyVehicleWeapon asks the weapon instead: its script event IsAimCorrect
//   (generated wrapper, FindFunctionChecked HUXLEYGAME_IsAimCorrect + ProcessEvent).
UBOOL AHuxleyVehicleBase::ReachedDesiredRotation()
{
	AHuxleyVehicleWeapon* VWeapon = Cast<AHuxleyVehicleWeapon>(Weapon);		// Weapon = APawn +0x38C; Cast 0x1121C940
	if (VWeapon)
	{
		return VWeapon->eventIsAimCorrect();
	}
	return Super::ReachedDesiredRotation();		// 0x10B6A280
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyVehicle
-----------------------------------------------------------------------------*/

// 0x1121CAA0 [AHuxleyVehicle vtable +1104, slot 276 = InitDamageSkel]  native, retn 0
//   Collects every UHuxleySkelControl_Damage of the mesh's anim tree into DamageSkelControls (no duplicate check, no
//   Empty: calling it twice adds them twice).
void AHuxleyVehicle::InitDamageSkel()
{
	UAnimTree* Tree = Cast<UAnimTree>(Mesh->Animations);		// 0x10B4B5C0 = Cast<UAnimTree>; no Mesh NULL check
	if (Tree)
	{
		TArray<USkelControlBase*> Controls;
		// 0x10D687B0 (inlined): every control of every SkelControlLists[i].ControlHead chain (NextControl), each once
		for (INT ListIndex = 0; ListIndex < Tree->SkelControlLists.Num(); ListIndex++)
		{
			for (USkelControlBase* Control = Tree->SkelControlLists(ListIndex).ControlHead; Control; Control = Control->NextControl)
			{
				Controls.AddUniqueItem(Control);
			}
		}
		for (INT i = 0; i < Controls.Num(); i++)
		{
			UHuxleySkelControl_Damage* DamageControl = Cast<UHuxleySkelControl_Damage>(Controls(i));	// 0x1121C9A0
			if (DamageControl)
			{
				DamageSkelControls.AddItem(DamageControl);
			}
		}
	}
}

#if RECOMP_PENDING_DECLS
// 0x1121CBA0 [AHuxleyVehicle vtable +1120, slot 280, new]  retn 0x10   (name from HuxleyVehicle_02.decls; a guess)
//   Aims one seat. If the seat has a pawn: caches the gun, clears AimTarget, then
//     - controller is a PlayerController (GetAPlayerController, vtable +708): traces from the player's view along the
//       view direction (range = Gun->AimTraceRange, 5000 without a gun), with the gun's AimingTraceIgnoredActors
//       temporarily made untargetable (bProjTarget cleared); the first hit that is roughly in front of the seat pivot
//       (dot > 0.6 between pivot->hit and view->hit) becomes Seat.AimPoint / AimTarget; the weapon rotation is the
//       direction pivot->AimPoint, pitch-corrected by PivotFireOffsetZ unless bDisableOffsetZAdjust;
//     - any other controller: rotation toward the controller's FocalPoint from the pivot;
//     - no controller: the rotator that was passed in.
//   Then SeatWeaponRotation(SeatIndex, Rot, FALSE) (when there is a controller) and the rotation is written to
//   DesiredBoneRotation of every TurretControllers entry of the seat.
//   (The decompiler's a12 = 0 is the SEH state variable, not a parameter.)
void AHuxleyVehicle::SetSeatWeaponRotation(INT SeatIndex, FRotator NewRotation)
{
	if (SeatIndex < 0 || SeatIndex >= Seats.Num())
	{
		return;
	}
	if (Seats(SeatIndex).SeatPawn == NULL)
	{
		return;
	}

	if (SeatIndex == 0 && Weapon && Seats(0).Gun == NULL)
	{
		Seats(0).Gun = Cast<AHuxleyVehicleWeapon>(Weapon);		// 0x1121C940
	}
	Seats(SeatIndex).AimTarget = NULL;

	INT Pitch, Yaw, Roll;
	AController* SeatController = Seats(SeatIndex).SeatPawn->Controller;
	if (SeatController)
	{
		FRotator Rot;
		APlayerController* PC = SeatController->GetAPlayerController();		// vtable +708 (0x1095BFF0 returns this, AController's returns 0)
		if (PC)
		{
			FVector ViewLoc;
			FRotator ViewRot;
			PC->eventGetPlayerViewPoint(ViewLoc, ViewRot);		// 0x10AF0170

			TArray<AActor*> IgnoredActors;
			AHuxleyVehicleWeapon* Gun = Seats(SeatIndex).Gun;
			FLOAT Range;
			if (Gun)
			{
				Range = Gun->AimTraceRange;
				for (INT i = 0; i < Gun->AimingTraceIgnoredActors.Num(); i++)
				{
					AActor* Ignored = Gun->AimingTraceIgnoredActors(i);
					if (Ignored && Ignored->bProjTarget)		// +0x80 bit 22 (0x400000)
					{
						Ignored->bProjTarget = FALSE;
						IgnoredActors.AddItem(Ignored);			// 0x10AE74C0
					}
					Gun = Seats(SeatIndex).Gun;				// reloaded every iteration in the exe
				}
			}
			else
			{
				Range = 5000.0f;
			}

			FVector ViewDir = ViewRot.Vector();					// 0x10A1D7C0
			FVector End = ViewLoc + ViewDir * Range;
			FVector Pivot = GetSeatPivotPoint(SeatIndex);			// vtable +1088

			FVector AimPoint = End;
			AActor* HitActor = NULL;
			{
				FMemMark Mark(GMem);
				// 0x220BF = TRACE_Pawns|Movers|Level|Volumes|Others|OnlyProjActor|LevelGeometry|Terrain|ComplexCollision
				FCheckResult* Hit = GWorld->MultiLineCheck(GMem, End, ViewLoc, FVector(0.f, 0.f, 0.f), 0x220BF, this);	// 0x10B79370
				while (Hit && HitActor == NULL)
				{
					FVector HitLoc = Hit->Location;
					FVector PivotToHit = (HitLoc - Pivot).SafeNormal();
					FVector ViewToHit = (HitLoc - ViewLoc).SafeNormal();
					if ((ViewToHit.X * PivotToHit.X + ViewToHit.Y * PivotToHit.Y + ViewToHit.Z * PivotToHit.Z) > 0.60000002f)
					{
						AimPoint = HitLoc;
						HitActor = Hit->Actor;
					}
					Hit = (FCheckResult*)Hit->GetNext();
				}
			}
			Seats(SeatIndex).AimPoint = AimPoint;
			Seats(SeatIndex).AimTarget = HitActor;

			for (INT i = 0; i < IgnoredActors.Num(); i++)
			{
				IgnoredActors(i)->bProjTarget = TRUE;
			}

			FVector ToAim = AimPoint - Pivot;
			Rot = ToAim.Rotation();							// 0x10A19BE0
			if (!Seats(SeatIndex).bDisableOffsetZAdjust)
			{
				FLOAT Dist = appSqrt(ToAim.X * ToAim.X + ToAim.Y * ToAim.Y + ToAim.Z * ToAim.Z);
				FLOAT Ratio = Seats(SeatIndex).PivotFireOffsetZ / Dist;
				FLOAT Angle = (FLOAT)acos((DOUBLE)Ratio);
				FLOAT Elevation = (FLOAT)(1.5707963705062866 - (DOUBLE)Angle);
				FLOAT Units = (FLOAT)((DOUBLE)Elevation * 10430.21875);		// 10430.21875, not 10430.378 (65536/2PI)
				Rot.Pitch -= (INT)Units;
			}
		}
		else
		{
			FVector Pivot = GetSeatPivotPoint(SeatIndex);
			FVector ToFocus = SeatController->FocalPoint - Pivot;
			Rot = ToFocus.Rotation();
		}
		Pitch = Rot.Pitch;
		Yaw = Rot.Yaw;
		Roll = Rot.Roll;
		SeatWeaponRotation(SeatIndex, FRotator(Pitch, Yaw, Roll), FALSE);		// vtable +1068, result ignored
	}
	else
	{
		Pitch = NewRotation.Pitch;
		Yaw = NewRotation.Yaw;
		Roll = NewRotation.Roll;
	}

	for (INT i = 0; i < Seats(SeatIndex).TurretControllers.Num(); i++)
	{
		UHuxleySkelControl_TurretConstrained* Turret = Seats(SeatIndex).TurretControllers(i);
		Turret->DesiredBoneRotation.Pitch = Pitch;		// +0xFC
		Turret->DesiredBoneRotation.Yaw = Yaw;
		Turret->DesiredBoneRotation.Roll = Roll;
	}
}
#endif

// 0x1121DED0 [AHuxleyVehicle vtable +324, slot 81 = AActor::NativePostRenderFor]  retn 0x20
//   Same shape as the pickup factories (HuxleyGame_14): posts the script event PostRenderFor (generated wrapper
//   0x10B11220) when a local viewer can see this vehicle, looks toward it, is not driving it or looking through it, and
//   is inside TeamBeaconMaxDist (scaled by the controller's LODDistanceFactor); bNoTeamBeacon vehicles are skipped and a
//   viewer sitting in one of its weapon pawns does not get the beacon.
void AHuxleyVehicle::NativePostRenderFor(APlayerController* PC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir)
{
	if (PC)
	{
		ULocalPlayer* LP = Cast<ULocalPlayer>(PC->Player);		// 0x10B14FF0
		if (LP && (bPostRenderIfNotVisible || LP->GetActorVisibility(this)))		// 0x10B36CE0
		{
			FVector ToActor = Location - CameraPosition;
			if ((CameraDir.Y * ToActor.Y + ToActor.X * CameraDir.X + CameraDir.Z * ToActor.Z) > 0.0f)
			{
				AActor* ViewTarget = PC->ViewTarget;
				if (ViewTarget != this && PC != Controller)
				{
					FVector FromActor = CameraPosition - Location;
					FLOAT DistSq = FromActor.Z * FromActor.Z + FromActor.Y * FromActor.Y + FromActor.X * FromActor.X;
					FLOAT LODScaleSq = PC->LODDistanceFactor * PC->LODDistanceFactor;
					FLOAT MaxDistSq = TeamBeaconMaxDist * TeamBeaconMaxDist;
					if (MaxDistSq > DistSq * LODScaleSq)
					{
						if (WorldInfo->GRI)		// AWorldInfo +0x32C
						{
							if (ViewTarget)
							{
								if (!bNoTeamBeacon)
								{
									AHuxleyWeaponPawn* ViewWeaponPawn = Cast<AHuxleyWeaponPawn>(ViewTarget);	// 0x1121D3F0
									if (!ViewWeaponPawn || ViewWeaponPawn->MyVehicle != this)
									{
										eventPostRenderFor(PC, Canvas, CameraPosition, CameraDir);		// 0x10B11220
									}
								}
							}
						}
					}
				}
			}
		}
	}
}

// 0x1121E0B0 [AHuxleyVehicle vtable +1112, slot 278 = ApplyMorphDamage]  native, retn 0x1C
//   Part 1: the damage skel control whose bone is closest to the hit (squared distance) takes
//   Damage / DamageMax of its HealthPerc; at 0 it starts breaking (BreakTimer = now + BreakTime). A DamageSpring
//   control also records the momentum. Part 2: the damage morph target whose influence socket is closest to the hit
//   (plain distance) loses Damage health; leftover damage chains along LinkedMorphNodeIndex; MorphTargetDestroyed fires
//   at 0 and the morph node weight follows the remaining health. Finally UpdateDamageMaterial (vtable +1108).
//   EXE QUIRKS (reproduced): BestDist is one variable shared by both parts, so part 2 compares plain distances with
//   whatever squared distance part 1 left in it; part 1 gives up on all remaining controls when a control's bone cannot
//   be found or RequiredBones is empty.
void AHuxleyVehicle::ApplyMorphDamage(FVector HitLocation, INT Damage, FVector Momentum)
{
	FLOAT BestDist = 10000000.0f;

	if (DamageSkelControls.Num() > 0)
	{
		UAnimTree* Tree = Cast<UAnimTree>(Mesh->Animations);		// 0x10B4B5C0
		if (Tree)
		{
			INT BestControl = -1;
			INT ControlIndex = 0;
			UBOOL bGiveUp = FALSE;
			if (DamageSkelControls.Num() > 0)
			{
				do
				{
					UHuxleySkelControl_Damage* Control = DamageSkelControls(ControlIndex);
					INT BoneIndex = -1;
					if (Control->HealthPerc > 0.0f)
					{
						USkeletalMeshComponent* M = Mesh;
						INT b = 0;
						if (M->RequiredBones.Num() <= 0)
						{
							break;
						}
						while (BoneIndex == -1)
						{
							if (M->SkelControlIndex.Num() > 0)
							{
								BYTE ListIndex = M->SkelControlIndex(M->RequiredBones(b));
								if (ListIndex != 0xFF)
								{
									USkelControlBase* Head = Tree->SkelControlLists(ListIndex).ControlHead;
									while (Head)
									{
										if (Head == Control)
										{
											BoneIndex = M->RequiredBones(b);
											break;
										}
										Head = Head->NextControl;		// +0x8C
									}
								}
							}
							if (++b >= M->RequiredBones.Num())
							{
								if (BoneIndex == -1)
								{
									bGiveUp = TRUE;
								}
								break;
							}
						}
						if (bGiveUp)
						{
							break;
						}
						FVector BonePos = M->GetBoneMatrix(BoneIndex).GetOrigin();		// 0x10B5D830, row 3
						FVector Diff = BonePos - HitLocation;
						FLOAT DistSq = Diff.Y * Diff.Y + Diff.X * Diff.X + Diff.Z * Diff.Z;
						if (BestDist > DistSq)
						{
							BestDist = DistSq;
							BestControl = ControlIndex;
						}
					}
					ControlIndex++;
				}
				while (ControlIndex < DamageSkelControls.Num());

				if (BestControl >= 0)
				{
					UHuxleySkelControl_DamageSpring* Spring = Cast<UHuxleySkelControl_DamageSpring>(DamageSkelControls(BestControl));	// 0x1121D450
					if (Spring)
					{
						Spring->LastHitMomentum = Momentum;		// +0x190
						Spring->LastHitTime = GWorld->GetTimeSeconds();	// +0x19C, 0x10AD2FD0
					}
					UHuxleySkelControl_Damage* Best = DamageSkelControls(BestControl);
					FLOAT Fraction = (FLOAT)((DOUBLE)Damage / (DOUBLE)Best->DamageMax);
					FLOAT Applied = (Fraction < Best->HealthPerc) ? (FLOAT)((DOUBLE)Damage / (DOUBLE)Best->DamageMax) : Best->HealthPerc;
					Best->HealthPerc = Best->HealthPerc - Applied;
					if (DamageSkelControls(BestControl)->HealthPerc <= 0.0f)
					{
						UHuxleySkelControl_Damage* Broken = DamageSkelControls(BestControl);
						Broken->BreakTimer = GWorld->GetTimeSeconds() + Broken->BreakTime;		// +0x11C = now + +0xEC
						Broken->bIsBreaking = TRUE;							// +0x110 bit 1
					}
				}
			}
		}
	}

	if (DamageMorphTargets.Num() > 0)
	{
		USkeletalMesh* SkelMesh = Mesh->SkeletalMesh;
		INT BestMorph = -1;
		INT SocketIndex = 0;
		if (SkelMesh->Sockets.Num() > 0)
		{
			do
			{
				USkeletalMeshSocket* Socket = SkelMesh->Sockets(SocketIndex);
				INT MorphIndex = INDEX_NONE;
				for (INT j = 0; j < DamageMorphTargets.Num(); j++)
				{
					if (Socket->SocketName == DamageMorphTargets(j).InfluenceSocket)		// +0x18
					{
						MorphIndex = j;
						break;
					}
				}
				if (MorphIndex >= 0)
				{
					FVector SocketLoc;
					Mesh->GetSocketWorldLocationAndRotation(Socket->SocketName, SocketLoc, NULL);	// 0x10B61020
					FVector Diff = HitLocation - SocketLoc;
					FLOAT Dist = Diff.Y * Diff.Y + Diff.X * Diff.X + Diff.Z * Diff.Z;
					Dist = appSqrt(Dist);
					if (BestMorph < 0 || BestDist > Dist)
					{
						BestDist = Dist;
						BestMorph = MorphIndex;
					}
				}
				SkelMesh = Mesh->SkeletalMesh;		// reloaded in the exe
				SocketIndex++;
			}
			while (SocketIndex < SkelMesh->Sockets.Num());

			if (BestMorph >= 0)
			{
				INT Remaining = Damage;
				INT Current = BestMorph;
				while (Remaining > 0)
				{
					if (DamageMorphTargets(Current).Health > 0)
					{
						if (DamageMorphTargets(Current).Health > Remaining)
						{
							DamageMorphTargets(Current).Health -= Remaining;
							Remaining = 0;
						}
						else
						{
							Remaining -= DamageMorphTargets(Current).Health;
							DamageMorphTargets(Current).Health = 0;
						}
						if (DamageMorphTargets(Current).Health <= 0)
						{
							eventMorphTargetDestroyed(Current);		// HUXLEYGAME_MorphTargetDestroyed
						}
					}
					AHuxleyVehicle* Default = GetClass()->GetDefaultObject<AHuxleyVehicle>();
					if (DamageMorphTargets(Current).MorphNode)
					{
						FLOAT Weight = (FLOAT)(1.0 - (DOUBLE)DamageMorphTargets(Current).Health / (DOUBLE)Default->DamageMorphTargets(Current).Health);
						DamageMorphTargets(Current).MorphNode->SetNodeWeight(Weight);		// vtable +312
					}
					if (DamageMorphTargets(Current).LinkedMorphNodeName == NAME_None)		// Index 0 and Number 0
					{
						break;
					}
					INT Next = DamageMorphTargets(Current).LinkedMorphNodeIndex;
					if (Next == Current)
					{
						break;
					}
					Current = Next;
				}
			}
		}
		UpdateDamageMaterial();		// vtable +1108
	}
}
