// HuxleyGap_VtFix.cpp - overrides retail has that the earlier slices did not declare (vtable diff retail vs recompiled exe, 2026-11-24;
// report: scratchpad vtdiff\REPORT.md). Every function here is a real retail override whose address is given in front of it:
//   * 14 hand-written native replication lists (GetOptimizedRepList, slot 82), the rest of the family HuxleyGap_24.cpp started;
//   * UHuxleySettingsDataStore::OnRegister / OnCommit, UHuxleyAnimBlendBase::TickAnim;
//   * the autotest Kismet actions UHuxleySeqAct_AssertProperty (DrawSeqObj / Activated / PostEditChange) and
//     UHuxleySeqAct_TestFinish::Activated, with the three small AutoTest.cpp helpers they use;
//   * UHuxleySeqVar_Dialog::GetObjectRef / GetValueStr and UUIAction_RaiseEvent::Activated (both HuxleyMMOGame package classes;
//     UUIAction_RaiseEvent is NOT an engine class: its IMPLEMENT_CLASS names package "Engine" only through the package cache).
// The declarations are in HuxleyGap_VtFix.decls.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "../HuxleySequence/HuxleySequence_01.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	Replication lists (vtable slot 82, +328). Same method as HuxleyGap_24.cpp: the engine's DOREP / DOREPARRAY macros, the common flag
	decoding is  Role == ROLE_Authority (+0x66 == 3),  bNetInitial (+0x80 bit 29),  bNetOwner (+0x80 bit 30),  bNetDirty (+0x84 bit 7).
	Several lists test CLASS_NativeReplication (0x800) of their own class first; the exe reads it from the class object.
-----------------------------------------------------------------------------*/

// 0x112806A0  Super = AHuxleyMultiPlayerReplicationInfo (0x1127DE00). The cached-object array is only sent when the count changed (and the count
// is written back into the Recent copy, like a replicated property would be); RepParts / RepWeapons are unrolled in the exe.
INT* AHuxleyBattlePlayerReplicationInfo::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (bNetDirty)
	{
		if (CachedObjectCount != ((AHuxleyBattlePlayerReplicationInfo*)Recent)->CachedObjectCount)
		{
			DOREPARRAY(HuxleyBattlePlayerReplicationInfo, RepCachedObjects);
			((AHuxleyBattlePlayerReplicationInfo*)Recent)->CachedObjectCount = CachedObjectCount;
		}
		DOREPARRAY(HuxleyBattlePlayerReplicationInfo, RepParts);
		DOREPARRAY(HuxleyBattlePlayerReplicationInfo, RepWeapons);
		DOREP(HuxleyBattlePlayerReplicationInfo, bRage);
		if (bNetOwner)
		{
			DOREP(HuxleyBattlePlayerReplicationInfo, RageCount);
			DOREP(HuxleyBattlePlayerReplicationInfo, bBattleHighRank);
			DOREP(HuxleyBattlePlayerReplicationInfo, MyBattleQTDurability);
		}
	}
	return Ptr;
}

// 0x11281A60  Super = AHuxleyBattlePlayerReplicationInfo (0x112806A0, direct)
INT* AHuxleyCTFPlayerReplicationInfo::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = AHuxleyBattlePlayerReplicationInfo::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (Role == ROLE_Authority && bNetDirty && bNetOwner)
	{
		DOREP(HuxleyCTFPlayerReplicationInfo, CaptureFlagBP);
		DOREP(HuxleyCTFPlayerReplicationInfo, ReturnFlagBP);
		DOREP(HuxleyCTFPlayerReplicationInfo, GoalFlagBP);
	}
	return Ptr;
}

// 0x11281FF0  Super = AHuxleyBattlePlayerReplicationInfo (direct). Class flag test (CLASS_NativeReplication) of its own class first.
INT* AHuxleyMacbethPlayerReplicationInfo::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = AHuxleyBattlePlayerReplicationInfo::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if ((StaticClass()->ClassFlags & CLASS_NativeReplication) && Role == ROLE_Authority && bNetDirty)
	{
		DOREP(HuxleyMacbethPlayerReplicationInfo, bMacbeth);
		if (bNetOwner)
		{
			DOREP(HuxleyMacbethPlayerReplicationInfo, TotalMBDamage);
			DOREP(HuxleyMacbethPlayerReplicationInfo, CurrentMBDamage);
			DOREP(HuxleyMacbethPlayerReplicationInfo, MacbethKillBP);
			DOREP(HuxleyMacbethPlayerReplicationInfo, MacbethKillAssistBP);
		}
	}
	return Ptr;
}

// 0x11281800  Super = AHuxleyBattlePlayerReplicationInfo (direct)
INT* AHuxleyPickupPlayerReplicationInfo::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = AHuxleyBattlePlayerReplicationInfo::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (Role == ROLE_Authority && bNetDirty && bNetOwner)
	{
		DOREP(HuxleyPickupPlayerReplicationInfo, PartsPickupBP);
	}
	return Ptr;
}

// 0x112818D0  Super = AHuxleyBattlePlayerReplicationInfo (direct)
INT* AHuxleyRadarDomPlayerReplicationInfo::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = AHuxleyBattlePlayerReplicationInfo::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (Role == ROLE_Authority && bNetDirty && bNetOwner)
	{
		DOREP(HuxleyRadarDomPlayerReplicationInfo, RadarDomBP);
		DOREP(HuxleyRadarDomPlayerReplicationInfo, RadarReleaseBP);
		DOREP(HuxleyRadarDomPlayerReplicationInfo, RadarDefenceBP);
	}
	return Ptr;
}

// 0x112810E0  Super = AGameReplicationInfo (0x10B30A70). CLASS_NativeReplication of its own class, Role and bNetDirty gate everything; the
// squads go on every dirty pass, the room data only on the initial one. BattleRoomName is the FString NEQ (_wcsicmp).
INT* AHuxleyMultiGameReplicationInfo::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (!(StaticClass()->ClassFlags & CLASS_NativeReplication) || Role != ROLE_Authority || !bNetDirty)
	{
		return Ptr;
	}
	DOREPARRAY(HuxleyMultiGameReplicationInfo, HuxleySquads);
	if (!bNetInitial)
	{
		return Ptr;
	}
	DOREP(HuxleyMultiGameReplicationInfo, bSimulationBattle);
	DOREP(HuxleyMultiGameReplicationInfo, BattleRoomName);
	DOREP(HuxleyMultiGameReplicationInfo, bPublicRoom);
	DOREP(HuxleyMultiGameReplicationInfo, BattleRoomID);
	DOREP(HuxleyMultiGameReplicationInfo, bRageMode);
	DOREP(HuxleyMultiGameReplicationInfo, MaxRageCount);
	return Ptr;
}

// 0x11280EE0  Super = AHuxleyGameObjective (0x1127C320, direct)
INT* AHuxleyRadarDomObjective::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = AHuxleyGameObjective::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (bNetDirty)
	{
		DOREP(HuxleyRadarDomObjective, DirVecZ);
		DOREP(HuxleyRadarDomObjective, RepLoc);
	}
	return Ptr;
}

// 0x11282260  Super = AHuxleyRadarDomObjective (0x11280EE0, direct). Unlike its parent also sent on the initial bunch.
INT* AHuxleyRadarDomRadarBaseNative::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = AHuxleyRadarDomObjective::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (bNetDirty || bNetInitial)
	{
		DOREP(HuxleyRadarDomRadarBaseNative, RadarState);
		DOREP(HuxleyRadarDomRadarBaseNative, AttackerTeamIndex);
		DOREP(HuxleyRadarDomRadarBaseNative, GaugeValue);
		DOREP(HuxleyRadarDomRadarBaseNative, ActiveWarningSystemEvent);
		DOREP(HuxleyRadarDomRadarBaseNative, DisableWarningSystemEvent);
		DOREP(HuxleyRadarDomRadarBaseNative, PlayWorkingSoundEvent);
		DOREP(HuxleyRadarDomRadarBaseNative, StopWorkingSoundEvent);
		DOREP(HuxleyRadarDomRadarBaseNative, SetAntennaRotaionEvent);
	}
	return Ptr;
}

// 0x11281010  Super = AActor (0x10B276B0, direct)
INT* AHuxleyRadarDomRadarBoardNative::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = AActor::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (bNetDirty)
	{
		DOREP(HuxleyRadarDomRadarBoardNative, RepLoc);
	}
	return Ptr;
}

// 0x11281620  Super = AReplicationInfo (0x10B294F0)
INT* AHuxleyPickupTeamInfo::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (Role == ROLE_Authority)
	{
		if (bNetDirty)
		{
			DOREP(HuxleyPickupTeamInfo, GatherScore);
			DOREP(HuxleyPickupTeamInfo, GatherAccumulationScore);
			DOREP(HuxleyPickupTeamInfo, RepairScore);
		}
		if (bNetInitial)
		{
			DOREP(HuxleyPickupTeamInfo, PickupTeamIndex);
		}
	}
	return Ptr;
}

// 0x11280CB0  Super = AReplicationInfo (0x10B294F0). The viewer's PRI (Channel->Connection->Actor->PlayerReplicationInfo, cast with 0x112522E0)
// decides who gets the squad's size and name: only the members of that very squad.
INT* AHuxleySquadInfo::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (Role == ROLE_Authority)
	{
		APlayerController* ViewerPC = Channel->Connection->Actor;
		AHuxleyMultiPlayerReplicationInfo* ViewerPRI = NULL;
		if (ViewerPC)
		{
			ViewerPRI = Cast<AHuxleyMultiPlayerReplicationInfo>(ViewerPC->PlayerReplicationInfo);		// 0x112522E0
		}
		if (bNetInitial)
		{
			DOREP(HuxleySquadInfo, SquadIndex);
			DOREP(HuxleySquadInfo, TeamIndex);
		}
		if (bNetDirty && ViewerPRI && ViewerPRI->HuxleySquadInfo == this)
		{
			DOREP(HuxleySquadInfo, Size);
			DOREP(HuxleySquadInfo, SquadName);
		}
	}
	return Ptr;
}

// 0x11281BF0  Super = AHuxleyVehicle (0x1127C7E0). The vector / rotator groups go on the dirty and the initial pass (rMeshRot: only the
// high 24 bits are compared, the engine's FRotator NEQ).
INT* AHuxleySpawnPoolBase::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (Role == ROLE_Authority && (bNetDirty || bNetInitial))
	{
		DOREP(HuxleySpawnPoolBase, vCrackTran);
		DOREP(HuxleySpawnPoolBase, vEffectTran);
		DOREP(HuxleySpawnPoolBase, rMeshRot);
		DOREP(HuxleySpawnPoolBase, fSumTime);
	}
	return Ptr;
}

// 0x112814C0  Super = AHuxleyWeapon (0x1127BC80). Inquisitor is an object (CanSerializeObject path of NEQ).
INT* AHuxleyWeapon_InquisitorBase::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if (bNetDirty && bNetOwner)
	{
		DOREP(HuxleyWeapon_InquisitorBase, Inquisitor);
		DOREP(HuxleyWeapon_InquisitorBase, bExistInquisitor);
	}
	return Ptr;
}

// 0x11281E40  Super = AActor (0x10B276B0, direct). CLASS_NativeReplication of its own class gates the whole list.
INT* AHuxleyEnvActorDoorBase::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	Ptr = AActor::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
	if ((StaticClass()->ClassFlags & CLASS_NativeReplication) && Role == ROLE_Authority)
	{
		DOREP(HuxleyEnvActorDoorBase, LampStatFront);
		DOREP(HuxleyEnvActorDoorBase, LampStatBack);
		if (bNetInitial || bNetDirty)
		{
			DOREP(HuxleyEnvActorDoorBase, NowStat);
		}
	}
	return Ptr;
}

/*-----------------------------------------------------------------------------
	UHuxleySettingsDataStore / UHuxleyAnimBlendBase
-----------------------------------------------------------------------------*/

// 0x111F65D0  vtable slot 81 +324 = UUIDataStore::OnRegister: forwards to the script event of the same name
void UHuxleySettingsDataStore::OnRegister(ULocalPlayer* PlayerOwner)
{
	eventOnRegister(PlayerOwner);
}

// 0x111F6610  vtable slot 78 +312 = UUIDataStore::OnCommit: forwards to the script event Commit
void UHuxleySettingsDataStore::OnCommit()
{
	eventCommit();
}

// 0x1125ADC0  vtable slot 74 +296 = UAnimNode::TickAnim(DeltaSeconds, TotalWeight): the blend list only ticks while bStopTick is clear
// (the other blend classes of this file used to call UAnimNodeBlendList::TickAnim directly with a comment "inlined").
void UHuxleyAnimBlendBase::TickAnim(FLOAT DeltaSeconds, FLOAT TotalWeight)
{
	if (!bStopTick)
	{
		Super::TickAnim(DeltaSeconds, TotalWeight);		// 0x10D62610
	}
}

/*-----------------------------------------------------------------------------
	autotest.cpp: the Kismet test actions talk to the running UAutoTestCommandlet (exe 0x123F1D70), which is the engine's
	Port3240_AutoTest.cpp (GAutoTestCommandlet, appTestLog 0x1126E960, FinishTestLevel 0x11270790, PrintSummary 0x1126F0F0).
-----------------------------------------------------------------------------*/
#include "Port3240_AutoTestCommandlets.h"

// 0x1126FA90: reports a failed assertion. With a running test commandlet it counts as a failed check (and a failed case once); otherwise it
// is just logged. In every case the text is also sent to every local PlayerController (ClientMessage).
static void HxAssertFailed(USequenceOp* Op)
{
	const FString Message = FString::Printf(TEXT("Assertion Failed on %s (%s)"), *Op->GetName(), *Op->ObjComment);
	UAutoTestCommandlet* Commandlet = GAutoTestCommandlet;
	if (Commandlet)
	{
		appTestLog(NAME_Error, *Message);
		Commandlet->NumErrors++;
		if (!Commandlet->bCurrentTestFailed)
		{
			Commandlet->NumFailedTests++;
		}
		Commandlet->bCurrentTestFailed = 1;
	}
	else
	{
		appTestLog(NAME_Log, *Message);
	}
	for (AController* Controller = GWorld->GetFirstController(); Controller != NULL; Controller = Controller->NextController)		// 0x10AD2C00
	{
		if (Controller->IsA(APlayerController::StaticClass()))
		{
			((APlayerController*)Controller)->eventClientMessage(Message, NAME_None, 0.f);		// 0x10B88F10
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_AssertProperty   (autotest.cpp)
-----------------------------------------------------------------------------*/

// 0x1126EB60  vtable slot 72 +288 = USequenceObject::DrawSeqObj (base 0x10FDE560 = USequenceOp::DrawSeqObj). Draws the property name and below it
// "<operator> <value>" in dark red (a copy shifted by one pixel in a darker red first).
void UHuxleySeqAct_AssertProperty::DrawSeqObj(FCanvas* Canvas, UBOOL bSelected, UBOOL bMouseOver, INT MouseOverConnType,
	INT MouseOverConnIndex, FLOAT MouseOverTime)
{
	USequenceAction::DrawSeqObj(Canvas, bSelected, bMouseOver, MouseOverConnType, MouseOverConnIndex, MouseOverTime);	// 0x10FDE560

	const TCHAR* Operator = NULL;
	switch (Condition)
	{
		case 0: Operator = TEXT("=="); break;
		case 1: Operator = TEXT("!="); break;
		case 2: Operator = TEXT("<"); break;
		case 3: Operator = TEXT("<="); break;
		case 4: Operator = TEXT(">"); break;
		case 5: Operator = TEXT(">="); break;
		default: break;
	}
	check(Operator != NULL);						// ".\Src\AutoTest.cpp" line 786
	const FString Text = FString::Printf(TEXT("%s %s"), Operator, *Value);

	const INT X = ObjPosX + 20;
	const INT Y = ObjPosY + 25;
	FLinearColor TextColor(FColor(200, 10, 10, 255));		// FColor -> FLinearColor 0x10A1E590
	::DrawString(Canvas, (FLOAT)X, (FLOAT)Y, *PropertyName, GEngine->SmallFont, TextColor, 1.0f, 1.0f);		// 0x10CB8820; GEngine +0x58

	INT XL = 0, YL = 0;
	StringSize(GEngine->SmallFont, XL, YL, *PropertyName);			// 0x10CB1DC0
	FLinearColor ShadowColor(FColor(100, 10, 10, 255));
	::DrawString(Canvas, (FLOAT)(X + 1), (FLOAT)(Y + YL), *Text, GEngine->SmallFont, ShadowColor, 1.0f, 1.0f);
	TextColor = FLinearColor(FColor(200, 10, 10, 255));
	::DrawString(Canvas, (FLOAT)X, (FLOAT)(Y + YL), *Text, GEngine->SmallFont, TextColor, 1.0f, 1.0f);
}

// 0x1126FCD0  vtable slot 87 +348 = USequenceOp::Activated. For every valid object linked to the "Target" variable the property named
// PropertyName (path syntax of HxSeq_FindPropertyAddress) is compared with the expected value of its type and the Condition decides.
// Type rules of the exe: object = pointer difference, byte / int = integer difference, float = sign of the float difference, Vector
// struct = its length against FloatValue (any other struct counts as 0), string / name = case-insensitive compare, bool = the WHOLE
// dword at the property address != 0 against BoolValue (not masked, as in the exe).
void UHuxleySeqAct_AssertProperty::Activated()
{
	TArray<UObject*> TargetObjs;
	HxSeq_GetValidObjectVars(this, TEXT("Target"), TargetObjs);		// 0x112547C0

	if (PropertyName.Len() == 0)
	{
		if (!FName::SafeSuppressed((EName)760))
		{
			GLog->Logf((EName)760, TEXT("Assert : PropertyName not set for %s"), *GetName());
		}
		HxAssertFailed(this);
		return;
	}
	if (TargetObjs.Num() == 0)
	{
		if (!FName::SafeSuppressed((EName)760))
		{
			GLog->Logf((EName)760, TEXT("Assert : Target Object not linked to %s"), *GetName());
		}
		HxAssertFailed(this);
		return;
	}

	for (INT TargetIndex = 0; TargetIndex < TargetObjs.Num(); TargetIndex++)
	{
		UObject* Target = TargetObjs(TargetIndex);
		UProperty* Prop = NULL;
		BYTE* Addr = HxSeq_FindPropertyAddress(Target, *PropertyName, Prop);		// 0x11254DE0
		if (Prop == NULL || Addr == NULL)
		{
			if (!FName::SafeSuppressed((EName)760))
			{
				GLog->Logf((EName)760, TEXT("Cannot find property %s of %s"), *PropertyName, *Target->GetName());
			}
			HxAssertFailed(this);
			return;
		}

		INT Compare = 0;
		FString Text;
		FLOAT Number = 0.f;
		if (Prop->IsA(UObjectProperty::StaticClass()))
		{
			Compare = (*(UObject**)Addr != ObjValue);
		}
		else if (Prop->IsA(UByteProperty::StaticClass()))
		{
			Compare = (INT)*Addr - IntValue;
		}
		else if (Prop->IsA(UIntProperty::StaticClass()))
		{
			Compare = *(INT*)Addr - IntValue;
		}
		else if (Prop->IsA(UFloatProperty::StaticClass()) || Prop->IsA(UStructProperty::StaticClass()))
		{
			if (Prop->IsA(UFloatProperty::StaticClass()))
			{
				Number = *(FLOAT*)Addr;
			}
			else if (((UStructProperty*)Prop)->Struct->GetFName() == NAME_Vector)
			{
				Number = ((FVector*)Addr)->Size();									// 0x109F24C0
			}
			const FLOAT Difference = Number - FloatValue;
			Compare = (Difference == 0.f) ? 0 : (Difference <= 0.f ? -1 : 1);
		}
		else if (Prop->IsA(UStrProperty::StaticClass()))
		{
			Compare = appStricmp(**(FString*)Addr, *StringValue);
		}
		else if (Prop->IsA(UNameProperty::StaticClass()))
		{
			Compare = appStricmp(*((FName*)Addr)->ToString(), *StringValue);
		}
		else if (Prop->IsA(UBoolProperty::StaticClass()))
		{
			Compare = (*(INT*)Addr != 0) - (BoolValue ? 1 : 0);
		}
		else
		{
			if (!FName::SafeSuppressed((EName)760))
			{
				GLog->Logf((EName)760, TEXT("Unknown property type of %s"), *PropertyName);
			}
			HxAssertFailed(this);
			return;
		}

		UBOOL bPassed = FALSE;
		switch (Condition)
		{
			case 0: bPassed = (Compare == 0); break;
			case 1: bPassed = (Compare != 0); break;
			case 2: bPassed = (Compare < 0); break;
			case 3: bPassed = (Compare <= 0); break;
			case 4: bPassed = (Compare > 0); break;
			case 5: bPassed = (Compare >= 0); break;
			default: break;
		}
		if (!bPassed)
		{
			FString ValueText;
			Prop->ExportTextItem(ValueText, Addr, NULL, Target, 0);			// vtable +320
			if (!FName::SafeSuppressed((EName)760))
			{
				GLog->Logf((EName)760, TEXT("Failed Assertion %s : value %s"), *PropertyName, *ValueText);
			}
			HxAssertFailed(this);
			return;
		}
	}
}

// 0x11270370  vtable slot 22 +88 = UObject::PostEditChange(UProperty*): when the Value text was edited it is parsed into every typed
// value member (ObjValue / IntValue / FloatValue / StringValue / BoolValue) so Activated can compare against whichever one matches.
void UHuxleySeqAct_AssertProperty::PostEditChange(UProperty* PropertyThatChanged)
{
	if (appStricmp(*PropertyThatChanged->GetName(), TEXT("Value")) == 0)
	{
		UProperty* ObjProperty = FindField<UProperty>(GetClass(), TEXT("ObjValue"));
		check(ObjProperty);						// ".\Src\AutoTest.cpp" line 735
		ObjProperty->ImportText(*Value, (BYTE*)&ObjValue, 0, this, NULL);
		UProperty* IntProperty = FindField<UProperty>(GetClass(), TEXT("IntValue"));
		check(IntProperty);						// line 739
		IntProperty->ImportText(*Value, (BYTE*)&IntValue, 0, this, NULL);
		UProperty* FloatProperty = FindField<UProperty>(GetClass(), TEXT("FloatValue"));
		check(FloatProperty);					// line 743
		FloatProperty->ImportText(*Value, (BYTE*)&FloatValue, 0, this, NULL);
		UProperty* StringProperty = FindField<UProperty>(GetClass(), TEXT("StringValue"));
		check(StringProperty);					// line 747
		StringProperty->ImportText(*Value, (BYTE*)&StringValue, 0, this, NULL);
		UProperty* BoolProperty = FindField<UProperty>(GetClass(), TEXT("BoolValue"));
		check(BoolProperty);					// line 751
		BoolProperty->ImportText(*Value, (BYTE*)this + BoolProperty->Offset, 0, this, NULL);
	}
	USequenceAction::PostEditChange(PropertyThatChanged);		// 0x10FD9BB0
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_TestFinish   (autotest.cpp)
-----------------------------------------------------------------------------*/

// 0x11270790  vtable slot 87 +348 = USequenceOp::Activated (not calling the base). Does nothing outside an autotest run; during one it flushes the
// test log and starts the next test level (or prints the summary and exits).
void UHuxleySeqAct_TestFinish::Activated()
{
	UAutoTestCommandlet::FinishTestLevel();		// 0x11270790 (the body is the commandlet's, inlined in the exe)
}

/*-----------------------------------------------------------------------------
	UHuxleySeqVar_Dialog / UUIAction_RaiseEvent   (HuxleyMMOGame package)
-----------------------------------------------------------------------------*/

// 0x11283370  vtable slot 91 +364 = USequenceVariable::GetObjectRef: the variable's object is the dialog data of the first local
// PlayerController, asked from the script event GetDialogData; nothing is cached (ObjValue is reset on every call).
UObject** UHuxleySeqVar_Dialog::GetObjectRef(INT Idx)
{
	ObjValue = NULL;
	for (AController* Controller = GWorld->GetFirstController(); Controller != NULL; Controller = Controller->NextController)		// 0x10AD2C00
	{
		if (ObjValue != NULL)
		{
			break;
		}
		if (Controller->IsA(APlayerController::StaticClass()))
		{
			ObjValue = eventGetDialogData((APlayerController*)Controller);
		}
	}
	return (Idx == 0) ? &ObjValue : NULL;
}

// 0x11283EC0  vtable slot 92 +368 = USequenceVariable::GetValueStr: the variable's name
FString UHuxleySeqVar_Dialog::GetValueStr()
{
	return VarName.ToString();			// 0x10996120
}

// 0x11283B30  vtable slot 87 +348 = USequenceOp::Activated. Raises the EventHandler delegate once per target that is a UIObject: the delegate's
// object is replaced by the target before each call, and nothing is called when the delegate has no function or its object (or this
// action, when it has none) is pending kill. Then the base action (0x10CDBA90).
void UUIAction_RaiseEvent::Activated()
{
	for (INT TargetIndex = 0; TargetIndex < Targets.Num(); TargetIndex++)
	{
		UObject* Target = Targets(TargetIndex);
		if (Target != NULL && Target->IsA(UUIObject::StaticClass()))			// class getter 0x10D0C730 (UIObject)
		{
			if (__EventHandler__Delegate.FunctionName != NAME_None)
			{
				UObject* DelegateOwner = __EventHandler__Delegate.Object ? __EventHandler__Delegate.Object : (UObject*)this;
				if (!DelegateOwner->IsPendingKill())								// vtable +68
				{
					__EventHandler__Delegate.Object = Target;
					delegateEventHandler();											// ProcessDelegate (vtable +248)
				}
			}
		}
	}
	UUIAction::Activated();		// 0x10CDBA90
}

/*-----------------------------------------------------------------------------
	Trivial retail overrides (empty or constant bodies): the retail vtable has its own function for the slot, so ours must too.
-----------------------------------------------------------------------------*/

// 0x1122A480  vtable slot 146 +584 = APawn::UpdatePushBody: empty (the rocket tower never pushes bodies)
void AHuxleyRadarDomRocketTowerBase::UpdatePushBody()
{
}

// 0x1122A470  vtable slot 245 +980 = APawn::ProcessPushNotify: empty (ret 8)
void AHuxleyRadarDomRocketTowerBase::ProcessPushNotify(const FRigidBodyCollisionInfo& PushedInfo, const TArray<FRigidBodyContactInfo>& ContactInfos)
{
}

// 0x11244000  vtable slot 241 +964 = APawn::physicsRotation: empty (ret 0x10), the projectile's rotation is driven by TickSpecial
void AHuxleyInquisitorProjectile::physicsRotation(FLOAT deltaTime, FVector OldVelocity)
{
}

// 0x112661D0  vtable slot 86 +344 = UAnimNode::GetNumSliders: one slider
INT UHuxleyAnimBlendList::GetNumSliders() const
{
	return 1;
}

// 0x112667C0  vtable slot 86 +344 = UAnimNode::GetNumSliders: one slider
INT UHuxleyAnim_BlendAnimsByDirection::GetNumSliders() const
{
	return 1;
}

// 0x111DA0F0  vtable slot 75 +300 = UUIComp_ListPresenter::SetCustomCellStyle: mov eax,1 / ret 0xC (accepts, stores nothing)
UBOOL UHuxleyUIComp_ListPresenterWidgets::SetCustomCellStyle(UUIStyle* NewStyle, EUIListElementState ElementState, INT CellIndex)
{
	return TRUE;
}

// 0x1124EE20  vtable slot 95 +380 = USequenceOp::PreActorHandle: empty (ret 4)
void UHuxleySeqAct_MMOUserAction::PreActorHandle(AActor* inActor)
{
}

/*-----------------------------------------------------------------------------
	UHuxleyMMOGameViewportClient: the "STAT EFC" freeze-enemy debug overlay (FViewportClient / FExec subobject overrides).
-----------------------------------------------------------------------------*/

UBOOL GHuxleyFreezeEnemyStat = FALSE;	// 0x123F2980, toggled by STAT EFC

// 0x112827D0  FExec vtable (+0x48) slot 0. STAT EFC flips the overlay and swallows the command; everything else is UHuxleyGameViewportClient's answer.
UBOOL UHuxleyMMOGameViewportClient::Exec(const TCHAR* Cmd, FOutputDevice& Ar)
{
	const UBOOL bResult = UHuxleyGameViewportClient::Exec(Cmd, Ar);		// 0x111A1890
	if (ParseCommand(&Cmd, TEXT("STAT")))
	{
		const TCHAR* Rest = Cmd;
		if (ParseCommand(&Rest, TEXT("EFC")))
		{
			GHuxleyFreezeEnemyStat ^= 1;
			return TRUE;
		}
	}
	return bResult;
}

// 0x11283F30  FViewportClient vtable (+0x44) slot 2. The base Draw (0x111A0560) first; while STAT EFC is on and a world exists, every drone controller
// (class global 0x123F12E0 = AHuxleyAI_Drone) of the WorldInfo's controller list is counted by its bHoldAISequence bit (+0x600 bit 1) and the two
// counts are drawn, shadowed and red, SizeX - 250 pixels from the left at y = 96 and y = 120.
void UHuxleyMMOGameViewportClient::Draw(FViewport* Viewport, FCanvas* Canvas)
{
	UHuxleyGameViewportClient::Draw(Viewport, Canvas);
	if (!GHuxleyFreezeEnemyStat || !GWorld)
	{
		return;
	}
	INT FreezeCount = 0;
	INT UnfreezeCount = 0;
	for (AController* C = GWorld->GetWorldInfo()->ControllerList; C; C = C->NextController)
	{
		if (C->IsA(AHuxleyAI_Drone::StaticClass()))
		{
			if (((AHuxleyAI_Drone*)C)->bHoldAISequence)
			{
				FreezeCount++;
			}
			else
			{
				UnfreezeCount++;
			}
		}
	}
	const FLinearColor FreezeColor(FColor(255, 0, 0, 255));		// 0x10A1E590 of 0xFFFF0000
	const FString FreezeText = FString::Printf(TEXT("Freeze Enemy : %i"), FreezeCount);
	DrawShadowedString(Canvas, (FLOAT)(UINT)(Viewport->GetSizeX() - 250), 96.0f, *FreezeText, GEngine->SmallFont, FreezeColor);	// 0x10CB8DA0
	const FLinearColor UnfreezeColor(FColor(255, 0, 0, 255));
	const FString UnfreezeText = FString::Printf(TEXT("UnFreeze Enemy : %i"), UnfreezeCount);
	DrawShadowedString(Canvas, (FLOAT)(UINT)(Viewport->GetSizeX() - 250), 120.0f, *UnfreezeText, GEngine->SmallFont, UnfreezeColor);
}


/*-----------------------------------------------------------------------------
	Overrides whose retail body is a single jump: Super::Foo(...) (or the event wrapper the base class calls). 2026-11-25 vtable diff.
-----------------------------------------------------------------------------*/

// 0x11249D40  vtable slot 7 +28: Super call (retail: jmp thunk)
void UHuxleyMonsterAggroComponent::PostLoad()
{
	Super::PostLoad();
}

// 0x11249D30  vtable slot 22 +88: Super call (retail: jmp thunk)
void UHuxleyMonsterAggroComponent::PostEditChange(UProperty* PropertyThatChanged)
{
	Super::PostEditChange(PropertyThatChanged);
}

// 0x111DA210  vtable slot 7 +28: Super call (retail: jmp thunk)
void UHuxleyUIComp_ListPresenterWidgets::PostLoad()
{
	Super::PostLoad();
}

// 0x111DA1F0  vtable slot 21 +84: Super call (retail: jmp thunk)
void UHuxleyUIComp_ListPresenterWidgets::PostEditChange(FEditPropertyChain& PropertyThatChanged)
{
	Super::PostEditChange(PropertyThatChanged);
}

// 0x111DA200  vtable slot 22 +88: Super call (retail: jmp thunk)
void UHuxleyUIComp_ListPresenterWidgets::PostEditChange(UProperty* PropertyThatChanged)
{
	Super::PostEditChange(PropertyThatChanged);
}

// 0x111DA130  vtable slot 80 +320: Super call (retail: jmp thunk)
void UHuxleyUIComp_ListPresenterWidgets::ReapplyFormatting()
{
	Super::ReapplyFormatting();
}

// 0x111DA180  vtable slot 82 +328: Super call (retail: jmp thunk)
UBOOL UHuxleyUIComp_ListPresenterWidgets::GetListRenderParameters(EUIWidgetFace Face, FRenderParameters& out_Parameters) const
{
	return Super::GetListRenderParameters(Face, out_Parameters);
}

// 0x1127A480  vtable slot 82 +328: Super call (retail: jmp thunk)
INT* AHuxleyVehicleFactory::GetOptimizedRepList(BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel)
{
	return Super::GetOptimizedRepList(Recent, Retire, Ptr, Map, Channel);
}

// 0x1120AA40  vtable slot 96 +384: Super call (retail: jmp thunk)
void AHuxleyVehicle::PreNetReceive()
{
	Super::PreNetReceive();
}

// 0x1120AA50  vtable slot 97 +388: Super call (retail: jmp thunk)
void AHuxleyVehicle::PostNetReceive()
{
	Super::PostNetReceive();
}

// 0x11141B70  vtable slot 84 +336: Super call (retail: jmp thunk)
class UMaterial* UInterpTrackCaption::GetTrackIcon()
{
	return Super::GetTrackIcon();
}

// 0x11141BC0  vtable slot 84 +336: Super call (retail: jmp thunk)
class UMaterial* UInterpTrackStation::GetTrackIcon()
{
	return Super::GetTrackIcon();
}

// 0x1125ADB0  vtable slot 78 +312: Super call (retail: jmp thunk)
void UHuxleyAnimBlendByIdle::GetBoneAtoms(TArray<FBoneAtom>& Atoms, const TArray<BYTE>& DesiredBones, FBoneAtom& RootMotionDelta, INT& bHasRootMotion)
{
	Super::GetBoneAtoms(Atoms, DesiredBones, RootMotionDelta, bHasRootMotion);
}

// 0x1125AF70  vtable slot 71 +284: Super call (retail: jmp thunk)
void UHuxleyAnimBlendByFiringHand::InitAnim(USkeletalMeshComponent* meshComp, UAnimNodeBlendBase* InParent)
{
	Super::InitAnim(meshComp, InParent);
}

// 0x111AC5E0  vtable slot 22 +88: Super call (retail: jmp thunk)
void UHuxleySeqAct_AIFactory::PostEditChange(UProperty* PropertyThatChanged)
{
	Super::PostEditChange(PropertyThatChanged);
}

// 0x111AC530  vtable slot 87 +348: Super call (retail: jmp thunk)
void UHuxleySeqAIAct_Rotation::Activated()
{
	Super::Activated();
}

// 0x1124ED60  vtable slot 88 +352: Super call (retail: jmp thunk)
void UHuxleySeqAct_CameraActivity::DeActivated()
{
	Super::DeActivated();
}

// 0x111DA860  vtable slot 109 +436: Super call (retail: jmp thunk)
void UHuxleyUICommButton::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	Super::Initialize(inOwnerScene, inOwner);
}

// 0x111DA8D0  vtable slot 123 +492: Super call (retail: jmp thunk)
void UHuxleyUICommButton::RefreshFormatting()
{
	Super::RefreshFormatting();
}

// 0x111DA880  vtable slot 158 +632: Super call (retail: jmp thunk)
void UHuxleyUICommButton::Render_Widget(FCanvas* Canvas)
{
	Super::Render_Widget(Canvas);
}

// 0x111DA870  vtable slot 161 +644: Super call (retail: jmp thunk)
void UHuxleyUICommButton::InitializeStyleSubscribers()
{
	Super::InitializeStyleSubscribers();
}

// 0x111DA890  vtable slot 169 +676: Super call (retail: jmp thunk)
UBOOL UHuxleyUICommButton::AddDockingNode(TArray<struct FUIDockingNode>& DockingStack, EUIWidgetFace Face)
{
	return Super::AddDockingNode(DockingStack, Face);
}

// 0x111DA8A0  vtable slot 170 +680: Super call (retail: jmp thunk)
void UHuxleyUICommButton::ResolveFacePosition(EUIWidgetFace Face)
{
	Super::ResolveFacePosition(Face);
}

// 0x111DAD30  vtable slot 109 +436: Super call (retail: jmp thunk)
void UHuxleyUIInputBinder::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	Super::Initialize(inOwnerScene, inOwner);
}

// 0x111DAD40  vtable slot 110 +440: Super call (retail: jmp thunk)
void UHuxleyUIInputBinder::GetSupportedUIActionKeyNames(TArray<FName>& out_KeyNames)
{
	Super::GetSupportedUIActionKeyNames(out_KeyNames);
}

// 0x111DAD60  vtable slot 135 +540: Super call (retail: jmp thunk)
UBOOL UHuxleyUIInputBinder::ProcessInputAxis(const struct FSubscribedInputEventParameters& EventParms)
{
	return Super::ProcessInputAxis(EventParms);
}

// 0x111DAD50  vtable slot 165 +660: Super call (retail: jmp thunk)
void UHuxleyUIInputBinder::NotifyRemovedFromParent(UUIScreenObject* WidgetOwner, TArray<UUIObject*>* ExclusionSet)
{
	Super::NotifyRemovedFromParent(WidgetOwner, ExclusionSet);
}

// 0x111DA4F0  vtable slot 109 +436: Super call (retail: jmp thunk)
void UHuxleyUIEditBox::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	Super::Initialize(inOwnerScene, inOwner);
}

// 0x1124A940  vtable slot 110 +440: Super call (retail: jmp thunk)
void UHuxleyUIEditBoxMultiline::GetSupportedUIActionKeyNames(TArray<FName>& out_KeyNames)
{
	Super::GetSupportedUIActionKeyNames(out_KeyNames);
}

// 0x111DA830  vtable slot 109 +436: Super call (retail: jmp thunk)
void UHuxleyUIExternalFrame::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	Super::Initialize(inOwnerScene, inOwner);
}

// 0x111DA840  vtable slot 170 +680: Super call (retail: jmp thunk)
void UHuxleyUIExternalFrame::ResolveFacePosition(EUIWidgetFace Face)
{
	Super::ResolveFacePosition(Face);
}

// 0x111DA260  vtable slot 122 +488: Super call (retail: jmp thunk)
void UHuxleyUIBarGraph::RefreshPosition()
{
	Super::RefreshPosition();
}

// 0x111DA020  vtable slot 70 +280: Super call (retail: jmp thunk)
UBOOL UHuxleySceneDataStore::GetFieldValue(const FString& FieldName, struct FUIProviderFieldValue& out_FieldValue, INT ArrayIndex)
{
	return Super::GetFieldValue(FieldName, out_FieldValue, ArrayIndex);
}

// 0x111DA030  vtable slot 71 +284: Super call (retail: jmp thunk)
UBOOL UHuxleySceneDataStore::SetFieldValue(const FString& FieldName, const struct FUIProviderScriptFieldValue& FieldValue, INT ArrayIndex)
{
	return Super::SetFieldValue(FieldName, FieldValue, ArrayIndex);
}

// 0x111DA040  vtable slot 76 +304: Super call (retail: jmp thunk)
UUIDataProvider* UHuxleySceneDataStore::GetDefaultDataProvider()
{
	return Super::GetDefaultDataProvider();
}

// 0x111DABF0  vtable slot 70 +280: Super call (retail: jmp thunk)
UBOOL UHuxleyUIDataStore_Options::GetFieldValue(const FString& FieldName, struct FUIProviderFieldValue& out_FieldValue, INT ArrayIndex)
{
	return Super::GetFieldValue(FieldName, out_FieldValue, ArrayIndex);
}

// 0x111FA0B0  vtable slot 71 +284: jmp to the eventSetFieldValue wrapper 0x10D38B60 (same body as UUIDataProvider::SetFieldValue)
UBOOL UHuxleyUIDataStore_Options::SetFieldValue(const FString& FieldName, const struct FUIProviderScriptFieldValue& FieldValue, INT ArrayIndex)
{
	return eventSetFieldValue(FieldName, FieldValue, ArrayIndex);
}

// 0x111F99C0  vtable slot 70 +280: jmp to the eventGetFieldValue wrapper 0x10D38C70 (same body as UUIDataProvider::GetFieldValue)
UBOOL UHuxleyUIGenericDataStore::GetFieldValue(const FString& FieldName, struct FUIProviderFieldValue& out_FieldValue, INT ArrayIndex)
{
	return eventGetFieldValue(FieldName, out_FieldValue, ArrayIndex);
}

// 0x111F99D0  vtable slot 71 +284: jmp to the eventSetFieldValue wrapper 0x10D38B60 (same body as UUIDataProvider::SetFieldValue)
UBOOL UHuxleyUIGenericDataStore::SetFieldValue(const FString& FieldName, const struct FUIProviderScriptFieldValue& FieldValue, INT ArrayIndex)
{
	return eventSetFieldValue(FieldName, FieldValue, ArrayIndex);
}


/*-----------------------------------------------------------------------------
	Overrides whose retail body is a single jump: Super::Foo(...) (or the event wrapper the base class calls). 2026-11-25 vtable diff.
-----------------------------------------------------------------------------*/

// 0x111DADA0  vtable slot 3 +12: IUIDataStoreSubscriber vtable (+0x44C) slot 3, jmp to UUIList's entry (Super call)
UBOOL UHuxleyUIInputBindingList::RefreshSubscriberValue(INT BindingIndex)
{
	return Super::RefreshSubscriberValue(BindingIndex);
}

// 0x111DA6C0  vtable slot 5 +20: IUIDataStoreSubscriber vtable (+0x44C) slot 5, jmp to UUIImage's entry (Super call)
void UHuxleyUIImage::ClearBoundDataStores()
{
	Super::ClearBoundDataStores();
}

// 0x111DAC00  vtable slot 5 +20: IUIListElementProvider vtable (+0x80) slot 5: mov eax,1 / ret 0Ch
UBOOL UHuxleyUIDataStore_Options::IsElementEnabled(FName FieldName, INT CollectionIndex)
{
	return TRUE;
}

// 0x11283040  vtable slot 4 +16: FViewportClient vtable (+0x44) slot 4; Escape released opens the system menu
UBOOL UHuxleyMMOGameViewportClient::InputKey(FViewport* Viewport, INT ControllerId, FName Key, EInputEvent Event, FLOAT AmountDepressed, UBOOL bGamepad)
{
	const UBOOL bResult = Super::InputKey(Viewport, ControllerId, Key, Event, AmountDepressed, bGamepad);	// 0x10B38320
	if (!bResult && Key == KEY_Escape && Event == IE_Released)	// 8-byte FName compare with 0x123D90CC, event 1
	{
		ULocalPlayer* Player = eventFindPlayerByControllerId(ControllerId);		// 0x11282990
		eventOpenSystemMenu(Player);												// 0x11282AA0
		return TRUE;
	}
	return bResult;
}

// 0x111E8310  vtable slot 2 +8: FCallbackEventDevice vtable (+0x48) slot 2: the viewport resize clamps the canvas to Min/MaxCanvasWidth/Height and mirrors fullscreen into the system settings
void UHuxleyGameUISceneClient::Send(ECallbackEventType InType, FViewport* InViewport, UINT InMessage)
{
	if (InType == CALLBACK_ViewportResized)
	{
		if (RenderViewport == InViewport && RenderViewport != NULL)
		{
			UpdateCanvasToScreen();

			// the exe clamps the viewport size to the scene client's canvas limits (0x10957360 = Clamp)
			const FLOAT ViewportSizeX = (FLOAT)InViewport->GetSizeX();
			const FLOAT ViewportSizeY = (FLOAT)InViewport->GetSizeY();
			FVector2D NewViewportSize(Clamp(ViewportSizeX, (FLOAT)MinCanvasWidth, (FLOAT)MaxCanvasWidth), Clamp(ViewportSizeY, (FLOAT)MinCanvasHeight, (FLOAT)MaxCanvasHeight));
			if (Port3240_IsLunarite())
			{
				// LUNARITE: uniform UI scale resize fix - every scene gets W/s x H/s (the canvas), not the per-axis clamp (3440x1440 ->
				// 1920x1080 left right-docked widgets at x = 1920 after a resize or the UI Size refresh). s as GetCanvasScale, unrounded as in the cave.
				// (live patch: tools/patches/ui_uniform_scale.py v2 resize_code, retail site 0x111E8386 -> cave 0x126883C0)
				extern DOUBLE HxLunariteUIScale(UHuxleyGameUISceneClient* Client);	// HuxleyUI_01.cpp (the cave's helper, unrounded s)
				const DOUBLE Scale = HxLunariteUIScale(this);
				NewViewportSize.X = (FLOAT)((DOUBLE)ViewportSizeX / Scale);
				NewViewportSize.Y = (FLOAT)((DOUBLE)ViewportSizeY / Scale);
			}

			for (INT SceneIndex = 0; SceneIndex < ActiveScenes.Num(); SceneIndex++)
			{
				UUIScene* Scene = ActiveScenes(SceneIndex);

				const FVector2D OriginalSceneViewportSize = Scene->CurrentViewportSize;
				Scene->CurrentViewportSize = NewViewportSize;
				Scene->NotifyResolutionChanged(OriginalSceneViewportSize, NewViewportSize);
				if (OBJ_DELEGATE_IS_SET(Scene,NotifyResolutionChanged))
				{
					Scene->delegateNotifyResolutionChanged(OriginalSceneViewportSize, NewViewportSize);
				}
			}

			// 0x11160060 = Cast<UHuxleyGameEngine>(GEngine): the settings remember whether the viewport is fullscreen
			UHuxleyGameEngine* GameEngine = Cast<UHuxleyGameEngine>(GEngine);
			if (GameEngine)
			{
				GameEngine->SystemSettings->FullScreen = InViewport->IsFullscreen() ? TRUE : FALSE;
			}
		}
	}
}


/*-----------------------------------------------------------------------------
	Overrides whose retail body is a single jump: Super::Foo(...) (or the event wrapper the base class calls). 2026-11-25 vtable diff.
-----------------------------------------------------------------------------*/

// 0x111DA000  vtable slot 5 +20: IUIListElementProvider vtable slot 5: mov eax,1 / ret 0Ch
UBOOL UHuxleyUIDynamicDataProvider::IsElementEnabled(FName FieldName, INT CollectionIndex)
{
	return TRUE;
}

// 0x111DA010  vtable slot 5 +20: IUIListElementProvider vtable slot 5: mov eax,1 / ret 0Ch
UBOOL UHuxleyUIStructDataProvider::IsElementEnabled(FName FieldName, INT CollectionIndex)
{
	return TRUE;
}

#endif	// RECOMP_PENDING_DECLS
