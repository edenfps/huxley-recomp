/**
 * UOnlineSubsystemGameSpy, reconstructed from HuxleyMMOGame.exe (2010-06-21, UE3 3240).
 *
 * Address map (exe):
 *   Init 0x10918580, Tick 0x109189B0/0x10918950, SignIntoMMOAccount 0x10918A90, DoesProfileExist 0x10918BE0,
 *   CreateProfileName 0x10918C70, ProcessTalkingDelegates 0x10918FC0, ProcessSpeechRecognitionDelegates 0x109190F0,
 *   ProcessLocalVoicePackets 0x10919150, ProcessRemoteVoicePackets 0x10919300, GetUniquePlayerId 0x109195A0,
 *   RegisterLocalTalker 0x10919660 ... SetSpeechRecognitionObject 0x1091A2B0, ShowKeyboardUI 0x1091A420,
 *   AdjustVoiceChatVolume 0x1091A430, AdjustMicVolume 0x1091A470; exec natives 0x109140E0..0x10914DD0.
 *
 * The subsystem serves exactly one signed in local player (LoggedInPlayerNum, set by SignIntoMMOAccount); the voice calls
 * all gate on LocalUserNum == LoggedInPlayerNum. The GameSpy SDK (gp/gs/sb C code linked into the exe) is not used by anything
 * in this class: login, profile, friends and stats are UnrealScript in the .uc, so no SDK stub layer is needed here.
 */
#include "OnlineSubsystemGameSpy.h"

#if WITH_UE3_NETWORKING

IMPLEMENT_CLASS(UOnlineSubsystemGameSpy);

/** FUniqueNetId is 8 bytes in the reference tree and a 4 byte INT in 3240; compare/print it without touching Uid */
static FORCEINLINE UBOOL GSUniqueIdsEqual(const FUniqueNetId& A,const FUniqueNetId& B)
{
	return appMemcmp(&A,&B,sizeof(FUniqueNetId)) == 0;
}

/** The exe prints the id with 0x%016I64X; the value is the first 8 bytes of the (4 byte) struct, zero extended here */
static FORCEINLINE QWORD GSUniqueIdForLog(const FUniqueNetId& Id)
{
	DWORD Value = 0;
	appMemcpy(&Value,&Id,Min<INT>(sizeof(Value),sizeof(FUniqueNetId)));
	return (QWORD)Value;
}

/** The exe tests GWorld->NetDriver (UWorld +0xD8) before it queues/submits networked voice packets */
static FORCEINLINE UBOOL GSHasNetDriver(void)
{
	return GWorld != NULL && GWorld->NetDriver != NULL;
}

/**
 * Sets the supported interface pointers, creates the game interface and the voice engine.
 *
 * @return TRUE if the game interface could be created
 */
UBOOL UOnlineSubsystemGameSpy::Init(void)
{
	// Set the account/player interfaces to be the same as the object
	eventSetAccountInterface(this);
	eventSetPlayerInterface(this);
	// Construct the object that handles the game interface for us
	CachedGameInt = ConstructObject<UOnlineGameInterfaceGameSpy>(UOnlineGameInterfaceGameSpy::StaticClass(),this);
	GameInterfaceImpl = CachedGameInt;
	if (GameInterfaceImpl)
	{
		GameInterfaceImpl->OwningSubsystem = this;
		// Set the game interface to be the same as the object
		eventSetGameInterface(GameInterfaceImpl);
	}
	// Set the stats reading/writing interface
	eventSetStatsInterface(this);
	eventSetSystemInterface(this);
	// Create the voice engine and if successful register the interface
	VoiceEngine = appCreateVoiceInterface(MaxLocalTalkers,MaxRemoteTalkers,bIsUsingSpeechRecognition);
	if (VoiceEngine != NULL)
	{
		// Set the voice interface to this object
		eventSetVoiceInterface(this);
	}
	else
	{
		debugf(NAME_DevOnline,TEXT("Failed to create the voice interface"));
	}
	return GameInterfaceImpl != NULL;
}

/**
 * Huxley addition: makes the MMO account the (only) signed in local user.
 *
 * @param PlayerName the name of the MMO account's active character
 * @param PlayerNum the local user number
 */
void UOnlineSubsystemGameSpy::SignIntoMMOAccount(const FString* PlayerName,INT PlayerNum)
{
	LoggedInPlayerName = *PlayerName;
	LoggedInPlayerNum = PlayerNum;
	debugf(NAME_DevOnline,TEXT("Signing into the MMO account. (%s, %d)"),**PlayerName,PlayerNum);
}

/**
 * C entry point the recomp's ClientTcpLink slice calls (it was declared as a free function there). Same exe address as
 * the member above; kept so the recomp call site links unchanged. Prefer the member.
 */
void UOnlineSubsystemGameSpy_SignIntoMMOAccount(UOnlineSubsystemGameSpy* Subsystem,const FString* PlayerName,INT PlayerNum)
{
	Subsystem->SignIntoMMOAccount(PlayerName,PlayerNum);
}

/**
 * Ticks the game interface and, when there is a voice engine, the voice pipeline
 *
 * @param DeltaTime the amount of time that has passed since the last tick
 */
void UOnlineSubsystemGameSpy::Tick(FLOAT DeltaTime)
{
	// Tick the game interface tasks (UOnlineSubsystemCommonImpl.h)
	TickGameInterfaceTasks(DeltaTime);
	if (VoiceEngine != NULL)
	{
		// Queue local packets for sending via the network
		ProcessLocalVoicePackets();
		// Submit queued packets to the voice engine
		ProcessRemoteVoicePackets();
		// Allow the voice engine to do its per frame work
		VoiceEngine->Tick(DeltaTime);
		// Fire off any talking notifications for hud display
		ProcessTalkingDelegates();
		// Check the speech recognition engine for pending notifications
		ProcessSpeechRecognitionDelegates();
	}
}

/**
 * Reads any voice data the voice engine has captured for the local talker and appends it to the local packet
 */
void UOnlineSubsystemGameSpy::ProcessLocalVoicePackets(void)
{
	// Voice is only sent when there is a net driver to send it on
	const UBOOL bHasNetDriver = GSHasNetDriver();
	if (VoiceEngine != NULL && CurrentLocalTalker.bHasNetworkedVoice)
	{
		// Read the data from the local talker
		DWORD DataReadyFlags = VoiceEngine->GetVoiceDataReadyFlags();
		// Skip processing if there is no data from the local talker
		if (DataReadyFlags & (1 << LoggedInPlayerNum))
		{
			FVoicePacket& LocalPacket = GVoiceData.LocalPackets[LoggedInPlayerNum];
			DWORD SpaceAvail = MAX_VOICE_DATA_SIZE - LocalPacket.Length;
			// Figure out if there is space for this packet
			if (SpaceAvail > 0)
			{
				// Figure out where to append the data
				BYTE* BufferStart = LocalPacket.Buffer;
				BufferStart += LocalPacket.Length;
				// Copy the sender info
				LocalPacket.Sender = LoggedInPlayerId;
				// Process this user
				DWORD Result = VoiceEngine->ReadLocalVoiceData(LoggedInPlayerNum,BufferStart,&SpaceAvail);
				if (Result == S_OK)
				{
					if (bHasNetDriver && CurrentLocalTalker.bHasNetworkedVoice)
					{
						// Update the length based on what it copied
						LocalPacket.Length += (WORD)SpaceAvail;
						if (SpaceAvail != 0)
						{
							// Mark the person as talking
							CurrentLocalTalker.bWasTalking = TRUE;
						}
					}
					else
					{
						// Zero out the data since it isn't to be sent via the network
						LocalPacket.Length = 0;
					}
				}
			}
			else
			{
				// Buffer overflow, so drop previous data
				LocalPacket.Length = 0;
			}
		}
	}
}

/**
 * Submits the network voice packets that were received to the voice engine for playback
 */
void UOnlineSubsystemGameSpy::ProcessRemoteVoicePackets(void)
{
	if (GSHasNetDriver())
	{
		// Now process all pending packets from the server
		for (INT Index = 0; Index < GVoiceData.RemotePackets.Num(); Index++)
		{
			FVoicePacket* VoicePacket = GVoiceData.RemotePackets(Index);
			if (VoicePacket != NULL)
			{
				// Voice is skipped for everybody when the local player muted all
				if (CurrentLocalTalker.MuteType < MUTE_All)
				{
					// Muted talkers are dropped before they reach the voice engine
					UBOOL bIsMuted = FALSE;
					for (INT MuteIndex = 0; MuteIndex < MuteList.Num(); MuteIndex++)
					{
						if (GSUniqueIdsEqual(MuteList(MuteIndex),VoicePacket->Sender))
						{
							bIsMuted = TRUE;
							break;
						}
					}
					if (!bIsMuted)
					{
						// Get the size since it is an in/out param
						DWORD PacketSize = VoicePacket->Length;
						// Submit this packet to the voice engine
						DWORD Result = VoiceEngine->SubmitRemoteVoiceData(VoicePacket->Sender,VoicePacket->Buffer,&PacketSize);
						(void)Result;
						// Skip all delegate handling if none are registered
						if (PlayerTalkingDelegates.Num() > 0)
						{
							// Find the remote talker and mark them as talking
							for (INT TalkerIndex = 0; TalkerIndex < RemoteTalkers.Num(); TalkerIndex++)
							{
								FRemoteTalker& Talker = RemoteTalkers(TalkerIndex);
								if (GSUniqueIdsEqual(Talker.TalkerId,VoicePacket->Sender))
								{
									Talker.bWasTalking = TRUE;
								}
							}
						}
					}
				}
				VoicePacket->DecRef();
			}
		}
		// Zero the list without causing a free/realloc
		GVoiceData.RemotePackets.Reset();
	}
}

/**
 * Processes any talking delegates that need to be fired off
 */
void UOnlineSubsystemGameSpy::ProcessTalkingDelegates(void)
{
	// Skip all delegate handling if none are registered
	if (PlayerTalkingDelegates.Num() > 0)
	{
		// Fire off the talker notification delegates for the local talker
		if (CurrentLocalTalker.bHasVoice && CurrentLocalTalker.bWasTalking)
		{
			OnlineSubsystemGameSpy_eventOnPlayerTalking_Parms Parms(EC_EventParm);
			Parms.Player = LoggedInPlayerId;
			TriggerOnlineDelegates(this,PlayerTalkingDelegates,&Parms);
			// Clear the flag so it only activates when needed
			CurrentLocalTalker.bWasTalking = FALSE;
		}
		// Now check all remote talkers
		for (INT Index = 0; Index < RemoteTalkers.Num(); Index++)
		{
			FRemoteTalker& Talker = RemoteTalkers(Index);
			if (Talker.bWasTalking)
			{
				OnlineSubsystemGameSpy_eventOnPlayerTalking_Parms Parms(EC_EventParm);
				Parms.Player = Talker.TalkerId;
				TriggerOnlineDelegates(this,PlayerTalkingDelegates,&Parms);
				// Clear the flag so it only activates when needed
				Talker.bWasTalking = FALSE;
			}
		}
	}
}

/**
 * Processes any speech recognition delegates that need to be fired off
 */
void UOnlineSubsystemGameSpy::ProcessSpeechRecognitionDelegates(void)
{
	// Skip all delegate handling if we aren't using speech recognition
	if (bIsUsingSpeechRecognition && VoiceEngine != NULL)
	{
		if (VoiceEngine->HasRecognitionCompleted(0))
		{
			TriggerOnlineDelegates(this,SpeechRecognitionCompleteDelegates,NULL);
		}
	}
}

/**
 * Finds the remote talker entry for the unique id
 *
 * @param UniqueId the id to look for
 *
 * @return the talker or NULL if it was not registered
 */
FRemoteTalker* UOnlineSubsystemGameSpy::FindRemoteTalker(FUniqueNetId UniqueId)
{
	for (INT Index = 0; Index < RemoteTalkers.Num(); Index++)
	{
		if (GSUniqueIdsEqual(RemoteTalkers(Index).TalkerId,UniqueId))
		{
			return &RemoteTalkers(Index);
		}
	}
	return NULL;
}

/**
 * Determines whether the user's profile file exists or not
 */
UBOOL UOnlineSubsystemGameSpy::DoesProfileExist(void)
{
	return GFileManager->FileSize(*CreateProfileName()) > 0;
}

/**
 * Gets the platform specific unique id for the specified player. The id is just the local user number.
 *
 * @param LocalUserNum the controller number of the associated user
 * @param PlayerId the id that receives the value (also cached in LoggedInPlayerId)
 *
 * @return always TRUE
 */
UBOOL UOnlineSubsystemGameSpy::GetUniquePlayerId(BYTE LocalUserNum,FUniqueNetId& PlayerId)
{
	// The exe builds the id with FUniqueNetId(DWORD) (Uid = LocalUserNum). Raw bytes keep this independent of the
	// reference engine's 8 byte, network order FUniqueNetId.
	FUniqueNetId Id;
	appMemzero(&Id,sizeof(Id));
	const DWORD Uid = LocalUserNum;
	appMemcpy(&Id,&Uid,Min<INT>(sizeof(Uid),sizeof(Id)));
	PlayerId = Id;
	LoggedInPlayerId = PlayerId;
	return TRUE;
}

/**
 * Registers the local user as a talker with the voice engine
 *
 * @param LocalUserNum the user that will be talking
 *
 * @return TRUE if the call succeeded
 */
UBOOL UOnlineSubsystemGameSpy::RegisterLocalTalker(BYTE LocalUserNum)
{
	DWORD Return = (DWORD)E_FAIL;
	if (VoiceEngine != NULL)
	{
		Return = VoiceEngine->RegisterLocalTalker(LocalUserNum);
		debugf(NAME_DevOnline,TEXT("RegisterLocalTalker(%d) returned 0x%08X"),LocalUserNum,Return);
		if (Return == S_OK)
		{
			CurrentLocalTalker.bHasVoice = TRUE;
		}
	}
	else
	{
		CurrentLocalTalker.bHasVoice = FALSE;
	}
	return Return == S_OK;
}

/**
 * Unregisters the local user as a talker
 *
 * @param LocalUserNum the user that will no longer be talking
 *
 * @return TRUE if the call succeeded
 */
UBOOL UOnlineSubsystemGameSpy::UnregisterLocalTalker(BYTE LocalUserNum)
{
	DWORD Return = S_OK;
	if (CurrentLocalTalker.bHasVoice && VoiceEngine != NULL)
	{
		Return = VoiceEngine->UnregisterLocalTalker(LocalUserNum);
		debugf(NAME_DevOnline,TEXT("UnregisterLocalTalker(%d) returned 0x%08X"),LocalUserNum,Return);
		CurrentLocalTalker.bHasVoice = FALSE;
	}
	return Return == S_OK;
}

/**
 * Registers a remote player as a talker and starts remote voice processing for them
 *
 * @param PlayerId the unique id of the remote player
 *
 * @return TRUE if the call succeeded
 */
UBOOL UOnlineSubsystemGameSpy::RegisterRemoteTalker(FUniqueNetId PlayerId)
{
	DWORD Return = (DWORD)E_FAIL;
	if (VoiceEngine != NULL)
	{
		// See if this talker has already been registered or not
		if (FindRemoteTalker(PlayerId) == NULL)
		{
			// Add a new talker to our list
			INT AddIndex = RemoteTalkers.AddZeroed();
			FRemoteTalker& Talker = RemoteTalkers(AddIndex);
			Talker.TalkerId = PlayerId;
			// Register the remote talker with the voice engine
			DWORD RegisterResult = VoiceEngine->RegisterRemoteTalker(PlayerId);
			debugf(NAME_DevOnline,TEXT("RegisterRemoteTalker(0x%016I64X) returned 0x%08X"),GSUniqueIdForLog(PlayerId),RegisterResult);
		}
		else
		{
			debugf(NAME_DevOnline,TEXT("Remote talker is being re-registered"));
		}
		// Now start processing the remote voices
		Return = VoiceEngine->StartRemoteVoiceProcessing(PlayerId);
		debugf(NAME_DevOnline,TEXT("StartRemoteVoiceProcessing(0x%016I64X) returned 0x%08X"),GSUniqueIdForLog(PlayerId),Return);
	}
	return Return == S_OK;
}

/**
 * Unregisters a remote player as a talker
 *
 * @param PlayerId the unique id of the remote player
 *
 * @return TRUE if the call succeeded
 */
UBOOL UOnlineSubsystemGameSpy::UnregisterRemoteTalker(FUniqueNetId PlayerId)
{
	DWORD Return = (DWORD)E_FAIL;
	if (VoiceEngine != NULL)
	{
		// Make sure the talker is in our list
		if (FindRemoteTalker(PlayerId) != NULL)
		{
			// Remove them from the list
			for (INT Index = 0; Index < RemoteTalkers.Num(); Index++)
			{
				if (GSUniqueIdsEqual(RemoteTalkers(Index).TalkerId,PlayerId))
				{
					RemoteTalkers.Remove(Index);
					break;
				}
			}
			// And forget any mute for them
			for (INT MuteIndex = 0; MuteIndex < MuteList.Num(); MuteIndex++)
			{
				if (GSUniqueIdsEqual(MuteList(MuteIndex),PlayerId))
				{
					MuteList.Remove(MuteIndex--);
				}
			}
			Return = VoiceEngine->UnregisterRemoteTalker(PlayerId);
			debugf(NAME_DevOnline,TEXT("UnregisterRemoteTalker(0x%016I64X) returned 0x%08X"),GSUniqueIdForLog(PlayerId),Return);
		}
		else
		{
			debugf(NAME_DevOnline,TEXT("Unknown remote talker specified to UnregisterRemoteTalker()"));
		}
	}
	return Return == S_OK;
}

/**
 * Determines if the local player is currently talking
 *
 * @param LocalUserNum the user to check
 *
 * @return TRUE if the user is the signed in player and is talking
 */
UBOOL UOnlineSubsystemGameSpy::IsLocalPlayerTalking(BYTE LocalUserNum)
{
	return LocalUserNum == LoggedInPlayerNum && VoiceEngine != NULL && VoiceEngine->IsLocalPlayerTalking(LocalUserNum);
}

/**
 * Determines if a remote player is currently talking
 *
 * @param PlayerId the unique id of the remote player
 *
 * @return TRUE if the player is talking
 */
UBOOL UOnlineSubsystemGameSpy::IsRemotePlayerTalking(FUniqueNetId PlayerId)
{
	if (VoiceEngine != NULL && VoiceEngine->IsRemotePlayerTalking(PlayerId))
	{
		return TRUE;
	}
	return FALSE;
}

/**
 * Determines whether the signed in player has a headset
 *
 * @param LocalUserNum the user to check
 *
 * @return TRUE if the user is the signed in player and a headset is present
 */
UBOOL UOnlineSubsystemGameSpy::IsHeadsetPresent(BYTE LocalUserNum)
{
	return LocalUserNum == LoggedInPlayerNum && VoiceEngine != NULL && VoiceEngine->IsHeadsetPresent(LocalUserNum);
}

/**
 * Sets the playback priority of a remote talker for the local player
 *
 * @param LocalUserNum the user setting the priority
 * @param PlayerId the remote talker
 * @param Priority the new priority (0xFFFFFFFF is muted)
 *
 * @return TRUE if the call succeeded
 */
UBOOL UOnlineSubsystemGameSpy::SetRemoteTalkerPriority(BYTE LocalUserNum,FUniqueNetId PlayerId,INT Priority)
{
	DWORD Return = (DWORD)E_FAIL;
	if (VoiceEngine != NULL)
	{
		if (FindRemoteTalker(PlayerId) != NULL)
		{
			Return = VoiceEngine->SetPlaybackPriority(LocalUserNum,PlayerId,Priority);
			debugf(NAME_DevOnline,TEXT("SetPlaybackPriority(%d,0x%016I64X,%d) return 0x%08X"),LocalUserNum,GSUniqueIdForLog(PlayerId),Priority,Return);
		}
		else
		{
			debugf(NAME_DevOnline,TEXT("Unknown remote talker specified to SetRemoteTalkerPriority()"));
		}
	}
	return Return == S_OK;
}

/**
 * Mutes a remote talker for the signed in player (their voice packets are dropped in ProcessRemoteVoicePackets)
 *
 * @param LocalUserNum the user muting
 * @param PlayerId the remote talker to mute
 *
 * @return TRUE if the talker is now muted
 */
UBOOL UOnlineSubsystemGameSpy::MuteRemoteTalker(BYTE LocalUserNum,FUniqueNetId PlayerId)
{
	DWORD Return = (DWORD)E_FAIL;
	if (LocalUserNum == LoggedInPlayerNum)
	{
		if (VoiceEngine != NULL)
		{
			if (FindRemoteTalker(PlayerId) != NULL)
			{
				// Add the talker if they aren't already muted
				UBOOL bAlreadyMuted = FALSE;
				for (INT MuteIndex = 0; MuteIndex < MuteList.Num(); MuteIndex++)
				{
					if (GSUniqueIdsEqual(MuteList(MuteIndex),PlayerId))
					{
						bAlreadyMuted = TRUE;
						break;
					}
				}
				if (!bAlreadyMuted)
				{
					MuteList.AddItem(PlayerId);
				}
				Return = S_OK;
				debugf(NAME_DevOnline,TEXT("Muted talker 0x%016I64X"),GSUniqueIdForLog(PlayerId));
			}
			else
			{
				debugf(NAME_Error,TEXT("Unknown remote talker specified to MuteRemoteTalker() : %d"),(INT)GSUniqueIdForLog(PlayerId));
			}
		}
	}
	else
	{
		debugf(NAME_DevOnline,TEXT("MuteRemoteTalker: Invalid LocalUserNum(%d) specified"),LocalUserNum);
	}
	return Return == S_OK;
}

/**
 * Unmutes a remote talker for the signed in player
 *
 * @param LocalUserNum the user unmuting
 * @param PlayerId the remote talker to unmute
 *
 * @return TRUE if the talker is no longer muted
 */
UBOOL UOnlineSubsystemGameSpy::UnmuteRemoteTalker(BYTE LocalUserNum,FUniqueNetId PlayerId)
{
	DWORD Return = (DWORD)E_FAIL;
	if (LocalUserNum == LoggedInPlayerNum)
	{
		if (VoiceEngine != NULL)
		{
			if (FindRemoteTalker(PlayerId) != NULL)
			{
				for (INT MuteIndex = 0; MuteIndex < MuteList.Num(); MuteIndex++)
				{
					if (GSUniqueIdsEqual(MuteList(MuteIndex),PlayerId))
					{
						MuteList.Remove(MuteIndex--);
					}
				}
				Return = S_OK;
				debugf(NAME_DevOnline,TEXT("UnMuted talker 0x%016I64X"),GSUniqueIdForLog(PlayerId));
			}
			else
			{
				debugf(NAME_Error,TEXT("Unknown remote talker specified to UnmuteRemoteTalker()"));
			}
		}
	}
	else
	{
		debugf(NAME_DevOnline,TEXT("UnmuteRemoteTalker: Invalid LocalUserNum(%d) specified"),LocalUserNum);
	}
	return Return == S_OK;
}

/**
 * Tells the voice engine to start capturing voice for the signed in player so it can be sent over the network
 *
 * @param LocalUserNum the user to start voice for
 */
void UOnlineSubsystemGameSpy::StartNetworkedVoice(BYTE LocalUserNum)
{
	if (LocalUserNum == LoggedInPlayerNum)
	{
		CurrentLocalTalker.bHasNetworkedVoice = TRUE;
		if (VoiceEngine != NULL)
		{
			VoiceEngine->StartLocalVoiceProcessing(LocalUserNum);
		}
	}
	else
	{
		debugf(NAME_DevOnline,TEXT("Invalid user specified in StartNetworkedVoice(%d)"),LocalUserNum);
	}
}

/**
 * Tells the voice engine to stop capturing voice for the signed in player
 *
 * @param LocalUserNum the user to stop voice for
 */
void UOnlineSubsystemGameSpy::StopNetworkedVoice(BYTE LocalUserNum)
{
	if (LocalUserNum == LoggedInPlayerNum)
	{
		CurrentLocalTalker.bHasNetworkedVoice = FALSE;
		if (VoiceEngine != NULL)
		{
			VoiceEngine->StopLocalVoiceProcessing(LocalUserNum);
		}
	}
	else
	{
		debugf(NAME_DevOnline,TEXT("Invalid user specified in StopNetworkedVoice(%d)"),LocalUserNum);
	}
}

/**
 * Starts speech recognition for the user
 *
 * @param LocalUserNum the user to start recognition for
 *
 * @return TRUE if the call succeeded
 */
UBOOL UOnlineSubsystemGameSpy::StartSpeechRecognition(BYTE LocalUserNum)
{
	DWORD Return = (DWORD)E_FAIL;
	if (bIsUsingSpeechRecognition && VoiceEngine != NULL)
	{
		Return = VoiceEngine->StartSpeechRecognition(LocalUserNum);
		debugf(NAME_DevOnline,TEXT("StartSpeechRecognition(%d) returned 0x%08X"),LocalUserNum,Return);
		if (Return == S_OK)
		{
			CurrentLocalTalker.bIsRecognizingSpeech = TRUE;
		}
	}
	return Return == S_OK;
}

/**
 * Stops speech recognition for the user
 *
 * @param LocalUserNum the user to stop recognition for
 *
 * @return TRUE if the call succeeded
 */
UBOOL UOnlineSubsystemGameSpy::StopSpeechRecognition(BYTE LocalUserNum)
{
	DWORD Return = (DWORD)E_FAIL;
	if (bIsUsingSpeechRecognition && VoiceEngine != NULL)
	{
		Return = VoiceEngine->StopSpeechRecognition(LocalUserNum);
		debugf(NAME_DevOnline,TEXT("StopSpeechRecognition(%d) returned 0x%08X"),LocalUserNum,Return);
		CurrentLocalTalker.bIsRecognizingSpeech = FALSE;
	}
	return Return == S_OK;
}

/**
 * Gets the results of the last speech recognition pass
 *
 * @param LocalUserNum the user to read results for
 * @param Words the set of words that were recognized
 *
 * @return TRUE if the call succeeded
 */
UBOOL UOnlineSubsystemGameSpy::GetRecognitionResults(BYTE LocalUserNum,TArray<FSpeechRecognizedWord>& Words)
{
	DWORD Return = (DWORD)E_FAIL;
	if (bIsUsingSpeechRecognition)
	{
		if (VoiceEngine != NULL)
		{
			Return = VoiceEngine->GetRecognitionResults(LocalUserNum,Words);
			debugf(NAME_DevOnline,TEXT("GetRecognitionResults(%d,Array) returned 0x%08X"),LocalUserNum,Return);
		}
	}
	return Return == S_OK;
}

/**
 * Changes the vocabulary of the speech recognition engine
 *
 * @param LocalUserNum the user to change the vocabulary for
 * @param VocabularyId the new vocabulary
 *
 * @return TRUE if the call succeeded
 */
UBOOL UOnlineSubsystemGameSpy::SelectVocabulary(BYTE LocalUserNum,INT VocabularyId)
{
	DWORD Return = (DWORD)E_FAIL;
	if (bIsUsingSpeechRecognition && VoiceEngine != NULL)
	{
		if (LocalUserNum == LoggedInPlayerNum)
		{
			Return = VoiceEngine->SelectVocabulary(LocalUserNum,VocabularyId);
			debugf(NAME_DevOnline,TEXT("SelectVocabulary(%d,%d) returned 0x%08X"),LocalUserNum,VocabularyId,Return);
		}
		else
		{
			debugf(NAME_DevOnline,TEXT("SelectVocabulary: Invalid LocalUserNum(%d) specified"),LocalUserNum);
		}
	}
	return Return == S_OK;
}

/**
 * Changes the speech recognition object the voice engine uses
 *
 * @param LocalUserNum the user to change the object for
 * @param SpeechRecogObj the new speech recognition object
 *
 * @return TRUE if the call succeeded
 */
UBOOL UOnlineSubsystemGameSpy::SetSpeechRecognitionObject(BYTE LocalUserNum,USpeechRecognition* SpeechRecogObj)
{
	DWORD Return = (DWORD)E_FAIL;
	if (bIsUsingSpeechRecognition && VoiceEngine != NULL)
	{
		if (LocalUserNum == LoggedInPlayerNum)
		{
			Return = VoiceEngine->SetRecognitionObject(LocalUserNum,SpeechRecogObj);
			debugf(NAME_DevOnline,TEXT("SetRecognitionObject(%d,%s) returned 0x%08X"),
				LocalUserNum,
				SpeechRecogObj != NULL ? *SpeechRecogObj->GetName() : TEXT("NULL"),
				Return);
		}
		else
		{
			debugf(NAME_DevOnline,TEXT("SetSpeechRecognitionObject: Invalid LocalUserNum(%d) specified"),LocalUserNum);
		}
	}
	return Return == S_OK;
}

/**
 * Not supported by the PC subsystem (the exe's slot returns 0)
 *
 * @return always FALSE
 */
UBOOL UOnlineSubsystemGameSpy::ShowKeyboardUI(BYTE LocalUserNum,const FString& TitleText,const FString& DescriptionText,
	UBOOL bIsPassword,UBOOL bShouldValidate,const FString& DefaultText,INT MaxResultLength)
{
	return FALSE;
}

/**
 * Sets the master volume of the voice chat playback
 *
 * @param Vol the new volume
 */
void UOnlineSubsystemGameSpy::AdjustVoiceChatVolume(FLOAT Vol)
{
	if (VoiceEngine != NULL)
	{
		// retail 0x1091A430: VoiceEngine->vtable[+0x5C](Vol) when VoiceEngine (+0x88) is set
		VoiceEngine->AdjustVoiceChatVolume(Vol);
	}
}

/**
 * Sets the volume of the microphone capture
 *
 * @param Vol the new volume
 */
void UOnlineSubsystemGameSpy::AdjustMicVolume(FLOAT Vol)
{
	if (VoiceEngine != NULL)
	{
		// retail 0x1091A470: VoiceEngine->vtable[+0x60](Vol)
		VoiceEngine->AdjustMicVolume(Vol);
	}
}

/*-----------------------------------------------------------------------------
	exec natives. The script compiler emits these inline in the class header; they are out of line here because the
	recomp declares them out of line (DECLARE_FUNCTION without a body) and its registrants reference those symbols.
-----------------------------------------------------------------------------*/























#endif	//#if WITH_UE3_NETWORKING
