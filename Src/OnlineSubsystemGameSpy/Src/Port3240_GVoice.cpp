/*=============================================================================
	Port3240_GVoice.cpp: the GameSpy Voice 2 SDK as statically linked into the Huxley 3240 exe, reverse-ported from
	the exe: gvMain.c (0x1091D0E0..0x1091D550), the DirectSound hardware layer gvDirectSound.c (0x1091D6F0..0x1091EBC0),
	gvSource.c (0x1091ECA0..0x1091F3B0), gvCodec.c (0x1091F500..0x1091F8F0), gvFrame.c (0x1091F980..0x1091FAE0),
	gvUtil.c / gvDevice.c (0x109202E0..0x109206A0), gvSpeex.c (0x10921B80..0x10921EF0) and the gsCommon pieces they
	use (gsimemory 0x10921A50..0x10921B40, darray 0x10921F90..0x10922360, current_time 0x109209D0).

	Retail imports DSOUND.dll by ordinal #1 DirectSoundCreate, #3 DirectSoundEnumerateW, #6 DirectSoundCaptureCreate,
	#8 DirectSoundCaptureEnumerateW and #9 GetDeviceID; all five are used here (Bink loads its own DirectSound).
=============================================================================*/

#include "OnlineSubsystemGameSpy.h"

#include <mmsystem.h>
#include <dsound.h>
#include <objbase.h>

#include "Port3240_Speex.h"
#include "Port3240_GVoice.h"

#pragma comment(lib, "dsound.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "ole32.lib")

namespace HuxGV
{

using namespace HuxSpeex;

/*-----------------------------------------------------------------------------
	gsCommon: gsimemory.c, darray.c, gsPlatformUtil.c
-----------------------------------------------------------------------------*/

/** exe 0x10921B00 (gsimalloc through the pointer at 0x12359CB8, malloc by default) */
static void *gsimalloc(size_t size)
{
	return malloc(size);
}

/** exe 0x10921B20 (gsirealloc, 0x12359CC0) */
static void *gsirealloc(void *ptr, size_t size)
{
	return realloc(ptr, size);
}

/** exe 0x10921B40 (gsifree, 0x12359CBC) */
static void gsifree(void *ptr)
{
	if( ptr )
	{
		free(ptr);
	}
}

/** exe 0x109209D0 */
static DWORD current_time()
{
	return GetTickCount();
}

typedef void (*ArrayElementFreeFn)(void *elem);

/** darray.c DArrayImplementation, 24 bytes */
struct DArrayImplementation
{
	int count;
	int capacity;
	int elemsize;
	int growby;
	ArrayElementFreeFn elemfreefn;
	void *list;
};
typedef DArrayImplementation *DArray;

/** exe 0x10922140 */
static void *ArrayNth(DArray array, int n)
{
	if( n >= 0 && n < array->count )
	{
		return (char*)array->list + n * array->elemsize;
	}
	return NULL;
}

/** exe 0x10921F90 */
static DArray ArrayNew(int elemSize, int numElemsToAllocate, ArrayElementFreeFn elemFreeFn)
{
	DArray array = (DArray)gsimalloc(sizeof(DArrayImplementation));
	if( numElemsToAllocate == 0 )
	{
		numElemsToAllocate = 8;
	}
	array->count = 0;
	array->capacity = numElemsToAllocate;
	array->elemsize = elemSize;
	array->growby = numElemsToAllocate;
	array->elemfreefn = elemFreeFn;
	if( array->capacity != 0 )
	{
		array->list = gsimalloc(array->capacity * array->elemsize);
	}
	else
	{
		array->list = NULL;
	}
	return array;
}

/** exe 0x10922080 */
static void FreeElement(DArray array, int n)
{
	if( array->elemfreefn != NULL )
	{
		array->elemfreefn(ArrayNth(array, n));
	}
}

/** exe 0x10922020 */
static void ArrayFree(DArray array)
{
	for( int i = 0; i < array->count; i++ )
	{
		FreeElement(array, i);
	}
	gsifree(array->list);
	gsifree(array);
}

/** exe 0x10922130 */
static int ArrayLength(DArray array)
{
	return array->count;
}

/** exe 0x10922230 */
static void ArrayGrow(DArray array)
{
	array->capacity += array->growby;
	array->list = gsirealloc(array->list, array->capacity * array->elemsize);
}

/** exe 0x10922270 */
static void SetElement(DArray array, const void *elem, int pos)
{
	memcpy(ArrayNth(array, pos), elem, array->elemsize);
}

/** exe 0x109221A0 */
static void ArrayInsertAt(DArray array, const void *newElem, int n)
{
	if( array->count == array->capacity )
	{
		ArrayGrow(array);
	}
	array->count++;
	if( n < array->count - 1 )
	{
		memmove(ArrayNth(array, n + 1), ArrayNth(array, n), (array->count - 1 - n) * array->elemsize);
	}
	SetElement(array, newElem, n);
}

/** exe 0x10922170 */
static void ArrayAppend(DArray array, const void *newElem)
{
	if( array )
	{
		ArrayInsertAt(array, newElem, array->count);
	}
}

/** exe 0x10922300 */
static void ArrayRemoveAt(DArray array, int n)
{
	if( n < array->count - 1 )
	{
		memmove(ArrayNth(array, n), ArrayNth(array, n + 1), (array->count - 1 - n) * array->elemsize);
	}
	array->count--;
}

/** exe 0x10922360 */
static void ArrayDeleteAt(DArray array, int n)
{
	FreeElement(array, n);
	ArrayRemoveAt(array, n);
}

/*-----------------------------------------------------------------------------
	Globals (gvCodec.c / gvFrame.c / gvSource.c / gvDirectSound.c / gvSpeex.c)
-----------------------------------------------------------------------------*/

typedef void *GVDecoderData;

typedef GVBool (*gvNewDecoderCallback)(GVDecoderData *data);
typedef void (*gvFreeDecoderCallback)(GVDecoderData data);
typedef void (*gvEncodeCallback)(GVByte *out, const GVSample *in);
typedef void (*gvDecodeCallback)(GVSample *out, const GVByte *in, GVDecoderData data);

/** gv.h GVCustomCodecInfo, 28 bytes (the exe keeps the active copy at 0x1239A56C) */
struct GVCustomCodecInfo
{
	int m_samplesPerFrame;
	int m_encodedFrameSize;
	gvNewDecoderCallback m_newDecoderCallback;
	gvFreeDecoderCallback m_freeDecoderCallback;
	gvEncodeCallback m_encodeCallback;
	gvDecodeCallback m_decodeAddCallback;
	gvDecodeCallback m_decodeSetCallback;
};

static int GVISampleRate;				// exe 0x12468EBC
static int GVIBytesPerSecond;			// exe 0x12468EB8
static int GVISamplesPerFrame;			// exe 0x12468EC0
static int GVIEncodedFrameSize;			// exe "Size" (next to 0x12468EB0)
static int GVIBytesPerFrame;			// exe 0x12468EB0
static GVBool GVIGlobalMute;			// exe 0x12468EC4
static GVCustomCodecInfo GVICodec;		// exe 0x1239A56C
static GVBool GVICodecInitialized;		// exe 0x1239A588
static GVBool GVIRawCodec;				// exe 0x1239A568

/*-----------------------------------------------------------------------------
	gvUtil.c
-----------------------------------------------------------------------------*/

/** exe 0x10920510 */
static GVScalar gviGetSamplesVolume(const GVSample *samples, int numSamples)
{
	GVSample highest = 0;
	for( int i = 0; i < numSamples; i++ )
	{
		GVSample sample = samples[i];
		if( sample < 0 )
			sample = -sample;
		if( sample > highest )
			highest = sample;
		}
	return (GVScalar)highest / 32768;
}

/** exe 0x10920580 */
static GVBool gviIsOverThreshold(const GVSample *samples, int numSamples, GVScalar threshold)
{
	if( threshold == 0 )
		return 1;
	for( int i = 0; i < numSamples; i++ )
	{
		if( labs(samples[i]) > threshold * 32767 )
			return 1;
	}
	return 0;
}

/** exe 0x109205F0 */
static int gviRoundUpToNearestMultiple(int value, int multiple)
{
	if( value % multiple )
		value += multiple - (value % multiple);
	return value;
}

/** exe 0x10920620 */
static int gviRoundDownToNearestMultiple(int value, int multiple)
{
	return value - (value % multiple);
}

/** exe 0x10920640 */
static int gviRoundToNearestMultiple(int value, int multiple)
{
	const int remainder = value % multiple;
	if( remainder >= multiple / 2 )
		return value + multiple - remainder;
	return value - remainder;
}

/** exe 0x10920680 */
static int gviMultiplyByBytesPerMillisecond(int value)
{
	return (int)((unsigned int)(2 * GVISampleRate * value) / 1000);
}

/** exe 0x109206A0 */
static int gviDivideByBytesPerMillisecond(int value)
{
	return (int)((unsigned int)(1000 * value) / (unsigned int)(2 * GVISampleRate));
}

/*-----------------------------------------------------------------------------
	gvDevice.c
-----------------------------------------------------------------------------*/

/** exe 0x109202E0 */
static GVDevice gviNewDevice(GVDeviceID deviceID, int hardwareType, int types, int dataSize)
{
	GVDevice device = (GVDevice)gsimalloc(sizeof(GVIDevice));
	if( !device )
		return NULL;
	memset(device, 0, sizeof(GVIDevice));
	memcpy(&device->m_deviceID, &deviceID, sizeof(GVDeviceID));
	device->m_hardwareType = hardwareType;
	device->m_types = types;
	device->m_data = gsimalloc(dataSize);
	if( !device->m_data )
	{
		gsifree(device);
		return NULL;
	}
	memset(device->m_data, 0, dataSize);
	return device;
}

/** exe 0x10920380 */
static void gviFreeDevice(GVDevice device)
{
	gsifree(device->m_data);
	gsifree(device);
}

/** exe 0x109203A0 */
static void gviDeviceUnplugged(GVDevice device)
{
	if( device->m_unpluggedCallback )
	{
		device->m_unpluggedCallback(device);
		device->m_freeDevice(device);
	}
}

/** exe 0x109203D0 */
static DArray gviNewDeviceList(ArrayElementFreeFn elemFreeFn)
{
	return ArrayNew(sizeof(GVDevice), 2, elemFreeFn);
}

/** exe 0x109203F0 */
static void gviFreeDeviceList(DArray devices)
{
	ArrayFree(devices);
}

/** exe 0x10920410 */
static void gviAppendDeviceToList(DArray devices, GVDevice device)
{
	ArrayAppend(devices, &device);
}

/** exe 0x109204D0 */
static int gviGetNumDevices(DArray devices)
{
	return ArrayLength(devices);
}

/** exe 0x109204F0 */
static GVDevice gviGetDevice(DArray devices, int index)
{
	return *(GVDevice*)ArrayNth(devices, index);
}

/** exe 0x10920470 */
static int gviFindDeviceIndex(DArray devices, GVDevice device)
{
	const int len = gviGetNumDevices(devices);
	for( int i = 0; i < len; i++ )
	{
		if( device == gviGetDevice(devices, i) )
			return i;
	}
	return -1;
}

/** exe 0x10920430 */
static void gviDeleteDeviceFromList(DArray devices, GVDevice device)
{
	const int index = gviFindDeviceIndex(devices, device);
	if( index != -1 )
	{
		ArrayDeleteAt(devices, index);
	}
}

/*-----------------------------------------------------------------------------
	gvSpeex.c
-----------------------------------------------------------------------------*/

static SpeexBits GVISpeexBits;			// exe 0x1239A6B4
static float *GVISpeexBuffer;			// exe 0x1239A6D8
static void *GVISpeexEncoderState;		// exe 0x1239A6DC
static int GVISpeexSamplesPerFrame;		// exe 0x1239A6E0
static GVBool GVISpeexInitialized;		// exe 0x1239A6E4
static int GVISpeexEncodedFrameSize;	// exe 0x1239A6E8

/** exe 0x10921B80 */
static GVBool gviSpeexInitialize(int quality, int sampleRate)
{
	int rate;
	int bitsPerFrame;
	int samplesPerSecond;

	if( GVISpeexInitialized )
		return 0;

	if( sampleRate == 8000 )
	{
		GVISpeexEncoderState = speex_encoder_init(&speex_nb_mode);
	}
	else if( sampleRate == 16000 )
	{
		GVISpeexEncoderState = speex_encoder_init(&speex_wb_mode);
	}
	else
	{
		return 0;
	}
	if( !GVISpeexEncoderState )
		return 0;

	samplesPerSecond = sampleRate;
	speex_encoder_ctl(GVISpeexEncoderState, SPEEX_SET_SAMPLING_RATE, &samplesPerSecond);
	speex_encoder_ctl(GVISpeexEncoderState, SPEEX_GET_FRAME_SIZE, &GVISpeexSamplesPerFrame);
	speex_encoder_ctl(GVISpeexEncoderState, SPEEX_SET_QUALITY, &quality);

	speex_bits_init(&GVISpeexBits);

	speex_encoder_ctl(GVISpeexEncoderState, SPEEX_GET_BITRATE, &rate);
	bitsPerFrame = rate / (sampleRate / GVISpeexSamplesPerFrame);
	GVISpeexEncodedFrameSize = bitsPerFrame / 8;
	if( bitsPerFrame % 8 )
		GVISpeexEncodedFrameSize++;

	GVISpeexBuffer = (float*)gsimalloc(GVISpeexSamplesPerFrame * sizeof(float));

	GVISpeexInitialized = 1;
	return 1;
}

/** exe 0x10921CC0 */
static void gviSpeexCleanup()
{
	if( !GVISpeexInitialized )
		return;
	gsifree(GVISpeexBuffer);
	speex_encoder_destroy(GVISpeexEncoderState);
	GVISpeexEncoderState = NULL;
	speex_bits_destroy(&GVISpeexBits);
	GVISpeexInitialized = 0;
}

/** exe 0x10921D10 */
static int gviSpeexGetSamplesPerFrame()
{
	return GVISpeexSamplesPerFrame;
}

/** exe 0x10921D20 */
static int gviSpeexGetEncodedFrameSize()
{
	return GVISpeexEncodedFrameSize;
}

static int gviGetSampleRate();

/** exe 0x10921D30 */
static GVBool gviSpeexNewDecoder(GVDecoderData *data)
{
	void *decoder;
	int perceptualEnhancement = 1;

	if( gviGetSampleRate() == 8000 )
	{
		decoder = speex_decoder_init(&speex_nb_mode);
	}
	else if( gviGetSampleRate() == 16000 )
	{
		decoder = speex_decoder_init(&speex_wb_mode);
	}
	else
	{
		return 0;
	}
	if( !decoder )
		return 0;

	speex_decoder_ctl(decoder, SPEEX_SET_ENH, &perceptualEnhancement);

	*data = decoder;
	return 1;
}

/** exe 0x10921DB0 */
static void gviSpeexFreeDecoder(GVDecoderData data)
{
	speex_decoder_destroy(data);
}

/** exe 0x10921DD0 */
static void gviSpeexEncode(GVByte *out, const GVSample *in)
{
	for( int i = 0; i < GVISpeexSamplesPerFrame; i++ )
		GVISpeexBuffer[i] = in[i];

	speex_bits_reset(&GVISpeexBits);
	speex_encode(GVISpeexEncoderState, GVISpeexBuffer, &GVISpeexBits);
	speex_bits_write(&GVISpeexBits, (char*)out, GVISpeexEncodedFrameSize);
}

/** exe 0x10921E60 */
static void gviSpeexDecodeAdd(GVSample *out, const GVByte *in, GVDecoderData data)
{
	speex_bits_read_from(&GVISpeexBits, (char*)in, GVISpeexEncodedFrameSize);
	speex_decode(data, &GVISpeexBits, GVISpeexBuffer);
	for( int i = 0; i < GVISpeexSamplesPerFrame; i++ )
		out[i] += (GVSample)(int)GVISpeexBuffer[i];
}

/** exe 0x10921EF0 */
static void gviSpeexDecodeSet(GVSample *out, const GVByte *in, GVDecoderData data)
{
	speex_bits_read_from(&GVISpeexBits, (char*)in, GVISpeexEncodedFrameSize);
	speex_decode(data, &GVISpeexBits, GVISpeexBuffer);
	for( int i = 0; i < GVISpeexSamplesPerFrame; i++ )
		out[i] = (GVSample)(int)GVISpeexBuffer[i];
}

/*-----------------------------------------------------------------------------
	gvFrame.c
-----------------------------------------------------------------------------*/

/** gvFrame.h GVIPendingFrame: 12 bytes (the frame data starts at +8) */
struct GVIPendingFrame
{
	GVFrameStamp m_frameStamp;		// +0
	GVIPendingFrame *m_next;		// +4
	GVByte m_frame[4];				// +8 (really GVIEncodedFrameSize bytes)
};

#define GVI_PREALLOCATED_FRAMES 200

static GVIPendingFrame *GVIAvailableFrames;		// exe 0x1239A58C

/** exe 0x1091F980: a > b in frame stamp (wrap-around) order */
static GVBool gviIsFrameStampGT(GVFrameStamp a, GVFrameStamp b)
{
	return (GVFrameStamp)(b - a) > 0x7FFF;
}

/** exe 0x1091F9A0: a >= b in frame stamp (wrap-around) order */
static GVBool gviIsFrameStampGTE(GVFrameStamp a, GVFrameStamp b)
{
	return (GVFrameStamp)(b - a - 1) > 0x7FFF;
}

/** exe 0x1091FA10 */
static GVIPendingFrame *gviAllocateFrame()
{
	return (GVIPendingFrame*)gsimalloc(sizeof(GVIPendingFrame) + GVIEncodedFrameSize - 1);
}

/** exe 0x1091FAE0 */
static void gviFreeFrame(GVIPendingFrame *frame)
{
	gsifree(frame);
}

/** exe 0x1091F9C0 */
static void gviPutPendingFrame(GVIPendingFrame *frame)
{
	frame->m_next = GVIAvailableFrames;
	GVIAvailableFrames = frame;
}

/** exe 0x1091F9E0 */
static GVIPendingFrame *gviGetNewFrame()
{
	if( !GVIAvailableFrames )
		return gviAllocateFrame();
	GVIPendingFrame *frame = GVIAvailableFrames;
	GVIAvailableFrames = frame->m_next;
	return frame;
}

/** exe 0x1091FAA0 */
static void gviFramesCleanup()
{
	while( GVIAvailableFrames )
	{
		GVIPendingFrame *next = GVIAvailableFrames->m_next;
		gviFreeFrame(GVIAvailableFrames);
		GVIAvailableFrames = next;
	}
}

/** exe 0x1091FA30 */
static void gviFramesStartup()
{
	if( GVIAvailableFrames )
		gviFramesCleanup();
	GVIAvailableFrames = NULL;
	for( int i = 0; i < GVI_PREALLOCATED_FRAMES; i++ )
	{
		GVIPendingFrame *frame = gviAllocateFrame();
		if( !frame )
			break;
		frame->m_next = GVIAvailableFrames;
		GVIAvailableFrames = frame;
	}
}

/*-----------------------------------------------------------------------------
	gvCodec.c
-----------------------------------------------------------------------------*/

/** exe 0x1091F850 */
static void gviSetSampleRate(int sampleRate)
{
	GVISampleRate = sampleRate;
	GVIBytesPerSecond = sampleRate * 2;
}

/** exe 0x1091F870 */
static int gviGetSampleRate()
{
	return GVISampleRate;
}

/** exe 0x1091F800 */
static void gviSetCustomCodec(const GVCustomCodecInfo *info)
{
	memcpy(&GVICodec, info, sizeof(GVCustomCodecInfo));
	GVISamplesPerFrame = info->m_samplesPerFrame;
	GVIEncodedFrameSize = info->m_encodedFrameSize;
	GVIBytesPerFrame = GVISamplesPerFrame * 2;
	gviFramesStartup();
}

/** exe 0x1091F700 */
static void gviRawEncode(GVByte *out, const GVSample *in)
{
	GVSample *o = (GVSample*)out;
	for( int i = 0; i < GVISamplesPerFrame; i++ )
		o[i] = htons(in[i]);
}

/** exe 0x1091F750 */
static void gviRawDecodeAdd(GVSample *out, const GVByte *in, GVDecoderData data)
{
	const GVSample *s = (const GVSample*)in;
	for( int i = 0; i < GVISamplesPerFrame; i++ )
		out[i] = (GVSample)(ntohs(s[i]) + out[i]);
}

/** exe 0x1091F7B0 */
static void gviRawDecodeSet(GVSample *out, const GVByte *in, GVDecoderData data)
{
	const GVSample *s = (const GVSample*)in;
	for( int i = 0; i < GVISamplesPerFrame; i++ )
		out[i] = ntohs(s[i]);
}

/** exe 0x1091F680 */
static void gviSetRawCodec()
{
	GVCustomCodecInfo info;
	memset(&info, 0, sizeof(GVCustomCodecInfo));
	if( GVISampleRate == 8000 )
		info.m_samplesPerFrame = 160;
	else if( GVISampleRate == 16000 )
		info.m_samplesPerFrame = 320;
	info.m_encodedFrameSize = info.m_samplesPerFrame * 2;
	info.m_newDecoderCallback = NULL;
	info.m_freeDecoderCallback = NULL;
	info.m_encodeCallback = gviRawEncode;
	info.m_decodeAddCallback = gviRawDecodeAdd;
	info.m_decodeSetCallback = gviRawDecodeSet;
	gviSetCustomCodec(&info);
}

/** exe 0x1091F5C0 */
static GVBool gviSetInternalCodec(int codec)
{
	GVCustomCodecInfo info;
	int quality;

	switch( codec )
	{
	case GVCodecSuperHighQuality:	quality = 10;	break;
	case GVCodecHighQuality:		quality = 7;	break;
	case GVCodecAverage:			quality = 4;	break;
	case GVCodecLowBandwidth:		quality = 2;	break;
	case GVCodecSuperLowBandwidth:	quality = 1;	break;
	default:
		return 0;
	}

	if( !gviSpeexInitialize(quality, GVISampleRate) )
		return 0;

	info.m_samplesPerFrame = gviSpeexGetSamplesPerFrame();
	info.m_encodedFrameSize = gviSpeexGetEncodedFrameSize();
	info.m_newDecoderCallback = gviSpeexNewDecoder;
	info.m_freeDecoderCallback = gviSpeexFreeDecoder;
	info.m_encodeCallback = gviSpeexEncode;
	info.m_decodeAddCallback = gviSpeexDecodeAdd;
	info.m_decodeSetCallback = gviSpeexDecodeSet;

	gviSetCustomCodec(&info);
	return 1;
}

/** exe 0x1091F540 */
static void gviCleanupCodec()
{
	gviSpeexCleanup();
}

/** exe 0x1091F500 */
static void gviCodecsInitialize()
{
	gviSetSampleRate(8000);
	GVICodecInitialized = 0;
}

/** exe 0x1091F520 */
static void gviCodecsCleanup()
{
	if( GVICodecInitialized )
	{
		gviCleanupCodec();
		GVICodecInitialized = 0;
	}
}

/** exe 0x1091F550 */
static GVBool gviSetCodec(int codec)
{
	if( GVICodecInitialized )
	{
		gviCleanupCodec();
		GVICodecInitialized = 0;
	}

	if( codec == GVCodecRaw )
	{
		gviSetRawCodec();
		GVIRawCodec = 1;
		return 1;
	}

	GVIRawCodec = 0;
	if( !gviSetInternalCodec(codec) )
		return 0;
	GVICodecInitialized = 1;
	return 1;
}

/** exe 0x1091F880 */
static GVBool gviNewDecoder(GVDecoderData *data)
{
	if( GVICodec.m_newDecoderCallback )
		return GVICodec.m_newDecoderCallback(data);
	*data = NULL;
	return 1;
}

/** exe 0x1091F8B0 */
static void gviFreeDecoder(GVDecoderData data)
{
	if( GVICodec.m_freeDecoderCallback )
		GVICodec.m_freeDecoderCallback(data);
}

/** exe 0x1091F8D0 */
static void gviEncode(GVByte *out, const GVSample *in)
{
	GVICodec.m_encodeCallback(out, in);
}

/** exe 0x1091F8F0 */
static void gviDecodeAdd(GVSample *out, const GVByte *in, GVDecoderData data)
{
	GVICodec.m_decodeAddCallback(out, in, data);
}

/*-----------------------------------------------------------------------------
	gvSource.c
-----------------------------------------------------------------------------*/

#define GVI_MAX_SOURCES 8

/** gvSource.c GVISource: 36 bytes */
struct GVISource
{
	GVBool m_inUse;							// +0
	GVSource m_source;						// +4
	GVBool m_isTalking;						// +8
	GVFrameStamp m_finishedTalkingTime;		// +12
	GVFrameStamp m_clockOffset;				// +14
	float m_clockOffsetAverage;				// +16
	GVDecoderData m_decoderData;			// +20
	GVIPendingFrame m_frameHead;			// +24 (only m_frameStamp/m_next are used)
};

/** 288 bytes (exe 0x1091ECA0 allocates 0x120) */
typedef GVISource GVISourceList[GVI_MAX_SOURCES];

static int GVISynchronizationDelay;		// exe 0x1239A564 (frames, from 200 ms)

/** exe 0x1091ECA0 */
static GVISource *gviNewSourceList()
{
	if( !GVISynchronizationDelay )
	{
		GVISynchronizationDelay = gviRoundUpToNearestMultiple(gviMultiplyByBytesPerMillisecond(200), GVIBytesPerFrame) / GVIBytesPerFrame;
	}
	GVISource *sourceList = (GVISource*)gsimalloc(sizeof(GVISourceList));
	if( sourceList )
		memset(sourceList, 0, sizeof(GVISourceList));
	return sourceList;
}

/** exe 0x1091ED80 */
static void gviFreeSource(GVISource *source)
{
	GVIPendingFrame *frame = source->m_frameHead.m_next;
	if( !source->m_inUse )
		return;
	while( frame )
	{
		GVIPendingFrame *next = frame->m_next;
		gviPutPendingFrame(frame);
		frame = next;
	}
	gviFreeDecoder(source->m_decoderData);
	source->m_inUse = 0;
}

/** exe 0x1091ED40 */
static void gviClearSourceList(GVISource *sourceList)
{
	for( int i = 0; i < GVI_MAX_SOURCES; i++ )
		gviFreeSource(&sourceList[i]);
}

/** exe 0x1091ED20 */
static void gviFreeSourceList(GVISource *sourceList)
{
	gviClearSourceList(sourceList);
	gsifree(sourceList);
}

/** exe 0x1091EE10 */
static GVISource *gviFindSourceInList(GVISource *sourceList, GVSource source)
{
	for( int i = 0; i < GVI_MAX_SOURCES; i++ )
	{
		if( sourceList[i].m_inUse && memcmp(&sourceList[i].m_source, &source, sizeof(GVSource)) == 0 )
			return &sourceList[i];
	}
	return NULL;
}

/** exe 0x1091EDE0 */
static GVBool gviIsSourceTalking(GVISource *sourceList, GVSource source)
{
	GVISource *s = gviFindSourceInList(sourceList, source);
	if( !s )
		return 0;
	return s->m_isTalking;
}

/** exe 0x1091EE70 */
static int gviListTalkingSources(GVISource *sourceList, GVSource sources[], int maxSources)
{
	int numTalking = 0;
	for( int i = 0; i < GVI_MAX_SOURCES; i++ )
	{
		GVISource *source = &sourceList[i];
		if( source->m_inUse && source->m_isTalking )
		{
			memcpy(&sources[numTalking++], &source->m_source, sizeof(GVSource));
			if( numTalking == maxSources )
				break;
		}
	}
	return numTalking;
}

/** exe 0x1091EEF0 */
void gvSetGlobalMute(GVBool mute)
{
	GVIGlobalMute = mute;
}

/** exe 0x1091EF00 */
GVBool gvGetGlobalMute()
{
	return GVIGlobalMute;
}

/** exe 0x1091F160 */
static GVISource *gviAddSourceToList(GVISource *sourceList, GVSource source)
{
	GVISource *s = NULL;
	for( int i = 0; i < GVI_MAX_SOURCES; i++ )
	{
		if( !sourceList[i].m_inUse )
		{
			s = &sourceList[i];
			break;
		}
		if( !s && !sourceList[i].m_frameHead.m_next )
			s = &sourceList[i];
	}
	if( !s )
		return NULL;

	if( s->m_inUse )
		gviFreeSource(s);

	if( !gviNewDecoder(&s->m_decoderData) )
		return NULL;

	s->m_inUse = 1;
	memcpy(&s->m_source, &source, sizeof(GVSource));
	s->m_clockOffset = 0;
	s->m_clockOffsetAverage = 0;
	s->m_isTalking = 0;
	s->m_finishedTalkingTime = 0;
	s->m_frameHead.m_next = NULL;
	return s;
}

/** exe 0x1091F260 */
static void gviAddPacketToSource(GVISource *source, GVFrameStamp frameStamp, const GVByte *packet, int len, GVBool mute)
{
	const int numFrames = len / GVIEncodedFrameSize;
	GVFrameStamp stamp = (GVFrameStamp)(source->m_clockOffset + frameStamp);
	const GVFrameStamp finishedTalkingTime = (GVFrameStamp)(numFrames + stamp);
	GVIPendingFrame *prev;

	if( gviIsFrameStampGT(finishedTalkingTime, source->m_finishedTalkingTime) )
		source->m_finishedTalkingTime = finishedTalkingTime;

	if( mute || GVIGlobalMute )
	{
		source->m_isTalking = 1;
		return;
	}

	/* find where the frames go (the list is kept sorted, duplicates are dropped) */
	for( prev = &source->m_frameHead; prev->m_next; prev = prev->m_next )
	{
		GVIPendingFrame *frame = prev->m_next;
		if( frame->m_frameStamp == stamp )
			return;
		if( gviIsFrameStampGT(frame->m_frameStamp, stamp) )
			break;
	}

	for( int i = 0; i < numFrames; i++ )
	{
		GVIPendingFrame *frame = gviGetNewFrame();
		if( !frame )
			break;
		frame->m_frameStamp = stamp;
		memcpy(frame->m_frame, packet, GVIEncodedFrameSize);
		frame->m_next = prev->m_next;
		prev->m_next = frame;
		stamp++;
		packet += GVIEncodedFrameSize;
		prev = frame;
	}
}

/** exe 0x1091EF10 */
static void gviAddPacketToSourceList(GVISource *sourceList, const GVByte *packet, int len, GVSource source,
									 GVFrameStamp frameStamp, GVBool mute, GVFrameStamp currentPlayClock)
{
	GVISource *s;
	const GVFrameStamp clockOffset = (GVFrameStamp)(GVISynchronizationDelay + currentPlayClock - frameStamp);

	s = gviFindSourceInList(sourceList, source);
	if( s )
	{
		int offset;
		GVFrameStamp diff;

		/* keep a running average of the clock offset, handling wrap-around */
		if( s->m_clockOffsetAverage > (float)clockOffset && gviIsFrameStampGT(clockOffset, (GVFrameStamp)(int)s->m_clockOffsetAverage) )
			offset = clockOffset + 0xFFFF;
		else if( (float)clockOffset > s->m_clockOffsetAverage && gviIsFrameStampGT((GVFrameStamp)(int)s->m_clockOffsetAverage, clockOffset) )
			offset = clockOffset - 0xFFFF;
		else
			offset = clockOffset;
		s->m_clockOffsetAverage = (float)(s->m_clockOffsetAverage * 0.96875 + offset * 0.03125);
		if( s->m_clockOffsetAverage >= 0 )
		{
			if( s->m_clockOffsetAverage >= 65535.0 )
				s->m_clockOffsetAverage = (float)(s->m_clockOffsetAverage - 65535.0);
		}
		else
		{
			s->m_clockOffsetAverage = (float)(s->m_clockOffsetAverage + 65535.0);
		}

		/* adjust the clock offset towards the average: drop a frame when too far ahead, wait one when behind */
		diff = (GVFrameStamp)(s->m_clockOffset - (int)s->m_clockOffsetAverage);
		if( gviIsFrameStampGT(diff, 10) )
		{
			s->m_clockOffset--;
			if( len == GVIEncodedFrameSize )
				return;
			packet += GVIEncodedFrameSize;
			len -= GVIEncodedFrameSize;
		}
		else if( gviIsFrameStampGT(65531, diff) )
		{
			s->m_clockOffset++;
		}

		/* drop it if it is already too late to play */
		if( gviIsFrameStampGT(currentPlayClock, (GVFrameStamp)(s->m_clockOffset + frameStamp)) )
			return;
	}
	else
	{
		s = gviAddSourceToList(sourceList, source);
		if( !s )
			return;
		s->m_clockOffset = clockOffset;
		s->m_clockOffsetAverage = (float)clockOffset;
		s->m_finishedTalkingTime = (GVFrameStamp)(s->m_clockOffset + frameStamp);
	}

	gviAddPacketToSource(s, frameStamp, packet, len, mute);
}

/** exe 0x1091F3B0 */
static GVBool gviWriteSourcesToBuffer(GVISource *sourceList, GVFrameStamp startTime, GVSample *sampleBuffer, int numFrames)
{
	const GVFrameStamp timeSliceEnd = (GVFrameStamp)(startTime + numFrames);
	GVBool result = 0;

	memset(sampleBuffer, 0, GVIBytesPerFrame * numFrames);

	for( int i = 0; i < GVI_MAX_SOURCES; i++ )
	{
		GVISource *source = &sourceList[i];
		if( !source->m_inUse )
			continue;

		while( source->m_frameHead.m_next )
		{
			GVIPendingFrame *frame = source->m_frameHead.m_next;
			if( gviIsFrameStampGTE(frame->m_frameStamp, timeSliceEnd) )
				break;
			if( gviIsFrameStampGTE(frame->m_frameStamp, startTime) )
			{
				gviDecodeAdd(sampleBuffer + GVISamplesPerFrame * (GVFrameStamp)(frame->m_frameStamp - startTime), frame->m_frame, source->m_decoderData);
				source->m_isTalking = 1;
				result = 1;
			}
			source->m_frameHead.m_next = frame->m_next;
			gviPutPendingFrame(frame);
		}

		if( !source->m_frameHead.m_next && gviIsFrameStampGTE(timeSliceEnd, source->m_finishedTalkingTime) )
			gviFreeSource(source);
	}
	return result;
}

/*-----------------------------------------------------------------------------
	gvDirectSound.c
-----------------------------------------------------------------------------*/

/** gvDirectSound.c GVIHardwareData: 80 bytes (exe gviNewDevice(.., 0x50)) */
struct GVIHardwareData
{
	GVBool m_playing;							// +0
	LPDIRECTSOUND m_playbackDirectSound;		// +4
	LPDIRECTSOUNDBUFFER m_playbackBuffer;		// +8
	DWORD m_playbackBufferSize;					// +12
	DWORD m_playbackLatency;					// +16 (half the buffer)
	DWORD m_playbackBufferPosition;				// +20
	GVFrameStamp m_playbackClock;				// +24
	GVISource *m_playbackSources;				// +28
	DWORD m_playbackLastThink;					// +32
	GVBool m_capturing;							// +36
	LPDIRECTSOUNDCAPTURE m_captureDirectSound;	// +40
	LPDIRECTSOUNDCAPTUREBUFFER m_captureBuffer;	// +44
	DWORD m_captureBufferSize;					// +48
	DWORD m_captureBufferPosition;				// +52
	GVScalar m_captureVolume;					// +56
	GVFrameStamp m_captureClock;				// +64
	GVScalar m_captureThreshold;				// +68
	GVFrameStamp m_captureLastCrossedThresholdTime;	// +76
};

static GVBool GVICOMInitialized;		// exe 0x1239A544
static HWND GVIHWnd;					// exe 0x1239A548
static DArray GVIDevices;				// exe 0x1239A54C
static WAVEFORMATEX GVIWaveFormat;		// exe 0x1239A550

/** exe 0x1091D760: DArray element free callback for the device list */
static void gviFreeArrayDevice(void *elem)
{
	GVDevice device = *(GVDevice*)elem;
	GVIHardwareData *data = (GVIHardwareData*)device->m_data;

	if( device->m_types == GV_PLAYBACK )
	{
		if( data->m_playbackSources )
			gviFreeSourceList(data->m_playbackSources);
		if( data->m_playbackBuffer )
			data->m_playbackBuffer->Release();
		if( data->m_playbackDirectSound )
			data->m_playbackDirectSound->Release();
	}
	else
	{
		if( data->m_captureBuffer )
		{
			data->m_captureBuffer->Stop();
			data->m_captureBuffer->Release();
		}
		if( data->m_captureDirectSound )
			data->m_captureDirectSound->Release();
	}

	gviFreeDevice(device);
}

/** exe 0x1091D6F0 */
static GVBool gviHardwareStartup(HWND hWnd)
{
	if( !hWnd )
	{
		hWnd = GetForegroundWindow();
		if( !hWnd )
			hWnd = GetDesktopWindow();
	}
	GVIHWnd = hWnd;

	GVIDevices = gviNewDeviceList(gviFreeArrayDevice);
	if( !GVIDevices )
		return 0;

	if( SUCCEEDED(CoInitialize(NULL)) )
		GVICOMInitialized = 1;

	return 1;
}

/** exe 0x1091D840 */
static void gviHardwareCleanup()
{
	if( GVIDevices )
	{
		gviFreeDeviceList(GVIDevices);
		GVIDevices = NULL;
	}
	if( GVICOMInitialized == 1 )
	{
		CoUninitialize();
		GVICOMInitialized = 0;
	}
}

/** exe 0x1091D910 */
static GVBool gviPlaybackDeviceThink(GVDevice device)
{
	GVIHardwareData *data = (GVIHardwareData*)device->m_data;
	DWORD playPosition;
	DWORD writePosition;
	DWORD newPosition;
	DWORD writeLength;
	DWORD oldPosition;
	DWORD now;
	int timePassed;
	int numFrames;
	LPVOID audioPtr1, audioPtr2;
	DWORD audioLen1, audioLen2;
	GVBool wroteToBuffer;

	if( !data->m_playing )
		return 1;

	if( FAILED(data->m_playbackBuffer->GetCurrentPosition(&playPosition, &writePosition)) )
		return 0;

	newPosition = gviRoundDownToNearestMultiple(playPosition, GVIBytesPerFrame);
	writeLength = (data->m_playbackBufferSize + newPosition - data->m_playbackBufferPosition) % data->m_playbackBufferSize;
	oldPosition = data->m_playbackBufferPosition;
	data->m_playbackBufferPosition = newPosition;

	/* if more time passed than the buffer covers, the play cursor wrapped: advance the clock by whole buffers */
	now = current_time();
	timePassed = now - data->m_playbackLastThink;
	data->m_playbackLastThink = now;
	timePassed -= gviDivideByBytesPerMillisecond(writeLength) + (playPosition - newPosition);
	if( timePassed >= gviDivideByBytesPerMillisecond(data->m_playbackLatency) )
	{
		const int bufferTime = gviDivideByBytesPerMillisecond(data->m_playbackBufferSize);
		const int numBuffers = gviRoundToNearestMultiple(timePassed, bufferTime) / bufferTime;
		data->m_playbackClock = (GVFrameStamp)(data->m_playbackClock + numBuffers * (data->m_playbackBufferSize / GVIBytesPerFrame));
	}

	if( !writeLength )
		return 1;

	if( FAILED(data->m_playbackBuffer->Lock(oldPosition, writeLength, &audioPtr1, &audioLen1, &audioPtr2, &audioLen2, 0)) )
		return 0;

	numFrames = audioLen1 / GVIBytesPerFrame;
	wroteToBuffer = gviWriteSourcesToBuffer(data->m_playbackSources, data->m_playbackClock, (GVSample*)audioPtr1, numFrames);
	if( !wroteToBuffer )
		memset(audioPtr1, 0, audioLen1);
	if( device->m_playbackFilterCallback )
	{
		for( int i = 0; i < numFrames; i++ )
			device->m_playbackFilterCallback(device, (GVSample*)audioPtr1 + GVISamplesPerFrame * i, (GVFrameStamp)(data->m_playbackClock + i));
	}
	data->m_playbackClock = (GVFrameStamp)(data->m_playbackClock + numFrames);

	if( audioPtr2 )
	{
		numFrames = audioLen2 / GVIBytesPerFrame;
		wroteToBuffer = gviWriteSourcesToBuffer(data->m_playbackSources, data->m_playbackClock, (GVSample*)audioPtr2, numFrames);
		if( !wroteToBuffer )
			memset(audioPtr2, 0, audioLen2);
		if( device->m_playbackFilterCallback )
		{
			for( int i = 0; i < numFrames; i++ )
				device->m_playbackFilterCallback(device, (GVSample*)audioPtr2 + GVISamplesPerFrame * i, (GVFrameStamp)(data->m_playbackClock + i));
		}
		data->m_playbackClock = (GVFrameStamp)(data->m_playbackClock + numFrames);
	}

	return SUCCEEDED(data->m_playbackBuffer->Unlock(audioPtr1, audioLen1, audioPtr2, audioLen2));
}

/** exe 0x1091D880 */
static void gviHardwareThink()
{
	if( !GVIDevices )
		return;
	for( int i = gviGetNumDevices(GVIDevices) - 1; i >= 0; i-- )
	{
		GVDevice device = gviGetDevice(GVIDevices, i);
		if( device->m_types == GV_PLAYBACK && !gviPlaybackDeviceThink(device) )
			gviDeviceUnplugged(device);
	}
}

/** exe 0x1091DD60: DirectSound(Capture)EnumerateW callback */
struct GVIEnumDevicesInfo
{
	GVDeviceInfo *m_devices;
	int m_maxDevices;
	int m_numDevices;
	GVBool m_enumeratingCapture;
};

static BOOL CALLBACK gviEnumDevicesCallback(LPGUID lpGuid, LPCWSTR lpcstrDescription, LPCWSTR lpcstrModule, LPVOID lpContext)
{
	GVIEnumDevicesInfo *info = (GVIEnumDevicesInfo*)lpContext;
	GVDeviceInfo *device;

	/* skip the primary device (NULL GUID) */
	if( !lpGuid )
		return TRUE;

	device = NULL;
	for( int i = 0; i < info->m_numDevices; i++ )
	{
		if( memcmp(&info->m_devices[i].m_id, lpGuid, sizeof(GVDeviceID)) == 0 )
			device = &info->m_devices[i];
	}
	if( !device )
	{
		device = &info->m_devices[info->m_numDevices++];
		memset(device, 0, sizeof(GVDeviceInfo));
		memcpy(&device->m_id, lpGuid, sizeof(GVDeviceID));
		wcsncpy(device->m_name, lpcstrDescription, GV_DEVICE_NAME_LEN);
		device->m_name[GV_DEVICE_NAME_LEN - 1] = 0;
	}
	device->m_deviceType = info->m_enumeratingCapture ? GV_CAPTURE : GV_PLAYBACK;
	device->m_hardwareType = GVHardwareDirectSound;

	return info->m_numDevices != info->m_maxDevices;
}

/** exe 0x1091DC30 */
static int gviHardwareListDevices(GVDeviceInfo devices[], int maxDevices, int types)
{
	GVIEnumDevicesInfo info;
	GUID defaultCaptureID;
	GUID defaultPlaybackID;

	if( maxDevices < 1 )
		return 0;

	info.m_devices = devices;
	info.m_maxDevices = maxDevices;
	info.m_numDevices = 0;

	if( types & GV_CAPTURE )
	{
		info.m_enumeratingCapture = 1;
		DirectSoundCaptureEnumerateW(gviEnumDevicesCallback, &info);
	}
	if( types & GV_PLAYBACK )
	{
		info.m_enumeratingCapture = 0;
		DirectSoundEnumerateW(gviEnumDevicesCallback, &info);
	}

	/* flag the default voice devices (exe 0x11CC9900 DSDEVID_DefaultVoiceCapture, 0x11CC9910 DSDEVID_DefaultVoicePlayback) */
	GetDeviceID(&DSDEVID_DefaultVoiceCapture, &defaultCaptureID);
	GetDeviceID(&DSDEVID_DefaultVoicePlayback, &defaultPlaybackID);
	for( int i = 0; i < info.m_numDevices; i++ )
	{
		if( memcmp(&devices[i].m_id, &defaultCaptureID, sizeof(GUID)) == 0 )
			devices[i].m_defaultDevice = GV_CAPTURE;
		else if( memcmp(&devices[i].m_id, &defaultPlaybackID, sizeof(GUID)) == 0 )
			devices[i].m_defaultDevice = GV_PLAYBACK;
	}

	return info.m_numDevices;
}

/** exe 0x1091EAC0 */
static GVBool gviInitPlaybackBuffer(GVIHardwareData *data)
{
	DSBUFFERDESC bufferDesc;

	if( FAILED(data->m_playbackDirectSound->SetCooperativeLevel(GVIHWnd, DSSCL_NORMAL)) )
		return 0;

	data->m_playbackBufferSize = gviMultiplyByBytesPerMillisecond(200);
	data->m_playbackBufferSize = gviRoundUpToNearestMultiple(data->m_playbackBufferSize, GVIBytesPerFrame * 2);
	data->m_playbackLatency = data->m_playbackBufferSize >> 1;

	memset(&bufferDesc, 0, sizeof(DSBUFFERDESC));
	bufferDesc.dwSize = sizeof(DSBUFFERDESC);	// 36
	bufferDesc.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_GLOBALFOCUS | DSBCAPS_CTRLVOLUME;	// 0x18080
	bufferDesc.dwBufferBytes = data->m_playbackBufferSize;
	bufferDesc.lpwfxFormat = &GVIWaveFormat;

	return SUCCEEDED(data->m_playbackDirectSound->CreateSoundBuffer(&bufferDesc, &data->m_playbackBuffer, NULL));
}

/** exe 0x1091EBC0 */
static GVBool gviInitCaptureBuffer(GVIHardwareData *data)
{
	DSCBUFFERDESC bufferDesc;

	data->m_captureBufferSize = gviMultiplyByBytesPerMillisecond(1000);
	data->m_captureBufferSize = gviRoundUpToNearestMultiple(data->m_captureBufferSize, GVIBytesPerFrame);

	memset(&bufferDesc, 0, sizeof(DSCBUFFERDESC));
	bufferDesc.dwSize = sizeof(DSCBUFFERDESC);	// 28
	bufferDesc.dwBufferBytes = data->m_captureBufferSize;
	bufferDesc.lpwfxFormat = &GVIWaveFormat;
	if( FAILED(data->m_captureDirectSound->CreateCaptureBuffer(&bufferDesc, &data->m_captureBuffer, NULL)) )
		return 0;

	if( SUCCEEDED(data->m_captureBuffer->Start(DSCBSTART_LOOPING)) )
		return 1;

	data->m_captureBuffer->Release();
	data->m_captureBuffer = NULL;
	return 0;
}

/** exe 0x1091E140 */
static void gviHardwareFreeDevice(GVDevice device)
{
	gviDeleteDeviceFromList(GVIDevices, device);
}

/** exe 0x1091E1A0 */
static GVBool gviStartPlaybackDevice(GVIHardwareData *data)
{
	LPVOID audioPtr1, audioPtr2;
	DWORD audioLen1, audioLen2;
	HRESULT result;

	data->m_playbackBuffer->Stop();

	if( FAILED(data->m_playbackBuffer->Lock(0, 0, &audioPtr1, &audioLen1, &audioPtr2, &audioLen2, DSBLOCK_ENTIREBUFFER)) )
		return 0;
	memset(audioPtr1, 0, audioLen1);
	if( FAILED(data->m_playbackBuffer->Unlock(audioPtr1, audioLen1, audioPtr2, audioLen2)) )
		return 0;
	if( FAILED(data->m_playbackBuffer->SetCurrentPosition(0)) )
		return 0;
	result = data->m_playbackBuffer->Play(0, 0, DSBPLAY_LOOPING);
	if( FAILED(result) )
		return 0;

	data->m_playbackClock = 0;
	data->m_playbackLastThink = current_time();
	data->m_playing = 1;
	return 1;
}

/** exe 0x1091E2B0 */
static GVBool gviStartCaptureDevice(GVIHardwareData *data)
{
	data->m_capturing = 1;
	return 1;
}

/** exe 0x1091E160 */
static GVBool gviHardwareStartDevice(GVDevice device, int type)
{
	GVIHardwareData *data = (GVIHardwareData*)device->m_data;
	if( type == GV_PLAYBACK )
		return gviStartPlaybackDevice(data);
	return gviStartCaptureDevice(data);
}

/** exe 0x1091E310 */
static void gviStopPlaybackDevice(GVIHardwareData *data)
{
	data->m_playbackBuffer->Stop();
	data->m_playing = 0;
	gviClearSourceList(data->m_playbackSources);
}

/** exe 0x1091E350 */
static void gviStopCaptureDevice(GVIHardwareData *data)
{
	data->m_capturing = 0;
}

/** exe 0x1091E2D0 */
static void gviHardwareStopDevice(GVDevice device, int type)
{
	GVIHardwareData *data = (GVIHardwareData*)device->m_data;
	if( type == GV_PLAYBACK )
		gviStopPlaybackDevice(data);
	else
		gviStopCaptureDevice(data);
}

/** exe 0x1091E3B0 */
static GVBool gviIsPlaybackDeviceStarted(GVIHardwareData *data)
{
	DWORD status;
	if( FAILED(data->m_playbackBuffer->GetStatus(&status)) )
		return 0;
	return (status & DSBSTATUS_PLAYING) != 0;
}

/** exe 0x1091E370 */
static GVBool gviHardwareIsDeviceStarted(GVDevice device, int type)
{
	GVIHardwareData *data = (GVIHardwareData*)device->m_data;
	if( type == GV_PLAYBACK )
		return gviIsPlaybackDeviceStarted(data);
	return data->m_capturing;	// exe 0x1091E3F0
}

/** exe 0x1091E450 */
static void gviSetPlaybackDeviceVolume(GVIHardwareData *data, GVScalar volume)
{
	if( volume == 0 )
	{
		data->m_playbackBuffer->SetVolume(DSBVOLUME_MIN);	// -10000
		return;
	}
	const LONG attenuation = (LONG)(log(volume) * 2000);
	data->m_playbackBuffer->SetVolume(attenuation);
}

/** exe 0x1091E400 */
static void gviHardwareSetDeviceVolume(GVDevice device, int type, GVScalar volume)
{
	GVIHardwareData *data = (GVIHardwareData*)device->m_data;
	if( type == GV_PLAYBACK )
		gviSetPlaybackDeviceVolume(data, volume);
	else
		data->m_captureVolume = volume;	// exe 0x1091E4B0
}

/** exe 0x1091E500 */
static GVScalar gviGetPlaybackDeviceVolume(GVIHardwareData *data)
{
	LONG volume;
	if( FAILED(data->m_playbackBuffer->GetVolume(&volume)) )
		return 0;
	return exp(volume / 2000.0);
}

/** exe 0x1091E4C0 */
static GVScalar gviHardwareGetDeviceVolume(GVDevice device, int type)
{
	GVIHardwareData *data = (GVIHardwareData*)device->m_data;
	if( type == GV_PLAYBACK )
		return gviGetPlaybackDeviceVolume(data);
	return data->m_captureVolume;	// exe 0x1091E550
}

/** exe 0x1091E560 */
static void gviHardwareSetCaptureThreshold(GVDevice device, GVScalar threshold)
{
	((GVIHardwareData*)device->m_data)->m_captureThreshold = threshold;
}

/** exe 0x1091E580 */
static GVScalar gviHardwareGetCaptureThreshold(GVDevice device)
{
	return ((GVIHardwareData*)device->m_data)->m_captureThreshold;
}

/** exe 0x1091E5A0 */
static int gviHardwareGetAvailableCaptureBytes(GVDevice device)
{
	GVIHardwareData *data = (GVIHardwareData*)device->m_data;
	DWORD readPosition;

	if( FAILED(data->m_captureBuffer->GetCurrentPosition(NULL, &readPosition)) )
	{
		gviDeviceUnplugged(device);
		return 0;
	}

	const DWORD bytes = (data->m_captureBufferSize + readPosition - data->m_captureBufferPosition) % data->m_captureBufferSize;
	return GVIEncodedFrameSize * (bytes / GVIBytesPerFrame);
}

/** exe 0x1091E620 */
static GVBool gviHardwareCapturePacket(GVDevice device, GVByte *packet, int *len, GVFrameStamp *frameStamp, GVScalar *volume)
{
	GVIHardwareData *data = (GVIHardwareData*)device->m_data;
	DWORD readPosition;
	LPVOID audioPtr1, audioPtr2;
	DWORD audioLen1, audioLen2;
	int numFramesAvailable;
	int numFrames;
	int lockLength;
	GVBool overThreshold = 0;
	const int maxLen = *len;

	*len = 0;
	if( volume )
		*volume = 0;

	if( FAILED(data->m_captureBuffer->GetCurrentPosition(NULL, &readPosition)) )
	{
		gviDeviceUnplugged(device);
		return 0;
	}

	numFramesAvailable = (data->m_captureBufferSize + readPosition - data->m_captureBufferPosition) % data->m_captureBufferSize / GVIBytesPerFrame;
	numFrames = maxLen / GVIEncodedFrameSize;
	if( numFramesAvailable < numFrames )
		numFrames = numFramesAvailable;
	if( !numFrames )
		return 0;

	lockLength = GVIBytesPerFrame * numFrames;

	if( data->m_capturing )
	{
		if( FAILED(data->m_captureBuffer->Lock(data->m_captureBufferPosition, lockLength, &audioPtr1, &audioLen1, &audioPtr2, &audioLen2, 0)) )
		{
			gviDeviceUnplugged(device);
			return 0;
		}

		if( volume )
		{
			const GVScalar volume1 = gviGetSamplesVolume((GVSample*)audioPtr1, audioLen1 >> 1);
			const GVScalar volume2 = gviGetSamplesVolume((GVSample*)audioPtr2, audioLen2 >> 1);
			*volume = volume1 > volume2 ? volume1 : volume2;
			overThreshold = *volume >= data->m_captureThreshold;
		}
		else
		{
			overThreshold = gviIsOverThreshold((GVSample*)audioPtr1, audioLen1 >> 1, data->m_captureThreshold);
			if( !overThreshold && audioPtr2 )
				overThreshold = gviIsOverThreshold((GVSample*)audioPtr2, audioLen2 >> 1, data->m_captureThreshold);
		}

		/* keep sending for 20 frames after the voice drops below the threshold */
		if( overThreshold )
			data->m_captureLastCrossedThresholdTime = data->m_captureClock;
		else
			overThreshold = (GVFrameStamp)(data->m_captureClock - data->m_captureLastCrossedThresholdTime) < 20;

		if( overThreshold )
		{
			GVSample *samplePtr = (GVSample*)audioPtr1;
			DWORD bytesLeft = audioLen1;

			*frameStamp = data->m_captureClock;
			for( int i = 0; i < numFrames; i++ )
			{
				if( data->m_captureVolume < 1.0 )
				{
					for( int j = 0; j < GVISamplesPerFrame; j++ )
						samplePtr[j] = (GVSample)(int)(samplePtr[j] * data->m_captureVolume);
				}
				if( device->m_captureFilterCallback )
					device->m_captureFilterCallback(device, samplePtr, (GVFrameStamp)(i + data->m_captureClock));

				gviEncode(packet + GVIEncodedFrameSize * i, samplePtr);

				if( bytesLeft > (DWORD)GVIBytesPerFrame )
				{
					samplePtr += GVISamplesPerFrame;
					bytesLeft -= GVIBytesPerFrame;
				}
				else
				{
					samplePtr = (GVSample*)audioPtr2;
					bytesLeft = audioLen2;
				}
			}
		}

		if( FAILED(data->m_captureBuffer->Unlock(audioPtr1, audioLen1, audioPtr2, audioLen2)) )
		{
			gviDeviceUnplugged(device);
			return 0;
		}
	}

	data->m_captureBufferPosition += lockLength;
	data->m_captureBufferPosition %= data->m_captureBufferSize;
	data->m_captureClock = (GVFrameStamp)(data->m_captureClock + numFrames);
	*len = GVIEncodedFrameSize * numFrames;

	return overThreshold != 0;
}

/** exe 0x1091EA00 */
static void gviHardwarePlayPacket(GVDevice device, const GVByte *packet, int len, GVSource source, GVFrameStamp frameStamp, GVBool mute)
{
	GVIHardwareData *data = (GVIHardwareData*)device->m_data;
	if( data->m_playing )
		gviAddPacketToSourceList(data->m_playbackSources, packet, len, source, frameStamp, mute, data->m_playbackClock);
}

/** exe 0x1091EA50 */
static GVBool gviHardwareIsSourceTalking(GVDevice device, GVSource source)
{
	GVIHardwareData *data = (GVIHardwareData*)device->m_data;
	if( !data->m_playing )
		return 0;
	return gviIsSourceTalking(data->m_playbackSources, source);
}

/** exe 0x1091EA80 */
static int gviHardwareListTalkingSources(GVDevice device, GVSource sources[], int maxSources)
{
	GVIHardwareData *data = (GVIHardwareData*)device->m_data;
	if( !data->m_playing )
		return 0;
	return gviListTalkingSources(data->m_playbackSources, sources, maxSources);
}

/** exe 0x1091DE90 */
static GVDevice gviHardwareNewDevice(GVDeviceID deviceID, int type)
{
	GVDevice device;
	GVIHardwareData *data;

	if( type != GV_PLAYBACK && type != GV_CAPTURE )
		return NULL;

	/* the format the device uses */
	memset(&GVIWaveFormat, 0, sizeof(WAVEFORMATEX));
	GVIWaveFormat.wFormatTag = WAVE_FORMAT_PCM;
	GVIWaveFormat.nChannels = 1;
	GVIWaveFormat.nSamplesPerSec = GVISampleRate;
	GVIWaveFormat.wBitsPerSample = 16;
	GVIWaveFormat.nBlockAlign = (WORD)((GVIWaveFormat.wBitsPerSample * GVIWaveFormat.nChannels) / 8);
	GVIWaveFormat.nAvgBytesPerSec = GVIWaveFormat.nSamplesPerSec * GVIWaveFormat.nBlockAlign;

	device = gviNewDevice(deviceID, GVHardwareDirectSound, type, sizeof(GVIHardwareData));
	if( !device )
		return NULL;

	data = (GVIHardwareData*)device->m_data;
	device->m_freeDevice = gviHardwareFreeDevice;
	device->m_startDevice = gviHardwareStartDevice;
	device->m_stopDevice = gviHardwareStopDevice;
	device->m_isDeviceStarted = gviHardwareIsDeviceStarted;
	device->m_setDeviceVolume = gviHardwareSetDeviceVolume;
	device->m_getDeviceVolume = gviHardwareGetDeviceVolume;
	device->m_setCaptureThreshold = gviHardwareSetCaptureThreshold;
	device->m_getCaptureThreshold = gviHardwareGetCaptureThreshold;
	device->m_getAvailableCaptureBytes = gviHardwareGetAvailableCaptureBytes;
	device->m_capturePacket = gviHardwareCapturePacket;
	device->m_playPacket = gviHardwarePlayPacket;
	device->m_isSourceTalking = gviHardwareIsSourceTalking;
	device->m_listTalkingSources = gviHardwareListTalkingSources;

	if( type == GV_PLAYBACK )
	{
		data->m_playbackSources = gviNewSourceList();
		if( !data->m_playbackSources )
		{
			gviFreeDevice(device);
			return NULL;
		}
		if( FAILED(DirectSoundCreate(&deviceID, &data->m_playbackDirectSound, NULL)) )
		{
			gviFreeSourceList(data->m_playbackSources);
			gviFreeDevice(device);
			return NULL;
		}
		if( !gviInitPlaybackBuffer(data) )
		{
			gviFreeSourceList(data->m_playbackSources);
			data->m_playbackDirectSound->Release();
			gviFreeDevice(device);
			return NULL;
		}
	}
	else if( type == GV_CAPTURE )
	{
		if( FAILED(DirectSoundCaptureCreate(&deviceID, &data->m_captureDirectSound, NULL)) )
		{
			gviFreeDevice(device);
			return NULL;
		}
		if( !gviInitCaptureBuffer(data) )
		{
			data->m_captureDirectSound->Release();
			gviFreeDevice(device);
			return NULL;
		}
		data->m_captureVolume = 1.0;
		data->m_captureClock = 0;
		data->m_captureLastCrossedThresholdTime = (GVFrameStamp)(data->m_captureClock - 21);
	}

	gviAppendDeviceToList(GVIDevices, device);
	return device;
}

/*-----------------------------------------------------------------------------
	gvMain.c
-----------------------------------------------------------------------------*/

/** exe 0x1091D0E0 */
GVBool gvStartup(HWND hWnd)
{
	gviCodecsInitialize();
	gvSetGlobalMute(0);
	return gviHardwareStartup(hWnd) != 0;
}

/** exe 0x1091D110 */
void gvCleanup()
{
	gviHardwareCleanup();
	gviCodecsCleanup();
	gviFramesCleanup();
}

/** exe 0x1091D130 */
void gvThink()
{
	gviHardwareThink();
}

/** exe 0x1091D140 */
GVBool gvSetCodec(int codec)
{
	return gviSetCodec(codec);
}

/** exe 0x1091D180 */
void gvGetCodecInfo(int *samplesPerFrame, int *encodedFrameSize, int *bitsPerSecond)
{
	if( samplesPerFrame )
		*samplesPerFrame = GVISamplesPerFrame;
	if( encodedFrameSize )
		*encodedFrameSize = GVIEncodedFrameSize;
	if( bitsPerSecond )
		*bitsPerSecond = (GVIEncodedFrameSize * 8 * GVIBytesPerSecond) / GVIBytesPerFrame;
}

/** exe 0x1091D1D0 */
void gvSetSampleRate(int sampleRate)
{
	gviSetSampleRate(sampleRate);
}

/** exe 0x1091D200 */
int gvListDevices(GVDeviceInfo devices[], int maxDevices, int types)
{
	return gviHardwareListDevices(devices, maxDevices, types);
}

/** exe 0x1091D220 */
GVDevice gvNewDevice(GVDeviceID deviceID, int type)
{
	return gviHardwareNewDevice(deviceID, type);
}

/** exe 0x1091D250 */
void gvFreeDevice(GVDevice device)
{
	device->m_freeDevice(device);
}

/** exe 0x1091D270 */
GVBool gvStartDevice(GVDevice device, int type)
{
	return device->m_startDevice(device, type);
}

/** exe 0x1091D290 */
void gvStopDevice(GVDevice device, int type)
{
	device->m_stopDevice(device, type);
}

/** exe 0x1091D2B0 */
GVBool gvIsDeviceStarted(GVDevice device, int type)
{
	return device->m_isDeviceStarted(device, type);
}

/** exe 0x1091D2D0 */
void gvSetDeviceVolume(GVDevice device, int type, GVScalar volume)
{
	volume = volume > 0 ? volume : 0;
	volume = volume < 1 ? volume : 1;
	device->m_setDeviceVolume(device, type, volume);
}

/** exe 0x1091D360 */
void gvSetFilter(GVDevice device, int type, gvFilterCallback callback)
{
	if( type & GV_CAPTURE )
		device->m_captureFilterCallback = callback;
	if( type & GV_PLAYBACK )
		device->m_playbackFilterCallback = callback;
}

/** exe 0x1091D390 */
GVBool gvCapturePacket(GVDevice device, GVByte *packet, int *len, GVFrameStamp *frameStamp, GVScalar *volume)
{
	return device->m_capturePacket(device, packet, len, frameStamp, volume);
}

/** exe 0x1091D3C0 */
int gvGetAvailableCaptureBytes(GVDevice device)
{
	return device->m_getAvailableCaptureBytes(device);
}

/** exe 0x1091D3E0 */
void gvSetCaptureThreshold(GVDevice device, GVScalar threshold)
{
	device->m_setCaptureThreshold(device, threshold);
}

/** exe 0x1091D400 */
GVScalar gvGetCaptureThreshold(GVDevice device)
{
	return device->m_getCaptureThreshold(device);
}

/** exe 0x1091D520 */
void gvPlayPacket(GVDevice device, const GVByte *packet, int len, GVSource source, GVFrameStamp frameStamp, GVBool mute)
{
	device->m_playPacket(device, packet, len, source, frameStamp, mute);
}

/** exe 0x1091D550 */
GVBool gvIsSourceTalking(GVDevice device, GVSource source)
{
	return device->m_isSourceTalking(device, source);
}

}	// namespace HuxGV
