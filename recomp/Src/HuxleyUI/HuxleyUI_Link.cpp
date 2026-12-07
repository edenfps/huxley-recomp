// HuxleyUI_Link.cpp - link wave 1: what the HuxleyUI slices (and the generated registrants) reference but nobody defined.
//
// Contents
//  - Huxley helpers the slices call by a stand-in name: the three drag/drop script events, the key helpers, the HuxleyUIWidget interface class.
//  - Huxley class members that exist in the exe but were never written: interface thunks (GetUObjectInterface*), the shared data store
//    subscriber functions, the exec natives that only forward to the engine, the delegate callers, the editbox picking, the scene client update.
// Everything that is 3240-only ENGINE behaviour (UI keys, editbox selection, FUITextStyleOverride, bug reporting, ...) lives in the private
// engine tree: C:\HuxleyEngine3240\Src\Engine\Src\Port3240_ui.cpp. Stand-ins for functions the 490 engine has under a real name were
// removed by switching the call sites (see HuxleyUI_01..15.cpp).
//
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif

extern FName HUXLEYGAME_OnKeyBound;			// Generated\HuxleyRegistrants.cpp
extern FName HUXLEYGAME_OnQuickTransaction;	// Generated\HuxleyRegistrants.cpp

/*-----------------------------------------------------------------------------
	Drag and drop script events (3240 UUIObject events; the FNames are AUTOGENERATE_NAME entries filled by 0x10A77xxx)
-----------------------------------------------------------------------------*/

// 0x111DB580  event bool DragDropped(UIObject Dragged, Object Data) on the drop target.
UBOOL __fastcall HxUI_CanAcceptDrop(UUIObject* Target, void* Edx, UUIObject* Dragging, UObject* Data)
{
	struct { UObject* Dragged; UObject* Payload; UBOOL ReturnValue; } Parms;
	Parms.Dragged = Dragging;
	Parms.Payload = Data;
	Parms.ReturnValue = FALSE;
	Target->ProcessEvent(Target->FindFunctionChecked(FName(TEXT("DragDropped"))), &Parms);
	return Parms.ReturnValue;
}

// 0x111DB6C0  event DragCancelled(Object Data) on the dragged widget.
void __fastcall HxUI_DropOnNothing(UUIObject* Dragging, void* Edx, UObject* Data)
{
	struct { UObject* Payload; } Parms;
	Parms.Payload = Data;
	Dragging->ProcessEvent(Dragging->FindFunctionChecked(FName(TEXT("DragCancelled"))), &Parms);
}

// 0x111DB700  event DragCompleted(Object TargetInfo, Object Data) on the dragged widget.
void __fastcall HxUI_DropOnTarget(UUIObject* Dragging, void* Edx, UObject* TargetInfo, UObject* Data)
{
	struct { UObject* Target; UObject* Payload; } Parms;
	Parms.Target = TargetInfo;
	Parms.Payload = Data;
	Dragging->ProcessEvent(Dragging->FindFunctionChecked(FName(TEXT("DragCompleted"))), &Parms);
}

/*-----------------------------------------------------------------------------
	Key / character helpers
-----------------------------------------------------------------------------*/

// 0x10906710  (cdecl) space or tab.
UBOOL HxIsWhitespaceChar(TCHAR C)
{
	return C == 32 || C == 9;
}

// 0x10CE9D30 (static helper): the five mouse key names.
static UBOOL HxIsMouseKey(const FName& Key)
{
	return Key == KEY_LeftMouseButton || Key == KEY_RightMouseButton || Key == KEY_MiddleMouseButton || Key == KEY_MouseScrollUp || Key == KEY_MouseScrollDown;
}

// 0x10CF6800  (cdecl) TRUE for a plain keyboard key: FALSE for the mouse keys, for names starting with "Xbox" (case insensitive,
// over the length of "Xbox") and for names starting with "Gamepad".
UBOOL HxKey_IsKeyboardMouseKey(const FName* Key)
{
	const FString Name = Key->ToString();
	if (HxIsMouseKey(*Key))
	{
		return FALSE;
	}
	const FString Xbox(TEXT("Xbox"));
	if (appStrnicmp(*Name, *Xbox, Xbox.Len()) == 0)
	{
		return FALSE;
	}
	const FString Gamepad(TEXT("Gamepad"));
	if (appStrnicmp(*Name, *Gamepad, Gamepad.Len()) == 0)
	{
		return FALSE;
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	HuxleyUIWidget: the native interface class (an interface UClass in package HuxleyGame; the lazily created class global is 0x123F114C).
-----------------------------------------------------------------------------*/

// The class itself is declared by the generated HuxleyGameUIClasses.h; its IMPLEMENT_CLASS is in Generated/HuxleyRegistrants.cpp.

UClass* HxStaticClass_HuxleyUIWidget()
{
	return UHuxleyUIWidget::StaticClass();
}

// The GetUObjectInterface* secondary-vtable thunks are defined inline by the generated headers (return this).

/*-----------------------------------------------------------------------------
	IUIDataStoreSubscriber members
-----------------------------------------------------------------------------*/

// 0x111EC490  slot 2 of the secondary vtable of UHuxleyUIIndexImage (shared with ArrayImage / BattleFieldLink, see HuxleyUI_06.cpp for the free
// version used by the folded slots): the widget's own binding below index 100, the widget-owned default bindings (tooltip / context menu)
// from index 100 up.
FString UHuxleyUIIndexImage::GetDataStoreBinding(INT BindingIndex) const
{
	if (BindingIndex < 100)
	{
		return DataSource.MarkupString;
	}
	return GetDefaultDataBinding(BindingIndex);
}

// 0x111DAD70 / 0x111DAD80  secondary vtable slots 3 and 6: thunks to the engine's label button implementation (0x10CFE6C0 / 0x10D05110).
UBOOL UHuxleyUIInputBinder::RefreshSubscriberValue(INT BindingIndex)
{
	return UUILabelButton::RefreshSubscriberValue(BindingIndex);
}

UBOOL UHuxleyUIInputBinder::SaveSubscriberValue(TArray<UUIDataStore*>& out_BoundDataStores, INT BindingIndex)
{
	return UUILabelButton::SaveSubscriberValue(out_BoundDataStores, BindingIndex);
}

// 0x111F1250 -> 0x111F06C0  (ComboBox ClearBoundDataStores, shared with the event button family): detach this subscriber from every
// data store it is bound to. Unlike the image version there are no widget data bindings to clear first.
void UHuxleyUIComboBox::ClearBoundDataStores()
{
	TArray<UUIDataStore*> DataStores;
	GetBoundDataStores(DataStores);			// interface slot 4 (+16)
	for (INT Index = 0; Index < DataStores.Num(); Index++)
	{
		TScriptInterface<IUIDataStoreSubscriber> Self;
		Self.SetObject(this);
		Self.SetInterface((IUIDataStoreSubscriber*)this);
		DataStores(Index)->eventSubscriberDetached(Self);	// stru_123D8E38 = SubscriberDetached
	}
}

// The exec thunks of the classes that re-register an engine native (ComboBox data-store binding natives, InputBinder / Label /
// NumericLabel / ProgressBar Refresh/Save/SetValue, LabelPrintText::AnimPrintText, QuestAcquireMenu::QuestAcceptEventActivated) and
// the delegate callers delegateOnKeyBound / delegateOnQuickTransaction are generated inline by the 3240 headers.

/*-----------------------------------------------------------------------------
	Scene client / editbox
-----------------------------------------------------------------------------*/

// (UHuxleyGameUISceneClient::UpdateCanvasToViewport removed 2026-11-24: slot 80 is UGameUISceneClient::UpdateCanvasToScreen, which retail does not
// override; the viewport-resize callback calls it directly.)

// 0x111DFC70 was written as UpdateScrollBar() (HuxleyUI_01.cpp); the second declaration of the same address is kept as a forwarder.
void UHuxleyUIEditBox::UpdateMultiLineView()
{
	UpdateScrollBar();
}

// UHuxleyUIEditBox slots 176/177 (0x10D18C70 / 0x10CFEF40) are the 3240 engine's UUIEditBox::CalculateCaretPositionFromCursorLocation /
// CalculateCaretPositionFromPoint (Port3240_ui.cpp); Huxley does not override them on UHuxleyUIEditBox, so the callers use those.

// 0x11283C10  vtable +304 (slot 76): shows/hides the "quest accept" Kismet events of this quest. Walks every
// HuxleySeqEvent_QuestAccept (0x123F1440) under the world's root game sequence; those whose nQuestIndex (+0x104) equals this menu's
// QuestIndex (+0x1B4) get bQuestAccept (+0x108 bit 0) set to bActivated and CheckActivate (vtable +0x194, slot 101) is called on them
// with the menu's player (cPlayer, +0x1C0) as originator and instigator.
void UHuxleyQuestAcquireMenu::QuestAcceptEventActivated(UBOOL bActivated)
{
	AWorldInfo* WorldInfo = GWorld ? GWorld->GetWorldInfo() : NULL;			// 0x10AD0BF0
	if (!WorldInfo)
	{
		return;
	}
	USequence* GameSequence = WorldInfo->GetGameSequence();					// 0x10BB5290
	if (!GameSequence)
	{
		return;
	}
	USequence* RootSequence = GameSequence->GetRootSequence();				// 0x10BAA320
	if (!RootSequence)
	{
		return;
	}
	TArray<USequenceObject*> Events;
	RootSequence->FindSeqObjectsByClass(UHuxleySeqEvent_QuestAccept::StaticClass(), Events, TRUE);	// 0x10BAC830
	for (INT Index = 0; Index < Events.Num(); Index++)
	{
		UHuxleySeqEvent_QuestAccept* QuestEvent = (UHuxleySeqEvent_QuestAccept*)Events(Index);
		if (QuestEvent && QuestEvent->nQuestIndex == QuestIndex)
		{
			QuestEvent->bQuestAccept = bActivated;
			QuestEvent->CheckActivate(cPlayer, cPlayer, FALSE, NULL);
		}
	}
}

// 0x111DA0B0 UHuxleyUIWidgetList::ClearElements (slot 192) is a thunk to the 3240 engine's UUIList slot 192
// (0x10D23930, unuilists.cpp), which the 490 UUIList lacks: empty the Items array at +1560, then call slot 191 with an
// empty TArray<INT> (the 3240 list's "set items" virtual). Raw offsets until UUIList is on the 3240 layout.
void UHuxleyUIWidgetList::ClearElements()
{
	((TArray<INT>*)((BYTE*)this + 1560))->Empty();
	// retail slot 191 (0x10D1FCA0) = UUIList::RemoveElements(const TArray<INT>&) (loops RemoveElementAtIndex, then notifies);
	// ours has it at a different slot (191 = FindElementIndex), so named call.
	TArray<INT> NoItems;
	RemoveElements(NoItems);
}
