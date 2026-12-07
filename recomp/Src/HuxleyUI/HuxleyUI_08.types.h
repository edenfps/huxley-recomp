// HuxleyUI_08.types.h - C++-only types used by huxleyui.cpp slice 08 (idx 342-367, 0x111F0B10-0x111F37A0).
#pragma once

#ifndef RECOMP_TYPE_IHxUIWidgetTick
#define RECOMP_TYPE_IHxUIWidgetTick
// The native interface HuxleyUIWidget (script `interface HuxleyUIWidget native(UI)`): its vtable has the usual
// GetUObjectInterface... at slot 0 and one more virtual at slot 1 that UHuxleyUIScene::Tick calls with the frame time
// (0x111F1360: `iface->vtable[+4](DeltaTime)`). The name is a guess; the header's IHuxleyUIWidget only has slot 0.
class IHxUIWidgetTick
{
public:
	virtual UObject* GetUObjectInterfaceHuxleyUIWidget() = 0;	// slot 0
	virtual void TickWidget(FLOAT DeltaSeconds) = 0;			// slot 1 (+4), name is a guess
};
#endif
