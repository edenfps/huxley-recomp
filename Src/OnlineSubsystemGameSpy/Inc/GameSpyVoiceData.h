/**
 * Shared voice packet state used by UOnlineSubsystemGameSpy.
 *
 * In the 3240 exe these live in Engine\Inc\VoiceDataCommon.h (assert text "d:\...\Engine\Inc\VoiceDataCommon.h:94"); the
 * reference 2007 tree only has the XHV/XUID flavour in OnlineSubsystemLive/Inc/UnNetLive.h. Until the Engine port adds
 * VoiceDataCommon.h this is a stand-in with the exe's layout (FVoicePacket is 108 bytes: Sender 0, Buffer 4..104,
 * Length 104, RefCount 106, bShouldUseRefCount 107; 4 LocalPackets then RemotePackets in the global at 0x123DB110).
 */
#if WITH_UE3_NETWORKING

#if defined(__has_include)
#if __has_include("VoiceDataCommon.h")
#include "VoiceDataCommon.h"
#define GAMESPY_ENGINE_HAS_VOICEDATACOMMON 1
#endif
#endif

#ifndef GAMESPY_ENGINE_HAS_VOICEDATACOMMON

/** Maximum bytes of voice data a packet holds (exe: 100) */
#define MAX_VOICE_DATA_SIZE 100
/** The exe's voice state keeps four local talker slots */
#define MAX_LOCAL_VOICE_TALKERS 4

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
	FVoicePacket(void) :
		Length(0),
		RefCount(0),
		bShouldUseRefCount(0)
	{
		appMemzero(&Sender,sizeof(Sender));
	}

	/** Decrements the ref count and deletes the object if needed (exe 0x10919490) */
	FORCEINLINE void DecRef(void)
	{
		check(RefCount > 0 && bShouldUseRefCount);
		if (bShouldUseRefCount && --RefCount == 0)
		{
			delete this;
		}
	}
};

/** Holds the global voice packet data state (the part GameSpy touches) */
struct FVoiceData
{
	/** Data used by the local talkers before sent */
	FVoicePacket LocalPackets[MAX_LOCAL_VOICE_TALKERS];
	/** Holds the set of received packets that need to be processed by the voice engine */
	TArray<FVoicePacket*> RemotePackets;
};

#endif // GAMESPY_ENGINE_HAS_VOICEDATACOMMON

/** The global voice state. Defined in Port3240_OnlineSubsystemGameSpy.cpp unless the Engine defines it. */
extern FVoiceData GVoiceData;

#endif	//#if WITH_UE3_NETWORKING
