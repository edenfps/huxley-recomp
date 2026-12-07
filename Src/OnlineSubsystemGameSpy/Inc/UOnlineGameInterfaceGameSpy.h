/**
 * Hand written members of UOnlineGameInterfaceGameSpy. The Huxley build has none beyond the generated ones
 * (the exe's UOnlineGameInterfaceGameSpy only adds AcceptGameInvite/RegisterPlayer/UnregisterPlayer and two voice hooks).
 *
 * Two non-virtual members of the exe's class are dead code (no callers anywhere in the exe) and are NOT reconstructed:
 *   0x1091AD00  builds the GameSpy server browser filter string from a UOnlineGameSearch's FilterQuery
 *   0x1091B3F0  builds InviteGameSearch (MaxPub=/MaxPri=/connect address) from an invite URL
 */
#if WITH_UE3_NETWORKING

	/** exe vtable slots 89/90 (names ours): register/unregister the local talkers with the voice interface. */
	virtual void RegisterLocalTalkers(void);
	virtual void UnregisterLocalTalkers(void);

#endif	//#if WITH_UE3_NETWORKING
