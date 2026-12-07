/**
 * The voice engine of the GameSpy package, reverse-ported from the Huxley 3240 exe (HuxleyMMOGame.exe).
 *
 * The exe's FVoiceInterfaceGameSpy (vtable 0x11CC86C8, 44 bytes: FVoiceInterfaceCommon without speech recognition data
 * plus the members below) drives the statically linked GameSpy Voice 2 SDK (Port3240_GVoice.cpp) with the Speex
 * wideband codec (Port3240_Speex*.cpp): DirectSound capture/playback devices, 16 kHz, codec "average" (Speex quality 4).
 *
 *   appCreateVoiceInterface 0x1091BE20 -> CreateInstance 0x1091BE40, constructor 0x1091BF30, destructor 0x1091C020,
 *   Init 0x1091C4F0, device setup 0x1091C270 (+ device list logging 0x1091BD30), capture filter 0x1091C7D0 and the
 *   FVoiceInterface overrides 0x1091C800..0x1091CE30, AdjustVoiceChatVolume 0x1091BF90, AdjustMicVolume 0x1091BFC0.
 *
 * Do not link this together with OnlineSubsystemPC (both define appCreateVoiceInterface).
 */
#include "OnlineSubsystemGameSpy.h"

#if WITH_UE3_NETWORKING && !WITH_PANORAMA

#include "VoiceInterfaceCommon.h"
#include "WinDrv.h"
#include "Port3240_GVoice.h"

using namespace HuxGV;

#ifndef E_FAIL
#define E_FAIL 0x80004005L
#endif

/** The maximum number of devices the exe lists per type (0x1091C270 passes 8) */
#define GAMESPY_MAX_VOICE_DEVICES 8

/**
 * The GameSpy voice interface
 */
class FVoiceInterfaceGameSpy :
	public FVoiceInterfaceCommon
{
	/** Singleton instance pointer (exe 0x1239A480) */
	static FVoiceInterfaceGameSpy* GVoiceInterface;

	/** exe +4: the playback device */
	GVDevice PlaybackDevice;
	/** exe +8: the capture device */
	GVDevice CaptureDevice;
	/** exe +12: the local user that owns the devices, -1 for none */
	INT OwningIndex;
	/** exe +16: gvStartup succeeded */
	UBOOL bIsGVStarted;
	/** exe +20: [VoIP] bLoopBack, play the captured voice back locally */
	UBOOL bLoopBack;
	/** exe +24: [VoIP] bHasVoiceEnabled */
	UBOOL bHasVoiceEnabled;
	/** exe +28: [VoIP] VolumeThreshold, the capture threshold (0.1 by default) */
	FLOAT VolumeThreshold;
	/** exe +32: codec samples per frame */
	INT SamplesPerFrame;
	/** exe +36: codec encoded frame size */
	INT EncodedFrameSize;
	/** exe +40: codec bit rate */
	INT BitsPerSecond;

	/** exe 0x1091BF30 */
	FVoiceInterfaceGameSpy( void ) :
		PlaybackDevice(NULL),
		CaptureDevice(NULL),
		OwningIndex(-1),
		bIsGVStarted(FALSE),
		bLoopBack(FALSE),
		bHasVoiceEnabled(FALSE)
	{
	}

	/** exe 0x1091C8C0 */
	UBOOL IsOwningIndex( DWORD UserIndex )
	{
		return UserIndex < 4 && (DWORD)OwningIndex == UserIndex;
	}

	/** exe 0x1091BD30: logs the devices found */
	static void LogDevices( GVDeviceInfo* Devices, INT NumDevices, const TCHAR* TypeName )
	{
		debugf(NAME_DevOnline, TEXT("Found %d %s devices:"), NumDevices, TypeName);
		for( INT Index = 0; Index < NumDevices; Index++ )
		{
			if( Devices[Index].m_deviceType == GV_CAPTURE_AND_PLAYBACK )
			{
				debugf(NAME_DevOnline, TEXT("Found device (%s) of type %s"), Devices[Index].m_name, TEXT("capture & playback"));
			}
			else
			{
				debugf(NAME_DevOnline, TEXT("Found device (%s) of type %s"), Devices[Index].m_name,
					Devices[Index].m_deviceType == GV_CAPTURE ? TEXT("capture") : TEXT("playback"));
			}
		}
	}

	/** exe 0x1091C270: lists the capture and playback devices, opens the first of each and starts playback */
	void InitDevices( void )
	{
		GVDeviceInfo Devices[GAMESPY_MAX_VOICE_DEVICES];

		INT NumDevices = gvListDevices(Devices, GAMESPY_MAX_VOICE_DEVICES, GV_CAPTURE);
		if( NumDevices )
		{
			LogDevices(Devices, NumDevices, TEXT("capture"));
			CaptureDevice = gvNewDevice(Devices[0].m_id, GV_CAPTURE);
			if( CaptureDevice )
			{
				debugf(NAME_DevOnline, TEXT("Using voice capture device (%s)"), Devices[0].m_name);
			}
			else
			{
				debugf(NAME_DevOnline, TEXT("Failed to init capture device!"));
			}
		}
		else
		{
			debugf(NAME_DevOnline, TEXT("No capture devices found!"));
		}

		NumDevices = gvListDevices(Devices, GAMESPY_MAX_VOICE_DEVICES, GV_PLAYBACK);
		if( NumDevices )
		{
			LogDevices(Devices, NumDevices, TEXT("playback"));
			PlaybackDevice = gvNewDevice(Devices[0].m_id, GV_PLAYBACK);
			if( PlaybackDevice )
			{
				debugf(NAME_DevOnline, TEXT("Using voice playback device (%s)"), Devices[0].m_name);
			}
			else
			{
				debugf(NAME_DevOnline, TEXT("Failed to init playback device!"));
			}
		}
		else
		{
			debugf(NAME_DevOnline, TEXT("No playback devices found!"));
		}

		if( PlaybackDevice && !gvStartDevice(PlaybackDevice, GV_PLAYBACK) )
		{
			debugf(NAME_DevOnline, TEXT("Unable to start playback device!"));
		}
	}

	/** exe 0x1091C7D0: capture filter, hands the raw samples to the speech recognition */
	static void CaptureFilterCallback( GVDevice Device, GVSample* Audio, GVFrameStamp FrameStamp )
	{
		GVoiceInterface->RawVoiceDataCallback(0, Audio, GVoiceInterface->SamplesPerFrame);
	}

public:
	/** exe 0x1091C020 */
	virtual ~FVoiceInterfaceGameSpy( void )
	{
		if( bIsGVStarted )
		{
			if( CaptureDevice )
			{
				gvStopDevice(CaptureDevice, GV_CAPTURE);
				gvFreeDevice(CaptureDevice);
			}
			gvCleanup();
		}
	}

	/**
	 * Returns an instance of the singleton object (exe 0x1091BE40)
	 *
	 * @param MaxLocalTalkers the maximum number of local talkers to support
	 * @param MaxRemoteTalkers the maximum number of remote talkers to support
	 * @param bIsSpeechRecognitionDesired whether speech recognition should be enabled
	 *
	 * @return A pointer to the singleton object or NULL if failed to init
	 */
	static FVoiceInterfaceGameSpy* CreateInstance( INT MaxLocalTalkers, INT MaxRemoteTalkers, UBOOL bIsSpeechRecognitionDesired )
	{
		if( GVoiceInterface == NULL )
		{
			GVoiceInterface = new FVoiceInterfaceGameSpy();
			if( GVoiceInterface->Init( MaxLocalTalkers, MaxRemoteTalkers, bIsSpeechRecognitionDesired ) == FALSE )
			{
				delete GVoiceInterface;
				GVoiceInterface = NULL;
			}
		}
		return( GVoiceInterface );
	}

	/** exe 0x1091C4F0 */
	virtual UBOOL Init( INT MaxLocalTalkers, INT MaxRemoteTalkers, UBOOL bIsSpeechRecognitionDesired )
	{
		if( GConfig->GetBool(TEXT("VoIP"), TEXT("bHasVoiceEnabled"), bHasVoiceEnabled, GEngineIni) && !bHasVoiceEnabled )
		{
			return FALSE;
		}

		if( GIsServer )
		{
			debugf(NAME_DevOnline, TEXT("Skipping voice initialization for dedicated server"));
			return FALSE;
		}

		/* the window the DirectSound devices cooperate with: the game's first viewport */
		HWND Window = NULL;
		UWindowsClient* Client = GEngine ? Cast<UWindowsClient>(GEngine->Client) : NULL;
		if( Client && UWindowsClient::Viewports.Num() )
		{
			Window = (HWND)UWindowsClient::Viewports(0)->GetWindow();
		}

		bIsGVStarted = gvStartup(Window);
		if( !bIsGVStarted )
		{
			debugf(NAME_DevOnline, TEXT("gvStartup() failed!"));
			return FALSE;
		}

		gvSetSampleRate(16000);
		if( !gvSetCodec(GVCodecAverage) )
		{
			debugf(NAME_DevOnline, TEXT("gvSetCodec() failed!"));
			return FALSE;
		}

		gvGetCodecInfo(&SamplesPerFrame, &EncodedFrameSize, &BitsPerSecond);
		debugf(NAME_DevOnline, TEXT("Codec Info: SamplesPerFrame (%d), EncodedFrameSize (%d), BitsPerSecond(%d)"),
			SamplesPerFrame, EncodedFrameSize, BitsPerSecond);

		InitDevices();

		if( CaptureDevice )
		{
			gvSetFilter(CaptureDevice, GV_CAPTURE, CaptureFilterCallback);
			GConfig->GetBool(TEXT("VoIP"), TEXT("bLoopBack"), bLoopBack, GEngineIni);
			VolumeThreshold = 0.1f;
			GConfig->GetFloat(TEXT("VoIP"), TEXT("VolumeThreshold"), VolumeThreshold, GEngineIni);
			gvSetCaptureThreshold(CaptureDevice, VolumeThreshold);
			debugf(NAME_DevOnline, TEXT("VolumeThreshold is set to %f"), VolumeThreshold);
		}

		return CaptureDevice && FVoiceInterfaceCommon::Init( MaxLocalTalkers, MaxRemoteTalkers, bIsSpeechRecognitionDesired );
	}

	// FVoiceInterface

	/** exe 0x1091C800 */
	virtual DWORD StartLocalVoiceProcessing( DWORD UserIndex )
	{
		if( !IsOwningIndex(UserIndex) )
		{
			debugf(NAME_Error, TEXT("StartLocalVoiceProcessing(): Device is currently owned by another user"));
			return E_FAIL;
		}
		if( CaptureDevice && !gvIsDeviceStarted(CaptureDevice, GV_CAPTURE) )
		{
			if( !gvStartDevice(CaptureDevice, GV_CAPTURE) )
			{
				debugf(NAME_Error, TEXT("StartLocalVoiceProcessing(): Failed to start voice capture device"));
				return E_FAIL;
			}
		}
		return 0;
	}

	/** exe 0x1091C900 */
	virtual DWORD StopLocalVoiceProcessing( DWORD UserIndex )
	{
		if( !IsOwningIndex(UserIndex) )
		{
			debugf(NAME_Error, TEXT("StopLocalVoiceProcessing: Ignoring stop request for non-owning user"));
			return E_FAIL;
		}
		if( CaptureDevice && gvIsDeviceStarted(CaptureDevice, GV_CAPTURE) )
		{
			gvStopDevice(CaptureDevice, GV_CAPTURE);
		}
		return 0;
	}

	/** exe 0x1091C980 */
	virtual DWORD StartRemoteVoiceProcessing( FUniqueNetId UniqueId ) { return( 0 ); }
	/** exe 0x1091C990 */
	virtual DWORD StopRemoteVoiceProcessing( FUniqueNetId UniqueId ) { return( 0 ); }

	/** exe 0x1091CA80 */
	virtual DWORD RegisterLocalTalker( DWORD UserIndex )
	{
		if( OwningIndex != -1 )
		{
			return E_FAIL;
		}
		OwningIndex = UserIndex;
		return 0;
	}

	/** exe 0x1091CAB0 */
	virtual DWORD UnregisterLocalTalker( DWORD UserIndex )
	{
		if( !IsOwningIndex(UserIndex) )
		{
			return E_FAIL;
		}
		OwningIndex = -1;
		return 0;
	}

	/** exe 0x1091CAE0 */
	virtual DWORD RegisterRemoteTalker( FUniqueNetId UniqueId ) { return( 0 ); }
	/** exe 0x1091CAF0 */
	virtual DWORD UnregisterRemoteTalker( FUniqueNetId UniqueId ) { return( 0 ); }

	/**
	 * exe 0x1091CB00. Note the exe's return values: 0 (FALSE) when both devices exist, E_FAIL (non zero) otherwise.
	 */
	virtual UBOOL IsHeadsetPresent( DWORD UserIndex )
	{
		if( !IsOwningIndex(UserIndex) )
		{
			return E_FAIL;
		}
		return (CaptureDevice && PlaybackDevice) ? 0 : E_FAIL;
	}

	/** exe 0x1091CB50 */
	virtual UBOOL IsLocalPlayerTalking( DWORD UserIndex )
	{
		if( !IsOwningIndex(UserIndex) )
		{
			return FALSE;
		}
		return CaptureDevice && gvGetAvailableCaptureBytes(CaptureDevice) > 0;
	}

	/** exe 0x1091CBB0 */
	virtual UBOOL IsRemotePlayerTalking( FUniqueNetId UniqueId )
	{
		if( PlaybackDevice && gvIsSourceTalking(PlaybackDevice, UniqueId.Uid) )
		{
			return TRUE;
		}
		return FALSE;
	}

	/** exe 0x1091CC10 */
	virtual DWORD GetVoiceDataReadyFlags( void )
	{
		if( OwningIndex == -1 || !CaptureDevice || gvGetAvailableCaptureBytes(CaptureDevice) <= 0 )
		{
			return 0;
		}
		return 1 << OwningIndex;
	}

	/** exe 0x1091CC60 */
	virtual DWORD SetPlaybackPriority( DWORD UserIndex, FUniqueNetId RemoteTalkerId, DWORD Priority ) { return( 0 ); }

	/**
	 * exe 0x1091CC70: the packet is the frame stamp (big endian WORD) followed by the encoded frames
	 */
	virtual DWORD ReadLocalVoiceData( DWORD UserIndex, BYTE* Data, DWORD* Size )
	{
		static UBOOL bLoggedBufferTooSmall = FALSE;	// exe 0x1239A540

		if( !CaptureDevice )
		{
			return E_FAIL;
		}
		if( *Size < (DWORD)(EncodedFrameSize + 2) )
		{
			if( !bLoggedBufferTooSmall )
			{
				bLoggedBufferTooSmall = TRUE;
				debugf(NAME_Error, TEXT("ReadLocalVoiceData: Encoded frame size > than read buffer!"));
			}
			return E_FAIL;
		}

		BYTE* Payload = Data + 2;
		GVScalar Volume = 0.0;
		INT PayloadSize = *Size - 2;
		GVFrameStamp FrameStamp;
		if( gvCapturePacket(CaptureDevice, Payload, &PayloadSize, &FrameStamp, &Volume) != 1 )
		{
			return E_FAIL;
		}

		if( bLoopBack )
		{
			debugf(TEXT("******* size %d, stamp %d"), PayloadSize, FrameStamp);
			gvPlayPacket(PlaybackDevice, Payload, PayloadSize, 0, FrameStamp, 0);
		}

		Data[0] = (BYTE)((FrameStamp & 0xFF00) >> 8);
		Data[1] = (BYTE)FrameStamp;
		*Size = PayloadSize + 2;
		return 0;
	}

	/** exe 0x1091CDB0 */
	virtual DWORD SubmitRemoteVoiceData( FUniqueNetId RemoteTalkerId, BYTE* Data, DWORD* Size )
	{
		if( PlaybackDevice )
		{
			if( *Size > 2 )
			{
				const GVFrameStamp FrameStamp = (GVFrameStamp)((Data[0] << 8) | Data[1]);
				gvPlayPacket(PlaybackDevice, Data + 2, *Size - 2, RemoteTalkerId.Uid, FrameStamp, 0);
				return 0;
			}
			*Size = 0;
		}
		return E_FAIL;
	}

	/** exe 0x1091C9A0: speech recognition wants every frame, so the capture threshold is dropped while it runs */
	virtual DWORD StartSpeechRecognition( DWORD UserIndex )
	{
		if( !IsOwningIndex(UserIndex) )
		{
			return E_FAIL;
		}
		if( CaptureDevice )
		{
			gvSetCaptureThreshold(CaptureDevice, 0.0);
			StartLocalVoiceProcessing(UserIndex);
		}
		return FVoiceInterfaceCommon::StartSpeechRecognition(UserIndex);
	}

	/** exe 0x1091CA10 */
	virtual DWORD StopSpeechRecognition( DWORD UserIndex )
	{
		if( !IsOwningIndex(UserIndex) )
		{
			return E_FAIL;
		}
		if( CaptureDevice )
		{
			gvSetCaptureThreshold(CaptureDevice, VolumeThreshold);
			StopLocalVoiceProcessing(UserIndex);
		}
		return FVoiceInterfaceCommon::StopSpeechRecognition(UserIndex);
	}

	/**
	 * Allows for platform specific servicing of devices, etc. (exe 0x1091CE30: gvThink)
	 *
	 * @param DeltaTime the amount of time that has elapsed since the last update
	 */
	virtual void Tick(FLOAT DeltaTime)
	{
		gvThink();
	}

	/** exe 0x1091BF90 */
	virtual void AdjustVoiceChatVolume(FLOAT Vol)
	{
		gvSetDeviceVolume(PlaybackDevice, GV_PLAYBACK, Vol);
	}

	/** exe 0x1091BFC0 */
	virtual void AdjustMicVolume(FLOAT Vol)
	{
		gvSetDeviceVolume(CaptureDevice, GV_CAPTURE, Vol);
	}
};

/** Singleton instance pointer initialization */
FVoiceInterfaceGameSpy* FVoiceInterfaceGameSpy::GVoiceInterface = NULL;

/**
 * Platform specific method for creating the voice interface to use for all
 * voice data/communication (exe 0x1091BE20)
 *
 * @param MaxLocalTalkers the number of local talkers to handle voice for
 * @param MaxRemoteTalkers the number of remote talkers to handle voice for
 * @param bIsSpeechRecognitionDesired whether speech recognition should be enabled or not
 *
 * @return The voice interface to use
 */
FVoiceInterface* appCreateVoiceInterface(INT MaxLocalTalkers,INT MaxRemoteTalkers,UBOOL bIsSpeechRecognitionDesired)
{
	return( FVoiceInterfaceGameSpy::CreateInstance( MaxLocalTalkers, MaxRemoteTalkers, bIsSpeechRecognitionDesired ) );
}

#endif	//#if WITH_UE3_NETWORKING
