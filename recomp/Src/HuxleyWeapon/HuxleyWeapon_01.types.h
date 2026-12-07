// HuxleyWeapon_01.types.h - C++-only render-side class of huxleyweapon.cpp (no .uc): FHuxleySkeletalMeshSceneProxy.
// Created by UHuxleySkeletalMeshComponent::CreateSceneProxy (0x11248FB0); re-projects the first-person weapon mesh with its own FOV.
#pragma once

#ifndef RECOMP_TYPE_FHuxleySkeletalMeshSceneProxy
#define RECOMP_TYPE_FHuxleySkeletalMeshSceneProxy

// Exe layout (32-bit): vtable +0, FSkeletalMeshSceneProxy members up to +0xBC, FOV at +0xBC, sizeof 0xC0 (192, operator new(192) at 0x11248FB0).
// Reference (package 490) sizeof(FSkeletalMeshSceneProxy) is 192 already, i.e. 4 bytes more than the exe's 3240 base; FOV below lands at
// +0xC0 in the reference headers (the member is right, only its absolute offset is not). LocalToWorld is FPrimitiveSceneProxy +0x20 in both.
// The destructor is implicit: deleting dtor 0x11248F70 (vtable slot 0), body 0x11248F60 (sets the vtable, tail-calls ~FSkeletalMeshSceneProxy 0x10E56A70).
class FHuxleySkeletalMeshSceneProxy : public FSkeletalMeshSceneProxy
{
public:
	FLOAT FOV;		// exe +0xBC; 0 = draw with the scene's own matrices

	FHuxleySkeletalMeshSceneProxy(const USkeletalMeshComponent* Component, FLOAT InFOV);						// 0x11248E10
	virtual void GetWorldMatrices(const FSceneView* View, FMatrix& OutLocalToWorld, FMatrix& OutWorldToLocal);	// slot 19 +76, 0x11248E40
};

#endif
