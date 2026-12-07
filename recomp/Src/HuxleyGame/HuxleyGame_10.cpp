// HuxleyGame_10.cpp - huxleygame.cpp reconstruction, slice 10 (functions idx 760-838 of huxleygame.tags.tsv,
// 0x111597C0 - 0x1115C520, huxleygame.c lines 17934-19753). See HuxleyGame_10.NOTES.md for the full 79-function table.
//
// 72 of the 79 functions are compiler-generated IMPLEMENT_CLASS pieces (HasUniqueStaticConfigName, HasParentClassChanged,
// InitializePrivateStaticClass<Class>) and are only listed in the NOTES. The 7 real functions are below. None of them
// is declared by the generated headers (they are unnamed vtable overrides), so they are in RECOMP_PENDING_DECLS
// together with HuxleyGame_10.decls.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	AHuxleyGameReplicationInfo  (also AHuxleyMultiGameReplicationInfo, AHuxleyRadarDomGRI: same vtable slot)
-----------------------------------------------------------------------------*/

// 0x1115BBA0 [AHuxleyGameReplicationInfo::FinishDestroy]  vtable +44 (slot 11) of AHuxleyGameReplicationInfo,
//   AHuxleyMultiGameReplicationInfo and AHuxleyRadarDomGRI (the last two inherit it).
//   (IDA shows __cdecl(a1, a2) with ecx lost; FinishDestroy takes no arguments - the tail jump is UObject::FinishDestroy
//   at 0x1099FE80, which has no parameters.) Unloads every package the GRI fully loaded, then the base class.
//   The exe passes the ADDRESS of each array element to UnloadPackage (vtable +796, slot 199), i.e. the parameter is
//   `const FString&`, not the by-value FString the generated header declares - see the .decls.
void AHuxleyGameReplicationInfo::FinishDestroy()
{
	for (INT i = 0; i < PackagesToFullyLoad.Num(); i++)
	{
		UnloadPackage(PackagesToFullyLoad(i));
	}
	Super::FinishDestroy();
}

/*-----------------------------------------------------------------------------
	AHuxleyMiniMapActor
-----------------------------------------------------------------------------*/

// 0x1115BBE0 [AHuxleyMiniMapActor::PostEditChange]  vtable +88 (slot 22) = AActor::PostEditChange(UProperty*)
//   (IDA: __thiscall(this, a2); base = AActor::PostEditChange at 0x10B2EEE0). Editor only: re-applies the map size to the
//   widget mesh and re-binds the minimap texture on the widget material.
//   StaticMeshComponent->Scale3D is at comp+0x1AC (X +0x1AC, Y +0x1B0, Z +0x1B4 in the exe): Y = WorldSizeY/320,
//   Z = WorldSizeX/320 (the plane mesh is rotated, so world X drives the mesh Z axis).
void AHuxleyMiniMapActor::PostEditChange(UProperty* PropertyThatChanged)
{
	StaticMeshComponent->Scale3D.Z = WorldSizeX / 320.0f;
	StaticMeshComponent->Scale3D.Y = WorldSizeY / 320.0f;
	// comp+0xFC bit 3. In the 490 header the bits of UPrimitiveComponent's first bitfield dword run
	// bUseViewOwnerDepthPriorityGroup, bAllowCullDistanceVolume, HiddenGame (bit 2 = the 0x4 test in 0x1115BE20), HiddenEditor.
	StaticMeshComponent->HiddenEditor = !ShowEditorWidget;
	// FName(L"Texture", FNAME_Add, TRUE); the call goes through vtable +400 of UMaterialInstanceConstant.
	WidgetMaterial->SetTextureParameterValue(FName(TEXT("Texture")), MiniMapTexture);
	StaticMeshComponent->Materials(0) = WidgetMaterial;
	Super::PostEditChange(PropertyThatChanged);
}

// 0x1115BCB0 [AHuxleyMiniMapActor::EditorApplyScale]  vtable +360 (slot 90) = AActor::EditorApplyScale
//   (IDA: __thiscall(this, a2, a3, a4, a5, a6, a7), ret 0x18 = six arguments; a3 is the FMatrix& as a pointer).
//   Unlike AActor::EditorApplyScale this does not touch Location (PivotLocation is ignored) and does not leave the
//   scale in DrawScale3D: X and Y are folded into the stored map size and DrawScale3D is reset to (1,1,1).
void AHuxleyMiniMapActor::EditorApplyScale(const FVector& DeltaScale, const FMatrix& ScaleMatrix, const FVector* PivotLocation, UBOOL bAltDown, UBOOL bShiftDown, UBOOL bCtrlDown)
{
	// DrawScale3D += ScaleMatrix.TransformFVector(DrawScale3D)   (x*row0 + y*row1 + z*row2 + row3)
	DrawScale3D += ScaleMatrix.TransformFVector(DrawScale3D);

	WorldSizeX *= DrawScale3D.X;
	WorldSizeY *= DrawScale3D.Y;
	DrawScale3D.X = 1.0f;
	DrawScale3D.Y = 1.0f;
	DrawScale3D.Z = 1.0f;

	StaticMeshComponent->Scale3D.Z = WorldSizeX / 320.0f;
	StaticMeshComponent->Scale3D.Y = WorldSizeY / 320.0f;

	// GCallbackEvent vtable +28 (Send), argument 24 (CALLBACK_UpdateUI in the 490 enum; the 3240 enum value is 24).
	GCallbackEvent->Send(CALLBACK_UpdateUI);
}

/*-----------------------------------------------------------------------------
	AHuxleyPickupFactory  (AHuxleyItemPickupFactory, AHuxleyWeaponAmmoChargerBase, AHuxleyLunaritesTransporterBase inherit it)
-----------------------------------------------------------------------------*/

// 0x1115BE20 [AHuxleyPickupFactory::TickSpecial]  vtable +444 (slot 111) = AActor::TickSpecial(FLOAT)
//   (AActor's slot 111 is the empty `ret 4` at 0x10AEF0D0 = nullsub_13; the exe still calls it first, so Super::TickSpecial.)
//   Spins and bobs the pickup mesh, but only while the pickup was rendered within the last 0.2 s.
//   this+0x2B0 is APickupFactory::PickupMesh (the generated header puts AHuxleyPickupFactory's first member at +0x2BC,
//   after PickupMesh/ReplacementFactory/OriginalFactory). *this+0xAC is AActor::LastRenderTime (the 490 header has
//   CreationTime and LastRenderTime adjacent; which of the two sits at +0xAC is a guess from the logic).
void AHuxleyPickupFactory::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds);

	if (bUpdatingPickup && PickupMesh != NULL && !PickupMesh->HiddenGame
		&& (WorldInfo->TimeSeconds - LastRenderTime) < 0.2f)
	{
		if (bRotatingPickup)
		{
			PickupMesh->Rotation.Yaw += appRound(YawRotationRate * DeltaSeconds);	// cvtss2si at 0x1115BE9F: round to nearest

			// Re-derive the mesh translation from the pivot offset in the rotated frame, keeping the current height.
			// (exe: FRotationMatrix at 0x10957170 on PickupMesh->Rotation; rows 0 and 1 are the X and Y axes.)
			const FRotationMatrix RotMatrix(PickupMesh->Rotation);
			const FVector XAxis(RotMatrix.M[0][0], RotMatrix.M[0][1], RotMatrix.M[0][2]);
			const FVector YAxis(RotMatrix.M[1][0], RotMatrix.M[1][1], RotMatrix.M[1][2]);
			const FLOAT OldHeight = PickupMesh->Translation.Z;
			const FVector PivotY = YAxis * PivotTranslation.Y;
			const FVector PivotX = XAxis * PivotTranslation.X;
			const FVector Sum = PivotY + PivotX;
			PickupMesh->Translation.X = Sum.X + 0.0f;
			PickupMesh->Translation.Y = Sum.Y + 0.0f;
			PickupMesh->Translation.Z = Sum.Z + OldHeight;
		}

		if (bFloatingPickup)
		{
			BobTimer += DeltaSeconds;
			// the exe calls the CRT sin() (_CIsin) on the float product, not appSin
			PickupMesh->Translation.Z = (FLOAT)sin(BobTimer * BobSpeed) * BobOffset + BobBaseOffset;
		}

		// 0x10BC5360: sets a dirty flag on the component and, if it is attached, queues the transform update.
		PickupMesh->BeginDeferredUpdateTransform();
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyVehicleFactory  (AHuxleyVehicleFactory_TrackTurretBase inherits it)
-----------------------------------------------------------------------------*/

// 0x1115C030 [AHuxleyVehicleFactory::TickSpecial]  vtable +444 (slot 111) = AActor::TickSpecial(FLOAT)
//   The tags call this an event-wrapper; it is a real override with the generated eventSpawnVehicle() inlined
//   (FindFunctionChecked(HUXLEYGAME_SpawnVehicle) + ProcessEvent via vtable +244). Counts the respawn timer down.
void AHuxleyVehicleFactory::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds);

	if (RespawnProgress > 0.0f)
	{
		RespawnProgress -= RespawnRateModifier * DeltaSeconds;
		if (RespawnProgress <= 0.0f)
		{
			eventSpawnVehicle();
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyCarriedObject  (AHuxleyCTFFlag inherits it)
-----------------------------------------------------------------------------*/

// 0x1115C350 [AHuxleyCarriedObject::PostNetReceiveBase]  vtable +396 (slot 99) = AActor::PostNetReceiveBase(AActor*)
//   (base at 0x10B13710: compares Base (+0x6C) with NewBase and rebases through SetBase, vtable +432; ends with
//   bJustTeleported = 0 = `*(this+0x80) &= ~0x10000000`, which is the same bit this override clears).
//   When the new base is a pawn that is not already the base, tell the pawn it now holds the flag/object.
//   The pawn is fetched through vtable +720 on NewBase: GetAPawn() (guess; GetPlayerPawn is the other candidate with the
//   same shape). dword_123F1320 is AHuxleyPawn::StaticClass(); 0x1114A8D0 is AHuxleyPawn::eventHoldGameObject.
void AHuxleyCarriedObject::PostNetReceiveBase(AActor* NewBase)
{
	APawn* BasePawn = NewBase ? NewBase->GetAPawn() : NULL;
	if (BasePawn == NULL)
	{
		Super::PostNetReceiveBase(NewBase);
		return;
	}

	if (NewBase != Base)
	{
		if (BasePawn->IsA(AHuxleyPawn::StaticClass()))
		{
			((AHuxleyPawn*)BasePawn)->eventHoldGameObject(this);
		}
	}
	bJustTeleported = 0;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqCond_SignalFilter
-----------------------------------------------------------------------------*/

// 0x1115C520 [UHuxleySeqCond_SignalFilter::Activated]  vtable +348 (slot 87) = USequenceOp::Activated()
//   (slot 86 +344 is USequenceOp::UpdateOp, an `mov eax,1; retn 4` stub, so 87 is the next one: Activated.)
//   Input 0 is the reset input. Inputs 1..InputCount each latch their entry in Signals when impulsed.
//   Output 0 ("All") fires once every Signals entry is latched; output 1 ("Any") fires when this activation latched one.
//   The exe indexes the arrays with no bounds check (raw data pointers); operator() is used here.
void UHuxleySeqCond_SignalFilter::Activated()
{
	if (InputLinks(0).bHasImpulse)
	{
		for (INT i = 0; i < InputCount; i++)
		{
			Signals(i) = 0;
		}
	}
	else
	{
		UBOOL bAny = FALSE;
		for (INT i = 0; i < InputCount; i++)
		{
			if (InputLinks(i + 1).bHasImpulse)
			{
				bAny = TRUE;
				Signals(i) = 1;
			}
		}

		UBOOL bAll = TRUE;
		for (INT i = 0; i < InputCount; i++)
		{
			if (!Signals(i))
			{
				bAll = FALSE;
			}
		}

		if (bAll)
		{
			OutputLinks(0).bHasImpulse = TRUE;
		}
		if (bAny)
		{
			OutputLinks(1).bHasImpulse = TRUE;
		}
	}
}

#endif // RECOMP_PENDING_DECLS
