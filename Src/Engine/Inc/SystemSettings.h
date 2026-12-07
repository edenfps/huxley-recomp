/*=============================================================================
	SystemSettings.cpp: Unreal engine HW compat scalability system.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#ifndef __SYSTEMSETTINGS_H__
#define __SYSTEMSETTINGS_H__

/*-----------------------------------------------------------------------------
	System settings and scalability options.
-----------------------------------------------------------------------------*/

/**
 * PORT3240: the 3240 FSystemSettingsData, the 388 byte (97 dword) settings block that follows the vtable pointer of the exe's FSystemSettings
 * (GSystemSettings 0x123DA2B0, data at 0x123DA2B4; recomp code reads and writes it as raw dwords, see FHuxleySystemSettingsRaw). The member order is
 * the exe's: it is fixed by the ini key tables (exe 0x10AE36D0 read, 0x10AE5750 write, 0x10AE4E70 log), the defaults (0x10AE3510, 0x10AE3640) and
 * the readers of the individual dwords. Members whose meaning the exe does not reveal are called PORT3240_UnknownN (N = dword index).
 */
/** PORT3240: scalability levels 1..5 (retail 0x10ae3a9f asserts Level>=FSL_Level1 && Level<=FSL_Level5) */
enum EFullSystemLevel
{
	FSL_Level1 = 1,
	FSL_Level2,
	FSL_Level3,
	FSL_Level4,
	FSL_Level5,
};

struct FSystemSettingsData
{
	/** Augments TextureLODSettings with access to TextureLODGroups. */
	struct FExposedTextureLODSettings : public FTextureLODSettings
	{
	public:
		/** @return		A handle to the indexed LOD group. */
		FTextureLODGroup& GetTextureLODGroup(INT GroupIndex)
		{
			check( GroupIndex >= 0 && GroupIndex < TEXTUREGROUP_MAX );
			return TextureLODGroups[GroupIndex];
		}
		/** @return		A handle to the indexed LOD group. */
		const FTextureLODGroup& GetTextureLODGroup(INT GroupIndex) const
		{
			check( GroupIndex >= 0 && GroupIndex < TEXTUREGROUP_MAX );
			return TextureLODGroups[GroupIndex];
		}
	};

	/** exe 0x10AE3510 + 0x10AE3640: the default values. */
	FSystemSettingsData()
	:	DetailMode						( DM_High )
	,	bAllowSpeedTreeLeaves			( TRUE )
	,	bAllowSpeedTreeFronds			( TRUE )
	,	bAllowStaticDecals				( TRUE )
	,	bAllowDynamicDecals				( TRUE )
	,	bAllowDynamicLights				( TRUE )
	,	bAllowDynamicShadows			( TRUE )
	,	bAllowLightEnvironmentShadows	( TRUE )
	,	bUseCompositeDynamicLights		( FALSE )
	,	bAllowDirectionalLightMaps		( TRUE )
	,	bAllowMotionBlur				( TRUE )
	,	bAllowDepthOfField				( TRUE )
	,	bAllowAmbientOcclusion			( TRUE )
	,	bAllowBloom						( TRUE )
	,	bAllowSunScatter				( TRUE )
	,	bUseHighQualityBloom			( TRUE )
	,	PORT3240_Unknown16				( TRUE )
	,	PORT3240_Unknown17				( FALSE )
	,	bAllowLensFlares				( TRUE )
	,	bAllowFogVolumes				( TRUE )
	,	PORT3240_Unknown20				( TRUE )
	,	SkeletalMeshLODBias				( 0 )
	,	PORT3240_Unknown22				( 0 )
	,	ParticleLODBias					( 0 )
	,	ShadowFilterQualityBias			( 0 )
	,	PORT3240_Unknown25				( 0 )
	,	MinShadowResolution				( 32 )
	,	MaxShadowResolution				( 512 )
	,	ShadowTexelsPerPixel			( 2.0f )
	,	bOnlyStreamInTextures			( FALSE )
	,	bUseTrilinearFiltering			( FALSE )
	,	MaxAnisotropy					( 4 )
	,	PORT3240_Unknown86				( 1.0f )
	,	FoliageDrawRadiusMultiplier		( 1.0f )
	,	bUseVSync						( FALSE )
	,	ScreenPercentage				( 100.f )
	,	bUpscaleScreenPercentage		( TRUE )
	,	ResX							( 800 )
	,	ResY							( 600 )
	,	bFullscreen						( FALSE )
	,	bAllowFloatingPointRenderTargets( TRUE )
	,	bAllowColorBalance				( TRUE )
	,	MaxMultiSamples					( 1 )
	{}

	/** Current detail mode; determines whether components of actors should be updated/ ticked.					*/
	INT		DetailMode;										// dword 0
	/** Whether to allow rendering of SpeedTree leaves.					*/
	UBOOL	bAllowSpeedTreeLeaves;							// 1
	/** Whether to allow rendering of SpeedTree fronds.					*/
	UBOOL	bAllowSpeedTreeFronds;							// 2
	/** Whether to allow static decals.									*/
	UBOOL	bAllowStaticDecals;								// 3
	/** Whether to allow dynamic decals.								*/
	UBOOL	bAllowDynamicDecals;							// 4
	/** Whether to allow dynamic lights.								*/
	UBOOL	bAllowDynamicLights;							// 5
	/** Whether to allow dynamic shadows.								*/
	UBOOL	bAllowDynamicShadows;							// 6
	/** Whether to allow dynamic light environments to cast shadows.	*/
	UBOOL	bAllowLightEnvironmentShadows;					// 7
	/** Whether to composte dynamic lights into light environments.		*/
	UBOOL	bUseCompositeDynamicLights;						// 8
	/**  Whether to allow directional lightmaps, which use the material's normal and specular. */
	UBOOL	bAllowDirectionalLightMaps;						// 9
	/** Whether to allow motion blur.									*/
	UBOOL	bAllowMotionBlur;								// 10
	/** Whether to allow depth of field.								*/
	UBOOL	bAllowDepthOfField;								// 11
	/**
	 * Whether to allow ambient occlusion (exe: read at 0x123DA2E4 by the game thread, via RenderThreadSettings by the render thread; the user's
	 * EnableAO, forced on in the editor, ApplySystemSettings 0x1119C9A0).
	 */
	UBOOL	bAllowAmbientOcclusion;							// 12
	/** Whether to allow bloom.											*/
	UBOOL	bAllowBloom;									// 13
	/** Whether to allow sun scattering (exe 0x123DA2EC; the user's EnableSunScattering, forced on in the editor).	*/
	UBOOL	bAllowSunScatter;								// 14
	/** Whether to use high quality bloom or fast versions.				*/
	UBOOL	bUseHighQualityBloom;							// 15
	UBOOL	PORT3240_Unknown16;								// 16 (default TRUE)
	UBOOL	PORT3240_Unknown17;								// 17 (default FALSE)
	/** Whether to allow rendering of LensFlares.						*/
	UBOOL	bAllowLensFlares;								// 18
	/** Whether to allow fog volumes (no ini key in 3240).				*/
	UBOOL	bAllowFogVolumes;								// 19
	UBOOL	PORT3240_Unknown20;								// 20 (default TRUE)
	/** LOD bias for skeletal meshes.									*/
	INT		SkeletalMeshLODBias;							// 21
	INT		PORT3240_Unknown22;								// 22
	/** LOD bias for particle systems (the user's DetailMode.Max - DetailMode.Current).						*/
	INT		ParticleLODBias;								// 23
	/** Quality bias for projected shadow buffer filtering.	 Higher values use better quality filtering.		*/
	INT		ShadowFilterQualityBias;						// 24
	INT		PORT3240_Unknown25;								// 25
	/** PORT3240: render thread copy member (exe 0x10AE4710 copies dword 26 / 27); defaults 32 / 512, 2.0 for the texel density. */
	INT		MinShadowResolution;							// 26
	INT		MaxShadowResolution;							// 27
	FLOAT	ShadowTexelsPerPixel;							// 28
	/** Global texture LOD settings (18 groups of 3 dwords, copied from the texture quality preset by UHuxleyGameEngine::ApplySystemSettings).	*/
	FExposedTextureLODSettings TextureLODSettings;			// 29 .. 82
	/** If enabled, texture will only be streamed in, not out.			*/
	UBOOL	bOnlyStreamInTextures;							// 83
	/** Whether to use trilinear filtering or not.						*/
	UBOOL	bUseTrilinearFiltering;							// 84
	/** Maximum level of anisotropy used.																		*/
	INT		MaxAnisotropy;									// 85
	FLOAT	PORT3240_Unknown86;								// 86 (default 1.0)
	/** Multiplier of the foliage draw radius (ini FoliageDrawRadiusMultiplier; the user's detail factor 0 / 0.5 / 1).	*/
	FLOAT	FoliageDrawRadiusMultiplier;					// 87
	/** Whether to use VSync or not.									*/
	UBOOL	bUseVSync;										// 88
	/** Percentage of screen main view should take up.					*/
	FLOAT	ScreenPercentage;								// 89
	/** Whether to upscale at the end of the frame when ScreenPercentage < 100.0f.								*/
	UBOOL	bUpscaleScreenPercentage;						// 90
	/** Screen resolution of the settings block.						*/
	INT		ResX;											// 91
	INT		ResY;											// 92
	UBOOL	bFullscreen;									// 93
	/**
	 * Whether to allow floating point render targets: this is also HDR rendering (exe 0x123DA42C, read by the uber post process, sun scatter and
	 * distortion code; the user's HDRRendering, ini key FLOATINGPOINTRENDERTARGETS).
	 */
	UBOOL	bAllowFloatingPointRenderTargets;				// 94
	/** Whether to allow the colour balance (grade) of the uber post process (ini key COLORBALANCE).			*/
	UBOOL	bAllowColorBalance;								// 95
	/** The maximum number of MSAA samples to use.						*/
	INT		MaxMultiSamples;								// 96
};

class FSystemSettings : public FExec, public FSystemSettingsData
{
public:
	/** Constructor, initializing all member variables. */
	FSystemSettings();

	/** Empty virtual destructor. */
	virtual ~FSystemSettings()
	{}

	/**
	 * Initializes system settings and included texture LOD settings.
	 *
	 * @param bSetupForEditor	Whether to initialize settings for Editor
	 */
	virtual void Initialize( UBOOL bSetupForEditor );

	/**
	 * Saves current settings to the specified ini.
	 *
	 * @param	IniFilename		The .ini file to save to.
	 */
	virtual void WriteSettingsToIni(const TCHAR* IniFilename=GEngineUserSettingsIni);

	/**
	 * Loads settings from the specified ini.
	 *
	 * @param	IniFilename		The .ini file to load from.
	 */
	virtual void ReadSettingsFromIni(const TCHAR* IniFilename=GEngineUserSettingsIni);

	/**
	 * Exec handler implementation.
	 *
	 * @param Cmd	Command to parse
	 * @param Ar	Output device to log to
	 *
	 * @return TRUE if command was handled, FALSE otherwise
	 */
	virtual UBOOL Exec( const TCHAR* Cmd, FOutputDevice& Ar );

	/**
	 * Scale X,Y offset/size of screen coordinates if the screen percentage is not at 100%
	 *
	 * @param X - in/out X screen offset
	 * @param Y - in/out Y screen offset
	 * @param SizeX - in/out X screen size
	 * @param SizeY - in/out Y screen size
	 */
	void ScaleScreenCoords( INT& X, INT& Y, UINT& SizeX, UINT& SizeY );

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
	void UnScaleScreenCoords( 
		INT &OriginalX, INT &OriginalY, 
		UINT &OriginalSizeX, UINT &OriginalSizeY, 
		FLOAT InX, FLOAT InY, 
		FLOAT InSizeX, FLOAT InSizeY);

	/** Indicates whether upscaling is needed */
	UBOOL NeedsUpscale() const;

	/** Struct for quickly getting/setting graphics settings. */
	class FFriendlyGraphicsSettings
	{
	public:
		INT ScreenPercentage;
		INT TextureDetail;
		INT CharacterDetail;
		INT WorldDetail;
		INT FXDetail;
		INT DecalQuality;
		INT LightingQuality;
		INT ShadowQuality;
		INT PostProcessQuality;
		UBOOL bUseVSync;
		UBOOL bUseMSAA;
		UBOOL bAllowD3D10;
	};

	/** 
	* @param	OutSettings		[Out] Receives the current settings. 
	* @param	bReadFromIni	[In] re-read values from game ini before reading values
	*/
	// PORT3240: retail FSystemSettings vtable (0x11D690DC) has 5 slots: Exec, deleting dtor, Initialize, WriteSettingsToIni,
	// ReadSettingsFromIni. Everything below is non-virtual (the Gears "Friendly" settings API has no code in the exe).
	void GetFriendlyGraphicsSettings(FFriendlyGraphicsSettings* OutSettings, UBOOL bReadFromIni=TRUE);
	/**
	 * Sets the new settings, and optionally writes them out to the specified ini file.
	 *
	 * @param	NewSettings		The New settings to apply
	 * @param	IniFilename		If non-NULL, the new settings are written to this ini file.
	 * @return					TRUE if the settings were applied, FALSE if they couldn't be applied immediately.
	 */
	UBOOL SetFriendlyGraphicsSettings(const FFriendlyGraphicsSettings& NewSettings, const TCHAR* IniFilename=GEngineUserSettingsIni);

	INT GetFriendlyScreenPercentage() const;
	INT GetFriendlyTextureDetail() const;
	INT GetFriendlyCharacterDetail() const;
	INT GetFriendlyWorldDetail() const;
	INT GetFriendlyFXDetail() const;
	INT GetFriendlyDecalQuality() const;
	INT GetFriendlyLightingQuality() const;
	INT GetFriendlyShadowQuality() const;
	INT GetFriendlyPostProcessQuality() const;
	UBOOL GetFriendlyVSyncValue() const;
	UBOOL GetFriendlyMSAAValue() const;
	UBOOL GetFriendlyAllowD3D10Value() const;

	/** Sets the screen percentage.  Doesn't flush the rendering thread. */
	UBOOL SetFriendlyScreenPercentage(INT InScreenPercentage);
	/** Sets the texture detail.  Doesn't flush the rendering thread. */
	UBOOL SetFriendlyTextureDetail(INT InTextureDetail);
	/** Sets the character detail.  Doesn't flush the rendering thread. */
	UBOOL SetFriendlyCharacterDetail(INT InCharacterDetail);
	/** Sets the world detail.  Doesn't flush the rendering thread. */
	UBOOL SetFriendlyWorldDetail(INT InWorldDetail);
	/** Sets the FX detail.  Doesn't flush the rendering thread. */
	UBOOL SetFriendlyFXDetail(INT InFXDetail);
	/** Sets the decal quality.  Doesn't flush the rendering thread. */
	UBOOL SetFriendlyDecalQuality(INT InDecalQuality);
	/** Sets the lighting quality.  Doesn't flush the rendering thread or update lightmaps. */
	UBOOL SetFriendlyLightingQuality(INT InLightingQuality);
	/** Sets the shadow quality.  Doesn't flush the rendering thread. */
	UBOOL SetFriendlyShadowQuality(INT InShadowQuality);
	/** Sets the post process quality.  Doesn't flush the rendering thread. */
	UBOOL SetFriendlyPostProcessQuality(INT InPostProcessQuality);
	/** Sets the VSync value.  Doesn't flush the rendering thread. */
	UBOOL SetFriendlyVSyncValue(UBOOL bVSync);
	/** Sets the MSAA value.  Doesn't flush the rendering thread. */
	UBOOL SetFriendlyMSAAValue(UBOOL bUseMSAA);
	/** Sets the D3D10 value.  Doesn't flush the rendering thread. */
	UBOOL SetFriendlyAllowD3D10Value(UBOOL bInAllowD3D10);

	/**
	 * @param	ResX			[Out] Horizontal screen resolution.
	 * @param	ResY			[Out] Vertical screen resolution.
	 * @param	bIsFullscreen	[Out] TRUE if the screen is fullscreen.
	 */
	void GetResolution(INT& OutResX, INT& OutResY, UBOOL& OutbIsFullscreen) const;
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
	UBOOL SetResolution(INT ResX, INT ResY, UBOOL bIsFullscreen, UBOOL bForceToChangeResolution );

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
	UBOOL SetAndSaveResolution(INT ResX, INT ResY, UBOOL bIsFullscreen, UBOOL bForceToChangeResolution );

	/**
	 * Misc options.
	 */

	/** Augments TextureLODSettings with access to TextureLODGroups. */
	typedef FSystemSettingsData::FExposedTextureLODSettings FExposedTextureLODSettings;

	/**
	 * PORT3240: applies a complete new settings block (exe FSystemSettings::ApplyNewSettings 0x10AE5D20, thiscall on GSystemSettings 0x123DA2B0).
	 * Before the engine exists the block is just copied (and optionally written to the user ini); afterwards (exe 0x10AE5B20) the differences are
	 * acted upon: texture block change -> texture streaming update, resolution / vsync change -> viewport resize, detail mode change ->
	 * all components are reattached, a changed lightmap type is refused at run-time.
	 *
	 * @param	NewSettings		The complete new settings block (388 bytes, the layout of FSystemSettingsData).
	 * @param	bWriteToIni		Whether the settings are written to the user ini (not allowed in editor mode).
	 */
	void ApplyNewSettings(const FSystemSettingsData& NewSettings, UBOOL bWriteToIni);

	/** Are we running on Vista and DX9?  (2007 member, not part of the 3240 settings block.) */
	UBOOL	bIsRunningOnVistaAndDX9;

	/** Whether to allow the GPU to lag one frame behind the rendering thread. (2007 member, not part of the 3240 settings block.) */
	UBOOL	bAllowOneFrameGPULag;

	/** Added to override game resolution when CompatScale commandline has been defined */
	UBOOL	bOverrideResolution;
	/** Overridden resolution when CompatScale commandline has been defined	*/
	UINT	OverriddenResolutionX;
	/** Overridden resolution when CompatScale commandline has been defined	*/
	UINT	OverriddenResolutionY;

	/** Whether to use D3D10 when it's available. (2007 member, not part of the 3240 settings block.) */
	UBOOL	bAllowD3D10;

	/** Makes System Settings take effect on the renderthread */
	void	ApplySystemSettings();

	/**
	 * Container for renderthread version of FSystemSettings.
	 * PORT3240: 7 dwords in the exe (this+392 .. +420, copied from settings dwords 10 / 12 / 6 / 19 / 96 / 26 / 27 by exe 0x10AE4710, applied by the
	 * render command 0x10AE3AF0 which updates the scene render targets when any of them changed).
	 */
	struct FRenderThreadSettings
	{
		UBOOL	bAllowMotionBlur;
		UBOOL	bAllowAmbientOcclusion;
		UBOOL	bAllowDynamicShadows;
		UBOOL	bAllowFogVolumes;
		INT		MaxMultiSamples;
		INT		MinShadowResolution;
		INT		MaxShadowResolution;
	};

	/** Current renderthread state */
	FRenderThreadSettings	RenderThreadSettings;

	/** PORT3240 (exe this+420): TRUE when the settings were initialized for the editor (no saving to the ini, "SystemSettingsEditor" section). */
	UBOOL	bSetupForEditorMode;

	/**
	 * PORT3240: the five "AppCompatBucketN" scalability presets (FSL_Level1..5, exe this+424 + 388 * (Level-1), accessor 0x10AE3A70) read by Initialize
	 * (exe 0x10AE54F0) from the ini sections AppCompatBucket1..5.
	 */
	FSystemSettingsData	AppCompatBuckets[5];

	/** PORT3240 (exe 0x10AE3A70): the preset of a scalability level 1..5. */
	FSystemSettingsData& GetAppCompatBucket(INT Level);

	/**
	 * PORT3240 (exe 0x10AE4540): the retail friendly summary of a settings block, as logged by DumpSettingsBlock. Not the 2007 FFriendlyGraphicsSettings: the
	 * 3240 code finds the AppCompatBucket (level 1..5, 0 = custom) that matches parts of the block.
	 */
	struct FRetailFriendlySettings
	{
		INT TextureDetail;		// level of the preset with the same texture block (exe 0x10AE4300)
		INT WorldDetail;		// level of the preset with the same first 116 bytes (exe 0x10AE4360)
		INT bUseVSync;
		INT bUseMSAA;
		INT bFullscreen;
		INT ScreenPercentage;
		INT bUpscaleScreenPercentage;
		INT ResX;
		INT ResY;
	};

	/** PORT3240 (exe 0x10AE4540): fills the friendly summary of a settings block. */
	static void GetRetailFriendlySettings(FRetailFriendlySettings& Out, const FSystemSettingsData& Data);

	/** PORT3240 (exe 0x10AE4E70 with 0x10AE4930): logs a complete settings block under the header text (category Init). */
	static void DumpSettingsBlock(const FSystemSettingsData& Data, const TCHAR* Header);

	/** PORT3240 (exe 0x10AE36D0): reads a complete settings block from an ini section. */
	static void ReadSettingsBlockFromIni(FSystemSettingsData& Data, const TCHAR* Section, const TCHAR* IniFilename);

protected:
	/** Amount of total system memory in MByte.							*/
	INT		CPUMemory;
	/** CPU Frequency in MHz											*/
	INT		CPUFrequency;
	/** Number of physical CPUs, disregarding hyper-threading.			*/
	INT		CPUCount;
	/** CPU vendor string.												*/
	FString	CPUVendorString;

	/** Supported pixel shader model * 10, so 30 for 3.0				*/
	INT		GPUShaderModel;
	/** On-board GPU memory in MByte.									*/
	INT		GPUMemory;
	/** GPU vendor id.													*/
	INT		GPUVendorId;
	/** GPU device id.													*/
	INT		GPUDeviceId;

	/**
	 * Reads a single entry and parses it into the group array.
	 *
	 * @param	TextureGroupID		Index/enum of group to parse
	 * @param	MinLODSize			Minimum size, in pixels, below which the code won't bias.
	 * @param	MaxLODSize			Maximum size, in pixels, above which the code won't bias.
	 * @param	LODBias				Group LOD bias.
	 */
	void SetTextureLODGroup(TextureGroup TextureGroupID, int MinLODSize, INT MaxLODSize, INT LODBias);

	/**
	 * Writes the specified texture group LOD settings to the specified ini.
	 *
	 * @param	TextureGroupID		Index/enum of the group to parse
	 * @param	GroupName			String representation of the texture group, to be used as the ini key.
	 * @param	IniFilename			The .ini file to save to.
	 * @param	IniSection			The .ini section to save to.
	 */
	void WriteTextureLODGroupToIni(TextureGroup TextureGroupID, const TCHAR* GroupName, const TCHAR* IniFilename, const TCHAR* IniSection);

	/**
	 * Writes all texture group LOD settings to the specified ini.
	 *
	 * @param	IniFilename			The .ini file to save to.
	 * @param	IniSection			The .ini section to save to.
	 */
	void WriteTextureLODGroupsToIni(const TCHAR* IniFilename, const TCHAR* IniSection);

	/**
	 * Recreates texture resources and drops mips.
	 *
	 * @return		TRUE if the settings were applied, FALSE if they couldn't be applied immediately.
	 */
	UBOOL UpdateTextureStreaming();
};

/**
 * Global scalability accessor, implemented by each project.  Implementations
 * should return a static function-local variable so that system settings can
 * be accessed any any time during static construction.
 */
extern FSystemSettings& GetSystemSettings();

/** Macro providing variable-like syntax for GetSystemSettings(). */
#define GSystemSettings GetSystemSettings()

#endif // __SYSTEMSETTINGS_H__

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
