// Engine side of the recomp build: the UE3 engine headers of the private 3240 port (C:\HuxleyEngine3240, reached through the
// include path only; nothing from it is copied into this repo; %HUXLEY_ENGINE% overrides the location). Since R1 (2026-11-18)
// the Huxley class headers come from that tree's make output too (see HuxleyGamePre.h / HuxleyGameAll.h).
#pragma once
#include "Engine.h"
#include "EngineAIClasses.h"
#include "EngineAnimClasses.h"
#include "EngineAudioDeviceClasses.h"
#include "EngineDecalClasses.h"
#include "EngineFogVolumeClasses.h"
#include "EngineInterpolationClasses.h"
#include "EngineLensFlareClasses.h"
#include "EngineMaterialClasses.h"
#include "EngineParticleClasses.h"
#include "EnginePhysicsClasses.h"
#include "EnginePrefabClasses.h"
#include "EngineSequenceClasses.h"
#include "EngineSoundClasses.h"
#include "EngineSoundNodeClasses.h"
#include "EngineUserInterfaceClasses.h"
#include "EngineUIPrivateClasses.h"
#include "EngineUISequenceClasses.h"
#include "GameFramework.h"
#include "UnIpDrv.h"
#include "OnlineSubsystemGameSpy.h"      // UOnlineSubsystemGameSpy, the base of UHuxleySubsystem

// Script `map{K,V}` members are TMap in C++; until the 3240 TMap layout is confirmed they are mirrored by size.
#ifndef RECOMP_MAP_MIRROR
#define RECOMP_MAP_MIRROR
struct FMap_Mirror { void* Pairs; INT PairNum; INT PairMax; void* Hash; INT HashNum; };
#endif
