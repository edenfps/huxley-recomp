// HuxleyMMOCharacter_01.cpp - huxleymmocharacter.cpp reconstruction, slice 01 (functions idx 1-71 of
// huxleymmocharacter.tags.tsv, 0x11238BE0 - 0x1123B3F0, huxleymmocharacter.c lines 1-1892).
// See HuxleyMMOCharacter_01.NOTES.md for the 71-function table.
//
// 71 functions: 15 are real source and are below (UHuxleyTribeItemResource, UHuxleyPlayerMeshDepot, UHuxleyCustomizePresetDepot,
// AHuxleyCityTransport, AHuxleyMMOCharacter, AHuxleyCityCharacter, AHuxleyCityNPC); 56 are generated (IMPLEMENT_CLASS pieces,
// the FMeshKey structcpptext operators, an event wrapper, TArray / TDynamicMap / TMultiMap template instantiations, a Cast<>)
// and are only listed in the NOTES. The unnamed virtuals this slice needs are declared in HuxleyMMOCharacter_01.decls, so the
// definitions that need them sit inside RECOMP_PENDING_DECLS.
//
// AActor virtual slots proven here (numbers from the exe's own overrides, names from the reference declaration order, which
// matches: setPhysics 121 (+484), performPhysics 122, physProjectile 123, BoundProjectileVelocity 124, processHitWall 125,
// processLanded 126, physFalling 127 (+508), physWalking 128 (+512), physicsRotation 129, FindSlopeRotation 130,
// GetNetBuoyancy 131, SmoothHitWall 132, stepUp 133, ShrinkCollision 134, GrowCollision 135, MoveWithInterpMoveTrack 136,
// physInterpolating 137 (+548)).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyMMOCharacter_01.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	UHuxleyTribeItemResource
	A resource that counts how many instances are loaded in one process-wide counter (0x123F137C).
-----------------------------------------------------------------------------*/

static INT LoadedCount = 0;		// 0x123F137C   (file-static / class-static of UHuxleyTribeItemResource; touched only by this slice)

// 0x11238BE0 [UHuxleyTribeItemResource::UnloadObject]  vtable +288 (slot 72)
//   Drops the three resource pointers (they are lazy-loaded, so only the references are cleared) and the Super (0x11141A40)
//   clears bLoaded. The counter is only decremented when the object was loaded.
void UHuxleyTribeItemResource::UnloadObject()
{
	if (bLoaded)
	{
		--LoadedCount;
		check(LoadedCount >= 0);		// HuxleyMMOCharacter.cpp:935
	}
	IconTexture = NULL;		// +0x94
	SkelMesh = NULL;		// +0xA8
	Material = NULL;		// +0xAC
	Super::UnloadObject();	// 0x11141A40
}

#if RECOMP_PENDING_DECLS
// 0x11238C70 [UHuxleyTribeItemResource vtable +292, slot 73 = UHuxleyLazyLoadObject::ObjectLoaded (name is a guess, see HuxleyGame_11)]
void UHuxleyTribeItemResource::ObjectLoaded()
{
	Super::ObjectLoaded();		// 0x1115D6B0: sets bLoaded and fires the OnObjectLoaded delegate
	++LoadedCount;
}
#endif

// 0x11238C80 [UHuxleyTribeItemResource::GetLoadedCount]  vtable +296 (slot 74)
INT UHuxleyTribeItemResource::GetLoadedCount()
{
	return LoadedCount;
}

#if RECOMP_PENDING_DECLS
// 0x11238C90 [UHuxleyTribeItemResource vtable +44, slot 11 = UObject::FinishDestroy]
//   Same bookkeeping as UnloadObject: an object destroyed while loaded gives its count back.
void UHuxleyTribeItemResource::FinishDestroy()
{
	if (bLoaded)
	{
		--LoadedCount;
		check(LoadedCount >= 0);		// HuxleyMMOCharacter.cpp:961
	}
	Super::FinishDestroy();		// 0x111419F0
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyPlayerMeshDepot
-----------------------------------------------------------------------------*/

// 0x11238D40 [UHuxleyPlayerMeshDepot::Init]  vtable +276 (slot 69)   native void Init()
//   Empty body (the exe's identical-COMDAT empty function; tags call it 'empty').
void UHuxleyPlayerMeshDepot::Init()
{
}

// 0x1123B360 [UHuxleyPlayerMeshDepot::MarkMeshUnused]  vtable +296 (slot 74)   native function MarkMeshUnused(SkeletalMesh SkelMesh, object User)
//   Looks SkelMesh up in SkelMeshMap (TDynamicMap<USkeletalMesh*, FMeshInfo*>, the bucket is the mesh's object index &
//   (HashSize-1)) and removes User from that FMeshInfo's Users list (TArray<UObject*>::RemoveItem 0x10AE6D50).
//   Nothing happens when the map is empty, the mesh is not in it, its info is NULL or User is NULL.

void UHuxleyPlayerMeshDepot::MarkMeshUnused(USkeletalMesh* SkelMesh, UObject* User)
{
	typedef TDynamicMap<USkeletalMesh*, FMeshInfo*> FSkelMeshMap;		// the reference engine's TDynamicMap, same layout as FDynamicMap_Mirror
	FMeshInfo* Info = ((FSkelMeshMap*)&SkelMeshMap)->FindRef(SkelMesh);		// SkelMeshMap = +0x60
	if (Info && User)
	{
		Info->Users.RemoveItem(User);		// FMeshInfo.Users is its first member
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyCustomizePresetDepot
-----------------------------------------------------------------------------*/

// 0x1123B3C0 [UHuxleyCustomizePresetDepot::GetPreset]  vtable +280 (slot 70)   native SkeletalMesh GetPreset(ETribeType InTribe, ESexType InSex, int InPresetID)
//   FindRef on PresetMeshes (TDynamicMap<FPresetKey, USkeletalMesh*>, instantiation 0x1123A720; hash =
//   PresetID + ((Sex + 16*Tribe) << 24)); NULL when there is no such preset.
USkeletalMesh* UHuxleyCustomizePresetDepot::GetPreset(BYTE InTribe, BYTE InSex, INT InPresetID)
{
	typedef TDynamicMap<FPresetKey, USkeletalMesh*> FPresetMap;
	FPresetKey Key;
	Key.Tribe = InTribe;
	Key.Sex = InSex;
	Key.PresetID = InPresetID;
	return ((FPresetMap*)&PresetMeshes)->FindRef(Key);		// PresetMeshes = +0x44
}

/*-----------------------------------------------------------------------------
	AHuxleyCityTransport
-----------------------------------------------------------------------------*/

// 0x112398A0 [AHuxleyCityTransport::OnServerTick]  vtable +1124 (slot 281)   native function OnServerTick(float Tick)
//   Keeps the client's route matinee (TransportInterp) in step with the server clock: the wanted position is
//   (PlayRate * Tick + StartTime) wrapped into the matinee length. A matinee that is not playing yet is started at that
//   position (bForceStartPos + ForceStartPosition); a playing one that has drifted more than one second is snapped to the
//   wanted position minus 0.1 and told to step 0.1 s (physInterpolating, slot 137).
void AHuxleyCityTransport::OnServerTick(FLOAT Tick)
{
	if (TransportInterp)		// +0xB6C
	{
		UInterpData* Data = TransportInterp->FindInterpDataFromVariable();		// 0x10E038C0 (first variable link's InterpData)
		if (Data)
		{
			const FLOAT Length = Data->InterpLength;		// +0x94
			FLOAT NewPosition = TransportInterp->PlayRate * Tick + StartTime;		// PlayRate +0x10C, StartTime +0xB58
			NewPosition = appFmod(NewPosition, Length);
			if (TransportInterp->bIsPlaying)		// bit 0 of +0x118
			{
				const FLOAT Drift = Abs(TransportInterp->Position - NewPosition);		// Position +0x110
				if (Drift > 1.0f)
				{
					TransportInterp->Position = appFmod(NewPosition - 0.1f, Length);		// the exe subtracts the double 0.1f, then stores a float
					physInterpolating(0.1f);		// vtable +548 (slot 137)
				}
			}
			else
			{
				TransportInterp->bForceStartPos = TRUE;		// bit 8 of +0x118
				TransportInterp->Position = NewPosition;
				TransportInterp->ForceStartPosition = NewPosition;		// +0x114
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyMMOCharacter
-----------------------------------------------------------------------------*/

// 0x112399B0 [AHuxleyMMOCharacter::SeparateParts]  vtable +1048 (slot 262)   native void SeparateParts()
//   Undoes the merged mesh: for each of the 7 Parts the head goes back onto the pawn's Mesh and the overlay mesh (the custom
//   face mesh when there is one, else the part's own mesh); every other part's component is attached again if it was detached.
//   QUIRK: OverlayMesh (+0x534) is dereferenced without a null check.
void AHuxleyMMOCharacter::SeparateParts()
{
	for (INT PartIndex = 0; PartIndex < 7; PartIndex++)
	{
		if (Parts[PartIndex].Id == FName(TEXT("Head")))		// Parts = +0x798, FPart 24 bytes
		{
			if (CustomFaceMesh)		// +0xE1C
			{
				Mesh->SetSkeletalMesh(CustomFaceMesh, FALSE);			// 0x10B621C0, Mesh = APawn +0x358
				OverlayMesh->SetSkeletalMesh(CustomFaceMesh, FALSE);	// the exe re-reads CustomFaceMesh here
			}
			else
			{
				Mesh->SetSkeletalMesh(Parts[PartIndex].Mesh, FALSE);
				OverlayMesh->SetSkeletalMesh(Parts[PartIndex].Mesh, FALSE);
			}
		}
		else
		{
			USkeletalMeshComponent* PartComp = Parts[PartIndex].MeshComp;		// +0x10 in FPart
			if (PartComp && !PartComp->IsAttached())		// UActorComponent bAttached = bit 0 of +0x58
			{
				AttachComponent(PartComp);		// 0x10BBEB00
			}
		}
	}
}

// 0x11239A50 [AHuxleyMMOCharacter::ChangeSkinData]  vtable +1060 (slot 265)   native void ChangeSkinData()
//   Re-applies the custom face mesh to the pawn's Mesh after clearing its bForceCPUSkinning flag. Only the Parts entry named
//   Head triggers it (once per such entry). QUIRK: CustomFaceMesh (+0xE1C) is dereferenced without a null check.
void AHuxleyMMOCharacter::ChangeSkinData()
{
	for (INT PartIndex = 0; PartIndex < 7; PartIndex++)
	{
		if (Parts[PartIndex].Id == FName(TEXT("Head")))
		{
			CustomFaceMesh->bForceCPUSkinning = 0;		// USkeletalMesh.bForceCPUSkinning (3240 +0x10C bit 3)
			Mesh->SetSkeletalMesh(CustomFaceMesh, FALSE);		// 0x10B621C0
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyCityCharacter
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11239D80 [AHuxleyCityCharacter vtable +508, slot 127 = AActor::physFalling]  retn 8
//   A city pawn only really falls when there is ground below it: trace 50000 units straight down (flags 0x20DF, extent
//   (1,1,1)); a hit lets the normal falling physics run (Super = AHuxleyPawn 0x1122E950), no hit puts the pawn back to
//   PHYS_Walking (setPhysics, slot 121) instead of letting it fall out of the map.
void AHuxleyCityCharacter::physFalling(FLOAT deltaTime, INT Iterations)
{
	FCheckResult Hit(1.0f);
	const FVector Start = Location;
	const FVector End = Location + FVector(0.f, 0.f, -50000.f);		// the exe adds 0.0 to X and Y and subtracts 50000 from Z
	GWorld->SingleLineCheck(Hit, this, End, Start, 0x20DF, FVector(1.f, 1.f, 1.f), NULL);		// 0x10B7BA00, 0x20DF = 8415
	if (Hit.Time < 1.0f)
	{
		Super::physFalling(deltaTime, Iterations);		// 0x1122E950
	}
	else
	{
		setPhysics(PHYS_Walking, NULL, FVector(0.f, 0.f, 1.f));		// vtable +484 (slot 121)
	}
}

// 0x11239EC0 [AHuxleyCityCharacter vtable +512, slot 128 = AActor::physWalking]  retn 8
//   A city pawn with no velocity and no acceleration skips the walking physics entirely; otherwise Super (AHuxleyCharacter
//   0x112322B0). The zero vector is a function-local static (init-guard bit at 0x123F1394, three floats 0x123F1388..90).
//   Float compares are the exe's: an unordered (NaN) component counts as "not zero" and runs the Super.
void AHuxleyCityCharacter::physWalking(FLOAT deltaTime, INT Iterations)
{
	static FVector ZeroVec(0.f, 0.f, 0.f);		// 0x123F1388
	if (Velocity.X == ZeroVec.X && Velocity.Y == ZeroVec.Y && Velocity.Z == ZeroVec.Z
		&& Acceleration.X == ZeroVec.X && Acceleration.Y == ZeroVec.Y && Acceleration.Z == ZeroVec.Z)		// Velocity +0x104, Acceleration +0x110
	{
		return;
	}
	Super::physWalking(deltaTime, Iterations);		// 0x112322B0
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyCityNPC
-----------------------------------------------------------------------------*/

// 0x11239FC0 [AHuxleyCityNPC: StreamableActorInterface vtable slot 0]  retn 0xC
//   The interface subobject lives at actor+0x100C (this - 4108 reaches the actor), so this is not a member of the object
//   and is written as a free function on the actor (InterfaceThis = actor + 0x100C is the exe's `this`). Stack args:
//   (INT unused, FVector* ViewLocation, FRotator* ViewRotation). The function name is a guess.
//   Distance streaming for the NPC's lazy-loaded data: only when nobody holds a load request (LoadRequestors empty).
//   Farther than StreamingDistance (or an unordered compare) -> Unload(); else Load(TRUE) and, once the part load has a request
//   in flight (PartLoadInfo.LoadObject), set that request's priority from distance and view direction:
//   (CylinderHeight*100 / Dist) * (cos + 1.5) * 2, truncated to INT (so nearer and more centred NPCs load first).
// PORT3240: now the real IStreamableActorInterface override (the engine calls it through Port3240_streamable.cpp); the exe's
// interface-this adjustment (actor + 0x100C) is done by the compiler. Viewer (the exe's first stack argument) is unused.
void AHuxleyCityNPC::UpdateStreaming(APlayerController* Viewer, const FVector& ViewLocationRef, const FRotator& ViewRotationRef)
{
	AHuxleyCityNPC* NPC = this;
	const FVector* ViewLocation = &ViewLocationRef;
	const FRotator* ViewRotation = &ViewRotationRef;
	if (NPC->LoadRequestors.Num() <= 0)		// +0x1058
	{
		FVector Delta;
		Delta.X = NPC->Location.X - ViewLocation->X;
		Delta.Y = NPC->Location.Y - ViewLocation->Y;
		Delta.Z = NPC->Location.Z - ViewLocation->Z;
		const FLOAT DistSq = Delta.X * Delta.X + Delta.Y * Delta.Y + Delta.Z * Delta.Z;
		const FLOAT Dist = appSqrt(DistSq);
		if (!(NPC->StreamingDistance > Dist))		// +0x1030; the exe's jbe also takes the unordered case
		{
			NPC->Unload();		// vtable +1072 (slot 268)
		}
		else
		{
			NPC->Load(TRUE);		// vtable +1068 (slot 267)
			if (NPC->PartLoadInfo.LoadObject)		// +0x780
			{
				const FVector Dir = ViewRotation->Vector();		// 0x10A1D7C0
				const FLOAT Dot = Dir.Y * Delta.Y + Dir.X * Delta.X + Dir.Z * Delta.Z;
				const DOUBLE Scale = HXMMO_CYLINDER_HEIGHT(NPC->CylinderComponent) * 100.0;		// CylinderComponent = APawn +0x35C
				const DOUBLE Weight = Scale / Dist * (Dot / Dist + 1.5);
				HxAsyncLoadManager_SetPriority(&GLazyLoadAsyncManager, NULL, NPC->PartLoadInfo.LoadObject, (INT)(Weight + Weight));		// 0x109D0150
			}
		}
	}
}

#if RECOMP_PENDING_DECLS
// 0x1123A0F0 [AHuxleyCityNPC::Load]  vtable +1068 (slot 267)   native function Load(bool bAsync)
//   Game only, and only when not already loaded (bLoaded = bit 0 of +0x1050). If the pawn's three lazy parts are all in
//   (Parts: PartLoadInfo.bLoaded, StreamableSequence: SequenceLoadInfo.bLoaded, AnimSets: the Mesh's AnimLoadInfo.bLoaded, or no
//   Mesh) the script is told through slot 14 (+56, PropertyLoaded(None, 0)); otherwise each missing lazy property is requested
//   inside a BeginBatch/EndBatch bracket on the async manager.
void AHuxleyCityNPC::Load(UBOOL bAsync)
{
	if (GIsGame && !bLoaded)
	{
		if (PartLoadInfo.bLoaded && SequenceLoadInfo.bLoaded && (Mesh == NULL || HXMMO_SKELMESHCOMP_ANIMLOADED(Mesh)))
		{
			PropertyLoaded(FName(NAME_None), 0);		// vtable +56 (slot 14)
		}
		else
		{
			HxAsyncLoadManager_BeginBatch(&GLazyLoadAsyncManager, NULL);		// 0x109D01D0
			Port3240_Object_LoadLazyLoadable(this, FName(TEXT("Parts")), bAsync, this, 0);		// 0x109ACC80
			if (Mesh)
			{
				Port3240_Object_LoadLazyLoadable(Mesh, FName(TEXT("AnimSets")), bAsync, this, 0);
			}
			Port3240_Object_LoadLazyLoadable(this, FName(TEXT("StreamableSequence")), bAsync, this, 0);
			HxAsyncLoadManager_EndBatch(&GLazyLoadAsyncManager, NULL);		// 0x109D01E0
		}
	}
}
#endif

// 0x1123B280 [AHuxleyCityNPC vtable +324, slot 81 = AActor::NativePostRenderFor]  retn 0x20
//   Posts the script event PostRenderFor (generated wrapper 0x10B11220) when the NPC is in front of the camera, the viewer is
//   a local player who can see it (or the actor ignores visibility: bPostRenderIfNotVisible) and bShowOnHud is set.
//   NOTE bShowOnHud is read at the exe's offset (+0x10A0 bit 1), not the header's.
void AHuxleyCityNPC::NativePostRenderFor(APlayerController* PC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir)
{
	FVector ToActor;
	ToActor.X = Location.X - CameraPosition.X;
	ToActor.Y = Location.Y - CameraPosition.Y;
	ToActor.Z = Location.Z - CameraPosition.Z;
	const FLOAT Facing = CameraDir.Y * ToActor.Y + ToActor.X * CameraDir.X + CameraDir.Z * ToActor.Z;
	if (Facing > 0.0f && PC)
	{
		ULocalPlayer* LP = Cast<ULocalPlayer>(PC->Player);		// 0x10B14FF0
		if (LP && (bPostRenderIfNotVisible || LP->GetActorVisibility(this)) && HXMMO_CITYNPC_SHOWONHUD(this))		// 0x10B36CE0
		{
			eventPostRenderFor(PC, Canvas, CameraPosition, CameraDir);		// 0x10B11220
		}
	}
}
