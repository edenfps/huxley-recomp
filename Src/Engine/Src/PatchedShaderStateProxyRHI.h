/*=============================================================================
	PatchedShaderStateProxyRHI.h: Proxy RHI that captures shader states.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#ifndef __PATCHEDSHADERSTATEPROXYRHI_H__
#define __PATCHEDSHADERSTATEPROXYRHI_H__

/** The type of null RHI resources. */
template<ERHIResourceTypes ResourceType>
class TPSSPResource : public TDynamicRHIResource<ResourceType>, public FRefCountedObject
{
};

typedef TPSSPResource<RRT_RasterizerState> FPSSPRasterizerState;
typedef TPSSPResource<RRT_DepthState> FPSSPDepthState;
typedef TPSSPResource<RRT_StencilState> FPSSPStencilState;
typedef TPSSPResource<RRT_IndexBuffer> FPSSPIndexBuffer;
typedef TPSSPResource<RRT_VertexBuffer> FPSSPVertexBuffer;
typedef TPSSPResource<RRT_SharedMemoryResource> FPSSPSharedMemoryResource;
typedef TPSSPResource<RRT_OcclusionQuery> FPSSPOcclusionQuery;
typedef TPSSPResource<RRT_Viewport> FPSSPViewport;

class FPSSPBlendState : public TDynamicRHIResource<RRT_BlendState>, public FRefCountedObject
{
public:
	FBlendStateInitializerRHI Initializer;
};

class FPSSPSamplerState : public TDynamicRHIResource<RRT_SamplerState>, public FRefCountedObject
{
public:
	FSamplerStateInitializerRHI Initializer;
};

class FPSSPVertexDeclaration : public TDynamicRHIResource<RRT_VertexDeclaration>, public FRefCountedObject
{
public:
	FVertexDeclarationElementList Elements;
};

class FPSSPVertexShader : public TDynamicRHIResource<RRT_VertexShader>, public FRefCountedObject
{
public:
	FShaderType* ShaderType;
	FGuid PersistentId;
};

class FPSSPPixelShader : public TDynamicRHIResource<RRT_PixelShader>, public FRefCountedObject
{
public:
	FShaderType* ShaderType;
	FGuid PersistentId;
};

class FPSSPBoundShaderState : public TDynamicRHIResource<RRT_BoundShaderState>, public FRefCountedObject
{
public:
	TRefCountPtr<FPSSPVertexDeclaration> VertexDeclaration;
	TArray<INT> VertexStreamStrides;
	TRefCountPtr<FPSSPVertexShader> VertexShader;
	TRefCountPtr<FPSSPPixelShader> PixelShader;
};

template<ERHIResourceTypes ResourceTypeEnum>
class TPSSPTexture : public FRefCountedObject, public TDynamicRHIResource<ResourceTypeEnum>
{
public:
	BYTE Format;
	UBOOL bSRGB;
	UBOOL bCubemap;
};

typedef TPSSPTexture<RRT_Texture> FPSSPTexture;
typedef TPSSPTexture<RRT_Texture2D> FPSSPTexture2D;
typedef TPSSPTexture<RRT_TextureCube> FPSSPTextureCube;
typedef TPSSPTexture<RRT_SharedTexture2D> FPSSPSharedTexture2D;

class FPSSPSurface : public FRefCountedObject, public TDynamicRHIResource<RRT_Surface>
{
public:
	BYTE Format;
};

/** This is a macro that casts a dynamically bound RHI reference to the appropriate PSSP type. */
#define DYNAMIC_CAST_PSSPRESOURCE(Type,Name) \
	FPSSP##Type* Name = (FPSSP##Type*)Name##RHI;

/**
 * A RHI implementation that intercepts the shader/render states that are needed to precache patched shader states.
 */
class FPatchedShaderStateProxyRHI : public FDynamicRHI
{
public:

	/** The patched shader state set that's accumulated as primitives are drawn. */
	FPatchedShaderStateSet PatchedShaderStateSet;

	/** Initialization constructor. */
	FPatchedShaderStateProxyRHI();

	// Declare the dynamic RHI interface.
	#define DEFINE_RHIMETHOD(Type,Name,ParameterTypesAndNames,ParameterNames,ReturnStatement,NullImplementation) \
		virtual Type Name ParameterTypesAndNames;
	#include "RHIMethods.h"
	#undef DEFINE_RHIMETHOD

	// Reference counting API for the different resource types.
	#define DEFINE_PROXYRHI_REFCOUNTING_FORTYPE(Type,ParentType) \
		virtual void AddResourceRef(TDynamicRHIResource<RRT_##Type>* ReferenceRHI) \
		{ \
			DYNAMIC_CAST_PSSPRESOURCE(Type,Reference); \
			Reference->AddRef(); \
		} \
		virtual void RemoveResourceRef(TDynamicRHIResource<RRT_##Type>* ReferenceRHI) \
		{ \
			DYNAMIC_CAST_PSSPRESOURCE(Type,Reference); \
			Reference->Release(); \
		}
	ENUM_RHI_RESOURCE_TYPES(DEFINE_PROXYRHI_REFCOUNTING_FORTYPE);
	#undef DEFINE_PROXYRHI_REFCOUNTING_FORTYPE

private:

	//
	// The current RHI state.
	//

	struct FPSSPTextureBinding
	{
		TRefCountPtr<FPSSPPixelShader> PixelShader;
		TRefCountPtr<FPSSPTexture> Texture;
		TRefCountPtr<FPSSPSamplerState> SamplerState;
	};

	struct FPSSPPixelBooleanConstantValue
	{
		TRefCountPtr<FPSSPPixelShader> PixelShader;
		UBOOL Value;
	};

	TRefCountPtr<FPSSPBoundShaderState> BoundShaderState;
	TRefCountPtr<FPSSPSurface> RenderTarget;
	FPSSPTextureBinding Textures[16];
	TRefCountPtr<FPSSPBlendState> BlendState;
	TMap<INT,FPSSPPixelBooleanConstantValue> PixelShaderBooleanConstants;
	DWORD ColorWriteMask;

	/** Adds the current patched shader state to the output set. */
	void AddCurrentPatchedShaderState();

	/** Allocates a static buffer for RHI functions to return as a write destination. */
	static void* GetStaticBuffer();
};

#endif
