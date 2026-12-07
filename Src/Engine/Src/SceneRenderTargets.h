/*=============================================================================
	SceneRenderTargets.h: Scene render target definitions.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

/**
 * Encapsulates the render targets used for scene rendering.
 */
class FSceneRenderTargets : public FRenderResource
{
public:

	/** Destructor. */
	virtual ~FSceneRenderTargets() {}

	/**
	 * Checks that scene render targets are ready for rendering a view family of the given dimensions.
	 * If the allocated render targets are too small, they are reallocated.
	 */
	void Allocate(UINT MinSizeX,UINT MinSizeY);

	/**
	 * PORT3240 (exe 0x10FB2CB0): renders into the active filter surface. FilterColor and FilterColor2 are a ping-pong pair of dedicated surfaces
	 * (flag at exe +32, initially set): the active target is FilterColor while the flag is set and FilterColor2 otherwise; SwapFilterBuffers (0x10FB11D0) toggles it.
	 * Retail has no FinishRenderingFilter: a filter pass is BeginRenderingFilter, draw, SwapFilterBuffers, and the next reader samples the written
	 * surface's own render target texture (GetFilterColorSourceTexture) - nothing is resolved.
	 */
	void BeginRenderingFilter();

	/** exe 0x10FB11D0: toggles which of the two filter buffers is the render target. */
	UBOOL SwapFilterBuffers()
	{
		bFilterBufferFlag = !bFilterBufferFlag;
		return bFilterBufferFlag;
	}

	/**
	 * PORT3240 (exe 0x10ECBA50): the render target texture of the filter surface that is NOT the current target, i.e. the one written by the
	 * previous pass (exe +0x29C = FilterColor2 surface +0x14 while the flag is set, +0x6C = FilterColor surface +0x14 otherwise). Returned by value
	 * like the exe (out parameter, AddRef'd). Retail has no other filter texture accessor (nothing reads the +0x50 resolve texture).
	 */
	FTexture2DRHIRef GetFilterColorSourceTexture() const
	{
		return RHIGetSurfaceTargetableTexture(bFilterBufferFlag ? RenderTargets[FilterColor2].Surface : RenderTargets[FilterColor].Surface);
	}

	/**
	 * PORT3240 (exe 0x10FB3D90): sets the ambient occlusion buffer downsample factor (1 = full, 2 = half resolution). Reallocates the AO targets when the factor changed.
	 */
	void SetAOBufferFactor(UINT InFactor);
	/** exe 0x10FB2900: creates the AO buffer and its history when ambient occlusion is allowed. */
	void CreateAmbientOcclusionTargets();
	/** exe 0x10FB2E90: resolves pending scene color and sets the AO buffer as the render target (no depth). */
	void BeginRenderingAmbientOcclusion();
	/** exe 0x10FB1D90 */
	void FinishRenderingAmbientOcclusion(const FResolveParams& ResolveParams = FResolveParams());
	/** exe 0x10FB2F80 */
	void BeginRenderingAOHistory();
	/** exe 0x10FB1E40 */
	void FinishRenderingAOHistory(const FResolveParams& ResolveParams = FResolveParams());

	/**
	 * exe +28 / 0x10FB2680: set by the post process passes that draw into the scene color surface without resolving (sun scatter, AO apply: "dword_123E772C = 1");
	 * ResolveSceneColor / FinishRenderingSceneColor(TRUE) clear it. ResolveSceneColorIfPending (0x10FB2680) resolves when it is set.
	 */
	void SetSceneColorUnresolved() { bSceneColorUnresolved = TRUE; }
	/** PORT3240: FSceneRenderer::Render ORs each pass's "drew into scene colour" result into the flag (retail "dword_123E772C |= ..." at
	    0x10F960AC, 0x10F96205, 0x10F962C1, 0x10F963A0, ...) instead of resolving after every pass. */
	void MarkSceneColorUnresolved(UBOOL bDirty) { bSceneColorUnresolved |= bDirty; }
	UBOOL IsSceneColorUnresolved() const { return bSceneColorUnresolved; }
	void ResolveSceneColorIfPending() { if( bSceneColorUnresolved ) ResolveSceneColor(); }
	/**
	 * PORT3240: retail GSceneRenderTargets +0x94, the scene colour render target's own (targetable) texture. While the scene colour is
	 * unresolved retail samples it instead of the resolve texture: FSceneTextureShaderParameters::Set 0x10FB41E8, FinishRenderViewTarget
	 * 0x110ABC34 / 0x110ABDD7.
	 */
	FTexture2DRHIRef GetSceneColorRenderTargetTexture() const { return RHIGetSurfaceTargetableTexture(RenderTargets[SceneColor].Surface); }

	/**
	 * Sets the scene color target and restores its contents if necessary
	 * @param bRestoreContents - if TRUE then copies contents of SceneColorTexture to the SceneColorSurface
	 */
	void BeginRenderingSceneColor(UBOOL bRestoreContents = FALSE);
	/**
	 * Called when finished rendering to the scene color surface
	 * @param bKeepChanges - if TRUE then the SceneColorSurface is resolved to the SceneColorTexture
	 */
	void FinishRenderingSceneColor(UBOOL bKeepChanges = TRUE);

    /**
     * Resolve a previously rendered scene color surface.
     */
    void ResolveSceneColor();	// retail 0x10FB15A0 takes no parameters (always resolves the whole surface)

    /**
     * Sets the LDR version of the scene color target.
     */
    void BeginRenderingSceneColorLDR();
    /**
     * Called when finished rendering to the LDR version of the scene color surface.
     * @param bKeepChanges - if TRUE then the SceneColorSurface is resolved to the LDR SceneColorTexture
	 * @param ResolveParams - optional resolve params
     */
    void FinishRenderingSceneColorLDR(UBOOL bKeepChanges = TRUE, const FResolveParams& ResolveParams = FResolveParams());

	/**
	 * Saves a previously rendered scene color surface in the raw bit format.
	 */
	void SaveSceneColorRaw();

	/**
	 * Restores a previously saved raw-scene color surface.
	 */
	void RestoreSceneColorRaw();

    /**
     * Sets the raw version of the scene color target.
     */
    void BeginRenderingSceneColorRaw();

    /** Called to start rendering the depth pre-pass. */
	void BeginRenderingPrePass();

	/** Called when finished rendering the depth pre-pass. */
	void FinishRenderingPrePass();

	void BeginRenderingShadowVolumes();
	void FinishRenderingShadowVolumes();

	void BeginRenderingShadowDepth();
	/**
	* Called when finished rendering to the subject shadow depths so the surface can be copied to texture
	* @param ResolveParams - optional resolve params
	*/
	void FinishRenderingShadowDepth(const FResolveParams& ResolveParams = FResolveParams());

	void BeginRenderingLightAttenuation();
	void FinishRenderingLightAttenuation();

	void BeginRenderingDistortionAccumulation();
	void FinishRenderingDistortionAccumulation();

	void BeginRenderingDistortionDepth();
	void FinishRenderingDistortionDepth();

	/** Starts rendering to the velocity buffer. */
	void BeginRenderingVelocities();

	/** Stops rendering to the velocity buffer. */
	void FinishRenderingVelocities();

	void BeginRenderingFogFrontfacesIntegralAccumulation();
	void FinishRenderingFogFrontfacesIntegralAccumulation();

	void BeginRenderingFogBackfacesIntegralAccumulation();
	void FinishRenderingFogBackfacesIntegralAccumulation();

	void ResolveSceneDepthTexture();

	// PORT3240: retail has no BeginRenderingHitProxies / FinishRenderingHitProxies (nothing references the +0x258 item's surface);
	// hit proxies render into the view's own render target (FSceneRenderer::RenderHitProxies 0x11032030).

	/**
	 * Creates/releases render targets based on the current System Settings
	 */
	void ApplySystemSettings();

	// FRenderResource interface.
	virtual void InitDynamicRHI();
	virtual void ReleaseDynamicRHI();

	// Texture Accessors.
	// PORT3240: retail has no GetFilterColorTexture (filter readers use GetFilterColorSourceTexture, exe 0x10ECBA50)
	const FTexture2DRHIRef& GetAmbientOcclusionTexture() const { return RenderTargets[AmbientOcclusion].Texture; }
	const FTexture2DRHIRef& GetAOHistoryTexture() const { return RenderTargets[AOHistory].Texture; }
	const FTexture2DRHIRef& GetSceneColorRawTexture() const { return RenderTargets[SceneColorRaw].Texture; }
	const FTexture2DRHIRef& GetSceneColorTexture() const { return RenderTargets[SceneColor].Texture; }
	const FTexture2DRHIRef& GetSceneColorLDRTexture() const { return RenderTargets[LightAttenuation].Texture; }
	const FTexture2DRHIRef& GetSceneDepthTexture() const { return RenderTargets[SceneDepthZ].Texture; }
	const FTexture2DRHIRef& GetShadowDepthZTexture() const { return RenderTargets[ShadowDepthZ].Texture; }
	const FTexture2DRHIRef& GetShadowDepthColorTexture() const { return RenderTargets[ShadowDepthColor].Texture; }
	const FTexture2DRHIRef& GetLightAttenuationTexture() const { return RenderTargets[LightAttenuation].Texture; }
	const FTexture2DRHIRef& GetVelocityTexture() const { return RenderTargets[VelocityBuffer].Texture; }
	const FTexture2DRHIRef& GetFogFrontfacesIntegralAccumulationTexture() const { return RenderTargets[FogFrontfacesIntegralAccumulation].Texture; }	
	const FTexture2DRHIRef& GetFogBackfacesIntegralAccumulationTexture() const { return RenderTargets[FogBackfacesIntegralAccumulation].Texture; }
	
	/** 
	* Allows substitution of a 1x1 white texture in place of the light attenuation buffer when it is not needed;
	* this improves shader performance and removes the need for redundant Clears
	*/
	void SetLightAttenuationMode(UBOOL bEnabled) { bLightAttenuationEnabled = bEnabled; }
	const FTextureRHIRef& GetEffectiveLightAttenuationTexture() const 
	{
		if( bLightAttenuationEnabled )
		{
			return *(FTextureRHIRef*)&RenderTargets[LightAttenuation].Texture;
		}
		else
		{
			return GWhiteTexture->TextureRHI;
		}
	}
	
	// Surface Accessors.
	const FSurfaceRHIRef& GetFilterColorSurface() const { return bFilterBufferFlag ? RenderTargets[FilterColor].Surface : RenderTargets[FilterColor2].Surface; }
	const FSurfaceRHIRef& GetAmbientOcclusionSurface() const { return RenderTargets[AmbientOcclusion].Surface; }
	const FSurfaceRHIRef& GetAOHistorySurface() const { return RenderTargets[AOHistory].Surface; }
	const FSurfaceRHIRef& GetSceneColorRawSurface() const { return RenderTargets[SceneColorRaw].Surface; }
	const FSurfaceRHIRef& GetSceneColorSurface() const { return RenderTargets[SceneColor].Surface; }
	const FSurfaceRHIRef& GetSceneColorLDRSurface() const { return RenderTargets[LightAttenuation].Surface; }
	const FSurfaceRHIRef& GetSceneDepthSurface() const { return RenderTargets[SceneDepthZ].Surface; }
	const FSurfaceRHIRef& GetShadowDepthZSurface() const { return RenderTargets[ShadowDepthZ].Surface; }
	const FSurfaceRHIRef& GetShadowDepthColorSurface() const { return RenderTargets[ShadowDepthColor].Surface; }
	const FSurfaceRHIRef& GetLightAttenuationSurface() const { return RenderTargets[LightAttenuation].Surface; }
	const FSurfaceRHIRef& GetVelocitySurface() const { return RenderTargets[VelocityBuffer].Surface; }
	const FSurfaceRHIRef& GetFogFrontfacesIntegralAccumulationSurface() const { return RenderTargets[FogFrontfacesIntegralAccumulation].Surface; }
	const FSurfaceRHIRef& GetFogBackfacesIntegralAccumulationSurface() const { return RenderTargets[FogBackfacesIntegralAccumulation].Surface; }

	UINT GetShadowDepthTextureResolution() const;	

	UINT GetBufferSizeX() const { return BufferSizeX; }
	UINT GetBufferSizeY() const { return BufferSizeY; }
	void SetBufferSize( const UINT InBufferSizeX, const UINT InBufferSizeY );

	UINT GetFilterDownsampleFactor() const { return FilterDownsampleFactor; }

	UINT GetFilterBufferSizeX() const { return FilterBufferSizeX; }
	UINT GetFilterBufferSizeY() const { return FilterBufferSizeY; }

	/** exe +20: set when the AO targets were (re)created; the AO history must be cleared before it is used */
	UBOOL GetAOHistoryNeedsClear() const { return bAOHistoryNeedsClear; }
	void ClearAOHistoryNeedsClear() { bAOHistoryNeedsClear = FALSE; }

	/** exe +68 / +72 / +76 */
	UINT GetAOBufferFactor() const { return AOBufferFactor; }
	UINT GetAOBufferSizeX() const { return AOBufferSizeX; }
	UINT GetAOBufferSizeY() const { return AOBufferSizeY; }

	UINT GetFogAccumulationDownsampleFactor() const { return FogAccumulationDownsampleFactor; }
	UINT GetFogAccumulationBufferSizeX() const { return FogAccumulationBufferSizeX; }
	UINT GetFogAccumulationBufferSizeY() const { return FogAccumulationBufferSizeY; }

#if SUPPORTS_VSM
	void BeginRenderingShadowVariance();
	void FinishRenderingShadowVariance(const FResolveParams& ResolveParams);
	const FTexture2DRHIRef& GetShadowVarianceTexture() const { return RenderTargets[ShadowVariance].Texture; }
	const FSurfaceRHIRef& GetShadowVarianceSurface() const { return RenderTargets[ShadowVariance].Surface; }
	UINT GetShadowVarianceTextureResolution() const;
#endif //#if SUPPORTS_VSM

	/** Checks the class layout against retail (GSceneRenderTargets 0x123E7710); defined in SceneRenderTargets.cpp. */
	static void CheckRetailLayout();

protected:
	// Constructor.
	FSceneRenderTargets(): bAOHistoryNeedsClear(FALSE), bPostProcessOnlyFamily(FALSE), bSceneColorUnresolved(FALSE), bFilterBufferFlag(TRUE),
		BufferSizeX(0), BufferSizeY(0), FilterDownsampleFactor(0), FilterBufferSizeX(0), FilterBufferSizeY(0),
		AOBufferFactor(2), AOBufferSizeX(0), AOBufferSizeY(0), bLightAttenuationEnabled(TRUE), GlobalContext(NULL) {}

	// PORT3240: members in retail order (GSceneRenderTargets 0x123E7710, FRenderResource base 0x14 bytes). Retail has no
	// SceneColorBufferFormat member: InitDynamicRHI 0x10FB3310 keeps the scene colour format in a local.
private:

	/** PORT3240 (exe +0x14) */
	UBOOL bAOHistoryNeedsClear;
public:
	/**
	 * PORT3240 (exe +0x18, 0x123E7728): set by the render commands of BeginRenderingViewFamily (1 = post process only family, 0 = scene;
	 * 0x10F99183 / 0x10F99505) and by the uber post process upscale (0x10ED4C03); FinishRenderViewTarget 0x110AB790 skips its upscale when set.
	 */
	UBOOL bPostProcessOnlyFamily;
private:
	/** PORT3240 (exe +0x1C): scene color surface holds changes that are not resolved to the texture yet */
	UBOOL bSceneColorUnresolved;
	/** PORT3240 (exe +0x20): TRUE while FilterColor is the filter render target, FALSE while it is FilterColor2 */
	UBOOL bFilterBufferFlag;

	/** exe +0x24 / +0x28 */
	UINT BufferSizeX;
	UINT BufferSizeY;

	/** exe +0x2C / +0x30 / +0x34 (SetBufferSize 0x10FB4060) */
	UINT FilterDownsampleFactor;
	UINT FilterBufferSizeX;
	UINT FilterBufferSizeY;

	/** exe +0x38 / +0x3C / +0x40 */
	UINT FogAccumulationDownsampleFactor;
	UINT FogAccumulationBufferSizeX;
	UINT FogAccumulationBufferSizeY;

	/** PORT3240 (exe +0x44, +0x48, +0x4C): ambient occlusion buffer downsample factor and size */
	UINT AOBufferFactor;
	UINT AOBufferSizeX;
	UINT AOBufferSizeY;

	enum ESceneRenderTargetTypes
	{
		// Render target for post process filter colors.
        FilterColor=0,
		// Render target for scene colors.
		SceneColor,
		// Render target for scene colors (resolved as raw-bits).
		SceneColorRaw,
		// Render target for scene depths.
		SceneDepthZ,
		// Render target for shadow depths.
		ShadowDepthZ,
		// Render target for shadow depths as color.
		ShadowDepthColor,
		// Render target for shadow variance depths
		ShadowVariance,
		// Render target for light attenuation values.
		LightAttenuation,
		// PORT3240 (exe 0x10FB2900): ambient occlusion buffer and its history (G16R16F, AO buffer size)
		AmbientOcclusion,
		AOHistory,
		// Render target for motion velocity 2D-vectors.
		VelocityBuffer,
		// Render target that accumulates fog volume frontface integrals
		FogFrontfacesIntegralAccumulation,
		// Render target that accumulates fog volume backface integrals
		FogBackfacesIntegralAccumulation,
		// PORT3240: retail keeps this slot (exe +0x258) but never creates it and has no hit proxy accessors; the only reads are the
		// AO apply pixel shaders' texture parameter (0x10EC5880 / 0x10EC5A30 / 0x10EC5BE0 / 0x10EC5D90), which get its NULL texture.
		UnusedTarget13,
		// PORT3240 (exe 0x10FB3310 "FilterColor2"): second filter surface, the ping-pong partner of FilterColor. It has no texture of its own
		// (exe +0x280 stays NULL): the surface resolves into FilterColor's texture (+0x50) and is sampled through its own render target texture.
		FilterColor2,
		// Max scene RTs available
        MAX_SCENE_RENDERTARGETS
	};

	enum ESceneRenderTargetFlags
	{

	};

	/**
	* Single render target item consists of a render surface and its resolve texture
	*/
	struct FSceneRenderTargetItem
	{
		FSceneRenderTargetItem() 
			: Flags(0) 
		{
		}
		/** texture for resolving to */
		FTexture2DRHIRef Texture;
		/** surface to render to */
		FSurfaceRHIRef Surface;
        /** combination of ESceneRenderTargetFlags */
		DWORD Flags;
	};
	/** static array of all the scene render targets (exe +0x50; retail items are 0x28 bytes - texture +0, surface +8, flags +0x24 - because its
	    static D3D9 RHI holds them by value, ours are pointer-sized references; see CheckRetailLayout) */
	FSceneRenderTargetItem RenderTargets[MAX_SCENE_RENDERTARGETS];	
	/** if TRUE we use the light attenuation buffer otherwise the 1x1 white texture is used (retail +0x2A8, right after the items) */
	UBOOL bLightAttenuationEnabled;
	/**
	 * PORT3240 (retail +0x2AC): retail's RHI takes a command context; InitDynamicRHI 0x10FB3C29 stores the global context here
	 * (0x110CFA70, always NULL on D3D9). This tree's RHI has no contexts, so it is only kept for the layout.
	 */
	void* GlobalContext;
};

/** The global render targets used for scene rendering. */
extern TGlobalResource<FSceneRenderTargets> GSceneRenderTargets;

/**
* Proxy render target that wraps an existing render target RHI resource
*/
class FSceneRenderTargetProxy : public FRenderTarget
{
public:
	/**
	* Constructor
	*/
	FSceneRenderTargetProxy();

	/**
	* Set SizeX and SizeY of proxy and re-allocate scene targets as needed
	*
	* @param InSizeX - scene render target width requested
	* @param InSizeY - scene render target height requested
	*/
	void SetSizes(UINT InSizeX,UINT InSizeY);

	// FRenderTarget interface

	/**
	* @return width of the scene render target this proxy will render to
	*/
	virtual UINT GetSizeX() const;

	/**
	* @return height of the scene render target this proxy will render to
	*/
	virtual UINT GetSizeY() const;	

	/**
	* @return gamma this render target should be rendered with
	*/
	virtual FLOAT GetDisplayGamma() const;

	/**
	* @return RHI surface for setting the render target
	*/
	virtual const FSurfaceRHIRef& GetRenderTargetSurface() const;

private:

	/** scene render target width requested */
	UINT SizeX;
	/** scene render target height requested */
	UINT SizeY;
};


