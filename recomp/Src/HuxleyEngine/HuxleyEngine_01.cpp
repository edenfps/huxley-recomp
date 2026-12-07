// HuxleyEngine_01.cpp - huxleyengine.cpp reconstruction, slice 01 (idx 1-48, 0x1119A8D0 - 0x1119D180,
// huxleyengine.c lines 1-1759).
// 27 functions are real source; the other 21 are generated (deleting destructors, template instantiations, struct
// copy helpers) and only listed in HuxleyEngine_01.NOTES.md.
// The file mixes UHuxleyGameEngine (start-up check, Tick, ApplySystemSettings, the three server-travel routines the
// account link calls), the sprite scene proxy, the old "watch property" stat display, the console-flag lookup and five
// Huxley material expressions.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "HuxleyEngine_01.types.h"

#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// ---------------------------------------------------------------------------------------------------------------------
// Globals / helpers outside this slice (names are ours; addresses are the exe's)
// ---------------------------------------------------------------------------------------------------------------------
extern UBOOL       HuxleyTestMMOConnection();									// 0x11124F70 (ClientTcpLink_11)
extern FString     HuxleyIpToString(DWORD nIP, INT nPort);						// 0x1093FF40 (ClientTcpLink slice 09)
extern INT         g_nSimulJoinKey[4];											// 0x123EEA48..54 16-byte join key (ClientTcpLink slices 09/11)
extern UObject*    sub_10B74E40();												// 0x10B74E40 called after GWorld->GetWorldInfo() in every travel routine; purpose unknown (see HuxleySubsystem_01)

// Tick
class FHuxleyAsyncNetPendingWorld;												// exe RTTI name; vtable 0x11F7xxxx; built by Browse for "?seamless" URLs (0x111A9600)
extern FHuxleyAsyncNetPendingWorld* GAsyncNetPendingWorld;						// 0x123F04C4
// 0x1239945C = GFPSCounter.Total (TStatHistory<DOUBLE>: History[20] at 0x123993B8, HistoryCount 0x12399458, Total 0x1239945C, Max 0x12399464,
// LastTime 0x1239946C, DeltaTime 0x12399474; updated by GuardedMain's loop 0x10905C54). PORT3240: read through GFPSCounter (was a
// recomp-only GFrameTimeSum20 that nothing wrote, so the average was always 0).
extern UBOOL       GHuxleyFPSWarning;											// 0x123F0494 set by UHuxleyGameEngine's exec handler (0x111A1890); one variable with HuxleyEngine_03.cpp's GHuxleyFPSWarning (link wave 1: was GCriticalTimeCheck)
#define GCriticalTimeCheck GHuxleyFPSWarning
extern FLOAT       GCriticalLastFPS;											// 0x123F048C
extern FLOAT       GCriticalLastMS;												// 0x123F0490
extern FLOAT       GCriticalTimeRatio;											// 0x12375E40 "Current Ratio" threshold factor
// Layout of the pending-world object as Tick uses it (32-bit): +0x04 secondary vtable (FCallbackEventDevice base, its
// slot 0 is the deleting destructor), +0x08 UNetDriver*, +0x64 a "finished" flag (name is a guess). 64BIT: pointers/offsets.
#define HX_PENDING_NETDRIVER(P)	(*(UNetDriver**)((BYTE*)(P) + 0x08))
#define HX_PENDING_FINISHED(P)	(*(INT*)((BYTE*)(P) + 0x64))
static void HxDeletePendingWorld(FHuxleyAsyncNetPendingWorld* Pending)
{
	typedef void (__thiscall *FDeletingDtor)(void* This, BYTE bFree);
	void* Sub = (BYTE*)Pending + 4;
	(*(FDeletingDtor*)(*(BYTE**)Sub))(Sub, 1);								// vtable slot 0 of the +4 subobject, flag 1 = delete
}

// ApplySystemSettings
// PORT3240: retail 0x123A2C08 is the engine GIsDumpingMovie (set from -DUMPMOVIE at 0x109127DB); nonzero forces light quality 3
// 0x123DA42C = GSystemSettings data dword 94 = bAllowFloatingPointRenderTargets (GSystemSettings 0x123DA2B0 + 4 + 94*4); the exe reads it
// back after ApplyNewSettings, so HDRRendering ends up as whatever the engine kept (e.g. FALSE when FP targets are not usable).
#define GHuxleyHDRSupported ((INT)GSystemSettings.bAllowFloatingPointRenderTargets)
// 0x123EDD98 = the engine's GRHIShaderPlatform (3 = SM2 here); link wave 1: was GHuxleyShaderPlatform.
#define GHuxleyShaderPlatform ((INT)GRHIShaderPlatform)
extern FArray      GHuxleyTexturePresetArray;								// 0x123F0730 data / +4 num / +8 max: array of 216-byte FTextureLODSettings, one per texture-quality preset (link wave 1: was the bare data pointer GHuxleyTexturePresets)
// 0x10AAD000 (cdecl; Platform 3 = SM2, 0 = default): switch the RHI shader platform. Link wave 1: defined in the private engine
// tree (Port3240_engine.cpp, Engine) as SetShaderPlatformOverride3240 (was HxSetShaderPlatformOverride).
extern void        SetShaderPlatformOverride3240(INT Platform, UBOOL bForce);
// 0x10A794C0 is a THISCALL member of UEngine (ecx = the engine; the earlier slice took it for a cdecl function): store the light
// quality at UEngine+0x380 and forward it to the world scene. Defined in HuxleyEngine_Link.cpp (link wave 1: was HxSetLightQuality).
extern void        HxEngineSetLightQuality(UEngine* Engine, INT Quality);
#define HX_SYSTEM_SETTINGS_DATA()	((BYTE*)&GSystemSettings + 4)				// the 388 bytes after the vptr of GSystemSettings (0x123DA2B0 -> data 0x123DA2B4)

// Console flags (FSET / FUNSET / FGET)
extern TMap<FString, INT> GHuxleyFlags;											// 0x123761C8

// ---------------------------------------------------------------------------------------------------------------------
// 3240 FMaterialCompiler vtable slots the Huxley expressions call (the 2007 reference FMaterialCompiler is different).
// Slot 0 = AddCodeChunk(Type, Flags, Depth, Format, ...), slot 1 = CoerceParameter(Code, DestType) (HLSL text of an earlier
// chunk), slot 5 = GetTextureDependencyLengths(A, B, C). The engine port's FMaterialCompiler now declares these retail slots
// (MaterialShared.h, retail translator vtable 0x11E22430), so they are named calls.
// ---------------------------------------------------------------------------------------------------------------------
#define HX_MC_ADD_CODE_CHUNK(C, Type, Depth, ...)	((C)->AddCodeChunk((EMaterialValueType)(Type), 0, (Depth), __VA_ARGS__))
static FString HxMC_GetParameterCode(FMaterialCompiler* C, INT Code, INT DestType)
{
	return C->CoerceParameter(Code, (EMaterialValueType)DestType);
}
static INT HxMC_GetDepth(FMaterialCompiler* C, INT A, INT B, INT C3)
{
	return C->GetTextureDependencyLengths(A, B, C3);
}

/*-----------------------------------------------------------------------------
	UHuxleyGameEngine
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1119A8D0  slot 99 +396 (name is a guess). Start-up gate: only on the character-select map ("UI-ChrSelect" is the
// default map of the client) does it test the MMO server connection; everywhere else it passes.
UBOOL UHuxleyGameEngine::TestMMOServerConnection()
{
	check(GIsClient);					// ".\Src\HuxleyEngine.cpp" line 3182
	if (GIsUCCMake || GIsEditor)
	{
		return TRUE;
	}
	if (appStricmp(*FURL::DefaultMap, TEXT("UI-ChrSelect")) != 0)	// stru_123DA1A0 = FURL::DefaultMap
	{
		return TRUE;
	}
	return HuxleyTestMMOConnection();
}

// 0x1119A980  slot 69 +276 = UEngine::Tick
void UHuxleyGameEngine::Tick(FLOAT DeltaSeconds)
{
	// pump the account link (select with a zero wait)
	if (GIsClient && g_lpClientTcpLink)
	{
		g_lpClientTcpLink->Tick(0);
	}

	// the asynchronous "?seamless" pending world: tick its net driver, destroy it once it reports finished
	if (GAsyncNetPendingWorld)
	{
		if (!HX_PENDING_FINISHED(GAsyncNetPendingWorld))
		{
			UNetDriver* Driver = HX_PENDING_NETDRIVER(GAsyncNetPendingWorld);
			if (Driver)
			{
				Driver->TickDispatch(DeltaSeconds);		// vtable +308
				Driver->TickFlush();					// vtable +304
			}
		}
		if (HX_PENDING_FINISHED(GAsyncNetPendingWorld))	// re-read after the ticks
		{
			HxDeletePendingWorld(GAsyncNetPendingWorld);
			GAsyncNetPendingWorld = NULL;
		}
	}

	// frame-rate watchdog: only when enabled, and only for standalone / listen-server worlds
	if (GCriticalTimeCheck
		&& (GWorld->GetWorldInfo()->NetMode == NM_ListenServer || GWorld->GetWorldInfo()->NetMode == NM_Standalone))
	{
		const FLOAT AverageSeconds = (FLOAT)GFPSCounter.GetAverage();		// 20-frame average (Total / 20.0)
		const FLOAT CurrentMS = (FLOAT)(AverageSeconds * 1000.0);
		const FLOAT CurrentFPS = (FLOAT)(1000.0 / CurrentMS);

		AWorldInfo* WorldInfo = GWorld->GetWorldInfo();
		INT GameSeconds;
		if (WorldInfo->Game->TimeLimit != 0)
		{
			GameSeconds = WorldInfo->GRI->RemainingTime;
		}
		else
		{
			GameSeconds = WorldInfo->GRI->ElapsedTime;
		}
		const INT Minutes = GameSeconds / 60;
		const INT Seconds = GameSeconds % 60;

		// 757 is a name index (EName) of the 3240 name table; its entry is the "suppressed" log category test
		if (GCriticalTimeRatio * GCriticalLastFPS > CurrentFPS && !FName::SafeSuppressed((EName)757))
		{
			GLog->Logf((EName)757, TEXT("!!!! CriticalTime %i:%i, Frame Decreased %2.2f, LastFPS %2.2f(LastMS %2.2f), CurrentFPS %2.2f(CurrentMS %2.2f), Current Ratio %2.2f"),
				Minutes, Seconds, GCriticalLastFPS - CurrentFPS, GCriticalLastFPS, GCriticalLastMS, CurrentFPS, CurrentMS, GCriticalTimeRatio);
		}
		GCriticalLastFPS = (FLOAT)(1000.0 / CurrentMS);
		GCriticalLastMS = CurrentMS;
	}

	UGameEngine::Tick(DeltaSeconds);			// 0x10ACB7E0
}

#endif

// 0x1119C9A0  slot 107 +428  Pushes the user's graphics choices (UHuxleySystemSettingsUser, SystemSettings) into the
// engine: edits the user object's flags, builds a copy of the engine's system-settings block from them and applies it.
void UHuxleyGameEngine::ApplySystemSettings()
{
	UHuxleySystemSettingsUser* User = SystemSettings;		// this+0x514
	FHuxleySystemSettingsRaw NewSettings;
	appMemcpy(&NewSettings, HX_SYSTEM_SETTINGS_DATA(), sizeof(NewSettings));		// 388 bytes
	INT* Raw = NewSettings.Dword;
	FLOAT* RawFloat = (FLOAT*)NewSettings.Dword;

	// bFreeToChange: no world, no world info, a client, a standalone game, or a listen server without clients.
	// Dedicated servers and listen servers that have clients keep the engine's block untouched.
	UBOOL bFreeToChange;
	AWorldInfo* WorldInfo = GWorld ? GWorld->GetWorldInfo() : NULL;
	if (WorldInfo != NULL
		&& WorldInfo->NetMode != NM_Client
		&& WorldInfo->NetMode != NM_Standalone
		&& (WorldInfo->NetMode != NM_ListenServer || GWorld->NetDriver->ClientConnections.Num() != 0))		// UNetDriver+0x50
	{
		bFreeToChange = FALSE;
	}
	else
	{
		bFreeToChange = TRUE;
		Raw[SSR_FromHDRRendering] = User->HDRRendering;
		if (GIsGame && !GIsEditor)
		{
			INT Platform = 0;
			if (User->ShaderModel2)
			{
				Platform = 3;						// SP_PCD3D_SM2
				User->EnableAO = FALSE;
			}
			SetShaderPlatformOverride3240(Platform, TRUE);	// 0x10AAD000
		}
	}

	// "1280x720" -> X and Y
	FString ResolutionX, ResolutionY;
	User->CurrentResolution.Split(TEXT("x"), &ResolutionX, &ResolutionY);
	if (bFreeToChange)
	{
		if (ResolutionX.Len() > 0 && ResolutionY.Len() > 0)
		{
			Raw[SSR_ResolutionX] = appAtoi(*ResolutionX);
			Raw[SSR_ResolutionY] = appAtoi(*ResolutionY);
			Raw[SSR_FromFullScreen] = User->FullScreen;
		}
		Raw[SSR_FromVSync] = User->VSync;
	}

	// without HDR the post effects are off; bloom and depth of field imply each other and colour balance
	if (!User->HDRRendering)
	{
		User->EnableDynamicShadow = FALSE;
		User->EnableBloom = FALSE;
		User->EnableSunScattering = FALSE;
		User->EnableAO = FALSE;
		User->EnableDoF = FALSE;
		User->EnableFog = FALSE;
	}
	// LUNARITE: Bloom and Depth of Field set on their own - the OR below made either box turn the other back on; skipped unless the
	// player has Binaries\d3dx9_31_bloomdof.off. (live patch: d3dx9 proxy SplitBloomAndDepthOfField, jz -> jmp at RVA 0x89CB9E,
	// retail site 0x1119CB9E)
	static INT bLunariteSplitBloomDoF = -1;
	if (bLunariteSplitBloomDoF < 0)
	{
		bLunariteSplitBloomDoF = Port3240_IsLunariteFeatureOn(TEXT("d3dx9_31_bloomdof.off")) ? 1 : 0;
	}
	if (!bLunariteSplitBloomDoF && (User->EnableBloom || User->EnableDoF))
	{
		User->EnableBloom = TRUE;
		User->EnableDoF = TRUE;
		User->EnableColorBalance = TRUE;
	}

	// screen percentage is clamped to 50..100 by re-setting the current value
	User->RenderScreenPercentage.MinValue = 50.0f;
	User->RenderScreenPercentage.MaxValue = 100.0f;
	User->RenderScreenPercentage.SetCurrentValue(User->RenderScreenPercentage.GetCurrentValue(), TRUE);	// 0x10C32A50, 0x10C361C0
	RawFloat[SSR_ScreenPercentage] = User->RenderScreenPercentage.GetCurrentValue();

	Raw[6] = User->EnableDynamicShadow;			// SSR_FromEnableDynamicShadow

	// texture quality: clamp to the preset table; a change copies that preset's LOD settings
	INT PresetIndex = NumTextureQualityPreset - 1;
	INT Wanted = (INT)User->TextureQuality.GetCurrentValue();
	if (Wanted >= 0)
	{
		if (Wanted < PresetIndex)
		{
			PresetIndex = Wanted;
		}
	}
	else
	{
		PresetIndex = 0;
	}
	if (TextureQuality != PresetIndex && bFreeToChange)
	{
		TextureQuality = PresetIndex;
		appMemcpy(&Raw[SSR_TextureLODSettings], (BYTE*)GHuxleyTexturePresetArray.GetData() + 216 * PresetIndex, 216);
	}

	Raw[SSR_AnisoLevel] = (INT)User->AnisoFilterLevel.GetCurrentValue();
	if (GIsDumpingMovie)	// PORT3240: retail 0x1119CC60 reads GIsDumpingMovie (0x123A2C08)
	{
		HxEngineSetLightQuality(this, 3);
	}
	else
	{
		HxEngineSetLightQuality(this, (INT)User->LightQuality.GetCurrentValue());
	}
	Raw[SSR_FromEnableDecals] = User->EnableDecals;
	if (bFreeToChange && GWorld == NULL)
	{
		Raw[SSR_FromEnableDirLightMap] = User->EnableDirectionalLightMap;
	}

	Raw[SSR_DetailMode] = (INT)User->DetailMode.GetCurrentValue();
	Raw[SSR_DetailInverse] = (INT)User->DetailMode.MaxValue - (INT)User->DetailMode.GetCurrentValue();
	const INT DetailLevel = (INT)User->DetailMode.GetCurrentValue();
	RawFloat[SSR_DetailFactor] = (DetailLevel == 0) ? 0.0f : ((DetailLevel == 1) ? 0.5f : 1.0f);

	// fog is a viewport show flag; the exe rewrites the two halves of the QWORD (a no-op on the low half)
	if (GameViewport)
	{
		GameViewport->ShowFlags &= ~SHOW_Fog;
		if (User->EnableFog)
		{
			GameViewport->ShowFlags |= SHOW_Fog;
		}
	}

	Raw[SSR_FromEnableBloom] = User->EnableBloom;
	Raw[SSR_FromEnableDoF] = User->EnableDoF;
	if (GIsEditor)
	{
		Raw[SSR_FromEnableSunScattering] = 1;
		Raw[SSR_FromEnableAO] = 1;
	}
	else
	{
		Raw[SSR_FromEnableSunScattering] = User->EnableSunScattering;
		Raw[SSR_FromEnableAO] = User->EnableAO;
	}

#if RECOMP_ENGINE_3240
	GSystemSettings.ApplyNewSettings((const FSystemSettingsData&)NewSettings, FALSE);	// 0x10AE5D20 on 0x123DA2B0 (not in the 2007 FSystemSettings; the 388-byte block is the 3240 FSystemSettingsData)
#endif

	// read back what the platform actually supports
	User->HDRRendering = (GHuxleyHDRSupported & 1) != 0;
	User->ShaderModel2 = (GHuxleyShaderPlatform == 3);
	if (GHuxleyShaderPlatform == 3)
	{
		User->EnableSunScattering = FALSE;
	}
}

// 0x1119CE60  thiscall on GEngine. Called by OnBattle: drops any pending travel, stores the 16-byte join key, marks the
// battle state and runs "START <ip>:<port>" through the console.
void UHuxleyGameEngine::ConnectToBattleServer(DWORD ServerIP, INT nPort, const INT* Key16)
{
	CancelPending();							// vtable +416 (slot 104)
	GWorld->GetWorldInfo();						// result unused
	sub_10B74E40();
	if (Key16 != g_nSimulJoinKey)
	{
		g_nSimulJoinKey[0] = Key16[0];
		g_nSimulJoinKey[1] = Key16[1];
		g_nSimulJoinKey[2] = Key16[2];
		g_nSimulJoinKey[3] = Key16[3];
	}

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);							// ".\Src\HuxleyEngine.cpp" line 3890
	pSubsystem->SetMMOState(MMO_STATE_BATTLE);
	FString Command = FString::Printf(TEXT("START %s"), *HuxleyIpToString(ServerIP, nPort));
	Exec(*Command, *GLog);						// FExec at this+0x44, slot 0
}

// 0x1119CFD0  thiscall on GEngine. Used by OnQuestCreate and for simul hosting: "START <host>?RemoteMasterServer?seamless?MinPlayers=<n>".
void UHuxleyGameEngine::ConnectToQuestServer(BYTE MMOState, const ANSICHAR* szHostAddr, const INT* Key16, INT nMinPlayers)
{
	CancelPending();
	GWorld->GetWorldInfo();
	sub_10B74E40();
	if (Key16 != g_nSimulJoinKey)
	{
		g_nSimulJoinKey[0] = Key16[0];
		g_nSimulJoinKey[1] = Key16[1];
		g_nSimulJoinKey[2] = Key16[2];
		g_nSimulJoinKey[3] = Key16[3];
	}

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);							// ".\Src\HuxleyEngine.cpp" line 3905
	pSubsystem->SetMMOState(MMOState);
	FString Command = FString::Printf(TEXT("START %s?RemoteMasterServer?seamless?MinPlayers=%d"), ANSI_TO_TCHAR(szHostAddr), nMinPlayers);
	Exec(*Command, *GLog);
}

// 0x1119D180  thiscall on GEngine. Used by OnQuestJoin: "START <ip>?seamless" (the address is printed without a port).
void UHuxleyGameEngine::ConnectToServer(BYTE MMOState, DWORD ServerIP, const INT* Key16)
{
	CancelPending();
	GWorld->GetWorldInfo();
	sub_10B74E40();
	if (Key16 != g_nSimulJoinKey)
	{
		g_nSimulJoinKey[0] = Key16[0];
		g_nSimulJoinKey[1] = Key16[1];
		g_nSimulJoinKey[2] = Key16[2];
		g_nSimulJoinKey[3] = Key16[3];
	}

	UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
	check(pSubsystem);							// ".\Src\HuxleyEngine.cpp" line 3919
	pSubsystem->SetMMOState(MMOState);
	FString Command = FString::Printf(TEXT("START %s?seamless"), *HuxleyIpToString(ServerIP, 0));
	Exec(*Command, *GLog);
}

// The free forwarders ClientTcpLink calls (the first argument is GEngine at every call site).
void HuxleyEngine_ConnectToServer(UEngine* Engine, BYTE MMOState, DWORD ServerIP, const INT* Key16)		// 0x1119D180
{
	((UHuxleyGameEngine*)Engine)->ConnectToServer(MMOState, ServerIP, Key16);
}
void HuxleyEngine_ConnectToBattleServer(UEngine* Engine, DWORD ServerIP, INT nPort, const INT* Key16)		// 0x1119CE60
{
	((UHuxleyGameEngine*)Engine)->ConnectToBattleServer(ServerIP, nPort, Key16);
}
void HuxleyEngine_ConnectToQuestServer(UEngine* Engine, BYTE MMOState, const ANSICHAR* szHostAddr, const INT* Key16, INT nMinPlayers)	// 0x1119CFD0
{
	((UHuxleyGameEngine*)Engine)->ConnectToQuestServer(MMOState, szHostAddr, Key16, nMinPlayers);
}

/*-----------------------------------------------------------------------------
	FHuxleySpriteSceneProxy / UHuxleySpriteComponent
-----------------------------------------------------------------------------*/

// 0x1119AB90  constructor. Same as the retail FSpriteSceneProxy, except that the size comes from the component's
// virtual GetSpriteSize() (sub-rectangle aware), the second axis may use DefaultScale instead of the component scale,
// and the level / property colouring is absent (LevelColor and PropertyColor stay white).
FHuxleySpriteSceneProxy::FHuxleySpriteSceneProxy(const UHuxleySpriteComponent* InComponent)
	: FPrimitiveSceneProxy(InComponent)		// 0x10C766E0
	, ScreenSize(InComponent->ScreenSize)
	, Color(255, 255, 255)
	, LevelColor(255, 255, 255)
	, PropertyColor(255, 255, 255)
	, bIsScreenSizeScaled(InComponent->bIsScreenSizeScaled)
	, Coordinates(InComponent->Coordinates)
	, bTranslucent(InComponent->bTranslucent ? 1 : 0)
{
	FLOAT Scale = InComponent->Scale;
	if (InComponent->GetOwner())
	{
		Scale = InComponent->GetOwner()->DrawScale * Scale;
	}

	if (InComponent->Sprite)
	{
		Texture = InComponent->Sprite->Resource;
		FVector2D SpriteSize = ((UHuxleySpriteComponent*)InComponent)->GetSpriteSize();		// vtable +512
		if (InComponent->bXAxisOnlyScale)
		{
			SizeX = SpriteSize.X * Scale;
			SizeY = InComponent->DefaultScale * SpriteSize.Y;
		}
		else
		{
			SizeX = SpriteSize.X * Scale;
			SizeY = Scale * SpriteSize.Y;
		}
	}
	else
	{
		Texture = NULL;
		SizeX = 0.0f;
		SizeY = 0.0f;
	}

	AActor* Owner = InComponent->GetOwner();
	if (Owner)
	{
		ALight* Light = Cast<ALight>(Owner);				// 0x10B810D0
		if (Light && Light->LightComponent)
		{
			Color = Light->LightComponent->LightColor.ReinterpretAsLinear();		// 0x10B36660 + FColor(FLinearColor) 0x10A1EA30
			Color.A = 255;
		}
		if (Owner->IsSelected())							// vtable +204
		{
			Color = FColor(128, 230, 128);
		}
		if (Owner->bLockLocation)							// byte +0x84 bit 5
		{
			Color = FColor(255, 0, 0);
		}
	}
}

// 0x1119ADF0  slot 17 +68. The exe returns the constant 1018 (the enumerator STAT_GameToRendererMallocOther in this build).
EMemoryStats FHuxleySpriteSceneProxy::GetMemoryStatType() const
{
	return STAT_GameToRendererMallocOther;
}

// 0x1119AE10  slot 16 +64
void FHuxleySpriteSceneProxy::OnTransformChanged()
{
	Origin = LocalToWorld.GetOrigin();
}

// 0x1119AE60  slot 12 +48. When a view actor exists, offsets the sprite by the proxy's view-space translation rotated to
// world space (inverse of the view matrix), and stores the result in the scene info.
void FHuxleySpriteSceneProxy::PreRenderView(const FSceneView* View, INT FrameNumber)
{
	if (View->ViewActor)
	{
		FMatrix InverseView = View->ViewMatrix.Inverse();		// D3DXMatrixInverse (0x10957040) on View+0x40
		FVector Translation = ViewSpaceTranslation;		// FPrimitiveSceneProxy +0x70
		FVector Rotated = InverseView.TransformNormal(Translation);
		PrimitiveSceneInfoViewPosRaw() = Origin + Rotated;
	}
}

#if RECOMP_PENDING_DECLS
// 0x1119AFB0  slot 114 +456 (UPrimitiveComponent::CreateSceneProxy)
FPrimitiveSceneProxy* UHuxleySpriteComponent::CreateSceneProxy()
{
	return new FHuxleySpriteSceneProxy(this);
}
#endif

/*-----------------------------------------------------------------------------
	Console flags
-----------------------------------------------------------------------------*/

// 0x1119B970  cdecl, the argument is passed by pointer. FGET: is the (upper-cased) flag name in the flag table?
// (0x1119B030 is TMap<FString,INT>::HasKey, generated.)
UBOOL HuxleyFlagIsSet(const FString& Name)
{
	return GHuxleyFlags.HasKey(Name.ToUpper());		// 0x1094BF00
}

/*-----------------------------------------------------------------------------
	Old stat display: property watches
-----------------------------------------------------------------------------*/

// 0x1119B9B0  Draws the group name and then every stat below it, indented by 4. Returns the height used.
INT FHuxleyStatGroup::Render(FCanvas* Canvas, INT X, INT Y)
{
	FString Heading = FString::Printf(TEXT("%s"), Name);
	DrawString(Canvas, (FLOAT)X, (FLOAT)Y, *Heading, GEngine->SmallFont, FLinearColor::White);	// 0x10CB8DA0, colour global 0x1235E670

	INT Height = 12;
	for (FStatBaseOld* Stat = FirstStat; Stat; Stat = Stat->Next)
	{
		Height += Stat->Render(Canvas, X + 4, Y + Height);
	}
	return Height;
}

// 0x1119BAA0  slot 2 +8 of FPropertyStat: the property's current value as text.
FString FPropertyStat::GetValueString()
{
	FString Value;
	Property->ExportText(0, Value, (BYTE*)Object, (BYTE*)Object, Object, 1);		// 0x10A07BC0; port flags 1
	return Value;
}

// 0x1119BB00  slot 1 +4 of FPropertyStat: "<Object.Property>: " in green, the value in light green after it. Always
// returns 12.
INT FPropertyStat::Render(FCanvas* Canvas, INT X, INT Y)
{
	FString Label = FString::Printf(TEXT("%s: "), Name);
	INT NextX = X + DrawString(Canvas, (FLOAT)X, (FLOAT)Y, *Label, GEngine->SmallFont, FLinearColor(0.0f, 1.0f, 0.0f, 1.0f));

	FString Value = GetValueString();															// vtable +8
	DrawString(Canvas, (FLOAT)NextX, (FLOAT)Y, *Value, GEngine->SmallFont, FLinearColor(0.2f, 1.0f, 0.0f, 1.0f));
	return 12;
}

// 0x1119BC70  Adds a watch for Object.Property at the head of the list. (The exe writes through a null pointer if the
// 528-byte allocation fails; operator new does not return NULL here.)
void FHuxleyStatGroup::AddPropertyStat(UObject* Object, UProperty* Property)
{
	TCHAR Description[1024];
	appSprintf(Description, TEXT("%s.%s"), *Object->GetName(), *Property->GetName());	// 0x1097F180
	new FPropertyStat(this, Description, Object, Property);
}

// 0x1119BDD0  Removes every watch named Object.Property (the loop keeps going after a hit, and the nodes are freed
// without running their destructors). Returns TRUE if any was removed.
UBOOL FHuxleyStatGroup::RemovePropertyStat(UObject* Object, UProperty* Property)
{
	UBOOL bRemoved = FALSE;
	TCHAR Description[1024];
	appSprintf(Description, TEXT("%s.%s"), *Object->GetName(), *Property->GetName());

	FStatBaseOld* Previous = NULL;
	FStatBaseOld* Stat = FirstStat;
	while (Stat)
	{
		if (appStrcmp(Stat->Name, Description) == 0)
		{
			if (Previous)
			{
				Previous->Next = Stat->Next;
			}
			else
			{
				FirstStat = Stat->Next;
			}
			FStatBaseOld* Dead = Stat;
			Stat = Stat->Next;
			appFree(Dead);							// no destructor call
			bRemoved = TRUE;
		}
		else
		{
			Previous = Stat;
			Stat = Stat->Next;
		}
	}
	return bRemoved;
}

/*-----------------------------------------------------------------------------
	Huxley material expressions (screen-space nodes)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// ---- UMaterialExpressionScreenColor ----

// 0x1119C140  slot 70 +280. Samples the previous frame's lighting. Quirk reproduced: the Coordinates input is compiled twice.
INT UMaterialExpressionScreenColor::Compile(FMaterialCompiler* Compiler)
{
	if (Coordinates.Compile(Compiler) == INDEX_NONE)
	{
		return HX_MC_ADD_CODE_CHUNK(Compiler, (INT)MCT_Float3, 0, TEXT("PreviousLighting(Parameters.ScreenPosition)"));
	}
	INT CoordinatesIndex = Coordinates.Compile(Compiler);
	FString CoordinatesCode = HxMC_GetParameterCode(Compiler, CoordinatesIndex, (INT)MCT_Float4);
	return HX_MC_ADD_CODE_CHUNK(Compiler, (INT)MCT_Float3, 0, TEXT("PreviousLighting(%s)"), *CoordinatesCode);
}

// 0x1119C210  slot 71 +284: RGB, R, G, B
void UMaterialExpressionScreenColor::GetOutputs(TArray<FExpressionOutput>& Outputs) const
{
	new(Outputs) FExpressionOutput(1, 1, 1, 1, 0);
	new(Outputs) FExpressionOutput(1, 1, 0, 0, 0);
	new(Outputs) FExpressionOutput(1, 0, 1, 0, 0);
	new(Outputs) FExpressionOutput(1, 0, 0, 1, 0);
}

// 0x1119C340  slot 76 +304
FString UMaterialExpressionScreenColor::GetCaption() const
{
	return FString(TEXT("Screen Color"));
}

// ---- UMaterialExpressionScreenBlur ----

// 0x1119C370  slot 70 +280
INT UMaterialExpressionScreenBlur::Compile(FMaterialCompiler* Compiler)
{
	INT BlurinessIndex = Bluriness.Compile(Compiler);			// this+0x60
	INT CoordinatesIndex = Coordinates.Compile(Compiler);		// this+0x7C
	FString BlurinessCode;
	FString CoordinatesCode;
	if (BlurinessIndex == INDEX_NONE)
	{
		BlurinessCode = TEXT("1.0");
	}
	else
	{
		BlurinessCode = HxMC_GetParameterCode(Compiler, BlurinessIndex, (INT)MCT_Float);		// 15
	}
	if (CoordinatesIndex == INDEX_NONE)
	{
		CoordinatesCode = TEXT("screenAlignedScaledPosition(Parameters.ScreenPosition).xy");
	}
	else
	{
		CoordinatesCode = HxMC_GetParameterCode(Compiler, CoordinatesIndex, (INT)MCT_Float2);
	}
	INT Depth = HxMC_GetDepth(Compiler, BlurinessIndex, CoordinatesIndex, INDEX_NONE) + 1;
	// note the argument order: coordinates first, then bluriness
	return HX_MC_ADD_CODE_CHUNK(Compiler, (INT)MCT_Float3, Depth, TEXT("screenBlur(%s,%s)"), *CoordinatesCode, *BlurinessCode);
}

// 0x1119C510  slot 71 +284
void UMaterialExpressionScreenBlur::GetOutputs(TArray<FExpressionOutput>& Outputs) const
{
	new(Outputs) FExpressionOutput(1, 1, 1, 1, 0);
	new(Outputs) FExpressionOutput(1, 1, 0, 0, 0);
	new(Outputs) FExpressionOutput(1, 0, 1, 0, 0);
	new(Outputs) FExpressionOutput(1, 0, 0, 1, 0);
}

// 0x1119C4E0  slot 76 +304
FString UMaterialExpressionScreenBlur::GetCaption() const
{
	return FString(TEXT("Screen Blur"));
}

// ---- UMaterialExpressionScreenMeshDepth ----

// 0x1119C640  slot 70 +280. Depth difference between the scene and the mesh, scaled by 1/MaxDepth (optionally saturated).
INT UMaterialExpressionScreenMeshDepth::Compile(FMaterialCompiler* Compiler)
{
	INT CoordinatesIndex = Coordinates.Compile(Compiler);		// this+0x68
	INT MeshDepthIndex = MeshDepth.Compile(Compiler);			// this+0x84
	FString CoordinatesCode;
	FString MeshDepthCode;
	if (CoordinatesIndex == INDEX_NONE)
	{
		CoordinatesCode = TEXT("float2(ScreenAlignedPosition(Parameters.ScreenPosition).xy)");
	}
	else
	{
		CoordinatesCode = HxMC_GetParameterCode(Compiler, CoordinatesIndex, (INT)MCT_Float2);
	}
	if (MeshDepthIndex == INDEX_NONE)
	{
		MeshDepthCode = FString::Printf(TEXT("%f"), MaxDepth);
	}
	else
	{
		MeshDepthCode = HxMC_GetParameterCode(Compiler, MeshDepthIndex, (INT)MCT_Float);
	}
	FString Code = FString::Printf(TEXT("(min(CalcSceneDepth(%s)-Parameters.ScreenPosition.w, %s)*%f)"), *CoordinatesCode, *MeshDepthCode, 1.0f / MaxDepth);
	if (ClampValue)
	{
		Code = FString::Printf(TEXT("saturate(%s)"), *Code);
	}
	// the finished text is passed as the format string itself (no further arguments)
	return HX_MC_ADD_CODE_CHUNK(Compiler, (INT)MCT_Float, 0, *Code);
}

// 0x1119C830  slot 76 +304
FString UMaterialExpressionScreenMeshDepth::GetCaption() const
{
	return FString(TEXT("Screen-Mesh Depth"));
}

// ---- UMaterialExpressionLevel / UMaterialExpressionStep (captions only in this slice) ----

// 0x1119C860  slot 76 +304
FString UMaterialExpressionLevel::GetCaption() const
{
	return FString(TEXT("Level"));
}

// 0x1119C890  slot 76 +304
FString UMaterialExpressionStep::GetCaption() const
{
	return FString(TEXT("Step"));
}
#endif

// Layout checks against the retail exe (IDA HuxleyMMOGame_2010-06-21).
// FPrimitiveSceneProxy is the retail 3240 layout (ViewSpaceTranslation at +0x70, 144 bytes; engine Port3240_CheckLayout), so every
// proxy member below sits at the exe's own offset.
template<int Ours, int Exe> struct HxEngine01LayoutIs { static_assert(Ours == Exe, "layout differs from the exe"); };
template struct HxEngine01LayoutIs<sizeof(FHuxleySpriteSceneProxy), 208>;  // exe: operator new(208) at 0x1119AFB0
template struct HxEngine01LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, Origin), 0x90>;  // ctor 0x1119AB90 / 0x1119AFB0
template struct HxEngine01LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, SizeX), 0x9C>;
template struct HxEngine01LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, ScreenSize), 0xA4>;
template struct HxEngine01LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, Texture), 0xA8>;
template struct HxEngine01LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, Color), 0xAC>;
template struct HxEngine01LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, Coordinates), 0xBC>;
template struct HxEngine01LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, bTranslucent), 0xCC>;
template struct HxEngine01LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, PropertyColor), 0xB4>;
template struct HxEngine01LayoutIs<STRUCT_OFFSET(FStatBaseOld, Next), 0x204>;  // exe: FPropertyStat creation 0x1119BC70 (+516)
template struct HxEngine01LayoutIs<sizeof(FStatBaseOld), 0x208>;
template struct HxEngine01LayoutIs<STRUCT_OFFSET(FPropertyStat, Object), 0x208>;  // 0x1119BC70 (+520)
template struct HxEngine01LayoutIs<STRUCT_OFFSET(FPropertyStat, Property), 0x20C>;  // 0x1119BC70 (+524)
template struct HxEngine01LayoutIs<sizeof(FPropertyStat), 0x210>;  // 0x1119BC70: operator new(528)
template struct HxEngine01LayoutIs<STRUCT_OFFSET(FHuxleyStatGroup, FirstStat), 0x200>;  // 0x1119BC70: list head at this+0x200
template struct HxEngine01LayoutIs<sizeof(FHuxleyStatGroup), 0x204>;
