/**
 * Huxley (UE3 3240) OnlineSubsystemGameSpy package. Reconstructed from HuxleyMMOGame.exe; see PORT.md.
 * The package is Huxley's variant of the stock UE3 GameSpy subsystem: single signed-in local player (MMO account),
 * PC voice engine, profile/friend/stat script code in OnlineSubsystemGameSpy.uc.
 */

#include "UnIpDrv.h"

#if WITH_UE3_NETWORKING

#ifndef INCLUDED_ONLINESUBSYSTEMGAMESPY_H
#define INCLUDED_ONLINESUBSYSTEMGAMESPY_H 1

#include "VoiceInterface.h"
#include "GameSpyVoiceData.h"

// The 3240 FVoiceInterface has two more virtuals than the reference 2007 header: AdjustVoiceChatVolume(FLOAT) (+92) and
// AdjustMicVolume(FLOAT) (+96), between SetRecognitionObject and FVoiceInterfaceCommon::Init (Engine/Inc/VoiceInterface.h
// declares them and defines FVOICEINTERFACE_HAS_VOLUME).

#endif

#include "OnlineSubsystemGameSpyClasses.h"

#endif	//#if WITH_UE3_NETWORKING
