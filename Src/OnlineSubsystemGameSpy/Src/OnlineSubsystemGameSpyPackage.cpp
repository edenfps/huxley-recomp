/**
 * Package registration of OnlineSubsystemGameSpy (exe: AutoInitializeRegistrantsOnlineSubsystemGameSpy 0x10914F20,
 * AutoGenerateNamesOnlineSubsystemGameSpy 0x10914FD0, OnlineSubsystemGameSpyPackage.cpp lines 56/57 for the two classes).
 * Order in the exe: UOnlineGameInterfaceGameSpy, its native lookup, UOnlineSubsystemGameSpy, its native lookup; then the
 * 26 names (the delegate names, alphabetical) listed by AUTOGENERATE_NAME in the classes header.
 */

#include "OnlineSubsystemGameSpy.h"

#if WITH_UE3_NETWORKING

#define STATIC_LINKING_MOJO 1

// Register things.
#define NAMES_ONLY
#define AUTOGENERATE_NAME(name) FName ONLINESUBSYSTEMGAMESPY_##name;
#define AUTOGENERATE_FUNCTION(cls,idx,name) IMPLEMENT_FUNCTION(cls,idx,name)
#include "OnlineSubsystemGameSpyClasses.h"
#undef AUTOGENERATE_FUNCTION
#undef AUTOGENERATE_NAME
#undef NAMES_ONLY

// Register natives.
#define NATIVES_ONLY
#define NAMES_ONLY
#define AUTOGENERATE_NAME(name)
#define AUTOGENERATE_FUNCTION(cls,idx,name)
#include "OnlineSubsystemGameSpyClasses.h"
#undef AUTOGENERATE_FUNCTION
#undef AUTOGENERATE_NAME
#undef NATIVES_ONLY
#undef NAMES_ONLY

/**
 * Initialize registrants, basically calling StaticClass() to create the class and also
 * populating the lookup table.
 *
 * @param	Lookup	current index into lookup table
 */
void AutoInitializeRegistrantsOnlineSubsystemGameSpy( INT& Lookup )
{
	AUTO_INITIALIZE_REGISTRANTS_ONLINESUBSYSTEMGAMESPY;
}

/**
 * Auto generates names.
 */
void AutoGenerateNamesOnlineSubsystemGameSpy()
{
	#define NAMES_ONLY
	#define AUTOGENERATE_FUNCTION(cls,idx,name)
    #define AUTOGENERATE_NAME(name) ONLINESUBSYSTEMGAMESPY_##name = FName(TEXT(#name));
	#include "OnlineSubsystemGameSpyClasses.h"
	#undef AUTOGENERATE_FUNCTION
	#undef AUTOGENERATE_NAME
	#undef NAMES_ONLY
}

#endif	//#if WITH_UE3_NETWORKING
