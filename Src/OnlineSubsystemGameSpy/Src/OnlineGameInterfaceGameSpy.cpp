/**
 * UOnlineGameInterfaceGameSpy, reconstructed from HuxleyMMOGame.exe (2010-06-21, UE3 3240).
 *
 * Huxley's variant of the GameSpy game interface carries no GameSpy session code: Create/Find/Join/Start/End/DestroyOnlineGame
 * are the base UOnlineGameInterfaceImpl stubs (exe vtable slots 79..85 are identical to the base). It only adds the invite
 * entry points (slots 86..88) and two hooks (89, 90) that forward to the owning UOnlineSubsystemGameSpy.
 * exe: AcceptGameInvite 0x1091B300, RegisterPlayer 0x1091B990, UnregisterPlayer 0x1091B9E0, slot 89 0x1091B930, slot 90 0x1091B960,
 * exec natives 0x10913EC0 / 0x10913F80 / 0x10914060, constructor 0x10916790.
 */
#include "OnlineSubsystemGameSpy.h"

#if WITH_UE3_NETWORKING

IMPLEMENT_CLASS(UOnlineGameInterfaceGameSpy);

/**
 * Joins the game the player was invited to (InviteGameSearch's first result) and drops the invite data
 *
 * @param LocalUserNum the user accepting the invite
 *
 * @return TRUE if there was an invite to accept (even if the join failed), FALSE otherwise
 */
UBOOL UOnlineGameInterfaceGameSpy::AcceptGameInvite(BYTE LocalUserNum)
{
	if (InviteGameSearch != NULL && InviteGameSearch->Results.Num() > 0)
	{
		FOnlineGameSearchResult& InviteResult = InviteGameSearch->Results(0);
		// Join the game the invite points at
		if (!JoinOnlineGame(LocalUserNum,InviteResult))
		{
			debugf(NAME_Error,TEXT("Failed to join the invite game, aborting"));
		}
		// Release the platform data and forget the invite
		appFree(InviteGameSearch->Results(0).PlatformData);
		InviteGameSearch->Results(0).PlatformData = NULL;
		InviteGameSearch = NULL;
		return TRUE;
	}
	return FALSE;
}

/**
 * Registers a player that joined the game as a remote talker with the owning subsystem
 *
 * @param PlayerId the unique id of the player
 * @param bWasInvited ignored
 *
 * @return always TRUE
 */
UBOOL UOnlineGameInterfaceGameSpy::RegisterPlayer(FUniqueNetId PlayerId,UBOOL bWasInvited)
{
	UOnlineSubsystemGameSpy* GameSpySub = Cast<UOnlineSubsystemGameSpy>(OwningSubsystem);
	if (GameSpySub != NULL)
	{
		GameSpySub->RegisterRemoteTalker(PlayerId);
	}
	return TRUE;
}

/**
 * Unregisters a player that left the game as a remote talker with the owning subsystem
 *
 * @param PlayerId the unique id of the player
 *
 * @return always TRUE
 */
UBOOL UOnlineGameInterfaceGameSpy::UnregisterPlayer(FUniqueNetId PlayerId)
{
	UOnlineSubsystemGameSpy* GameSpySub = Cast<UOnlineSubsystemGameSpy>(OwningSubsystem);
	if (GameSpySub != NULL)
	{
		GameSpySub->UnregisterRemoteTalker(PlayerId);
	}
	return TRUE;
}

/** Registers the signed in player as a local talker with the owning subsystem (exe slot 89) */
void UOnlineGameInterfaceGameSpy::RegisterLocalTalkers(void)
{
	UOnlineSubsystemGameSpy* GameSpySub = Cast<UOnlineSubsystemGameSpy>(OwningSubsystem);
	if (GameSpySub != NULL)
	{
		GameSpySub->RegisterLocalTalker((BYTE)GameSpySub->LoggedInPlayerNum);
	}
}

/** Unregisters the signed in player as a local talker with the owning subsystem (exe slot 90) */
void UOnlineGameInterfaceGameSpy::UnregisterLocalTalkers(void)
{
	UOnlineSubsystemGameSpy* GameSpySub = Cast<UOnlineSubsystemGameSpy>(OwningSubsystem);
	if (GameSpySub != NULL)
	{
		GameSpySub->UnregisterLocalTalker((BYTE)GameSpySub->LoggedInPlayerNum);
	}
}

/*-----------------------------------------------------------------------------
	exec natives (out of line, see UOnlineSubsystemGameSpy)
-----------------------------------------------------------------------------*/




#endif	//#if WITH_UE3_NETWORKING
