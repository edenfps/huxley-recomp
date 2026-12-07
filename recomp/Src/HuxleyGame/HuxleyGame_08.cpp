// HuxleyGame_08.cpp - huxleygame.cpp reconstruction, slice 08 (functions idx 523-589 of huxleygame.tags.tsv,
// 0x11153150 - 0x11156310). See HuxleyGame_08.NOTES.md.
//
// 67 functions: 59 UnrealScript native thunks (execFoo) of assorted Huxley classes (item helper, lazy load objects,
// settings, unit tests, kismet nodes, UI widgets), 4 deleting destructors, 1 package getter, and 9 untagged thunks that
// were identified from their vtable slot / .uc parameter lists (see NOTES). Every thunk is the usual shape: P_GET_* for each script parameter in .uc order, P_FINISH, then call
// the C++ method and store the result. The method bodies live elsewhere in the exe (not in this slice).
//
// Calls that the exe makes through the vtable are written as ordinary calls of the (virtual) method. Where the generated
// header lacks the virtual declaration (or declares it non-virtual although the exe dispatches through the vtable) the
// corrected declaration is in HuxleyGame_08.decls; thunks whose callee is not declared in the header are inside
// #if RECOMP_PENDING_DECLS.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif

// ===========================================================================================================
// UHuxleyItemSystemHelper  (callees are NON-virtual methods; this = ecx is passed straight through)
// ===========================================================================================================

// ===========================================================================================================
// UHuxleyLazyLoadObject / UHuxleyTribeItemResource
// ===========================================================================================================

// 0x11153660  [deleting-dtor, UHuxleyLazyLoadObject vtable +8]  generated: scalar deleting destructor
//             (decompiler shows stdiobuf::~stdiobuf = the shared ~UObject tail + appFree, see NOTES)

// ===========================================================================================================
// UHuxleyMMOCustomAnimSet
// ===========================================================================================================

// ===========================================================================================================
// UHuxleySystemSettings
// ===========================================================================================================

// 0x111539E0  [deleting-dtor, UHuxleyTableProcessor vtable +8]  generated: scalar deleting destructor

// ===========================================================================================================
// UHuxleyProfileSettings
// ===========================================================================================================

// ===========================================================================================================
// UHuxleyLocalPlayer / UHuxleyGameEngine
// ===========================================================================================================

// ===========================================================================================================
// UUnitTestCase / UTestMovieTexture
// ===========================================================================================================

// 0x11154320  [deleting-dtor, UInterpTrackInstCaption vtable +8]  generated: scalar deleting destructor
// 0x111543C0  [deleting-dtor, UInterpTrackInstStation vtable +8]  generated: scalar deleting destructor

// ===========================================================================================================
// Kismet nodes
// ===========================================================================================================

// 0x11154D90  [generated: lazily created UPackage for "HuxleyGame" = the package getter behind
//             IMPLEMENT_PACKAGE / the DECLARE_CLASS(..., HuxleyGame) static-class code]
//             static UPackage* HuxleyGamePackage = FindOrCreatePackage(L"HuxleyGame") (sub_11258F10), then
//             sub_11250270 (package registration); cached in dword_123F1440.

// ===========================================================================================================
// UHuxleyUIComp_ListPresenterWidgets
// ===========================================================================================================

// ===========================================================================================================
// UHuxleyUIRangeAnimation
// ===========================================================================================================

// ===========================================================================================================
// UI interaction / data stores / data providers
// ===========================================================================================================

// ===========================================================================================================
// UHuxleyGameUISceneClient
// ===========================================================================================================

// ===========================================================================================================
// UHuxleyUIBarGraph  (decompiler shows __userpurge with a garbled stack parameter; the parameters are the .uc ones)
// ===========================================================================================================

// ===========================================================================================================
// UHuxleyUIHueSlider
// ===========================================================================================================

// ===========================================================================================================
// UHuxleyUIIndexImage  (callee is an IUIDataStoreSubscriber interface slot of the subobject at this+0x44C)
// ===========================================================================================================

// ===========================================================================================================
// UHuxleyUISpiderChart
// ===========================================================================================================
