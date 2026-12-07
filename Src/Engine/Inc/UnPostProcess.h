/*=============================================================================
	UnPostProcess.h: Post process scene rendering definitions.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

/**
 * Encapsulates the data which is mirrored to render a post porcess effect parallel to the game thread.
 */
class FPostProcessSceneProxy
{
public:

	/** 
	 * Initialization constructor. 
	 * @param InEffect - post process effect to mirror in this proxy
	 */
	FPostProcessSceneProxy(const UPostProcessEffect* InEffect);

	/** 
	 * Destructor. 
	 */
	virtual ~FPostProcessSceneProxy()
	{

	}

	/**
	 * Indicate that this is the final post-processing effect in the DPG
	 */
	void TerminatesPostProcessChain(UBOOL bIsFinalEffect) 
	{ 
		FinalEffectInGroup = bIsFinalEffect ? 1 : 0; 
	}

	/**
	 * Render the post process effect
	 * Called by the rendering thread during scene rendering
	 * @param InDepthPriorityGroup - scene DPG currently being rendered
	 * @param View - current view
	 * @param CanvasTransform - same canvas transform used to render the scene
	 * @return TRUE if anything was rendered
	 */
	virtual UBOOL Render(UINT InDepthPriorityGroup,class FViewInfo& View,const FMatrix& CanvasTransform)
	{ 
		return FALSE; 
	}

	/** 
	 * Accessor
	 * @return DPG the pp effect should be rendered in
	 */
	FORCEINLINE UINT GetDepthPriorityGroup()
	{
		return DepthPriorityGroup;
	}

	/**
	 * PORT3240: retail proxy +4 bit 4 (ctor 0x10EB8940 copies UPostProcessEffect::bAffectsLightingOnly, +0x44 bit 3).
	 * FSceneRenderer::RenderPostProcessEffects renders an effect only in the pass whose flag matches (0x10F881B5).
	 * @return TRUE if the effect is rendered right after the lights, before fog and translucency
	 */
	FORCEINLINE UBOOL GetAffectsLightingOnly() const
	{
		return bAffectsLightingOnly;
	}

	/**
	 * Informs FSceneRenderer what to do during pre-pass. Overriden by the motion blur effect.
	 * @param MotionBlurParameters	- The parameters for the motion blur effect are returned in this struct.
	 * @return whether the effect needs to have velocities written during pre-pass.
	 */
	virtual UBOOL RequiresVelocities( struct FMotionBlurParameters &MotionBlurParameters ) const
	{
		return FALSE;
	}

	/**
	 * PORT3240: retail vtable slot 3 (base 0x10EB8C10 returns FALSE; the ambient occlusion proxy 0x10EBAF80 overrides it).
	 * FViewInfo ORs it into bRequiresPrevTransforms (0x10F926DD), which gates the previous-frame view matrix update in InitViews.
	 * @return whether the effect needs the previous frame's view transforms
	 */
	virtual UBOOL RequiresPrevTransforms( const class FViewInfo& View ) const
	{
		return FALSE;
	}

protected:
	/** DPG the pp effect should be rendered in */
	BITFIELD DepthPriorityGroup : UCONST_SDPG_NumBits;
	/** Whether this is the final post processing effect in the group */
	BITFIELD FinalEffectInGroup : 1;
	/** PORT3240: retail +4 bit 4, see GetAffectsLightingOnly */
	BITFIELD bAffectsLightingOnly : 1;
};


