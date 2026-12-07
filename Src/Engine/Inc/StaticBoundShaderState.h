/*=============================================================================
	StaticBoundShaderState.h: Static bound shader state definitions.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#ifndef __STATICBOUNDSHADERSTATE_H__
#define __STATICBOUNDSHADERSTATE_H__

/**
 * FGlobalBoundShaderState
 *
 * PORT3240: retail layout (24 bytes, ctor 0x10AA1420, dtor 0x10AA97E0): a vtable whose only entry is the destructor, the shader recompile
 * group of the pixel shader it was created with (+4, SRG_GLOBAL_MISC until then), and the 16-byte static-RHI bound shader state value (+8:
 * vertex declaration, vertex shader, pixel shader, shader platform; see FBoundShaderStateRHIRef). It is not a render resource: retail
 * keeps a TMap from global shader type to the global bound shader state last created with it (0x123D96E8, filled by 0x10AA96C0) and
 * RecompileGlobalShaders / RecompileGlobalShaderGroup invalidate through that map (0x10AADE50 / 0x10AADFA0).
 */
class FGlobalBoundShaderState
{
public:

	/** Retail 0x10AA1420: group SRG_GLOBAL_MISC, the three references cleared (the platform is left alone). */
	FGlobalBoundShaderState():
		RecompileGroup(SRG_GLOBAL_MISC)
	{}

	/** Retail 0x10AA97E0: removes this bound shader state from the shader type map. */
	virtual ~FGlobalBoundShaderState();

	/**
	 * Retail 0x10AA96C0: stores a newly created bound shader state and the pixel shader's recompile group, and maps both shaders' global
	 * shader types to this bound shader state.
	 */
	void Set(const FBoundShaderStateRHIRef& NewBoundShaderState,EShaderRecompileGroup InRecompileGroup,FGlobalShaderType* VertexShaderType,FGlobalShaderType* PixelShaderType);

	/** Releases the cached bound shader state (retail releases the three references in place, 0x10AADF35..0x10AADF6C). */
	void Invalidate()
	{
		BoundShaderState.SafeRelease();
	}

	/** The recompile group of the pixel shader the bound shader state was created with (+4). */
	EShaderRecompileGroup RecompileGroup;

	/** The cached bound shader state (+8). */
	FBoundShaderStateRHIRef BoundShaderState;

	/** @return the map from global shader type to the global bound shader state last created with it (retail 0x10AA7ED0). */
	static TMap<FGlobalShaderType*,FGlobalBoundShaderState*>& GetShaderTypeMap();

	/**
	 * PORT3240: releases every global bound shader state's cached bound shader state. The retail static RHI needs no such step (its
	 * references are plain COM pointers); the dynamic RHI's references must be dropped before the RHI goes away. Called from the RHI release
	 * of a global render resource, i.e. where the stock FGlobalBoundShaderStateResource released its state.
	 */
	static void ReleaseAll();
};

/**
 * SetGlobalBoundShaderState - sets the global bound shader state, also creates and caches it if necessary
 *
 * @param BoundShaderState - current bound shader state, will be updated if it wasn't a valid ref
 * @param VertexDeclaration - the vertex declaration to use in creating the new bound shader state
 * @param VertexShader - the vertex shader to use in creating the new bound shader state
 * @param PixelShader - the pixel shader to use in creating the new bound shader state
 * @param Stride
 */
extern void SetGlobalBoundShaderState(
	FGlobalBoundShaderState& BoundShaderState,
	FVertexDeclarationRHIParamRef VertexDeclaration,
	FShader* VertexShader,
	FShader* PixelShader,
	UINT VertexStreamStride
	);

#endif
