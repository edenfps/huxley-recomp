/*=============================================================================
	PatchedShaderStateProxyRHI.cpp: Proxy RHI that captures shader states.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "PatchedShaderStateProxyRHI.h"

FDynamicRHI* PSSPCreateRHI()
{
	return new FPatchedShaderStateProxyRHI();
}

FPatchedShaderStateProxyRHI::FPatchedShaderStateProxyRHI():
	ColorWriteMask(CW_RED|CW_GREEN|CW_BLUE|CW_ALPHA)
{
	GDynamicRHI = this;
	GIsRHIInitialized = TRUE;

	for(TLinkedList<FRenderResource*>::TIterator ResourceIt(FRenderResource::GetResourceList());ResourceIt;ResourceIt.Next())
	{
		ResourceIt->InitRHI();
	}
	for(TLinkedList<FRenderResource*>::TIterator ResourceIt(FRenderResource::GetResourceList());ResourceIt;ResourceIt.Next())
	{
		ResourceIt->InitDynamicRHI();
	}
}

void* FPatchedShaderStateProxyRHI::GetStaticBuffer()
{
	static void* Buffer = NULL;
	if (!Buffer)
	{
		// allocate a 4 meg buffer, should be big enough for any texture/surface
		Buffer = appMalloc(4 * 1024 * 1024);
	}

	return Buffer;
}

void FPatchedShaderStateProxyRHI::AddCurrentPatchedShaderState()
{
	FPatchedShaderState PatchedShaderState;

	// Set up the vertex declaration elements.
	for(UINT ElementIndex = 0;ElementIndex < BoundShaderState->VertexDeclaration->Elements.Num();ElementIndex++)
	{
		PatchedShaderState.VertexDeclarationElements.AddItem(BoundShaderState->VertexDeclaration->Elements(ElementIndex));
	}

	// Set up the vertex stream strides.
	PatchedShaderState.VertexStreamStrides = BoundShaderState->VertexStreamStrides;

	for(INT TextureIndex = 0;TextureIndex < ARRAY_COUNT(Textures);TextureIndex++)
	{
		if(Textures[TextureIndex].PixelShader == BoundShaderState->PixelShader && Textures[TextureIndex].Texture)
		{
			// Extend the array to include this texture binding.
			PatchedShaderState.Textures.AddZeroed(TextureIndex + 1 - PatchedShaderState.Textures.Num());

			// Set up the texture binding in the array.
			FPatchedShaderState::FTextureBinding& Texture = PatchedShaderState.Textures(TextureIndex);
			Texture.bSRGB = Textures[TextureIndex].Texture->bSRGB;
			Texture.Domain = Textures[TextureIndex].Texture->bCubemap ?
				FPatchedShaderState::FTextureBinding::TD_Cubemap :
				FPatchedShaderState::FTextureBinding::TD_2D;
			Texture.SamplerState = Textures[TextureIndex].SamplerState->Initializer;

			// All formats <=8bpp are considered equivalent, so use DXT1 for those formats.
			const DWORD Format = Textures[TextureIndex].Texture->Format;
			const INT PixelsPerBlock = GPixelFormats[Format].BlockSizeX * GPixelFormats[Format].BlockSizeY;
			const INT BitsPerBlock = GPixelFormats[Format].BlockBytes * 8;
			const INT BitsPerPixel = BitsPerBlock / PixelsPerBlock;
			Texture.Format = (BitsPerPixel <= 8 ? PF_DXT1 : Format);
		}
	}

	// Set up the pixel shader boolean constants.
	for(TMap<INT,FPSSPPixelBooleanConstantValue>::TConstIterator PixelBoolIt(PixelShaderBooleanConstants);PixelBoolIt;++PixelBoolIt)
	{
		if(PixelBoolIt.Value().PixelShader == BoundShaderState->PixelShader)
		{
			FPatchedShaderState::FBooleanConstantValue BooleanConstantValue;
			BooleanConstantValue.BufferIndex = 0;
			BooleanConstantValue.Index = PixelBoolIt.Key();
			BooleanConstantValue.Value = PixelBoolIt.Value().Value;
			PatchedShaderState.PixelShaderBooleanConstants.AddItem(BooleanConstantValue);
		}
	}

	// Set up the soft shader references.
	PatchedShaderState.VertexShader.PersistentId = BoundShaderState->VertexShader->PersistentId;
	PatchedShaderState.VertexShader.ShaderType = BoundShaderState->VertexShader->ShaderType;
	if(BoundShaderState->PixelShader)
	{
		PatchedShaderState.PixelShader.PersistentId = BoundShaderState->PixelShader->PersistentId;
		PatchedShaderState.PixelShader.ShaderType = BoundShaderState->PixelShader->ShaderType;
	}
	else
	{
		PatchedShaderState.PixelShader.PersistentId = FGuid(0,0,0,0);
		PatchedShaderState.PixelShader.ShaderType = NULL;
	}

	// Set up the blend state and color write mask.
	PatchedShaderState.BlendState = BlendState ? BlendState->Initializer : FBlendStateInitializerRHI();
	PatchedShaderState.ColorWriteMask = ColorWriteMask;

	// Set up the render target format.
	PatchedShaderState.RenderTargetFormat = RenderTarget ? RenderTarget->Format : PF_A8R8G8B8;

	// Clear the light-map usage flags.
	PatchedShaderState.bNeededForDirectionalLightMaps = PatchedShaderState.bNeededForSimpleLightMaps = FALSE;

	// Calculate the hash of the patched shader state.
	PatchedShaderState.CalcHash();

	// Add this patched shader state to the set, if it doesn't already contain a matching patched shader state.
	FPatchedShaderState* StateInSet = PatchedShaderStateSet.Find(PatchedShaderState);
	if(!StateInSet)
	{
		StateInSet = PatchedShaderStateSet.Add(PatchedShaderState);
	}

	// Set the appropriate light-map detail usage flag on the patched shader state.
	if(GSystemSettings.bAllowDirectionalLightMaps)
	{
		StateInSet->bNeededForDirectionalLightMaps = TRUE;
	}
	else
	{
		StateInSet->bNeededForSimpleLightMaps = TRUE;
	}
}

void FPatchedShaderStateProxyRHI::SetStreamSource(UINT StreamIndex,FVertexBufferRHIParamRef VertexBufferRHI,UINT Stride,UBOOL bUseInstanceIndex,UINT NumVerticesPerInstance,UINT NumInstances)
{
}

void FPatchedShaderStateProxyRHI::SetBoundShaderState(FBoundShaderStateRHIParamRef InBoundShaderStateRHI)
{
	DYNAMIC_CAST_PSSPRESOURCE(BoundShaderState,InBoundShaderState);

	BoundShaderState = InBoundShaderState;
}

void FPatchedShaderStateProxyRHI::SetRenderTarget(FSurfaceRHIParamRef NewRenderTargetRHI,FSurfaceRHIParamRef NewDepthStencilTarget)
{
	DYNAMIC_CAST_PSSPRESOURCE(Surface,NewRenderTarget);

	RenderTarget = NewRenderTarget;

	for(INT TextureIndex = 0;TextureIndex < ARRAY_COUNT(Textures);TextureIndex++)
	{
		Textures[TextureIndex].PixelShader = NULL;
		Textures[TextureIndex].Texture = NULL;
	}
}

EPixelFormat FPatchedShaderStateProxyRHI::GetCurrentRenderTargetFormat()
{
	return RenderTarget ? (EPixelFormat)RenderTarget->Format : PF_A8R8G8B8;
}

void FPatchedShaderStateProxyRHI::SetSamplerState(FPixelShaderRHIParamRef PixelShaderRHI,UINT TextureIndex,FSamplerStateRHIParamRef NewStateRHI,FTextureRHIParamRef NewTextureRHI,UBOOL bSRGB)
{
	DYNAMIC_CAST_PSSPRESOURCE(PixelShader,PixelShader);
	DYNAMIC_CAST_PSSPRESOURCE(Texture,NewTexture);
	DYNAMIC_CAST_PSSPRESOURCE(SamplerState,NewState);
	Textures[TextureIndex].PixelShader = PixelShader;
	Textures[TextureIndex].Texture = NewTexture;
	Textures[TextureIndex].SamplerState = NewState;
}

void FPatchedShaderStateProxyRHI::SetBlendState(FBlendStateRHIParamRef NewStateRHI)
{
	DYNAMIC_CAST_PSSPRESOURCE(BlendState,NewState);
	BlendState = NewState;
}

void FPatchedShaderStateProxyRHI::SetColorWriteEnable(UBOOL bEnable)
{
	ColorWriteMask = bEnable ? (CW_RED | CW_GREEN | CW_BLUE | CW_ALPHA) : 0;
}

void FPatchedShaderStateProxyRHI::SetColorWriteMask(UINT InColorWriteMask)
{
	ColorWriteMask = InColorWriteMask;
}

void FPatchedShaderStateProxyRHI::SetSRGBWriteEnable(UBOOL bEnable)
{
	// PORT3240: not part of the recorded shader state
}

void FPatchedShaderStateProxyRHI::SetVertexShaderParameterB(FVertexShaderRHIParamRef VertexShader,UINT BufferIndex,UINT BaseIndex,const BOOL NewValue)
{
}

void FPatchedShaderStateProxyRHI::SetPixelShaderParameterB(FPixelShaderRHIParamRef PixelShaderRHI,UINT BufferIndex,UINT BaseIndex,const BOOL NewValue)
{
	DYNAMIC_CAST_PSSPRESOURCE(PixelShader,PixelShader);

	FPSSPPixelBooleanConstantValue Value;
	Value.PixelShader = PixelShader;
	Value.Value = NewValue;
	PixelShaderBooleanConstants.Set(BaseIndex,Value);
}

void FPatchedShaderStateProxyRHI::DrawPrimitive(UINT PrimitiveType,UINT BaseVertexIndex,UINT NumPrimitives)
{
	AddCurrentPatchedShaderState();
}

void FPatchedShaderStateProxyRHI::DrawIndexedPrimitive(FIndexBufferRHIParamRef IndexBuffer,UINT PrimitiveType,INT BaseVertexIndex,UINT MinIndex,UINT NumVertices,UINT StartIndex,UINT NumPrimitives)
{
	AddCurrentPatchedShaderState();
}

void FPatchedShaderStateProxyRHI::DrawIndexedPrimitive_PreVertexShaderCulling(FIndexBufferRHIParamRef IndexBuffer,UINT PrimitiveType,INT BaseVertexIndex,UINT MinIndex,UINT NumVertices,UINT StartIndex,UINT NumPrimitives,const FMatrix& LocalToWorld)
{
	AddCurrentPatchedShaderState();
}

void FPatchedShaderStateProxyRHI::BeginDrawPrimitiveUP(UINT PrimitiveType,UINT NumPrimitives,UINT NumVertices,UINT VertexDataStride,void*& OutVertexData)
{
	OutVertexData = GetStaticBuffer();
}

void FPatchedShaderStateProxyRHI::EndDrawPrimitiveUP()
{
	AddCurrentPatchedShaderState();
}

void FPatchedShaderStateProxyRHI::DrawPrimitiveUP(UINT PrimitiveType, UINT NumPrimitives, const void* VertexData,UINT VertexDataStride)
{
	AddCurrentPatchedShaderState();
}

void FPatchedShaderStateProxyRHI::BeginDrawIndexedPrimitiveUP(UINT PrimitiveType,UINT NumPrimitives,UINT NumVertices,UINT VertexDataStride,void*& OutVertexData,UINT MinVertexIndex,UINT NumIndices,UINT IndexDataStride,void*& OutIndexData)
{
	OutVertexData = GetStaticBuffer();
	OutIndexData = GetStaticBuffer();
}

void FPatchedShaderStateProxyRHI::EndDrawIndexedPrimitiveUP()
{
	AddCurrentPatchedShaderState();
}

void FPatchedShaderStateProxyRHI::DrawIndexedPrimitiveUP(UINT PrimitiveType,UINT MinVertexIndex,UINT NumVertices,UINT NumPrimitives,const void* IndexData,UINT IndexDataStride,const void* VertexData,UINT VertexDataStride)
{
	AddCurrentPatchedShaderState();
}

void FPatchedShaderStateProxyRHI::DrawSpriteParticles(const FMeshElement& Mesh)
{
	AddCurrentPatchedShaderState();
}


void FPatchedShaderStateProxyRHI::DrawSubUVParticles(const FMeshElement& Mesh)
{
	AddCurrentPatchedShaderState();
}

FSamplerStateRHIRef FPatchedShaderStateProxyRHI::CreateSamplerState(const FSamplerStateInitializerRHI& Initializer)
{
	FPSSPSamplerState* SamplerState = new FPSSPSamplerState();
	SamplerState->Initializer = Initializer;
	return SamplerState;
}
FRasterizerStateRHIRef FPatchedShaderStateProxyRHI::CreateRasterizerState(const FRasterizerStateInitializerRHI& Initializer)
{
	return new FPSSPRasterizerState();
}

FDepthStateRHIRef FPatchedShaderStateProxyRHI::CreateDepthState(const FDepthStateInitializerRHI& Initializer)
{
	return new FPSSPDepthState();
}
FStencilStateRHIRef FPatchedShaderStateProxyRHI::CreateStencilState(const FStencilStateInitializerRHI& Initializer)
{
	return new FPSSPStencilState();
}
FBlendStateRHIRef FPatchedShaderStateProxyRHI::CreateBlendState(const FBlendStateInitializerRHI& Initializer)
{
	FPSSPBlendState* BlendState = new FPSSPBlendState();
	BlendState->Initializer = Initializer;
	return BlendState;
}

IMPLEMENT_COMPARE_CONSTREF(
	FVertexElement,
	PatchedShaderStateProxyRHI,
	{ return ((INT)A.Offset + A.StreamIndex * MAXWORD) - ((INT)B.Offset + B.StreamIndex * MAXWORD); }
	)

FVertexDeclarationRHIRef FPatchedShaderStateProxyRHI::CreateVertexDeclaration(const FVertexDeclarationElementList& Elements)
{
	FPSSPVertexDeclaration* VertexDeclaration = new FPSSPVertexDeclaration();
	VertexDeclaration->Elements = Elements;
	Sort<USE_COMPARE_CONSTREF(FVertexElement,PatchedShaderStateProxyRHI)>(&VertexDeclaration->Elements(0),VertexDeclaration->Elements.Num());
	return VertexDeclaration;
}

FPixelShaderRHIRef FPatchedShaderStateProxyRHI::CreatePixelShader(const TArray<BYTE>& Code,FShaderType* ShaderType,const FGuid& PersistentId)
{
	FPSSPPixelShader* PixelShader = new FPSSPPixelShader();
	PixelShader->ShaderType = ShaderType;
	PixelShader->PersistentId = PersistentId;
	return PixelShader;
}

FVertexShaderRHIRef FPatchedShaderStateProxyRHI::CreateVertexShader(const TArray<BYTE>& Code,FShaderType* ShaderType,const FGuid& PersistentId)
{
	FPSSPVertexShader* VertexShader = new FPSSPVertexShader();
	VertexShader->ShaderType = ShaderType;
	VertexShader->PersistentId = PersistentId;
	return VertexShader;
}

FBoundShaderStateRHIRef FPatchedShaderStateProxyRHI::CreateBoundShaderState(FVertexDeclarationRHIParamRef VertexDeclarationRHI,DWORD *StreamStrides, FVertexShaderRHIParamRef VertexShaderRHI, FPixelShaderRHIParamRef PixelShaderRHI)
{
	DYNAMIC_CAST_PSSPRESOURCE(VertexDeclaration,VertexDeclaration);
	DYNAMIC_CAST_PSSPRESOURCE(VertexShader,VertexShader);
	DYNAMIC_CAST_PSSPRESOURCE(PixelShader,PixelShader);

	FPSSPBoundShaderState* BoundShaderState = new FPSSPBoundShaderState();
	BoundShaderState->VertexDeclaration = VertexDeclaration;
	BoundShaderState->VertexShader = VertexShader;
	BoundShaderState->PixelShader = PixelShader;

	// Make a list of the vertex stream strides that are used by the vertex declaration.
	for(UINT ElementIndex = 0;ElementIndex < VertexDeclaration->Elements.Num();ElementIndex++)
	{
		const FVertexElement& VertexElement = VertexDeclaration->Elements(ElementIndex);
		if(VertexElement.StreamIndex >= BoundShaderState->VertexStreamStrides.Num())
		{
			BoundShaderState->VertexStreamStrides.AddZeroed(VertexElement.StreamIndex + 1 - BoundShaderState->VertexStreamStrides.Num());
		}
		BoundShaderState->VertexStreamStrides(VertexElement.StreamIndex) = StreamStrides[VertexElement.StreamIndex];
	}

	return BoundShaderState;
}

FIndexBufferRHIRef FPatchedShaderStateProxyRHI::CreateIndexBuffer(UINT Stride,UINT Size,FResourceArrayInterface* ResourceArray,UBOOL bIsDynamic)
{
	return new FPSSPIndexBuffer();
}

void* FPatchedShaderStateProxyRHI::LockIndexBuffer(FIndexBufferRHIParamRef IndexBuffer,UINT Offset,UINT Size)
{
	return GetStaticBuffer();
}

void FPatchedShaderStateProxyRHI::UnlockIndexBuffer(FIndexBufferRHIParamRef IndexBuffer)
{
}

FVertexBufferRHIRef FPatchedShaderStateProxyRHI::CreateVertexBuffer(UINT Size,FResourceArrayInterface* ResourceArray,UBOOL bIsDynamic)
{
	return new FPSSPVertexBuffer();
}

void* FPatchedShaderStateProxyRHI::LockVertexBuffer(FVertexBufferRHIParamRef VertexBuffer,UINT Offset,UINT SizeRHI,UBOOL bReadOnly)
{
	return GetStaticBuffer();
}

void FPatchedShaderStateProxyRHI::UnlockVertexBuffer(FVertexBufferRHIParamRef VertexBuffer)
{
}

UBOOL FPatchedShaderStateProxyRHI::GetTextureMemoryStats( INT& AllocatedMemorySize, INT& AvailableMemorySize )
{
	return FALSE;
}

FTexture2DRHIRef FPatchedShaderStateProxyRHI::CreateTexture2D(UINT SizeX,UINT SizeY,BYTE Format,UINT NumMips,DWORD Flags)
{
	FPSSPTexture2D* Texture = new FPSSPTexture2D();
	Texture->bSRGB = (Flags & TexCreate_SRGB) != 0;
	Texture->Format = Format;
	Texture->bCubemap = FALSE;
	return Texture;
}

void* FPatchedShaderStateProxyRHI::LockTexture2D(FTexture2DRHIParamRef Texture,UINT MipIndex,UBOOL bIsDataBeingWrittenTo,UINT& DestStride,UBOOL bLockWithinMiptail)
{
	DestStride = 0;
	return GetStaticBuffer();
}

void FPatchedShaderStateProxyRHI::UnlockTexture2D(FTexture2DRHIParamRef Texture,UINT MipIndex,UBOOL bLockWithinMiptail)
{
}

FSurfaceRHIRef FPatchedShaderStateProxyRHI::CreateTargetableSurface(UINT SizeX,UINT SizeY,BYTE Format,FTexture2DRHIParamRef ResolveTargetTexture,UBOOL bSRGB,DWORD Flags,const TCHAR* UsageStr)
{
	FPSSPSurface* Surface = new FPSSPSurface();
	Surface->Format = Format;
	return Surface;
}

FSurfaceRHIRef FPatchedShaderStateProxyRHI::CreateTargetableCubeSurface(UINT SizeX,BYTE Format,FTextureCubeRHIParamRef ResolveTargetTexture,UBOOL bSRGB,ECubeFace CubeFace,DWORD Flags,const TCHAR* UsageStr)
{
	FPSSPSurface* Surface = new FPSSPSurface();
	Surface->Format = Format;
	return Surface;
}

INT FPatchedShaderStateProxyRHI::GetMipTailIdx(FTexture2DRHIParamRef Texture)
{
	return INDEX_NONE;
}

void FPatchedShaderStateProxyRHI::CopyTexture2D(FTexture2DRHIParamRef DstTexture, UINT MipIdx, INT BaseSizeX, INT BaseSizeY, INT Format, const TArray<struct FCopyTextureRegion2D>& Regions)
{
}

void FPatchedShaderStateProxyRHI::CopyMipToMipAsync(FTexture2DRHIParamRef SrcTexture, INT SrcMipIndex, FTexture2DRHIParamRef DestTexture, INT DestMipIndex, INT Size, FThreadSafeCounter& Counter)
{
}

void FPatchedShaderStateProxyRHI::FinalizeAsyncMipCopy(FTexture2DRHIParamRef SrcTexture, INT SrcMipIndex, FTexture2DRHIParamRef DestTexture, INT DestMipIndex)
{
}

FSharedMemoryResourceRHIRef FPatchedShaderStateProxyRHI::CreateSharedMemory(SIZE_T Size)
{
	return new FPSSPSharedMemoryResource();
}

FSharedTexture2DRHIRef FPatchedShaderStateProxyRHI::CreateSharedTexture2D(UINT SizeX,UINT SizeY,BYTE Format,UINT NumMips,FSharedMemoryResourceRHIParamRef SharedMemory,DWORD Flags)
{
	FPSSPSharedTexture2D* Texture = new FPSSPSharedTexture2D();
	Texture->bSRGB = (Flags & TexCreate_SRGB) != 0;
	Texture->Format = Format;
	Texture->bCubemap = FALSE;
	return Texture;
}

FTextureCubeRHIRef FPatchedShaderStateProxyRHI::CreateTextureCube(UINT Size,BYTE Format,UINT NumMips,DWORD Flags)
{
	FPSSPTextureCube* Texture = new FPSSPTextureCube();
	Texture->bSRGB = (Flags & TexCreate_SRGB) != 0;
	Texture->Format = Format;
	Texture->bCubemap = TRUE;
	return Texture;
}

void* FPatchedShaderStateProxyRHI::LockTextureCubeFace(FTextureCubeRHIParamRef Texture,UINT FaceIndex,UINT MipIndex,UBOOL bIsDataBeingWrittenTo,UINT& DestStride,UBOOL bLockWithinMiptail)
{
	DestStride = 0;
	return GetStaticBuffer();
}

void FPatchedShaderStateProxyRHI::UnlockTextureCubeFace(FTextureCubeRHIParamRef Texture,UINT FaceIndex,UINT MipIndex,UBOOL bLockWithinMiptail)
{
}

void FPatchedShaderStateProxyRHI::CopyToResolveTarget(FSurfaceRHIParamRef SourceSurface, UBOOL bKeepOriginalSurface, const FResolveParams& ResolveParams)
{
	// Reset the blend state to mimic D3D9Drv behavior.
	SetBlendState(TStaticBlendState<>::GetRHI());
}

void FPatchedShaderStateProxyRHI::CopyFromResolveTarget(FSurfaceRHIParamRef DestSurface)
{
}

void FPatchedShaderStateProxyRHI::CopyFromResolveTargetFast(FSurfaceRHIParamRef DestSurface)
{
}

FTexture2DRHIRef FPatchedShaderStateProxyRHI::GetSurfaceTargetableTexture(FSurfaceRHIParamRef Surface)
{
	return FTexture2DRHIRef();
}

void FPatchedShaderStateProxyRHI::ReadSurfaceData(FSurfaceRHIParamRef Surface,UINT MinX,UINT MinY,UINT MaxX,UINT MaxY,TArray<BYTE>& OutData,ECubeFace CubeFace)
{
}

void FPatchedShaderStateProxyRHI::SaveSurfaceToFileInMemory(FSurfaceRHIParamRef Surface,TArray<BYTE>& OutData,INT FileFormat)
{
}

INT FPatchedShaderStateProxyRHI::GetAvailablePhysicalTextureMemory()
{
	return 0;
}

FOcclusionQueryRHIRef FPatchedShaderStateProxyRHI::CreateOcclusionQuery()
{
	return new FPSSPOcclusionQuery();
}

UBOOL FPatchedShaderStateProxyRHI::GetOcclusionQueryResult(FOcclusionQueryRHIParamRef OcclusionQuery,DWORD& OutNumPixels,UBOOL bWait)
{
	OutNumPixels = 100;
	return TRUE;
}

void FPatchedShaderStateProxyRHI::BeginDrawingViewport(FViewportRHIParamRef Viewport)
{
	// Reset the render target to the back buffer to mim D3D9Drv behavior.
	SetRenderTarget(FSurfaceRHIRef(),FSurfaceRHIRef());
}

void FPatchedShaderStateProxyRHI::EndDrawingViewport(FViewportRHIParamRef Viewport,UBOOL bPresent,UBOOL bLockToVsync)
{
	// Reset the render target to the back buffer to mim D3D9Drv behavior.
	SetRenderTarget(FSurfaceRHIRef(),FSurfaceRHIRef());
}

FSurfaceRHIRef FPatchedShaderStateProxyRHI::GetViewportBackBuffer(FViewportRHIParamRef Viewport)
{
	FPSSPSurface* Surface = new FPSSPSurface();
	Surface->Format = PF_A8R8G8B8;
	return Surface;
}

DWORD FPatchedShaderStateProxyRHI::GetGPUFrameCycles()
{
	return 0;
}

DWORD FPatchedShaderStateProxyRHI::GetAvailableTextureMemory()
{
	return 512;
}

FViewportRHIRef FPatchedShaderStateProxyRHI::CreateViewport(void* WindowHandle,UINT SizeX,UINT SizeY,UBOOL bIsFullscreen)
{
	return new FPSSPViewport();
}

void FPatchedShaderStateProxyRHI::ResizeViewport(FViewportRHIParamRef Viewport,UINT SizeX,UINT SizeY,UBOOL bIsFullscreen)
{
}

void FPatchedShaderStateProxyRHI::Tick( FLOAT DeltaTime )
{
}

UBOOL FPatchedShaderStateProxyRHI::GetAvailableResolutions(TArray<FScreenResolutionArray>& ResolutionLists, UBOOL bIgnoreRefreshRate)
{
	FScreenResolutionArray ScreenResolutionArray;
	FScreenResolutionRHI ScreenResolution;
	ScreenResolution.Width = 640;
	ScreenResolution.Height = 480;
	ScreenResolution.RefreshRate = 60;
	ScreenResolutionArray.AddItem(ScreenResolution);
	ResolutionLists.AddItem(ScreenResolutionArray);
	return TRUE;
}

void FPatchedShaderStateProxyRHI::GetSupportedResolution(UINT& Width,UINT& Height)
{
	Width = 640;
	Height = 480;
}









void FPatchedShaderStateProxyRHI::SetViewport(UINT MinX,UINT MinY,FLOAT MinZ,UINT MaxX,UINT MaxY,FLOAT MaxZ)
{
}

void FPatchedShaderStateProxyRHI::SetScissorRect(UBOOL bEnable,UINT MinX,UINT MinY,UINT MaxX,UINT MaxY)
{
}

void FPatchedShaderStateProxyRHI::SetDepthBoundsTest(UBOOL bEnable,FLOAT MinZ,FLOAT MaxZ)
{
}

void FPatchedShaderStateProxyRHI::Clear(UBOOL bClearColor,const FLinearColor& Color,UBOOL bClearDepth,FLOAT Depth,UBOOL bClearStencil,DWORD Stencil)
{
}

void FPatchedShaderStateProxyRHI::KickCommandBuffer()
{
}

void FPatchedShaderStateProxyRHI::SuspendRendering()
{
}

void FPatchedShaderStateProxyRHI::ResumeRendering()
{
}

void FPatchedShaderStateProxyRHI::MSAAInitPrepass()
{
}

void FPatchedShaderStateProxyRHI::MSAAFixViewport()
{
}

void FPatchedShaderStateProxyRHI::MSAABeginRendering()
{
}


void FPatchedShaderStateProxyRHI::MSAAEndRendering(FTexture2DRHIParamRef DepthTexture, FTexture2DRHIParamRef ColorTexture)
{
}

void FPatchedShaderStateProxyRHI::MSAARestoreDepth(FTexture2DRHIParamRef DepthTexture)
{
}

void FPatchedShaderStateProxyRHI::BeginOcclusionQuery(FOcclusionQueryRHIParamRef OcclusionQuery)
{
}

void FPatchedShaderStateProxyRHI::EndOcclusionQuery(FOcclusionQueryRHIParamRef OcclusionQuery)
{
}

void FPatchedShaderStateProxyRHI::SetVertexShaderParameter(FVertexShaderRHIParamRef VertexShader,UINT BufferIndex,UINT BaseIndex,UINT NumBytes,const void* NewValue)
{
}

void FPatchedShaderStateProxyRHI::SetPixelShaderParameter(FPixelShaderRHIParamRef PixelShader,UINT BufferIndex,UINT BaseIndex,UINT NumBytes,const void* NewValue)
{
}

void FPatchedShaderStateProxyRHI::SetRenderTargetBias(FLOAT ColorBias)
{
}

void FPatchedShaderStateProxyRHI::SetRasterizerState(FRasterizerStateRHIParamRef NewState)
{
}

void FPatchedShaderStateProxyRHI::SetRasterizerStateImmediate(const FRasterizerStateInitializerRHI& ImmediateState)
{
}

void FPatchedShaderStateProxyRHI::SetViewParameters(const FSceneView* View,const FMatrix& ViewProjectionMatrix,const FVector4& ViewOrigin)
{
}

void FPatchedShaderStateProxyRHI::SetViewPixelParameters(const FSceneView* View,FPixelShaderRHIParamRef PixelShader,const class FShaderParameter* SceneDepthCalcParameter,const class FShaderParameter* ScreenPositionScaleBiasParameter)
{
}

void FPatchedShaderStateProxyRHI::SetShaderRegisterAllocation(UINT NumVertexShaderRegisters,UINT NumPixelShaderRegisters)
{
}

void FPatchedShaderStateProxyRHI::ReduceTextureCachePenalty(FPixelShaderRHIParamRef PixelShader)
{
}

void FPatchedShaderStateProxyRHI::SetDepthState(FDepthStateRHIParamRef NewState)
{
}

void FPatchedShaderStateProxyRHI::SetStencilState(FStencilStateRHIParamRef NewState)
{
}

void FPatchedShaderStateProxyRHI::BeginHiStencilRecord()
{
}

void FPatchedShaderStateProxyRHI::BeginHiStencilPlayback()
{
}

void FPatchedShaderStateProxyRHI::EndHiStencil()
{
}
