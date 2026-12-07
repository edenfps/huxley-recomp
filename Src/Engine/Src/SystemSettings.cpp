/*=============================================================================
	ScalabilityOptions.cpp: Unreal engine HW compat scalability system.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "UnTerrain.h"
#include "EngineSpeedTreeClasses.h"
#include "EngineDecalClasses.h"
#include "SceneRenderTargets.h"

/*-----------------------------------------------------------------------------
	FSystemSettings
-----------------------------------------------------------------------------*/

/**
 * PORT3240: the ini key tables of the exe (read 0x10AE36D0, write 0x10AE5750, log 0x10AE4E70): 19 switches, 5 integers, 2 floats. Compared to the 2007
 * tables the keys FOGVOLUMES, ONEFRAMEGPULAG, USEVSYNC, ALLOWD3D10 and MAXMULTISAMPLES are gone, COLORBALANCE and FoliageDrawRadiusMultiplier are new, the
 * shadow filter bias, screen percentage etc. are unchanged. (The AMBIENTOCCLUSION / SUNSCATTER / HDRRENDERING keys of an earlier port were invented:
 * the exe takes those settings from the user's UHuxleySystemSettings through ApplyNewSettings; HDR is the FLOATINGPOINTRENDERTARGETS dword.)
 */
#define PROPERTY_TEXT_TO_ADDRESS_MAPPING											\
	/** Helper struct for all switches/ boolean config values. */					\
	struct { const TCHAR* Name; UBOOL* SwitchPtr; } Switches[] =					\
	{																				\
		{ TEXT("STATICDECALS")				, &bAllowStaticDecals },				\
		{ TEXT("DYNAMICDECALS")				, &bAllowDynamicDecals },				\
		{ TEXT("DYNAMICLIGHTS")				, &bAllowDynamicLights },				\
		{ TEXT("DYNAMICSHADOWS")			, &bAllowDynamicShadows },				\
		{ TEXT("LIGHTENVIRONMENTSHADOWS")	, &bAllowLightEnvironmentShadows },		\
		{ TEXT("COMPOSITEDYNAMICLIGHTS")	, &bUseCompositeDynamicLights },		\
		{ TEXT("DIRECTIONALLIGHTMAPS")		, &bAllowDirectionalLightMaps },		\
		{ TEXT("MOTIONBLUR")				, &bAllowMotionBlur },					\
		{ TEXT("DEPTHOFFIELD")				, &bAllowDepthOfField },				\
		{ TEXT("BLOOM")						, &bAllowBloom },						\
		{ TEXT("QUALITYBLOOM")				, &bUseHighQualityBloom },				\
		{ TEXT("SPEEDTREELEAVES")			, &bAllowSpeedTreeLeaves },				\
		{ TEXT("SPEEDTREEFRONDS")			, &bAllowSpeedTreeFronds },				\
		{ TEXT("ONLYSTREAMINTEXTURES")		, &bOnlyStreamInTextures },				\
		{ TEXT("LENSFLARES")				, &bAllowLensFlares },					\
		{ TEXT("FLOATINGPOINTRENDERTARGETS"), &bAllowFloatingPointRenderTargets },	\
		{ TEXT("TRILINEAR")					, &bUseTrilinearFiltering },			\
		{ TEXT("UpscaleScreenPercentage")	, &bUpscaleScreenPercentage },			\
		{ TEXT("COLORBALANCE")				, &bAllowColorBalance },				\
	};																				\
																					\
	/** Helper struct for all integer config values */								\
	struct { const TCHAR* Name; INT* IntValuePtr; } IntValues[] =					\
	{																				\
		{ TEXT("SKELETALMESHLODBIAS")		, &SkeletalMeshLODBias },				\
		{ TEXT("PARTICLELODBIAS")			, &ParticleLODBias },					\
		{ TEXT("DETAILMODE")				, &DetailMode },						\
		{ TEXT("SHADOWFILTERQUALITYBIAS")	, &ShadowFilterQualityBias },			\
		{ TEXT("MAXANISOTROPY")				, &MaxAnisotropy },						\
	};																				\
																					\
	/** Helper struct for all float config values. */								\
	struct { const TCHAR* Name; FLOAT* FloatValuePtr; } FloatValues[] =				\
	{																				\
		{ TEXT("SCREENPERCENTAGE")			, &ScreenPercentage },					\
		{ TEXT("FoliageDrawRadiusMultiplier"), &FoliageDrawRadiusMultiplier },		\
	};																				\


/**
 * Constructor, initializing all member variables (exe 0x10AE3F80): the settings block takes its defaults from FSystemSettingsData (0x10AE3510 /
 * 0x10AE3640), the five scalability presets are default settings blocks too, there is exactly one instance.
 */
FSystemSettings::FSystemSettings()
:	bIsRunningOnVistaAndDX9			( FALSE )
,	bAllowOneFrameGPULag			( TRUE )
// For Delta's MS Performance test configurations
,	bOverrideResolution				( FALSE )
,	OverriddenResolutionX			( 0 )
,	OverriddenResolutionY			( 0 )
,	bAllowD3D10						( FALSE )
,	bSetupForEditorMode				( FALSE )
// System configuration
,	CPUMemory						( 0 )
,	CPUFrequency					( 0 )
,	CPUCount						( 0 )
,	CPUVendorString					( TEXT("Unknown") )
,	GPUShaderModel					( 0 )
,	GPUMemory						( 0 )
,	GPUVendorId						( INDEX_NONE )
,	GPUDeviceId						( INDEX_NONE )
{
	static INT InstanceCount = 0;
	InstanceCount++;
	check(InstanceCount == 1);

	// Renderthread state (exe 0x10AE3F80: dwords 10, 12, 6, 19, 96, 26, 27 of the settings block).
	RenderThreadSettings.bAllowMotionBlur		= bAllowMotionBlur;
	RenderThreadSettings.bAllowAmbientOcclusion	= bAllowAmbientOcclusion;
	RenderThreadSettings.bAllowDynamicShadows	= bAllowDynamicShadows;
	RenderThreadSettings.bAllowFogVolumes		= bAllowFogVolumes;
	RenderThreadSettings.MaxMultiSamples		= MaxMultiSamples;
	RenderThreadSettings.MinShadowResolution	= MinShadowResolution;
	RenderThreadSettings.MaxShadowResolution	= MaxShadowResolution;
}

/** exe 0x10AE3A70: the preset of scalability level 1..5 (FSL_Level1 .. FSL_Level5). */
FSystemSettingsData& FSystemSettings::GetAppCompatBucket(INT Level)
{
	check(Level>=FSL_Level1 && Level<=FSL_Level5);
	return AppCompatBuckets[Level - 1];
}

/**
 * Initializes system settings and included texture LOD settings.
 *
 * @param bSetupForEditor	Whether to initialize settings for Editor
 */
void FSystemSettings::Initialize( UBOOL bSetupForEditor )
{
	// exe 0x10AE54F0: remember the mode, then read the five scalability presets and the settings themselves.
	// PORT3240: retail has no bOnlyStreamInTextures / editor DetailMode=DM_High lines (editor-only Gears additions, dropped).
	bSetupForEditorMode = bSetupForEditor;

	extern TCHAR GCompatIni[1024];		// HuxleyMMOCompat.ini, retail 0x123A4418
	for( INT Level = 1; Level <= 5; Level++ )
	{
		// PORT3240: retail 0x10AE5561/0x10AE5582: a preset comes from [AppCompatBucketN] of the Compat ini when that section exists,
		// otherwise (0x10AE5589-0x10AE55A3) from the Engine ini [SystemSettings] / [SystemSettingsEditor].
		const FString BucketSection = FString::Printf(TEXT("AppCompatBucket%d"), Level);
		if( GConfig->GetSectionPrivate(*BucketSection, FALSE, TRUE, GCompatIni) )
		{
			ReadSettingsBlockFromIni( GetAppCompatBucket(Level), *BucketSection, GCompatIni );
		}
		else
		{
			ReadSettingsBlockFromIni( GetAppCompatBucket(Level), bSetupForEditorMode ? TEXT("SystemSettingsEditor") : TEXT("SystemSettings"), GEngineIni );
		}
	}

	// exe 0x10AE55ED-0x10AE5608: the live settings from the Engine ini (GEngineUserSettingsIni aliases it on PC).
	ReadSettingsFromIni( GEngineIni );

	// exe 0x10AE5614: push the render thread relevant values (0x10AE4710).
	ApplySystemSettings();
}

/**
 * Saves current settings to the specified ini.
 *
 * @param	IniFilename		The .ini file to save to.
 */
void FSystemSettings::WriteSettingsToIni(const TCHAR* IniFilename)
{
	PROPERTY_TEXT_TO_ADDRESS_MAPPING;

	// exe 0x10AE5750: the section is SystemSettings, or SystemSettingsEditor in editor mode.
	const TCHAR* Section = bSetupForEditorMode ? TEXT("SystemSettingsEditor") : TEXT("SystemSettings");

	// Save the BOOLs.
	for( INT SwitchIndex=0; SwitchIndex<ARRAY_COUNT(Switches); SwitchIndex++ )
	{
		GConfig->SetBool( Section, Switches[SwitchIndex].Name, *Switches[SwitchIndex].SwitchPtr, IniFilename );
	}
	// Save the INTs.
	for( INT IntValueIndex=0; IntValueIndex<ARRAY_COUNT(IntValues); IntValueIndex++ )
	{
		GConfig->SetInt( Section, IntValues[IntValueIndex].Name, *IntValues[IntValueIndex].IntValuePtr, IniFilename );
	}
	// Save the FLOATs.
	for( INT FloatValueIndex=0; FloatValueIndex<ARRAY_COUNT(FloatValues); FloatValueIndex++ )
	{
		GConfig->SetFloat( Section, FloatValues[FloatValueIndex].Name, *FloatValues[FloatValueIndex].FloatValuePtr, IniFilename );
	}

	// Save the texture group LOD settings (exe 0x10AE4D50, written to the same section).
	WriteTextureLODGroupsToIni( IniFilename, Section );

	GConfig->Flush( FALSE, IniFilename );
}

/**
 * Loads settings from the specified ini.
 *
 * @param	IniFilename		The .ini file to load from.
 */
void FSystemSettings::ReadSettingsFromIni(const TCHAR* IniFilename)
{
	ReadSettingsBlockFromIni( *this, bSetupForEditorMode ? TEXT("SystemSettingsEditor") : TEXT("SystemSettings"), IniFilename );
}

/**
 * PORT3240 (exe 0x10AE36D0): reads one complete settings block (the live settings or a scalability preset) from an ini section; the texture
 * group LOD settings are read from the same section, the vsync switches of the command line are applied to the result.
 */
void FSystemSettings::ReadSettingsBlockFromIni(FSystemSettingsData& Data, const TCHAR* Section, const TCHAR* IniFilename)
{
#define PORT3240_DATA_MAPPING \
	struct { const TCHAR* Name; UBOOL* SwitchPtr; } Switches[] = \
	{ \
		{ TEXT("STATICDECALS")				, &Data.bAllowStaticDecals }, \
		{ TEXT("DYNAMICDECALS")				, &Data.bAllowDynamicDecals }, \
		{ TEXT("DYNAMICLIGHTS")				, &Data.bAllowDynamicLights }, \
		{ TEXT("DYNAMICSHADOWS")			, &Data.bAllowDynamicShadows }, \
		{ TEXT("LIGHTENVIRONMENTSHADOWS")	, &Data.bAllowLightEnvironmentShadows }, \
		{ TEXT("COMPOSITEDYNAMICLIGHTS")	, &Data.bUseCompositeDynamicLights }, \
		{ TEXT("DIRECTIONALLIGHTMAPS")		, &Data.bAllowDirectionalLightMaps }, \
		{ TEXT("MOTIONBLUR")				, &Data.bAllowMotionBlur }, \
		{ TEXT("DEPTHOFFIELD")				, &Data.bAllowDepthOfField }, \
		{ TEXT("BLOOM")						, &Data.bAllowBloom }, \
		{ TEXT("QUALITYBLOOM")				, &Data.bUseHighQualityBloom }, \
		{ TEXT("SPEEDTREELEAVES")			, &Data.bAllowSpeedTreeLeaves }, \
		{ TEXT("SPEEDTREEFRONDS")			, &Data.bAllowSpeedTreeFronds }, \
		{ TEXT("ONLYSTREAMINTEXTURES")		, &Data.bOnlyStreamInTextures }, \
		{ TEXT("LENSFLARES")				, &Data.bAllowLensFlares }, \
		{ TEXT("FLOATINGPOINTRENDERTARGETS"), &Data.bAllowFloatingPointRenderTargets }, \
		{ TEXT("TRILINEAR")					, &Data.bUseTrilinearFiltering }, \
		{ TEXT("UpscaleScreenPercentage")	, &Data.bUpscaleScreenPercentage }, \
		{ TEXT("COLORBALANCE")				, &Data.bAllowColorBalance }, \
	}; \
	struct { const TCHAR* Name; INT* IntValuePtr; } IntValues[] = \
	{ \
		{ TEXT("SKELETALMESHLODBIAS")		, &Data.SkeletalMeshLODBias }, \
		{ TEXT("PARTICLELODBIAS")			, &Data.ParticleLODBias }, \
		{ TEXT("DETAILMODE")				, &Data.DetailMode }, \
		{ TEXT("SHADOWFILTERQUALITYBIAS")	, &Data.ShadowFilterQualityBias }, \
		{ TEXT("MAXANISOTROPY")				, &Data.MaxAnisotropy }, \
	}; \
	struct { const TCHAR* Name; FLOAT* FloatValuePtr; } FloatValues[] = \
	{ \
		{ TEXT("SCREENPERCENTAGE")			, &Data.ScreenPercentage }, \
		{ TEXT("FoliageDrawRadiusMultiplier"), &Data.FoliageDrawRadiusMultiplier }, \
	};

	PORT3240_DATA_MAPPING;
#undef PORT3240_DATA_MAPPING

	// Read booleans from .ini.
	for( INT SwitchIndex=0; SwitchIndex<ARRAY_COUNT(Switches); SwitchIndex++ )
	{
		GConfig->GetBool( Section, Switches[SwitchIndex].Name, *Switches[SwitchIndex].SwitchPtr, IniFilename );
	}
	// Read int values from ini.
	for( INT IntValueIndex=0; IntValueIndex<ARRAY_COUNT(IntValues); IntValueIndex++ )
	{
		GConfig->GetInt( Section, IntValues[IntValueIndex].Name, *IntValues[IntValueIndex].IntValuePtr, IniFilename );
	}
	// Read float values from .ini.
	for( INT FloatValueIndex=0; FloatValueIndex<ARRAY_COUNT(FloatValues); FloatValueIndex++ )
	{
		GConfig->GetFloat( Section, FloatValues[FloatValueIndex].Name, *FloatValues[FloatValueIndex].FloatValuePtr, IniFilename );
	}

	// Disable VSYNC if -novsync is on the command line (exe 0x10AE3941: the 2007 code's semantics), enable it if -vsync is on the command line.
	Data.bUseVSync = Data.bUseVSync && ParseParam(appCmdLine(), TEXT("novsync"));
	Data.bUseVSync = Data.bUseVSync || ParseParam(appCmdLine(), TEXT("vsync"));

	// Read the texture group LOD settings (exe 0x10F65AF0 with the same section).
	Data.TextureLODSettings.Initialize( IniFilename, Section );
}

/**
 * Writes the specified texture group LOD settings to the specified ini.
 *
 * @param	TextureGroupID		Index/enum of the group to parse
 * @param	GroupName			String representation of the texture group, to be used as the ini key.
 * @param	IniFilename			The .ini file to save to.
 * @param	IniSection			The .ini section to save to.
 */
void FSystemSettings::WriteTextureLODGroupToIni(TextureGroup TextureGroupID, const TCHAR* GroupName, const TCHAR* IniFilename, const TCHAR* IniSection)
{
	const FSystemSettings::FExposedTextureLODSettings::FTextureLODGroup& Group = TextureLODSettings.GetTextureLODGroup(TextureGroupID);

	// PORT3240 (exe 0x10AE4870): the exe prints 1 << the stored value (the groups hold mip counts, log2(size) + 1, exe 0x10F65810),
	// so a saved size is twice the size that was read.
	const INT MinLODSize = 1 << Group.MinLODMipCount;
	const INT MaxLODSize = 1 << Group.MaxLODMipCount;

	const FString Entry( FString::Printf( TEXT("(MinLODSize=%i,MaxLODSize=%i,LODBias=%i)"), MinLODSize, MaxLODSize, Group.LODBias ) );
	GConfig->SetString( IniSection, GroupName, *Entry, IniFilename );
}

/**
 * Writes all texture group LOD settings to the specified ini.
 *
 * @param	IniFilename			The .ini file to save to.
 * @param	IniSection			The .ini section to save to.
 */
void FSystemSettings::WriteTextureLODGroupsToIni(const TCHAR* IniFilename, const TCHAR* IniSection)
{
	WriteTextureLODGroupToIni( TEXTUREGROUP_World				, TEXT("TEXTUREGROUP_World")				, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_WorldNormalMap		, TEXT("TEXTUREGROUP_WorldNormalMap")		, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_WorldSpecular		, TEXT("TEXTUREGROUP_WorldSpecular")		, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_Character			, TEXT("TEXTUREGROUP_Character")			, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_CharacterNormalMap	, TEXT("TEXTUREGROUP_CharacterNormalMap")	, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_CharacterSpecular	, TEXT("TEXTUREGROUP_CharacterSpecular")	, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_Weapon				, TEXT("TEXTUREGROUP_Weapon")				, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_WeaponNormalMap		, TEXT("TEXTUREGROUP_WeaponNormalMap")		, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_WeaponSpecular		, TEXT("TEXTUREGROUP_WeaponSpecular")		, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_Vehicle				, TEXT("TEXTUREGROUP_Vehicle")				, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_VehicleNormalMap	, TEXT("TEXTUREGROUP_VehicleNormalMap")		, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_VehicleSpecular		, TEXT("TEXTUREGROUP_VehicleSpecular")		, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_Cinematic			, TEXT("TEXTUREGROUP_Cinematic")			, IniFilename, IniSection );	// PORT3240: retail 0x10AE4E14
	WriteTextureLODGroupToIni( TEXTUREGROUP_Effects				, TEXT("TEXTUREGROUP_Effects")				, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_Skybox				, TEXT("TEXTUREGROUP_Skybox")				, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_UI					, TEXT("TEXTUREGROUP_UI")					, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_LightAndShadowMap	, TEXT("TEXTUREGROUP_LightAndShadowMap")	, IniFilename, IniSection );
	WriteTextureLODGroupToIni( TEXTUREGROUP_RenderTarget		, TEXT("TEXTUREGROUP_RenderTarget")			, IniFilename, IniSection );
}

/*-----------------------------------------------------------------------------
	PORT3240: settings block dump (retail 0x10AE4E70, helpers 0x10AE4930, 0x10AE4540, 0x10AE4300..0x10AE44C0).
-----------------------------------------------------------------------------*/

/** Retail logs the dump under category Init behind the inlined "name suppressed" test. */
#define SYSSET_LOG(...) do { if( !FName::SafeSuppressed(NAME_Init) ) { GLog->Logf( NAME_Init, __VA_ARGS__ ); } } while(0)

/** exe 0x10AE4540: the friendly summary of a block: which AppCompatBucket (5 down to 1, else 0) equals which part of the block. */
void FSystemSettings::GetRetailFriendlySettings(FRetailFriendlySettings& Out, const FSystemSettingsData& Data)
{
	Out.TextureDetail = 0;
	Out.WorldDetail = 0;
	Out.bUseVSync = 0;
	Out.bUseMSAA = 0;
	Out.bFullscreen = 0;
	Out.ScreenPercentage = 100;
	Out.bUpscaleScreenPercentage = 1;
	Out.ResX = 0;
	Out.ResY = 0;

	// exe 0x10AE4300: texture block (236 bytes from dword 29)
	for( INT Level = 5; Level >= 1; Level-- )
	{
		if( appMemcmp( &GSystemSettings.GetAppCompatBucket(Level).TextureLODSettings, &Data.TextureLODSettings, 236 ) == 0 )
		{
			Out.TextureDetail = Level;
			break;
		}
	}
	// exe 0x10AE4360: first 116 bytes (dwords 0..28)
	for( INT Level = 5; Level >= 1; Level-- )
	{
		if( appMemcmp( &GSystemSettings.GetAppCompatBucket(Level), &Data, 116 ) == 0 )
		{
			Out.WorldDetail = Level;
			break;
		}
	}

	const FSystemSettingsData* Source;

	// exe 0x10AE43A0: vsync (the live settings stand in when no level matches)
	Source = static_cast<const FSystemSettingsData*>(&GSystemSettings);
	for( INT Level = 5; Level >= 1; Level-- )
	{
		if( GSystemSettings.GetAppCompatBucket(Level).bUseVSync == Data.bUseVSync )
		{
			Source = &GSystemSettings.GetAppCompatBucket(Level);
			break;
		}
	}
	Out.bUseVSync = Source->bUseVSync;

	// exe 0x10AE43F0: screen percentage (float compare)
	Source = static_cast<const FSystemSettingsData*>(&GSystemSettings);
	for( INT Level = 5; Level >= 1; Level-- )
	{
		if( GSystemSettings.GetAppCompatBucket(Level).ScreenPercentage == Data.ScreenPercentage )
		{
			Source = &GSystemSettings.GetAppCompatBucket(Level);
			break;
		}
	}
	Out.ScreenPercentage = (INT)Source->ScreenPercentage;
	Out.bUpscaleScreenPercentage = Source->bUpscaleScreenPercentage;

	// exe 0x10AE4450: resolution block (ResX, ResY, bFullscreen, bAllowFloatingPointRenderTargets, bAllowColorBalance)
	Source = static_cast<const FSystemSettingsData*>(&GSystemSettings);
	for( INT Level = 5; Level >= 1; Level-- )
	{
		const FSystemSettingsData& Bucket = GSystemSettings.GetAppCompatBucket(Level);
		if( Bucket.ResX == Data.ResX && Bucket.ResY == Data.ResY && Bucket.bFullscreen == Data.bFullscreen
			&& Bucket.bAllowFloatingPointRenderTargets == Data.bAllowFloatingPointRenderTargets && Bucket.bAllowColorBalance == Data.bAllowColorBalance )
		{
			Source = &Bucket;
			break;
		}
	}
	Out.ResX = Source->ResX;
	Out.ResY = Source->ResY;
	Out.bFullscreen = Source->bFullscreen;

	// exe 0x10AE44C0: MSAA (sample count)
	Source = static_cast<const FSystemSettingsData*>(&GSystemSettings);
	for( INT Level = 5; Level >= 1; Level-- )
	{
		if( GSystemSettings.GetAppCompatBucket(Level).MaxMultiSamples == Data.MaxMultiSamples )
		{
			Source = &GSystemSettings.GetAppCompatBucket(Level);
			break;
		}
	}
	Out.bUseMSAA = Source->MaxMultiSamples > 1;
}

/** exe 0x10AE4E70. */
void FSystemSettings::DumpSettingsBlock(const FSystemSettingsData& SourceData, const TCHAR* Header)
{
	// The key tables of the exe (the same order as the ini code); the block is only read.
	FSystemSettingsData& Data = const_cast<FSystemSettingsData&>(SourceData);
	struct { const TCHAR* Name; UBOOL* SwitchPtr; } Switches[] =
	{
		{ TEXT("STATICDECALS")				, &Data.bAllowStaticDecals },
		{ TEXT("DYNAMICDECALS")				, &Data.bAllowDynamicDecals },
		{ TEXT("DYNAMICLIGHTS")				, &Data.bAllowDynamicLights },
		{ TEXT("DYNAMICSHADOWS")			, &Data.bAllowDynamicShadows },
		{ TEXT("LIGHTENVIRONMENTSHADOWS")	, &Data.bAllowLightEnvironmentShadows },
		{ TEXT("COMPOSITEDYNAMICLIGHTS")	, &Data.bUseCompositeDynamicLights },
		{ TEXT("DIRECTIONALLIGHTMAPS")		, &Data.bAllowDirectionalLightMaps },
		{ TEXT("MOTIONBLUR")				, &Data.bAllowMotionBlur },
		{ TEXT("DEPTHOFFIELD")				, &Data.bAllowDepthOfField },
		{ TEXT("BLOOM")						, &Data.bAllowBloom },
		{ TEXT("QUALITYBLOOM")				, &Data.bUseHighQualityBloom },
		{ TEXT("SPEEDTREELEAVES")			, &Data.bAllowSpeedTreeLeaves },
		{ TEXT("SPEEDTREEFRONDS")			, &Data.bAllowSpeedTreeFronds },
		{ TEXT("ONLYSTREAMINTEXTURES")		, &Data.bOnlyStreamInTextures },
		{ TEXT("LENSFLARES")				, &Data.bAllowLensFlares },
		{ TEXT("FLOATINGPOINTRENDERTARGETS"), &Data.bAllowFloatingPointRenderTargets },
		{ TEXT("TRILINEAR")					, &Data.bUseTrilinearFiltering },
		{ TEXT("UpscaleScreenPercentage")	, &Data.bUpscaleScreenPercentage },
		{ TEXT("COLORBALANCE")				, &Data.bAllowColorBalance },
	};
	struct { const TCHAR* Name; INT* IntValuePtr; } IntValues[] =
	{
		{ TEXT("SKELETALMESHLODBIAS")		, &Data.SkeletalMeshLODBias },
		{ TEXT("PARTICLELODBIAS")			, &Data.ParticleLODBias },
		{ TEXT("DETAILMODE")				, &Data.DetailMode },
		{ TEXT("SHADOWFILTERQUALITYBIAS")	, &Data.ShadowFilterQualityBias },
		{ TEXT("MAXANISOTROPY")				, &Data.MaxAnisotropy },
	};
	struct { const TCHAR* Name; FLOAT* FloatValuePtr; } FloatValues[] =
	{
		{ TEXT("SCREENPERCENTAGE")			, &Data.ScreenPercentage },
		{ TEXT("FoliageDrawRadiusMultiplier"), &Data.FoliageDrawRadiusMultiplier },
	};

	// exe 0x10AE5079 / 0x10AE50B8
	SYSSET_LOG( Header );
	SYSSET_LOG( TEXT("System Settings:") );
	for( INT SwitchIndex=0; SwitchIndex<ARRAY_COUNT(Switches); SwitchIndex++ )
	{
		SYSSET_LOG( TEXT("\t%s=%s"), Switches[SwitchIndex].Name, *Switches[SwitchIndex].SwitchPtr ? TEXT("true") : TEXT("false") );
	}
	for( INT IntValueIndex=0; IntValueIndex<ARRAY_COUNT(IntValues); IntValueIndex++ )
	{
		SYSSET_LOG( TEXT("\t%s=%d"), IntValues[IntValueIndex].Name, *IntValues[IntValueIndex].IntValuePtr );
	}
	for( INT FloatValueIndex=0; FloatValueIndex<ARRAY_COUNT(FloatValues); FloatValueIndex++ )
	{
		SYSSET_LOG( TEXT("\t%s=%.3f"), FloatValues[FloatValueIndex].Name, *FloatValues[FloatValueIndex].FloatValuePtr );
	}

	// exe 0x10AE4930: the texture groups (the exe's order: the cinematic group comes after the vehicle groups).
	const struct { TextureGroup Group; const TCHAR* Name; } TextureGroups[] =
	{
		{ TEXTUREGROUP_World				, TEXT("TEXTUREGROUP_World") },
		{ TEXTUREGROUP_WorldNormalMap		, TEXT("TEXTUREGROUP_WorldNormalMap") },
		{ TEXTUREGROUP_WorldSpecular		, TEXT("TEXTUREGROUP_WorldSpecular") },
		{ TEXTUREGROUP_Character			, TEXT("TEXTUREGROUP_Character") },
		{ TEXTUREGROUP_CharacterNormalMap	, TEXT("TEXTUREGROUP_CharacterNormalMap") },
		{ TEXTUREGROUP_CharacterSpecular	, TEXT("TEXTUREGROUP_CharacterSpecular") },
		{ TEXTUREGROUP_Weapon				, TEXT("TEXTUREGROUP_Weapon") },
		{ TEXTUREGROUP_WeaponNormalMap		, TEXT("TEXTUREGROUP_WeaponNormalMap") },
		{ TEXTUREGROUP_WeaponSpecular		, TEXT("TEXTUREGROUP_WeaponSpecular") },
		{ TEXTUREGROUP_Vehicle				, TEXT("TEXTUREGROUP_Vehicle") },
		{ TEXTUREGROUP_VehicleNormalMap		, TEXT("TEXTUREGROUP_VehicleNormalMap") },
		{ TEXTUREGROUP_VehicleSpecular		, TEXT("TEXTUREGROUP_VehicleSpecular") },
		{ TEXTUREGROUP_Cinematic			, TEXT("TEXTUREGROUP_Cinematic") },
		{ TEXTUREGROUP_Effects				, TEXT("TEXTUREGROUP_Effects") },
		{ TEXTUREGROUP_Skybox				, TEXT("TEXTUREGROUP_Skybox") },
		{ TEXTUREGROUP_UI					, TEXT("TEXTUREGROUP_UI") },
		{ TEXTUREGROUP_LightAndShadowMap	, TEXT("TEXTUREGROUP_LightAndShadowMap") },
		{ TEXTUREGROUP_RenderTarget			, TEXT("TEXTUREGROUP_RenderTarget") },
	};
	for( INT GroupIndex=0; GroupIndex<ARRAY_COUNT(TextureGroups); GroupIndex++ )
	{
		const FSystemSettings::FExposedTextureLODSettings::FTextureLODGroup& Group = Data.TextureLODSettings.GetTextureLODGroup( TextureGroups[GroupIndex].Group );
		SYSSET_LOG( TEXT("\t%s: (MinLODSize=%4i,MaxLODSize=%4i,LODBias=%1i)"), TextureGroups[GroupIndex].Name, 1 << Group.MinLODMipCount, 1 << Group.MaxLODMipCount, Group.LODBias );
	}

	// exe 0x10AE51A5: the friendly summary
	FRetailFriendlySettings Friendly;
	GetRetailFriendlySettings( Friendly, Data );
	SYSSET_LOG( TEXT("Friendly System Settings:") );
	const TCHAR* DetailNames[] = { TEXT("Custom"), TEXT("Level1"), TEXT("Level2"), TEXT("Level3"), TEXT("Level4"), TEXT("Level5") };
	SYSSET_LOG( TEXT("\tTextureDetail=%s"), DetailNames[ (UINT)Friendly.TextureDetail <= 5 ? Friendly.TextureDetail : 0 ] );
	SYSSET_LOG( TEXT("\tWorldDetail=%s"), DetailNames[ (UINT)Friendly.WorldDetail <= 5 ? Friendly.WorldDetail : 0 ] );
	SYSSET_LOG( TEXT("\tbUseVSync=%d"), Friendly.bUseVSync );
	SYSSET_LOG( TEXT("\tbUseMSAA=%d"), Friendly.bUseMSAA );
	SYSSET_LOG( TEXT("\tScreenPercentage=%3d"), Friendly.ScreenPercentage );
	SYSSET_LOG( TEXT("\tUpscaleScreenPercentage=%d"), Friendly.bUpscaleScreenPercentage );
	SYSSET_LOG( TEXT("\tResX=%4d"), Friendly.ResX );
	SYSSET_LOG( TEXT("\tResY=%4d"), Friendly.ResY );
	SYSSET_LOG( TEXT("\tFullscreen=%d"), Friendly.bFullscreen );
}

#undef SYSSET_LOG

/**
 * Exec handler implementation.
 *
 * @param Cmd	Command to parse
 * @param Ar	Output device to log to
 *
 * @return TRUE if command was handled, FALSE otherwise
 */
UBOOL FSystemSettings::Exec( const TCHAR* Cmd, FOutputDevice& Ar )
{
	PROPERTY_TEXT_TO_ADDRESS_MAPPING;

	// PORT3240: retail 0x10AE5DF0. Keep track of previous detail mode and lightmap type.
	const INT OldDetailMode = DetailMode;
	const UBOOL bOldAllowDirectionalLightMaps = bAllowDirectionalLightMaps;

	// Keep track whether the command was handled or not.
	UBOOL bHandledCommand = FALSE;

	// PORT3240: retail 0x10AE6040: the exe has no SHIPPING_PC_GAME switch around the scalability commands.
	if( ParseCommand(&Cmd,TEXT("SCALE")) )
	{
		// Some of these settings are used in both threads so we need to stop the rendering thread before changing them.
		FlushRenderingCommands();

		if( ParseCommand(&Cmd,TEXT("DUMP")) )
		{
			// PORT3240: retail 0x10AE6062
			DumpSettingsBlock( *this, TEXT("System settings Dump:") );
			return TRUE;
		}
		if( ParseCommand(&Cmd,TEXT("DUMPINI")) )
		{
			// PORT3240: retail 0x10AE6093: the settings as the ini holds them
			FSystemSettingsData IniSettings;
			ReadSettingsBlockFromIni( IniSettings, bSetupForEditorMode ? TEXT("SystemSettingsEditor") : TEXT("SystemSettings"), GEngineUserSettingsIni );
			DumpSettingsBlock( IniSettings, TEXT("System settings Dump (from ini):") );
			return TRUE;
		}
		if( ParseCommand(&Cmd,TEXT("LEVEL")) )
		{
			// PORT3240: retail 0x10AE60F0: applies the AppCompatBucket of a scalability level 1..5
			const FString LevelString = ParseToken( Cmd, FALSE );
			if( LevelString.Len() > 0 )
			{
				const INT Level = appAtoi( *LevelString );
				if( Level >= 1 && Level <= 5 )
				{
					FSystemSettingsData NewSettings = GetAppCompatBucket( Level );
					// Fullscreen is only kept when it is on both in the current settings and in the preset (exe 0x10AE6165..0x10AE6193).
					NewSettings.bFullscreen = bFullscreen && NewSettings.bFullscreen;
					if( GEngine )
					{
						ApplyNewSettings( NewSettings, FALSE );
					}
					else
					{
						*static_cast<FSystemSettingsData*>(this) = NewSettings;
					}
					Ar.Logf( TEXT("Applying Default system settings for compat level: %d"), Level );
				}
			}
			return TRUE;
		}

		if( ParseCommand(&Cmd,TEXT("LOWEND")) )
		{
			// PORT3240: retail 0x10AE620C
			ScreenPercentage				= 100.f;
			PORT3240_Unknown86				= 0.5f;
			bAllowStaticDecals				= FALSE;
			bAllowDynamicDecals				= FALSE;
			bAllowDynamicLights				= FALSE;
			bAllowDynamicShadows			= FALSE;
			bAllowLightEnvironmentShadows	= FALSE;
			bUseCompositeDynamicLights		= TRUE;
			bAllowMotionBlur				= FALSE;
			bAllowAmbientOcclusion			= FALSE;
			bUseHighQualityBloom			= FALSE;
			PORT3240_Unknown16				= FALSE;
			PORT3240_Unknown17				= TRUE;
			bAllowSpeedTreeLeaves			= FALSE;
			bAllowSpeedTreeFronds			= FALSE;
			bOnlyStreamInTextures			= FALSE;
			bAllowLensFlares				= FALSE;
			bAllowFogVolumes				= FALSE;
			bAllowFloatingPointRenderTargets= FALSE;
			bUseTrilinearFiltering			= FALSE;
			bUseVSync						= FALSE;
			SkeletalMeshLODBias				= 1;
			PORT3240_Unknown22				= 0;
			ParticleLODBias					= INT_MAX;
			DetailMode						= DM_Low;
			ShadowFilterQualityBias			= -1;
			MaxAnisotropy					= 0;
			MaxMultiSamples					= 1;
			FoliageDrawRadiusMultiplier		= 0.f;
			bUpscaleScreenPercentage		= TRUE;
			bAllowBloom						= TRUE;
			bAllowDepthOfField				= TRUE;
			MinShadowResolution				= 32;
			MaxShadowResolution				= 512;
			ShadowTexelsPerPixel			= 2.0f;
			bHandledCommand					= TRUE;
		}
		else if( ParseCommand(&Cmd,TEXT("HIGHEND")) )
		{
			// PORT3240: retail 0x10AE62CB
			ScreenPercentage				= 100.f;
			bAllowStaticDecals				= TRUE;
			bAllowDynamicDecals				= TRUE;
			bAllowDynamicLights				= TRUE;
			bAllowDynamicShadows			= TRUE;
			bAllowLightEnvironmentShadows	= TRUE;
			bUseCompositeDynamicLights		= FALSE;
			bAllowMotionBlur				= TRUE;
			bAllowAmbientOcclusion			= TRUE;
			bUseHighQualityBloom			= TRUE;
			PORT3240_Unknown16				= TRUE;
			PORT3240_Unknown17				= FALSE;
			bAllowSpeedTreeLeaves			= TRUE;
			bAllowSpeedTreeFronds			= TRUE;
			bOnlyStreamInTextures			= FALSE;
			bAllowLensFlares				= TRUE;
			bAllowFogVolumes				= TRUE;
			bAllowFloatingPointRenderTargets= TRUE;
			bUseTrilinearFiltering			= TRUE;
			bUseVSync						= TRUE;
			SkeletalMeshLODBias				= 0;
			ParticleLODBias					= 0;
			PORT3240_Unknown22				= 1;
			DetailMode						= DM_High;
			ShadowFilterQualityBias			= INT_MAX;
			MaxAnisotropy					= 16;
			PORT3240_Unknown86				= 1.0f;
			MaxMultiSamples					= 4;
			FoliageDrawRadiusMultiplier		= 1.0f;
			bUpscaleScreenPercentage		= TRUE;
			bAllowBloom						= TRUE;
			bAllowDepthOfField				= TRUE;
			MinShadowResolution				= 32;
			MaxShadowResolution				= 512;
			ShadowTexelsPerPixel			= 2.0f;
			bHandledCommand					= TRUE;
		}
		else if( ParseCommand(&Cmd,TEXT("RESET")) )
		{
			// Reset values to defaults from ini (retail 0x10AE63C0 -> 0x10AE3A10).
			ReadSettingsFromIni( GEngineUserSettingsIni );
			bHandledCommand = TRUE;
		}
		else if( ParseCommand(&Cmd,TEXT("SET")) )
		{
			// Search for a specific boolean
			for( INT SwitchIndex=0; SwitchIndex<ARRAY_COUNT(Switches); SwitchIndex++ )
			{
				if( ParseCommand(&Cmd,Switches[SwitchIndex].Name) )
				{
					UBOOL bNewValue = ParseCommand(&Cmd,TEXT("TRUE"));
					*Switches[SwitchIndex].SwitchPtr = bNewValue;
					bHandledCommand	= TRUE;
				}
			}

			// Search for a specific int value.
			for( INT IntValueIndex=0; IntValueIndex<ARRAY_COUNT(IntValues); IntValueIndex++ )
			{
				if( ParseCommand(&Cmd,IntValues[IntValueIndex].Name) )
				{
					INT NewValue = appAtoi( Cmd );
					*IntValues[IntValueIndex].IntValuePtr = NewValue;
					bHandledCommand	= TRUE;
				}
			}

			// Search for a specific float value.
			for( INT FloatValueIndex=0; FloatValueIndex<ARRAY_COUNT(FloatValues); FloatValueIndex++ )
			{
				if( ParseCommand(&Cmd,FloatValues[FloatValueIndex].Name) )
				{
					FLOAT NewValue = appAtof( Cmd );
					*FloatValues[FloatValueIndex].FloatValuePtr = NewValue;
					bHandledCommand	= TRUE;
				}
			}
		}
		else if( ParseCommand(&Cmd,TEXT("TOGGLE")) )
		{
			// Search for a specific boolean
			for( INT SwitchIndex=0; SwitchIndex<ARRAY_COUNT(Switches); SwitchIndex++ )
			{
				if( ParseCommand(&Cmd,Switches[SwitchIndex].Name) )
				{
					*Switches[SwitchIndex].SwitchPtr = !*Switches[SwitchIndex].SwitchPtr;
					bHandledCommand	= TRUE;
				}
			}
		}

		// Write the new settings to the INI (retail 0x10AE6526: refused in editor mode).
		if( bSetupForEditorMode )
		{
			GLog->Logf( TEXT("Can't save system settings to ini in an editor mode") );
		}
		else
		{
			WriteSettingsToIni( GEngineUserSettingsIni );
		}
	}

	// We don't support switching lightmap type at run-time.
	if( bAllowDirectionalLightMaps != bOldAllowDirectionalLightMaps )
	{
		GLog->Logf( TEXT("Can't change lightmap type at run-time.") );
		bAllowDirectionalLightMaps = bOldAllowDirectionalLightMaps;
	}

	// Reattach components if world-detail settings have changed (retail 0x10AE6580).
	if( OldDetailMode != DetailMode )
	{
		FGlobalComponentReattachContext PropagateDetailModeChanges;
	}

	// PORT3240: retail 0x10AE65A0
	if( bHandledCommand )
	{
		DumpSettingsBlock( *this, TEXT("System settings changed by exec command:") );
	}

	return bHandledCommand;
}


/**
 * Scale X,Y offset/size of screen coordinates if the screen percentage is not at 100%
 *
 * @param X - in/out X screen offset
 * @param Y - in/out Y screen offset
 * @param SizeX - in/out X screen size
 * @param SizeY - in/out Y screen size
 */
void FSystemSettings::ScaleScreenCoords( INT& X, INT& Y, UINT& SizeX, UINT& SizeY )
{
	// Take screen percentage option into account if percentage != 100.
	// Don't scale in the editor to work around various components not handling the scale (thumbnails, etc)
	if( GSystemSettings.ScreenPercentage != 100.f && !GIsEditor)
	{
		// Clamp screen percentage to reasonable range.
		FLOAT ScaleFactor = Clamp( GSystemSettings.ScreenPercentage / 100.f, 0.0f, 1.f );

		INT	OrigX = X;
		INT OrigY = Y;
		UINT OrigSizeX = SizeX;
		UINT OrigSizeY = SizeY;

		// Scale though make sure we're at least covering 1 pixel.
		SizeX = Max(1,appTrunc(ScaleFactor * OrigSizeX));
		SizeY = Max(1,appTrunc(ScaleFactor * OrigSizeY));

		// Center scaled view.
		X = OrigX + (OrigSizeX - SizeX) / 2;
		Y = OrigY + (OrigSizeY - SizeY) / 2;
	}
}

/**
 * Reverses the scale and offset done by ScaleScreenCoords() 
 * if the screen percentage is not 100% and upscaling is allowed.
 *
 * @param OriginalX - out X screen offset
 * @param OriginalY - out Y screen offset
 * @param OriginalSizeX - out X screen size
 * @param OriginalSizeY - out Y screen size
 * @param InX - in X screen offset
 * @param InY - in Y screen offset
 * @param InSizeX - in X screen size
 * @param InSizeY - in Y screen size
 */
void FSystemSettings::UnScaleScreenCoords( 
	INT &OriginalX, INT &OriginalY, 
	UINT &OriginalSizeX, UINT &OriginalSizeY, 
	FLOAT InX, FLOAT InY, 
	FLOAT InSizeX, FLOAT InSizeY)
{
	if (NeedsUpscale())
	{
		FLOAT ScaleFactor = Clamp( GSystemSettings.ScreenPercentage / 100.f, 0.0f, 1.f );

		//undo scaling
		OriginalSizeX = appTrunc(InSizeX / ScaleFactor);
		OriginalSizeY = appTrunc(InSizeY / ScaleFactor);

		//undo centering
		OriginalX = appTrunc(InX - (OriginalSizeX - InSizeX) / 2.0f);
		OriginalY = appTrunc(InY - (OriginalSizeY - InSizeY) / 2.0f);
	}
	else
	{
		OriginalSizeX = appTrunc(InSizeX);
		OriginalSizeY = appTrunc(InSizeY);

		OriginalX = appTrunc(InX);
		OriginalY = appTrunc(InY);
	}
}

/** Indicates whether upscaling is needed */
UBOOL FSystemSettings::NeedsUpscale() const
{
	return bUpscaleScreenPercentage && ScreenPercentage < 100.0f && !GIsEditor;
}

/*-----------------------------------------------------------------------------
	FSystemSettings 'Friendly' members.
-----------------------------------------------------------------------------*/

/** 
* @param	OutSettings		[Out] Receives the current settings. 
* @param	bReadFromIni	[In] re-read values from game ini before reading values
*/
void FSystemSettings::GetFriendlyGraphicsSettings(FFriendlyGraphicsSettings* OutSettings, UBOOL bReadFromIni)
{
	// Track in-memory settings.
	const INT InMemoryDetailMode							= DetailMode;
	const UBOOL bInMemoryAllowDirectionalLightMaps			= bAllowDirectionalLightMaps;
	FExposedTextureLODSettings InMemoryTextureLODSettings	= TextureLODSettings;

	if( bReadFromIni )
	{
		// Read settings from .ini.  This is necessary because settings which need to wait for a restart
		// will have been written to disk, but in memory have their current (valid) value.
		ReadSettingsFromIni();
	}

	check( OutSettings );
	OutSettings->ScreenPercentage	= GetFriendlyScreenPercentage();
	OutSettings->TextureDetail		= GetFriendlyTextureDetail();
	OutSettings->CharacterDetail	= GetFriendlyCharacterDetail();
	OutSettings->WorldDetail		= GetFriendlyWorldDetail();
	OutSettings->FXDetail			= GetFriendlyFXDetail();
	OutSettings->DecalQuality		= GetFriendlyDecalQuality();
	OutSettings->LightingQuality	= GetFriendlyLightingQuality();
	OutSettings->ShadowQuality		= GetFriendlyShadowQuality();
	OutSettings->PostProcessQuality	= GetFriendlyPostProcessQuality();
	OutSettings->bUseVSync			= GetFriendlyVSyncValue();
	OutSettings->bAllowD3D10		= GetFriendlyAllowD3D10Value();
	OutSettings->bUseMSAA			= GetFriendlyMSAAValue();

	// Revert settings to their previous in-memory values.
	DetailMode					= InMemoryDetailMode;
	bAllowDirectionalLightMaps	= bInMemoryAllowDirectionalLightMaps;
	TextureLODSettings			= InMemoryTextureLODSettings;
}

/**
 * Sets the new settings, and optionally writes them out to the specified ini file.
 *
 * @param	NewSettings		The New settings to apply
 * @param	IniFilename		If non-NULL, the new settings are written to this ini file.
 * @return					TRUE if the settings were applied, FALSE if they couldn't be applied immediately.
 */
UBOOL FSystemSettings::SetFriendlyGraphicsSettings(const FFriendlyGraphicsSettings& NewSettings, const TCHAR* IniFilename)
{
	// Some of these settings are shared between threads, so we
	// must flush the rendering thread before changing anything.
	FlushRenderingCommands();

	// Track in-memory settings.
	const INT InMemoryDetailMode							= DetailMode;
	const UBOOL bInMemoryAllowDirectionalLightMaps			= bAllowDirectionalLightMaps;
	FExposedTextureLODSettings InMemoryTextureLODSettings	= TextureLODSettings;

	// Read settings from .ini.  This is necessary because settings which need to wait for a restart
	// will be on disk but may not be in memory.  Therefore, we read from disk before capturing old
	// values to revert to.
	ReadSettingsFromIni();

	// Set new settings.
	const UBOOL bScreenPercentageWasApplied		= SetFriendlyScreenPercentage( NewSettings.ScreenPercentage );
	const UBOOL bTextureDetailWasApplied		= SetFriendlyTextureDetail( NewSettings.TextureDetail );
	const UBOOL bCharacterDetaiWasApplied		= SetFriendlyCharacterDetail( NewSettings.CharacterDetail );
	const UBOOL bWorldDetailWasApplied			= SetFriendlyWorldDetail( NewSettings.WorldDetail );
	const UBOOL bFXDetailWasApplied				= SetFriendlyFXDetail( NewSettings.FXDetail );
	const UBOOL bDecalQualityWasApplied			= SetFriendlyDecalQuality( NewSettings.DecalQuality );
	const UBOOL bLightingQualityWasApplied		= SetFriendlyLightingQuality( NewSettings.LightingQuality );
	const UBOOL bShadowQualityWasApplied		= SetFriendlyShadowQuality( NewSettings.ShadowQuality );
	const UBOOL bPostProcessQualityWasApplied	= SetFriendlyPostProcessQuality( NewSettings.PostProcessQuality );
	const UBOOL bUseVSyncWasApplied				= SetFriendlyVSyncValue( NewSettings.bUseVSync );
	const UBOOL bMSAAWasApplied					= SetFriendlyMSAAValue( NewSettings.bUseMSAA );
	const UBOOL bAllowD3D10						= SetFriendlyAllowD3D10Value( NewSettings.bAllowD3D10 );

	UBOOL bAllSettingsWereApplied = TRUE;
	bAllSettingsWereApplied &= bScreenPercentageWasApplied;
	bAllSettingsWereApplied &= bTextureDetailWasApplied;
	bAllSettingsWereApplied &= bCharacterDetaiWasApplied;
	bAllSettingsWereApplied &= bWorldDetailWasApplied;
	bAllSettingsWereApplied &= bFXDetailWasApplied;
	bAllSettingsWereApplied &= bDecalQualityWasApplied;
	bAllSettingsWereApplied &= bLightingQualityWasApplied;
	bAllSettingsWereApplied &= bLightingQualityWasApplied;
	bAllSettingsWereApplied &= bShadowQualityWasApplied;
	bAllSettingsWereApplied &= bPostProcessQualityWasApplied;
	bAllSettingsWereApplied &= bUseVSyncWasApplied;
	bAllSettingsWereApplied &= bMSAAWasApplied;

	// If requested, save the settings to ini.
	if ( IniFilename )
	{
		WriteSettingsToIni( IniFilename );
	}

	// We don't support switching lightmap type at run-time.
	if( bAllowDirectionalLightMaps != bInMemoryAllowDirectionalLightMaps )
	{
		debugf(TEXT("Can't change lightmap type at run-time."));
		bAllowDirectionalLightMaps = bInMemoryAllowDirectionalLightMaps;
		bAllSettingsWereApplied = FALSE;
	}

	// If texture detail settings couldn't be applied because we're loading seekfree,
	// revert the new settings to their previous in-memory values.
	if ( !bTextureDetailWasApplied )
	{
		TextureLODSettings = InMemoryTextureLODSettings;
	}

	// Reattach components if world-detail settings have changed.
	if( DetailMode != InMemoryDetailMode )
	{
		FGlobalComponentReattachContext PropagateDetailModeChanges;
	}

	return bAllSettingsWereApplied;
}

/*-----------------------------------------------------------------------------
	'Friendly' screen percentage.
-----------------------------------------------------------------------------*/

INT FSystemSettings::GetFriendlyScreenPercentage() const
{
	return static_cast<INT>( ScreenPercentage );
}

/** Sets the screen percentage.  Doesn't flush the rendering thread. */
UBOOL FSystemSettings::SetFriendlyScreenPercentage(INT InScreenPercentage)
{
	ScreenPercentage = Clamp( static_cast<FLOAT>( InScreenPercentage ), 1.f, 100.f );
	return TRUE;
}

/*-----------------------------------------------------------------------------
	'Friendly' texture detail.
-----------------------------------------------------------------------------*/

INT FSystemSettings::GetFriendlyTextureDetail() const
{
	if ( bUseTrilinearFiltering || MaxAnisotropy == 16 )
	{
		// Highest detail.
		return 4;
	}
	else if ( (1 << (TextureLODSettings.GetTextureLODGroup(TEXTUREGROUP_World).MaxLODMipCount - 1)) >= 2048 )
	{
		// High detail.
		return 3;
	}
	else if ( (1 << (TextureLODSettings.GetTextureLODGroup(TEXTUREGROUP_World).MaxLODMipCount - 1)) >= 1024 )
	{
		// Medium detail.
		return 2;
	}
	else if ( (1 << (TextureLODSettings.GetTextureLODGroup(TEXTUREGROUP_World).MaxLODMipCount - 1)) >= 512 )
	{
		// Low detail.
		return 1;
	}
	else
	{
		// Lowest detail.
		return 0;
	}
}
/**
 * Reads a single entry and parses it into the group array.
 *
 * @param	TextureGroupID		Index/enum of group to parse
 * @param	MinLODSize			Minimum size, in pixels, below which the code won't bias.
 * @param	MaxLODSize			Maximum size, in pixels, above which the code won't bias.
 * @param	LODBias				Group LOD bias.
 */
void FSystemSettings::SetTextureLODGroup(TextureGroup TextureGroupID, int MinLODSize, INT MaxLODSize, INT LODBias)
{
	// PORT3240: mip counts, log2(size) + 1 like FTextureLODSettings::ReadEntry (exe 0x10F65810)
	TextureLODSettings.GetTextureLODGroup(TextureGroupID).MinLODMipCount	= (BYTE)appCeilLogTwo( MinLODSize ) + 1;
	TextureLODSettings.GetTextureLODGroup(TextureGroupID).MaxLODMipCount	= (BYTE)appCeilLogTwo( MaxLODSize ) + 1;
	TextureLODSettings.GetTextureLODGroup(TextureGroupID).LODBias			= LODBias;
}

/** Sets the texture detail.  Doesn't flush the rendering thread. */
UBOOL FSystemSettings::SetFriendlyTextureDetail(INT InTextureDetail)
{
	if ( InTextureDetail == 0 )
	{
		// Lowest detail.
		bUseTrilinearFiltering = FALSE;
		MaxAnisotropy = 0;
		SetTextureLODGroup(TEXTUREGROUP_Character,			64,512,2);	// same as 'low'
		SetTextureLODGroup(TEXTUREGROUP_CharacterNormalMap,	64,256,2);	// same as 'low'
		SetTextureLODGroup(TEXTUREGROUP_CharacterSpecular,	64,256,2);	// same as 'low'
		SetTextureLODGroup(TEXTUREGROUP_Effects,			64,256,2);
		SetTextureLODGroup(TEXTUREGROUP_LightAndShadowMap,	64,256,2);
		SetTextureLODGroup(TEXTUREGROUP_RenderTarget,		1,	4096,0);
		SetTextureLODGroup(TEXTUREGROUP_Skybox,				64,256,2);
		SetTextureLODGroup(TEXTUREGROUP_UI,					64,4096,0);
		SetTextureLODGroup(TEXTUREGROUP_Vehicle,			64,256,2);
		SetTextureLODGroup(TEXTUREGROUP_VehicleNormalMap,	64,128,2);
		SetTextureLODGroup(TEXTUREGROUP_VehicleSpecular,	64,128,2);
		SetTextureLODGroup(TEXTUREGROUP_Weapon,				64,512,2);	// same as 'low'
		SetTextureLODGroup(TEXTUREGROUP_WeaponNormalMap,	64,256,2);	// same as 'low'
		SetTextureLODGroup(TEXTUREGROUP_WeaponSpecular,		64,256,2);	// same as 'low'
		SetTextureLODGroup(TEXTUREGROUP_World,				64,256,2);
		SetTextureLODGroup(TEXTUREGROUP_WorldNormalMap,		64,128,2);
		SetTextureLODGroup(TEXTUREGROUP_WorldSpecular,		64,128,2);
	}
	else if ( InTextureDetail == 1 )
	{
		// Low detail.
		bUseTrilinearFiltering = FALSE;
		MaxAnisotropy = 0;
		SetTextureLODGroup(TEXTUREGROUP_Character,			64,512,2);
		SetTextureLODGroup(TEXTUREGROUP_CharacterNormalMap,	64,256,2);
		SetTextureLODGroup(TEXTUREGROUP_CharacterSpecular,	64,256,2);
		SetTextureLODGroup(TEXTUREGROUP_Effects,			64,512,2);
		SetTextureLODGroup(TEXTUREGROUP_LightAndShadowMap,	64,512,2);
		SetTextureLODGroup(TEXTUREGROUP_RenderTarget,		1,	4096,0);
		SetTextureLODGroup(TEXTUREGROUP_Skybox,				64,512,2);
		SetTextureLODGroup(TEXTUREGROUP_UI,					64,4096,0);
		SetTextureLODGroup(TEXTUREGROUP_Vehicle,			64,512,2);
		SetTextureLODGroup(TEXTUREGROUP_VehicleNormalMap,	64,256,2);
		SetTextureLODGroup(TEXTUREGROUP_VehicleSpecular,	64,256,2);
		SetTextureLODGroup(TEXTUREGROUP_Weapon,				64,512,2);
		SetTextureLODGroup(TEXTUREGROUP_WeaponNormalMap,	64,256,2);
		SetTextureLODGroup(TEXTUREGROUP_WeaponSpecular,		64,256,2);
		SetTextureLODGroup(TEXTUREGROUP_World,				64,512,2);
		SetTextureLODGroup(TEXTUREGROUP_WorldNormalMap,		64,256,2);
		SetTextureLODGroup(TEXTUREGROUP_WorldSpecular,		64,256,2);
	}
	else if ( InTextureDetail == 2 )
	{
		// Medium detail.
		bUseTrilinearFiltering = FALSE;
		MaxAnisotropy = 4;
		SetTextureLODGroup(TEXTUREGROUP_Character,			128,1024,1);
		SetTextureLODGroup(TEXTUREGROUP_CharacterNormalMap,	128,512,1);
		SetTextureLODGroup(TEXTUREGROUP_CharacterSpecular,	128,512,1);
		SetTextureLODGroup(TEXTUREGROUP_Effects,			128,1024,1);
		SetTextureLODGroup(TEXTUREGROUP_LightAndShadowMap,	128,1024,1);
		SetTextureLODGroup(TEXTUREGROUP_RenderTarget,		1,	4096,0);
		SetTextureLODGroup(TEXTUREGROUP_Skybox,				128,1024,1);
		SetTextureLODGroup(TEXTUREGROUP_UI,					128,4096,0);
		SetTextureLODGroup(TEXTUREGROUP_Vehicle,			128,1024,1);
		SetTextureLODGroup(TEXTUREGROUP_VehicleNormalMap,	128,512,1);
		SetTextureLODGroup(TEXTUREGROUP_VehicleSpecular,	128,512,1);
		SetTextureLODGroup(TEXTUREGROUP_Weapon,				128,1024,1);
		SetTextureLODGroup(TEXTUREGROUP_WeaponNormalMap,	128,512,1);
		SetTextureLODGroup(TEXTUREGROUP_WeaponSpecular,		128,512,1);
		SetTextureLODGroup(TEXTUREGROUP_World,				128,1024,1);
		SetTextureLODGroup(TEXTUREGROUP_WorldNormalMap,		128,512,1);
		SetTextureLODGroup(TEXTUREGROUP_WorldSpecular,		128,512,1);
	}
	else if ( InTextureDetail == 3 )
	{
		// High detail.
		bUseTrilinearFiltering = FALSE;
		MaxAnisotropy = 4;
		SetTextureLODGroup(TEXTUREGROUP_Character,			256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_CharacterNormalMap,	256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_CharacterSpecular,	256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_Effects,			256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_LightAndShadowMap,	256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_RenderTarget,		1,	4096,0);
		SetTextureLODGroup(TEXTUREGROUP_Skybox,				256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_UI,					256,4096,0);
		SetTextureLODGroup(TEXTUREGROUP_Vehicle,			256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_VehicleNormalMap,	256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_VehicleSpecular,	256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_Weapon,				256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_WeaponNormalMap,	256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_WeaponSpecular,		256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_World,				256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_WorldNormalMap,		256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_WorldSpecular,		256,1024,0);
	}
	else
	{
		// Highest detail.
		bUseTrilinearFiltering = TRUE;
		MaxAnisotropy = 16;
		SetTextureLODGroup(TEXTUREGROUP_Character,			256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_CharacterNormalMap,	256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_CharacterSpecular,	256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_Effects,			256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_LightAndShadowMap,	256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_RenderTarget,		1,	4096,0);
		SetTextureLODGroup(TEXTUREGROUP_Skybox,				256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_UI,					256,4096,0);
		SetTextureLODGroup(TEXTUREGROUP_Vehicle,			256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_VehicleNormalMap,	256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_VehicleSpecular,	256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_Weapon,				256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_WeaponNormalMap,	256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_WeaponSpecular,		256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_World,				256,2048,0);
		SetTextureLODGroup(TEXTUREGROUP_WorldNormalMap,		256,1024,0);
		SetTextureLODGroup(TEXTUREGROUP_WorldSpecular,		256,1024,0);
	}

	return UpdateTextureStreaming();
}

/**
 * Recreates texture resources and drops mips.
 *
 * @return		TRUE if the settings were applied, FALSE if they couldn't be applied immediately.
 */
UBOOL FSystemSettings::UpdateTextureStreaming()
{
	// PORT3240: retail 0x10AE5A30 has no GUseSeekFreeLoading early-out ("Can't change texture detail at run-time..." is not in the exe) and always returns TRUE
	if ( GStreamingManager )
	{
		// Make sure textures can be streamed out so that we can unload current mips.
		const UBOOL bOldOnlyStreamInTextures = bOnlyStreamInTextures;
		bOnlyStreamInTextures = FALSE;

		for( TObjectIterator<UTexture2D> It; It; ++It )
		{
			UTexture2D* Texture = *It;

			// PORT3240: retail 0x10AE5A80 updates every texture, including TEXTUREGROUP_UI (no UI skip)
			// Update cached LOD bias.
			Texture->CachedCombinedLODBias = TextureLODSettings.CalculateLODBias( Texture );
			// Recreate the texture's resource.
			Texture->UpdateResource();
		}

		// Make sure we iterate over all textures by setting it to high value.
		GStreamingManager->SetNumIterationsForNextFrame( 100 );
		// Update resource streaming with fudged max texture mip count, causing mips to be dropped.
		GStreamingManager->UpdateResourceStreaming( 0 );
		// Block till requests are finished.
		GStreamingManager->BlockTillAllRequestsFinished();

		// Restore streaming out of textures.
		bOnlyStreamInTextures = bOldOnlyStreamInTextures;
	}

	return TRUE;
}

/*-----------------------------------------------------------------------------
	'Friendly' character detail.
-----------------------------------------------------------------------------*/

INT FSystemSettings::GetFriendlyCharacterDetail() const
{
	if (SkeletalMeshLODBias > 1)
	{
		// Low detail.
		return 0;
	}
	else if (SkeletalMeshLODBias > 0)
	{
		// Medium detail.
		return 1;
	}
	else 
	{
		// High detail.
		return 2;
	}
}

/** Sets the character detail.  Doesn't flush the rendering thread. */
UBOOL FSystemSettings::SetFriendlyCharacterDetail(INT InCharacterDetail)
{
	if (InCharacterDetail == 0)
	{
		// Low detail.
		SkeletalMeshLODBias = INT_MAX;
	}
	else if (InCharacterDetail == 1)
	{
		// Medium detail.
		SkeletalMeshLODBias = 1;
	}
	else 
	{
		// High detail.
		SkeletalMeshLODBias	= 0;
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	'Friendly' world detail.
-----------------------------------------------------------------------------*/

INT FSystemSettings::GetFriendlyWorldDetail() const
{
	if (DetailMode == DM_Low)
	{
		// Low detail.
		return 0;
	}
	else if (DetailMode == DM_Medium)
	{
		// Medium detail.
		return 1;
	}
	else 
	{
		// High detail.
		return 2;
	}
}

/** Sets the world detail.  Doesn't flush the rendering thread. */
UBOOL FSystemSettings::SetFriendlyWorldDetail(INT InWorldDetail)
{
	if (InWorldDetail == 0)
	{
		// Low detail.
		DetailMode = DM_Low;
		bAllowSpeedTreeLeaves = FALSE;
		bAllowSpeedTreeFronds = FALSE;
	}
	else if (InWorldDetail == 1)
	{
		// Medium detail.
		DetailMode = DM_Medium;
		bAllowSpeedTreeLeaves = TRUE;
		bAllowSpeedTreeFronds = TRUE;
	}
	else 
	{
		// High detail.
		DetailMode = DM_High;
		bAllowSpeedTreeLeaves = TRUE;
		bAllowSpeedTreeFronds = TRUE;
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	'Friendly' FX Detail.
-----------------------------------------------------------------------------*/

INT FSystemSettings::GetFriendlyFXDetail() const
{
	if (ParticleLODBias > 2)
	{
		// Low detail.
		return 0;
	}
	else if (ParticleLODBias > 0)
	{
		// Medium detail.
		return 1;
	}
	else 
	{
		// High detail.
		return 2;
	}
}

/** Sets the FX detail.  Doesn't flush the rendering thread. */
UBOOL FSystemSettings::SetFriendlyFXDetail(INT InFXDetail)
{
	if (InFXDetail == 0)
	{
		// Low detail.
		bAllowLensFlares	= FALSE;
		ParticleLODBias		= INT_MAX;
		bAllowFogVolumes	= FALSE;
	}
	else if (InFXDetail == 1)
	{
		// Medium detail.
		bAllowLensFlares	= TRUE;
		ParticleLODBias		= 2;
		bAllowFogVolumes	= TRUE;
	}
	else
	{
		// High detail.
		bAllowLensFlares	= TRUE;
		ParticleLODBias		= 0;
		bAllowFogVolumes	= TRUE;
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	'Friendly' decal quality.
-----------------------------------------------------------------------------*/

INT FSystemSettings::GetFriendlyDecalQuality() const
{
	if (!bAllowStaticDecals)
	{
		// Low detail; neither static nor dynamic decals.
		return 0;
	}
	else if (!bAllowDynamicDecals)
	{
		// Medium detail; static decals, no dynamic decals.
		return 1;
	}
	else 
	{
		// High detail; both static and dynamic decals.
		return 2;
	}
}

/** Sets the decal quality.  Doesn't flush the rendering thread. */
UBOOL FSystemSettings::SetFriendlyDecalQuality(INT InDecalQuality)
{
	if (InDecalQuality == 0)
	{
		// Low detail; neither static nor dynamic decals.
		bAllowStaticDecals	= FALSE;
		bAllowDynamicDecals	= FALSE;
	}
	else if (InDecalQuality == 1)
	{
		// Medium detail; static decals, no dynamic decals.
		bAllowStaticDecals	= TRUE;
		bAllowDynamicDecals	= FALSE;
	}
	else 
	{
		// High detail; both static and dynamic decals.
		bAllowStaticDecals	= TRUE;
		bAllowDynamicDecals	= TRUE;
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	'Friendly' lighting quality.
-----------------------------------------------------------------------------*/

INT FSystemSettings::GetFriendlyLightingQuality() const
{
	if (!bAllowDynamicLights && !bAllowDirectionalLightMaps)
	{
		// Low detail; no dynamic lighting, no directional lightmaps.
		return 0;
	}
	else if (!bAllowDynamicLights && bAllowDirectionalLightMaps)
	{
		// Medium detail; no dynamic lighting, directional lightmaps.
		return 1;
	}
	else
	{
		// High detail; dynamic lighting, directional lightmaps.
		return 2;
	}
}

/** Sets the lighting quality.  Doesn't flush the rendering thread or update lightmaps. */
UBOOL FSystemSettings::SetFriendlyLightingQuality(INT InLightingQuality)
{
	if (InLightingQuality == 0)
	{
		// Low detail; no dynamic lighting, no directional lightmaps.
		bAllowDynamicLights			= FALSE;
		bUseCompositeDynamicLights	= TRUE;
		bAllowDirectionalLightMaps	= FALSE;
	}
	else if (InLightingQuality == 1)
	{
		// Medium detail; no dynamic lighting, directional lightmaps.
		bAllowDynamicLights			= FALSE;
		bUseCompositeDynamicLights	= TRUE;
		bAllowDirectionalLightMaps	= TRUE;
	}
	else 
	{
		// High detail; dynamic lighting, directional lightmaps.
		bAllowDynamicLights			= TRUE;
		bUseCompositeDynamicLights	= FALSE;
		bAllowDirectionalLightMaps	= TRUE;
	}
	return TRUE;
}

/**
 * Makes System Settings take effect on the renderthread (exe 0x10AE4710, render command 0x10AE3AF0): seven values are copied into the render thread's
 * copy; the scene render targets are updated when any of them changed (exe 0x10B0E350).
 */
void FSystemSettings::ApplySystemSettings()
{
	FSystemSettings::FRenderThreadSettings NewSettings;
	NewSettings.bAllowMotionBlur		= GSystemSettings.bAllowMotionBlur;
	NewSettings.bAllowAmbientOcclusion	= GSystemSettings.bAllowAmbientOcclusion;
	NewSettings.bAllowDynamicShadows	= GSystemSettings.bAllowDynamicShadows;
	NewSettings.bAllowFogVolumes		= GSystemSettings.bAllowFogVolumes;
	NewSettings.MaxMultiSamples			= GSystemSettings.MaxMultiSamples;
	NewSettings.MinShadowResolution		= GSystemSettings.MinShadowResolution;
	NewSettings.MaxShadowResolution		= GSystemSettings.MaxShadowResolution;
	ENQUEUE_UNIQUE_RENDER_COMMAND_ONEPARAMETER(
		ActivateSystemSettings,
		FSystemSettings::FRenderThreadSettings,NewSettings,NewSettings,
		{
			// Should we create or release certain rendertargets?
			const UBOOL bUpdateRenderTargets =
				(GSystemSettings.RenderThreadSettings.bAllowMotionBlur		!= NewSettings.bAllowMotionBlur) ||
				(GSystemSettings.RenderThreadSettings.bAllowAmbientOcclusion != NewSettings.bAllowAmbientOcclusion) ||
				(GSystemSettings.RenderThreadSettings.bAllowDynamicShadows	!= NewSettings.bAllowDynamicShadows) ||
				(GSystemSettings.RenderThreadSettings.bAllowFogVolumes		!= NewSettings.bAllowFogVolumes) ||
				(GSystemSettings.RenderThreadSettings.MaxMultiSamples		!= NewSettings.MaxMultiSamples) ||
				(GSystemSettings.RenderThreadSettings.MinShadowResolution	!= NewSettings.MinShadowResolution) ||
				(GSystemSettings.RenderThreadSettings.MaxShadowResolution	!= NewSettings.MaxShadowResolution);

			GSystemSettings.RenderThreadSettings = NewSettings;

			if(bUpdateRenderTargets)
			{
				GSceneRenderTargets.UpdateRHI();
			}
		});
}

/**
 * exe 0x10AE5D20 / 0x10AE5B20 (see the declaration).
 */
void FSystemSettings::ApplyNewSettings(const FSystemSettingsData& NewSettings, UBOOL bWriteToIni)
{
	if( !GEngine )
	{
		// exe 0x10AE5D41: before the engine exists the block is simply replaced.
		*static_cast<FSystemSettingsData*>(this) = NewSettings;
		if( bWriteToIni )
		{
			if( bSetupForEditorMode )
			{
				debugf(TEXT("Can't save system settings to ini in an editor mode"));
			}
			else
			{
				WriteSettingsToIni( GEngineUserSettingsIni );
			}
			// PORT3240: retail 0x10AE5D8E
			if( !bSetupForEditorMode )
			{
				DumpSettingsBlock( *this, TEXT("System Settings changed using SetFriendlyGraphicsSettings:") );
			}
		}
		return;
	}

	// exe 0x10AE5B20. Some of these settings are shared between threads, so flush the rendering thread first (exe 0x10A46F60).
	FlushRenderingCommands();

	const FSystemSettingsData OldSettings = *static_cast<FSystemSettingsData*>(this);

	// exe: this+30 .. (236 bytes, dwords 29..87: texture LOD groups, streaming / filtering switches, anisotropy, foliage radius) changed?
	const UBOOL bTextureBlockChanged = appMemcmp( &TextureLODSettings, &NewSettings.TextureLODSettings, 236 ) != 0;
	const UBOOL bVSyncChanged = bUseVSync != NewSettings.bUseVSync;
	const UBOOL bResolutionChanged =
		ResX != NewSettings.ResX || ResY != NewSettings.ResY || bFullscreen != NewSettings.bFullscreen
		|| bAllowFloatingPointRenderTargets != NewSettings.bAllowFloatingPointRenderTargets || bAllowColorBalance != NewSettings.bAllowColorBalance;
	const UBOOL bLightMapTypeChanged = bAllowDirectionalLightMaps != NewSettings.bAllowDirectionalLightMaps;
	const UBOOL bDetailModeChanged = DetailMode != NewSettings.DetailMode;

	*static_cast<FSystemSettingsData*>(this) = NewSettings;

	// Texture LOD / streaming changes need the textures to be updated (exe 0x10AE5A30). If that is not possible the old values stay.
	UBOOL bTexturesUpdated = FALSE;
	if( bTextureBlockChanged )
	{
		bTexturesUpdated = UpdateTextureStreaming();
	}

	// A new resolution or vsync setting is given to the viewport (exe: GEngine +612 viewport frame, Resize(ResX,ResY,Fullscreen,-1,-1)).
	if( bResolutionChanged || bVSyncChanged )
	{
		if( GEngine->GameViewport && GEngine->GameViewport->ViewportFrame )
		{
			GEngine->GameViewport->ViewportFrame->Resize( ResX, ResY, bFullscreen );
		}
	}

	if( bWriteToIni )
	{
		if( bSetupForEditorMode )
		{
			debugf(TEXT("Can't save system settings to ini in an editor mode"));
		}
		else
		{
			WriteSettingsToIni( GEngineUserSettingsIni );
		}
	}

	// We don't support switching lightmap type at run-time (exe: dword_123DA1FC is set once a world has been loaded).
	if( bLightMapTypeChanged && GWorld )
	{
		debugf(TEXT("Can't change lightmap type at run-time."));
		bAllowDirectionalLightMaps = OldSettings.bAllowDirectionalLightMaps;
	}

	// If the textures couldn't be updated (cooked content), the old texture block stays.
	// PORT3240: retail 0x10AE5CF5 compares 236 bytes but restores only the 216-byte FTextureLODSettings (0xD8).
	if( bTextureBlockChanged && !bTexturesUpdated )
	{
		appMemcpy( &TextureLODSettings, &OldSettings.TextureLODSettings, 216 );
	}

	// Reattach components if world-detail settings have changed (exe 0x10AE5630).
	if( bDetailModeChanged )
	{
		FGlobalComponentReattachContext PropagateDetailModeChanges;
	}

	// PORT3240: retail 0x10AE5B20 does not push the render thread values (only Initialize does, exe 0x10AE5614); the dump follows (exe 0x10AE5D8E).
	if( bWriteToIni && !bSetupForEditorMode )
	{
		DumpSettingsBlock( *this, TEXT("System Settings changed using SetFriendlyGraphicsSettings:") );
	}
}


/*-----------------------------------------------------------------------------
	'Friendly' shadow quality.
-----------------------------------------------------------------------------*/

INT FSystemSettings::GetFriendlyShadowQuality() const
{
	if (ShadowFilterQualityBias < 0 && !bAllowDynamicShadows && !bAllowLightEnvironmentShadows)
	{
		// Low detail; all shadow settings set to 'low'.
		return 0;
	}
	else if (ShadowFilterQualityBias == 0)
	{
		// Medium detail; any shadow settings set to 'medium'.
		return 1;
	}
	else
	{
		// High detail; any shadow settings set to 'high'.
		return 2;
	}
}

/** Sets the shadow quality.  Doesn't flush the rendering thread. */
UBOOL FSystemSettings::SetFriendlyShadowQuality(INT InShadowQuality)
{
	if (InShadowQuality == 0)
	{
		// Low detail.
		ShadowFilterQualityBias			= -1;
		bAllowDynamicShadows			= FALSE;
		bAllowLightEnvironmentShadows	= FALSE;
	}
	else if (InShadowQuality == 1)
	{
		// Medium detail.
		ShadowFilterQualityBias			= 0;
		bAllowDynamicShadows			= TRUE;
		bAllowLightEnvironmentShadows	= TRUE;
	}
	else 
	{
		// High detail.
		ShadowFilterQualityBias			= 1;
		bAllowDynamicShadows			= TRUE;
		bAllowLightEnvironmentShadows	= TRUE;
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	'Friendly' post process quality.
-----------------------------------------------------------------------------*/

INT FSystemSettings::GetFriendlyPostProcessQuality() const
{
	if (!bAllowBloom || !bAllowDepthOfField)
	{
		// Low detail; bloom/motion blur/depth of field disabled.
		return 0;
	}
	else if (!bAllowMotionBlur)
	{
		// Medium detail; bloom/depth of field enabled, motion blur disabled.
		return 1;
	}
	else 
	{
		// High detail; bloom/motion blur/depth of field enabled.
		return 2;
	}

}

/** Sets the post process quality.  Doesn't flush the rendering thread. */
UBOOL FSystemSettings::SetFriendlyPostProcessQuality(INT InPostProcessQuality)
{
	if (InPostProcessQuality == 0)
	{
		// Low detail; bloom/motion blur/depth of field disabled.
		bAllowBloom = FALSE;
		bUseHighQualityBloom = FALSE;
		bAllowDepthOfField = FALSE;
		bAllowMotionBlur = FALSE;
	}
	else if (InPostProcessQuality == 1)
	{
		// Medium detail; low-quality bloom/depth of field enabled, motion blur disabled.
		bAllowBloom = TRUE;
		bUseHighQualityBloom = FALSE;
		bAllowDepthOfField = TRUE;
		bAllowMotionBlur = FALSE;
	}
	else 
	{
		// High detail; high-quality bloom/motion blur/depth of field enabled.
		bAllowBloom = TRUE;
		bUseHighQualityBloom = TRUE;
		bAllowDepthOfField = TRUE;
		bAllowMotionBlur = TRUE;
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	'Friendly' VSync
-----------------------------------------------------------------------------*/

UBOOL FSystemSettings::GetFriendlyVSyncValue() const
{
	return bUseVSync;
}

/** Sets the VSync option.  Doesn't flush the rendering thread. */
UBOOL FSystemSettings::SetFriendlyVSyncValue(UBOOL bVSync)
{
	bUseVSync = bVSync;
	return TRUE;
}

/*-----------------------------------------------------------------------------
	'Friendly' MSAA
-----------------------------------------------------------------------------*/

UBOOL FSystemSettings::GetFriendlyMSAAValue() const
{
	return MaxMultiSamples > 1;
}

/** Sets the VSync option.  Doesn't flush the rendering thread. */
UBOOL FSystemSettings::SetFriendlyMSAAValue(UBOOL bUseMSAA)
{
	MaxMultiSamples = bUseMSAA ? 4 : 1;
	return TRUE;
}

/*-----------------------------------------------------------------------------
	'Friendly' AllowD3D10
-----------------------------------------------------------------------------*/

UBOOL FSystemSettings::GetFriendlyAllowD3D10Value() const
{
	return bAllowD3D10;
}

/** Sets the VSync option.  Doesn't flush the rendering thread. */
UBOOL FSystemSettings::SetFriendlyAllowD3D10Value(UBOOL bInAllowD3D10)
{
	bAllowD3D10 = bInAllowD3D10;
	return TRUE;
}


/*-----------------------------------------------------------------------------
	Resolution.
-----------------------------------------------------------------------------*/

/**
 * @param	ResX			[Out] Horizontal screen resolution.
 * @param	ResY			[Out] Vertical screen resolution.
 * @param	bIsFullscreen	[Out] TRUE if the screen is fullscreen.
 */
void FSystemSettings::GetResolution(INT& OutResX, INT& OutResY, UBOOL& OutbIsFullscreen) const
{
	// PORT3240: retail has no GEngine/Client check here (no assertion text in the exe).
	OutResX = GEngine->Client->StartupResolutionX;
	OutResY = GEngine->Client->StartupResolutionY;
	OutbIsFullscreen = GEngine->Client->StartupFullscreen;
}

/**
 * Sets current resolution and fullscreen settings, updates the viewport.
 *
 * @param	ResX						New horizontal screen resolution.
 * @param	ResY						New vertical screen resolution.
 * @param	bIsFullscreen				Specifies whether the screen should be fullscreen.
 * @param	bForceToChangeResolution	Force to change resolution
 *
 * @return		TRUE if resolution and fullscreen were set successfully, FALSE otherwise.
 */
UBOOL FSystemSettings::SetResolution(INT ResX, INT ResY, UBOOL bIsFullscreen, UBOOL bForceToChangeResolution )
{
	bOverrideResolution = bForceToChangeResolution;
	OverriddenResolutionX = ResX;
	OverriddenResolutionY = ResY;

	if ( GEngine
		&& GEngine->Client
		&& GEngine->GameViewport
		&& GEngine->GameViewport->ViewportFrame )
	{
		GEngine->Client->StartupResolutionX = ResX;
		GEngine->Client->StartupResolutionY = ResY;
		GEngine->Client->StartupFullscreen = bIsFullscreen;
		
		if ( TRUE == bForceToChangeResolution )
		{
			GEngine->GameViewport->ViewportFrame->Resize(ResX, ResY, bIsFullscreen);
		}
		return TRUE;
	}

	// if force to change resolution is FALSE than the function should return TRUE at this point
	return !bForceToChangeResolution;
}

/**
 * Sets current resolution and fullscreen settings, updates the viewport.
 * If the set was successful, the settings are also saved to .ini.
 *
 * @param	ResX						New horizontal screen resolution.
 * @param	ResY						New vertical screen resolution.
 * @param	bIsFullscreen				Specifies whether the screen should be fullscreen.
 * @param	bForceToChangeResolution	Force to change resolution
 *
 * @return		TRUE if resolution and fullscreen were set successfully, FALSE otherwise.
 */
UBOOL FSystemSettings::SetAndSaveResolution(INT ResX, INT ResY, UBOOL bIsFullScreen, UBOOL bForceToChangeResolution )
{
	if ( SetResolution(ResX, ResY, bIsFullScreen, bForceToChangeResolution ) )
	{
		GConfig->SetInt( TEXT("WinDrv.WindowsClient"), TEXT("StartupResolutionX"), ResX, GEngineUserSettingsIni );
		GConfig->SetInt( TEXT("WinDrv.WindowsClient"), TEXT("StartupResolutionY"), ResY, GEngineUserSettingsIni );
		GConfig->SetBool( TEXT("WinDrv.WindowsClient"), TEXT("StartupFullscreen"), bIsFullScreen, GEngineUserSettingsIni );
		GConfig->Flush( FALSE, GEngineUserSettingsIni );
		return TRUE;
	}
	return FALSE;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
