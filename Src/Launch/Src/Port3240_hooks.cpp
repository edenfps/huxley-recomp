/*=============================================================================
	Port3240_hooks.cpp: game-provided hooks the Gears engine code calls, for the Huxley (UE3 3240) game.

	The 2007 engine sources call a handful of functions the game has to supply
	(Gears defines them in WarfareGame/Src/WarfareGame.cpp and UnUI.cpp). In the 3240 exe
	(HuxleyMMOGame.exe 2010-06-21) the corresponding engine functions do not call anything at those
	points, so the Huxley definitions are empty. How each was checked against the exe:

	  HACK_CL193534                              UObject::ProcessInternal (UnCorSc.cpp) compares the function
	                                             name with "DisplayErrorMessageBox"; that string, "CleanupUngracefulReturnToMenu"
	                                             and "warstart" are not in the exe at all.
	  LateNightListPlayNATHack                   UnUIObjects.cpp ListPlay NAT hack; no such call in the exe.
	  WarfareSpecificConnectionFailedHack        UnGame/UnPenLev/UnWorld connection failure paths; the strings it
	                                             sets ("WarfareGameResources", "...UnableToConnect_Message",
	                                             "...ContentNeeded_Message") are not in the exe.
	  WarfareSpecificMakeSureToRespondToCloseNotify  UnGame.cpp; no AWarPC in the exe ("CloseNotify" only appears as an
	                                             engine NetConnection string).
	  appOnDownloadableContentChanged            DownloadableContent.cpp; the DLC strings that are in the exe
	                                             ("Merged DLC config file", "DLCDummy") have no code references and no
	                                             game hook is invoked after them.

	When the Engine sources are ported to the 3240 layout these call sites should simply be deleted; the empty
	definitions keep the 2007 engine sources linking until then.
=============================================================================*/

#include "LaunchPrivate.h"

#if GAMENAME == HUXLEYGAME

// PORT3240: the Gears hook call sites (HACK_CL193534, LateNightListPlayNATHack, WarfareSpecificConnectionFailedHack,
// WarfareSpecificMakeSureToRespondToCloseNotify, appOnDownloadableContentChanged) are removed from the engine, like the exe.

// AutoInitializeRegistrantsHuxleyEd: UnrealEd/Src/Port3240_HuxleyEd.cpp

#endif	// GAMENAME == HUXLEYGAME
