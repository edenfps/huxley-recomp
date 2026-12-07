/*=============================================================================
	Port3240_game.cpp: 3240-only natives of the Engine "game side" classes (UCanvas, UPrimitiveComponent,
	USkeletalMeshComponent) that the Gears 490 sources lack. Written from the retail exe (HuxleyMMOGame 2010-06-21);
	addresses are the exe's. Engine port wave E1, agent "game".
=============================================================================*/

#include "EnginePrivate.h"
#include "UnSkeletalRender.h"

/*-----------------------------------------------------------------------------
	UCanvas
-----------------------------------------------------------------------------*/

/** exe 0x10CB3310: pushes a translation matrix onto the canvas transform stack (relative to the current top). */
void UCanvas::execPushTranslationMatrix( FFrame& Stack, RESULT_DECL )
{
	P_GET_VECTOR(TranslationVector);
	P_FINISH;

	if( Canvas )
	{
		Canvas->PushRelativeTransform( FTranslationMatrix(TranslationVector) );
	}
}
IMPLEMENT_FUNCTION( UCanvas, INDEX_NONE, execPushTranslationMatrix );

/** exe 0x10CB4720: pops the top transform off the canvas transform stack. */
void UCanvas::execPopTransform( FFrame& Stack, RESULT_DECL )
{
	P_FINISH;

	if( Canvas )
	{
		Canvas->PopTransform();
	}
}
IMPLEMENT_FUNCTION( UCanvas, INDEX_NONE, execPopTransform );

/*-----------------------------------------------------------------------------
	UPrimitiveComponent
-----------------------------------------------------------------------------*/

/** exe 0x10C6EA00 (Webzen AlphaOverride): sets the alpha override and defers a reattach (0x10BC5320) so the proxy picks it up. */
void UPrimitiveComponent::execSetAlphaOverride( FFrame& Stack, RESULT_DECL )
{
	P_GET_FLOAT(Alpha);
	P_FINISH;

	AlphaOverride = Alpha;
	if( GWorld )
	{
		BeginDeferredReattach();	// exe 0x10BC5320 sets bNeedsReattach (bit 2 of +0x58)
	}
}
IMPLEMENT_FUNCTION( UPrimitiveComponent, INDEX_NONE, execSetAlphaOverride );

/*-----------------------------------------------------------------------------
	USkeletalMeshComponent
-----------------------------------------------------------------------------*/

/** exe 0x10B5AA00: on-demand CPU skinning; changing the type reattaches the component (the reattach recreates the mesh object). */
void USkeletalMeshComponent::execSetSkinningType( FFrame& Stack, RESULT_DECL )
{
	P_GET_BYTE(Type);
	P_FINISH;

	if( Type != SkinningType )
	{
		SkinningType = Type;
		BeginDeferredReattach();	// PORT3240: retail 0x10B5AA5E calls BeginDeferredReattach (0x10BC5320)
	}
}
IMPLEMENT_FUNCTION( USkeletalMeshComponent, INDEX_NONE, execSetSkinningType );

/** exe 0x10B61830: InitAnimTree(TRUE). */
void USkeletalMeshComponent::execReinitAnimTree( FFrame& Stack, RESULT_DECL )
{
	P_FINISH;

	InitAnimTree( TRUE );
}
IMPLEMENT_FUNCTION( USkeletalMeshComponent, INDEX_NONE, execReinitAnimTree );

/** exe 0x10C8D5B0: resets the cloth vertices to the reference pose. */
void USkeletalMeshComponent::execResetClothVertsToRefPose( FFrame& Stack, RESULT_DECL )
{
	P_FINISH;

	ResetClothVertsToRefPose();
}
IMPLEMENT_FUNCTION( USkeletalMeshComponent, INDEX_NONE, execResetClothVertsToRefPose );

/**
 * Huxley retail 0x10B67480: bakes this component's current skinned pose of LOD 0 into DestMesh's LOD 0 GPU-skin vertex buffer
 * (positions + tangent basis), CPU side. No script in the shipped packages calls it.
 * Exe quirks kept: rigid vertices transform their tangents WITH the bone translation (TransformFVector), soft vertices without;
 * soft influences read only the low byte of the WORD BoneMap entry; the bone matrices are rebuilt once per section.
 */
static void HuxUpdateCustomMesh( USkeletalMeshComponent* Comp, USkeletalMesh* DestMesh )
{
	checkAtCompileTime(STRUCT_OFFSET(USkeletalMeshComponent, SkeletalMesh) == 472, SkelCompSkeletalMeshOffset);
	checkAtCompileTime(STRUCT_OFFSET(USkeletalMeshComponent, SpaceBases) == 524, SkelCompSpaceBasesOffset);
	checkAtCompileTime(STRUCT_OFFSET(USkeletalMeshComponent, ParentBoneMap) == 564, SkelCompParentBoneMapOffset);
	checkAtCompileTime(STRUCT_OFFSET(USkeletalMesh, RefSkeleton) == 132, SkelMeshRefSkeletonOffset);
	checkAtCompileTime(STRUCT_OFFSET(USkeletalMesh, LODModels) == 168, SkelMeshLODModelsOffset);
	checkAtCompileTime(STRUCT_OFFSET(USkeletalMesh, RefBasesInvMatrix) == 180, SkelMeshRefBasesInvOffset);

	if( Comp->bUpdateSkelWhenNotRendered || Comp->GetOwner() == NULL ||
		Comp->GetOwner()->LastRenderTime > Comp->GetOwner()->WorldInfo->TimeSeconds - 1.0f )
	{
		Comp->UpdateSkelPose( 0.f, TRUE );
		if( Comp->GetOwner() )
		{
			Comp->ConditionalUpdateTransform( Comp->GetOwner()->LocalToWorld() );
		}
		else
		{
			Comp->ConditionalUpdateTransform();
		}
	}

	USkeletalMesh* SkelMesh = Comp->SkeletalMesh;
	FStaticLODModel& LODModel = SkelMesh->LODModels(0);
	FStaticLODModel& DestLODModel = DestMesh->LODModels(0);
	FMatrix* ReferenceToLocal = new FMatrix[SkelMesh->RefBasesInvMatrix.Num()];

	FSoftSkinVertex* SrcVerts = LODModel.VertexBufferGPUSkin.Vertices.GetTypedData();
	FSoftSkinVertex* DestVerts = DestLODModel.VertexBufferGPUSkin.Vertices.GetTypedData();

	for( INT SectionIndex = 0; SectionIndex < LODModel.Sections.Num(); SectionIndex++ )
	{
		FSkelMeshChunk& Chunk = LODModel.Chunks(LODModel.Sections(SectionIndex).ChunkIndex);

		if( Comp->ParentBoneMap.Num() == SkelMesh->RefSkeleton.Num() )
		{
			for( INT i = 0; i < LODModel.ActiveBoneIndices.Num(); i++ )
			{
				const INT BoneIndex = LODModel.ActiveBoneIndices(i);
				const INT ParentIndex = Comp->ParentBoneMap(BoneIndex);
				if( ParentIndex == INDEX_NONE || ParentIndex >= Comp->SpaceBases.Num() )
				{
					ReferenceToLocal[BoneIndex] = FMatrix::Identity;
				}
				else
				{
					ReferenceToLocal[BoneIndex] = SkelMesh->RefBasesInvMatrix(BoneIndex) * Comp->SpaceBases(ParentIndex);
				}
			}
		}
		else
		{
			for( INT i = 0; i < LODModel.ActiveBoneIndices.Num(); i++ )
			{
				const INT BoneIndex = LODModel.ActiveBoneIndices(i);
				ReferenceToLocal[BoneIndex] = SkelMesh->RefBasesInvMatrix(BoneIndex) * Comp->SpaceBases(BoneIndex);
			}
		}

		// rigid vertices: one bone, tangents transformed with the translation (exe)
		const FSoftSkinVertex* Src = SrcVerts + Chunk.BaseVertexIndex;
		FSoftSkinVertex* Dest = DestVerts + Chunk.BaseVertexIndex;
		for( INT i = 0; i < Chunk.NumRigidVertices; i++, Src++, Dest++ )
		{
			const FMatrix& M = ReferenceToLocal[Chunk.BoneMap(Src->InfluenceBones[0])];
			Dest->Position = M.TransformFVector(Src->Position);
			Dest->TangentX = M.TransformFVector(FVector(Src->TangentX));
			Dest->TangentY = M.TransformFVector(FVector(Src->TangentY));
			Dest->TangentZ = M.TransformFVector(FVector(Src->TangentZ));
		}

		// soft vertices: all four influences, weight / 255
		Src = Chunk.NumSoftVertices > 0 ? SrcVerts + Chunk.BaseVertexIndex + Chunk.NumRigidVertices : NULL;
		Dest = Chunk.NumSoftVertices > 0 ? DestVerts + Chunk.BaseVertexIndex + Chunk.NumRigidVertices : NULL;
		for( INT i = 0; i < Chunk.NumSoftVertices; i++, Src++, Dest++ )
		{
			const FVector SrcTangentX = Src->TangentX;
			const FVector SrcTangentY = Src->TangentY;
			const FVector SrcTangentZ = Src->TangentZ;
			FVector Position(0,0,0), TangentX(0,0,0), TangentY(0,0,0), TangentZ(0,0,0);
			for( INT k = 0; k < 4; k++ )
			{
				const FLOAT Weight = Src->InfluenceWeights[k] * (1.f / 255.f);
				const FMatrix& M = ReferenceToLocal[(BYTE)Chunk.BoneMap(Src->InfluenceBones[k])];
				Position += M.TransformFVector(Src->Position) * Weight;
				TangentX += M.TransformNormal(SrcTangentX) * Weight;
				TangentY += M.TransformNormal(SrcTangentY) * Weight;
				TangentZ += M.TransformNormal(SrcTangentZ) * Weight;
			}
			Dest->Position = Position;
			Dest->TangentX = TangentX;
			Dest->TangentY = TangentY;
			Dest->TangentZ = TangentZ;
		}
	}

	delete [] ReferenceToLocal;
}

/** exe 0x10B68020 -> 0x10B67480. */
void USkeletalMeshComponent::execUpdateCustomMesh( FFrame& Stack, RESULT_DECL )
{
	P_GET_OBJECT(USkeletalMesh,DestMesh);	// exe execs 0x10B68020/0x10B68310 read the out param by value
	P_FINISH;

	HuxUpdateCustomMesh( this, DestMesh );
}
IMPLEMENT_FUNCTION( USkeletalMeshComponent, INDEX_NONE, execUpdateCustomMesh );

/** exe 0x10B68310 -> 0x10B68080 (face morph vertex change). */
void USkeletalMeshComponent::execChangeMorphedVertex( FFrame& Stack, RESULT_DECL )
{
	P_GET_OBJECT(USkeletalMesh,DestMesh);	// exe execs 0x10B68020/0x10B68310 read the out param by value
	P_FINISH;

	// Huxley retail 0x10B68080: bring the pose and the active morphs up to date like a Tick with DeltaTime 0.1, switch the component to
	// CPU skinning (SkinningType 1 + immediate reattach, which recreates the mesh object), then let the mesh object bake the morphs of
	// LOD 0 into DestMesh (only the CPU skin does that, exe 0x10FD1320; the GPU skin's slot is empty).
	const FLOAT MorphDeltaTime = 0.1f;
	if( !ParentAnimComponent )
	{
		const UBOOL bHasBegunPlay = GWorld->HasBegunPlay();
		if( MeshObject && Animations && bHasBegunPlay )
		{
			TickAnimNodes(MorphDeltaTime);
			TickSkelControls(MorphDeltaTime);
		}
	}
	if( bUpdateSkelWhenNotRendered || LastRenderTime > GWorld->GetWorldInfo()->TimeSeconds - 1.0f )
	{
		UpdateSkelPose(MorphDeltaTime, TRUE);
		if( NeedsUpdateTransform() && Owner != NULL )
		{
			ConditionalUpdateTransform(Owner->LocalToWorld());
		}
		else
		{
			ConditionalUpdateTransform();
		}
	}
	if( !bUseSingleBodyPhysics && PhysicsAssetInstance && bUpdateKinematicBonesFromAnimation && !bNotUpdatingKinematicDueToDistance )
	{
		UpdateRBBonesFromSpaceBases(LocalToWorld, FALSE, FALSE);
	}
	if( SkinningType != 1 )
	{
		SkinningType = 1;
		BeginDeferredReattach();
	}
	check(GWorld != NULL);
	check(Owner != NULL);
	if( GWorld && Owner )
	{
		UpdateComponent(GWorld->Scene, Owner, Owner->LocalToWorld());	// exe 0x10BC3F20 = UActorComponent::UpdateComponent
	}
	if( MeshObject && DestMesh )
	{
		MeshObject->Port3240_ChangeMorphedVertex(this, DestMesh, 0, ActiveMorphs);
	}
}
IMPLEMENT_FUNCTION( USkeletalMeshComponent, INDEX_NONE, execChangeMorphedVertex );
