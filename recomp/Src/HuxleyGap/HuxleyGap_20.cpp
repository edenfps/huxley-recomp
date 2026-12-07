// HuxleyGap_20.cpp - unattributed functions idx 1662-1735 of decomp/huxleygap.tags.tsv (0x11244830 .. 0x1124AA60+),
// huxleygap.c lines 36490-38276. See HuxleyGap_20.NOTES.md for the 74-function table.
//
// 74 functions: 20 are real source (written below: 16 members/overrides + the 4 methods of the aggro-radius debug scene proxy), 54 are
// generated (IMPLEMENT_CLASS pieces, InternalConstructors, deleting dtors, std::vector<E44> helpers, a Cast<>) and only listed in the NOTES.
// Everything real belongs to huxleyweapon.cpp (projectiles, shield, explosion light, weapon data, weapon trace helpers) or
// huxleymonsteraggrocomponent.cpp (aggro component and its debug sphere proxy).
//
// Exe facts used here (all checked in the disassembly):
//  - GWorld is the global at 0x123DA1FC. 0x10B7BA00 = UWorld::SingleLineCheck(Hit, SourceActor, End, Start, TraceFlags, Extent, 0).
//    0x10B79B80 = UWorld::MoveActor(Actor, Delta, NewRotation, MoveFlags, Hit). 0x10AD2F30 = UWorld::HasBegunPlay.
//  - 0x10B698E0 = APawn::IsHumanControlled (Controller && Controller->GetAPlayerController(), vtable +708),
//    0x10B69910 = APawn::IsLocallyControlled, 0x10BC1240 = UActorComponent::IsOwnerSelected (Owner && Owner->IsSelected(), vtable +204).
//  - 0x10B19980 = AActor::BeginTouch(Other, OtherComp, HitLocation, HitNormal) (UnActor.cpp:2109 body, 0x10B19760 = TouchTo).
//  - 0x10BC1330 = UActorComponent::Tick, 0x10BC47E0 = UActorComponent::Attach, 0x10BC1270 = UActorComponent::UpdateTransform,
//    0x10F23210 = UPointLightComponent::Attach, 0x10BC5320 = UActorComponent::BeginDeferredReattach.
//  - ProcessDelegate is vtable +248 (UObject slot 62); the OnLightFinished delegate call is the helper 0x112444C0 (outside this slice).
//
// Definitions that need a declaration the generated headers do not have yet sit inside #if RECOMP_PENDING_DECLS
// (the declarations are in HuxleyGap_20.decls).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyGap_20.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// HUXLEYGAME_* function names are defined in Src/Generated/HuxleyRegistrants.cpp.
extern FName HUXLEYGAME_OnLightFinished;

// 0x1124A770 (HuxleyMisc_03.cpp): FDrawMonsterAggroAreaSceneProxy slot 18, written there as a free function on the raw object.
extern DWORD HxDrawMonsterAggroAreaSceneProxy_GetMemoryFootprint(const void* Proxy);

// (retail AActor vtable +736 = slot 184 = AActor::GetAProjectile(), base 0x10959C30 returns NULL, AProjectile 0x1095D680 returns this;
// ours has it at slots 180/181, so the former raw call is a named call at its single use below)

/*-----------------------------------------------------------------------------
	AHuxleyWeapon  (huxleyweapon.cpp)
-----------------------------------------------------------------------------*/

// 0x11245510  native AActor GetWeaponTraceTarget(vector TraceEnd, vector TraceStart)   (thunk 0x1114C490 calls it directly)
//   One zero-extent line trace from TraceStart to TraceEnd with the fixed trace flags 0x2203F (139455), ignoring the weapon
//   itself as source actor; returns the actor that was hit (NULL when nothing). The FCheckResult is the ordinary Hit(1.f).
AActor* AHuxleyWeapon::GetWeaponTraceTarget(FVector TraceEnd, FVector TraceStart)
{
	FCheckResult Hit(1.f);
	GWorld->SingleLineCheck(Hit, this, TraceEnd, TraceStart, 139455, FVector(0.f, 0.f, 0.f));
	return Hit.Actor;
}

// 0x112455C0  native AActor GetWeaponTraceTargetEx(vector TraceEnd, vector TraceStart, out vector outLocation)
//   Same trace, and the hit location is copied out as well (written even when nothing was hit: it is then the FCheckResult default).
AActor* AHuxleyWeapon::GetWeaponTraceTargetEx(FVector TraceEnd, FVector TraceStart, FVector& outLocation)
{
	FCheckResult Hit(1.f);
	GWorld->SingleLineCheck(Hit, this, TraceEnd, TraceStart, 139455, FVector(0.f, 0.f, 0.f));
	outLocation = Hit.Location;
	return Hit.Actor;
}

/*-----------------------------------------------------------------------------
	UHuxleyWeaponData  (huxleyweapon.cpp)
-----------------------------------------------------------------------------*/

// 0x112497D0  [vtable +288, slot 72]  native CopyProperties(UHuxleyWeaponData Target)   (thunk: HuxleyGame_B execCopyProperties)
//   Copies every portable property declared below UObject from this data object into Target: for each property of UHuxleyWeaponData
//   (TFieldIterator, supers included) that is CPF_Edit (PropertyFlags bit 0), is portable (UProperty vtable +356 = Port(0)) and whose
//   owner class (vtable +288) is not UObject, CopyCompleteValue(Target + Offset, this + Offset, 0, 0, 0) is called.
//   The three zero arguments are the 3240 CopyCompleteValue extras (SubobjectRoot, DestOwnerObject, InstanceGraph).
void UHuxleyWeaponData::CopyProperties(UHuxleyWeaponData* Target)
{
	for (TFieldIterator<UProperty> It(UHuxleyWeaponData::StaticClass()); It; ++It)
	{
		UProperty* Property = *It;
		if ((Property->PropertyFlags & CPF_Edit) && Property->Port(0) && Property->GetOwnerClass() != UObject::StaticClass())
		{
			Property->CopyCompleteValue((BYTE*)Target + Property->Offset, (BYTE*)this + Property->Offset, NULL, NULL, NULL);
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyProjectile  (huxleyweapon.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11244E70  [vtable +444, slot 111 = AActor::TickSpecial]  Inherited unchanged by AHuxleyWasteProjectileBase, AHuxleyMultiProjectile,
//   AHuxleyProj_Grenade; overridden by AHuxleyProj_SeekingRocket (0x112458C0, Super = this).
//   Once, on the first tick that has an Instigator, bCheckProjectileLight (+0x204 bit 4) is cleared and, when the instigator is a human
//   controlled pawn controlled locally, script's CreateProjectileLight event (helper 0x11244510) is fired. Super is AActor::TickSpecial, an empty
//   function (nullsub_13). EXE QUIRK: the flag is only cleared when Instigator is set; without one it stays and is retried next tick.
void AHuxleyProjectile::TickSpecial(FLOAT DeltaSeconds)
{
	AActor::TickSpecial(DeltaSeconds);
	if (bCheckProjectileLight && Instigator)
	{
		bCheckProjectileLight = FALSE;
		if (Instigator->IsHumanControlled() && Instigator->IsLocallyControlled())
		{
			eventCreateProjectileLight();
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyProj_SeekingRocket  (huxleyweapon.cpp)
-----------------------------------------------------------------------------*/

// 0x112458C0  [vtable +444, slot 111 = AActor::TickSpecial]  homing: steers by setting Acceleration towards the Seeking actor.
//   Not while bShuttingDown. A seeking target equal to the Instigator is dropped. InitialDir (+0x31C) is latched once from the normalized
//   Velocity. dot = InitialDir . normalize(target - Location): at or below 0.35 the rocket stops steering (Acceleration = 0), otherwise
//   Acceleration = dir * (|Velocity| * strength) where strength is
//     - target is an AHuxleyAirVehicle (0x11245730 Cast): 20 when dot(target's forward, dir) > 0.7 and BaseTrackingStrength != 0, else 12
//       (a different test from the other branch: BaseTrackingStrength is only a switch here, not a factor);
//     - otherwise BaseTrackingStrength * (8 for an AHuxleyVehicle, 0x1115FF20 Cast, else 6).
//   The exe's SafeNormal is an inline reciprocal-sqrt with one Newton step (1e-8 cut-off): FVector::SafeNormal() is used here, results
//   may differ in the last bit.
void AHuxleyProj_SeekingRocket::TickSpecial(FLOAT DeltaSeconds)
{
	AHuxleyProjectile::TickSpecial(DeltaSeconds);		// 0x11244E70
	if (bShuttingDown)
	{
		return;
	}
	if (Seeking == NULL)
	{
		return;
	}
	if (Seeking == Instigator)
	{
		Seeking = NULL;
		return;
	}
	if (InitialDir.X == 0.f && InitialDir.Y == 0.f && InitialDir.Z == 0.f)
	{
		InitialDir = Velocity.SafeNormal();
	}
	const FVector TargetLocation = Seeking->GetTargetLocation(this);		// vtable +320
	const FVector Dir = (TargetLocation - Location).SafeNormal();
	const FLOAT Dot = InitialDir.Y * Dir.Y + Dir.X * InitialDir.X + InitialDir.Z * Dir.Z;
	if (Dot <= 0.35f)
	{
		Acceleration = FVector(0.f, 0.f, 0.f);
	}
	else
	{
		FLOAT Strength;
		if (Cast<AHuxleyAirVehicle>(Seeking))
		{
			const FVector Forward = Seeking->Rotation.Vector();		// 0x10A1D7C0
			const FLOAT ForwardDot = Forward.Y * Dir.Y + Forward.X * Dir.X + Forward.Z * Dir.Z;
			Strength = (BaseTrackingStrength * (double)(ForwardDot > 0.69999999f) == 0.0) ? 12.f : 20.f;
		}
		else
		{
			Strength = BaseTrackingStrength * (Cast<AHuxleyVehicle>(Seeking) ? 8.f : 6.f);
		}
		const FLOAT Magnitude = Velocity.Size() * Strength;		// 0x109F24C0
		Acceleration = FVector(Dir.X * Magnitude, Dir.Y * Magnitude, Magnitude * Dir.Z);
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyInquisitorProjectile  (huxleyweapon.cpp)
-----------------------------------------------------------------------------*/

// 0x11244EC0  [vtable +416, slot 104]  AActor::BeginTouch override (non-virtual in the 2007 engine; the exe has it in the vtable).
//   Touching a blocking volume is ignored (the inline IsA(ABlockingVolume) chain walk; Other is dereferenced without a NULL test, so
//   a NULL Other crashes as in the exe). Everything else goes to AActor::BeginTouch (0x10B19980).
//   The decompiler returns the class pointer from the "is a blocking volume" path; the function is void.
void AHuxleyInquisitorProjectile::BeginTouch(AActor* Other, UPrimitiveComponent* OtherComp, const FVector& HitLocation, const FVector& HitNormal)
{
	if (!Other->IsA(ABlockingVolume::StaticClass()))
	{
		AActor::BeginTouch(Other, OtherComp, HitLocation, HitNormal);
	}
}

// 0x11244F30  [vtable +348, slot 87 = AActor::IsBlockedBy (virtual in the exe, non-virtual in the 2007 engine)]
//   The 2007 AActor::IsBlockedBy with one Huxley change: a world-geometry Other that is an ABlockingVolume (the inline IsA chain walk,
//   class global 0x123DB680) never blocks this projectile. Tests in the exe order: Primitive BlockActors (+0x120 bit 3), Other bWorldGeometry
//   (+0x7C bit 6), IgnoreBlockingBy both ways (slot 86, +344), Other IsBrush (vtable +700) or IsEncroacher (0x10B12080), this IsBrush/IsEncroacher;
//   the collision bits are the +0x80 bit field: bCollideWorld 0x80000, bBlockActors 0x200000.
UBOOL AHuxleyInquisitorProjectile::IsBlockedBy(const AActor* Other, const UPrimitiveComponent* Primitive) const
{
	if (Primitive && !Primitive->BlockActors)
	{
		return FALSE;
	}
	if (Other->bWorldGeometry)
	{
		if (Other->IsA(ABlockingVolume::StaticClass()))
		{
			return FALSE;
		}
		return bCollideWorld && Other->bBlockActors;
	}
	if (Other->IgnoreBlockingBy(this) || IgnoreBlockingBy(Other))
	{
		return FALSE;
	}
	if (Other->IsBrush() || Other->IsEncroacher())
	{
		return bCollideWorld && Other->bBlockActors;
	}
	if (IsBrush() || IsEncroacher())
	{
		return Other->bCollideWorld && bBlockActors;
	}
	return Other->bBlockActors && bBlockActors;
}

/*-----------------------------------------------------------------------------
	AHuxleyWeaponShield  (huxleyweapon.cpp)
-----------------------------------------------------------------------------*/

// 0x112452E0  [vtable +412, slot 103 = AActor::ShouldTrace]
//   The shield is traced only when the tracing actor is an owner-chain member: for a SourceActor that either asked for the 0x20000 trace
//   flag, answers TRUE to AActor vtable +736 (slot 184, unnamed) or is an AWeapon (IsA via 0x1095CE50 = AWeapon::StaticClass), the shield is
//   skipped (FALSE) when SourceActor is the shield itself or one of its Owner chain, and traced (TRUE) otherwise. Everything else: FALSE.
UBOOL AHuxleyWeaponShield::ShouldTrace(UPrimitiveComponent* Primitive, AActor* SourceActor, DWORD TraceFlags)
{
	if (SourceActor)
	{
		if ((TraceFlags & 0x20000) || SourceActor->GetAProjectile() != NULL || SourceActor->IsA(AWeapon::StaticClass()))
		{
			for (AActor* Test = this; Test; Test = Test->Owner)		// IsOwnedBy: the walk starts at the shield itself
			{
				if (Test == SourceActor)
				{
					return FALSE;
				}
			}
			return TRUE;
		}
	}
	return FALSE;
}

/*-----------------------------------------------------------------------------
	AHuxleyProj_Grenade  (huxleyweapon.cpp)
-----------------------------------------------------------------------------*/

// 0x112453B0  [vtable +516, slot 129 = AActor::physicsRotation(FLOAT deltaTime); name from the 2007 header, the body matches]
//   The grenade tumbles: Rotation += RotationRate * deltaTime per axis, moved through MoveActor with a zero Delta (collision test off).
//   EXE QUIRK kept: the "has the rotation changed" test compares the UNMASKED new angles with the old ones masked to 16 bits, so with an
//   old angle outside [0,65535] it moves on every call; the 2007 source compares with FRotator::operator!=.
void AHuxleyProj_Grenade::physicsRotation(FLOAT deltaTime)
{
	const FLOAT PitchStep = deltaTime * (FLOAT)RotationRate.Pitch;
	const FLOAT YawStep = (FLOAT)((double)RotationRate.Yaw * deltaTime);
	const FLOAT RollStep = (FLOAT)((double)RotationRate.Roll * deltaTime);
	const INT NewYaw = (INT)YawStep + Rotation.Yaw;
	const INT NewRoll = (INT)RollStep + Rotation.Roll;
	const INT NewPitch = (INT)PitchStep + Rotation.Pitch;
	if (NewPitch != (WORD)Rotation.Pitch || NewYaw != (WORD)Rotation.Yaw || NewRoll != (WORD)Rotation.Roll)
	{
		FCheckResult Hit(1.f);
		GWorld->MoveActor(this, FVector(0.f, 0.f, 0.f), FRotator(NewPitch, NewYaw, NewRoll), 0, Hit);
	}
}
#endif // RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	AHuxleyWeapon_RocketLauncherBase / AHuxleyOthelloRocketLauncherBase  (huxleyweapon.cpp)
-----------------------------------------------------------------------------*/

// 0x11245690  [vtable +796, slot 199]  native UpdateLockTarget(Actor NewLockTarget)
//   Only when the target changes (LockedTarget +0x618) script's AdjustLockTarget event is told; the field itself is set by script.
void AHuxleyWeapon_RocketLauncherBase::UpdateLockTarget(AActor* NewLockTarget)
{
	if (LockedTarget != NewLockTarget)
	{
		eventAdjustLockTarget(NewLockTarget);
	}
}

// 0x112456E0  [vtable +796, slot 199]  same body for the Othello launcher (LockedTarget at +0x620)
void AHuxleyOthelloRocketLauncherBase::UpdateLockTarget(AActor* NewLockTarget)
{
	if (LockedTarget != NewLockTarget)
	{
		eventAdjustLockTarget(NewLockTarget);
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyExplosionLight  (huxleyweapon.cpp)
-----------------------------------------------------------------------------*/

// UHuxleyExplosionLight uses the radius at +0x198 (408) of the 3240 UPointLightComponent. EngineLayouts3240.txt lists UPointLightComponent::Radius at
// 0x1A0 (416), eight bytes further (the layout dump pads ULightComponent to 412 for its FMatrix members). Brightness (+0x110) and LightColor
// (+0x114) agree. The code below addresses the radius by the exe offset.
#define HX_LIGHT_RADIUS(Light)	(*(FLOAT*)((BYTE*)(Light) + 408))

#if RECOMP_PENDING_DECLS
// 0x11245060  [vtable +284, slot 71 = UActorComponent::Attach]
//   First attach: take key 0 of the TimeShift track as the starting radius / brightness / colour (when there is a track) and mark the light
//   bInitialized (+0x200 bit 1), then the base attach (UPointLightComponent, 0x10F23210).
void UHuxleyExplosionLight::Attach()
{
	if (!bInitialized)
	{
		if (TimeShift.Num() > 0)
		{
			const FLightValues& First = TimeShift(0);
			HX_LIGHT_RADIUS(this) = First.Radius;
			Brightness = First.Brightness;
			LightColor = First.LightColor;
		}
		bInitialized = TRUE;
	}
	UPointLightComponent::Attach();
}

// 0x112450B0  [vtable +300, slot 75 = UActorComponent::Tick]
//   Plays the TimeShift track. DeltaTime is scaled by the owner's CustomTimeDilation (1 without an owner) and passed to the base Tick.
//   While bEnabled (+0x11C bit 0): Lifetime (+0x208) advances; passing the start time of the next key steps TimeShiftIndex, and the
//   light disables itself when the last key is reached (or when there is no next key at all). In between, radius, brightness and the four
//   colour bytes are linearly interpolated between the current and the next key (the exe does it in double precision and truncates each
//   colour byte). Then BeginDeferredReattach (0x10BC5320) is always called, and a disabled light fires its OnLightFinished delegate
//   (callable test 0x10B00B10, call helper 0x112444C0) with the light itself as the only parameter.
void UHuxleyExplosionLight::Tick(FLOAT DeltaTime)
{
	const FLOAT Dilation = Owner ? Owner->CustomTimeDilation : 1.f;
	DeltaTime = Dilation * DeltaTime;
	UPointLightComponent::Tick(DeltaTime);		// 0x10BC1330
	if (!bEnabled)
	{
		return;
	}
	const INT Count = TimeShift.Num();
	if (Count > TimeShiftIndex + 1)
	{
		FLightValues* Keys = (FLightValues*)TimeShift.GetData();
		Lifetime += DeltaTime;
		if ((double)Lifetime > (double)Keys[TimeShiftIndex + 1].StartTime)
		{
			TimeShiftIndex = TimeShiftIndex + 1;
			if (Count <= TimeShiftIndex + 1)
			{
				bEnabled = FALSE;
			}
		}
		if (bEnabled)
		{
			const FLightValues& Cur = Keys[TimeShiftIndex];
			const FLightValues& Next = Keys[TimeShiftIndex + 1];
			const double StartTime = Cur.StartTime;
			const FLOAT Alpha = (FLOAT)(((double)Lifetime - StartTime) / (double)(Next.StartTime - (FLOAT)StartTime));
			const double Inverse = 1.0 - Alpha;
			HX_LIGHT_RADIUS(this) = (FLOAT)((double)Next.Radius * Alpha + (double)Cur.Radius * Inverse);
			Brightness = (FLOAT)((double)Next.Brightness * Alpha + (double)Cur.Brightness * Inverse);
			LightColor.B = (BYTE)(INT)((double)Next.LightColor.B * Alpha + (double)Cur.LightColor.B * Inverse);
			LightColor.G = (BYTE)(INT)((double)Next.LightColor.G * Alpha + (double)Cur.LightColor.G * Inverse);
			LightColor.R = (BYTE)(INT)((double)Next.LightColor.R * Alpha + (double)Cur.LightColor.R * Inverse);
			LightColor.A = (BYTE)(INT)((double)Next.LightColor.A * Alpha + (double)Cur.LightColor.A * Inverse);
		}
	}
	else
	{
		bEnabled = FALSE;
	}
	BeginDeferredReattach();
	if (!bEnabled && __OnLightFinished__Delegate.IsCallable(this))
	{
		struct { UHuxleyExplosionLight* Light; } Parms;
		Parms.Light = this;
		ProcessDelegate(HUXLEYGAME_OnLightFinished, &__OnLightFinished__Delegate, &Parms);
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyMonsterAggroComponent  (huxleymonsteraggrocomponent.cpp)
-----------------------------------------------------------------------------*/

// 0x11249C00  [code chunk shared by Attach (0x11249D10) and UpdateTransform (0x11249D20), reached by a tail jump; decomp/huxleygap.c shows it
//   under the 0x11249D20 header]
//   Pushes the aggro ranges to the five editor preview spheres (those that exist): SphereRadius (+0x1D0) = AggroRange, MeleeRange,
//   SoundRange, MaximumAttackRange, CallRange, and each preview's Translation (+0x190) = this Translation (+0x78) - EXCEPT the last (CallRange)
//   preview, which takes Owner->CollisionComponent->Translation (Owner +0x168, component +0x190). The Owner is dereferenced without a NULL test.
static void HxMonsterAggro_UpdatePreviews(UHuxleyMonsterAggroComponent* Comp, AActor* Owner)
{
	UDrawHuxleyMonsterAggroRadiusComponent* Previews[5] = { Comp->PreviewAggroRange, Comp->PreviewMeleeRange, Comp->PreviewSoundRange, Comp->PreviewMaximumAttackRange, Comp->PreviewCallRange };
	const FLOAT Ranges[5] = { Comp->AggroRange, Comp->MeleeRange, Comp->SoundRange, Comp->MaximumAttackRange, Comp->CallRange };
	for (INT i = 0; i < 4; i++)
	{
		if (Previews[i])
		{
			Previews[i]->SphereRadius = Ranges[i];
			Previews[i]->Translation = Comp->Translation;
		}
	}
	if (Previews[4])
	{
		Previews[4]->SphereRadius = Ranges[4];
		Previews[4]->Translation = Owner->CollisionComponent->Translation;		// EXE QUIRK: not Comp->Translation
	}
}

// 0x11249D10  [vtable +284, slot 71 = UActorComponent::Attach]   base attach, then the preview update chunk
void UHuxleyMonsterAggroComponent::Attach()
{
	UActorComponent::Attach();		// 0x10BC47E0
	HxMonsterAggro_UpdatePreviews(this, Owner);
}

// 0x11249D20  [vtable +288, slot 72 = UActorComponent::UpdateTransform]   base update, then the preview update chunk
void UHuxleyMonsterAggroComponent::UpdateTransform()
{
	UActorComponent::UpdateTransform();		// 0x10BC1270
	HxMonsterAggro_UpdatePreviews(this, Owner);
}

/*-----------------------------------------------------------------------------
	UDrawHuxleyMonsterAggroRadiusComponent + FDrawMonsterAggroAreaSceneProxy  (huxleymonsteraggrocomponent.cpp)
-----------------------------------------------------------------------------*/

// 0x1124A170  [vtable +456, slot 114 = UPrimitiveComponent::CreateSceneProxy]
//   A proxy only exists when the owner is selected (editor) or the world has already begun play: otherwise NULL.
FPrimitiveSceneProxy* UDrawHuxleyMonsterAggroRadiusComponent::CreateSceneProxy()
{
	if (!IsOwnerSelected() && !GWorld->HasBegunPlay())
	{
		return NULL;
	}
	return new FDrawMonsterAggroAreaSceneProxy(this);		// operator new(176, 8)
}
#endif // RECOMP_PENDING_DECLS

// 0x11249D50  FDrawMonsterAggroAreaSceneProxy constructor: base ctor (0x10C766E0) then a copy of the sphere component's draw settings.
//   The two bits are copied separately (xor-masking), bit 0 then bit 1; there is no bSelected in the 3240 proxy.
FDrawMonsterAggroAreaSceneProxy::FDrawMonsterAggroAreaSceneProxy(const UDrawSphereComponent* InComponent)
	: FPrimitiveSceneProxy(InComponent),
	  SphereColor(InComponent->SphereColor),
	  SphereMaterial(InComponent->SphereMaterial),
	  SphereRadius(InComponent->SphereRadius),
	  SphereSides(InComponent->SphereSides),
	  bDrawWireSphere(InComponent->bDrawWireSphere),
	  bDrawLitSphere(InComponent->bDrawLitSphere)
{
}

// 0x1124A480  [slot 11, +44]  The proxy is dynamically relevant when IsShown (0x10C731C0) and the view family shows the 0x10000000 bit of
//   ShowFlags (low dword; the constant is not in the 2007 flags); the depth priority group is the fixed group 1 (SDPG_World in 3240).
FPrimitiveViewRelevance FDrawMonsterAggroAreaSceneProxy::GetViewRelevance(const FSceneView* View)
{
	const DWORD Shown = (DWORD)View->Family->ShowFlags & 0x10000000;
	FPrimitiveViewRelevance Result;		// the exe stores 0x100 (only bOpaqueRelevance) into the low half
	Result.bDynamicRelevance = IsShown(View) && Shown;
	Result.SetDPG(1, TRUE);
	return Result;
}

// 0x1124A770  [slot 18, +72]  defined as a free function in HuxleyMisc_03.cpp (176 + 4 * the INT at +0x88); forwarded to here so the class is not abstract.
DWORD FDrawMonsterAggroAreaSceneProxy::GetMemoryFootprint() const
{
	return HxDrawMonsterAggroAreaSceneProxy_GetMemoryFootprint(this);
}

// 0x11249DD0  [slot 17, +68]  returns the constant 1018 (the memory stat id; the 2007 proxy returns STAT_GameToRendererMallocOther)
EMemoryStats FDrawMonsterAggroAreaSceneProxy::GetMemoryStatType() const
{
	return (EMemoryStats)1018;
}

// 0x1124A200  [slot 19, +76]  (see the .types.h note) same drawing as the 2007 FDrawSphereSceneProxy::DrawDynamicElements, always in group 1:
//   three wire circles through the origin (axes XY, XZ, YZ of LocalToWorld, which sits at proxy +32) when bDrawWireSphere,
//   and a lit sphere (Sides x Sides/2) when bDrawLitSphere and the material exists and the view family is not in wireframe (ShowFlags 0x800).
void FDrawMonsterAggroAreaSceneProxy::DrawAggroAreaElements(FPrimitiveDrawInterface* PDI, const FSceneView* View, UINT DPGIndex)
{
	if (bDrawWireSphere)
	{
		DrawCircle(PDI, LocalToWorld.GetOrigin(), LocalToWorld.GetAxis(0), LocalToWorld.GetAxis(1), SphereColor, SphereRadius, SphereSides, 1);
		DrawCircle(PDI, LocalToWorld.GetOrigin(), LocalToWorld.GetAxis(0), LocalToWorld.GetAxis(2), SphereColor, SphereRadius, SphereSides, 1);
		DrawCircle(PDI, LocalToWorld.GetOrigin(), LocalToWorld.GetAxis(1), LocalToWorld.GetAxis(2), SphereColor, SphereRadius, SphereSides, 1);
	}
	if (bDrawLitSphere && SphereMaterial && !((DWORD)View->Family->ShowFlags & 0x800))
	{
		DrawSphere(PDI, LocalToWorld.GetOrigin(), FVector(SphereRadius, SphereRadius, SphereRadius), SphereSides, SphereSides / 2, SphereMaterial->GetRenderProxy(FALSE), 1);
	}
}

// Layout checks against the retail exe (IDA HuxleyMMOGame_2010-06-21).
// FPrimitiveSceneProxy is the retail 3240 layout (ViewSpaceTranslation at +0x70, 144 bytes; engine Port3240_CheckLayout), so every
// proxy member below sits at the exe's own offset.
template<int Ours, int Exe> struct HxGap20LayoutIs { static_assert(Ours == Exe, "layout differs from the exe"); };
template struct HxGap20LayoutIs<sizeof(FDrawMonsterAggroAreaSceneProxy), 176>;  // exe (operator new(176) 0x1124A170)
template struct HxGap20LayoutIs<STRUCT_OFFSET(FDrawMonsterAggroAreaSceneProxy, SphereColor), 0x90>;  // ctor 0x11249D50
template struct HxGap20LayoutIs<STRUCT_OFFSET(FDrawMonsterAggroAreaSceneProxy, SphereRadius), 0x98>;
template struct HxGap20LayoutIs<STRUCT_OFFSET(FDrawMonsterAggroAreaSceneProxy, SphereSides), 0x9C>;
