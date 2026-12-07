/*=============================================================================
	Port3240_PostPasses.h: the 3240 sun scatter and ambient occlusion render passes (Port3240_PostPasses.cpp).
=============================================================================*/

#ifndef __PORT3240_POSTPASSES_H__
#define __PORT3240_POSTPASSES_H__

/**
 * The render thread copy of the ambient occlusion effect's tweakables (exe FAmbientOcclusionPostProcessSceneProxy +8 .. +95, copied from the effect
 * properties +108 .. +192 by the proxy constructor 0x10EB9A00: same order as the UAmbientOcclusionEffect properties).
 */
struct FAmbientOcclusionSettings
{
	FLinearColor OcclusionColor;
	FLOAT OcclusionPower;
	FLOAT OcclusionScale;
	FLOAT OcclusionBias;
	FLOAT MinOcclusion;
	FLOAT OcclusionRadius;
	FLOAT OcclusionAttenuation;
	/** exe +40: OcclusionQuality as a dword; non zero = the AO buffer is half resolution */
	INT OcclusionQuality;
	FLOAT OcclusionFadeoutMinDistance;
	FLOAT OcclusionFadeoutMaxDistance;
	FLOAT HaloDistanceThreshold;
	FLOAT HaloDistanceScale;
	FLOAT HaloOcclusion;
	FLOAT EdgeDistanceThreshold;
	FLOAT EdgeDistanceScale;
	FLOAT FilterDistanceScale;
	INT FilterSize;
	FLOAT HistoryConvergenceTime;
	FLOAT HistoryWeightConvergenceTime;
};

/**
 * exe 0x10ECB0E0 FAmbientOcclusionPostProcessSceneProxy::Render.
 * @return FALSE when the effect cannot render (no HDR / SM2 / disabled), TRUE when the passes ran
 */
extern UBOOL Port3240_RenderAmbientOcclusion(UINT InDepthPriorityGroup,class FViewInfo& View,const FAmbientOcclusionSettings& Settings);

/** exe 0x10ED5020 FSunScatterPostProcessSceneProxy::Render. */
extern UBOOL Port3240_RenderSunScatter(class FViewInfo& View,const FRotator& SunDirection,const FColor& ScatteringColor,FLOAT Falloff,FLOAT MaxOcclusionDepth);

#endif
