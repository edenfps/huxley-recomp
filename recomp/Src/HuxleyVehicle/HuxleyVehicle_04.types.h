// HuxleyVehicle_04.types.h - 3240 engine pieces the reference headers lack, for huxleyvehicle.cpp slice 04.
// Exe thiscall -> __fastcall free function here (first arg = this, second = unused edx); never linked.
#pragma once

#ifndef RECOMP_TYPE_HxV04_Externs
#define RECOMP_TYPE_HxV04_Externs

// UAudioComponent (3240 API; the reference class has none of these)
// UAudioComponent bit 7 of the byte at +0x74 (bWasPlaying in the 3240 layout)
#define HXV_AC_WASPLAYING(Comp)		((*((BYTE*)(Comp) + 0x74) & 0x80) != 0)

// USkeletalMeshComponent::FindSkelControl(FName) (3240; null when the mesh has no anim tree)

// FCheckResult physical-material resolver: writes the resolved UPhysicalMaterial* to Out+4 (Out is a 28-byte scratch).
// The vehicle code ignores the result (Hit.Material is read directly afterwards). Not a pure helper (its last fallback calls 0x10BBCBD0).

// UParticleSystemComponent::bIsActive = bit 12 of the dword at +0x1F0 (3240 layout)
#define HXV_PSC_ISACTIVE(Comp)		((*(DWORD*)((BYTE*)(Comp) + 0x1F0) & 0x1000) != 0)
// UPrimitiveComponent HiddenGame = bit 2 of the dword at +0xFC
#define HXV_PC_HIDDENGAME(Comp)		((*(DWORD*)((BYTE*)(Comp) + 0xFC) & 4) != 0)
// UPrimitiveComponent::Translation (+0x190, FVector)
#define HXV_PC_TRANSLATION(Comp)	(*(FVector*)((BYTE*)(Comp) + 0x190))

// UProperty::Offset_Internal (+108) and UStructProperty::Struct (+144) in the exe layout
#define HXV_PROP_OFFSET(Prop)			(*(INT*)((BYTE*)(Prop) + 108))
#define HXV_STRUCTPROP_STRUCT(Prop)		(*(UStruct**)((BYTE*)(Prop) + 144))

#endif
