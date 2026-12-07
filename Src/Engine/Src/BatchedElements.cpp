/*=============================================================================
	BatchedElements.cpp: Batched element rendering.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "BatchedElements.h"
#include "ScreenRendering.h"

/**
 * Simple pixel shader that just reads from a texture
 * This is used for resolves and needs to be as efficient as possible
 */
class FSimpleElementPixelShader : public FShader
{
	DECLARE_SHADER_TYPE(FSimpleElementPixelShader,Global);
public:

	static UBOOL ShouldCache(EShaderPlatform Platform) { return TRUE; }

	FSimpleElementPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer):
		FShader(Initializer)
	{
		TextureParameter.Bind(Initializer.ParameterMap,TEXT("Texture"));
		// PORT3240: the 3240 shader has no TextureComponentReplicate; its second parameter is Gamma (exe 0x11034320: texture, then the
		// float setter with the gamma argument). Leaving it unset (register 0) made the shader return pow(colour, 0) = solid white.
		TextureComponentReplicateParameter.Bind(Initializer.ParameterMap,TEXT("Gamma"),TRUE);
	}
	FSimpleElementPixelShader() {}

	// PORT3240: retail 0x11034320 takes (texture, gamma, blend mode): BLEND_Modulate (4) uses bias 1.0
	void SetParameters(const FTexture* Texture,FLOAT Gamma = 1.0f,EBlendMode BlendMode = BLEND_Opaque)
	{
		SetTextureParameter(GetPixelShader(),TextureParameter,Texture);
		SetPixelShaderValue(GetPixelShader(),TextureComponentReplicateParameter,Gamma);
		RHISetRenderTargetBias((BlendMode == BLEND_Modulate) ? 1.0f : appPow(2.0f,GCurrentColorExpBias));
	}

	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar); // PORT3240: the exe serializes the FShader part (exe 0x110337F0)
		Ar << TextureParameter;
		Ar << TextureComponentReplicateParameter;
		return bShaderHasOutdatedParameters;
	}

private:
	FShaderResourceParameter TextureParameter;
	FShaderParameter TextureComponentReplicateParameter;
};

/**
 * A pixel shader for rendering a texture on a simple element.
 */
class FSimpleElementHitProxyPixelShader : public FShader
{
	DECLARE_SHADER_TYPE(FSimpleElementHitProxyPixelShader,Global);
public:

	static UBOOL ShouldCache(EShaderPlatform Platform) { return Platform == SP_PCD3D_SM4 || Platform == SP_PCD3D_SM3 || Platform == SP_PCD3D_SM2; }

	FSimpleElementHitProxyPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer):
		FShader(Initializer)
	{
		TextureParameter.Bind(Initializer.ParameterMap,TEXT("Texture"));
	}
	FSimpleElementHitProxyPixelShader() {}

	void SetParameters(const FTexture* Texture)
	{
		SetTextureParameter(GetPixelShader(),TextureParameter,Texture);
	}

	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar); // PORT3240: the exe serializes the FShader part (exe 0x110337F0)
		Ar << TextureParameter;
		return bShaderHasOutdatedParameters;
	}

private:
	FShaderResourceParameter TextureParameter;
};

/**
 * A vertex shader for rendering a texture on a simple element.
 */
class FSimpleElementVertexShader : public FShader
{
	DECLARE_SHADER_TYPE(FSimpleElementVertexShader,Global);
public:

	static UBOOL ShouldCache(EShaderPlatform Platform) { return TRUE; }

	FSimpleElementVertexShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer):
		FShader(Initializer)
	{
		TransformParameter.Bind(Initializer.ParameterMap,TEXT("Transform"));
	}
	FSimpleElementVertexShader() {}

	void SetParameters(const FMatrix& Transform)
	{
		SetVertexShaderValue(GetVertexShader(),TransformParameter,Transform);
	}

	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FShader::Serialize(Ar); // PORT3240: the exe serializes the FShader part (exe 0x110337F0)
		Ar << TransformParameter;
		return bShaderHasOutdatedParameters;
	}

private:
	FShaderParameter TransformParameter;
};

// Shader implementations.
IMPLEMENT_SHADER_TYPE(,FSimpleElementPixelShader,TEXT("SimpleElementPixelShader"),TEXT("Main"),SF_Pixel,0,0);
IMPLEMENT_SHADER_TYPE(,FSimpleElementHitProxyPixelShader,TEXT("SimpleElementHitProxyPixelShader"),TEXT("Main"),SF_Pixel,0,0);
IMPLEMENT_SHADER_TYPE(,FSimpleElementVertexShader,TEXT("SimpleElementVertexShader"),TEXT("Main"),SF_Vertex,0,0);

/** The simple element vertex declaration. */
TGlobalResource<FSimpleElementVertexDeclaration> GSimpleElementVertexDeclaration;

void FBatchedElements::AddLine(const FVector& Start,const FVector& End,const FLinearColor& Color,FHitProxyId HitProxyId)
{
	// Ensure the line isn't masked out.  Some legacy code relies on Color.A being ignored.
	FLinearColor OpaqueColor(Color);
	OpaqueColor.A = 1;

	new(LineVertices) FSimpleElementVertex(Start,FVector2D(0,0),OpaqueColor,HitProxyId);
	new(LineVertices) FSimpleElementVertex(End,FVector2D(0,0),OpaqueColor,HitProxyId);
}

void FBatchedElements::AddPoint(const FVector& Position,FLOAT Size,const FLinearColor& Color,FHitProxyId HitProxyId)
{
	// Ensure the point isn't masked out.  Some legacy code relies on Color.A being ignored.
	FLinearColor OpaqueColor(Color);
	OpaqueColor.A = 1;

	FBatchedPoint* Point = new(Points) FBatchedPoint;
	Point->Position = Position;
	Point->Size = Size;
	Point->Color = OpaqueColor;
	Point->HitProxyId = HitProxyId;
}

INT FBatchedElements::AddVertex(const FVector4& InPosition,const FVector2D& InTextureCoordinate,const FLinearColor& InColor,FHitProxyId HitProxyId)
{
	INT VertexIndex = MeshVertices.Num();
	new(MeshVertices) FSimpleElementVertex(InPosition,InTextureCoordinate,InColor,HitProxyId);
	return VertexIndex;
}

void FBatchedElements::AddQuadVertex(const FVector4& InPosition,const FVector2D& InTextureCoordinate,const FLinearColor& InColor,FHitProxyId HitProxyId, const FTexture* Texture,EBlendMode BlendMode)
{
	check(GSupportsQuads);

	// @GEMINI_TODO: Speed this up (BeginQuad call that returns handle to a MeshElement?)

	// Find an existing mesh element for the given texture.
	FBatchedQuadMeshElement* MeshElement = NULL;
	for (INT MeshIndex = 0;MeshIndex < QuadMeshElements.Num();MeshIndex++)
	{
		if(QuadMeshElements(MeshIndex).Texture == Texture && QuadMeshElements(MeshIndex).BlendMode == BlendMode)
		{
			MeshElement = &QuadMeshElements(MeshIndex);
			break;
		}
	}

	if (!MeshElement)
	{
		// Create a new mesh element for the texture if this is the first triangle encountered using it.
		MeshElement = new(QuadMeshElements) FBatchedQuadMeshElement;
		MeshElement->Texture = Texture;
		MeshElement->BlendMode = BlendMode;
	}

	new(MeshElement->Vertices) FSimpleElementVertex(InPosition,InTextureCoordinate,InColor,HitProxyId);
}

void FBatchedElements::AddTriangle(INT V0,INT V1,INT V2,const FTexture* Texture,EBlendMode BlendMode,UBOOL bUnitUVRect)
{
	// PORT3240: retail 0x11034700 - no index/vertex overflow limits (MaxIndicesAllowed/MaxVerticesAllowed, "sparce vertices" omit) here
	// Find an existing mesh element for the given texture and blend mode
	FBatchedMeshElement* MeshElement = NULL;
	for(INT MeshIndex = 0;MeshIndex < MeshElements.Num();MeshIndex++)
	{
		const FBatchedMeshElement& CurMeshElement = MeshElements(MeshIndex);
		if( CurMeshElement.Texture == Texture && 
			CurMeshElement.BlendMode == BlendMode &&
			(CurMeshElement.bUnitUVRect != 0) == (bUnitUVRect != 0) )
		{
			MeshElement = &MeshElements(MeshIndex);
			break;
		}
	}
	if(!MeshElement)
	{
		// Create a new mesh element for the texture if this is the first triangle encountered using it.
		MeshElement = new(MeshElements) FBatchedMeshElement;
		MeshElement->Texture = Texture;
		MeshElement->BlendMode = BlendMode;
		MeshElement->bUnitUVRect = bUnitUVRect;
		MeshElement->MaxVertex = V0;
		// keep track of the min vertex index used
		MeshElement->MinVertex = Min(Min(V0,V1),V2);
	}

	// Add the triangle's indices to the mesh element's index array.
	MeshElement->Indices.AddItem(V0 - MeshElement->MinVertex);
	MeshElement->Indices.AddItem(V1 - MeshElement->MinVertex);
	MeshElement->Indices.AddItem(V2 - MeshElement->MinVertex);

	// keep track of max vertex used in this mesh batch
	MeshElement->MaxVertex = Max(Max(Max(V0,(INT)MeshElement->MaxVertex),V1),V2);
}

void FBatchedElements::AddSprite(
	const FVector& Position,
	FLOAT SizeX,
	FLOAT SizeY,
	const FTexture* Texture,
	const FLinearColor& Color,
	FHitProxyId HitProxyId,
	FLOAT U, FLOAT V, FLOAT UL, FLOAT VL,
	BYTE BlendMode
	)
{
	FBatchedSprite* Sprite = new(Sprites) FBatchedSprite;
	Sprite->U = U;
	Sprite->V = V;
	Sprite->UL = UL;
	Sprite->VL = VL;
	Sprite->BlendMode = BlendMode;
	Sprite->Position = Position;
	Sprite->SizeX = SizeX;
	Sprite->SizeY = SizeY;
	Sprite->Texture = Texture;
	Sprite->Color = Color.Quantize();
	Sprite->HitProxyId = HitProxyId;
}

/** Translates a EBlendMode into a RHI state change for rendering a mesh with the blend mode normally. */
static void SetBlendState(EBlendMode BlendMode)
{
	switch(BlendMode)
	{
	case BLEND_Opaque:
		RHISetBlendState(TStaticBlendState<>::GetRHI());
		break;
	case BLEND_Masked:
		RHISetBlendState(TStaticBlendState<BO_Add,BF_One,BF_Zero,BO_Add,BF_One,BF_Zero,CF_GreaterEqual,128>::GetRHI());
		break;
	case BLEND_Translucent:
		RHISetBlendState(TStaticBlendState<BO_Add,BF_SourceAlpha,BF_InverseSourceAlpha,BO_Add,BF_Zero,BF_One>::GetRHI());
		break;
	case BLEND_Additive:
		RHISetBlendState(TStaticBlendState<BO_Add,BF_One,BF_One,BO_Add,BF_Zero,BF_One>::GetRHI());
		break;
	case BLEND_Modulate:
		RHISetBlendState(TStaticBlendState<BO_Add,BF_DestColor,BF_Zero,BO_Add,BF_Zero,BF_One>::GetRHI());
		break;
	}
}

/** Translates a EBlendMode into a RHI state change for rendering a mesh with the blend mode for hit testing. */
static void SetHitTestingBlendState(EBlendMode BlendMode)
{
	switch(BlendMode)
	{
	case BLEND_Opaque:
		RHISetBlendState(TStaticBlendState<>::GetRHI());
		break;
	case BLEND_Masked:
		RHISetBlendState(TStaticBlendState<BO_Add,BF_One,BF_Zero,BO_Add,BF_One,BF_Zero,CF_GreaterEqual,128>::GetRHI());
		break;
	case BLEND_Translucent:
		RHISetBlendState(TStaticBlendState<BO_Add,BF_One,BF_Zero,BO_Add,BF_One,BF_Zero,CF_GreaterEqual,1>::GetRHI());
		break;
	case BLEND_Additive:
		RHISetBlendState(TStaticBlendState<BO_Add,BF_One,BF_Zero,BO_Add,BF_One,BF_Zero,CF_GreaterEqual,1>::GetRHI());
		break;
	case BLEND_Modulate:
		RHISetBlendState(TStaticBlendState<BO_Add,BF_One,BF_Zero,BO_Add,BF_One,BF_Zero,CF_GreaterEqual,1>::GetRHI());
		break;
	}
}

FBoundShaderStateRHIRef FBatchedElements::SimpleBoundShaderState;
FBoundShaderStateRHIRef FBatchedElements::HitTestingBoundShaderState;

/**
 * PORT3240: drops the two static bound shader states when the RHI releases its resources (the dynamic RHI's references must not outlive
 * it; the retail static RHI needs no such step). The stock FGlobalBoundShaderState statics did this through FRenderResource.
 */
class FBatchedElementsBoundShaderStateReleaser : public FRenderResource
{
public:
	virtual void ReleaseRHI()
	{
		FBatchedElements::ReleaseBoundShaderStates();
	}
};
static TGlobalResource<FBatchedElementsBoundShaderStateReleaser> GBatchedElementsBoundShaderStateReleaser;

void FBatchedElements::ReleaseBoundShaderStates()
{
	SimpleBoundShaderState.SafeRelease();
	HitTestingBoundShaderState.SafeRelease();
}

/**
 * PORT3240: retail 0x110356CA..0x110357E2: (re)creates the static bound shader state of the simple element vertex shader and the given
 * pixel shader when it is missing or was created for another shader platform (stride 48, no global bound shader state registration).
 */
static void SetSimpleElementBoundShaderState(FBoundShaderStateRHIRef& BoundShaderState,FShader* VertexShader,FShader* PixelShader)
{
	if(!IsValidRef(BoundShaderState) || BoundShaderState.GetPlatform() != (INT)GRHIShaderPlatform)
	{
		DWORD Strides[MaxVertexElementCount];
		appMemzero(Strides, sizeof(Strides));
		Strides[0] = sizeof(FSimpleElementVertex);
		BoundShaderState = RHICreateBoundShaderState(GSimpleElementVertexDeclaration.VertexDeclarationRHI, Strides, VertexShader->GetVertexShader(), PixelShader->GetPixelShader());
	}
	RHISetBoundShaderState(BoundShaderState);
}

/*
 * Sets the appropriate vertex and pixel shader.
 */
void FBatchedElements::PrepareShaders(
	EBlendMode BlendMode,
	const FMatrix& Transform,
	const FTexture* BaseTexture,
	UBOOL bHitTesting,
	FLOAT Gamma) const
{
	TShaderMapRef<FSimpleElementVertexShader> VertexShader(GetGlobalShaderMap());

	// Set the simple element vertex shader parameters
	VertexShader->SetParameters(Transform);

	if(bHitTesting)
	{
		TShaderMapRef<FSimpleElementHitProxyPixelShader> HitTestingPixelShader(GetGlobalShaderMap());
		HitTestingPixelShader->SetParameters(BaseTexture);
		SetHitTestingBlendState( BlendMode);
		SetSimpleElementBoundShaderState( HitTestingBoundShaderState, *VertexShader, *HitTestingPixelShader );
	}
	else
	{
		// PORT3240: retail 0x11035220 (Draw, PrepareShaders inlined) has no gamma/masked-gamma shader types: it always uses
		// FSimpleElementPixelShader (0x11034320: texture, gamma, blend mode) with the hardware blend state / alpha test.
		SetBlendState( BlendMode);
		TShaderMapRef<FSimpleElementPixelShader> RegularPixelShader(GetGlobalShaderMap());
		RegularPixelShader->SetParameters(BaseTexture,Gamma,BlendMode);
		SetSimpleElementBoundShaderState( SimpleBoundShaderState, *VertexShader, *RegularPixelShader );
	}
}

/** PORT3240: retail 0x11035220 screen path (0x11036A12 mesh elements, 0x11036C75 quad meshes): FSimpleElementVertexShader with the
    batch transform + FScreenPixelShader with the element texture, and the element's blend state. */
static void DrawScreenShaders(const FMatrix& Transform,EBlendMode BlendMode,const FTexture* Texture)
{
	TShaderMapRef<FSimpleElementVertexShader> VertexShader(GetGlobalShaderMap());
	VertexShader->SetParameters(Transform);
	TShaderMapRef<FScreenPixelShader> ScreenPixelShader(GetGlobalShaderMap());
	ScreenPixelShader->SetParameters(Texture);
	SetBlendState( BlendMode);
	// PORT3240: retail 0x11036A62 / 0x11036D2C creates a temporary bound shader state for every element (no stream strides) and binds it;
	// nothing is cached. The strides are zeroed here because the patched shader state proxy RHI reads them.
	DWORD Strides[MaxVertexElementCount];
	appMemzero(Strides, sizeof(Strides));
	const FBoundShaderStateRHIRef BoundShaderState = RHICreateBoundShaderState(GSimpleElementVertexDeclaration.VertexDeclarationRHI, Strides, VertexShader->GetVertexShader(), ScreenPixelShader->GetPixelShader());
	RHISetBoundShaderState(BoundShaderState);
}

UBOOL FBatchedElements::Draw(const FMatrix& Transform,UINT ViewportSizeX,UINT ViewportSizeY,UBOOL bHitTesting,FLOAT Gamma) const
{
	if( HasPrimsToDraw() )
	{
		SCOPED_DRAW_EVENT(EventBatched)(DEC_SCENE_ITEMS,TEXT("BatchedElements"));

		FMatrix InvTransform = Transform.Inverse();
		FVector CameraX = InvTransform.TransformNormal(FVector(1,0,0)).SafeNormal();
		FVector CameraY = InvTransform.TransformNormal(FVector(0,1,0)).SafeNormal();

		RHISetRasterizerState(TStaticRasterizerState<FM_Solid,CM_None>::GetRHI());
		RHISetBlendState(TStaticBlendState<>::GetRHI());

		if( LineVertices.Num() > 0 || Points.Num() > 0 )
		{
			// Set the appropriate pixel shader parameters & shader state for the non-textured elements.
			PrepareShaders( BLEND_Opaque, Transform, GWhiteTexture, bHitTesting, Gamma);

			// Draw the line elements.
			if( LineVertices.Num() > 0 )
			{
				SCOPED_DRAW_EVENT(EventLines)(DEC_SCENE_ITEMS,TEXT("Lines"));

				INT MaxVerticesAllowed = ((GDrawUPVertexCheckCount / sizeof(FSimpleElementVertex)) / 2) * 2;
				/*
				hack to avoid a crash when trying to render large numbers of line segments.
				*/
				MaxVerticesAllowed = Min(MaxVerticesAllowed, 64 * 1024);

				INT MinVertex=0;
				INT TotalVerts = (LineVertices.Num() / 2) * 2;
				while( MinVertex < TotalVerts )
				{
					INT NumLinePrims = Min( MaxVerticesAllowed, TotalVerts - MinVertex ) / 2;
					RHIDrawPrimitiveUP(PT_LineList,NumLinePrims,&LineVertices(MinVertex),sizeof(FSimpleElementVertex));
					MinVertex += NumLinePrims * 2;
				}
			}

			// Draw the point elements.
			if( Points.Num() > 0 )
			{
				SCOPED_DRAW_EVENT(EventPoints)(DEC_SCENE_ITEMS,TEXT("Points"));
				
				for(INT PointIndex = 0;PointIndex < Points.Num();PointIndex++)
				{
					// @GEMINI_TODO: Support quad primitives here

					// preallocate some memory to directly fill out
					void* VerticesPtr;
					RHIBeginDrawPrimitiveUP(PT_TriangleFan, 2, 4, sizeof(FSimpleElementVertex), VerticesPtr);
					FSimpleElementVertex* PointVertices = (FSimpleElementVertex*)VerticesPtr;

					const FBatchedPoint& Point = Points(PointIndex);
					FVector4 TransformedPosition = Transform.TransformFVector4(Point.Position);

					// Generate vertices for the point such that the post-transform point size is constant.
					const FVector	WorldPointX = InvTransform.TransformNormal(FVector(1,0,0)) * Point.Size / ViewportSizeX * TransformedPosition.W,
									WorldPointY = InvTransform.TransformNormal(FVector(0,1,0)) * -Point.Size / ViewportSizeY * TransformedPosition.W;
					PointVertices[0] = FSimpleElementVertex(FVector4(Point.Position - WorldPointX - WorldPointY,1),FVector2D(0,0),Point.Color,Point.HitProxyId);
					PointVertices[1] = FSimpleElementVertex(FVector4(Point.Position - WorldPointX + WorldPointY,1),FVector2D(0,1),Point.Color,Point.HitProxyId);
					PointVertices[2] = FSimpleElementVertex(FVector4(Point.Position + WorldPointX + WorldPointY,1),FVector2D(1,1),Point.Color,Point.HitProxyId);
					PointVertices[3] = FSimpleElementVertex(FVector4(Point.Position + WorldPointX - WorldPointY,1),FVector2D(1,0),Point.Color,Point.HitProxyId);

					// Draw the sprite.
					RHIEndDrawPrimitiveUP();
				}
			}
		}

		// Draw the sprites.
		if( Sprites.Num() > 0 )
		{
			SCOPED_DRAW_EVENT(EventSprites)(DEC_SCENE_ITEMS,TEXT("Sprites"));

			for(INT SpriteIndex = 0;SpriteIndex < Sprites.Num();SpriteIndex++)
			{
				const FBatchedSprite& Sprite = Sprites(SpriteIndex);

				// Set the appropriate pixel shader for the mesh.
				// Use alpha testing, but not blending.
				PrepareShaders( (EBlendMode)Sprite.BlendMode, Transform, Sprite.Texture, bHitTesting, Gamma);

				// @GEMINI_TODO: Support quad primitives here

				// preallocate some memory to directly fill out
				void* VerticesPtr;
				RHIBeginDrawPrimitiveUP( PT_TriangleFan, 2, 4, sizeof(FSimpleElementVertex), VerticesPtr);
				FSimpleElementVertex* SpriteVertices = (FSimpleElementVertex*)VerticesPtr;
				// Compute the sprite vertices.
				FVector WorldSpriteX = CameraX * Sprite.SizeX,
					WorldSpriteY = CameraY * -Sprite.SizeY;
				FColor SpriteColor = Sprite.Color;
				FLinearColor LinearSpriteColor = FLinearColor(SpriteColor);
				const FLOAT U0 = Sprite.U, V0 = Sprite.V, U1 = Sprite.U + Sprite.UL, V1 = Sprite.V + Sprite.VL;	// PORT3240 sub-rectangle
				SpriteVertices[0] = FSimpleElementVertex(FVector4(Sprite.Position - WorldSpriteX - WorldSpriteY,1),FVector2D(U0,V0),LinearSpriteColor,Sprite.HitProxyId);
				SpriteVertices[1] = FSimpleElementVertex(FVector4(Sprite.Position - WorldSpriteX + WorldSpriteY,1),FVector2D(U0,V1),LinearSpriteColor,Sprite.HitProxyId);
				SpriteVertices[2] = FSimpleElementVertex(FVector4(Sprite.Position + WorldSpriteX + WorldSpriteY,1),FVector2D(U1,V1),LinearSpriteColor,Sprite.HitProxyId);
				SpriteVertices[3] = FSimpleElementVertex(FVector4(Sprite.Position + WorldSpriteX - WorldSpriteY,1),FVector2D(U1,V0),LinearSpriteColor,Sprite.HitProxyId);
				// Draw the sprite.
				RHIEndDrawPrimitiveUP();
			}
		}

		if( MeshElements.Num() > 0 || QuadMeshElements.Num() > 0 )
		{
			SCOPED_DRAW_EVENT(EventMeshes)(DEC_SCENE_ITEMS,TEXT("Meshes"));		

			// Draw the mesh elements.
			for(INT MeshIndex = 0;MeshIndex < MeshElements.Num();MeshIndex++)
			{
				const FBatchedMeshElement& MeshElement = MeshElements(MeshIndex);

				if( !bHitTesting && Gamma == 1.0f && MeshElement.bUnitUVRect )
				{
					// Retail 0x11035220: whole-texture copies use the screen pixel shader (no gamma or bias parameters).
					// PORT3240: retail 0x11036A12-0x11036A8F pairs FScreenPixelShader (0x10ED3C90 / 0x10ED3DF0) with FSimpleElementVertexShader
					// (0x11034170, its Transform set at the top of Draw, 0x1103589D), not with the untransformed FScreenVertexShader.
					DrawScreenShaders( Transform, MeshElement.BlendMode, MeshElement.Texture);
				}
				else
				{
					// Set the appropriate pixel shader for the mesh.
					PrepareShaders( MeshElement.BlendMode, Transform, MeshElement.Texture, bHitTesting, Gamma);
				}

				// Draw the mesh.
				RHIDrawIndexedPrimitiveUP(
					PT_TriangleList,
					0,
					MeshElement.MaxVertex - MeshElement.MinVertex + 1,
					MeshElement.Indices.Num() / 3,
					&MeshElement.Indices(0),
					sizeof(INT),
					&MeshVertices(MeshElement.MinVertex),
					sizeof(FSimpleElementVertex)
					);
			}

			// Draw the quad mesh elements.
			for(INT MeshIndex = 0;MeshIndex < QuadMeshElements.Num();MeshIndex++)
			{
				const FBatchedQuadMeshElement& MeshElement = QuadMeshElements(MeshIndex);

				if( !bHitTesting && Gamma == 1.0f )
				{
					// PORT3240: retail 0x11036C23-0x11036D59: without hit testing and at gamma 1 a quad mesh always takes the screen pixel shader
					// path (no unit UV rectangle test)
					DrawScreenShaders( Transform, MeshElement.BlendMode, MeshElement.Texture);
				}
				else
				{
					// Set the appropriate pixel shader for the mesh.
					PrepareShaders( MeshElement.BlendMode, Transform, MeshElement.Texture, bHitTesting, Gamma);
				}

				// Draw the mesh.
				RHIDrawPrimitiveUP(
					PT_QuadList,
					MeshElement.Vertices.Num() / 4,
					&MeshElement.Vertices(0),
					sizeof(FSimpleElementVertex)
					);
			}
		}

		// Restore the render target color bias.
		RHISetRenderTargetBias( appPow(2.0f,GCurrentColorExpBias));

		return TRUE;
	}
	else
	{
		return FALSE;
	}
}
