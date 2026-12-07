// HuxleyGap_18.cpp - unattributed functions idx 1493-1567 of decomp/huxleygap.tags.tsv (0x112357A0 .. 0x11238A10).
// About half of the slice is compiler-generated IMPLEMENT_CLASS pieces (listed in HuxleyGap_18.NOTES.md, not written). The real code is
// the AHuxleyPlayerController virtuals that sit at the end of huxleyplayercontroller.cpp (log file, gamma/resolution/system settings,
// shake overrides, acute hearing), the UHuxleyPlayerInput / UHuxleyMMOPlayerInput input hooks, the CTF flag / base HUD code
// (huxleyctfgame.cpp), and four small AHuxleyMMOCharacter-family overrides.
// Definitions that need a declaration the generated headers do not have yet sit inside #if RECOMP_PENDING_DECLS
// (the lines are in HuxleyGap_18.decls).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

// The reference headers define GIsUCC as 0 for game builds; the exe reads a real global.
#ifdef GIsUCC
#undef GIsUCC
#endif
extern UBOOL GIsUCC;											// exe global (Hex-Rays name GIsUCC)

extern INT		g_nNationCode;									// 0x1235CF18, defined in ClientTcpLink_11 (256 = the alpha service, 512 = US)

// ---------------------------------------------------------------------------------------------------------------
// Unnamed exe routines this slice calls. Names are ours, conventions are from the call sites.
// ---------------------------------------------------------------------------------------------------------------
// Engine routines this slice used to call through stand-ins now map to the engine API:
//   0x10C4BA40 = USoundCue::IsAudible, 0x10C47EC0 = UPlayerInput::InputKey, 0x10CB9250 = UCanvas::DrawTile,
//   0x10C8D150 = USkeletalMeshComponent::ResetClothVertsToRefPose, 0x10C6D240 = UPrimitiveComponent AlphaOverride setter (see below).
//   0x10B36CE0 (a delegate-style helper on an AActor member at +0x94, "was the actor rendered") has no counterpart in the 490 engine:
//   AHuxleyCTFBase/Flag::NativePostRenderFor uses the recent-render test below.
static FORCEINLINE UBOOL HxActorWasRecentlyRendered(AActor* Actor)
{
	return Actor->WorldInfo->TimeSeconds - Actor->LastRenderTime < 1.0f;
}
// 0x10C6D240 = UPrimitiveComponent::AlphaOverride (+0x10C) setter + deferred reattach (same routine HuxleyGap_19 / HuxleyGame_12 call
// under this name; resolved by whoever owns the 3240 UPrimitiveComponent code).
extern void __fastcall HxPrimitiveComponent_SetFloat10C(UPrimitiveComponent* This, void* Edx, FLOAT Value);
static FORCEINLINE void HxSetSkelMeshClothBlend(USkeletalMeshComponent* Mesh, FLOAT Value)
{
	HxPrimitiveComponent_SetFloat10C(Mesh, NULL, Value);
}
// Client virtual at +0x12C (slot 75) and the object it returns; slot +0x124 (73) of that object takes (FString by value, bool).
// Both unnamed; used by RetrieveSystemSettingFromProfile. 64BIT: vtable offsets scale with pointer size.
typedef void*	(__thiscall *HxClientSlot75Raw)(void* This);						// GEngine->Client vtable +0x12C
typedef void	(__thiscall *HxClientObjSlot73Raw)(void* This, FString Mode, UBOOL bFlag);	// returned object vtable +0x124
// UHuxleyProfileSettings (a USettings subclass) vtable calls made by RetrieveSystemSettingFromProfile. Names are guesses
// (3240's USettings::GetIntProperty / GetFloatProperty / GetStringSettingValue style accessors; the exe has them at +0x13C/+0x138/+0x120).
typedef UBOOL	(__thiscall *HxSettingsGetIntRaw)(void* This, INT Id, INT* OutValue);		// +0x13C (slot 79)
typedef UBOOL	(__thiscall *HxSettingsGetFloatRaw)(void* This, INT Id, FLOAT* OutValue);	// +0x138 (slot 78) (called with an INT-sized slot)
typedef UBOOL	(__thiscall *HxSettingsGetStringRaw)(void* This, INT Id, FString* OutValue);	// +0x120 (slot 72)

#define HX_VCALL(Type, Obj, ByteOffset)		((Type)(*(void***)(Obj))[(ByteOffset) / 4])

/*-----------------------------------------------------------------------------
	AHuxleyPlayerController (huxleyplayercontroller.cpp)
-----------------------------------------------------------------------------*/

// 0x11235DE0  slot 272 (+1088)  Native SetGamma. Stores the value at Client +0x4C (the client's display gamma).
void AHuxleyPlayerController::SetGamma(FLOAT GammaValue)
{
	if (GEngine->Client)		// UEngine +0x29C
	{
		GEngine->Client->DisplayGamma = GammaValue;	// exe UClient +0x4C
	}
}

// 0x11235E10  slot 262 (+1048)  Native IsServiceAlpha. g_nNationCode is 256 for the alpha service.
UBOOL AHuxleyPlayerController::IsServiceAlpha()
{
	return g_nNationCode == 256;
}

// 0x11235E20  slot 261 (+1044)  Native IsLogFileOpen.
UBOOL AHuxleyPlayerController::IsLogFileOpen()
{
	return ArchivePtr != NULL;		// +0x554
}

// 0x11235E30  slot 259 (+1036)  Native CloseLogFile. The file writer's vtable +84 is Close, slot 0 is the scalar deleting destructor.
void AHuxleyPlayerController::CloseLogFile()
{
	FArchive* Archive = (FArchive*)ArchivePtr;
	if (Archive)
	{
		Archive->Close();
		if (ArchivePtr)							// exe re-reads the member after Close (Close cannot clear it; kept as is)
		{
			delete (FArchive*)ArchivePtr;
		}
	}
	ArchivePtr = NULL;
}

// 0x112367B0  slot 260 (+1040)  Native GetFPS. 0x1239945C is GFPSCounter.Total, the sum of the last 20 frame times in seconds.
// The expression is evaluated in double precision with a FLOAT intermediate, as in the exe.
FLOAT AHuxleyPlayerController::GetFPS()
{
	FLOAT AverageFrameTime = (FLOAT)GFPSCounter.GetAverage();		// PORT3240: retail 0x112367B1 reads GFPSCounter.Total / 20.0
	return (FLOAT)(1000.0 / (AverageFrameTime * 1000.0));
}

// 0x112369C0  slot 257 (+1028)  Native OpenLogFile. Opens (appending) Stats\<InFilename>-<yy..>.stats under the game dir once;
// returns TRUE at once when a log file is already open. NOTE: the exe prints the full YEAR with %02i first (so the file name is
// <name>-<year><month><day>.<hour><min><sec>.stats with no separators).
UBOOL AHuxleyPlayerController::OpenLogFile(const FString& InFilename)
{
	if (ArchivePtr)
	{
		return TRUE;
	}

	FString StatsDir = appGameDir() + TEXT("Stats\\");		// 0x109743E0 appGameDir, 0x1090B4F0 operator+(FString, const TCHAR*)
	FString Extension(TEXT(".stats"));
	FString FullName;

	GFileManager->MakeDirectory(*StatsDir, TRUE);			// vtable +48, Tree = 1

	INT Year, Month, DayOfWeek, Day, Hour, Min, Sec, MSec;
	appSystemTime(Year, Month, DayOfWeek, Day, Hour, Min, Sec, MSec);	// 0x1097AA60
	FullName = FString::Printf(TEXT("%s%s-%02i%02i%02i.%02i%02i%02i%s"), *StatsDir, *InFilename, Year, Month, Day, Hour, Min, Sec, *Extension);

	debugf(TEXT("Creating file: %s"), *FullName);			// GLog->Logf (0x1096BA00)
	ArchivePtr = GFileManager->CreateFileWriter(*FullName, FILEWRITE_Append, GWarn);	// vtable +8, flags 4, error device dword_1239AB70
	return ArchivePtr != NULL;
}

// 0x11236C00  slot 258 (+1032)  Native Logf. Writes "[LogTime hh:mm:ss] <text>" as 8-bit text (characters >= 256 become 127, at most 1021
// characters) plus CR LF to the open log file and flushes (vtable +80). Does nothing when no file is open.
void AHuxleyPlayerController::Logf(const FString& LogString)
{
	if (ArchivePtr)
	{
		INT Year, Month, DayOfWeek, Day, Hour, Min, Sec, MSec;
		appSystemTime(Year, Month, DayOfWeek, Day, Hour, Min, Sec, MSec);	// 0x1097AA60

		FString Line = FString::Printf(TEXT("[LogTime %02i:%02i:%02i] %s"), Hour, Min, Sec, *LogString);	// 0x1111D660

		ANSICHAR Buffer[1024];
		INT Count = 0;
		for (;;)
		{
			const INT Length = Line.Len();
			if (Count >= Length || Count >= 1021)
			{
				break;
			}
			TCHAR Character = (*Line)[Count];
			if ((WORD)Character >= 0x100)
			{
				Character = 127;
			}
			Buffer[Count] = (ANSICHAR)Character;
			Count++;
		}
		Buffer[Count++] = 13;
		Buffer[Count++] = 10;
		Buffer[Count] = 0;
		FArchive* Archive = (FArchive*)ArchivePtr;
		Archive->Serialize(Buffer, Count);			// vtable +4; Count includes CR LF but not the terminator
		Archive->Flush();							// vtable +80
	}
}

// 0x112367E0  slot 273 (+1092)  Native SetResolution. Remembers the resolution string in the SystemSettings object and applies it.
// The exe passes the address of the string (header REPLACES the by-value generated declaration).
void AHuxleyPlayerController::SetResolution(const FString& Resolution)
{
	UHuxleyGameEngine* HuxEngine = Cast<UHuxleyGameEngine>(GEngine);		// 0x11160060
	if (HuxEngine)
	{
		HuxEngine->SystemSettings->CurrentResolution = Resolution;			// +0x514 -> +0x5C (0x10918B00 FString::operator=)
		HuxEngine->ApplySystemSettings();									// vtable +428
	}
}

// 0x11236820  slot 274 (+1096)  Native RetrieveSystemSettingFromProfile. Pulls the display gamma (property 501 = percent), a
// hardware/software flag (property 308) and the resolution string (property 502) out of the profile and pushes them into the client /
// engine system settings, then applies them. All profile reads go through the settings object's vtable (names guessed, see typedefs).
// LUNARITE: the profile caves' common part - the Int value (Data.Value1, read whatever the type) of profile setting Id; a profile
// that lacks it (an older UserProfile: DefaultSettings can not grow in place) gets it appended as Owner OPPO_Game, SDT_Int32 =
// Default, exactly as the caves build it (AddZeroed(1), then Owner/PropertyId/Type/Value1). (live patch: tools/patches/
// fov_slider_patch.py PROFILE_CODE and ui_size_slider.py PROFILE_CODE)
static INT HxLunariteProfileInt(UOnlineProfileSettings* Profile, INT Id, INT Default)
{
	for (INT Index = 0; Index < Profile->ProfileSettings.Num(); Index++)
	{
		if (Profile->ProfileSettings(Index).ProfileSetting.PropertyId == Id)
		{
			return Profile->ProfileSettings(Index).ProfileSetting.Data.Value1;
		}
	}
	const INT NewIndex = Profile->ProfileSettings.AddZeroed(1);		// 0x1091A6D0
	FOnlineProfileSetting& Setting = Profile->ProfileSettings(NewIndex);
	Setting.Owner = OPPO_Game;							// 2
	Setting.ProfileSetting.PropertyId = Id;
	Setting.ProfileSetting.Data.Type = SDT_Int32;		// 1
	Setting.ProfileSetting.Data.Value1 = Default;
	return Default;
}

void AHuxleyPlayerController::RetrieveSystemSettingFromProfile(UHuxleyProfileSettings* Settings)
{
	if (Port3240_IsLunarite() && Settings)
	{
		// LUNARITE: UI Size slider (setting 504, 70..150 %, default 100) - copied to the global the uniform UI scale reads; when it
		// changes after the first load (OK in Settings) redo what a window resize does on the remembered scene client: vtable +0x184
		// (UpdateMousePosition, 0x111DF8A0) then +0x1B4 (NativeResetUISceneClientCanvasSize, 0x111DA4C0: callback 41 = viewport
		// resized, every scene is laid out again). (live patch: tools/patches/ui_size_slider.py, cave 0x12688320 entered from the
		// hook at retail 0x11236820)
		extern UHuxleyGameUISceneClient* GHxLunariteSceneClient;		// HuxleyUI_01.cpp (G_SCENE 0x12483FFC)
		const INT NewUISize = HxLunariteProfileInt(Settings, 504, 100);
		const INT OldUISize = GPort3240LunariteUISize;
		GPort3240LunariteUISize = NewUISize;
		if (OldUISize != 0 && OldUISize != NewUISize && GHxLunariteSceneClient != NULL)
		{
			GHxLunariteSceneClient->UpdateMousePosition();
			GHxLunariteSceneClient->NativeResetUISceneClientCanvasSize();
		}
		// LUNARITE: Field of View slider (setting 503, 60..120, default 80) - copied to the global CalcSceneView scales the view by.
		// (live patch: tools/patches/fov_slider_patch.py PROFILE_CODE, cave 0x12688140; the hook at 0x11236820 runs before the body)
		GPort3240LunariteFOV = HxLunariteProfileInt(Settings, 503, 80);
	}
	UHuxleyGameEngine* HuxEngine = Cast<UHuxleyGameEngine>(GEngine);		// 0x11160060

	INT GammaPercent;
	if (HX_VCALL(HxSettingsGetIntRaw, Settings, 0x13C)(Settings, 501, &GammaPercent) && GEngine->Client)
	{
		GEngine->Client->DisplayGamma = (FLOAT)((DOUBLE)GammaPercent / 100.0);	// dbl_11CB4890 = 100.0
	}

	if (HuxEngine)
	{
		if (GEngine->Client && HX_VCALL(HxClientSlot75Raw, GEngine->Client, 0x12C)(GEngine->Client))
		{
			INT HardwareFlag = 0;
			if (HX_VCALL(HxSettingsGetFloatRaw, Settings, 0x138)(Settings, 308, (FLOAT*)&HardwareFlag))
			{
				void* ClientObject = HX_VCALL(HxClientSlot75Raw, GEngine->Client, 0x12C)(GEngine->Client);
				// the exe reads the stored value back from the same stack slot it passed to the getter (INT-sized)
				((UAudioDevice*)ClientObject)->SetOption(SDO_DeviceType, FString(HardwareFlag ? TEXT("Hardware") : TEXT("Software")));	// slot 73 (+0x124) = UALAudioDevice::SetOption(1, value), exe 0x10A354E0
			}
		}

		FString ResolutionString;
		if (HX_VCALL(HxSettingsGetStringRaw, Settings, 0x120)(Settings, 502, &ResolutionString))
		{
			HuxEngine->SystemSettings->CurrentResolution = ResolutionString;
		}
		HuxEngine->ApplySystemSettings();									// vtable +428
	}
}

#if RECOMP_PENDING_DECLS

// 0x11236010  slot 136 (+544)  (AActor::MoveWithInterpMoveTrack override; base 0x10BD0C10, the engine's own matinee mover)
// While the camera-anim player owns this move track, the track is sampled into the controller's ShakeOffset / ShakeRot instead of
// moving the actor, and ShakeOffset is scaled by the anim's blend weight. EXE QUIRK: the result of scaling ShakeRot by the blend weight
// (0x109F2860, FRotator * FLOAT into a temporary) is discarded, so ShakeRot stays unscaled.
UBOOL AHuxleyPlayerController::MoveWithInterpMoveTrack(UInterpTrackMove* MoveTrack, UInterpTrackInstMove* MoveInst, FLOAT CurTime, FLOAT DeltaTime)
{
	if (CameraAnimPlayer && *(UInterpTrackMove**)((BYTE*)CameraAnimPlayer + 0x74) == MoveTrack)	// UCameraAnimInst::MoveTrack +0x74
	{
		// MoveTrack vtable +0x174 (slot 93) = GetLocationAtTime(InstanceOrGroup, Time, OutPos, OutRot)
		// ours has GetLocationAtTime at slot 94 (slot 93 is GetKeyTransformAtTime), so a named call instead of the raw slot
		MoveTrack->GetLocationAtTime(MoveInst, CurTime, ShakeOffset, ShakeRot);	// +0x5D8, +0x5E4

		const FLOAT BlendWeight = *(FLOAT*)((BYTE*)CameraAnimPlayer + 0x6C);							// CurrentBlendWeight
		ShakeOffset.X *= BlendWeight;
		ShakeOffset.Y *= BlendWeight;
		ShakeOffset.Z *= BlendWeight;
		FRotator Discarded = ShakeRot * *(FLOAT*)((BYTE*)CameraAnimPlayer + 0x6C);					// 0x109F2860, result unused
		return TRUE;
	}
	return AActor::MoveWithInterpMoveTrack(MoveTrack, MoveInst, CurTime, DeltaTime);					// 0x10BD0C10
}

// 0x112360D0  slot 254 (+1016)  (APlayerController::ModifyPostProcessSettings override; base 0x10BD7C70 runs first)
// While the camera anim is still playing, adds (CamOverridePostProcess - ACameraActor defaults) * blend weight to every blendable
// post-process float. The settings are treated as an array of FLOATs: indices 1,3,4,5,6,9,10,15,16,18,19,21 and 22..30
// (the DOF/bloom/scene-effect scalars and the three scene colour vectors).
// The defaults are read from ACameraActor's class default object (CamOverridePostProcess at +0x1D0); an ACameraActor class
// pointer is the "Engine" package class the exe fetches through dword_123E00D8.
void AHuxleyPlayerController::ModifyPostProcessSettings(FPostProcessSettings& PPSettings) const
{
	APlayerController::ModifyPostProcessSettings(PPSettings);						// 0x10BD7C70

	UCameraAnimInst* Anim = CameraAnimPlayer;										// +0x5F0
	if (Anim && !(*(DWORD*)((BYTE*)Anim + 0x50) & 2))								// bFinished = bit 1 of the flags dword at +0x50
	{
		ACameraActor* DefaultCamera = ACameraActor::StaticClass()->GetDefaultObject<ACameraActor>();
		if (DefaultCamera)
		{
			const FLOAT* Cam = (const FLOAT*)&CamOverridePostProcess;				// +0x5F4
			const FLOAT* Def = (const FLOAT*)&DefaultCamera->CamOverridePostProcess;	// +0x1D0
			FLOAT* Out = (FLOAT*)&PPSettings;
			const DOUBLE Weight = *(FLOAT*)((BYTE*)Anim + 0x6C);					// CurrentBlendWeight
			static const INT Indices[] = { 1, 3, 4, 5, 6, 9, 10, 15, 16, 18, 19, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30 };
			for (INT i = 0; i < ARRAY_COUNT(Indices); i++)
			{
				const INT Index = Indices[i];
				Out[Index] = (FLOAT)((FLOAT)(Cam[Index] - Def[Index]) * Weight + Out[Index]);
			}
		}
	}
}

// 0x11236380  slot 255 (+1020)  (APlayerController::HearSound; name is a guess from the call to ClientHearSound, base 0x10BB88F0)
// With bAcuteHearing set, the sound is tested for audibility against a point pushed out from the listener
// (ViewTarget's location or this controller's) along the unnormalised direction to the sound, scaled by
// min(distance * 0.25, 2000). If audible, ClientHearSound is fired. EXE QUIRKS: the direction is NOT normalised (so the test point
// can be far beyond 2000 units), the event's SourceActor and bIsOccluded are always passed as 0 (the occlusion result from IsAudible is
// dropped), and the function's return value is whatever the event call leaves behind (modelled as void).
void AHuxleyPlayerController::HearSound(USoundCue* InSoundCue, AActor* SoundPlayer, const FVector& HearLocation, UBOOL bStopWhenOwnerDestroyed)
{
	if (!bAcuteHearing)													// +0x4F4 bit 2
	{
		APlayerController::HearSound(InSoundCue, SoundPlayer, HearLocation, bStopWhenOwnerDestroyed);	// 0x10BB88F0 (3240: four arguments, retn 10h)
		return;
	}

	const AActor* ListenerActor = ViewTarget ? (AActor*)ViewTarget : (AActor*)this;		// +0x300
	FVector ListenerLocation = ListenerActor->Location;								// +0xEC
	INT bIsOccluded = 0;
	FVector Delta = HearLocation - ListenerLocation;

	FLOAT Distance = appSqrt(Delta.X * Delta.X + Delta.Y * Delta.Y + Delta.Z * Delta.Z);
	Distance = (FLOAT)(Distance * 0.25);										// dbl_11CC8A20
	const FLOAT Boost = (2000.0 < Distance) ? 2000.0f : Distance;					// dbl_11CC8840 / dword_11D881EC

	FVector TestLocation(Boost * Delta.X + ListenerLocation.X, Boost * Delta.Y + ListenerLocation.Y, Boost * Delta.Z + ListenerLocation.Z);
	if (InSoundCue->IsAudible(TestLocation, ListenerLocation, SoundPlayer, bIsOccluded, TRUE))	// 0x10C4BA40
	{
		eventClientHearSound(InSoundCue, NULL, TestLocation, bStopWhenOwnerDestroyed, FALSE);				// 0x10BB6170
	}
}

#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleyPlayerInput / UHuxleyMMOPlayerInput (huxleyplayercontroller.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x11236E80  slot 71 (+284)  (UInput::InputKey override; base 0x10C47EC0)
// Script gets the first look (event InputKey); returning anything but 1 hands the key to the engine's player input.
UBOOL UHuxleyPlayerInput::InputKey(INT ControllerId, FName Key, EInputEvent Event, FLOAT AmountDepressed, UBOOL bGamepad)
{
	UBOOL Result = eventInputKey(ControllerId, Key, Event, AmountDepressed);			// 0x11236E00
	if (Result != 1)
	{
		return UPlayerInput::InputKey(ControllerId, Key, (EInputEvent)Event, AmountDepressed, bGamepad);	// 0x10C47EC0
	}
	return Result;
}

// 0x11236FE0  slot 73 (+292)  (UInput::InputChar override; the base is 0x1095DAF0, not called)
// Wraps the character in a one-character string and gives script the event; TRUE only when script returned exactly 1.
UBOOL UHuxleyPlayerInput::InputChar(INT ControllerId, TCHAR Character)
{
	FString Unicode;
	Unicode.GetCharArray().Add(2);							// ArrayNum = ArrayMax = 2 (one character plus the terminator)
	appStrncpy(&Unicode[0], &Character, 2);					// 0x1097F0A0: copies at most one character and terminates
	return eventInputChar(ControllerId, Unicode) == 1;		// 0x11236F00
}

// 0x11237160  slot 71 (+284)  The MMO input drops everything while input is disabled and swallows keys in ForceDisableKeys.
// EXE QUIRK: the fall-through calls UHuxleyPlayerInput's eventInputKey and then UPlayerInput::InputKey (0x10C47EC0) directly,
// it does not go through UHuxleyPlayerInput::InputKey (same effect, the code is just inlined).
UBOOL UHuxleyMMOPlayerInput::InputKey(INT ControllerId, FName Key, EInputEvent Event, FLOAT AmountDepressed, UBOOL bGamepad)
{
	if (!InputEnabled)										// +0x164 bit 0
	{
		return TRUE;
	}
	for (INT i = 0; i < ForceDisableKeys.Num(); i++)		// +0x158, 8-byte FName elements
	{
		if (Key.GetIndex() == ForceDisableKeys(i).GetIndex() && Key.GetNumber() == ForceDisableKeys(i).GetNumber())
		{
			return TRUE;
		}
	}
	UBOOL Result = UHuxleyPlayerInput::eventInputKey(ControllerId, Key, Event, AmountDepressed);	// 0x11236E00
	if (Result != 1)
	{
		return UPlayerInput::InputKey(ControllerId, Key, (EInputEvent)Event, AmountDepressed, bGamepad);	// 0x10C47EC0
	}
	return Result;
}

// 0x11237210  slot 73 (+292)  Input off: swallow the character (return TRUE); otherwise UHuxleyPlayerInput::InputChar (0x11236FE0).
UBOOL UHuxleyMMOPlayerInput::InputChar(INT ControllerId, TCHAR Character)
{
	if (InputEnabled)										// +0x164 bit 0
	{
		return UHuxleyPlayerInput::InputChar(ControllerId, Character);
	}
	return TRUE;
}

#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	AHuxleyCarriedObject / AHuxleyCTFFlag / AHuxleyCTFBase (huxleyctfgame.cpp)
-----------------------------------------------------------------------------*/

// 0x11237870  slot 217 (+868)  AHuxleyCTFBase native DrawBaseStatusIcon. Draws the base icon (BaseIconCoords[TeamNum]) centred on
// IconLocation at width IconWidth, keeping the icon's aspect ratio; moves the canvas cursor to the icon's top-left first.
// TeamNum is NOT range-checked (the array has two entries). IconAlpha and PlayerOwner are unused.
void AHuxleyCTFBase::DrawBaseStatusIcon(UCanvas* Canvas, FVector IconLocation, FLOAT IconWidth, FLOAT IconAlpha, AHuxleyPlayerController* PlayerOwner, BYTE TeamNum, FLinearColor DrawColor)
{
	const FTextureCoordinates& Coords = BaseIconCoords[TeamNum];		// +0x3DC, 16 bytes each (U, V, UL, VL)
	const FLOAT Aspect = Coords.VL / Coords.UL;
	const DOUBLE HalfWidth = 0.5 * IconWidth;

	const FLOAT X = (FLOAT)(IconLocation.X - HalfWidth);
	Canvas->CurX = X;													// +0x60
	const FLOAT Y = (FLOAT)(IconLocation.Y - HalfWidth * Aspect);
	Canvas->CurY = Y;													// +0x64
	if (IconHudTexture)													// +0x384
	{
		Canvas->DrawTile(IconHudTexture,
			Canvas->OrgX + X,											// +0x50
			Canvas->OrgY + Y,											// +0x54
			IconWidth, Aspect * IconWidth, Coords.U, Coords.V, Coords.UL, Coords.VL, DrawColor);	// 0x10CB9250 = UCanvas::DrawTile
	}
}

// 0x11237960  slot 198 (+792)  AHuxleyCTFFlag native DrawFlagStatusIcon. Same as the base version with FlagIconCoords (+0x280) and the
// IconHudTexture inherited from AHuxleyCarriedObject (+0x264); TeamNum, IconAlpha and PlayerOwner are unused.
void AHuxleyCTFFlag::DrawFlagStatusIcon(UCanvas* Canvas, FVector IconLocation, FLOAT IconWidth, FLOAT IconAlpha, AHuxleyPlayerController* PlayerOwner, BYTE TeamNum, FLinearColor DrawColor)
{
	const FLOAT Aspect = FlagIconCoords.VL / FlagIconCoords.UL;
	const DOUBLE HalfWidth = 0.5 * IconWidth;

	const FLOAT X = (FLOAT)(IconLocation.X - HalfWidth);
	Canvas->CurX = X;
	const FLOAT Y = (FLOAT)(IconLocation.Y - HalfWidth * Aspect);
	Canvas->CurY = Y;
	if (IconHudTexture)													// +0x264
	{
		Canvas->DrawTile(IconHudTexture,
			Canvas->OrgX + X,
			Canvas->OrgY + Y,
			IconWidth, Aspect * IconWidth, FlagIconCoords.U, FlagIconCoords.V, FlagIconCoords.UL, FlagIconCoords.VL, DrawColor);	// 0x10CB9250
	}
}

// 0x11237F50  slot 81 (+324)  AHuxleyCTFBase native NativePostRenderFor. Fires script's PostRenderFor when the base is in front of the
// camera, the viewer is a local player, the base is visible (or flagged bPostRenderIfNotVisible) and its distance, scaled by the
// controller's LODDistanceFactor, lies between MinBeaconDistance and MaxBeaconDistance (+0x38C / +0x388).
void AHuxleyCTFBase::NativePostRenderFor(APlayerController* PC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir)
{
	const FLOAT Facing = CameraDir.Y * (Location.Y - CameraPosition.Y) + (Location.X - CameraPosition.X) * CameraDir.X + CameraDir.Z * (Location.Z - CameraPosition.Z);
	if (Facing > 0.0f
		&& PC
		&& Cast<ULocalPlayer>(PC->Player)													// 0x10B14FF0 (class test against an Engine package class)
		&& (bPostRenderIfNotVisible || HxActorWasRecentlyRendered(this)))			// +0x80 bit 0, 0x10B36CE0
	{
		const FLOAT LODFactor = PC->LODDistanceFactor;									// +0x314
		const FVector Diff = CameraPosition - Location;
		const FLOAT DistanceSq = Diff.Y * Diff.Y + Diff.X * Diff.X + Diff.Z * Diff.Z;
		if (LODFactor * LODFactor * DistanceSq <= MaxBeaconDistance * MaxBeaconDistance)
		{
			if (MinBeaconDistance * MinBeaconDistance <= DistanceSq * (LODFactor * LODFactor))
			{
				eventPostRenderFor(PC, Canvas, CameraPosition, CameraDir);						// 0x10B11220
			}
		}
	}
}

// 0x11238120  slot 81 (+324)  AHuxleyCTFFlag native NativePostRenderFor: as the base's, with the carried object's beacon distances
// (+0x268 / +0x26C) and one more condition: the flag must not be at home (bHome clear, +0x1CC bit 0).
void AHuxleyCTFFlag::NativePostRenderFor(APlayerController* PC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir)
{
	const FLOAT Facing = CameraDir.Y * (Location.Y - CameraPosition.Y) + (Location.X - CameraPosition.X) * CameraDir.X + CameraDir.Z * (Location.Z - CameraPosition.Z);
	if (Facing > 0.0f
		&& PC
		&& Cast<ULocalPlayer>(PC->Player)													// 0x10B14FF0
		&& (bPostRenderIfNotVisible || HxActorWasRecentlyRendered(this)))			// 0x10B36CE0
	{
		const FLOAT LODFactor = PC->LODDistanceFactor;
		const FVector Diff = CameraPosition - Location;
		const FLOAT DistanceSq = Diff.Y * Diff.Y + Diff.X * Diff.X + Diff.Z * Diff.Z;
		if (LODFactor * LODFactor * DistanceSq <= MaxBeaconDistance * MaxBeaconDistance)
		{
			if (MinBeaconDistance * MinBeaconDistance <= DistanceSq * (LODFactor * LODFactor) && !bHome)
			{
				eventPostRenderFor(PC, Canvas, CameraPosition, CameraDir);						// 0x10B11220
			}
		}
	}
}

#if RECOMP_PENDING_DECLS

// 0x11237A40  slot 69 (+276)  (AActor::ForceUpdateComponents override; base 0x10BC58A0)
// The carried object ignores the caller's arguments and always asks for a transform-only update: (bCollisionUpdate=0, bTransformOnly=1).
void AHuxleyCarriedObject::ForceUpdateComponents(UBOOL bCollisionUpdate, UBOOL bTransformOnly)
{
	AActor::ForceUpdateComponents(FALSE, TRUE);			// 0x10BC58A0
}

// 0x11237EE0  slot 111 (+444)  (AActor::TickSpecial override; the base 0x10AEF0D0 is empty)
// Tells script when the object's base or its base's base changes (event OnBaseChainChanged).
void AHuxleyCarriedObject::TickSpecial(FLOAT DeltaSeconds)
{
	AActor::TickSpecial(DeltaSeconds);

	AActor* CurrentBase = Base;													// +0x6C
	AActor* CurrentBaseBase = NULL;
	if (CurrentBase)
	{
		CurrentBaseBase = CurrentBase->Base;
	}
	if (CurrentBase != OldBase || CurrentBaseBase != OldBaseBase)				// +0x258, +0x25C
	{
		eventOnBaseChainChanged();												// 0x11237EE0 / HUXLEYGAME_OnBaseChainChanged
		OldBase = CurrentBase;
		OldBaseBase = CurrentBaseBase;
	}
}

// 0x11237850  slot 98 (+392)  (AActor::PostNetReceiveLocation override; name is a guess from the neighbouring PostNetReceiveBase = slot 99)
// Base 0x10B16840, then a cloth refresh on the flag's skeletal mesh (0x10C8D150).
void AHuxleyCTFFlag::PostNetReceiveLocation()
{
	AActor::PostNetReceiveLocation();					// 0x10B16840
	SkelMesh->ResetClothVertsToRefPose();			// SkelMesh +0x270, 0x10C8D150
}

// 0x11238300  slot 111 (+444)  AHuxleyCTFFlag::TickSpecial. Runs the carried-object tick, then (client side only) drives the flag's
// cloth blend from the fade-out timer or kicks it to 1.0 on respawn.
// EXE QUIRKS: the "bringUpBrightOff" name is built (and added to the name table) but never used; when neither flag is set the
// local FName is uninitialised and is not read.
void AHuxleyCTFFlag::TickSpecial(FLOAT DeltaSeconds)
{
	AHuxleyCarriedObject::TickSpecial(DeltaSeconds);									// 0x11237EE0

	if (WorldInfo->NetMode != NM_DedicatedServer)										// WorldInfo +0xA0, NetMode +0x330 == 1
	{
		FName TimerName(NAME_None);
		if (bFadingOut)																	// +0x27C bit 3 (0x08)
		{
			TimerName = FName(TEXT("CustomFadeOutEffects"), FNAME_Add, TRUE);
		}
		else if (bRespawning)															// +0x27C bit 4 (0x10)
		{
			TimerName = FName(TEXT("bringUpBrightOff"), FNAME_Add, TRUE);
			HxSetSkelMeshClothBlend(SkelMesh, 1.0f);
		}
		if (bFadingOut)
		{
			// 0x10BB73A0 = GetTimerRate, 0x10BB7330 = GetTimerCount (both evaluated as double and subtracted)
			const DOUBLE Remaining = (DOUBLE)GetTimerRate(TimerName, NULL) - (DOUBLE)GetTimerCount(TimerName, NULL);
			HxSetSkelMeshClothBlend(SkelMesh, (FLOAT)Remaining);
		}
	}
}

#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	AHuxleyMMOCharacter family (huxleymmocharacter.cpp)
-----------------------------------------------------------------------------*/

// 0x112389F0  slot 263 (+1052)  Native IsUCCGame (AHuxleyMMOCharacter; inherited by Battle/City/Decoy characters).
UBOOL AHuxleyMMOCharacter::IsUCCGame()
{
	return GIsUCC;
}

// 0x11238A00  slot 260 (+1040)  Native UpdateComponents: calls AActor vtable +756 (slot 189) with 0. Name of slot 189 is a guess
// (ref order: UpdateComponentsInternal(UBOOL bCollisionUpdate)).
void AHuxleyMMOCharacter::UpdateComponents()
{
	UpdateComponentsInternal(FALSE);
}

#if RECOMP_PENDING_DECLS

// 0x11238A10  slot 111 (+444)  AHuxleyCityCharacter::TickSpecial. A driven vehicle gets the character's velocity and its own tick;
// the character itself only runs the full MMO-character tick if it was rendered in the last second (distance culling).
void AHuxleyCityCharacter::TickSpecial(FLOAT DeltaSeconds)
{
	if (DrivenVehicle)															// APawn +0x368
	{
		DrivenVehicle->Velocity = Velocity;										// +0x104
		DrivenVehicle->TickSpecial(DeltaSeconds);								// vtable +444
	}
	if (WorldInfo->TimeSeconds - LastRenderTime <= 1.0f)						// WorldInfo +0x2D8, LastRenderTime +0xAC
	{
		AHuxleyMMOCharacter::TickSpecial(DeltaSeconds);							// 0x11234A20
	}
}

// 0x112389E0  slot 141 (+564)  AHuxleyCityTransport: an empty override (AActor::physRigidBody; ref order 136 MoveWithInterpMoveTrack,
// 137 physInterpolating, 138-140 PushedBy/UpdateBasedRotation/ReverseBasedRotation, 141 physRigidBody). The transport never runs rigid-body physics.
void AHuxleyCityTransport::physRigidBody(FLOAT DeltaTime)
{
}

#endif // RECOMP_PENDING_DECLS
