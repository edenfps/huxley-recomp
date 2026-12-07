// HuxleyGame_16.cpp - huxleygame.cpp reconstruction, slice 16 (idx 1117-1161, 0x111695E0 - 0x1116BB90).
// Native exec thunks for UHuxleySubsystem / AHuxleyMMOAnotherPlayer / AHuxleyPlayerController / AHuxleyGameStats /
// AHuxleyGameReplicationInfo / UTextComponent / AHuxleyMMOCharacter / UHuxleyUIGenericDataStore / UHuxleyUIQuestState /
// UHuxleyAnimNodeSequence / UHuxleyCanvas / UHuxleyInventoryDataDescriptor / UHuxleyItemSystemHelper /
// UHuxleyProfileSettings / UUnitTestCase, plus two UObject::PostEditChange overrides.
// Generated pieces (dtors, deleting dtors, trivial ctors) are only listed in HuxleyGame_16.NOTES.md.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyGame_16.types.h"

/*-----------------------------------------------------------------------------
	UHuxleySubsystem
-----------------------------------------------------------------------------*/

// 0x111695E0 [UHuxleySubsystem::execSendTransmitSend]  (no name in the tags: the natives table slot for it is blank;
//   identified by parameter shape int,string x3,int x4 and the callee 0x111C8AD0 in huxleysubsystem.cpp)
// 0x111697D0 [UHuxleySubsystem::execSendTransmitSendSystem]
// 0x11169990 [UHuxleySubsystem::execSendBlockPlayerAdd]
// 0x11169A70 [UHuxleySubsystem::execSendCreateRoom]
// 0x11169C40 [UHuxleySubsystem::execSendJoinRoom]
// 0x11169D10 [UHuxleySubsystem::execGetTimeString]
/*-----------------------------------------------------------------------------
	AHuxleyMMOAnotherPlayer
-----------------------------------------------------------------------------*/

// 0x11169E00 [AHuxleyMMOAnotherPlayer::execPathInit]
// 0x11169E30 [AHuxleyMMOAnotherPlayer::execPathGetNode]
// 0x11169E70 [AHuxleyMMOAnotherPlayer::execPathMove]
//   the exe's PathMove (0x11165FF0) returns a value (eax) that the thunk ignores
/*-----------------------------------------------------------------------------
	AHuxleyPlayerController
-----------------------------------------------------------------------------*/

// 0x11169EF0 [AHuxleyPlayerController::execOpenLogFile]  vtable +1028
// 0x11169FA0 [AHuxleyPlayerController::execLogf]  vtable +1032
// 0x1116A050 [AHuxleyPlayerController::execServerAdmin]  vtable +1076
// 0x1116A100 [AHuxleyPlayerController::execSetResolution]  vtable +1092
/*-----------------------------------------------------------------------------
	AHuxleyGameStats
-----------------------------------------------------------------------------*/

// 0x1116A2E0 [AHuxleyGameStats::execGetMapFilename]
//   The thunk does not touch `this` (ecx is not passed to 0x11164CE0, which copies a global FString into the result).
/*-----------------------------------------------------------------------------
	AHuxleyGameReplicationInfo
-----------------------------------------------------------------------------*/

// 0x1116A3A0 [AHuxleyGameReplicationInfo::execFullyLoadPackage]
// 0x1116A450 [AHuxleyGameReplicationInfo::execUnloadPackage]  vtable +796 (slot 199)
/*-----------------------------------------------------------------------------
	UHuxleyPersonalBuffData / UHuxleyPersonalBuffSetterData  (editor-only property-change hooks)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS

// 0x1116A610 [UHuxleyPersonalBuffData vtable +88, slot 22 = PostEditChange(UProperty*)]  retn 4
//   The exe calls UObject::PostEditChange (0x1099F910) directly, not through UHuxleyTableEntryData.
void UHuxleyPersonalBuffData::PostEditChange(UProperty* PropertyThatChanged)
{
	if (PropertyThatChanged)
	{
		if (appStricmp(*PropertyThatChanged->GetName(), TEXT("Group")) == 0)
		{
			eventUpdateGroup();
		}
		if (appStricmp(*PropertyThatChanged->GetName(), TEXT("ModifierType")) == 0)
		{
			eventUpdateModifierType();
		}
	}
	eventSetDataTableEntryIndex();
	UObject::PostEditChange(PropertyThatChanged);
}

// 0x1116A7B0 [UHuxleyPersonalBuffSetterData vtable +88, slot 22 = PostEditChange(UProperty*)]  retn 4
void UHuxleyPersonalBuffSetterData::PostEditChange(UProperty* PropertyThatChanged)
{
	eventSetDataTableEntryIndex();
	UObject::PostEditChange(PropertyThatChanged);
}

#endif

/*-----------------------------------------------------------------------------
	UTextComponent
-----------------------------------------------------------------------------*/

// 0x1116A8C0 [UTextComponent::execSetText]  vtable +512
/*-----------------------------------------------------------------------------
	AHuxleyMMOCharacter
-----------------------------------------------------------------------------*/

// 0x1116A9E0 [AHuxleyMMOCharacter::execCopyCustomMesh]  vtable +1056
/*-----------------------------------------------------------------------------
	UHuxleyUIGenericDataStore
-----------------------------------------------------------------------------*/

// 0x1116AB60 [UHuxleyUIGenericDataStore::execGetDataProvider]  vtable +344
/*-----------------------------------------------------------------------------
	UHuxleyUIQuestState  (UIDataStoreSubscriber through the secondary vtable at this+0x450, as in HuxleyGame_06)
-----------------------------------------------------------------------------*/

// 0x1116AC10 [UHuxleyUIQuestState::execSetDataStoreBinding]  interface subobject @+0x450, slot 1 (+4)
// 0x1116ACF0 [UHuxleyUIQuestState::execGetDataStoreBinding]  interface subobject @+0x450, slot 2 (+8)
//   (untagged in the tsv; matches by position after execSetDataStoreBinding and the call shape: default -1, string result)
/*-----------------------------------------------------------------------------
	UHuxleyAnimNodeSequence
-----------------------------------------------------------------------------*/

// 0x1116AFF0 [UHuxleyAnimNodeSequence::execPlayAnimationSet]  vtable +396
/*-----------------------------------------------------------------------------
	UHuxleyCanvas
-----------------------------------------------------------------------------*/

// 0x1116B100 [UHuxleyCanvas::execHuxDrawText]  vtable +280
// 0x1116B250 [UHuxleyCanvas::execHuxStrLen]  vtable +288
// 0x1116B420 [UHuxleyCanvas::execHuxTextSize]  vtable +292
/*-----------------------------------------------------------------------------
	UHuxleyInventoryDataDescriptor
-----------------------------------------------------------------------------*/

// 0x1116B650 [UHuxleyInventoryDataDescriptor::execSetPropertyText]  vtable +276
// 0x1116B730 [UHuxleyInventoryDataDescriptor::execGetPropertyText]  vtable +280
/*-----------------------------------------------------------------------------
	UHuxleyItemSystemHelper
-----------------------------------------------------------------------------*/

// 0x1116B830 [UHuxleyItemSystemHelper::execByteStream2GenericItem]
//   ByteStream2GenericItem is 0x111D92B0 (thiscall; Data, nOffset and Item all passed by pointer).
/*-----------------------------------------------------------------------------
	UHuxleyProfileSettings
-----------------------------------------------------------------------------*/

// 0x1116BA10 [UHuxleyProfileSettings::execGetBindKeyFromCommand]  vtable +384
/*-----------------------------------------------------------------------------
	UUnitTestCase
-----------------------------------------------------------------------------*/

// 0x1116BB90 [UUnitTestCase::execTCCheck]  vtable +276

// Port3240_AutoTest.cpp (engine UUnitTestCommandlet) gets the class from here: the exe uses UUnitTestCase::StaticClass() directly
// (cached in 0x123F1D80), the engine library cannot see the HuxleyGame class header.
UClass* Port3240_UnitTestCaseClass()
{
	return UUnitTestCase::StaticClass();
}
