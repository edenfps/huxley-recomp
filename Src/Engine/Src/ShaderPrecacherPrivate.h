/*=============================================================================
	ShaderPrecacherPrivate.h - Private definitions for patched shader precaching.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#ifndef __SHADERPRECACHERPRIVATE_H__
#define __SHADERPRECACHERPRIVATE_H__

/** A dummy vertex buffer that contains a minimum amount of zeroed data used to draw a degenerate triangle for patched shader precaching. */
class FPatchedShaderPrecacheVertexBuffer : public FVertexBuffer
{
public:

	enum { MaxStreamStride = 256 };
	enum { Size = MaxStreamStride * 3 };

	// FRenderResource interface.
	virtual void InitRHI()
	{
		VertexBufferRHI = RHICreateVertexBuffer(Size,NULL,FALSE);
		void* BufferContents = RHILockVertexBuffer(VertexBufferRHI,0,Size,FALSE);
		appMemzero(BufferContents,Size);
		RHIUnlockVertexBuffer(VertexBufferRHI);
	}
};

/** A dummy texture of a specific format needed to precache a patched shader. */
class FPatchedShaderPrecacheTexture : public FTexture, public FRefCountedObject
{
public:

	/** Destructor. */
	~FPatchedShaderPrecacheTexture()
	{
		ReleaseResource();
	}
};

/** A 2D dummy precaching texture. */
class FPatchedShaderPrecacheTexture2D : public FPatchedShaderPrecacheTexture
{
public:

	BYTE Format;
	UBOOL bSRGB;

	/** Initialization constructor. */
	FPatchedShaderPrecacheTexture2D(BYTE InFormat,UBOOL bInSRGB):
		Format(InFormat),
		bSRGB(bInSRGB)
	{
		InitResource();
	}

	// FRenderResource interface.
	virtual void InitRHI()
	{
		TextureRHI = RHICreateTexture2D(8,8,Format,1,bSRGB ? TexCreate_SRGB : 0);
	}
};

/** A cubemap dummy precaching texture. */
class FPatchedShaderPrecacheTextureCube : public FPatchedShaderPrecacheTexture
{
public:

	BYTE Format;
	UBOOL bSRGB;

	/** Initialization constructor. */
	FPatchedShaderPrecacheTextureCube(BYTE InFormat,UBOOL bInSRGB):
		Format(InFormat),
		bSRGB(bInSRGB)
	{
		InitResource();
	}

	// FRenderResource interface.
	virtual void InitRHI()
	{
		TextureRHI = RHICreateTexture2D(8,8,Format,1,bSRGB ? TexCreate_SRGB : 0);
	}
};

/** The precaching dummy textures of the same format. */
class FPatchedShaderPrecacheTextureSet
{
public:

	TRefCountPtr<FPatchedShaderPrecacheTexture> Texture2D[2];
	TRefCountPtr<FPatchedShaderPrecacheTexture> TextureCube[2];

	/** Initialization constructor. */
	FPatchedShaderPrecacheTextureSet(BYTE InFormat)
	{
		for(UBOOL bSRGB = FALSE;bSRGB <= TRUE;bSRGB++)
		{
			Texture2D[bSRGB] = new FPatchedShaderPrecacheTexture2D(InFormat,bSRGB);
			TextureCube[bSRGB] = new FPatchedShaderPrecacheTextureCube(InFormat,bSRGB);
		}
	}
};

/** A rendering thread tickable object that incrementally precaches patched shaders while the game thread is blocked. */
class FPatchedShaderStatePrecacher : public FTickableObject
{
public:

	FViewportRHIRef ViewportRHI;

	/** Initialization constructor. */
	FPatchedShaderStatePrecacher():
		FTickableObject(TRUE,FALSE)
	{}

	// FTickableObject interface.
	virtual UBOOL IsTickable();
	virtual void Tick(FLOAT DeltaTime);
	virtual UBOOL IsTickableWhenPaused()
	{
		return TRUE;
	}
	virtual UBOOL NeedsRenderingResumedForRenderingThreadTick()
	{
		return TRUE;
	}
};

#endif
