// HuxleyGame_A.cpp - huxleygame.cpp reconstruction, slice A (functions 300-360 of huxleygame.idx,
// 0x1114A140 - 0x1114C0B0). Mostly native exec thunks. See HuxleyGame_A.NOTES.md.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

/*-----------------------------------------------------------------------------
	UHuxleySubsystem natives (virtual natives; registered through sub_11C7BF40)
-----------------------------------------------------------------------------*/

// 0x1114A140 [UHuxleySubsystem::execWriteProfileSettings]  vtbl +388
// 0x1114A1E0 [UHuxleySubsystem::execIGS_DeleteShopManager]  vtbl +392
// 0x1114A220 [UHuxleySubsystem::execIGS_GetItemIndex]  vtbl +396
/*-----------------------------------------------------------------------------
	AHuxleyMMOAnotherPlayer
-----------------------------------------------------------------------------*/

// 0x1114A300 [AHuxleyMMOAnotherPlayer::execPathCloseToTarget]
// 0x1114A3A0 generated: AHuxleyMMOAnotherPlayer::eventIsInCityZone  (HUXLEYGAME_IsInCityZone, returns UBOOL)

/*-----------------------------------------------------------------------------
	AHuxleyPawn
-----------------------------------------------------------------------------*/

// 0x1114A460 [AHuxleyPawn::execIsEditor]  vtbl +1004
// 0x1114A4A0 [AHuxleyPawn::execDrawCross]  vtbl +1008
// 0x1114A570 [AHuxleyPawn::execDrawArrow]  vtbl +1012
// 0x1114A670 [AHuxleyPawn::execForceMove]  vtbl +1016
// 0x1114A6F0 [AHuxleyPawn::execProcessHitCylinder]  vtbl +1020
// 0x1114A730 [AHuxleyPawn::execFixLocation]  vtbl +1024
// 0x1114A770 [AHuxleyPawn::execSetVisible]  vtbl +1028
// 0x1114A7F0 [AHuxleyPawn::execCompulsionTacticalMove]  vtbl +1032
// 0x1114A8D0 event-wrapper: AHuxleyPawn::eventHoldGameObject(AHuxleyCarriedObject*)  (HUXLEYGAME_HoldGameObject)

/*-----------------------------------------------------------------------------
	UHuxleyTableEntryData
-----------------------------------------------------------------------------*/

// 0x1114A970 [UHuxleyTableEntryData::execDuplicate]  vtbl +276 (UObject-range slot; virtual Duplicate)
/*-----------------------------------------------------------------------------
	AHuxleyPlayerController
-----------------------------------------------------------------------------*/

// 0x1114AB20 [AHuxleyPlayerController::execCloseLogFile]  vtbl +1036
// 0x1114AB60 [AHuxleyPlayerController::execGetFPS]  vtbl +1040
// 0x1114ABA0 [AHuxleyPlayerController::execIsLogFileOpen]  vtbl +1044
// 0x1114ABE0 [AHuxleyPlayerController::execIsServiceAlpha]  vtbl +1048
// 0x1114AC20 [AHuxleyPlayerController::execGetGameSequence]  vtbl +1052
// 0x1114AC90 [AHuxleyPlayerController::execMassiveInitialize]
// The call goes to nullsub_1158 (an empty function; Massive ad support is stubbed out in this build).
// 0x1114ACC0 [AHuxleyPlayerController::execCheckShake]
// Non-virtual member (the thunk reloads this into ecx before calling body 0x11236510).
// 0x1114AE50 [AHuxleyPlayerController::execUpdateShakeRotComponent]
// Non-virtual member, body 0x112365D0 (retn 0x14).
// 0x1114B000 [AHuxleyPlayerController::execBeginLoadTracking]  vtbl +1056
// 0x1114B040 [AHuxleyPlayerController::execAddPostProcessEffect]  vtbl +1060
// 0x1114B0B0 [AHuxleyPlayerController::execRemovePostProcessEffect]  vtbl +1064
// 0x1114B120 [AHuxleyPlayerController::execDeactivatePostProcess]  vtbl +1068
// 0x1114B190 [AHuxleyPlayerController::execActivatePostProcess]  vtbl +1072
// 0x1114B200 [AHuxleyPlayerController::execClientCancelPendingMapChange]  vtbl +1080
// 0x1114B240 [AHuxleyPlayerController::execPreserveCurrentLevels]  vtbl +1084
// 0x1114B280 [AHuxleyPlayerController::execSetGamma]  vtbl +1088
// 0x1114B2F0 [AHuxleyPlayerController::execRetrieveSystemSettingFromProfile]  vtbl +1096
// 0x1114B360 [AHuxleyPlayerController::execActivateMassiveAD]
// __stdcall in the binary (no this): the call is nullsub_97(bState), an empty function.
/*-----------------------------------------------------------------------------
	AHuxleyHUD / AHuxleyMultiHUDBase
-----------------------------------------------------------------------------*/

// 0x1114B400 [AHuxleyHUD::execDrawActorOverlays]  vtbl +792
// 0x1114B980 [AHuxleyMultiHUDBase::execNativeResetUISceneClientCanvasSize]  vtbl +796
/*-----------------------------------------------------------------------------
	AHuxleyGame
-----------------------------------------------------------------------------*/

// 0x1114B4E0 [AHuxleyGame::execLoadKismetSequence]  vtbl +800
// 0x1114B550 [AHuxleyGame::execUnloadKismetSequence]  vtbl +804
// 0x1114B5C0 [AHuxleyGame::execRegisterActorEvent]  vtbl +808
// 0x1114B650 [AHuxleyGame::execUnregisterActorEvent]  vtbl +812
// 0x1114B6E0 [AHuxleyGame::execLoadSubLevel]  vtbl +816
// 0x1114B7A0 [AHuxleyGame::execUnloadSubLevel]  vtbl +820
// 0x1114B820 [AHuxleyGame::execSendLeave]  vtbl +824
/*-----------------------------------------------------------------------------
	AHuxleyCTFFlag
-----------------------------------------------------------------------------*/

// 0x1114BA70 [AHuxleyCTFFlag::execDrawFlagStatusIcon]  vtbl +792
/*-----------------------------------------------------------------------------
	AHuxleyEnvActorDoorBase
-----------------------------------------------------------------------------*/

// 0x1114BC50 [AHuxleyEnvActorDoorBase::execSetLampStatNative]  vtbl +792
// 0x1114BCE0 [AHuxleyEnvActorDoorBase::execCheckEncroachment]  vtbl +796
// Compiler-generated / trivial functions in this range (no source; resolved from vtables.tsv / UClass ctor names):
//   0x1114A2F0, 0x1114A450  trivial-return-this (`return this`, one ignored int arg); no xrefs, owner unresolved
//   0x1114A910  static-class: AHuxleyPawn::StaticClass(), global 0x123F1320, GetPrivateStaticClass 0x11233B80, package "HuxleyGame"
//   0x1114A940  static-class: AHuxleyCharacter::StaticClass(), global 0x123F1324, GetPrivateStaticClass 0x11233C80 (UClass ctor name "HuxleyCharacter", size 2528)
//   0x1114B8E0  static-class: AHuxleyRadarDomRadarBoardNative::StaticClass(), global 0x123F1308, GetPrivateStaticClass 0x1122C6A0 (name "HuxleyRadarDomRadarBoardNative", size 708)
//   static-config-name (return L"Game"; each is the target compared in slot 0 HasUniqueStaticConfigName, found via vtables.tsv):
//     0x1114B4D0 UHuxleyBattleZoneData, 0x1114B8C0 UHuxleyInventoryData, 0x1114B960 AHuxleyReplicatedEmitter,
//     0x1114BA10 AHuxleyAttributeAttackActor, 0x1114BA60 AHuxleyCarriedObject, 0x1114BD70 AHuxleyLicenseManager
//   deleting-dtor (vtable +8): 0x1114AAD0 UHuxleyTableEntryData, 0x1114BE80 UHuxleyPhysicalMaterialProperty,
//     0x1114BF50 UHuxleyTypes, 0x1114BFF0 UHuxleyMapMusicInfo, 0x1114C0A0 UHuxleyMapInfoBase
//     (IDA mislabels the empty-dtor call as stdiobuf::~stdiobuf)
//   0x1114A3A0 event-wrapper: AHuxleyMMOAnotherPlayer::eventIsInCityZone (listed above)
