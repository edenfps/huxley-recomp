// HuxleyUI_10.types.h - C++-only helper types for HuxleyUI_10.cpp (no .uc; to be merged into one header later).
#pragma once

#ifndef RECOMP_TYPE_FHxUIListItem3240
#define RECOMP_TYPE_FHxUIListItem3240
// 3240 FUIListItem: 36 bytes, zero-initialised by UHuxleyUIComp_ListPresenterWidgets::InsertElement (0x111F7870).
// The 490 reference header's FUIListItem is a different size, so the exe-sized mirror is used for the ListItems array (+0x5C).
struct FHxUIListItem3240
{
	INT Words[9];
	FHxUIListItem3240() { appMemzero(this, sizeof(*this)); }
};
#endif

#ifndef RECOMP_TYPE_FHxScreenResolution3240
#define RECOMP_TYPE_FHxScreenResolution3240
// Element of the array filled by the UClient vtable +312 call (supported resolutions); 12 bytes (0x111F8290).
struct FHxScreenResolution3240
{
	INT ResX;
	INT ResY;
	INT RefreshRate;	// third dword: not read by this slice (name is a guess)
};
#endif

#ifndef RECOMP_TYPE_FHxSceneViewFamily3240
#define RECOMP_TYPE_FHxSceneViewFamily3240
// Opaque storage for the 3240 scene view family built on the stack by UHuxleyUIMeshWidget::Render_Widget (0x111F7BC0).
// The exe reserves at least 0x34 bytes; ShowFlags (QWORD) is at +0xC. Constructor 0x10B0DC60, destructor 0x10EAC740.
struct FHxSceneViewFamily3240
{
	BYTE Data[0x80];
};
#endif
