/*=============================================================================
	ShaderPrecacher.cpp - Implementation of patched shader precaching.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "ShaderPrecacher.h"
#include "PatchedShaderStateProxyRHI.h"
#include "SceneRenderTargets.h"
#include "ShaderPrecacherPrivate.h"

/** The time threshold for precaching before it starts playing the loading screen. */
#define MAX_PRECACHING_TIME_BEFORE_LOADING_SCREEN	0.5

/** The set of patched shader states which are waiting to be precached. */
static TArray<FPatchedShaderState> GDeferredPatchedShaderStates;

/** A counter shared by the game and rendering thread that tracks the number of pending patched shader states. */
static FThreadSafeCounter GNumPendingPatchedShaderStates;

void PrecachePatchedShaders(FViewport* Viewport,const FPatchedShaderStateSet& PatchedShaderStates)
{
	FPatchedShaderStatePrecacher* PatchedShaderStatePrecacher = new FPatchedShaderStatePrecacher();

	// Copy the new patched shader states into an array to pass to the rendering thread.
	TArray<FPatchedShaderState>* NewPatchedShaderStates = new TArray<FPatchedShaderState>();
	for(FPatchedShaderStateSet::TConstIterator It(PatchedShaderStates);It;It.Next())
	{
		// Only precache the shader state if it's needed for the current light-map detail level.
		if(	(GSystemSettings.bAllowDirectionalLightMaps && It->bNeededForDirectionalLightMaps) ||
			(!GSystemSettings.bAllowDirectionalLightMaps && It->bNeededForSimpleLightMaps))
		{
			NewPatchedShaderStates->AddItem(*It);
		}
	}
	debugf(TEXT("Enqueued %u patched shader states for precaching."),NewPatchedShaderStates->Num());

	// Set the counter used to track the rendering thread's progress.
	GNumPendingPatchedShaderStates.Increment(NewPatchedShaderStates->Num());

	// Pass the any new patched shader states to the rendering thread.
	const DOUBLE StartTime = appSeconds();
	ENQUEUE_UNIQUE_RENDER_COMMAND_THREEPARAMETER(
		BeginPrecachingPatchedShaders,
		TArray<FPatchedShaderState>*,NewPatchedShaderStates,NewPatchedShaderStates,
		FViewport*,Viewport,Viewport,
		FPatchedShaderStatePrecacher*,PatchedShaderStatePrecacher,PatchedShaderStatePrecacher,
		{
			// Append the new patched shader states to the existing deferred patched shader states.
			GDeferredPatchedShaderStates.Append(*NewPatchedShaderStates);

			// Free the array used to pass the patched shader states from the game thread.
			delete NewPatchedShaderStates;

			// Initialize the patched shader state precacher.
			PatchedShaderStatePrecacher->Register(TRUE);
			PatchedShaderStatePrecacher->ViewportRHI = Viewport->GetViewportRHI();
		});

	// Wait for the rendering thread to finish processing the pending patched shader states.
	UBOOL bLoadingMovieStarted = FALSE;
	while(GNumPendingPatchedShaderStates.GetValue() > 0)
	{
		// Flush rendering commands to ensure that the rendering thread's health is checked and window messages are pumped.
		FlushRenderingCommands();

		// If precaching has taken more than half a second, display the loading movie.
		if((appSeconds() - StartTime) > MAX_PRECACHING_TIME_BEFORE_LOADING_SCREEN)
		{
			// Only start the loading movie if it or another movie isn't already playing.
			if(!GFullScreenMovie->GameThreadIsMoviePlaying(TEXT("")))
			{
				GFullScreenMovie->GameThreadPlayMovie(MM_LoopFromMemory, TEXT("Startup.sfd"));
				bLoadingMovieStarted = TRUE;
			}
		}
	};

	// Destroy the patched shader state precacher.
	ENQUEUE_UNIQUE_RENDER_COMMAND_ONEPARAMETER(
		DestroyPatchedShaderPrecacher,
		FPatchedShaderStatePrecacher*,PatchedShaderStatePrecacher,PatchedShaderStatePrecacher,
		{
			delete PatchedShaderStatePrecacher;
		});
	PatchedShaderStatePrecacher = NULL;

	// Stop the loading movie after precaching is done.
	if(bLoadingMovieStarted)
	{
		GFullScreenMovie->GameThreadStopMovie();
	}

	// Log the time it took to precache.
	debugf(TEXT("Finished precaching patched shader states in %f seconds."),appSeconds() - StartTime);
}

UBOOL FPatchedShaderStatePrecacher::IsTickable()
{
	check(IsInRenderingThread());
	return GDeferredPatchedShaderStates.Num() > 0;
}

void FPatchedShaderStatePrecacher::Tick(FLOAT DeltaTime)
{
	if(GDeferredPatchedShaderStates.Num())
	{
		const DOUBLE StartTime = appSeconds();

		// Ensure that the minimum required render targets have been created
		GSceneRenderTargets.Allocate(1,1);

		// Use the viewport provided to PrecachePatchedShaders for precaching.
		check(IsValidRef(ViewportRHI));
		RHIBeginDrawingViewport(ViewportRHI);

		do
		{
			// Process the most recently enqueued shader.
			const FPatchedShaderState PatchedShaderState = GDeferredPatchedShaderStates.Pop();

			// Look up the patched shader state's shaders.
			FShader* VertexShader = PatchedShaderState.VertexShader.GetShader();
			FShader* PixelShader = PatchedShaderState.PixelShader.GetShader();

			// Only precache the patched shader state if the vertex shader is found.  If the shader has been recompiled, it won't have the same GUID
			// so GetShader may return NULL.
			if(VertexShader)
			{
				// Set a render target of the appropriate format.
				// This must be done before setting textures, as RHISetRenderTarget resets texture bindings.
				FSurfaceRHIRef RenderTarget;
				switch(PatchedShaderState.RenderTargetFormat)
				{
				case PF_FloatRGB:
				case PF_FloatRGBA:
					RenderTarget = GSceneRenderTargets.GetSceneColorSurface();
					break;
				case PF_G16R16:
					if(IsValidRef(GSceneRenderTargets.GetVelocitySurface()))
					{
						RenderTarget = GSceneRenderTargets.GetVelocitySurface();
					}
					break;
				case PF_A8R8G8B8:
				default:
					RenderTarget = GSceneRenderTargets.GetLightAttenuationSurface();
					break;	
				};

				if(RenderTarget)
				{
					RHISetRenderTarget(RenderTarget,FSurfaceRHIRef());
				}

				// Create the vertex declaration.
				FVertexDeclarationElementList VertexDeclarationElements;
				for(INT ElementIndex = 0;
					ElementIndex < PatchedShaderState.VertexDeclarationElements.Num() && ElementIndex < MaxVertexElementCount;
					ElementIndex++)
				{
					const FVertexElement& Element = PatchedShaderState.VertexDeclarationElements(ElementIndex);
					VertexDeclarationElements.AddItem(Element);
				}
				FVertexDeclarationRHIRef VertexDeclaration = RHICreateVertexDeclaration(VertexDeclarationElements);

				// Pad the vertex stream strides list to the right size.
				TArray<INT> PaddedVertexStrides;
				PaddedVertexStrides.Empty(MaxVertexElementCount);
				PaddedVertexStrides.AddZeroed(MaxVertexElementCount);
				appMemcpy(
					&PaddedVertexStrides(0),
					&PatchedShaderState.VertexStreamStrides(0),
					PatchedShaderState.VertexStreamStrides.Num() * sizeof(INT)
					);

				// Create and set the bound shader state.
				FBoundShaderStateRHIRef BoundShaderState = RHICreateBoundShaderState(
					VertexDeclaration,
					(DWORD*)&PaddedVertexStrides(0),
					VertexShader->GetVertexShader(),
					PixelShader ? PixelShader->GetPixelShader() : FPixelShaderRHIRef()
					);
				RHISetBoundShaderState(BoundShaderState);

				// Set all the vertex streams to the dummy vertex buffer.
				static TGlobalResource<FPatchedShaderPrecacheVertexBuffer> GPatchedShaderPrecacheVertexBuffer;
				for(INT StreamIndex = 0;StreamIndex < PatchedShaderState.VertexStreamStrides.Num();StreamIndex++)
				{
					RHISetStreamSource(
						StreamIndex,
						GPatchedShaderPrecacheVertexBuffer.VertexBufferRHI,
						PatchedShaderState.VertexStreamStrides(StreamIndex),
						FALSE,
						0,
						1
						);
				}
				for(INT StreamIndex = PatchedShaderState.VertexStreamStrides.Num();StreamIndex < MaxVertexElementCount;StreamIndex++)
				{
					RHISetStreamSource(StreamIndex,FVertexBufferRHIParamRef(),0,FALSE,0,1);
				}

				// Set the vertex shader boolean constants.
				for(INT ConstantIndex = 0;ConstantIndex < PatchedShaderState.VertexShaderBooleanConstants.Num();ConstantIndex++)
				{
					const FPatchedShaderState::FBooleanConstantValue& BooleanConstant = PatchedShaderState.VertexShaderBooleanConstants(ConstantIndex);
					RHISetVertexShaderParameterB(VertexShader->GetVertexShader(),BooleanConstant.BufferIndex,BooleanConstant.Index,BooleanConstant.Value);
				}

				if(PixelShader)
				{
					// Set all the textures to a dummy texture of the appropriate type.
					static TMap<BYTE,FPatchedShaderPrecacheTextureSet> GPatchedShaderPrecacheTextures;
					for(INT TextureIndex = 0;TextureIndex < PatchedShaderState.Textures.Num();TextureIndex++)
					{
						const FPatchedShaderState::FTextureBinding& PatchedShaderTexture = PatchedShaderState.Textures(TextureIndex);

						if(PatchedShaderTexture.Domain != FPatchedShaderState::FTextureBinding::TD_Unbound)
						{
							// Find or create a texture set for this texture's format.
							FPatchedShaderPrecacheTextureSet* TextureSet = GPatchedShaderPrecacheTextures.Find(PatchedShaderTexture.Format);
							if(!TextureSet)
							{
								TextureSet = &GPatchedShaderPrecacheTextures.Set(
									PatchedShaderTexture.Format,
									FPatchedShaderPrecacheTextureSet(PatchedShaderTexture.Format)
									);
							}

							// Choose the appropriate texture from the set.
							const UINT SRGBIndex = PatchedShaderTexture.bSRGB ? 1 : 0;
							FPatchedShaderPrecacheTexture* Texture;
							switch(PatchedShaderTexture.Domain)
							{
							case FPatchedShaderState::FTextureBinding::TD_Cubemap:
								Texture = TextureSet->TextureCube[SRGBIndex];
								break;
							default:
								Texture = TextureSet->Texture2D[SRGBIndex];
								break;
							};

							// Bind the texture.
							RHISetSamplerState(
								PixelShader->GetPixelShader(),
								TextureIndex,
								RHICreateSamplerState(PatchedShaderTexture.SamplerState),
								Texture->TextureRHI,
								PatchedShaderTexture.bSRGB
								);
						}
						else
						{
							RHISetSamplerState(
								PixelShader->GetPixelShader(),
								TextureIndex,
								TStaticSamplerState<>::GetRHI(),
								FTextureRHIParamRef(),
								FALSE
								);
						}
					}

					// Set the pixel shader boolean constants.
					for(INT ConstantIndex = 0;ConstantIndex < PatchedShaderState.PixelShaderBooleanConstants.Num();ConstantIndex++)
					{
						const FPatchedShaderState::FBooleanConstantValue& BooleanConstant = PatchedShaderState.PixelShaderBooleanConstants(ConstantIndex);
						RHISetPixelShaderParameterB(PixelShader->GetPixelShader(),BooleanConstant.BufferIndex,BooleanConstant.Index,BooleanConstant.Value);
					}
				}

				// Set the blend state and color write mask.
				FBlendStateRHIRef BlendState = RHICreateBlendState(PatchedShaderState.BlendState);
				RHISetBlendState(BlendState);
				RHISetColorWriteMask(PatchedShaderState.ColorWriteMask);

				// Wrap the draw call in an occlusion query so we can flush the draw call to the driver and include the driver's patching time
				// in the timeslice.
				FOcclusionQueryRHIRef OcclusionQuery = RHICreateOcclusionQuery();
				RHIBeginOcclusionQuery(OcclusionQuery);

				// Draw a degenerate triangle using the current patched shader state.
				RHIDrawPrimitive(
					PT_TriangleList,
					0,
					1
					);
				RHIEndOcclusionQuery(OcclusionQuery);

				// Wait for the draw call to make it to the driver.
				DWORD NumPixels = 0;
				RHIGetOcclusionQueryResult(OcclusionQuery,NumPixels,TRUE);

				// Restore the render target and color write mask.
				RHISetColorWriteMask(CW_RED|CW_GREEN|CW_BLUE|CW_ALPHA);
				RHISetRenderTarget(FSurfaceRHIRef(),FSurfaceRHIRef());
			}
			
			// Update the counter that the game thread is checking to track completion of the precaching.
			GNumPendingPatchedShaderStates.Decrement(1);
		}
		while(	GDeferredPatchedShaderStates.Num() &&
				(appSeconds() - StartTime) < 1.0/30.0);

		// We're done drawing to the provided viewport.
		RHIEndDrawingViewport(ViewportRHI,FALSE,FALSE);
	}
	else
	{
		// If there aren't any patched shaders to precache, release our reference to the viewport.
		ViewportRHI.SafeRelease();
	}
}

FShader* FPatchedShaderState::FSoftShaderRef::GetShader() const
{
	if(ShaderType && PersistentId.IsValid())
	{
		return ShaderType->FindShaderById(PersistentId);
	}
	else
	{
		return NULL;
	}
}
void FPatchedShaderState::CalcHash()
{
	Hash = 0;
	Hash ^= GetTypeHash(VertexStreamStrides);
	Hash ^= GetTypeHash(VertexDeclarationElements);
	Hash ^= GetTypeHash(VertexShader);
	Hash ^= GetTypeHash(PixelShader);
	Hash ^= GetTypeHash(Textures);
	Hash ^= GetTypeHash(VertexShaderBooleanConstants);
	Hash ^= GetTypeHash(PixelShaderBooleanConstants);
	Hash ^= GetTypeHash(BlendState);
	Hash ^= GetTypeHash(ColorWriteMask);
	Hash ^= GetTypeHash(RenderTargetFormat);
}

FArchive& operator<<(FArchive& Ar,FPatchedShaderState& PatchedShaderState)
{
	Ar	<< PatchedShaderState.Hash
		<< PatchedShaderState.bNeededForSimpleLightMaps
		<< PatchedShaderState.bNeededForDirectionalLightMaps
		<< PatchedShaderState.VertexStreamStrides
		<< PatchedShaderState.VertexDeclarationElements
		<< PatchedShaderState.VertexShader
		<< PatchedShaderState.PixelShader
		<< PatchedShaderState.Textures
		<< PatchedShaderState.VertexShaderBooleanConstants
		<< PatchedShaderState.PixelShaderBooleanConstants
		<< PatchedShaderState.BlendState
		<< PatchedShaderState.ColorWriteMask
		<< PatchedShaderState.RenderTargetFormat;

	if(Ar.IsLoading())
	{
		// Recalculate the hash, since the pointers may be different now.
		PatchedShaderState.CalcHash();
	}

	return Ar;
}

UBOOL operator==(const FPatchedShaderState& A,const FPatchedShaderState& B)
{
	return	A.Hash == B.Hash
		&&	A.VertexStreamStrides == B.VertexStreamStrides
		&&	A.VertexDeclarationElements == B.VertexDeclarationElements
		&&	A.VertexShader == B.VertexShader
		&&	A.PixelShader == B.PixelShader
		&&	A.Textures == B.Textures
		&&	A.VertexShaderBooleanConstants == B.VertexShaderBooleanConstants
		&&	A.PixelShaderBooleanConstants == B.PixelShaderBooleanConstants
		&&	A.BlendState == B.BlendState
		&&	A.ColorWriteMask == B.ColorWriteMask
		&&	A.RenderTargetFormat == B.RenderTargetFormat;
}
