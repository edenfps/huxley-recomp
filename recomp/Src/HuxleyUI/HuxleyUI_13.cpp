// HuxleyUI_13.cpp - huxleyui.cpp reconstruction, slice 13 (functions idx 657-791 of huxleyui.tags.tsv,
// 0x11200210 - 0x11205750, huxleyui.c lines 23536-27196). See HuxleyUI_13.NOTES.md.
//
// 135 functions, only 4 of them hand-written code (below). The rest is generated: deleting/inline destructors, the
// event wrappers (eventUpdateRemainTime / eventInitWidgets), the inline default constructors that UClass keeps as
// its InternalConstructor, the 41 UClass-construction pieces of IMPLEMENT_CLASS, and the InitializePrivateStaticClass /
// HasParentClassChanged pieces. They are only listed in the NOTES.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif

#if RECOMP_PENDING_DECLS

// Name of the property a FEditPropertyChain is currently editing, as the exe inlines it:
// chain.Num() > 0, node value 0x10A07550, UObject::GetFName() (the "<uninitialized>" name when the index is -1).
static UProperty* HxChainProperty(FEditPropertyChain& PropertyThatChanged)
{
	if (PropertyThatChanged.Num() <= 0)	// ListSize at +12 in the exe
	{
		return NULL;
	}
	return PropertyThatChanged.GetActiveMemberNode()->GetValue();	// 0x10A07550, same as slice 03
}

/*-----------------------------------------------------------------------------
	UHuxleyBattleFieldScene
-----------------------------------------------------------------------------*/

// 0x11200D20  vtable slot 144 +576 (UUIScene::Tick override)
// Calls the UHuxleyUIScene tick (0x111F1360), then fires the two refresh script events whenever their accumulated time
// passes the configured rate. The rate is re-read after the event ran (the event may change it); the trailing do/while
// would spin forever if a rate dropped to <= 0 in the event, as in the exe.
void UHuxleyBattleFieldScene::Tick(FLOAT DeltaSeconds)
{
	UHuxleyUIScene::Tick(DeltaSeconds);	// 0x111F1360

	if (BattleFieldRefreshRate > 0.0f)
	{
		const FLOAT Accumulated = DeltaSeconds + BattleFieldDeltaRefresh;
		BattleFieldDeltaRefresh = Accumulated;
		if ((DOUBLE)Accumulated >= (DOUBLE)BattleFieldRefreshRate)
		{
			BattleFieldDeltaRefresh = Accumulated - BattleFieldRefreshRate;
			eventRefreshBattleFields();	// generated event wrapper: FindFunctionChecked(HUXLEYGAME_RefreshBattleFields) + ProcessEvent
		}
		if (BattleFieldDeltaRefresh >= BattleFieldRefreshRate)
		{
			do
			{
				BattleFieldDeltaRefresh = BattleFieldDeltaRefresh - BattleFieldRefreshRate;
			}
			while ((DOUBLE)BattleFieldDeltaRefresh >= (DOUBLE)BattleFieldRefreshRate);
		}
	}

	if (BattleAxisRefreshRate > 0.0f)
	{
		const FLOAT Accumulated = BattleAxisDeltaRefresh + DeltaSeconds;
		BattleAxisDeltaRefresh = Accumulated;
		if ((DOUBLE)Accumulated >= (DOUBLE)BattleAxisRefreshRate)
		{
			BattleAxisDeltaRefresh = Accumulated - BattleAxisRefreshRate;
			eventRefreshBattleAxises();
		}
		if (BattleAxisDeltaRefresh >= BattleAxisRefreshRate)
		{
			do
			{
				BattleAxisDeltaRefresh = BattleAxisDeltaRefresh - BattleAxisRefreshRate;
			}
			while ((DOUBLE)BattleAxisDeltaRefresh >= (DOUBLE)BattleAxisRefreshRate);
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyBattleInviteScene
-----------------------------------------------------------------------------*/

// 0x11201030  vtable slot 21 +84 (PostEditChange(FEditPropertyChain&); name by analogy with 0x111E3A10, see slice 03)
// Editor-time refresh: InviteWaitSec re-seeds RemainSec and refreshes the label; Axis/Area refresh the info panel.
// Unlike the DNT scene it then chains to the base class (0x10CEF7C0).
void UHuxleyBattleInviteScene::PostEditChange(FEditPropertyChain& PropertyThatChanged)
{
	UProperty* Property = HxChainProperty(PropertyThatChanged);
	if (Property != NULL)
	{
		const FName PropertyName = Property->GetFName();

		if (PropertyName == FName(TEXT("InviteWaitSec")))
		{
			RemainSec = InviteWaitSec;
			eventUpdateRemainTime();	// 0x11201000
		}
		if (PropertyName == FName(TEXT("Axis")) || PropertyName == FName(TEXT("Area")))
		{
			eventUpdateBattleFieldInfoPanel();
		}
	}
	UUIScreenObject::PostEditChange(PropertyThatChanged);	// 0x10CEF7C0 (re-sends Position changes), then UObject's
}

/*-----------------------------------------------------------------------------
	UHuxleyDNTScene
-----------------------------------------------------------------------------*/

// 0x11201280  vtable slot 21 +84 (PostEditChange(FEditPropertyChain&); name by analogy)
// Editor-time refresh: touching DNTButtons re-runs InitWidgets. No call to the base class (EXE QUIRK: unlike the
// BattleInviteScene override above, nothing is chained).
void UHuxleyDNTScene::PostEditChange(FEditPropertyChain& PropertyThatChanged)
{
	UProperty* Property = HxChainProperty(PropertyThatChanged);
	if (Property != NULL)
	{
		if (Property->GetFName() == FName(TEXT("DNTButtons")))
		{
			eventInitWidgets();	// 0x11201250
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyGameUISceneClient
-----------------------------------------------------------------------------*/

// 0x11204E50  vtable slot 95 +380 (name is a judgement; not in the 490 reference header)
// TRUE when any active scene contains a UHuxleyUIMeshWidget anywhere below it (ContainsChildOfClass, recursive).
// Returns 0 when ActiveScenes is empty. ActiveScenes is the header's +0x108 (exe reads +0x108 data / +0x10C count).
UBOOL UHuxleyGameUISceneClient::ActiveScenesContainMeshWidget()
{
	for (INT SceneIndex = 0; SceneIndex < ActiveScenes.Num(); SceneIndex++)	// count re-read every pass
	{
		if (ActiveScenes(SceneIndex)->ContainsChildOfClass(UHuxleyUIMeshWidget::StaticClass(), TRUE))	// 0x10CEF6C0
		{
			return TRUE;
		}
	}
	return FALSE;
}

#endif	// RECOMP_PENDING_DECLS
