/*=============================================================================
	StaticBoundShaderState.cpp: Static bound shader state implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "StaticBoundShaderState.h"

/**
 * PORT3240: every global bound shader state that holds a bound shader state. The retail exe has no such list (see ReleaseAll); kept on
 * the heap and never freed so global bound shader states destructed at exit can still unregister.
 */
static TArray<FGlobalBoundShaderState*>& GetCreatedGlobalBoundShaderStates()
{
	static TArray<FGlobalBoundShaderState*>* List = new TArray<FGlobalBoundShaderState*>();
	return *List;
}

/** PORT3240: retail 0x10AA7ED0 (a function-local static TMap). Heap allocated here for the same exit-order reason. */
TMap<FGlobalShaderType*,FGlobalBoundShaderState*>& FGlobalBoundShaderState::GetShaderTypeMap()
{
	static TMap<FGlobalShaderType*,FGlobalBoundShaderState*>* Map = new TMap<FGlobalShaderType*,FGlobalBoundShaderState*>();
	return *Map;
}

/** Retail 0x10AA97E0. */
FGlobalBoundShaderState::~FGlobalBoundShaderState()
{
	// Retail removes the keys mapped to this bound shader state (the vertex and pixel shader types it was last created with).
	TMap<FGlobalShaderType*,FGlobalBoundShaderState*>& ShaderTypeMap = GetShaderTypeMap();
	FGlobalShaderType** ShaderTypeEntry;
	while( (ShaderTypeEntry = ShaderTypeMap.FindKey(this)) != NULL )
	{
		FGlobalShaderType* const ShaderType = *ShaderTypeEntry;
		ShaderTypeMap.Remove(ShaderType);
	}

	GetCreatedGlobalBoundShaderStates().RemoveItem(this);
}

/** Retail 0x10AA96C0. */
void FGlobalBoundShaderState::Set(const FBoundShaderStateRHIRef& NewBoundShaderState,EShaderRecompileGroup InRecompileGroup,FGlobalShaderType* VertexShaderType,FGlobalShaderType* PixelShaderType)
{
	BoundShaderState = NewBoundShaderState;
	RecompileGroup = InRecompileGroup;
	check(IsInRenderingThread());

	TMap<FGlobalShaderType*,FGlobalBoundShaderState*>& ShaderTypeMap = GetShaderTypeMap();
	ShaderTypeMap.Set(VertexShaderType,this);
	ShaderTypeMap.Set(PixelShaderType,this);

	GetCreatedGlobalBoundShaderStates().AddUniqueItem(this);
}

void FGlobalBoundShaderState::ReleaseAll()
{
	TArray<FGlobalBoundShaderState*>& List = GetCreatedGlobalBoundShaderStates();
	for(INT Index = 0;Index < List.Num();Index++)
	{
		List(Index)->Invalidate();
	}
}

/**
 * PORT3240: drops the global bound shader states' references when the RHI releases its resources (FD3D9DynamicRHI::CleanupD3DDevice, the
 * patched shader state proxy RHI), as the stock FGlobalBoundShaderStateResource::ReleaseRHI did for each state.
 */
class FGlobalBoundShaderStateReleaser : public FRenderResource
{
public:
	virtual void ReleaseRHI()
	{
		FGlobalBoundShaderState::ReleaseAll();
	}
};
static TGlobalResource<FGlobalBoundShaderStateReleaser> GGlobalBoundShaderStateReleaser;

/**
 * SetGlobalBoundShaderState - sets the global bound shader state, also creates and caches it if necessary
 * PORT3240: retail 0x10AA9C50.
 *
 * @param BoundShaderState - current bound shader state, will be updated if it wasn't a valid ref
 * @param VertexDeclaration - the vertex declaration to use in creating the new bound shader state
 * @param VertexShader - the vertex shader to use in creating the new bound shader state
 * @param PixelShader - the pixel shader to use in creating the new bound shader state
 * @param Stride
 */
void SetGlobalBoundShaderState(
	FGlobalBoundShaderState& GlobalBoundShaderState,
	FVertexDeclarationRHIParamRef VertexDeclaration,
	FShader* VertexShader,
	FShader* PixelShader,
	UINT VertexStreamStride
	)
{
	// Retail 0x10AA9C7E..0x10AA9C99: (re)create the bound shader state when it is missing or was created for another shader platform.
	if(!IsValidRef(GlobalBoundShaderState.BoundShaderState) || GlobalBoundShaderState.BoundShaderState.GetPlatform() != (INT)GRHIShaderPlatform)
	{
		DWORD VertexStreamStrides[MaxVertexElementCount];
		appMemzero(VertexStreamStrides, sizeof(VertexStreamStrides));
		VertexStreamStrides[0] = VertexStreamStride;

		// Retail dereferences both shaders unconditionally; the NULL checks are kept from the stock code.
		const FBoundShaderStateRHIRef NewBoundShaderState = RHICreateBoundShaderState(
			VertexDeclaration,
			VertexStreamStrides,
			VertexShader ? VertexShader->GetVertexShader() : FVertexShaderRHIParamRef(),
			PixelShader ? PixelShader->GetPixelShader() : FPixelShaderRHIParamRef()
			);
		GlobalBoundShaderState.Set(
			NewBoundShaderState,
			PixelShader ? PixelShader->GetRecompileGroup() : SRG_GLOBAL_MISC,
			VertexShader ? VertexShader->GetType()->GetGlobalShaderType() : NULL,
			PixelShader ? PixelShader->GetType()->GetGlobalShaderType() : NULL
			);
	}

	RHISetBoundShaderState(GlobalBoundShaderState.BoundShaderState);
}
