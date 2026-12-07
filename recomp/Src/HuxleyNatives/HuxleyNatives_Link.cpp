// HuxleyNatives_Link.cpp - link wave 1: members that only the generated registration file (Generated/HuxleyRegistrants.cpp)
// references. No slice defines them because the exe's native table points the Huxley class at a function that is shared with
// (or is) an engine native.
//
// Two kinds:
//  1. Re-declared engine natives: the Huxley class lists e.g. `native function byte GetTeamNum()` again, so the generated header
//     redeclares execGetTeamNum in the Huxley class and MAP_NATIVE takes its address. The exe's table entry is the very same code
//     address as the engine parent's (`natives_all.tsv`: one address for AActor/AController/AHuxleyVehicle/...), so each is a
//     forward to the engine parent's exec.
//  2. Huxley virtuals / execs whose body is a thunk to another function or a short body found in the exe.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"

#define HX_VCALL(Type, Obj, ByteOffset)		((Type)(*(void***)(Obj))[(ByteOffset) / 4])

/*-----------------------------------------------------------------------------
	1. Forwards to the engine parent's exec: none needed. The exe's table entries for the re-declared engine natives
	(execGetGravityZ / NativePostRenderFor / GetTeamNum / GetTargetLocation / InitRagdoll / IsInvisible / SuggestJumpVelocity /
	IsValidEnemyTargetFor / PlayAnim) are the parent's own code addresses, and the generated header emits no thunk for a native the
	class only re-declares, so MAP_NATIVE resolves to the parent's exec.
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	2. Execs the exe shares with a Huxley-declared virtual
-----------------------------------------------------------------------------*/

// execForceProcessFootToFloor / execIsPlayerPawn: the generated header emits no thunk (the parent's is used).

// 0x11283A90  The one native of the class with an implementation outside natives_all.tsv (the table slot is filled by the
// registration routine 0x11C7D690, which natives_all.tsv could not read). bVisible switches the first active UI scene's cursor flag
// (UUIScene::bDisplayCursor, +0x18C bit 2) and the scene client then refreshes the mouse cursor (its vtable +396, slot 99).
void UHuxleyMMOGameViewportClient::SetMouseCursorVisibility(UBOOL bVisible)
{
	UGameUISceneClient* SceneClient = UIController->SceneClient;			// +0x64 -> +0x80
	if (SceneClient->ActiveScenes.Num() > 0)								// +0x108 / +0x10C
	{
		SceneClient->ActiveScenes(0)->bDisplayCursor = bVisible;
	}
	// retail slot 99 (+396, 0x10C40F50) = UGameUISceneClient::SceneStackModified (it calls UpdateCursorRenderStatus +412 and
	// UpdatePausedState +416); our engine's vtable has it at slot 98, so the raw call would hit Tick. Named call.
	SceneClient->SceneStackModified();
}

/*-----------------------------------------------------------------------------
	3. Huxley virtuals that are thunks / short bodies
-----------------------------------------------------------------------------*/

// 0x10B698C0  AHuxleyInquisitorProjectile slot 85 is APawn::IsPlayerPawn itself (the controller exists and its bIsPlayer bit is set): retail does not
// override it (vtable diff 2026-11-25), so there is no AHuxleyInquisitorProjectile::IsPlayerPawn and the script's native redeclaration runs APawn's.

// 0x1123FA80  (vtable +300, slot 75) = jmp 0x1123ECB0 = ReleaseUnusedMesh (HuxleyMMOCharacter_03.cpp)
UBOOL UHuxleyPlayerMeshDepot::IsPlayerMeshLoadAllowed()
{
	return ReleaseUnusedMesh();
}

// 0x11141840  (vtable +284, slot 71) = jmp 0x10E5BDF0 = UAnimNodeSequence::InitAnim (the engine's own slot-71 function)
void UHuxleyAnimNodeSequence::InitAnim(USkeletalMeshComponent* meshComp, UAnimNodeBlendBase* Parent)
{
	UAnimNodeSequence::InitAnim(meshComp, Parent);
}

// 0x11238BD0  (vtable +276, slot 69) = jmp 0x1115D630 = UHuxleyLazyLoadObject::LoadObject (not overridden, only re-listed)
void UHuxleyTribeItemResource::LoadObject()
{
	UHuxleyLazyLoadObject::LoadObject();
}

// (UHuxleyVehicleSimHover / UHuxleyVehicleSimHoverTank::SetNxWheelShapeParams removed 2026-11-24: retail's slot 86 is USVehicleSimBase's own
// function 0x10C0EC90 for both classes, not a Huxley override; the call sites use the base virtual.)

/*-----------------------------------------------------------------------------
	4. autotest.cpp: UUnitTestCase / UTestMovieTexture virtuals (HuxleyGame package classes, not engine classes)
-----------------------------------------------------------------------------*/

// 0x123F1D78 (dword): the running UUnitTestCommandlet; 0x123F1D74: its verbose flag. The commandlet has no header (size 176); only
// the three counters TCCheck updates are modelled: +132 "this test case already failed", +136 failed test cases, +140 failed checks.
struct FHxUnitTestCommandlet
{
	BYTE Pad[132];
	INT  bCurrentCaseFailed;		// +132
	INT  FailedCases;				// +136
	INT  FailedChecks;				// +140
};
FHxUnitTestCommandlet* GHxUnitTestCommandlet = NULL;		// 0x123F1D78 (set by the commandlet, not by anything reconstructed yet)

// 0x1126E960: log helper (category filter, GLog->Logf, debugger echo, optional verbose echo via 0x1096B840). The exe passes the
// message as the format string; it is printed with "%s" here.
static void HxUnitTestLog(EName Type, const TCHAR* Message)
{
	GLog->Logf(Type, TEXT("%s"), Message);
}

// 0x1126F8B0  (vtable +276, slot 69): a failed check is logged "TestCase <class> failed : <message>" and counted once per case.
UBOOL UUnitTestCase::TCCheck(UBOOL Exp, const FString& Message)
{
	if (!Exp)
	{
		FString Text = FString::Printf(TEXT("TestCase %s failed : %s"), *GetClass()->GetName(), *Message);
		FHxUnitTestCommandlet* Commandlet = GHxUnitTestCommandlet;
		HxUnitTestLog(NAME_Error, *Text);
		Commandlet->FailedChecks++;
		if (!Commandlet->bCurrentCaseFailed)
		{
			Commandlet->FailedCases++;
		}
		Commandlet->bCurrentCaseFailed = 1;
	}
	return Exp;
}

// 0x1126EB50  (vtable +280, slot 70): CastChecked<UGameEngine>(GEngine)
UGameEngine* UUnitTestCase::GetGameEngine()
{
	return CastChecked<UGameEngine>(GEngine);
}

// 0x112714E0  (vtable +292, slot 73): load the map through the game engine (UGameEngine vtable +412 = LoadMap(URL, Pending, Error)).
void UUnitTestCase::LoadMap(const FString& LevelName)
{
	UGameEngine* Engine = GetGameEngine();					// vtable +280
	FString Error;
	FURL URL(NULL);
	URL.Map = LevelName;
	Engine->LoadMap(URL, NULL, Error);
}

// 0x1126F9A0  (vtable +296, slot 74): runs the engine command "obj refs class=<ClassName> name=<ObjectName>" and logs its output.
void UUnitTestCase::DumpObjectReferencers(const FString& ClassName, const FString& ObjectName)
{
	FStringOutputDevice Output;
	FString Command = FString::Printf(TEXT("obj refs class=%s name=%s"), *ClassName, *ObjectName);
	UObject::StaticExec(*Command, Output);
	HxUnitTestLog(NAME_Log, *Output);
}

// 0x112707C0  (vtable +312, slot 78): every non-default UTextureMovie must be stopped (TCCheck's expression is the Stopped bit,
// the failure text says it is playing).
void UTestMovieTexture::PlayingMovieTexturesTest()
{
	for (TObjectIterator<UTextureMovie> It; It; ++It)
	{
		UTextureMovie* Movie = *It;
		if (Movie->HasAnyFlags(RF_ClassDefaultObject))
		{
			continue;
		}
		FString Text = FString::Printf(TEXT("%s is playing now"), *Movie->GetFullName());
		TCCheck(Movie->Stopped, Text);					// vtable +276
	}
}
