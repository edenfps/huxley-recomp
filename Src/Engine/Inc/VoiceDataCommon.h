/**
 * VoiceDataCommon.h: voice packet types shared by the net layer (UVoiceChannel, UNetDriver) and the online subsystems.
 *
 * Reconstructed from the Huxley 3240 exe (assert text "d:\...\Engine\Inc\VoiceDataCommon.h", lines 82 and 94).
 * FVoicePacket is 108 bytes: Sender 0, Buffer 4..103, Length 104, RefCount 106, bShouldUseRefCount 107.
 * GVoiceData is the exe global at 0x123DB110: four local talker packets (0x1B0 bytes) followed by the remote packet list (0x123DB2C0).
 */

#ifndef _VOICE_DATA_COMMON_H
#define _VOICE_DATA_COMMON_H

#if WITH_UE3_NETWORKING

/** Maximum bytes of voice data a packet holds (exe: 100) */
#define MAX_VOICE_DATA_SIZE 100
/** The exe's voice state keeps four local talker slots */
#define MAX_LOCAL_VOICE_TALKERS 4

/** Selects the constructors that create a reference counted packet */
enum EVoicePacketRefCounted
{
	VoicePacketRefCounted
};

/** Defines the data involved in a voice packet */
struct FVoicePacket
{
	/** The unique id of the talker sending the data */
	FUniqueNetId Sender;
	/** The data that is to be sent/processed */
	BYTE Buffer[MAX_VOICE_DATA_SIZE];
	/** The current amount of space used in the buffer for this packet */
	WORD Length;
	/** Number of references outstanding to this object */
	BYTE RefCount;
	/** Determines whether this packet is ref counted or not (not UBOOL for packing reasons) */
	BYTE bShouldUseRefCount;

private:
	/** Hidden so that only DecRef() and FVoiceData can delete this object */
	~FVoicePacket()
	{
	}

	friend struct FVoiceData;

public:
	/** Zeroing constructor used by the global local talker packets (exe 0x10AFC600) */
	FVoicePacket(void) :
		Length(0),
		RefCount(0),
		bShouldUseRefCount(0)
	{
		appMemzero(&Sender,sizeof(Sender));
	}

	/** Creates an empty, ref counted packet with one reference (UVoiceChannel::ReceivedBunch inlines this) */
	FVoicePacket(EVoicePacketRefCounted) :
		Length(0),
		RefCount(1),
		bShouldUseRefCount(1)
	{
		// PORT3240: retail 0x10efccbc (VoiceDataCommon.h:72)
		check(RefCount < 255 && RefCount > 0);
		appMemzero(&Sender,sizeof(Sender));
	}

	/** Creates a ref counted copy (one reference) of a local talker's packet (UNetDriver::ProcessLocalServerVoicePackets) */
	FVoicePacket(const FVoicePacket& Other,EVoicePacketRefCounted) :
		Sender(Other.Sender),
		Length(Other.Length),
		RefCount(1),
		bShouldUseRefCount(1)
	{
		// PORT3240: retail 0x10afc661 (VoiceDataCommon.h:72)
		check(RefCount < 255 && RefCount > 0);
		appMemcpy(Buffer,Other.Buffer,Other.Length);
	}

	/** Increments the ref count (exe 0x10F01670 tail, VoiceDataCommon.h:82) */
	FORCEINLINE void AddRef(void)
	{
		check(RefCount < 255);
		if (bShouldUseRefCount)
		{
			RefCount++;
		}
	}

	/** Decrements the ref count and deletes the object if needed (VoiceDataCommon.h:94, exe 0x10919490) */
	FORCEINLINE void DecRef(void)
	{
		check(RefCount > 0 && bShouldUseRefCount);
		if (bShouldUseRefCount && --RefCount == 0)
		{
			delete this;
		}
	}
};

/** Holds the global voice packet data state */
struct FVoiceData
{
	/** Data used by the local talkers before sent */
	FVoicePacket LocalPackets[MAX_LOCAL_VOICE_TALKERS];
	/** Holds the set of received packets that need to be processed by the voice engine */
	TArray<FVoicePacket*> RemotePackets;
};

/** The global voice state (defined in UnChan.cpp) */
extern FVoiceData GVoiceData;

#endif	//#if WITH_UE3_NETWORKING

#endif	//#ifndef _VOICE_DATA_COMMON_H
