// HuxleyGame slice 17 (idx 1162-1199, 0x1116BC80-0x1116D560), huxleygame.c lines 31225-32451.
// Exec thunks for UUnitTestCase / UHuxleyBugReportMenu / UI datastore widgets / edit boxes, three tiny
// UHuxleySeqVar_PlayerPawn virtuals, one zeroing struct constructor and 21 TArray<T>::~TArray instantiations
// (generated, listed in NOTES only).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyGame_17.types.h"

// ---------------------------------------------------------------------------------------------------------------------
// UUnitTestCase
// ---------------------------------------------------------------------------------------------------------------------

// 0x1116BC80 UUnitTestCase::execLoadMap
// 0x1116BD30 UUnitTestCase::execDumpObjectReferencers
// ---------------------------------------------------------------------------------------------------------------------
// UHuxleySeqVar_PlayerPawn (USeqVar_Player child)
// ---------------------------------------------------------------------------------------------------------------------

#if RECOMP_PENDING_DECLS
// 0x1116BEF0 UHuxleySeqVar_PlayerPawn vtable +372 (slot 93), USequenceVariable::SupportsProperty (returns FALSE)
UBOOL UHuxleySeqVar_PlayerPawn::SupportsProperty(UProperty* Property)
{
    return FALSE;
}

// 0x1116BF00 UHuxleySeqVar_PlayerPawn vtable +376 (slot 94), USequenceVariable::PublishValue (name is a guess)
// Refreshes the player reference through GetObjectRef(0) (vtable slot 91), then runs the USeqVar_Object publish
// routine (0x10B9EFA0, unsequence.cpp).
void UHuxleySeqVar_PlayerPawn::PublishValue(USequenceOp* Op, UProperty* Property, FSeqVarLink& VarLink)
{
    GetObjectRef(0);
    USeqVar_Object::PublishValue(Op, Property, VarLink);
}
#endif

// 0x1116BF80 UHuxleySeqVar_PlayerPawn vtable +8 (slot 2): scalar deleting destructor (generated).

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyBugReportMenu
// ---------------------------------------------------------------------------------------------------------------------

// 0x1116BFB0 UHuxleyBugReportMenu::execCreateBugReportFile
// 0x1116C0B0 UHuxleyBugReportMenu::execMakeReport
// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyUIIndexImage (IUIDataStoreSubscriber subobject at +0x44C = this + 275 dwords)
// ---------------------------------------------------------------------------------------------------------------------

// 0x1116C1B0 UHuxleyUIIndexImage::execSetDataStoreBinding
// 0x1116C290 UHuxleyUIIndexImage::execGetDataStoreBinding (tag empty; interface vtable +8 on the +0x44C subobject)
// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyUISpiderChart
// ---------------------------------------------------------------------------------------------------------------------

// 0x1116C390 UHuxleyUISpiderChart::execSetValues
// ---------------------------------------------------------------------------------------------------------------------
// UUIEventButton (IUIDataStoreSubscriber subobject at +0x46C = this + 283 dwords)
// ---------------------------------------------------------------------------------------------------------------------

// 0x1116C470 UUIEventButton::execSetDataStoreBinding
// 0x1116C550 UUIEventButton::execGetDataStoreBinding
// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyUIEditBox / UHuxleyUIEditBox_Chat
// ---------------------------------------------------------------------------------------------------------------------

// 0x1116C650 UHuxleyUIEditBox::execInitialValue
// 0x1116C730 UHuxleyUIEditBox::execGetStrWidth
// 0x1116C7E0 UHuxleyUIEditBox_Chat::execSetChatModeByText
// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyUIInputBindingList
// ---------------------------------------------------------------------------------------------------------------------

// 0x1116C890 UHuxleyUIInputBindingList::execGetInvalidBinding
// ---------------------------------------------------------------------------------------------------------------------
// 0x1116C950 FHuxleyZeroedRecord208::FHuxleyZeroedRecord208 (zero-fills 208 bytes) is defined inline in
// HuxleyGame_17.types.h.
// 0x1116CA20 .. 0x1116D560: 21 x TArray<T>::~TArray() = Remove(0, ArrayNum) + appFree(Data); generated (see NOTES).
// ---------------------------------------------------------------------------------------------------------------------
