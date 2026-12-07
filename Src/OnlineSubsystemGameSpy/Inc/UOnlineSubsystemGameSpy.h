/**
 * Hand written members of UOnlineSubsystemGameSpy (the cpptext of OnlineSubsystemGameSpy.uc).
 * Included from inside the class body by OnlineSubsystemGameSpyClasses.h.
 */
#if WITH_UE3_NETWORKING

protected:
	/**
	 * FTickableObject::Tick. Ticks the game interface, then (when a voice engine exists) pumps local/remote voice packets,
	 * the voice engine itself and the talking/speech notifications. exe: FTickableObject vtable slot 1 of
	 * UOnlineSubsystemGameSpy (0x109189B0 -> 0x10918950).
	 *
	 * @param DeltaTime the amount of time that has passed since the last tick
	 */
	virtual void Tick(FLOAT DeltaTime);

	/** Reads the locally captured voice data (exe 0x10919150) */
	void ProcessLocalVoicePackets(void);

	/** Submits the queued remote voice packets to the voice engine for playback (exe 0x10919300) */
	void ProcessRemoteVoicePackets(void);

	/** Fires the OnPlayerTalking delegates for local/remote talkers that were heard (exe 0x10918FC0) */
	void ProcessTalkingDelegates(void);

	/** Fires the speech recognition completion delegates (exe 0x109190F0) */
	void ProcessSpeechRecognitionDelegates(void);

	/**
	 * Finds the remote talker entry for the unique id (exe 0x10919920)
	 *
	 * @param UniqueId the id to look for
	 *
	 * @return the talker or NULL if it was not registered
	 */
	FRemoteTalker* FindRemoteTalker(FUniqueNetId UniqueId);

	/** Determines whether the user's profile file exists or not (exe 0x10918BE0) */
	UBOOL DoesProfileExist(void);

	/** Builds a file name for the user's profile data (exe 0x10918C70) */
	inline FString CreateProfileName(void)
	{
		// Use the player nick name to generate a profile name
		return ProfileDataDirectory * LoggedInPlayerName + ProfileDataExtension;
	}

public:
	/**
	 * Huxley addition (exe 0x10918A90): the MMO client calls this after the character list/player info arrived, so the
	 * subsystem's single local user is the MMO account. Copies the name into LoggedInPlayerName, stores the player number
	 * and logs it.
	 *
	 * @param PlayerName the name of the MMO account's active character (not NULL)
	 * @param PlayerNum the local user number (always 0)
	 */
	void SignIntoMMOAccount(const FString* PlayerName,INT PlayerNum);

#endif	//#if WITH_UE3_NETWORKING
