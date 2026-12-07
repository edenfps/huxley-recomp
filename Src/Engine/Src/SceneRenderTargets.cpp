/*=============================================================================
	SceneRenderTargets.cpp: Scene render target implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "ScenePrivate.h"

/*-----------------------------------------------------------------------------
FSceneRenderTargets
-----------------------------------------------------------------------------*/

/** The global render targets used for scene rendering. */
TGlobalResource<FSceneRenderTargets> GSceneRenderTargets;

void FSceneRenderTargets::Allocate(UINT MinSizeX,UINT MinSizeY)
{
#if CONSOLE
	// force to always use the global screen sizes iot avoid reallocating the scene buffers
	MinSizeX = GScreenWidth;
	MinSizeY = GScreenHeight;
#endif

	if(BufferSizeX < MinSizeX || BufferSizeY < MinSizeY)
	{
		// Reinitialize the render targets for the given size.
		SetBufferSize( Max(BufferSizeX,MinSizeX), Max(BufferSizeY,MinSizeY) );

		// PORT3240: retail 0x10FB40CC / 0x10FB40D7 re-creates the targets with ReleaseResource + InitResource (vtable slots 6 / 5): the
		// resource is relinked at the head of GResourceList and initialised even if it was not initialised yet (not UpdateRHI).
		ReleaseResource();
		InitResource();
	}
}

void FSceneRenderTargets::BeginRenderingFilter()
{
	// Set the active filter color surface (FilterColor or FilterColor2, exe 0x10FB2CB0) as the render target
	// PORT3240: retail 0x10FB2D1A only sets the render target (no depth surface, no explicit viewport: D3D9 SetRenderTarget resets it to the
	// whole filter surface, which is what the 3240 RHISetViewport here set). Retail has no FinishRenderingFilter (see the header).
	RHISetRenderTarget( GetFilterColorSurface(), FSurfaceRHIRef());
}

/**
* Sets the scene color target and restores its contents if necessary
* @param bRestoreContents - if TRUE then copies contents of SceneColorTexture to the SceneColorSurface
*/
void FSceneRenderTargets::BeginRenderingSceneColor(UBOOL bRestoreContents)
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingSceneColor"));

	if(bRestoreContents)
	{
		// Initialize the scene color surface to its previously resolved contents.
		RHICopyFromResolveTarget(GetSceneColorSurface());
	}

	// Set the scene color surface as the render target, and the scene depth surface as the depth-stencil target.
	RHISetRenderTarget( GetSceneColorSurface(), GetSceneDepthSurface());
}

/**
* Called when finished rendering to the scene color surface
* @param bKeepChanges - if TRUE then the SceneColorSurface is resolved to the SceneColorTexture
*/
void FSceneRenderTargets::FinishRenderingSceneColor(UBOOL bKeepChanges)
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingSceneColor"));

	if(bKeepChanges)
	{
		// Resolve the scene color surface to the scene color texture.
		RHICopyToResolveTarget(GetSceneColorSurface(), TRUE, FResolveParams());
		// exe 0x10FB1380: nothing is pending any more
		bSceneColorUnresolved = FALSE;
	}
}

/**
* Sets the LDR version of the scene color target.
*/
void FSceneRenderTargets::BeginRenderingSceneColorLDR()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingSceneColorLDR"));

	// Set the light attenuation surface as the render target, and the scene depth buffer as the depth-stencil surface.
	RHISetRenderTarget(GetSceneColorLDRSurface(),GetSceneDepthSurface());
}

/**
* Called when finished rendering to the LDR version of the scene color surface.
* @param bKeepChanges - if TRUE then the SceneColorSurface is resolved to the LDR SceneColorTexture
* @param ResolveParams - optional resolve params
*/
void FSceneRenderTargets::FinishRenderingSceneColorLDR(UBOOL bKeepChanges,const FResolveParams& ResolveParams)
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingSceneColorLDR"));

	if(bKeepChanges)
	{
		// Resolve the scene color surface to the scene color texture.
		RHICopyToResolveTarget(GetSceneColorLDRSurface(), TRUE, ResolveParams);
	}
}


/**
* Saves a previously rendered scene color target
*/
void FSceneRenderTargets::ResolveSceneColor()
{
    SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("ResolveSceneColor"));
    RHICopyToResolveTarget(GetSceneColorSurface(), TRUE, FResolveParams());
	// exe 0x10FB15A0
	bSceneColorUnresolved = FALSE;
}

/**
* Sets the raw version of the scene color target.
*/
void FSceneRenderTargets::BeginRenderingSceneColorRaw()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingSceneColorRaw"));

	// Use the raw version of the scene color as the render target, and use the standard scene depth buffer as the depth-stencil surface.
	RHISetRenderTarget( GetSceneColorRawSurface(), GetSceneDepthSurface());
}

/**
 * Saves a previously rendered scene color surface in the raw bit format.
 */
void FSceneRenderTargets::SaveSceneColorRaw()
{
	RHICopyToResolveTarget(GetSceneColorRawSurface(), TRUE, FResolveParams());
}

/**
 * Restores a previously saved raw-scene color surface.
 */
void FSceneRenderTargets::RestoreSceneColorRaw()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("RestoreSceneColorRaw"));

	// Initialize the scene color surface to its previously resolved contents.
	RHICopyFromResolveTargetFast(GetSceneColorRawSurface());

	// Set the scene color surface as the render target, and the scene depth surface as the depth-stencil target.
	RHISetRenderTarget( GetSceneColorSurface(), GetSceneDepthSurface());
}

void FSceneRenderTargets::BeginRenderingPrePass()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingPrePass"));

	// Set the scene depth surface and a DUMMY buffer as color buffer
	// (as long as it's the same dimension as the depth buffer),
	RHISetRenderTarget( GetLightAttenuationSurface(), GetSceneDepthSurface());

	// Disable color writes since we only want z depths
	RHISetColorWriteEnable( FALSE);
}

void FSceneRenderTargets::FinishRenderingPrePass()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingPrePass"));

	// Re-enable color writes
	RHISetColorWriteEnable( TRUE);
}

void FSceneRenderTargets::BeginRenderingShadowVolumes()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingShadowVolumes"));

	// Make sure we are writing to the same depth stencil buffer as
	// BeginRenderingSceneColor and BeginRenderingLightAttenuation.
	//
	// Note that we're not actually writing anything to the color
	// buffer here. It could be anything with the same dimension.
	RHISetRenderTarget(GetLightAttenuationSurface(),GetSceneDepthSurface());
	RHISetColorWriteEnable(FALSE);
}

void FSceneRenderTargets::FinishRenderingShadowVolumes()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingShadowVolumes"));
	RHISetColorWriteEnable(TRUE);
}

void FSceneRenderTargets::BeginRenderingShadowDepth()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingShadowDepth"));

	if(GSupportsHardwarePCF || GSupportsFetch4)
	{
		// set the shadow z surface as the depth buffer
		// have to bind a color target that is the same size as the depth texture on platforms that support Hardware PCF and Fetch4
		RHISetRenderTarget(GetShadowDepthColorSurface(), GetShadowDepthZSurface());   
		// disable color writes since we only want z depths
		RHISetColorWriteEnable(FALSE);
	}
	else if( GSupportsDepthTextures)
	{
		// set the shadow z surface as the depth buffer
		RHISetRenderTarget(FSurfaceRHIRef(), GetShadowDepthZSurface());   
		// disable color writes since we only want z depths
		RHISetColorWriteEnable(FALSE);
	}
	else
	{
		// Set the shadow color surface as the render target, and the shadow z surface as the depth buffer
		RHISetRenderTarget(GetShadowDepthColorSurface(), GetShadowDepthZSurface());
	}
}

/**
* Called when finished rendering to the subject shadow depths so the surface can be copied to texture
* @param ResolveParams - optional resolve params
*/
void FSceneRenderTargets::FinishRenderingShadowDepth(const FResolveParams& ResolveParams)
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingShadowDepth"));

	if( GSupportsDepthTextures || GSupportsHardwarePCF || GSupportsFetch4)
	{
		// Resolve the shadow depth z surface.
		RHICopyToResolveTarget(GetShadowDepthZSurface(), FALSE, ResolveParams);
		// restore color writes
		RHISetColorWriteEnable(TRUE);
	}
	else
	{
		// Resolve the shadow depth color surface.
		RHICopyToResolveTarget(GetShadowDepthColorSurface(), FALSE, ResolveParams);
	}
}

#if SUPPORTS_VSM
void FSceneRenderTargets::BeginRenderingShadowVariance()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingShadowVariance"));
	// Set the shadow variance surface
	RHISetRenderTarget(GetShadowVarianceSurface(), FSurfaceRHIRef());
}

void FSceneRenderTargets::FinishRenderingShadowVariance(const FResolveParams& ResolveParams)
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingShadowVariance"));
	// Resolve the shadow variance surface.
	RHICopyToResolveTarget(GetShadowVarianceSurface(), FALSE,ResolveParams);
}

UINT FSceneRenderTargets::GetShadowVarianceTextureResolution() const
{
	return GShadowDepthBufferSize;
}
#endif //#if SUPPORTS_VSM

void FSceneRenderTargets::BeginRenderingLightAttenuation()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingLightAttenuation"));

	// Set the light attenuation surface as the render target, and the scene depth buffer as the depth-stencil surface.
	RHISetRenderTarget(GetLightAttenuationSurface(),GetSceneDepthSurface());
}

void FSceneRenderTargets::FinishRenderingLightAttenuation()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingLightAttenuation"));

	// Resolve the light attenuation surface.
	RHICopyToResolveTarget(GetLightAttenuationSurface(), FALSE, FResolveParams());
}

void FSceneRenderTargets::BeginRenderingDistortionAccumulation()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingDistortionAccumulation"));

	// use RGBA8 light target for accumulating distortion offsets	
	// R = positive X offset
	// G = positive Y offset
	// B = negative X offset
	// A = negative Y offset

	RHISetRenderTarget(GetLightAttenuationSurface(),GetSceneDepthSurface());
}

void FSceneRenderTargets::FinishRenderingDistortionAccumulation()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingDistortionAccumulation"));

	RHICopyToResolveTarget(GetLightAttenuationSurface(), FALSE, FResolveParams());
}

void FSceneRenderTargets::BeginRenderingDistortionDepth()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingDistortionDepth"));
}

void FSceneRenderTargets::FinishRenderingDistortionDepth()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingDistortionDepth"));
}

/** Starts rendering to the velocity buffer. */
void FSceneRenderTargets::BeginRenderingVelocities()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingVelocities"));

	// Set the motion blur velocity buffer as the render target, and the scene depth surface as the depth-stencil target.
	RHISetRenderTarget( GetVelocitySurface(), GetSceneDepthSurface());
}

/** Stops rendering to the velocity buffer. */
void FSceneRenderTargets::FinishRenderingVelocities()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingVelocities"));

	// Resolve the velocity buffer to a texture, so it can be read later.
	RHICopyToResolveTarget(GetVelocitySurface(), FALSE, FResolveParams());
}

void FSceneRenderTargets::BeginRenderingFogFrontfacesIntegralAccumulation()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingFogFrontfacesIntegralAccumulation"));
	RHISetRenderTarget(GetFogFrontfacesIntegralAccumulationSurface(),FSurfaceRHIRef());
}

void FSceneRenderTargets::FinishRenderingFogFrontfacesIntegralAccumulation()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingFogFrontfacesIntegralAccumulation"));

	RHICopyToResolveTarget(GetFogFrontfacesIntegralAccumulationSurface(), FALSE, FResolveParams());
}

void FSceneRenderTargets::BeginRenderingFogBackfacesIntegralAccumulation()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingFogBackfacesIntegralAccumulation"));
	RHISetRenderTarget(GetFogBackfacesIntegralAccumulationSurface(),FSurfaceRHIRef());
}

void FSceneRenderTargets::FinishRenderingFogBackfacesIntegralAccumulation()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingFogBackfacesIntegralAccumulation"));

	RHICopyToResolveTarget(GetFogBackfacesIntegralAccumulationSurface(), FALSE, FResolveParams());
}

void FSceneRenderTargets::ResolveSceneDepthTexture()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("ResolveSceneDepthTexture"));

	if(GSupportsDepthTextures)
	{
		// Resolve the scene depth surface.
		RHICopyToResolveTarget(GetSceneDepthSurface(), TRUE, FResolveParams());
	}
}

/** exe 0x10FB2E90 */
void FSceneRenderTargets::BeginRenderingAmbientOcclusion()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingAmbientOcclusion"));

	// The AO buffer is sampled from the scene color texture's depth channel / the scene color: make sure pending scene color changes are resolved first
	// (exe: only when depth textures are not supported, because then the depth is in the scene color alpha).
	if( !GSupportsDepthTextures && bSceneColorUnresolved )
	{
		ResolveSceneColor();
	}
	RHISetRenderTarget( GetAmbientOcclusionSurface(), FSurfaceRHIRef());
}

/** exe 0x10FB1D90 */
void FSceneRenderTargets::FinishRenderingAmbientOcclusion(const FResolveParams& ResolveParams)
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingAmbientOcclusion"));
	RHICopyToResolveTarget(GetAmbientOcclusionSurface(), FALSE, ResolveParams);
}

/** exe 0x10FB2F80 */
void FSceneRenderTargets::BeginRenderingAOHistory()
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("BeginRenderingAOHistory"));
	RHISetRenderTarget( GetAOHistorySurface(), FSurfaceRHIRef());
}

/** exe 0x10FB1E40 */
void FSceneRenderTargets::FinishRenderingAOHistory(const FResolveParams& ResolveParams)
{
	SCOPED_DRAW_EVENT(Event)(DEC_SCENE_ITEMS,TEXT("FinishRenderingAOHistory"));
	RHICopyToResolveTarget(GetAOHistorySurface(), FALSE, ResolveParams);
}

/** exe 0x10FB2900 */
void FSceneRenderTargets::CreateAmbientOcclusionTargets()
{
	if( GSystemSettings.RenderThreadSettings.bAllowAmbientOcclusion && AOBufferSizeX && AOBufferSizeY )
	{
		// two G16R16F buffers: the occlusion (and its filter ping-pong) and the temporal history
		RenderTargets[AmbientOcclusion].Texture = RHICreateTexture2D(AOBufferSizeX,AOBufferSizeY,PF_G16R16F,1,TexCreate_ResolveTargetable);
		RenderTargets[AmbientOcclusion].Surface = RHICreateTargetableSurface(
			AOBufferSizeX,AOBufferSizeY,PF_G16R16F,RenderTargets[AmbientOcclusion].Texture,FALSE,TargetSurfCreate_Dedicated,TEXT("AmbientOcclusion"));

		RenderTargets[AOHistory].Texture = RHICreateTexture2D(AOBufferSizeX,AOBufferSizeY,PF_G16R16F,1,TexCreate_ResolveTargetable);
		RenderTargets[AOHistory].Surface = RHICreateTargetableSurface(
			AOBufferSizeX,AOBufferSizeY,PF_G16R16F,RenderTargets[AOHistory].Texture,FALSE,TargetSurfCreate_Dedicated,TEXT("AOHistory"));
		// exe 0x10FB2900 sets +20: the new history contents are undefined
		bAOHistoryNeedsClear = TRUE;
	}
}

/** exe 0x10FB3D90 */
void FSceneRenderTargets::SetAOBufferFactor(UINT InFactor)
{
	check(IsInRenderingThread());
	InFactor = Max<UINT>(InFactor,1);
	AOBufferSizeX = Max<UINT>(BufferSizeX / InFactor,1);
	AOBufferSizeY = Max<UINT>(BufferSizeY / InFactor,1);
	if( InFactor != AOBufferFactor )
	{
		AOBufferFactor = InFactor;
		if( IsInitialized() )
		{
			// the AO buffers have the wrong size now: release them (and the history) and create them again
			RenderTargets[AmbientOcclusion].Texture.SafeRelease();
			RenderTargets[AmbientOcclusion].Surface.SafeRelease();
			RenderTargets[AOHistory].Texture.SafeRelease();
			RenderTargets[AOHistory].Surface.SafeRelease();
		}
		// PORT3240: retail 0x10FB3E75 creates the AO targets on every factor change, initialised or not (only the release is gated).
		CreateAmbientOcclusionTargets();
	}
}

UINT Aling(UINT Size, UINT Alignment)
{
	return (Size + Alignment - 1) & ~(Alignment - 1);
}

void FSceneRenderTargets::SetBufferSize( const UINT InBufferSizeX, const UINT InBufferSizeY )
{
	BufferSizeX = InBufferSizeX;
	BufferSizeY = InBufferSizeY;
	FilterDownsampleFactor = 4;
	FilterBufferSizeX = BufferSizeX / FilterDownsampleFactor + 2;
	FilterBufferSizeY = BufferSizeY / FilterDownsampleFactor + 2;

	FogAccumulationDownsampleFactor = 2;
	FogAccumulationBufferSizeX = BufferSizeX / FogAccumulationDownsampleFactor;
	FogAccumulationBufferSizeY = BufferSizeY / FogAccumulationDownsampleFactor;

	// exe 0x10FB4060: the AO buffer follows the scene buffer with the current factor (a plain size update, the targets are re-created by the caller)
	AOBufferSizeX = Max<UINT>(BufferSizeX / AOBufferFactor,1);
	AOBufferSizeY = Max<UINT>(BufferSizeY / AOBufferFactor,1);
}

void FSceneRenderTargets::InitDynamicRHI()
{
	if(BufferSizeX > 0 && BufferSizeY > 0)
	{
		// Don't use MSAA in the editor, for performance and to avoid dealing with MSAA hit proxy rendering.
		DWORD MultiSampleFlag = GIsEditor ? 0 : TargetSurfCreate_Multisample; 

		// Create the two filter surfaces (ping-pong pair, exe 0x10FB3310): A16B16G16R16 with HDR (bAllowFloatingPointRenderTargets), A8R8G8B8 otherwise; no MSAA.
		const EPixelFormat FilterFormat = GSystemSettings.bAllowFloatingPointRenderTargets ? PF_A16B16G16R16 : PF_A8R8G8B8;
		RenderTargets[FilterColor].Texture = RHICreateTexture2D(FilterBufferSizeX,FilterBufferSizeY,FilterFormat,1,TexCreate_ResolveTargetable);
		RenderTargets[FilterColor].Surface = RHICreateTargetableSurface(
			FilterBufferSizeX,FilterBufferSizeY,FilterFormat,RenderTargets[FilterColor].Texture,FALSE,TargetSurfCreate_Dedicated,TEXT("FilterColor"));
		// PORT3240: retail 0x10FB33EA-0x10FB34E2 creates no FilterColor2 texture: its dedicated surface (+0x288) also takes FilterColor's texture
		// (+0x50) as the resolve target. Readers sample each surface's own render target texture (GetFilterColorSourceTexture, 0x10ECBA50).
		RenderTargets[FilterColor2].Surface = RHICreateTargetableSurface(
			FilterBufferSizeX,FilterBufferSizeY,FilterFormat,RenderTargets[FilterColor].Texture,FALSE,TargetSurfCreate_Dedicated,TEXT("FilterColor2"));

		// PORT3240: retail 0x10FB34FB keeps the scene colour format in a local (no class member)
		EPixelFormat SceneColorBufferFormat = PF_FloatRGB;
		if(GSupportsDepthTextures)
		{
			// Create a texture to store the resolved scene depth, and a render-targetable surface to hold the unresolved scene depth.
			RenderTargets[SceneDepthZ].Texture = RHICreateTexture2D(BufferSizeX,BufferSizeY,PF_DepthStencil,1,TexCreate_ResolveTargetable|TexCreate_DepthStencil);
			RenderTargets[SceneDepthZ].Surface = RHICreateTargetableSurface(
				BufferSizeX,BufferSizeY,PF_DepthStencil,RenderTargets[SceneDepthZ].Texture,FALSE,MultiSampleFlag,TEXT("DefaultDepth"));
		}
		else
		{
			// Create a surface to store the unresolved scene depth.
			RenderTargets[SceneDepthZ].Surface = RHICreateTargetableSurface(
				BufferSizeX,BufferSizeY,PF_DepthStencil,FTexture2DRHIRef(),FALSE,TargetSurfCreate_Dedicated|MultiSampleFlag,TEXT("DefaultDepth"));
			// Allocate an alpha channel in the scene color texture to store the resolved scene depth.
			SceneColorBufferFormat = PF_FloatRGBA; 
		}

#if XBOX && !USE_NULL_RHI
		// Create a texture to store the resolved scene colors, and a dedicated render-targetable surface to hold the unresolved scene colors.
		const SIZE_T ExpandedSceneColorSize = RHICalculateTextureBytes(BufferSizeX,BufferSizeY,1,SceneColorBufferFormat);
		const SIZE_T RawSceneColorSize = RHICalculateTextureBytes(BufferSizeX,BufferSizeY,1,PF_A2B10G10R10);
		const SIZE_T SharedSceneColorSize = Max(ExpandedSceneColorSize,RawSceneColorSize);
		FSharedMemoryResourceRHIRef MemoryBuffer = RHICreateSharedMemory(SharedSceneColorSize);

		RenderTargets[SceneColor].Texture = RHICreateSharedTexture2D(BufferSizeX,BufferSizeY,SceneColorBufferFormat,1,MemoryBuffer,TexCreate_ResolveTargetable);
		RenderTargets[SceneColor].Surface = RHICreateTargetableSurface(
			BufferSizeX,BufferSizeY,SceneColorBufferFormat,RenderTargets[SceneColor].Texture,FALSE,TargetSurfCreate_Dedicated|MultiSampleFlag,TEXT("DefaultColor"));

		// Create a version of the scene color textures that represent the raw bits (i.e. that can do the resolves without any format conversion)
		RenderTargets[SceneColorRaw].Texture = RHICreateSharedTexture2D(BufferSizeX,BufferSizeY,PF_A2B10G10R10,1,MemoryBuffer,TexCreate_ResolveTargetable);
		RenderTargets[SceneColorRaw].Surface = RHICreateTargetableSurface(
			BufferSizeX,BufferSizeY,PF_A2B10G10R10,RenderTargets[SceneColorRaw].Texture,FALSE,TargetSurfCreate_Dedicated|MultiSampleFlag,TEXT("DefaultColorRaw"));
#else
		// Create a texture to store the resolved scene colors, and a dedicated render-targetable surface to hold the unresolved scene colors.
		RenderTargets[SceneColor].Texture = RHICreateTexture2D(BufferSizeX,BufferSizeY,SceneColorBufferFormat,1,TexCreate_ResolveTargetable);
		RenderTargets[SceneColor].Surface = RHICreateTargetableSurface(
			BufferSizeX,BufferSizeY,SceneColorBufferFormat,RenderTargets[SceneColor].Texture,FALSE,TargetSurfCreate_Dedicated|MultiSampleFlag,TEXT("DefaultColor"));
		RenderTargets[SceneColorRaw].Texture = RenderTargets[SceneColor].Texture;
		RenderTargets[SceneColorRaw].Surface = RenderTargets[SceneColor].Surface;
#endif

#if SUPPORTS_VSM
		// We need a 2-channel format to support VSM, and a dedicated surface to work with the filtering
		EPixelFormat ShadowVarianceFmt=PF_G16R16F;
		RenderTargets[ShadowVariance].Texture = RHICreateTexture2D(GetShadowVarianceTextureResolution(),GetShadowVarianceTextureResolution(), ShadowVarianceFmt,1,TexCreate_ResolveTargetable);
		RenderTargets[ShadowVariance].Surface = RHICreateTargetableSurface(
			GetShadowVarianceTextureResolution(),
			GetShadowVarianceTextureResolution(), 
			ShadowVarianceFmt,RenderTargets[ShadowVariance].Texture,
			FALSE,
			TargetSurfCreate_Dedicated,TEXT("ShadowVariance")
			);
#endif //#if SUPPORTS_VSM

		// Create a texture to store the resolved light attenuation values, and a render-targetable surface to hold the unresolved light attenuation values.
		RenderTargets[LightAttenuation].Texture = RHICreateTexture2D(BufferSizeX,BufferSizeY,PF_A8R8G8B8,1,TexCreate_ResolveTargetable);
		RenderTargets[LightAttenuation].Surface = RHICreateTargetableSurface(
			BufferSizeX,BufferSizeY,PF_A8R8G8B8,RenderTargets[LightAttenuation].Texture,FALSE,MultiSampleFlag,TEXT("LightAttenuation"));

		// PORT3240: retail 0x10FB39AE goes straight on to the AO targets - no hit proxy alias of the light attenuation target.

		// exe 0x10FB3310: the ambient occlusion buffer and its history are created right after the light attenuation buffer
		CreateAmbientOcclusionTargets();

		// PORT3240: the exe creates the velocity buffer, the shadow buffers and the fog buffers unconditionally (no bAllowMotionBlur / bAllowDynamicShadows /
		// bAllowFogVolumes checks in 0x10FB3310)
		{
			// Create a texture to store the resolved velocity 2d-vectors, and a render-targetable surface to hold them.
			RenderTargets[VelocityBuffer].Texture = RHICreateTexture2D(BufferSizeX,BufferSizeY,PF_G16R16,1,TexCreate_ResolveTargetable);
			RenderTargets[VelocityBuffer].Surface = RHICreateTargetableSurface(
				BufferSizeX,BufferSizeY,PF_G16R16,RenderTargets[VelocityBuffer].Texture,FALSE,MultiSampleFlag,TEXT("VelocityBuffer"));
		}

		{
			#if !PS3
				if ( !GSupportsDepthTextures && !IsValidRef(RenderTargets[ShadowDepthColor].Surface) )
				{
					//create the shadow depth color surface
					//platforms with GSupportsDepthTextures don't need a depth color target
					//platforms with GSupportsHardwarePCF still need a color target due to API restrictions (except PS3)
					RenderTargets[ShadowDepthColor].Texture = RHICreateTexture2D(GetShadowDepthTextureResolution(),GetShadowDepthTextureResolution(),PF_R32F,1,TexCreate_ResolveTargetable);
					RenderTargets[ShadowDepthColor].Surface = RHICreateTargetableSurface(
						GetShadowDepthTextureResolution(),GetShadowDepthTextureResolution(),PF_R32F,RenderTargets[ShadowDepthColor].Texture,FALSE,0,TEXT("ShadowDepthRT"));
				}
			#endif

			//create the shadow depth texture and/or surface
			if (GSupportsHardwarePCF)
			{
				// Create a depth texture, used to sample PCF values
				RenderTargets[ShadowDepthZ].Texture = RHICreateTexture2D(
					GetShadowDepthTextureResolution(),GetShadowDepthTextureResolution(),PF_FilteredShadowDepth,1,TexCreate_DepthStencil);
    
				// Don't create a dedicated surface
				RenderTargets[ShadowDepthZ].Surface = RHICreateTargetableSurface(
					GetShadowDepthTextureResolution(),
					GetShadowDepthTextureResolution(),
					PF_FilteredShadowDepth,
					RenderTargets[ShadowDepthZ].Texture,
					FALSE,
					0,
					TEXT("ShadowDepthZ")
					);
			}
			else if (GSupportsFetch4)
			{
				// Create a D24 depth stencil texture for use with Fetch4 shadows
				RenderTargets[ShadowDepthZ].Texture = RHICreateTexture2D(
					GetShadowDepthTextureResolution(),GetShadowDepthTextureResolution(),PF_D24,1,TexCreate_DepthStencil);
    
				// Don't create a dedicated surface
				RenderTargets[ShadowDepthZ].Surface = RHICreateTargetableSurface(
					GetShadowDepthTextureResolution(),
					GetShadowDepthTextureResolution(),
					PF_D24,
					RenderTargets[ShadowDepthZ].Texture,
					FALSE,
					0,
					TEXT("ShadowDepthZ")
					);
			}
			else
			{
				if( GSupportsDepthTextures )
				{
					// Create a texture to store the resolved shadow depth
					RenderTargets[ShadowDepthZ].Texture = RHICreateTexture2D(
						GetShadowDepthTextureResolution(),GetShadowDepthTextureResolution(),PF_ShadowDepth,1,TexCreate_ResolveTargetable);
				}
    
				// Create a dedicated depth-stencil target surface for shadow depth rendering.
				RenderTargets[ShadowDepthZ].Surface = RHICreateTargetableSurface(
					GetShadowDepthTextureResolution(),
					GetShadowDepthTextureResolution(),
					PF_ShadowDepth,
					RenderTargets[ShadowDepthZ].Texture,
					FALSE,
					TargetSurfCreate_Dedicated,
					TEXT("ShadowDepthZ")
					);
			}
		}
		
		{
#if !XBOX
			if (CanBlendWithFPRenderTarget(GRHIShaderPlatform))
			{
				//FogFrontfacesIntegralAccumulation texture and surface not used
				//allocate the highest precision render target with blending and filtering
				//@todo dw - ATI x1x00 cards don't filter this format!
				RenderTargets[FogBackfacesIntegralAccumulation].Texture = RHICreateTexture2D(FogAccumulationBufferSizeX,FogAccumulationBufferSizeY,SceneColorBufferFormat,1,TexCreate_ResolveTargetable);
				RenderTargets[FogBackfacesIntegralAccumulation].Surface = RHICreateTargetableSurface(
					FogAccumulationBufferSizeX,FogAccumulationBufferSizeY,SceneColorBufferFormat,RenderTargets[FogBackfacesIntegralAccumulation].Texture,FALSE,0,TEXT("FogBackfacesIntegralAccumulationRT"));
			}
			else
#endif
		    {
			    //have to use a low precision format that supports blending and filtering since the only fp format Xenon can blend to (7e3) doesn't have enough precision
			    RenderTargets[FogFrontfacesIntegralAccumulation].Texture = RHICreateTexture2D(FogAccumulationBufferSizeX,FogAccumulationBufferSizeY,PF_A8R8G8B8,1,TexCreate_ResolveTargetable);
			    RenderTargets[FogFrontfacesIntegralAccumulation].Surface = RHICreateTargetableSurface(
				    FogAccumulationBufferSizeX,FogAccumulationBufferSizeY,PF_A8R8G8B8,RenderTargets[FogFrontfacesIntegralAccumulation].Texture,FALSE,0,TEXT("FogFrontfacesIntegralAccumulationRT"));
    
			    RenderTargets[FogBackfacesIntegralAccumulation].Texture = RHICreateTexture2D(FogAccumulationBufferSizeX,FogAccumulationBufferSizeY,PF_A8R8G8B8,1,TexCreate_ResolveTargetable);
			    RenderTargets[FogBackfacesIntegralAccumulation].Surface = RHICreateTargetableSurface(
				    FogAccumulationBufferSizeX,FogAccumulationBufferSizeY,PF_A8R8G8B8,RenderTargets[FogBackfacesIntegralAccumulation].Texture,FALSE,0,TEXT("FogBackfacesIntegralAccumulationRT"));
		    }
	    }
	}

	// PORT3240: retail 0x10FB3C29 - the global RHI context (NULL on D3D9), then the scene color starts with nothing pending
	GlobalContext = NULL;
	bSceneColorUnresolved = FALSE;
}

/** PORT3240: retail layout of GSceneRenderTargets (0x123E7710); offsets from InitDynamicRHI 0x10FB3310, SetBufferSize 0x10FB4060. */
void FSceneRenderTargets::CheckRetailLayout()
{
	static_assert( STRUCT_OFFSET(FSceneRenderTargets,bAOHistoryNeedsClear) == 0x14, "PORT3240: retail +0x14 bAOHistoryNeedsClear" );
	static_assert( STRUCT_OFFSET(FSceneRenderTargets,bPostProcessOnlyFamily) == 0x18, "PORT3240: retail +0x18 (0x123E7728)" );
	static_assert( STRUCT_OFFSET(FSceneRenderTargets,bSceneColorUnresolved) == 0x1C, "PORT3240: retail +0x1C (0x123E772C)" );
	static_assert( STRUCT_OFFSET(FSceneRenderTargets,bFilterBufferFlag) == 0x20, "PORT3240: retail +0x20 filter ping-pong flag" );
	static_assert( STRUCT_OFFSET(FSceneRenderTargets,BufferSizeX) == 0x24, "PORT3240: retail +0x24 BufferSizeX (0x123E7734)" );
	static_assert( STRUCT_OFFSET(FSceneRenderTargets,FilterDownsampleFactor) == 0x2C, "PORT3240: retail +0x2C FilterDownsampleFactor" );
	static_assert( STRUCT_OFFSET(FSceneRenderTargets,FogAccumulationDownsampleFactor) == 0x38, "PORT3240: retail +0x38 FogAccumulationDownsampleFactor" );
	static_assert( STRUCT_OFFSET(FSceneRenderTargets,AOBufferFactor) == 0x44, "PORT3240: retail +0x44 AOBufferFactor" );
	static_assert( STRUCT_OFFSET(FSceneRenderTargets,RenderTargets) == 0x50, "PORT3240: retail +0x50 first scene render target (FilterColor)" );
	// Retail's 15 items (0x50..0x2A8) are 0x28 bytes each because its static D3D9 RHI holds the texture (8) and surface (28) by value:
	// FilterColor +0x50, DefaultColor +0x78 (targetable texture +0x94), DefaultDepth surface +0xD0, LightAttenuation +0x168,
	// VelocityBuffer +0x1E0, slot 13 +0x258, FilterColor2 surface +0x288, then bLightAttenuationEnabled +0x2A8 and the context +0x2AC.
	// This tree's dynamic RHI references are single pointers, so only the item order and count can match.
	static_assert( MAX_SCENE_RENDERTARGETS == 15 && FilterColor2 == 14 && UnusedTarget13 == 13 && FogBackfacesIntegralAccumulation == 12, "PORT3240: retail has 15 scene render target items in this order" );
	static_assert( STRUCT_OFFSET(FSceneRenderTargets,bLightAttenuationEnabled) == 0x50 + MAX_SCENE_RENDERTARGETS * sizeof(FSceneRenderTargetItem), "PORT3240: retail bLightAttenuationEnabled follows the items" );
	static_assert( STRUCT_OFFSET(FSceneRenderTargets,GlobalContext) == STRUCT_OFFSET(FSceneRenderTargets,bLightAttenuationEnabled) + 4, "PORT3240: retail context follows bLightAttenuationEnabled" );
}

void FSceneRenderTargets::ReleaseDynamicRHI()
{
	// make sure no scene render targets and textures are in use before releasing them
	RHISetRenderTarget(FSurfaceRHIRef(),FSurfaceRHIRef());

	for( INT RTIdx=0; RTIdx < MAX_SCENE_RENDERTARGETS; RTIdx++ )
	{
		RenderTargets[RTIdx].Texture.SafeRelease();
		RenderTargets[RTIdx].Surface.SafeRelease();
	}
}

UINT FSceneRenderTargets::GetShadowDepthTextureResolution() const
{
	return GShadowDepthBufferSize;
}

/*-----------------------------------------------------------------------------
FSceneTextureShaderParameters
-----------------------------------------------------------------------------*/

//
void FSceneTextureShaderParameters::Bind(const FShaderParameterMap& ParameterMap)
{
	// only used if Material has an expression that requires SceneColorTexture
	SceneColorTextureParameter.Bind(ParameterMap,TEXT("SceneColorTexture"),TRUE);
	// only used if Material has an expression that requires SceneDepthTexture
	SceneDepthTextureParameter.Bind(ParameterMap,TEXT("SceneDepthTexture"),TRUE);
	// only used if Material has an expression that requires SceneDepthTexture
	SceneDepthCalcParameter.Bind(ParameterMap,TEXT("MinZ_MaxZRatio"),TRUE);
	// only used if Material has an expression that requires ScreenPosition biasing
	ScreenPositionScaleBiasParameter.Bind(ParameterMap,TEXT("ScreenPositionScaleBias"),TRUE);
	// PORT3240 (exe 0x10FB1210): fifth parameter, the texel size of the scene buffers
	TexelSizeParameter.Bind(ParameterMap,TEXT("TexelSize"),TRUE);
}

//
void FSceneTextureShaderParameters::Set(const FSceneView* View,FShader* PixelShader, ESamplerFilter ColorFilter/*=SF_Nearest*/) const
{
	if (SceneColorTextureParameter.IsBound() == TRUE)
	{
		FSamplerStateRHIRef Filter;
		switch ( ColorFilter )
		{
			case SF_Linear:
				Filter = TStaticSamplerState<SF_Linear,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI();
				break;
			case SF_AnisotropicLinear:
				Filter = TStaticSamplerState<SF_AnisotropicLinear,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI();
				break;
			case SF_Nearest:
			default:
				Filter = TStaticSamplerState<SF_Nearest,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI();
				break;
		}

		// PORT3240: retail 0x10FB41D5..0x10FB421A: the LDR scene colour when the view uses it; otherwise, while the scene colour holds
		// changes that are not resolved yet (GSceneRenderTargets +0x1C), the scene colour render target's own texture (+0x94, sRGB bit
		// cleared); otherwise the resolve texture.
		SetTextureParameter(
			PixelShader->GetPixelShader(),
			SceneColorTextureParameter,
			Filter,
			View->bUseLDRSceneColor ? GSceneRenderTargets.GetSceneColorLDRTexture()
				: GSceneRenderTargets.IsSceneColorUnresolved() ? GSceneRenderTargets.GetSceneColorRenderTargetTexture()
				: GSceneRenderTargets.GetSceneColorTexture()
			);
	}
	if (SceneDepthTextureParameter.IsBound() == TRUE &&
		IsValidRef(GSceneRenderTargets.GetSceneDepthTexture()) == TRUE)
	{
		SetTextureParameter(
			PixelShader->GetPixelShader(),
			SceneDepthTextureParameter,
			TStaticSamplerState<SF_Nearest,AM_Clamp,AM_Clamp,AM_Clamp>::GetRHI(),
			GSceneRenderTargets.GetSceneDepthTexture()
			);
	}
	RHISetViewPixelParameters( View, PixelShader->GetPixelShader(), &SceneDepthCalcParameter, &ScreenPositionScaleBiasParameter );
	// PORT3240 (exe 0x10FB40E0): TexelSize = 1 / scene buffer size
	if (TexelSizeParameter.IsBound())
	{
		const FVector2D TexelSize(1.0f / (FLOAT)GSceneRenderTargets.GetBufferSizeX(), 1.0f / (FLOAT)GSceneRenderTargets.GetBufferSizeY());
		SetPixelShaderValue(PixelShader->GetPixelShader(), TexelSizeParameter, TexelSize);
	}
}

//
FArchive& operator<<(FArchive& Ar,FSceneTextureShaderParameters& Parameters)
{
	Ar << Parameters.SceneColorTextureParameter;
	Ar << Parameters.SceneDepthTextureParameter;
	Ar << Parameters.SceneDepthCalcParameter;
	Ar << Parameters.ScreenPositionScaleBiasParameter;
	// PORT3240 (exe 0x10FB26A0): the fifth parameter is serialized when licensee >= 4
	if( Ar.LicenseeVer() >= 4 || Ar.IsSaving() )
	{
		Ar << Parameters.TexelSizeParameter;
	}
	return Ar;
}

/*-----------------------------------------------------------------------------
FSceneRenderTargetProxy
-----------------------------------------------------------------------------*/

/**
* Constructor
*/
FSceneRenderTargetProxy::FSceneRenderTargetProxy()
:	SizeX(0)
,	SizeY(0)
{	
}

/**
* Set SizeX and SizeY of proxy and re-allocate scene targets as needed
*
* @param InSizeX - scene render target width requested
* @param InSizeY - scene render target height requested
*/
void FSceneRenderTargetProxy::SetSizes(UINT InSizeX,UINT InSizeY)
{
	SizeX = InSizeX;
	SizeY = InSizeY;

	if( IsInRenderingThread() )
	{
		GSceneRenderTargets.Allocate(SizeX,SizeY);
	}
	else
	{
		struct FRenderTargetSizeParams
		{
			UINT SizeX;
			UINT SizeY;
		};
		FRenderTargetSizeParams RenderTargetSizeParams = {SizeX,SizeY};
		ENQUEUE_UNIQUE_RENDER_COMMAND_ONEPARAMETER(
			RenderTargetAllocProxyCommand,
			FRenderTargetSizeParams,Parameters,RenderTargetSizeParams,
		{
			GSceneRenderTargets.Allocate(Parameters.SizeX, Parameters.SizeY);
		});
	}
}

/**
* @return RHI surface for setting the render target
*/
const FSurfaceRHIRef& FSceneRenderTargetProxy::GetRenderTargetSurface() const
{
	return GSceneRenderTargets.GetSceneColorSurface();
}

/**
* @return width of the scene render target this proxy will render to
*/
UINT FSceneRenderTargetProxy::GetSizeX() const
{
	return SizeX;
}

/**
* @return height of the scene render target this proxy will render to
*/
UINT FSceneRenderTargetProxy::GetSizeY() const
{
	return SizeY;
}

/**
* @return gamma this render target should be rendered with
*/
FLOAT FSceneRenderTargetProxy::GetDisplayGamma() const
{
	return 1.0f;
}
