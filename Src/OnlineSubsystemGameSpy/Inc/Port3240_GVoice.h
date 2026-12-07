/*=============================================================================
	Port3240_GVoice.h: the GameSpy Voice 2 SDK (gv*.c, DirectSound hardware layer, Speex codec glue) as statically
	linked into the Huxley 3240 exe (HuxleyMMOGame.exe 0x1091D0E0..0x10922360), reverse-ported from the exe.
	The only client is FVoiceInterfaceGameSpy (VoiceInterfaceGameSpy.cpp).

	Not ported (no caller in the exe's reachable set): the custom device type (gvNewCustomDevice 0x1091FB00 and its
	methods 0x1091FC60..0x109200B0) and the gsCommon helpers that are not used by voice.
=============================================================================*/

#ifndef _PORT3240_GVOICE_H
#define _PORT3240_GVOICE_H

namespace HuxGV
{

typedef int GVBool;
typedef unsigned char GVByte;
typedef short GVSample;
typedef double GVScalar;
typedef unsigned short GVFrameStamp;
typedef int GVSource;		// 4 bytes, compared with memcmp(.., 4) by the exe
typedef GUID GVDeviceID;

enum GVDeviceType
{
	GV_CAPTURE = 1,
	GV_PLAYBACK = 2,
	GV_CAPTURE_AND_PLAYBACK = 3,
};

enum GVHardwareType
{
	GVHardwareDirectSound = 0,
	GVHardwareCustom = 9,
};

/** GVCodec values accepted by gvSetCodec (exe 0x1091F5C0 maps them to Speex qualities 10/7/4/2/1) */
enum GVCodec
{
	GVCodecRaw = 0,
	GVCodecSuperHighQuality = 1,
	GVCodecHighQuality = 2,
	GVCodecAverage = 3,
	GVCodecLowBandwidth = 4,
	GVCodecSuperLowBandwidth = 5,
};

#define GV_DEVICE_NAME_LEN 64

/** 156 bytes, filled by gvListDevices (exe 0x1091DC30) */
struct GVDeviceInfo
{
	GVDeviceID m_id;						// +0
	wchar_t m_name[GV_DEVICE_NAME_LEN];		// +16
	int m_deviceType;						// +144 (GVDeviceType)
	int m_defaultDevice;					// +148 (GVDeviceType this device is the default voice device for, or 0)
	int m_hardwareType;						// +152
};

struct GVIDevice;
typedef GVIDevice *GVDevice;

typedef void (*gvUnpluggedCallback)(GVDevice device);
typedef void (*gvFilterCallback)(GVDevice device, GVSample *audio, GVFrameStamp frameStamp);

/** 120 bytes (gviNewDevice 0x109202E0) */
struct GVIDevice
{
	GVDeviceID m_deviceID;					// +0
	int m_hardwareType;						// +16
	int m_types;							// +20
	void (*m_freeDevice)(GVDevice device);	// +24
	GVBool (*m_startDevice)(GVDevice device, int type);			// +28
	void (*m_stopDevice)(GVDevice device, int type);			// +32
	GVBool (*m_isDeviceStarted)(GVDevice device, int type);		// +36
	void (*m_setDeviceVolume)(GVDevice device, int type, GVScalar volume);	// +40
	GVScalar (*m_getDeviceVolume)(GVDevice device, int type);	// +44
	void (*m_setCaptureThreshold)(GVDevice device, GVScalar threshold);		// +48
	GVScalar (*m_getCaptureThreshold)(GVDevice device);			// +52
	GVBool (*m_capturePacket)(GVDevice device, GVByte *packet, int *len, GVFrameStamp *frameStamp, GVScalar *volume);	// +56
	int (*m_getAvailableCaptureBytes)(GVDevice device);			// +60
	void (*m_playPacket)(GVDevice device, const GVByte *packet, int len, GVSource source, GVFrameStamp frameStamp, GVBool mute);	// +64
	GVBool (*m_isSourceTalking)(GVDevice device, GVSource source);	// +68
	int (*m_listTalkingSources)(GVDevice device, GVSource sources[], int maxSources);	// +72
	void *m_unusedMethods[4];				// +76 (never set by the DirectSound layer)
	gvUnpluggedCallback m_unpluggedCallback;	// +92
	gvFilterCallback m_captureFilterCallback;	// +96
	gvFilterCallback m_playbackFilterCallback;	// +100
	void *m_data;							// +104
	int m_reserved[3];						// +108
};

/* gvMain.c */
GVBool gvStartup(HWND hWnd);
void gvCleanup();
void gvThink();
GVBool gvSetCodec(int codec);
void gvGetCodecInfo(int *samplesPerFrame, int *encodedFrameSize, int *bitsPerSecond);
void gvSetSampleRate(int sampleRate);
int gvListDevices(GVDeviceInfo devices[], int maxDevices, int types);
GVDevice gvNewDevice(GVDeviceID deviceID, int type);
void gvFreeDevice(GVDevice device);
GVBool gvStartDevice(GVDevice device, int type);
void gvStopDevice(GVDevice device, int type);
GVBool gvIsDeviceStarted(GVDevice device, int type);
void gvSetDeviceVolume(GVDevice device, int type, GVScalar volume);
void gvSetFilter(GVDevice device, int type, gvFilterCallback callback);
GVBool gvCapturePacket(GVDevice device, GVByte *packet, int *len, GVFrameStamp *frameStamp, GVScalar *volume);
int gvGetAvailableCaptureBytes(GVDevice device);
void gvSetCaptureThreshold(GVDevice device, GVScalar threshold);
GVScalar gvGetCaptureThreshold(GVDevice device);
void gvPlayPacket(GVDevice device, const GVByte *packet, int len, GVSource source, GVFrameStamp frameStamp, GVBool mute);
GVBool gvIsSourceTalking(GVDevice device, GVSource source);

}	// namespace HuxGV

#endif	//#ifndef _PORT3240_GVOICE_H
