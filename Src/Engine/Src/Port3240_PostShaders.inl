/*=============================================================================
	Port3240_PostShaders.inl (included from UberPostProcessEffect.cpp): type registration of the Webzen post process shaders (ambient occlusion, sun scatter).
	See Port3240_PostShaders.h. Registration order and arguments are those of the exe static constructors
	(0x11C6E400 .. 0x11C6FAA0; source file / entry point strings are the same, minimum version 460).
=============================================================================*/

#include "EnginePrivate.h"
#include "ScenePrivate.h"
#include "Port3240_PostShaders.h"

/*-----------------------------------------------------------------------------
	Ambient occlusion types (exe static constructors 0x11C6E400 .. 0x11C6F360)
-----------------------------------------------------------------------------*/

IMPLEMENT_SHADER_TYPE(,FDownsampleDepthVertexShader,TEXT("AmbientOcclusionShader"),TEXT("DownsampleDepthVertexMain"),SF_Vertex,460,0);
IMPLEMENT_SHADER_TYPE(,FDownsampleDepthPixelShader,TEXT("AmbientOcclusionShader"),TEXT("DownsampleDepthPixelMain"),SF_Pixel,460,0);

// The exe type names are the template instantiation with the commas removed ("...FDefaultQualityAOTRUE"): pasted through typedefs.
#define IMPLEMENT_AO_PIXEL_SHADER_TYPE(bArbitraryProjection) \
	typedef TAmbientOcclusionPixelShader<FDefaultQualityAO,bArbitraryProjection> TAmbientOcclusionPixelShaderFDefaultQualityAO##bArbitraryProjection; \
	IMPLEMENT_SHADER_TYPE(template<>,TAmbientOcclusionPixelShaderFDefaultQualityAO##bArbitraryProjection,TEXT("AmbientOcclusionShader"),TEXT("OcclusionPixelMain"),SF_Pixel,460,0);

IMPLEMENT_AO_PIXEL_SHADER_TYPE(TRUE)
IMPLEMENT_AO_PIXEL_SHADER_TYPE(FALSE)

IMPLEMENT_SHADER_TYPE(,FAmbientOcclusionVertexShader,TEXT("AmbientOcclusionShader"),TEXT("OcclusionVertexMain"),SF_Vertex,460,0);
IMPLEMENT_SHADER_TYPE(,FEdgePreservingFilterVertexShader,TEXT("AmbientOcclusionShader"),TEXT("FilterVertexMain"),SF_Vertex,460,0);

#define IMPLEMENT_EDGE_FILTER_SHADER_TYPE(NumSamples) \
	IMPLEMENT_SHADER_TYPE(template<>,TEdgePreservingFilterPixelShader<NumSamples>,TEXT("AmbientOcclusionShader"),TEXT("FilterPixelMain"),SF_Pixel,460,0);
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(2)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(4)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(6)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(8)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(10)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(12)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(14)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(16)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(18)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(20)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(22)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(24)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(26)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(28)
IMPLEMENT_EDGE_FILTER_SHADER_TYPE(30)

IMPLEMENT_SHADER_TYPE(,FHistoryUpdateVertexShader,TEXT("AmbientOcclusionShader"),TEXT("HistoryUpdateVertexMain"),SF_Vertex,460,0);
IMPLEMENT_SHADER_TYPE(,FStaticHistoryUpdatePixelShader,TEXT("AmbientOcclusionShader"),TEXT("StaticHistoryUpdatePixelMain"),SF_Pixel,460,0);

IMPLEMENT_MATERIAL_SHADER_TYPE(template<>,TAOMeshVertexShader<1>,TEXT("AmbientOcclusionMeshShaders"),TEXT("MeshHistoryUpdateVertexMain"),SF_Vertex,460,0);
IMPLEMENT_MATERIAL_SHADER_TYPE(template<>,TAOMeshVertexShader<0>,TEXT("AmbientOcclusionMeshShaders"),TEXT("MeshAOMaskVertexMain"),SF_Vertex,460,0);

IMPLEMENT_SHADER_TYPE(template<>,TAOMaskPixelShader<AO_OcclusionMask>,TEXT("AmbientOcclusionShader"),TEXT("OcclusionMaskPixelMain"),SF_Pixel,460,0);
IMPLEMENT_SHADER_TYPE(template<>,TAOMaskPixelShader<AO_HistoryMask>,TEXT("AmbientOcclusionShader"),TEXT("HistoryMaskPixelMain"),SF_Pixel,460,0);
IMPLEMENT_SHADER_TYPE(template<>,TAOMaskPixelShader<AO_HistoryUpdate>,TEXT("AmbientOcclusionShader"),TEXT("DynamicHistoryUpdatePixelMain"),SF_Pixel,460,0);

IMPLEMENT_SHADER_TYPE(template<>,TAOApplyPixelShader<AOApply_Normal>,TEXT("AmbientOcclusionShader"),TEXT("AOApplyMain"),SF_Pixel,460,0);
IMPLEMENT_SHADER_TYPE(template<>,TAOApplyPixelShader<AOApply_ReadFromAOHistory>,TEXT("AmbientOcclusionShader"),TEXT("AOApplyMain"),SF_Pixel,460,0);
IMPLEMENT_SHADER_TYPE(template<>,TAOApplyPixelShader<AOApply_ApplyFog>,TEXT("AmbientOcclusionShader"),TEXT("AOAndFogApplyMain"),SF_Pixel,460,0);
IMPLEMENT_SHADER_TYPE(template<>,TAOApplyPixelShader<AOApply_ApplyFogReadFromHistory>,TEXT("AmbientOcclusionShader"),TEXT("AOAndFogApplyMain"),SF_Pixel,460,0);

/*-----------------------------------------------------------------------------
	Sun scatter types (exe static constructors 0x11C6FA20, 0x11C6FA80)
-----------------------------------------------------------------------------*/

IMPLEMENT_SHADER_TYPE(,FSunScatterPixelShader,TEXT("SunScatterPixelShader"),TEXT("Main"),SF_Pixel,460,0);
IMPLEMENT_SHADER_TYPE(,FRadialFilterPixelShader,TEXT("SunScatterPixelShader"),TEXT("RadialFilterMain"),SF_Pixel,460,0);
