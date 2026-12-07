// HuxleyGame_09.cpp - huxleygame.cpp reconstruction, slice 09 (idx 590-759, 0x111563F0 - 0x111596B0, 170 functions).
// 25 native exec thunks (HuxleyUI widget natives, written below), 3 commandlet StaticConstructors (written as helpers),
// 142 generated functions (struct operator=, TArray element accessors, IMPLEMENT_CLASS pieces) which are only listed in
// HuxleyGame_09.NOTES.md. See that file for the full table.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"	// UHuxleyPkgInfoCommandlet

/*-----------------------------------------------------------------------------
	UHuxleyUISpiderChart   (0x111563F0 - 0x111565B0)
	SetValues (0x11156?) and SetValue (0x11156310) belong to the previous slice.
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	UUIEventButton   (0x11156680 - 0x11156740)
	The thunks go through the IUIDataStoreSubscriber sub-object of UUIButton, whose vptr sits at this+0x46C (not through
	UUIEventButton's own vtable). The reference engine headers have no such interface in UUIButton, so the call is made
	through a local mirror of the interface vtable. Slots 0..2 and 4 are not exercised by this slice.
-----------------------------------------------------------------------------*/

struct FHxDataStoreSubscriberIface
{
	virtual void Slot0() = 0;	// +0
	virtual void Slot1() = 0;	// +4
	virtual void Slot2() = 0;	// +8
	virtual UBOOL RefreshSubscriberValue(INT BindingIndex) = 0;	// +12 (slot 3)
	virtual void Slot4() = 0;	// +16
	virtual void ClearBoundDataStores() = 0;	// +20 (slot 5)
};

/*-----------------------------------------------------------------------------
	UHuxleyUIInputBinder   (0x111568B0)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
#endif

/*-----------------------------------------------------------------------------
	UHuxleyBattle*Panel::execIsEditor   (all -> vtable +708, slot 177)
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	UHuxleyUIEditBox / UHuxleyUIEditBox_Chat / UHuxleyUILabel
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIWidgetList / UHuxleyUIInputBindingList
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
#endif

#if RECOMP_PENDING_DECLS
#endif

/*-----------------------------------------------------------------------------
	UHuxleyParticleSystemComponent
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	Commandlet StaticConstructors  (0x11157750, 0x11157790, 0x11157820)
	Passed as the 12th argument of the UClass constructor from the three commandlet classes' IMPLEMENT_CLASS
	(HuxleyGame.cpp lines 296, 345 and 2472). The commandlet classes are C++-only and are not in the generated headers, so the bodies are written
	as helpers on UCommandlet. The exe writes the whole 5-bit UCommandlet flag group at this+0x80 in one go
	(`flags & ~0x1F | N`); bit order is IsServer, IsClient, IsEditor, LogToConsole, ShowErrorCount.
-----------------------------------------------------------------------------*/

// 0x11157750 UHuxleyLevelCheckCommandlet::StaticConstructor   (flags = 0b10011)
static void HuxleyLevelCheckCommandlet_StaticConstructor(UCommandlet* This)
{
	This->IsServer = 1;
	This->IsClient = 1;
	This->IsEditor = 0;
	This->LogToConsole = 0;
	This->ShowErrorCount = 1;
}

// 0x11157790 UHuxleyReplaceActorCommandlet::StaticConstructor   (flags = 0b10111)
static void HuxleyReplaceActorCommandlet_StaticConstructor(UCommandlet* This)
{
	This->IsServer = 1;
	This->IsClient = 1;
	This->IsEditor = 1;
	This->LogToConsole = 0;
	This->ShowErrorCount = 1;
}

// 0x11157820 UHuxleyPkgInfoCommandlet::StaticConstructor   (flags = 0b10111)
static void HuxleyPkgInfoCommandlet_StaticConstructor(UCommandlet* This)
{
	This->IsServer = 1;
	This->IsClient = 1;
	This->IsEditor = 1;
	This->LogToConsole = 0;
	This->ShowErrorCount = 1;
}

/** Wired as the class's third registration callback (exe GetPrivateStaticClass 0x1118B0E0 passes 0x11157820). */
void UHuxleyPkgInfoCommandlet::InitializeIntrinsicPropertyValues()
{
	HuxleyPkgInfoCommandlet_StaticConstructor(this);
}

/*-----------------------------------------------------------------------------
	Generated, not written as source (see HuxleyGame_09.NOTES.md for every address):
	  0x111579A0 - 0x11157CF0 (54)  struct operator= (trivial: returns this, argument ignored)
	  0x11157D10 - 0x11158100 (49)  TArray<T>::operator()/operator[] returning &Data[Index] (element sizes in the notes)
	  0x11158130 - 0x111596B0 (39)  IMPLEMENT_CLASS pieces: InitializePrivateStaticClass,
	                                HasUniqueStaticConfigName (slot 0), HasParentClassChanged (slot 1)
-----------------------------------------------------------------------------*/
