// HuxleyMMOCharacter_03.cpp - huxleymmocharacter.cpp reconstruction, slice 03 (functions idx 111-158 of
// huxleymmocharacter.tags.tsv, 0x1123DE80 - 0x11240F30+, huxleymmocharacter.c lines 3744-6226).
// See HuxleyMMOCharacter_03.NOTES.md for the 48-function table.
//
// 48 functions: 14 are real source and are below (AHuxleyFaceMorphActor, AHuxleyMMOCharacter, AHuxleyCityNPC, AHuxleyCityTransport,
// UHuxleyPlayerMeshDepot, UHuxleyCustomizePresetDepot); 34 are generated (class constructors/destructors, IMPLEMENT_CLASS pieces,
// TDynamicMap / TIndirectArray / TArray template instantiations, the FSkeletalMeshMerge destructor, a ConstructObject<>) and are
// only listed in the NOTES. The virtual slots this slice needs that the header lacks are declared in HuxleyMMOCharacter_03.decls, so
// the definitions that need them sit inside RECOMP_PENDING_DECLS.
//
// AActor virtual slots named here (exe numbering = the reference declaration order + 1 from slot 81 on, which the other modules already
// use: NativePostRenderFor 81, IgnoreBlockingBy 86, Tick 92): Tick 92, Spawned 95, PostBeginPlay 120, performPhysics 122,
// physInterpolating 137. UObject slot 7 = PostLoad.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "UnSkeletalMeshMerge.h"		// FSkeletalMeshMerge (reference engine; exe ctor 0x11962180, DoMerge 0x11963940)
#include "HuxleyMMOCharacter_03.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	AHuxleyFaceMorphActor
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1123DE80 [AHuxleyFaceMorphActor vtable +368, slot 92 = AActor::Tick]  retn 8
//   Never ticks anything: always returns 0 (the face morph actor is driven by script).
UBOOL AHuxleyFaceMorphActor::Tick(FLOAT DeltaTime, ELevelTick TickType)
{
	return FALSE;
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyMMOCharacter
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1123E000 [AHuxleyMMOCharacter vtable +380, slot 95 = AActor::Spawned]  (shared by Battle/Decoy/City characters)
//   AActor::Spawned (0x10B2D280), then, only inside the editor and not in a play-in-editor world, the part components are rebuilt so
//   a freshly placed character shows its meshes.
void AHuxleyMMOCharacter::Spawned()
{
	Super::Spawned();		// 0x10B2D280
	if (GIsEditor)
	{
		if (!GIsPlayInEditorWorld)		// 0x123A6440
		{
			UpdatePartComponents();		// 0x1123CDE0 (HuxleyMMOCharacter_02)
		}
	}
}

// 0x1123E030 [AHuxleyMMOCharacter vtable +28, slot 7 = UObject::PostLoad]  (shared by Battle/Decoy/City characters)
//   AActor::PostLoad (0x10B2EC80), then in the editor (not the game) the part components are rebuilt.
void AHuxleyMMOCharacter::PostLoad()
{
	AActor::PostLoad();		// 0x10B2EC80
	if (GIsEditor && !GIsGame)
	{
		UpdatePartComponents();		// 0x1123CDE0 (tail jump)
	}
}
#endif

// 0x1123FC50 [AHuxleyMMOCharacter::MergeParts]  vtable +1044 (slot 261)   native simulated function MergedMesh MergeParts()
//   Merges the character's seven part meshes (the custom face mesh stands in for the part named Head when there is one) into ONE new
//   skeletal mesh with the engine's FSkeletalMeshMerge, and says which material slots of the merged mesh each part owns.
//   1. Every non-NULL source mesh loses its NULL sockets (Sockets.RemoveItem(NULL)) and is collected.
//   2. A fresh USkeletalMesh (transient package, RF_Transactional) is merged from them (ctor 0x11962180, DoMerge 0x11963940). When the
//      merge fails the NEW mesh is simply abandoned (not destroyed) and an all-zero result is returned.
//   3. PartMaterials: walking LOD 0..NumLODs-1 of the merged mesh, each part's source mesh LOD sections contribute their MaterialIndex;
//      every material index a part has not seen yet gets the next running merged-material number (0,1,2,...) in that part's list.
//   4. Fix-up for the armour part (Parts[1], NOT the custom face mesh): when its first material's name starts with "M_MARK" (case-
//      insensitive) and it owns more than one merged material, its first two entries are swapped.
//   The result is by value (hidden return pointer); bExactMatch is set whenever the merge worked.
FMergedMesh AHuxleyMMOCharacter::MergeParts()
{
	TArray<USkeletalMesh*> SrcMeshes;
	FMergedMesh Result;
	appMemzero(&Result, sizeof(Result));		// the exe zeroes the 0x5C bytes after the vector constructor ran
	TArray<FSkelMeshMergeSectionMapping> ForceSectionMapping;		// stays empty (0x1123F340 is its destructor)

	for (INT PartIndex = 0; PartIndex < 7; PartIndex++)
	{
		USkeletalMesh* SrcMesh;
		if (Parts[PartIndex].Id == FName(TEXT("Head")) && CustomFaceMesh)		// Parts = +0x798 (FPart 24 bytes), CustomFaceMesh = +0xE1C
		{
			SrcMesh = CustomFaceMesh;
		}
		else
		{
			SrcMesh = Parts[PartIndex].Mesh;
		}
		if (SrcMesh)
		{
			USkeletalMeshSocket* NullSocket = NULL;
			SrcMesh->Sockets.RemoveItem(NullSocket);		// Sockets = USkeletalMesh +0xD0, 0x1123B3F0
			SrcMeshes.AddItem(SrcMesh);
		}
	}

	USkeletalMesh* MergedMesh = ConstructObject<USkeletalMesh>(USkeletalMesh::StaticClass());		// 0x1123B7D0: Outer = transient package, flags RF_Transactional
	FSkeletalMeshMerge Merger(MergedMesh, SrcMeshes, ForceSectionMapping);		// 0x11962180
	if (Merger.DoMerge())		// 0x11963940
	{
		Result.bExactMatch = TRUE;
		Result.SkeletalMesh = MergedMesh;

		FPartMaterialsInfo SeenMaterials[7];		// each part's distinct source MaterialIndex list
		appMemzero(SeenMaterials, sizeof(SeenMaterials));		// the generated default ctor leaves TArrayNoInit uninitialised (garbage
		// Data was freed on exit: it once was the mesh depot, which then lost its vtable)
		INT NextMaterialIndex = 0;
		for (INT LODIndex = 0; LODIndex < MergedMesh->LODModels.Num(); LODIndex++)		// LODModels = USkeletalMesh +0xA8, Num +0xAC
		{
			for (INT PartIndex = 0; PartIndex < 7; PartIndex++)
			{
				USkeletalMesh* SrcMesh;
				if (Parts[PartIndex].Id == FName(TEXT("Head")) && CustomFaceMesh)
				{
					SrcMesh = CustomFaceMesh;
				}
				else
				{
					SrcMesh = Parts[PartIndex].Mesh;
				}
				if (SrcMesh && LODIndex < SrcMesh->LODModels.Num())
				{
					FStaticLODModel& LODModel = SrcMesh->LODModels(LODIndex);
					INT NewMaterials = 0;
					for (INT SectionIndex = 0; SectionIndex < LODModel.Sections.Num(); SectionIndex++)		// Sections = first member, 12-byte sections
					{
						const INT OldNum = SeenMaterials[PartIndex].Materials.Num();
						SeenMaterials[PartIndex].Materials.AddUniqueItem((INT)LODModel.Sections(SectionIndex).MaterialIndex);		// WORD at +0
						if (OldNum != SeenMaterials[PartIndex].Materials.Num())
						{
							NewMaterials++;
						}
					}
					for (INT i = 0; i < NewMaterials; i++)
					{
						Result.PartMaterials[PartIndex].Materials.AddUniqueItem(NextMaterialIndex);
						NextMaterialIndex++;
					}
				}
			}
		}

		if (Parts[1].Mesh && HXMMO_SKELMESH_MATERIALS(Parts[1].Mesh).Num() > 1)		// this[494] = Parts[1].Mesh
		{
			FString MarkName(TEXT("M_MARK"));
			FString FirstName = HXMMO_SKELMESH_MATERIALS(Parts[1].Mesh)(0)->GetName();
			const UBOOL bSwap = appStrnicmp(*FirstName, *MarkName, MarkName.Len()) == 0 && Result.PartMaterials[1].Materials.Num() > 1;
			if (bSwap)
			{
				Result.PartMaterials[1].Materials.SwapItems(0, 1);		// UnTemplate.h:1078 check (ArrayNum > A) && (ArrayNum > B)
			}
		}
	}
	return Result;
}

/*-----------------------------------------------------------------------------
	AHuxleyCityNPC
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1123EAF0 [AHuxleyCityNPC vtable +28, slot 7 = UObject::PostLoad]
//   Same body as AHuxleyMMOCharacter::PostLoad: AActor::PostLoad (0x10B2EC80, NOT the character's own override), then in the editor (not
//   the game) the part components are rebuilt.
void AHuxleyCityNPC::PostLoad()
{
	AActor::PostLoad();		// 0x10B2EC80
	if (GIsEditor && !GIsGame)
	{
		UpdatePartComponents();		// 0x1123CDE0 (tail jump)
	}
}

// 0x1123EB20 [AHuxleyCityNPC vtable +56, slot 14 = UObject::PropertyLoaded]  retn 0xC
//   Called by the lazy-load code once one of the NPC's lazy properties arrived. Only when the NPC is not yet loaded and all three
//   pieces are in (Parts: PartLoadInfo.bLoaded, StreamableSequence: SequenceLoadInfo.bLoaded, the Mesh's AnimSets or no Mesh):
//   the NPC is marked mesh-dirty and loaded; the Mesh gets its Owner and re-applies its anim tree template; the line
//   "HuxleyCityNPC OnPropertyLoaded <NPCName>, <sequence name>" is logged; and the StreamableSequence is linked into every non-NULL
//   game sequence of the level (SequenceObjects + NestedSequences, ParentSequence, then slot 101, the 'BeginPlay' of HuxleyGame_20).
//   Last the script event PropertyLoaded runs (Super, generated wrapper 0x109A56A0). When the guard fails the function returns without
//   calling Super, exactly as the exe.
//   Mirror of PropertyUnloaded (HuxleyMMOCharacter_02). QUIRK: the link loop only runs when StreamableSequence is set; the sequence is NOT
//   cleared per pass here, so every game sequence gets it (and the last one stays its ParentSequence).
void AHuxleyCityNPC::PropertyLoaded(FName PropertyName, INT Param)
{
	if (!bLoaded && PartLoadInfo.bLoaded && SequenceLoadInfo.bLoaded && (Mesh == NULL || HXMMO_SKELMESHCOMP_ANIMLOADED(Mesh)))
	{
		bMeshDirty = TRUE;		// +0xCC4 bit 3
		bLoaded = TRUE;
		if (Mesh)
		{
			*(AActor**)((BYTE*)Mesh + 0x54) = this;		// UActorComponent::Owner (+0x54; protected in the reference class)
			Mesh->SetAnimTreeTemplate(Mesh->AnimTreeTemplate);		// 0x10B62640; AnimTreeTemplate = +0x1E0
		}
		GLog->Logf(TEXT("HuxleyCityNPC OnPropertyLoaded %s, %s"), NPCName.GetName(), *StreamableSequence->GetName());		// 0x1096BA00; NPCName = +0x1010, StreamableSequence = +0x104C (not null-checked: the exe calls GetName on it)
		if (StreamableSequence && GetLevel()->GameSequences.Num() > 0)		// GetLevel = 0x10B1A7A0, GameSequences = Level+0xB4
		{
			for (INT SequenceIndex = 0; SequenceIndex < GetLevel()->GameSequences.Num(); SequenceIndex++)
			{
				USequence* GameSequence = GetLevel()->GameSequences(SequenceIndex);
				if (GameSequence)
				{
					USequence* Linked = StreamableSequence;
					GameSequence->SequenceObjects.AddUniqueItem(Linked);		// +0xD4 (0x10AD82B0)
					GameSequence->NestedSequences.AddUniqueItem(StreamableSequence);		// +0xEC (0x10AD3F20)
					StreamableSequence->ParentSequence = GameSequence;		// +0x4C
					HXMMO_SEQUENCE_BEGINPLAY(StreamableSequence);		// vtable +404 (slot 101)
				}
			}
		}
		Port3240_Object_PropertyLoaded(this, PropertyName, Param);		// 0x109A56A0
	}
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyCityTransport
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x112407D0 [AHuxleyCityTransport vtable +488, slot 122 = AActor::performPhysics]  retn 4
//   The transport has no physics of its own: its physics IS the interpolation (vtable +548).
void AHuxleyCityTransport::performPhysics(FLOAT DeltaSeconds)
{
	physInterpolating(DeltaSeconds);		// vtable +548 (slot 137)
}

// 0x1123E060 [AHuxleyCityTransport vtable +548, slot 137 = AActor::physInterpolating]  retn 4
//   After the normal matinee step (Super, with Location temporarily set back to LastLocation and LastLocation refreshed from the result):
//   1. Station bookkeeping: the route matinee's InterpTrackStation key at the matinee Position decides the script events - a key found
//      while bMoving raises EnteredStation(key text) and copies the key's bBackwardRun; no key while not bMoving raises LeftStation.
//   2. Only when the transport was rendered within the last 0.1 s (WorldInfo->TimeSeconds - DeltaTime - LastRenderTime):
//      the facing follows the velocity (speed >= 0.5: Velocity.Rotation(), turned 180 degrees when running backward; slower: the last
//      rotation is kept) and LastRotation is refreshed;
//      with bEnableWheelPlacement every wheel is spun by distance travelled, eased towards its suspension target and pushed to its
//      SkelControlWheel; the first three wheels are traced down from their bones, and when all three hit the vehicle is re-oriented from
//      the three ground points (forward = p0-p1 or p1-p0, side = p0-p2 or p2-p0, depending on the sign of DrawScale3D X / Y) and moved
//      vertically so wheel 0 sits on its ground point.
//   x87 notes: the exe keeps intermediates in registers; floats are stored where the exe stores them (Speed, the rotation values).
//   The compares that the exe makes with ja/jbe also take the unordered (NaN) case on the other side than a plain > / <=, so they are
//   written as negated tests.
void AHuxleyCityTransport::physInterpolating(FLOAT DeltaTime)
{
	Location = LastLocation;		// +0xEC <- +0xB70
	Super::physInterpolating(DeltaTime);		// 0x10BC6560 (AActor::physInterpolating)
	LastLocation = Location;

	UInterpTrack* Track;
	UInterpTrackInst* TrackInst;
	USeqAct_Interp* Interp;
	if (FindInterpTrack(UInterpTrackStation::StaticClass(), Track, TrackInst, Interp))		// 0x1123D160 (HuxleyMMOCharacter_02)
	{
		UInterpTrackStation* StationTrack = Cast<UInterpTrackStation>(Track);		// 0x110DB830
		FStationTrackKey* Key = StationTrack->GetStationKeyAtTime(Interp->Position);		// 0x11170750, Position = +0x110
		if (Key)
		{
			if (bMoving)		// +0xB40 bit 0
			{
				eventEnteredStation(Key->LocalizedText);		// 0x1123CBA0
				bBackwardRun = Key->bBackwardRun;		// bit 1 of +0xB40 <- bit 0 of key +0x14
			}
		}
		else if (!bMoving)
		{
			eventLeftStation();		// 0x112390D0
		}
	}

	// the exe's ja: unordered also skips nothing here -> proceeds, so the test is the negation of '>'
	if (!(WorldInfo->TimeSeconds - DeltaTime - LastRenderTime > 0.1000000014901161))		// WorldInfo = +0xA0, TimeSeconds = +0x2D8, LastRenderTime = +0xAC
	{
		const FLOAT Speed = appSqrt(Velocity.Y * Velocity.Y + Velocity.X * Velocity.X + Velocity.Z * Velocity.Z);		// Velocity = +0x104
		if (!(0.5f > Speed))		// the exe's jbe: speed >= 0.5 (and unordered)
		{
			if (bBackwardRun)
			{
				FRotator FacingRotation = Velocity.Rotation();		// 0x10A19BE0
				FacingRotation.Yaw += 0x8000;
				SetRotation(FacingRotation);		// 0x10BB6DE0 (AActor::SetRotation -> GWorld->MoveActor 0x10B79B80)
			}
			else
			{
				SetRotation(Velocity.Rotation());
			}
		}
		else
		{
			SetRotation(LastRotation);		// +0xB7C
		}
		LastRotation = Rotation;		// +0xB7C <- +0xF8

		if (bEnableWheelPlacement)		// +0xB40 bit 2
		{
			const FLOAT Direction = bBackwardRun ? -1.0f : 1.0f;
			UBOOL bAllWheelsHit = TRUE;
			FVector GroundPoint[3];		// the exe's stack array v67..v75; entries of missed wheels stay unset (and are not used)
			if (Wheels.Num() > 0)		// +0x42C / Num +0x430
			{
				const DOUBLE TravelStep = (DOUBLE)Speed * DeltaTime;
				for (INT WheelIndex = 0; WheelIndex < Wheels.Num(); WheelIndex++)
				{
					USVehicleWheel* vw = Wheels(WheelIndex);
					check(vw);		// HuxleyMMOCharacter.cpp:324

					FLOAT NewRotation = (FLOAT)(TravelStep / vw->WheelRadius * DrawScale * DrawScale3D.X * 57.2957763671875 * Direction + vw->CurrentRotation);		// WheelRadius +0x88, DrawScale +0x14C, DrawScale3D +0x150, CurrentRotation +0x100
					NewRotation = appFmod(NewRotation, 360.0f);
					vw->CurrentRotation = NewRotation;

					USkelControlWheel* Ctrl = Cast<USkelControlWheel>(Mesh->FindSkelControl(vw->SkelControlName));		// 0x10B5DE50, 0x1120FEA0; SkelControlName +0x68
					if (Ctrl)
					{
						const FLOAT Desired = vw->DesiredSuspensionPosition;		// +0xF8
						const FLOAT Current = vw->SuspensionPosition;		// +0xFC
						const FLOAT Delta = Desired - Current;
						const FLOAT SuspSpeed = vw->SuspensionSpeed;		// +0x90
						const FLOAT Step = SuspSpeed * DeltaTime;
						const FLOAT AbsDelta = Abs(Delta);
						if ((DOUBLE)Step > (DOUBLE)AbsDelta || SuspSpeed == 0.0f)
						{
							vw->SuspensionPosition = Desired;
						}
						else if (Delta <= 0.0f)
						{
							vw->SuspensionPosition = (FLOAT)((DOUBLE)Current - (DOUBLE)Step);
						}
						else
						{
							vw->SuspensionPosition = (FLOAT)((DOUBLE)Current + (DOUBLE)Step);
						}
						Ctrl->UpdateWheelControl(vw->SuspensionPosition, vw->CurrentRotation, 0.0f);		// 0x10B49A00
					}

					if (WheelIndex <= 2)
					{
						// trace from the wheel bone, raised by the cylinder height (scaled), down four cylinder heights
						const FLOAT Height = HXMMO_CYLINDER_HEIGHT(CylinderComponent);		// CylinderComponent = APawn +0x35C, CollisionHeight +0x1C8
						const FLOAT OffX = DrawScale3D.X * 0.0f;
						const FLOAT OffY = 0.0f * DrawScale3D.Y;
						const FLOAT OffZ = DrawScale3D.Z * Height;
						const FLOAT ScaledX = OffX * DrawScale;
						const FLOAT ScaledY = OffY * DrawScale;
						const FLOAT ScaledZ = DrawScale * OffZ;
						const FVector BoneLocation = Mesh->GetBoneLocation(vw->BoneName, 0);		// 0x10B5E300; BoneName +0x74
						const FVector Start(BoneLocation.X + ScaledX, BoneLocation.Y + ScaledY, BoneLocation.Z + ScaledZ);
						const FLOAT DownDistance = -HXMMO_CYLINDER_HEIGHT(CylinderComponent) * 4.0f;
						const FVector End(Start.X + 0.0f, Start.Y + 0.0f, Start.Z + DownDistance);
						FCheckResult Hit(1.0f);
						GWorld->SingleLineCheck(Hit, this, End, Start, 8326, FVector(0.f, 0.f, 0.f), NULL);		// 0x10B7BA00, 0x2086
						if (Hit.Time >= 1.0f)
						{
							bAllWheelsHit = FALSE;
						}
						else
						{
							const FVector Span(End.X - Start.X, End.Y - Start.Y, End.Z - Start.Z);
							GroundPoint[WheelIndex] = FVector(Start.X + Span.X * Hit.Time, Start.Y + Span.Y * Hit.Time, Start.Z + Hit.Time * Span.Z);
						}
					}
				}
			}

			if (Wheels.Num() >= 3 && bAllWheelsHit)
			{
				FVector Forward;
				if (DrawScale3D.X <= 0.0f)
				{
					Forward = FVector(GroundPoint[1].X - GroundPoint[0].X, GroundPoint[1].Y - GroundPoint[0].Y, GroundPoint[1].Z - GroundPoint[0].Z);
				}
				else
				{
					Forward = FVector(GroundPoint[0].X - GroundPoint[1].X, GroundPoint[0].Y - GroundPoint[1].Y, GroundPoint[0].Z - GroundPoint[1].Z);
				}
				FVector Side;
				if (DrawScale3D.Y <= 0.0f)
				{
					Side = FVector(GroundPoint[2].X - GroundPoint[0].X, GroundPoint[2].Y - GroundPoint[0].Y, GroundPoint[2].Z - GroundPoint[0].Z);
				}
				else
				{
					Side = FVector(GroundPoint[0].X - GroundPoint[2].X, GroundPoint[0].Y - GroundPoint[2].Y, GroundPoint[0].Z - GroundPoint[2].Z);
				}
				FMatrix BasisMatrix = FMatrix::Identity;		// 0x1235E620
				BasisMatrix.M[0][0] = Forward.X;
				BasisMatrix.M[0][1] = Forward.Y;
				BasisMatrix.M[0][2] = Forward.Z;
				BasisMatrix.M[1][0] = Side.X;
				BasisMatrix.M[1][1] = Side.Y;
				BasisMatrix.M[1][2] = Side.Z;
				BasisMatrix.M[2][0] = Forward.Y * Side.Z - Forward.Z * Side.Y;		// Forward x Side
				BasisMatrix.M[2][1] = Forward.Z * Side.X - Side.Z * Forward.X;
				BasisMatrix.M[2][2] = Side.Y * Forward.X - Forward.Y * Side.X;
				BasisMatrix.RemoveScaling(0.0000000099999999f);		// 0x10957060
				SetRotation(BasisMatrix.Rotator());		// 0x10A1A610, 0x10BB6DE0
				ForceUpdateComponents(FALSE, TRUE);		// vtable +276 (slot 69)

				USVehicleWheel* FirstWheel = Wheels(0);
				const FLOAT RadiusOffset = -FirstWheel->WheelRadius * DrawScale3D.Z * DrawScale;
				const FLOAT TargetZ = Mesh->GetBoneLocation(FirstWheel->BoneName, 0).Z + RadiusOffset;		// 0x10B5E300
				FCheckResult MoveHit(1.0f);
				GWorld->MoveActor(this, FVector(0.f, 0.f, GroundPoint[0].Z - TargetZ), Rotation, 0, MoveHit);		// 0x10B79B80, GWorld = 0x123DA1FC
			}
		}
	}
}

// 0x11240F30 [AHuxleyCityTransport vtable +480, slot 120 = AActor::PostBeginPlay]
//   (NO Super call: the script PostBeginPlay event is not raised from this override.)
//   Gives the transport its own private copy of its route matinee. The level's game sequence is searched for the
//   HuxleySeqAct_TransportInterp whose RouteName equals ours (a second match is an error: check SrcInterp == NULL, line 179). When one
//   exists and has more than one variable link it is duplicated (ConstructObject with the original as template), made looping, started
//   at StartTime and linked into the game sequence together with
//     - a LevelStartup event whose first output feeds the copy (CheckActivate fires it at once, so the copy starts playing),
//     - an Object variable holding this transport, which becomes the copy's only linked variable.
//   The copy loses its RouteName (so it is never matched again). Then LastLocation / LastRotation take the current pose, TransportInterp
//   is set, the actor's spawn-time events are run (0x10B69870) and one OnServerTick brings the matinee to the server clock.
void AHuxleyCityTransport::PostBeginPlay()
{
	USequence* ParentSeq = GWorld->GetGameSequence(GetLevel());		// 0x10B1A7A0, 0x10ACF890 (ecx = GWorld 0x123DA1FC)
	check(ParentSeq);		// HuxleyMMOCharacter.cpp:168

	TArray<USequenceObject*> FoundInterps;
	ParentSeq->FindSeqObjectsByClass(UHuxleySeqAct_TransportInterp::StaticClass(), FoundInterps, TRUE);		// 0x10BAC830
	UHuxleySeqAct_TransportInterp* SrcInterp = NULL;
	for (INT i = 0; i < FoundInterps.Num(); i++)
	{
		UHuxleySeqAct_TransportInterp* Candidate = (UHuxleySeqAct_TransportInterp*)FoundInterps(i);
		if (Candidate->RouteName != NAME_None && Candidate->RouteName == RouteName)		// RouteName: matinee +0x140, transport +0xB50
		{
			check(SrcInterp == NULL);		// HuxleyMMOCharacter.cpp:179
			SrcInterp = Candidate;
		}
	}

	if (SrcInterp && SrcInterp->VariableLinks.Num() > 1)		// USequenceOp VariableLinks Num = +0xAC
	{
		UHuxleySeqAct_TransportInterp* Clone = ConstructObject<UHuxleySeqAct_TransportInterp>(UHuxleySeqAct_TransportInterp::StaticClass(), GetOuter(), NAME_None, RF_Transactional, SrcInterp);		// 0x11240E50; GetOuter = +0x28
		Clone->bLooping = TRUE;		// +0x118 bit 2
		Clone->ParentSequence = ParentSeq;		// +0x4C
		Clone->Position = StartTime;		// +0x110 <- +0xB58
		Clone->RouteName = NAME_None;		// +0x140 / +0x144 zeroed
		ParentSeq->SequenceObjects.AddItem(Clone);		// +0xD4
		Clone->Modify(FALSE);		// UObject vtable +24 (slot 6)

		USeqEvent_LevelStartup* Startup = ConstructObject<USeqEvent_LevelStartup>(USeqEvent_LevelStartup::StaticClass(), GetOuter(), NAME_None, RF_Transactional);		// 0x1123B6F0, class 0x123DBD94 (SeqEvent_LevelStartup, size 260)
		Startup->OnCreated();		// vtable +300 (slot 75, USequenceObject::OnCreated: gives the event its default links)
		Startup->ParentSequence = ParentSeq;
		ParentSeq->SequenceObjects.AddItem(Startup);
		const INT LinkIndex = Startup->OutputLinks(0).Links.Add(1);		// OutputLinks = USequenceOp +0x9C, element = 8 bytes {LinkedOp, InputLinkIdx}
		Startup->OutputLinks(0).Links(LinkIndex).LinkedOp = Clone;
		Startup->OutputLinks(0).Links(LinkIndex).InputLinkIdx = 0;
		Startup->CheckActivate(GWorld->GetWorldInfo(), NULL, FALSE, NULL, FALSE);		// 0x10AD0BF0; vtable +384 (slot 96, USequenceEvent::CheckActivate by its argument list)

		USeqVar_Object* TransportVar = ConstructObject<USeqVar_Object>(USeqVar_Object::StaticClass(), GetOuter(), NAME_None, RF_Transactional);		// 0x10B92740, class 0x123DBD20 (SeqVar_Object, size 152)
		TransportVar->ObjValue = this;		// +0x94
		ParentSeq->SequenceObjects.AddItem(TransportVar);
		TransportVar->ParentSequence = ParentSeq;
		Clone->VariableLinks(0).LinkedVariables.Empty();		// VariableLinks +0xA8, LinkedVariables = link +0x44
		Clone->VariableLinks(0).LinkedVariables.AddItem(TransportVar);

		LastLocation = Location;		// +0xB70 <- +0xEC
		LastRotation = Rotation;		// +0xB7C <- +0xF8
		TransportInterp = Clone;		// +0xB6C
		APawn::PostBeginPlay();		// 0x10B69870 = APawn::PostBeginPlay (AActor::PostBeginPlay + GWorld->AddPawn), called non-virtually
		OnServerTick(WorldInfo->TimeSeconds);		// vtable +1124 (slot 281)
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyPlayerMeshDepot
-----------------------------------------------------------------------------*/

typedef TDynamicMap<FMeshKey, FMeshInfo*> FPlayerMeshMap;		// the reference engine's TDynamicMap, same layout as FDynamicMap_Mirror
typedef TDynamicMap<USkeletalMesh*, FMeshInfo*> FSkelMeshMapType;
typedef TMultiMap<UObject*, FMeshInfo*> FUserMeshMap;

#if RECOMP_PENDING_DECLS
// 0x1123ECB0 [UHuxleyPlayerMeshDepot::ReleaseUnusedMesh]  non-virtual (name is mine)
//   Keeps the cache below its limit: with bUseAutoScaling (+0x90 bit 0) the limit is 4 / 20 / 40 meshes by GHuxleyPlayerMeshQuality
//   (0 / 1 / other), otherwise 40. At or under the limit it returns TRUE without doing anything. Over it, the first entry nobody uses
//   (Users empty) is dropped from PlayerMeshes and SkelMeshMap, its FMeshInfo destroyed and freed, and TRUE returned; when every entry
//   is in use it returns FALSE.
UBOOL UHuxleyPlayerMeshDepot::ReleaseUnusedMesh()
{
	INT MaxMeshes = 40;
	if (bUseAutoScaling)		// +0x90 bit 0
	{
		const INT PlayerMeshQuality = GSystemSettings.DetailMode;		// exe 0x123DA2B4 = GSystemSettings's first data dword (the old GHuxleyPlayerMeshQuality copy was never kept in step)
		if (PlayerMeshQuality)
		{
			MaxMeshes = (PlayerMeshQuality == 1) ? 20 : 40;
		}
		else
		{
			MaxMeshes = 4;
		}
	}
	FPlayerMeshMap& Meshes = *(FPlayerMeshMap*)&PlayerMeshes;		// +0x44; Count = +0x4C
	if (Meshes.Num() <= MaxMeshes)
	{
		return TRUE;
	}
	for (FPlayerMeshMap::TIterator It(Meshes); It; ++It)		// 0x1123B530
	{
		FMeshInfo* Info = It.Value();
		if (Info->Users.Num() == 0)
		{
			It.RemoveCurrent();		// 0x1123A9C0 (RemoveIndex)
			((FSkelMeshMapType*)&SkelMeshMap)->Remove(Info->Mesh.SkeletalMesh);		// +0x60, 0x1123A670
			delete Info;		// ~FMeshInfo 0x1123C280, then GMalloc->Free
			return TRUE;
		}
	}
	return FALSE;
}

// 0x1123F7F0 [UHuxleyPlayerMeshDepot::QueryPlayerMesh]  vtable +284 (slot 71)
//   native function bool QueryPlayerMesh(const out MeshKey MeshType, object User, out MergedMesh Mesh)
//   Looks MeshType up in PlayerMeshes. A hit is an exact match. A miss first tries to make room (ReleaseUnusedMesh); if that freed
//   nothing (the cache is full of used meshes) the first cached entry with the same Tribe and Sex stands in (NOT exact) - any other
//   outcome (room was made, or nothing matches) is FALSE: the caller builds the mesh itself.
//   On success the User is recorded (FMeshInfo.Users unique + UserMeshMap), the merged mesh copied out and bExactMatch set for exact hits.
//   QUIRKS: a default-constructed FMeshKey is built on a miss and never used; an entry whose info is NULL ends the search with FALSE.

UBOOL UHuxleyPlayerMeshDepot::QueryPlayerMesh(const FMeshKey& MeshType, UObject* User, FMergedMesh& Mesh)
{
	FPlayerMeshMap& Meshes = *(FPlayerMeshMap*)&PlayerMeshes;
	FMeshInfo* Info = Meshes.FindRef(MeshType);		// 0x1123A600
	UBOOL bExact = TRUE;
	if (!Info)
	{
		FMeshKey UnusedKey;		// 0x11160C40
		if (!ReleaseUnusedMesh())
		{
			for (FPlayerMeshMap::TIterator It(Meshes); It; ++It)
			{
				if (It.Key().Tribe == MeshType.Tribe && It.Key().Sex == MeshType.Sex)
				{
					Info = It.Value();
					bExact = FALSE;
					if (!Info)
					{
						return FALSE;
					}
					break;
				}
			}
		}
		if (!Info)
		{
			return FALSE;
		}
	}

	if (User)
	{
		Info->Users.AddUniqueItem(User);		// 0x109840D0
		((FUserMeshMap*)&UserMeshMap)->Add(User, Info);		// +0x7C: Rehash when no hash yet (0x1123AE20), then 0x1123C550
	}
	Mesh = Info->Mesh;		// FMergedMesh copy-assign 0x11181620
	if (bExact)
	{
		Mesh.bExactMatch = TRUE;
	}
	return TRUE;
}

// 0x1123F900 [UHuxleyPlayerMeshDepot::SetPlayerMesh]  vtable +288 (slot 72)
//   native function SetPlayerMesh(const out MeshKey MeshType, MergedMesh Mesh, object User)
//   Only for a mesh that has a SkeletalMesh: finds or creates the FMeshInfo for MeshType (a new one is zero-filled, takes Mesh, and is
//   registered in PlayerMeshes by key and in SkelMeshMap by its SkeletalMesh), then records User on it like QueryPlayerMesh does.
//   check(MeshInfo) (line 1076) can never fire; the by-value Mesh copy is destroyed on exit (7 TArray<INT>).
void UHuxleyPlayerMeshDepot::SetPlayerMesh(const FMeshKey& MeshType, FMergedMesh Mesh, UObject* User)
{
	if (Mesh.SkeletalMesh)
	{
		FMeshInfo* Info = ((FPlayerMeshMap*)&PlayerMeshes)->FindRef(MeshType);		// +0x44, 0x1123A600
		if (!Info)
		{
			Info = new FMeshInfo;		// 104 bytes via GMalloc
			appMemzero(Info, sizeof(FMeshInfo));		// 0x1123CB10 = the .uc structcpptext constructor
			Info->Mesh = Mesh;		// 0x11181620
			((FPlayerMeshMap*)&PlayerMeshes)->Set(MeshType, Info);		// 0x1123EE90
			((FSkelMeshMapType*)&SkelMeshMap)->Set(Mesh.SkeletalMesh, Info);		// +0x60, 0x1123F010
		}
		if (User)
		{
			check(Info);		// HuxleyMMOCharacter.cpp:1076 "MeshInfo"
			Info->Users.AddUniqueItem(User);		// 0x109840D0
			((FUserMeshMap*)&UserMeshMap)->Add(User, Info);		// 0x1123AE20 + 0x1123C550
		}
	}
}

// 0x11240480 [UHuxleyPlayerMeshDepot vtable +48, slot 12 = UObject::Serialize]
//   Base serialization, then PlayerMeshes (TDynamicMap<FMeshKey, FMeshInfo*>) through the engine's TDynamicMap archive operator:
//   saving shrinks first (frees the Free pairs), loading rebuilds the hash (0x1123FAD0).
void UHuxleyPlayerMeshDepot::Serialize(FArchive& Ar)
{
	Super::Serialize(Ar);		// UObject::Serialize
	Ar << *(FPlayerMeshMap*)&PlayerMeshes;		// +0x44
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyCustomizePresetDepot
-----------------------------------------------------------------------------*/

// 0x1123FA90 [UHuxleyCustomizePresetDepot::SetPreset]  vtable +276 (slot 69)
//   native function SetPreset(ETribeType InTribe, ESexType InSex, int InPresetID, SkeletalMesh InMesh)
//   Registers (or replaces) the preset's mesh: PresetMeshes.Set(key, mesh), instantiation 0x1123F150.
void UHuxleyCustomizePresetDepot::SetPreset(BYTE InTribe, BYTE InSex, INT InPresetID, USkeletalMesh* InMesh)
{
	typedef TDynamicMap<FPresetKey, USkeletalMesh*> FPresetMap;
	FPresetKey Key;
	Key.Tribe = InTribe;
	Key.Sex = InSex;
	Key.PresetID = InPresetID;
	((FPresetMap*)&PresetMeshes)->Set(Key, InMesh);		// PresetMeshes = +0x44
}
