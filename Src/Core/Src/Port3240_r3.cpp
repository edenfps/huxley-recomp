/*=============================================================================
	Port3240_r3.cpp: C++ entry points of the Webzen PropertyLazyLoad feature (Object.uc //{{HuxleyEngine {{PropertyLazyLoad)
	that HuxleyMMOGame.exe's Huxley code calls directly. Added for the recomp link wave R3.

	In the exe these are UObject members (LoadLazyLoadable 0x109ACC80, UnloadLazyLoadable 0x1099DFD0) and the two virtual
	script-event wrappers PropertyLoaded 0x109A56A0 / PropertyUnloaded 0x109A56C0 (vtable slots 14 / 15). The 2007-tree UObject
	header has none of them, and the header is not touched here, so they are free functions taking the object first.

	The lazy-load runtime is in Port3240_object.cpp (UObject::LoadLazyLoadable / UnloadLazyLoadable / PropertyLoaded /
	PropertyUnloaded, which are real members now); these free functions are the entry points the recomp links against.
=============================================================================*/

#include "CorePrivate.h"

/** 0x109A56A0: UObject::PropertyLoaded, the default implementation of the script event PropertyLoaded (non-virtual call: used as Super). */
void Port3240_Object_PropertyLoaded( UObject* Object, FName PropertyName, INT Param )
{
	Object->UObject::PropertyLoaded( PropertyName, Param );
}

/** 0x109A56C0: UObject::PropertyUnloaded, the default implementation of the script event PropertyUnloaded (non-virtual call: used as Super). */
void Port3240_Object_PropertyUnloaded( UObject* Object, FName PropertyName, INT Param )
{
	Object->UObject::PropertyUnloaded( PropertyName, Param );
}

/** 0x109ACC80: UObject::LoadLazyLoadable(FName PropertyName, UBOOL bAsync, UObject* CallbackOwner, INT CallbackParam). */
void Port3240_Object_LoadLazyLoadable( UObject* Object, FName PropertyName, UBOOL bAsync, UObject* CallbackOwner, INT CallbackParam )
{
	Object->LoadLazyLoadable( PropertyName, bAsync, CallbackOwner, CallbackParam );
}

/**
 * 0x1099DFD0: UObject::UnloadLazyLoadable(FName PropertyName, UBOOL bUnused, UObject* CallbackOwner, INT CallbackParam). Only acts in
 * the game (not the editor). The exe takes one more argument than the script native; it is never read (the callers pass TRUE).
 */
void Port3240_Object_UnloadLazyLoadable( UObject* Object, FName PropertyName, UBOOL bUnused, UObject* CallbackOwner, INT CallbackParam )
{
	Object->UnloadLazyLoadable( PropertyName, bUnused, CallbackOwner, CallbackParam );
}
