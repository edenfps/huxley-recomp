// HuxleyVehicle_06.types.h - exe-only helpers for huxleyvehicle.cpp slice 06 (idx 247-289).
// Exe thiscall -> __fastcall free function here (first arg = this, second = unused edx); nothing is linked.
#pragma once

#ifndef RECOMP_TYPE_HxV06_Externs
#define RECOMP_TYPE_HxV06_Externs

// UE3 FixedTurn(Current, Desired, DeltaRate): moves a 16-bit angle towards Desired by at most |DeltaRate| going the short
// way round; returns the new angle masked to 16 bits (0 DeltaRate returns Current unchanged).
extern INT FixedTurn(INT Current, INT Desired, INT DeltaRate);												// 0x10BC7AE0

// Generated delegate wrapper for UHuxleySkelControl_TurretConstrained.OnTurretStatusChange(bool bInMotion): thiscall,
// ProcessDelegate(HUXLEYGAME_OnTurretStatusChange, &__OnTurretStatusChange__Delegate (+0x118), &Parms{bInMotion != 0}, NULL).

// USVehicleSimBase::SetNxWheelShapeParams(NxWheelShape*, USVehicleWheel*, FLOAT LongGripScale, FLOAT LatGripScale):
// vtable +344 (slot 86), thiscall, 4 stack args. The reference declaration only exists with WITH_NOVODEX, so the call is made
// through the vtable pointer (the exe stores the wheel's PhysX shape at USVehicleWheel+0x104 as a bare pointer).
typedef void (__thiscall *HxV06_SetNxWheelShapeParamsFn)(USVehicleSimBase* This, void* WheelShape, USVehicleWheel* Wheel, FLOAT LongGripScale, FLOAT LatGripScale);
// Retail slot 86 (0x10C0EC90) = SetNxWheelShapeParams. The engine's vtable matches retail since UActorComponent got its slot 83 (2026-11-24);
// before that it was slot 85. Still raw because the declaration is under WITH_NOVODEX in the headers this file sees.
#define HXV06_SIM_VFN_SETNXWHEELSHAPEPARAMS(Sim) ((HxV06_SetNxWheelShapeParamsFn)((*(void***)(Sim))[86]))

// USVehicleWheel::WheelShape (+0x104) as the 3240 layout has it (void*).
#define HXV06_WHEEL_SHAPE(Wheel) (*(void**)((BYTE*)(Wheel) + 0x104))

#endif
