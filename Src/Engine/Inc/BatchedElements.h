/*=============================================================================
	BatchedElements.h: Batched element rendering.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#ifndef _INC_BATCHEDELEMENTS
#define _INC_BATCHEDELEMENTS

#include "StaticBoundShaderState.h"

/** The type used to store batched line vertices. */
struct FSimpleElementVertex
{
	FVector4 Position;
	FVector2D TextureCoordinate;
	FLinearColor Color;
	FColor HitProxyIdColor;

	FSimpleElementVertex(const FVector4& InPosition,const FVector2D& InTextureCoordinate,const FLinearColor& InColor,FHitProxyId InHitProxyId):
		Position(InPosition),
		TextureCoordinate(InTextureCoordinate),
		Color(InColor),
		HitProxyIdColor(InHitProxyId.GetColor())
	{}
};

/**
* The simple element vertex declaration resource type.
*/
class FSimpleElementVertexDeclaration : public FRenderResource
{
public:

	FVertexDeclarationRHIRef VertexDeclarationRHI;

	// Destructor.
	virtual ~FSimpleElementVertexDeclaration() {}

	virtual void InitRHI()
	{
		FVertexDeclarationElementList Elements;
		Elements.AddItem(FVertexElement(0,STRUCT_OFFSET(FSimpleElementVertex,Position),VET_Float4,VEU_Position,0));
		Elements.AddItem(FVertexElement(0,STRUCT_OFFSET(FSimpleElementVertex,TextureCoordinate),VET_Float2,VEU_TextureCoordinate,0));
		Elements.AddItem(FVertexElement(0,STRUCT_OFFSET(FSimpleElementVertex,Color),VET_Float4,VEU_Color,0));
		Elements.AddItem(FVertexElement(0,STRUCT_OFFSET(FSimpleElementVertex,HitProxyIdColor),VET_Color,VEU_Color,1));
		VertexDeclarationRHI = RHICreateVertexDeclaration(Elements);
	}

	virtual void ReleaseRHI()
	{
		VertexDeclarationRHI.SafeRelease();
	}
};

/** The simple element vertex declaration. */
extern TGlobalResource<FSimpleElementVertexDeclaration> GSimpleElementVertexDeclaration;

/** Batched elements for later rendering. */
class FBatchedElements
{
public:

	/**
	 * PORT3240: retail ctor 0x10CB6840 (FViewInfo ctor 0x10F92221 builds BatchedViewElements[] with stride 0x50): retail
	 * FBatchedElements is 80 bytes, the three element arrays, the two limits below (+0x24, +0x28), then the three mesh arrays.
	 */
	FBatchedElements()
	:	MaxMeshIndicesAllowed(GDrawUPIndexCheckCount / sizeof(INT))							// retail 0x10CB6865 (0x123707A0 >> 2)
	,	MaxMeshVerticesAllowed(GDrawUPVertexCheckCount / sizeof(FSimpleElementVertex))		// retail 0x10CB6876 (0x12370798 / 0x30)
	{}

	/** Adds a line to the batch. */
	void AddLine(const FVector& Start,const FVector& End,const FLinearColor& Color,FHitProxyId HitProxyId);

	/** Adds a point to the batch. */
	void AddPoint(const FVector& Position,FLOAT Size,const FLinearColor& Color,FHitProxyId HitProxyId);

	/** Adds a mesh vertex to the batch. */
	INT AddVertex(const FVector4& InPosition,const FVector2D& InTextureCoordinate,const FLinearColor& InColor,FHitProxyId HitProxyId);

	/** Adds a quad mesh vertex to the batch. */
	void AddQuadVertex(const FVector4& InPosition,const FVector2D& InTextureCoordinate,const FLinearColor& InColor,FHitProxyId HitProxyId, const FTexture* Texture,EBlendMode BlendMode);

	/** Adds a triangle to the batch. */
	/**
	 * Adds a triangle to the batch.
	 * PORT3240 (retail 0x11034700): bUnitUVRect marks triangles that sample the whole texture (0,0,1,1); with gamma 1 such elements are drawn with the screen shaders (retail 0x11035220).
	 * Triangles are grouped by (texture, blend mode, bUnitUVRect).
	 */
	void AddTriangle(INT V0,INT V1,INT V2,const FTexture* Texture,EBlendMode BlendMode,UBOOL bUnitUVRect = FALSE);

	/** Adds a sprite to the batch. */
	void AddSprite(
		const FVector& Position,
		FLOAT SizeX,
		FLOAT SizeY,
		const FTexture* Texture,
		const FLinearColor& Color,
		FHitProxyId HitProxyId,
		FLOAT U = 0.f, FLOAT V = 0.f, FLOAT UL = 1.f, FLOAT VL = 1.f,	// PORT3240: retail sprites carry a texture sub-rectangle
		BYTE BlendMode = BLEND_Masked									//           and a blend mode (font glyphs, Huxley sprites)
		);

	/** Draws the batch. */
	UBOOL Draw(const FMatrix& Transform,UINT ViewportSizeX,UINT ViewportSizeY,UBOOL bHitTesting,FLOAT Gamma = 1.0f) const;

	FORCEINLINE UBOOL HasPrimsToDraw() const
	{
		return( LineVertices.Num() || Points.Num() || Sprites.Num() || MeshElements.Num() || QuadMeshElements.Num() );
	}

private:

	TArray<FSimpleElementVertex> LineVertices;

	struct FBatchedPoint
	{
		FVector Position;
		FLOAT Size;
		FColor Color;
		FHitProxyId HitProxyId;
	};
	TArray<FBatchedPoint> Points;

	struct FBatchedSprite
	{
		FVector Position;
		FLOAT SizeX;
		FLOAT SizeY;
		const FTexture* Texture;
		FColor Color;
		FHitProxyId HitProxyId;
		FLOAT U, V, UL, VL;		// PORT3240
		BYTE BlendMode;			// PORT3240
	};
	TArray<FBatchedSprite> Sprites;

	/**
	 * PORT3240: retail FBatchedElements +0x24 / +0x28, set by the ctor (0x10CB6840) from GDrawUPIndexCheckCount / GDrawUPVertexCheckCount.
	 * Retail AddTriangle (0x11034700) does not split mesh elements on them (see BatchedElements.cpp), so they only keep the layout.
	 */
	INT MaxMeshIndicesAllowed;
	INT MaxMeshVerticesAllowed;

	struct FBatchedMeshElement
	{
		/** starting index in vertex buffer for this batch */
		UINT MinVertex;
		/** largest vertex index used by this batch */
		UINT MaxVertex;
		/** index buffer for triangles */
		TArray<INT> Indices;
		/** all triangles in this batch draw with the same texture */
		const FTexture* Texture;
		/** all triangles in this batch draw with the same blend mode */
		EBlendMode BlendMode;
		/** PORT3240: all triangles in this batch sample the whole texture (retail FBatchedMeshElement +28 bit 0) */
		BITFIELD bUnitUVRect:1;
	};

	struct FBatchedQuadMeshElement
	{
		TArray<FSimpleElementVertex> Vertices;
		const FTexture* Texture;
		EBlendMode BlendMode;
	};

	TArray<FBatchedMeshElement> MeshElements;
	TArray<FSimpleElementVertex> MeshVertices;

	TArray<FBatchedQuadMeshElement> QuadMeshElements;

	/** bound shader state for the fast path
	    PORT3240: retail 0x123E9DAC, a plain 16-byte bound shader state value (not a global bound shader state), checked and recreated in
	    Draw (0x1103576A) */
	static FBoundShaderStateRHIRef SimpleBoundShaderState;
	/** bound shader state for the hit testing mesh elements (PORT3240: retail 0x123E9DBC, 0x110356E8) */
	static FBoundShaderStateRHIRef HitTestingBoundShaderState;

	/*
	 * Sets the appropriate vertex and pixel shader.
	 */
	void PrepareShaders(
		EBlendMode BlendMode,
		const FMatrix& Transform,
		const FTexture* BaseTexture,
		UBOOL bHitTesting,
		FLOAT Gamma) const;

public:

	/** PORT3240: releases the static bound shader states (called when the RHI releases its resources). */
	static void ReleaseBoundShaderStates();
};

#endif
