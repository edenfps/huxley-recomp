// HuxleyMMOCharacter_02.cpp - huxleymmocharacter.cpp reconstruction, slice 02 (functions idx 72-110 of
// huxleymmocharacter.tags.tsv, 0x1123B4A0 - 0x1123DE10, huxleymmocharacter.c lines 1893-3743).
// See HuxleyMMOCharacter_02.NOTES.md for the 39-function table.
//
// 39 functions: 9 are real source and are below (UHuxleyPlayerMeshDepot x3, AHuxleyCityNPC x2, AHuxleyMMOCharacter x2,
// AHuxleyCityTransport x1, CopyCustomMesh); 30 are generated (TArray / TDynamicMap / TMultiMap template instantiations,
// ConstructObject<> / Cast<> templates, struct ctor/dtor/serializers, dtors, an event wrapper, IMPLEMENT_CLASS) and are only
// listed in the NOTES.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyMMOCharacter_02.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	AHuxleyMMOCharacter
-----------------------------------------------------------------------------*/

// 0x1123BDE0 [AHuxleyMMOCharacter::CopyCustomMesh]  vtable +1056 (slot 264)   native function CopyCustomMesh(SkeletalMesh SrcMesh, out SkeletalMesh DstMesh, string stName)
//   Duplicates SrcMesh into this actor (outer = this) under the name "<SrcMesh name>/_Cus" and hands the copy back through
//   DstMesh. QUIRKS: stName (the third parameter, retn 0Ch) is never read; the name is built with FString::operator* (0x1090B4F0),
//   the path-append operator, so it carries a '/'; DstMesh is left untouched when the duplication fails. The flag mask is
//   ~(RF_RootSet | RF_DisregardForGC) (the pushed qword is 0xFFFFFF7FFFFFBFFF), no destination class, no archetype migration.
//   The result goes through the Cast<USkeletalMesh> helper 0x1123AF40 (NULL-safe).
void AHuxleyMMOCharacter::CopyCustomMesh(USkeletalMesh* SrcMesh, USkeletalMesh*& DstMesh, const FString& stName)
{
	FString NewName = SrcMesh->GetName() * TEXT("_Cus");
	UObject* Duplicate = UObject::StaticDuplicateObject(SrcMesh, SrcMesh, this, *NewName, ~(RF_RootSet | RF_DisregardForGC), NULL, FALSE);		// 0x109B44A0
	if (Duplicate)
	{
		DstMesh = Cast<USkeletalMesh>(Duplicate);
	}
}

#if RECOMP_PENDING_DECLS
// 0x1123CDE0 [AHuxleyMMOCharacter::UpdatePartComponents]  (name is a guess; no script name, not a native)
//   Brings the seven FPart slots (Parts[7], +0x798, 24 bytes each: Id, mesh, Material, MeshComp, OverlayMesh) in line with the
//   pawn's Mesh. Called from PostEditChange (slot 22), PostLoad (slot 7, 0x1123E030), slot 95 (0x1123E000), 0x1123DFF0 and
//   AHuxleyCityNPC's PostLoad (0x1123EAF0). Per part:
//   - no mesh: the "Head" part takes the pawn Mesh's own SkeletalMesh; any other part just drops its MeshComp (the component
//     is detached from the actor's Components array and the pointer cleared).
//   - has a mesh: the "Head" part pushes it into the pawn Mesh (SetSkeletalMesh, no space-base keeping); any other part drops its
//     old MeshComp, then builds a fresh USkeletalMeshComponent (outer = this actor's Outer, no name), slaves it to the pawn Mesh
//     (shadow parent, ParentAnimComponent, same light environment), hides it from its owner, lets it cast shadows, adds it to
//     Components WITHOUT attaching it, gives it the part mesh, and, when the part has a Material, puts it into slot 1 if the part
//     mesh has more than one material and its first one is named "M_MARK*", else slot 0.
//   QUIRKS: the FString from GetName() of the Outer is computed and thrown away; Materials(0) is dereferenced without a NULL
//   test; the new component is added to Components with a plain AddItem (no AttachComponent).
void AHuxleyMMOCharacter::UpdatePartComponents()
{
	for (INT PartIndex = 0; PartIndex < 7; PartIndex++)
	{
		FPart& Part = Parts[PartIndex];
		if (Part.Mesh == NULL)
		{
			if (Part.Id == FName(TEXT("Head")))
			{
				check(Mesh != NULL);		// HuxleyMMOCharacter.cpp:87
				Part.Mesh = Mesh->SkeletalMesh;		// +0x1D8
			}
			else if (Part.MeshComp)
			{
				DetachComponent(Part.MeshComp);		// 0x10BBEF00: Components.RemoveItem + ConditionalDetach
				Part.MeshComp = NULL;
			}
		}
		else if (Part.Id == FName(TEXT("Head")))
		{
			check(Mesh != NULL);		// HuxleyMMOCharacter.cpp:102
			Mesh->SetSkeletalMesh(Part.Mesh, FALSE);		// 0x10B621C0
		}
		else
		{
			if (Part.MeshComp)
			{
				DetachComponent(Part.MeshComp);
				Part.MeshComp = NULL;
			}
			FString OuterName = GetOuter()->GetName();		// +0x28; result unused by the exe
			Part.MeshComp = Cast<USkeletalMeshComponent>(UObject::StaticConstructObject(USkeletalMeshComponent::StaticClass(), GetOuter(), NAME_None, 0, NULL, GError, NULL, NULL));
			Part.MeshComp->SetShadowParent(Mesh);		// vtable +484 (slot 121); name from the reference declaration order SetShadowParent / SetLightEnvironment
			Part.MeshComp->SetParentAnimComponent(Mesh);		// 0x10B60D90
			Part.MeshComp->bOwnerNoSee = TRUE;		// +0xFC bit 4
			Part.MeshComp->CastShadow = TRUE;		// +0x118 bit 0
			Part.MeshComp->SetLightEnvironment(Mesh->LightEnvironment);		// vtable +488 (slot 122); Mesh+0xE8
			Components.AddItem(Part.MeshComp);		// this+0x44
			Part.MeshComp->SetSkeletalMesh(Part.Mesh, FALSE);
			if (Part.Material)
			{
				UBOOL bMark = FALSE;
				if (HXMMO_SKELMESH_MATERIALS(Part.Mesh).Num() > 1)		// mesh+0x64
				{
					FString MarkName(TEXT("M_MARK"));
					FString FirstName = HXMMO_SKELMESH_MATERIALS(Part.Mesh)(0)->GetName();
					bMark = appStrnicmp(*FirstName, *MarkName, MarkName.Len()) == 0;		// 0x1096B5A0: case-insensitive prefix test
				}
				Part.MeshComp->SetMaterial(bMark ? 1 : 0, Part.Material);		// 0x10C727E0
			}
		}
	}
}

// 0x1123D140 [AHuxleyMMOCharacter::PostEditChange]  vtable +88 (slot 22; same slot name the other modules use)
//   Rebuilds the part components, then the AActor behaviour (Super 0x10B2EEE0).
void AHuxleyMMOCharacter::PostEditChange(UProperty* PropertyThatChanged)
{
	UpdatePartComponents();		// 0x1123CDE0
	Super::PostEditChange(PropertyThatChanged);		// 0x10B2EEE0
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyCityNPC
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1123C0C0 [AHuxleyCityNPC::PropertyUnloaded]  vtable +60 (slot 15)   event PropertyUnloaded(name PropertyName, int Param)
//   Native half of the event: when the NPC says it is loaded (bLoaded) but none of its three lazy pieces is actually in
//   (Parts, StreamableSequence, and the Mesh's AnimSets or no Mesh at all) the NPC is reset to "not loaded": the character
//   is marked bMeshDirty, bLoaded is cleared, the Mesh drops its anim tree (Animations = NULL, AnimTickArray emptied), and
//   the StreamableSequence is unlinked from the level's game sequences (SequenceObjects and NestedSequences of every
//   non-NULL one), has ParentSequence cleared, gets a clean-up virtual (slot 83) and the NPC forgets it. Then the script
//   event runs (Super = generated wrapper 0x109A56C0). The bLoaded test is only the guard: the Super call is skipped when
//   the guard fails, exactly as in the exe (the early-out returns without calling Super).
//   QUIRK: the unlink loop re-reads StreamableSequence on every pass but clears it on the first non-NULL game sequence; with
//   two or more game sequences in the level the second pass dereferences NULL (StreamableSequence->ParentSequence). Kept as is.
void AHuxleyCityNPC::PropertyUnloaded(FName PropertyName, INT Param)
{
	if (bLoaded && !PartLoadInfo.bLoaded && !SequenceLoadInfo.bLoaded && (Mesh == NULL || !HXMMO_SKELMESHCOMP_ANIMLOADED(Mesh)))
	{
		bMeshDirty = TRUE;		// +0xCC4 bit 3
		bLoaded = FALSE;
		if (Mesh)
		{
			Mesh->Animations = NULL;		// 0x10B5D5E0: +0x1E4 = 0, +0x1E8 array emptied
			Mesh->AnimTickArray.Empty();
		}
		if (StreamableSequence)
		{
			for (INT SequenceIndex = 0; SequenceIndex < GetLevel()->GameSequences.Num(); SequenceIndex++)		// GetLevel = 0x10B1A7A0, GameSequences = Level+0xB4
			{
				USequence* GameSequence = GetLevel()->GameSequences(SequenceIndex);
				if (GameSequence)
				{
					USequence* Unlinked = StreamableSequence;
					GameSequence->SequenceObjects.RemoveItem(Unlinked);		// +0xD4 (0x10AD11F0)
					GameSequence->NestedSequences.RemoveItem(StreamableSequence);		// +0xEC (0x10AD3F80)
					StreamableSequence->ParentSequence = NULL;		// +0x4C; NULL deref on a second pass, see QUIRK
					HXMMO_SEQUENCE_UNLINKED_CLEANUP(StreamableSequence);		// vtable +332 (slot 83)
					StreamableSequence = NULL;
				}
			}
		}
		Port3240_Object_PropertyUnloaded(this, PropertyName, Param);		// 0x109A56C0
	}
}
#endif

// 0x1123BEA0 [AHuxleyCityNPC::IsStreamable]  StreamableActorInterface vtable (0x11FD0E80) slot 2 (+8)
//   The exe's 'this' is the interface subobject (AHuxleyCityNPC + 0x100C), so its this[9] is StreamingDistance (+0x1030).
//   An NPC is streamable only in city maps: the map name's first four characters spell "city", or its first eleven spell
//   "uedpie_city" (the editor's play-in-editor prefix); both compared case-insensitively. The answer is cached in a global
//   and only recomputed when GWorld changes (and is not NULL); with a NULL GWorld the stale value is used.
//   Result = in-city && StreamingDistance > 0.
static UWorld* GHuxleyCityCheckedWorld = NULL;		// 0x123F1398
static UBOOL GHuxleyWorldIsCity = FALSE;		// 0x123796AC

UBOOL AHuxleyCityNPC::IsStreamable()
{
	if (GHuxleyCityCheckedWorld != GWorld && GWorld)
	{
		GHuxleyCityCheckedWorld = GWorld;
		if (appStricmp(*GWorld->GetMapName().Left(4).ToUpper(), TEXT("city")) == 0)		// GetMapName = 0x10ADF2A0, ToUpper = 0x1094BF00
		{
			GHuxleyWorldIsCity = TRUE;
		}
		else
		{
			GHuxleyWorldIsCity = FALSE;
			if (appStricmp(*GWorld->GetMapName().Left(11).ToUpper(), TEXT("uedpie_city")) == 0)
			{
				GHuxleyWorldIsCity = TRUE;
			}
		}
	}
	return GHuxleyWorldIsCity && StreamingDistance > 0.0f;
}

/*-----------------------------------------------------------------------------
	AHuxleyCityTransport
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1123D160 [AHuxleyCityTransport::FindInterpTrack]  (name is a guess; non-virtual helper, used by physInterpolating 0x1123E060)
//   Finds, among the Matinee interps currently latent on this actor (LatentActions, +0x1B8), the first track whose class is
//   TrackClass (any track when TrackClass is NULL). Returns TRUE and fills the interp, its track and the track's instance;
//   otherwise zeroes the three outputs and returns FALSE.
//   For each latent action that is a USeqAct_Interp: its group instance for this actor must exist and match its group
//   (three check()s, HuxleyMMOCharacter.cpp 451-453); then every track of the group is cast to UInterpTrack and tested.
//   QUIRKS: a NULL / non-UInterpTrack entry in InterpTracks is dereferenced anyway (Track->GetClass()) - a crash in the exe;
//   the track instance goes through CastChecked<UInterpTrackInst> (fatal "Cast of NULL to ... failed" when the instance is NULL).
UBOOL AHuxleyCityTransport::FindInterpTrack(UClass* TrackClass, UInterpTrack*& OutTrack, UInterpTrackInst*& OutTrackInst, USeqAct_Interp*& OutInterp)
{
	for (INT ActionIndex = 0; ActionIndex < LatentActions.Num(); ActionIndex++)
	{
		USeqAct_Latent* Action = LatentActions(ActionIndex);
		if (Action && Action->IsA(USeqAct_Interp::StaticClass()))
		{
			USeqAct_Interp* Interp = (USeqAct_Interp*)Action;
			UInterpGroupInst* GrInst = Interp->FindGroupInst(this);		// 0x10DEF1C0
			check(GrInst);		// HuxleyMMOCharacter.cpp:451
			check(GrInst->Group);		// :452
			check(GrInst->TrackInst.Num() == GrInst->Group->InterpTracks.Num());		// :453
			for (INT TrackIndex = 0; TrackIndex < GrInst->Group->InterpTracks.Num(); TrackIndex++)
			{
				UInterpTrack* Track = Cast<UInterpTrack>(GrInst->Group->InterpTracks(TrackIndex));
				if (Track->GetClass()->IsChildOf(TrackClass) || TrackClass == NULL)
				{
					OutTrack = Track;
					OutTrackInst = CastChecked<UInterpTrackInst>(GrInst->TrackInst(TrackIndex));		// 0x1123C660
					OutInterp = Interp;
					return TRUE;
				}
			}
		}
	}
	OutTrack = NULL;
	OutTrackInst = NULL;
	OutInterp = NULL;
	return FALSE;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyPlayerMeshDepot
-----------------------------------------------------------------------------*/

// 0x1123D500 [UHuxleyPlayerMeshDepot::Clear]  vtable +280 (slot 70)   native void Clear()
//   Empties the three maps: PlayerMeshes and SkelMeshMap (TDynamicMaps: each pair node freed, free list dropped, bucket array
//   freed) and UserMeshMap (a TMultiMap: Pairs emptied, hash freed, HashCount back to 8). The FMeshInfo values the nodes pointed
//   at are NOT freed here.

void UHuxleyPlayerMeshDepot::Clear()
{
	((TDynamicMap<FMeshKey, FMeshInfo*>*)&PlayerMeshes)->Empty();		// +0x44; 0x1123B590 = Pairs.Empty with the per-node free, then FreePairs/HashSize/Hash/Count
	((TDynamicMap<USkeletalMesh*, FMeshInfo*>*)&SkelMeshMap)->Empty();		// +0x60; 0x1123B5F0
	((TMultiMap<UObject*, FMeshInfo*>*)&UserMeshMap)->Empty();		// +0x7C; 0x1123C4A0
}

// 0x1123D580 [UHuxleyPlayerMeshDepot::MarkPlayerMeshUnused]  vtable +292 (slot 73)   native function MarkPlayerMeshUnused(object User)
//   Takes User out of the Users list of every FMeshInfo registered for it in UserMeshMap (TMultiMap<UObject*, FMeshInfo*>,
//   MultiFind 0x1123C380), then removes all of User's entries from the map (0x1123C420: backwards Pairs.Remove, then
//   Relax when something was removed).
void UHuxleyPlayerMeshDepot::MarkPlayerMeshUnused(UObject* User)
{
	TMultiMap<UObject*, FMeshInfo*>& UserMap = *(TMultiMap<UObject*, FMeshInfo*>*)&UserMeshMap;		// +0x7C
	TArray<FMeshInfo*> Infos;
	UserMap.MultiFind(User, Infos);
	for (INT InfoIndex = 0; InfoIndex < Infos.Num(); InfoIndex++)
	{
		if (Infos(InfoIndex))
		{
			Infos(InfoIndex)->Users.RemoveItem(User);		// 0x10AE6D50
		}
	}
	UserMap.RemoveKey(User);
}

#if RECOMP_PENDING_DECLS
// 0x1123C1D0 [UHuxleyPlayerMeshDepot::AddReferencedObjects]  vtable +240 (slot 60); name from the behaviour (it feeds the GC
//   reference collector)
//   For every live entry of PlayerMeshes: the merged SkeletalMesh is added with UObject::AddReferencedObject (0x109D8AA0: skips
//   NULL, clears the unreachable flag and queues the object), and the whole Users list is appended to ObjectArray verbatim.
void UHuxleyPlayerMeshDepot::AddReferencedObjects(TArray<UObject*>& ObjectArray)
{
	TDynamicMap<FMeshKey, FMeshInfo*>& Map = *(TDynamicMap<FMeshKey, FMeshInfo*>*)&PlayerMeshes;		// +0x44; pairs array at +0x50
	for (TDynamicMap<FMeshKey, FMeshInfo*>::TIterator It(Map); It; ++It)		// 0x1123B530 (ctor, skips free nodes) / ++ inlined
	{
		FMeshInfo* Info = It.Value();
		if (Info->Mesh.SkeletalMesh)
		{
			UObject::AddReferencedObject(ObjectArray, Info->Mesh.SkeletalMesh);
		}
		ObjectArray += Info->Users;
	}
}
#endif
