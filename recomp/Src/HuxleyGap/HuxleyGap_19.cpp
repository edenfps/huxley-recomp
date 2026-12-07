// HuxleyGap_19.cpp - unattributed functions idx 1568-1661 of decomp/huxleygap.tags.tsv (0x11238A90 .. 0x11244720).
// Real code here: the tail of huxleymmocharacter.cpp (AHuxleyCityNPC), huxleypickupgame.cpp / huxleywaste*.cpp (the pickup, waste
// generator and cargo classes with their wire-sphere scene proxy) and a few huxleyweapon.cpp / projectile virtuals. Everything
// else in the range (IMPLEMENT_CLASS pieces, InternalConstructors, deleting dtors, a TArray dtor, return-this stubs, a Cast<>,
// render-command bodies, event/delegate wrappers) is listed in HuxleyGap_19.NOTES.md and not written.
// Definitions that need a declaration the generated headers do not have sit inside RECOMP_PENDING_DECLS (HuxleyGap_19.decls).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyGap_19.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	AHuxleyCityNPC   (huxleymmocharacter.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11238A90  vtable +20 (slot 5) = UObject::PreSave override (3240 UObject order: 2 dtor, 3 PreSaveRoot, 4 PostSaveRoot, 5 PreSave, 6 Modify,
//   7 PostLoad). Editor-time bookkeeping: after the base PreSave, an NPC that streams (StreamingDistance > 0, constant at 0x11CB4F08 = 0.0f)
//   gets its StreamableSequence flagged (0x109A0150 = HxObject_MarkWithFlagRecursive) and the mesh's AnimLoadInfo.bForceLoad
//   (USkeletalMeshComponent +0x248 bit 0) is cleared; an NPC that never streams gets the mesh forced to load with the level.
void AHuxleyCityNPC::PreSave()
{
	AActor::PreSave();		// 0x10B76A30
	if (StreamingDistance > 0.0f)
	{
		if (StreamableSequence)
		{
			HxObject_MarkWithFlagRecursive(StreamableSequence, NULL);		// 0x109A0150
		}
		if (Mesh)
		{
			Mesh->AnimLoadInfo.bForceLoad = 0;		// AnimLoadInfo.bForceLoad (HXMMO_SKELMESHCOMP_ANIMLOADED's struct, +0x240 + 8); 64BIT: offset
		}
	}
	else if (Mesh)
	{
		Mesh->AnimLoadInfo.bForceLoad = 1;
	}
}
#endif

// 0x11238AF0  vtable +1064 (slot 266, new)  native DrawNPCIcon (execDrawNPCIcon in HuxleyGame_06 calls it through the vtable)   retn 0x2C
//   Draws IconHudTexture centred on IconLocation.XY, IconWidth wide, keeping the aspect ratio of IconCoord. IconAlpha and PlayerOwner are
//   not used. CurX/CurY are always set; the tile only when a texture exists. Same shape as AHuxleyVehicle::DrawVehicleIcon.
void AHuxleyCityNPC::DrawNPCIcon(UCanvas* Canvas, FVector IconLocation, FLOAT IconWidth, FLOAT IconAlpha, AHuxleyPlayerController* PlayerOwner, FLinearColor DrawColor)
{
	const FLOAT Ratio = IconCoord.VL / IconCoord.UL;		// +0x10B4 / +0x10B0
	const DOUBLE HalfWidth = 0.5 * IconWidth;
	const FLOAT X = (FLOAT)(IconLocation.X - HalfWidth);
	Canvas->CurX = X;		// +0x60
	const FLOAT Y = (FLOAT)(IconLocation.Y - HalfWidth * Ratio);
	Canvas->CurY = Y;		// +0x64
	if (IconHudTexture)		// +0x10A4
	{
		Canvas->DrawTile(IconHudTexture, X + Canvas->OrgX, Y + Canvas->OrgY, IconWidth, Ratio * IconWidth,		// 0x10CB9250 = UCanvas::DrawTile
			IconCoord.U, IconCoord.V, IconCoord.UL, IconCoord.VL, DrawColor);
	}
}

// 0x11241490  vtable +1072 (slot 268) = AHuxleyCityNPC::Unload   native function Unload()
//   The inverse of Load (HuxleyMMOCharacter_01): game only, and only when loaded (bLoaded, bit 0 of +0x1050). The class default NPC
//   (Cast<AHuxleyCityNPC>, 0x11241430) supplies the "nothing loaded" values: the three lazy properties are released, the mesh's
//   AnimSets array and every part's mesh + material are reset to the default object's. bLoaded itself is NOT cleared here
//   (nothing in this function writes it; PropertyUnloaded, HuxleyMMOCharacter_02, does).
void AHuxleyCityNPC::Unload()
{
	if (GIsGame && bLoaded)
	{
		AHuxleyCityNPC* Default = Cast<AHuxleyCityNPC>(GetClass()->GetDefaultObject(0));		// 0x11241430 is the Cast<> instantiation
		if (Mesh)
		{
			Port3240_Object_UnloadLazyLoadable(Mesh, FName(TEXT("AnimSets")), TRUE, this, 0);		// 0x1099DFD0
		}
		Mesh->AnimSets = Default->Mesh->AnimSets;		// 0x10DF9B60 TArray<UAnimSet*>::operator=; Mesh is NOT null-checked here
		Port3240_Object_UnloadLazyLoadable(this, FName(TEXT("Parts")), TRUE, this, 0);
		Port3240_Object_UnloadLazyLoadable(this, FName(TEXT("StreamableSequence")), TRUE, this, 0);
		for (INT PartIndex = 0; PartIndex < 7; PartIndex++)		// the exe's unrolled copy of Parts[0..6].mesh/Material (+0x7A0/+0x7A4, stride 24)
		{
			Parts[PartIndex].Mesh = Default->Parts[PartIndex].Mesh;
			Parts[PartIndex].Material = Default->Parts[PartIndex].Material;
		}
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyPickupRVBase   (huxleypickupgame.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x112416A0  vtable +820 (slot 205), retn 4. NAME IS A GUESS (APawn::ReachedDestination(AActor* Goal)): NULL goal -> FALSE; otherwise
//   the goal's target location (AActor vtable +304, slot 76, hidden FVector return; arguments: the pawn's Controller (+0x1D0) and the
//   goal itself) is checked against the pawn's own Location (+0xEC) by the engine helper 0x10B69CD0, and any nonzero result is TRUE.
UBOOL AHuxleyPickupRVBase::ReachedDestination(AActor* Goal)
{
	if (!Goal)
	{
		return FALSE;
	}
	// retail slot 76 (+304, base 0x10BD6EF0 = returns Location, retn 8) = AActor::GetDestination(AController*) (the third pushed
	// stack word in the exe is just Goal being reused as ReachedDestination's GoalActor argument). Named call.
	FVector GoalLocation = Goal->GetDestination(Controller);
	return APawn::ReachedDestination(Location, GoalLocation, Goal) != 0;		// 0x10B69CD0 = APawn::ReachedDestination(TestPosition, Dest, GoalActor)
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyPickupGamePartsBase   (huxleypickupgame.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11242290  vtable +444 (slot 111) = AActor::TickSpecial(FLOAT). Same body as AHuxleyDroppedLunaritePickupBase::TickSpecial (HuxleyGame_12):
//   only with a mesh, outside a dedicated server and while fading out (bFadeOut = bit 1 of +0x1C8) the mesh gets Clamp(LifeSpan, 0, 1)
//   through the component setter 0x10C6D240; and, if the actor was rendered in the last 0.2 s, the mesh yaw advances by
//   YawRotationRate * DeltaSeconds (cvtss2si rounding) and the transform update is queued.
void AHuxleyPickupGamePartsBase::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds);		// empty (0x10... null stub)
	if (PartsPickupMesh != NULL && WorldInfo->NetMode != NM_DedicatedServer && bFadeOut)
	{
		HxPrimitiveComponent_SetFloat10C(PartsPickupMesh, NULL, Clamp(LifeSpan, 0.0f, 1.0f));		// 0x10C6D240
		if ((WorldInfo->TimeSeconds - LastRenderTime) < 0.2f)
		{
			PartsPickupMesh->Rotation.Yaw += appRound(YawRotationRate * DeltaSeconds);
			PartsPickupMesh->BeginDeferredUpdateTransform();		// 0x10BC5360
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyPickupWasteGeneratorBase / UDrawHuxleyWasteGenRadiusComponent   (huxleywastegen*.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11242340  (non-virtual, untagged; name is ours)  Pushes the generator's settings into its wire-sphere component. Rotation is
//   zeroed; the sphere radius is PartsGenRadius; a zero WasteInitDir.Z becomes -1; the sphere is placed where the waste direction
//   (WasteInitDir) meets a plane SpawnZ away (XY = Location.XY + WasteInitDir.XY * SpawnZ / |WasteInitDir.Z|, Z = Location.Z), coloured
//   0xFFADEFE7 and made AbsoluteTranslation.
void AHuxleyPickupWasteGeneratorBase::UpdateRenderComponent()
{
	if (RenderComponent)		// +0x1F8
	{
		Rotation.Pitch = 0;
		Rotation.Yaw = 0;
		Rotation.Roll = 0;
		RenderComponent->SphereRadius = PartsGenRadius;		// +0x1D0 <- +0x1CC
		if (WasteInitDir.Z == 0.0f)
		{
			WasteInitDir.Z = -1.0f;		// 0xBF800000
		}
		const FLOAT LocationZ = Location.Z;
		const FLOAT AbsDirZ = (FLOAT)fabs(WasteInitDir.Z);
		const FLOAT SphereX = WasteInitDir.X * SpawnZ / AbsDirZ + Location.X;
		const FLOAT SphereY = SpawnZ * WasteInitDir.Y / AbsDirZ + Location.Y;
		RenderComponent->SphereColor.DWColor() = 0xFFADEFE7;		// +0x1C8
		RenderComponent->Translation.X = SphereX;		// +0x190
		RenderComponent->Translation.Y = SphereY;
		RenderComponent->Translation.Z = LocationZ;
		RenderComponent->AbsoluteTranslation = TRUE;		// bit 0 of +0x1B8
	}
}

// 0x11242450  vtable +380 (slot 95) = AActor::Spawned override: AActor::Spawned (0x10B2D280), then refresh the render sphere.
void AHuxleyPickupWasteGeneratorBase::Spawned()
{
	AActor::Spawned();
	if (RenderComponent)
	{
		UpdateRenderComponent();
	}
}

// 0x11242470  vtable +28 (slot 7) = UObject::PostLoad override: AActor::PostLoad (0x10B2EC80), then refresh the render sphere.
void AHuxleyPickupWasteGeneratorBase::PostLoad()
{
	AActor::PostLoad();
	if (RenderComponent)
	{
		UpdateRenderComponent();
	}
}

// 0x11242FB0  vtable +88 (slot 22) = UObject::PostEditChange(UProperty*) override: AActor::PostEditChange (0x10B2EEE0), then the sphere
//   is refreshed with the component detached (FComponentReattachContext, ctor 0x10AA30A0, dtor 0x10A9E010).
void AHuxleyPickupWasteGeneratorBase::PostEditChange(UProperty* PropertyThatChanged)
{
	AActor::PostEditChange(PropertyThatChanged);
	if (RenderComponent)
	{
		FComponentReattachContext ReattachContext(RenderComponent);
		UpdateRenderComponent();
	}
}

// 0x11242FF0  vtable +376 (slot 94) = AActor::PostEditMove(UBOOL bFinished) override: AActor::PostEditMove (0x10B18EC0) then the same refresh.
void AHuxleyPickupWasteGeneratorBase::PostEditMove(UBOOL bFinished)
{
	AActor::PostEditMove(bFinished);
	if (RenderComponent)
	{
		FComponentReattachContext ReattachContext(RenderComponent);
		UpdateRenderComponent();
	}
}
#endif

// 0x11242490  (static helper, __usercall: result = FVector*, esi = FLOAT* Value, stack = Scale)  Used by EditorApplyScale: moves *Value by
//   the length of Delta, outward when any component of Delta is positive and inward otherwise (the test is "X > 0 || Y > 0 || Z > 0",
//   not the sign of the sum), and never lets it go below zero. The exe stores the unclamped value first and then the clamped one.
static void HxAdjustRadiusByDelta(const FVector& Delta, FLOAT* Value, FLOAT Scale)
{
	FLOAT Signed;
	if (Delta.X > 0.0f || Delta.Y > 0.0f || Delta.Z > 0.0f)
	{
		Signed = Scale;
	}
	else
	{
		Signed = -0.0f - Scale;
	}
	const FLOAT Length = appSqrt(Delta.Y * Delta.Y + Delta.X * Delta.X + Delta.Z * Delta.Z);
	const FLOAT NewValue = Length * Signed + *Value;
	*Value = NewValue;
	if (NewValue > 0.0f)
	{
		*Value = NewValue;
	}
	else
	{
		*Value = 0.0f;
	}
}

#if RECOMP_PENDING_DECLS
// 0x11242540  vtable +360 (slot 90) = AActor::EditorApplyScale override, retn 0x18 (six stack args, only DeltaScale is used): the scale
//   delta (times 500) grows or shrinks PartsGenRadius (+0x1CC), then PostEditChange(NULL) is invoked through the vtable (+88, slot 22).
void AHuxleyPickupWasteGeneratorBase::EditorApplyScale(const FVector& DeltaScale, const FMatrix& ScaleMatrix, const FVector* PivotLocation, UBOOL bAltDown, UBOOL bShiftDown, UBOOL bCtrlDown)
{
	FVector Scaled;
	Scaled.X = DeltaScale.X * 500.0f;
	Scaled.Y = DeltaScale.Y * 500.0f;
	Scaled.Z = 500.0f * DeltaScale.Z;
	HxAdjustRadiusByDelta(Scaled, &PartsGenRadius, 1.0f);
	PostEditChange(NULL);		// vtable +88
}

// 0x11242CD0  vtable +352 (slot 88) = UPrimitiveComponent::UpdateBounds override. Identical to UDrawSphereComponent::UpdateBounds: a sphere
//   of SphereRadius at the origin, transformed by LocalToWorld (+0x70) into Bounds (+0xCC, 28 bytes; TransformBy is 0x10B03150).
void UDrawHuxleyWasteGenRadiusComponent::UpdateBounds()
{
	Bounds = FBoxSphereBounds(FVector(0, 0, 0), FVector(SphereRadius), SphereRadius).TransformBy(LocalToWorld);
}

// 0x112425A0  vtable +456 (slot 114) = UPrimitiveComponent::CreateSceneProxy override. Only while the owner is selected (0x10BC1240 =
//   UActorComponent::IsOwnerSelected: Owner (+0x54) and Owner's vtable +204); then a 176-byte proxy (operator new(176, 8)).
FPrimitiveSceneProxy* UDrawHuxleyWasteGenRadiusComponent::CreateSceneProxy()
{
	if (!IsOwnerSelected())
	{
		return NULL;
	}
	return new FDrawHuxleyWasteGenRadiusSceneProxy(this);
}
#endif

// ---- FDrawHuxleyWasteGenRadiusSceneProxy ----

// 0x11241600  constructor: base FPrimitiveSceneProxy (0x10C766E0), the vtable, then copies of the sphere component's colour, material,
//   radius, sides and the two draw bits (+0x1C8, +0x1CC, +0x1D0, +0x1D4, bits 0/1 of +0x1D8).
FDrawHuxleyWasteGenRadiusSceneProxy::FDrawHuxleyWasteGenRadiusSceneProxy(const UDrawSphereComponent* InComponent)
	: FPrimitiveSceneProxy(InComponent)
	, SphereColor(InComponent->SphereColor)
	, SphereMaterial(InComponent->SphereMaterial)
	, SphereRadius(InComponent->SphereRadius)
	, SphereSides(InComponent->SphereSides)
{
	bDrawWireSphere = InComponent->bDrawWireSphere;
	bDrawLitSphere = InComponent->bDrawLitSphere;
}

// 0x11242640  slot 3 = DrawDynamicElements (retn 0x10: PDI, View, DPG, Flags; View/DPG/Flags are unused). With the wire bit set, three
//   circles of the sphere radius around the proxy's origin: in the (X,Y), (X,Z) and (Y,Z) planes of LocalToWorld (+0x20 rows 0..2, origin row
//   +0x50). The depth priority is the constant 1 (SDPG_Foreground); the draw is NOT gated on InDepthPriorityGroup.
void FDrawHuxleyWasteGenRadiusSceneProxy::DrawDynamicElements(FPrimitiveDrawInterface* PDI, const FSceneView* View, UINT InDepthPriorityGroup, DWORD Flags)
{
	if (bDrawWireSphere)
	{
		const FVector Origin = LocalToWorld.GetOrigin();
		const FVector AxisX = LocalToWorld.GetAxis(0);
		const FVector AxisY = LocalToWorld.GetAxis(1);
		const FVector AxisZ = LocalToWorld.GetAxis(2);
		DrawCircle(PDI, Origin, AxisX, AxisY, SphereColor, SphereRadius, SphereSides, 1);		// 0x10C953C0
		DrawCircle(PDI, Origin, AxisX, AxisZ, SphereColor, SphereRadius, SphereSides, 1);
		DrawCircle(PDI, Origin, AxisY, AxisZ, SphereColor, SphereRadius, SphereSides, 1);
	}
}

// 0x11242820  slot 11 = GetViewRelevance (retn 8, hidden return). The result dword is built exactly as the exe does it: low half = 0x100,
//   bit 1 (bDynamicRelevance) = IsShown(View) && the proxy draws something (wire or lit bit) && (View->Family->ShowFlags & 8), and bit 5 (0x20) is always
//   set (the SetDPG(foreground, TRUE) pattern HuxleyEngine_02 describes). IsShown is 0x10C731C0.
FPrimitiveViewRelevance FDrawHuxleyWasteGenRadiusSceneProxy::GetViewRelevance(const FSceneView* View)
{
	const UBOOL bShowFlag = (View->Family->ShowFlags & 8) != 0;		// the exe reads the low dword of the family's ShowFlags (+0x14)
	const UBOOL bDrawsSomething = bShowFlag && (bDrawWireSphere || bDrawLitSphere);
	FPrimitiveViewRelevance Result;
	DWORD& Bits = *(DWORD*)&Result;
	Bits = (Bits & 0xFFFF0100) | 0x100;
	const UBOOL bVisible = IsShown(View) && bDrawsSomething;		// 0x10C731C0
	Bits = ((Bits & 0xFFFFFFFD) | (((bVisible ? 1 : 0) | 0x10) << 1));
	return Result;
}

// 0x11241680  slot 17 = GetMemoryStatType: the constant 1018 (an EMemoryStats value; the exe's STAT id is not named here).
EMemoryStats FDrawHuxleyWasteGenRadiusSceneProxy::GetMemoryStatType() const
{
	return (EMemoryStats)1018;
}

// 0x11243030  slot 18 = GetMemoryFootprint: the fixed size of the proxy (176) plus 4 bytes per slot of the Owners array (Max at +0x88).
DWORD FDrawHuxleyWasteGenRadiusSceneProxy::GetMemoryFootprint() const
{
	return sizeof(*this) + GetAllocatedSize();		// 64BIT: the exe's sizeof is the 32-bit constant 176
}

/*-----------------------------------------------------------------------------
	AHuxleyPickupCargoActorNative   (huxleypickupgame.cpp)
-----------------------------------------------------------------------------*/

// 0x11242B40  vtable +324 (slot 81) = NativePostRenderFor (retn 0x20, header declares it). Posts the script event PostRenderFor (generated
//   wrapper 0x10B11220) when the cargo is in front of the camera, the viewer is a local player who can see it (or the actor ignores
//   visibility) and the controller's LODDistanceFactor-scaled squared distance is within MaxBeaconDistance squared. Unlike the radar
//   base there is no minimum distance.
void AHuxleyPickupCargoActorNative::NativePostRenderFor(APlayerController* PC, UCanvas* Canvas, FVector CameraPosition, FVector CameraDir)
{
	FVector ToActor;
	ToActor.X = Location.X - CameraPosition.X;
	ToActor.Y = Location.Y - CameraPosition.Y;
	ToActor.Z = Location.Z - CameraPosition.Z;
	const FLOAT Facing = CameraDir.Y * ToActor.Y + ToActor.X * CameraDir.X + CameraDir.Z * ToActor.Z;
	if (Facing > 0.0f && PC)
	{
		ULocalPlayer* LP = Cast<ULocalPlayer>(PC->Player);		// 0x10B14FF0
		if (LP && (bPostRenderIfNotVisible || LP->GetActorVisibility(this)))		// 0x10B36CE0
		{
			FVector FromActor;
			FromActor.X = CameraPosition.X - Location.X;
			FromActor.Y = CameraPosition.Y - Location.Y;
			FromActor.Z = CameraPosition.Z - Location.Z;
			const FLOAT DistSq = FromActor.Y * FromActor.Y + FromActor.X * FromActor.X + FromActor.Z * FromActor.Z;
			const FLOAT LODScale = PC->LODDistanceFactor;
			if (DistSq * (LODScale * LODScale) <= MaxBeaconDistance * MaxBeaconDistance)
			{
				eventPostRenderFor(PC, Canvas, CameraPosition, CameraDir);		// 0x10B11220
			}
		}
	}
}

#if RECOMP_PENDING_DECLS
// 0x11242E00  vtable +88 (slot 22) = UObject::PostEditChange(UProperty*) override. After AActor::PostEditChange (0x10B2EEE0), when the changed
//   property is named TeamIndex (case-insensitive; PropertyThatChanged is NOT null-checked), the mesh component gets a fresh
//   MaterialInstanceConstant (StaticConstructObject 0x10BB99F0, Outer = the mesh component) parented to its material 1 (GetMaterial,
//   vtable +512), installed as material 1 (0x10C727E0) and fed EmissiveTexture = CargoBeaconTex[TeamIndex == 1] and EmissiveColor =
//   CargoLinearColor[TeamIndex == 1]. The exe tests TeamIndex == 1 only (any other value uses element 0). The three MIC calls are
//   vtable +384 / +400 / +388 in the exe (SetParent / SetTextureParameterValue / SetVectorParameterValue by the reference order; 3240
//   slot numbers not re-verified).
void AHuxleyPickupCargoActorNative::PostEditChange(UProperty* PropertyThatChanged)
{
	AActor::PostEditChange(PropertyThatChanged);
	if (appStricmp(*PropertyThatChanged->GetName(), TEXT("TeamIndex")) == 0)
	{
		UMaterialInstanceConstant* MIC = ConstructObject<UMaterialInstanceConstant>(UMaterialInstanceConstant::StaticClass(), SkeletalMeshComponent);		// 0x10BB99F0
		if (MIC)
		{
			MIC->SetParent(SkeletalMeshComponent->GetMaterial(1));
			SkeletalMeshComponent->SetMaterial(1, MIC);		// 0x10C727E0
			const INT TeamSlot = (TeamIndex == 1) ? 1 : 0;
			MIC->SetTextureParameterValue(FName(TEXT("EmissiveTexture")), CargoBeaconTex[TeamSlot]);
			MIC->SetVectorParameterValue(FName(TEXT("EmissiveColor")), CargoLinearColor[TeamSlot]);
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyWasteProjectileBase / AHuxleyProjectile / AHuxleyInquisitorProjectile   (huxleyprojectile / huxleyweapon.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x112428D0  vtable +516 (slot 129) = AActor::physicsRotation(FLOAT deltaTime) override (slot names from HuxleyMMOCharacter_01's list). The
//   rotation advances by RotationRate * deltaTime per axis (each product truncated to INT); the move is made through GWorld->MoveActor
//   (0x10B79B80) with a zero delta only when a new component differs from the old one. QUIRK: the old values are compared masked to 16
//   bits ((WORD)Rotation.X) while the new ones are not, so a rotation outside 0..65535 re-issues the move every tick.
void AHuxleyWasteProjectileBase::physicsRotation(FLOAT deltaTime)
{
	const INT RollDelta = (INT)(FLOAT)((DOUBLE)RotationRate.Roll * deltaTime);
	const INT YawDelta = (INT)(FLOAT)((DOUBLE)RotationRate.Yaw * deltaTime);
	const INT PitchDelta = (INT)(FLOAT)(deltaTime * (DOUBLE)RotationRate.Pitch);
	FRotator NewRotation;
	NewRotation.Pitch = PitchDelta + Rotation.Pitch;
	NewRotation.Yaw = YawDelta + Rotation.Yaw;
	NewRotation.Roll = RollDelta + Rotation.Roll;
	if (NewRotation.Pitch != (WORD)Rotation.Pitch || NewRotation.Yaw != (WORD)Rotation.Yaw || NewRotation.Roll != (WORD)Rotation.Roll)
	{
		FCheckResult Hit(1.0f);
		GWorld->MoveActor(this, FVector(0, 0, 0), NewRotation, 0, Hit);		// 0x10B79B80
	}
}

// 0x11243FA0  vtable +308 (slot 77) = AActor::GetGravityZ override, shared by AHuxleyProjectile and every projectile subclass that does not
//   override it (WasteProjectileBase, MultiProjectile, Proj_Grenade, Proj_SeekingRocket): the stock gravity (0x10BC5DE0) scaled by CustomGravityScaling (+0x290).
FLOAT AHuxleyProjectile::GetGravityZ()
{
	return AActor::GetGravityZ() * CustomGravityScaling;
}

// 0x11243FD0  vtable +444 (slot 111) = AActor::TickSpecial override: APawn::TickSpecial (0x10AF0A60), then the life span counts down by DeltaSeconds.
void AHuxleyInquisitorProjectile::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds);
	InquisitorLifeSpan = InquisitorLifeSpan - DeltaSeconds;		// +0x454
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyExplosionLight   (huxleyweapon.cpp)
-----------------------------------------------------------------------------*/

// 0x11244010  native ResetLight (direct body of execResetLight 0x1114CD50, HuxleyGame_B calls it, not the vtable). Re-enables the light (the
//   inlined ULightComponent::SetEnabled(TRUE): set bEnabled, queue a reattach 0x10BC5320) and restarts its timeline.
void UHuxleyExplosionLight::ResetLight()
{
	if (!bEnabled)
	{
		bEnabled = TRUE;		// bit 0 of +0x11C
		BeginDeferredReattach();		// 0x10BC5320
	}
	TimeShiftIndex = 0;		// +0x20C
	Lifetime = 0.0f;		// +0x208
}

/*-----------------------------------------------------------------------------
	AHuxleyWeaponShield / AHuxleyWeapon_RocketLauncherBase / AHuxleyOthelloRocketLauncherBase   (huxleyweapon.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11244050  vtable +344 (slot 86), retn 4. Same shape as AForcedDirVolume::IgnoreBlockingBy (HuxleyGame_01): TRUE when the other actor's
//   AActor vtable +732 (slot 183, a 3240 virtual the reference headers lack) returns FALSE. The 3240 call is made through the raw vtable.
UBOOL AHuxleyWeaponShield::IgnoreBlockingBy(const AActor* Other) const
{
	// retail slot 183 (+732) = AActor::GetAProjectile() const (base 0x10959C40 returns NULL, only AProjectile overrides it 0x1095D690).
	// Ours has the same virtual at slot 181 (slot 183 is GetTopPlayerController), so a named call.
	return Other->GetAProjectile() == NULL;
}

// 0x112440C0  vtable +444 (slot 111) = AActor::TickSpecial override (Super is an empty stub). While target locking is active
//   (bTargetLockingActive, bit 5 of +0x604) and LockCheckTime has passed since LastTargetLockCheckTime (+0x638), the stamp is renewed and
//   CheckTargetLock() runs (vtable +792).
void AHuxleyWeapon_RocketLauncherBase::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds);
	if (bTargetLockingActive)
	{
		const FLOAT Now = WorldInfo->TimeSeconds;
		if (Now > LockCheckTime + LastTargetLockCheckTime)
		{
			LastTargetLockCheckTime = Now;
			CheckTargetLock();
		}
	}
}

// 0x11244220  vtable +444 (slot 111): the same override for the Othello launcher (bTargetLockingActive is bit 4 of +0x60C, stamp at +0x63C).
void AHuxleyOthelloRocketLauncherBase::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds);
	if (bTargetLockingActive)
	{
		const FLOAT Now = WorldInfo->TimeSeconds;
		if (Now > LockCheckTime + LastTargetLockCheckTime)
		{
			LastTargetLockCheckTime = Now;
			CheckTargetLock();
		}
	}
}
#endif

// The "enemy of the owner" test both launchers' CanLockOnTo share. GRI->vtable +792 (slot 198) is AGameReplicationInfo::OnSameTeam(A, B) in the
// exe (unnamed in the headers, called through the raw vtable). 0x11244120 (rocket launcher) / 0x11244280 (Othello launcher), vtable +800 (slot 200).
static FORCEINLINE UBOOL HxGRI_OnSameTeam(AGameReplicationInfo* GRI, AActor* A, AActor* B)
{
	// retail slot 198 (+792, 0x10BDBB10) = AGameReplicationInfo::OnSameTeam; our GRI vtable ends before 198 (that slot is
	// APlayerReplicationInfo's dtor), so a named call.
	return GRI->OnSameTeam(A, B);
}

// A target is lockable when it is a live (bDeleteMe clear) projectile target (bProjTarget) with a pawn (AActor vtable +720, slot 180 =
// GetAPawn()) that has Health > 0 (+0x2B4) and is not the weapon's own Instigator (+0x9C).
static FORCEINLINE UBOOL HxIsLiveLockCandidate(AActor* Weapon, AActor* TA)
{
	return TA && TA->bProjTarget && !TA->bDeleteMe && TA->GetAPawn() && TA != Weapon->Instigator && TA->GetAPawn()->Health > 0;
}

// 0x11244120  vtable +800 (slot 200) = CanLockOnTo(AActor* TA) of AHuxleyWeapon_RocketLauncherBase (header declares it).
//   TeamMateLock (bit 1) lets any live candidate through. OnlyTeamMateLock (bit 2) accepts only a teammate (GRI->OnSameTeam). Otherwise a
//   candidate is accepted unless it is a teammate in a team game (WorldInfo->Game (+0x358) bTeamGame, bit 2 of +0x1C4).
UBOOL AHuxleyWeapon_RocketLauncherBase::CanLockOnTo(AActor* TA)
{
	if (HxIsLiveLockCandidate(this, TA))
	{
		if (bTeamMateLock)
		{
			return TRUE;
		}
		if (bOnlyTeamMateLock)
		{
			AGameReplicationInfo* GRI = WorldInfo->GRI;		// +0x32C
			if (GRI && HxGRI_OnSameTeam(GRI, Instigator, TA))
			{
				return TRUE;
			}
		}
		else
		{
			AGameInfo* Game = WorldInfo->Game;		// +0x358
			if (!Game || !Game->bTeamGame || !WorldInfo->GRI || !HxGRI_OnSameTeam(WorldInfo->GRI, Instigator, TA))
			{
				return TRUE;
			}
		}
	}
	return FALSE;
}

// 0x11244280  vtable +800 (slot 200) = CanLockOnTo(AActor* TA) of AHuxleyOthelloRocketLauncherBase. No bTeamMateLock / bOnlyTeamMateLock handling: a live
//   candidate is accepted unless it is a teammate in a team game. (The exe tests the Game / bTeamGame pair twice; the second test is redundant.)
UBOOL AHuxleyOthelloRocketLauncherBase::CanLockOnTo(AActor* TA)
{
	if (HxIsLiveLockCandidate(this, TA))
	{
		AGameInfo* Game = WorldInfo->Game;
		if (!Game || !Game->bTeamGame || !Game || !Game->bTeamGame || !WorldInfo->GRI || !HxGRI_OnSameTeam(WorldInfo->GRI, Instigator, TA))
		{
			return TRUE;
		}
	}
	return FALSE;
}

// Layout checks against the retail exe (IDA HuxleyMMOGame_2010-06-21).
// FPrimitiveSceneProxy is the retail 3240 layout (ViewSpaceTranslation at +0x70, 144 bytes; engine Port3240_CheckLayout), so every
// proxy member below sits at the exe's own offset.
template<int Ours, int Exe> struct HxGap19LayoutIs { static_assert(Ours == Exe, "layout differs from the exe"); };
template struct HxGap19LayoutIs<sizeof(FDrawHuxleyWasteGenRadiusSceneProxy), 176>;  // exe (operator new(176) 0x112425A0)
template struct HxGap19LayoutIs<STRUCT_OFFSET(FDrawHuxleyWasteGenRadiusSceneProxy, SphereColor), 0x90>;  // ctor 0x11241600
template struct HxGap19LayoutIs<STRUCT_OFFSET(FDrawHuxleyWasteGenRadiusSceneProxy, SphereRadius), 0x98>;
template struct HxGap19LayoutIs<STRUCT_OFFSET(FDrawHuxleyWasteGenRadiusSceneProxy, SphereSides), 0x9C>;
