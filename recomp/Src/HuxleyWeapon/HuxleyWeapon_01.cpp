// HuxleyWeapon_01.cpp - huxleyweapon.cpp reconstruction, the whole file (idx 1-75, 0x11245D20 - 0x1124931F, huxleyweapon.c lines 1-2261).
// 9 of the 75 functions are real source (the two CheckTargetLock copies share one template body); the other 66 are generated and
// only listed in HuxleyWeapon_01.NOTES.md: deleting dtors, class default constructors, IMPLEMENT_CLASS pieces (GetPrivateStaticClass,
// InitializePrivateStaticClass, HasParentClassChanged), TArray template instantiations and trivial inline ctors/dtors.
//
// Engine members are named after the reference headers (package 490); every exe offset used (3240 layout) is given in a comment as "+0x.."
// and was checked against recomp\Inc\EngineLayouts3240.txt and the HuxleyGameClasses.h member comments.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyWeapon_01.types.h"

/*-----------------------------------------------------------------------------
	UHuxleySkeletalMeshComponent / FHuxleySkeletalMeshSceneProxy
	(first-person weapon mesh drawn with its own field of view)
-----------------------------------------------------------------------------*/

// exe 0x10EA1360: scene info -> its scene proxy (null-safe). FPrimitiveSceneInfo is private to the engine's Src (not in the public
// headers), so this reads the exe's member at +8 (reference class: vtable +0 from FDeferredCleanupInterface, Proxy at +4).
static FORCEINLINE FPrimitiveSceneProxy* HxSceneInfoGetProxy(void* SceneInfo)
{
	return SceneInfo ? *(FPrimitiveSceneProxy**)((BYTE*)SceneInfo + 8) : NULL;		// 64BIT: pointer offset
}

// 0x11245D20  [UHuxleySkeletalMeshComponent::SetFOV]  direct body of execSetFOV (0x1114CDE0 calls it, not the vtable)
// Stores the new FOV and, when the component is in the scene, tells the render thread's proxy: a 12-byte render command
// (vtable, proxy, FOV) when rendering is threaded, otherwise the proxy member is written immediately. The exe's local command class is
// `UHuxleySkeletalMeshComponent::SetFOV'::`8'::UpdateFOVCommand`; check(IsInGameThread()) is ".\Src\HuxleyWeapon.cpp" line 313.
void UHuxleySkeletalMeshComponent::SetFOV(FLOAT NewFOV)
{
	if (FOV != NewFOV)					// +0x3FC
	{
		FOV = NewFOV;
		if (SceneInfo)					// +0x60
		{
			ENQUEUE_UNIQUE_RENDER_COMMAND_TWOPARAMETER(UpdateFOVCommand,
				FHuxleySkeletalMeshSceneProxy*, SceneProxy, (FHuxleySkeletalMeshSceneProxy*)HxSceneInfoGetProxy(SceneInfo),
				FLOAT, NewProxyFOV, FOV,
				{
					SceneProxy->FOV = NewProxyFOV;		// proxy +0xBC
				});
		}
	}
}

// 0x11248E10  [FHuxleySkeletalMeshSceneProxy::FHuxleySkeletalMeshSceneProxy]  base ctor 0x10E56580 (FSkeletalMeshSceneProxy)
FHuxleySkeletalMeshSceneProxy::FHuxleySkeletalMeshSceneProxy(const USkeletalMeshComponent* Component, FLOAT InFOV)
	: FSkeletalMeshSceneProxy(Component)
	, FOV(InFOV)						// proxy +0xBC
{
}

// 0x11248E40  [FHuxleySkeletalMeshSceneProxy vtable +76, slot 19 = FSkeletalMeshSceneProxy::GetWorldMatrices]  retn 0xC
// FOV 0: the stock result (LocalToWorld and its inverse). Otherwise the primitive is re-projected as if the view used a perspective
// matrix of this FOV: LocalToWorld * (View * Persp * Proj^-1 * View^-1), so the weapon keeps its screen position but not the scene's FOV.
void FHuxleySkeletalMeshSceneProxy::GetWorldMatrices(const FSceneView* View, FMatrix& OutLocalToWorld, FMatrix& OutWorldToLocal)
{
	if (FOV == 0.f)
	{
		OutLocalToWorld = LocalToWorld;							// proxy +0x20
		OutWorldToLocal = LocalToWorld.Inverse();				// 0x10957040
	}
	else
	{
		const FMatrix InvView = View->ViewMatrix.Inverse();					// View +0x40
		const FMatrix InvProj = View->ProjectionMatrix.Inverse();			// View +0x80
		// FOV * pi / 360 is evaluated in double in the exe (x87) and stored as a float. 0x10B36730 = FPerspectiveMatrix(FOV, Width, Height, MinZ).
		// MinZ is the float at View +0x30C (3240 FSceneView; the reference layout has NearClippingDistance at +0x1BC).
		FLOAT HalfFOV = (FLOAT)((DOUBLE)FOV * 3.141592653589793 / 360.0);
		if (Port3240_IsLunarite())
		{
			// LUNARITE: widescreen Hor+ for the first-person weapon's own projection - the half-angle is widened for the view size,
			// atan(tan(half) * (SizeX/SizeY) * 0.75), so 16:9 no longer crops the weapon. The FOV slider does not touch this one.
			// (live patch: tools/patches/widescreen_fov_fix.py WEAPON_CAVE, retail site 0x11248EE0 -> cave 0x12688000)
			HalfFOV = appAtan(appTan(HalfFOV) * ((FLOAT)View->SizeX / (FLOAT)View->SizeY) * 0.75f);
		}
		const FPerspectiveMatrix Persp(HalfFOV, View->SizeX, View->SizeY, View->NearClippingDistance);	// exe: FSceneView +0x30C (our FSceneView now has the retail layout)	// SizeX +0x24, SizeY +0x28
		const FMatrix ViewPersp = View->ViewMatrix * Persp;					// 0x10956CE0 = FMatrix::operator*
		const FMatrix ViewPerspInvProj = ViewPersp * InvProj;
		const FMatrix Reproject = ViewPerspInvProj * InvView;
		OutLocalToWorld = LocalToWorld * Reproject;
		OutWorldToLocal = OutLocalToWorld.Inverse();
	}
}

#if RECOMP_PENDING_DECLS
// 0x11248FB0  [UHuxleySkeletalMeshComponent vtable +456, slot 114 = UPrimitiveComponent::CreateSceneProxy]
// USkeletalMeshComponent's rule (a mesh with a valid predicted LOD, skin shown, a mesh object built) but creating the FOV proxy.
// bHideSkin is a whole INT in the 3240 layout (+0x2B4) and the exe tests the full dword.
FPrimitiveSceneProxy* UHuxleySkeletalMeshComponent::CreateSceneProxy()
{
	FPrimitiveSceneProxy* Result = NULL;
	if (SkeletalMesh																	// +0x1D8
		&& PredictedLODLevel >= 0														// +0x298
		&& PredictedLODLevel < SkeletalMesh->LODModels.Num()							// USkeletalMesh +0xAC
		&& !*(INT*)((BYTE*)this + 0x2B4)												// bHideSkin
		&& *(void**)((BYTE*)this + 0x204))												// MeshObject
	{
		Result = ::new FHuxleySkeletalMeshSceneProxy(this, FOV);						// operator new(192)
	}
	return Result;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyWeaponData
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11245E70  [UHuxleyWeaponData vtable +28, slot 7 = UObject::PostLoad]
// Parent 0x1115D750 (UHuxleyTableEntryData::PostLoad). Archetypes and default objects (this or any outer flagged 0x200/0x400)
// run the script event ValidateTuneupCategories after loading.
void UHuxleyWeaponData::PostLoad()
{
	Super::PostLoad();
	if (IsTemplate())					// default argument RF_ArchetypeObject|RF_ClassDefaultObject = 0x600, walks the Outer chain
	{
		eventValidateTuneupCategories();
	}
}
#endif

// 0x11246BE0  [UHuxleyWeaponData vtable +280, slot 70]  native array<SkeletalMeshSocket> GetWeaponSocketInfo(SkeletalMesh WMesh)
// Exe quirk, reproduced: the result is the mesh's whole Sockets array (USkeletalMesh +0xD0), copied once per socket (the TArray
// assignment sits inside a loop over WMesh->Sockets.Num() with no per-socket work); WMesh is not null-checked.
TArray<USkeletalMeshSocket*> UHuxleyWeaponData::GetWeaponSocketInfo(USkeletalMesh* WMesh)
{
	TArray<USkeletalMeshSocket*> Result;
	for (INT SocketIndex = 0; SocketIndex < WMesh->Sockets.Num(); SocketIndex++)
	{
		Result = WMesh->Sockets;
	}
	return Result;
}

// 0x11246CB0  [UHuxleyWeaponData vtable +284, slot 71]  native array<SkeletalMeshSocket> GetWeaponAttachmentSocketInfo(SkeletalMesh WMesh)
// Byte-for-byte the same body as GetWeaponSocketInfo (the exe does not tell sockets from attachment sockets).
TArray<USkeletalMeshSocket*> UHuxleyWeaponData::GetWeaponAttachmentSocketInfo(USkeletalMesh* WMesh)
{
	TArray<USkeletalMeshSocket*> Result;
	for (INT SocketIndex = 0; SocketIndex < WMesh->Sockets.Num(); SocketIndex++)
	{
		Result = WMesh->Sockets;
	}
	return Result;
}

/*-----------------------------------------------------------------------------
	CheckTargetLock (rocket launcher lock-on)
	The exe has two byte-identical copies, one per class (members sit 8 bytes apart: AHuxleyWeapon_RocketLauncherBase LockRange +0x60C,
	AHuxleyOthelloRocketLauncherBase +0x614), so the body is a template here and both methods instantiate it.
-----------------------------------------------------------------------------*/

// FCheckResult line trace flags 0x220BF (139455): TRACE_Pawns|Movers|Level|Volumes|Others|OnlyProjActor|LevelGeometry|Terrain|ComplexCollision
// (same value HuxleyVehicle_05 documents).
#define HX_RL_TRACE_FLAGS	0x220BF

template<class TWeapon>
static void HxRocketLauncherCheckTargetLock(TWeapon* W)
{
	APawn* Owner = W->Instigator;							// +0x9C
	if (!Owner || !Owner->Controller)						// APawn::Controller +0x1D0
	{
		return;
	}
	if ((AWeapon*)W != Owner->Weapon)						// APawn::Weapon +0x38C
	{
		GLog->Logf(TEXT("checktargetlock on RL when not active weapon!"));		// 0x1096BA00(GLog, text), log type 760 (NAME_Log)
		return;
	}
	if (Owner->bNoWeaponFiring)								// APawn bit 12 (0x1000) of +0x1E8
	{
		W->UpdateLockTarget(NULL);							// vtable +796 (slot 199)
		W->PendingLockedTarget = NULL;
		return;
	}
	if (W->LockedTarget && W->LockedTarget->bDeleteMe)		// AActor bit 3 (0x8) of +0x7C
	{
		W->UpdateLockTarget(NULL);
	}

	AActor* NewTarget = NULL;
	AHuxleyBot* Bot = Cast<AHuxleyBot>(Owner->Controller);	// 0x111AF1A0
	if (Bot)
	{
		// A bot locks onto whatever it is focused on (AController::Focus +0x200) when that actor is lockable, inside the lock cone
		// and in line of sight.
		AActor* Focus = Bot->Focus;
		if (Focus && W->CanLockOnTo(Focus))					// vtable +800 (slot 200)
		{
			FVector ViewLoc;
			FRotator ViewRot;
			Bot->eventGetPlayerViewPoint(ViewLoc, ViewRot);		// 0x10AF0170 (script event)
			const FVector Dir = ViewRot.Vector();				// 0x10A1D7C0 = (FRotationMatrix(rot)).GetAxis(0)
			const FVector ToTarget(Focus->Location.X - ViewLoc.X, Focus->Location.Y - ViewLoc.Y, Focus->Location.Z - ViewLoc.Z);	// Location +0xEC
			const FVector Norm = ToTarget.SafeNormal();			// inlined in the exe (tolerance 1e-8)
			const FLOAT Dot = Dir.Y * Norm.Y + Norm.X * Dir.X + Dir.Z * Norm.Z;
			if (Dot > W->LockAim)								// RocketLauncherBase +0x630 / OthelloRocketLauncherBase +0x638
			{
				FCheckResult Hit(1.0f);							// 0x10AEFFC0
				GWorld->SingleLineCheck(Hit, W, Focus->Location, ViewLoc, HX_RL_TRACE_FLAGS, FVector(0.f, 0.f, 0.f), NULL);	// 0x10B7BA00
				if (Hit.Actor == NULL || Hit.Actor == Focus)	// FCheckResult +4
				{
					NewTarget = Focus;
				}
			}
		}
	}
	else
	{
		// A player locks onto what the crosshair line hits, falling back to the best pawn in the lock cone.
		FVector ViewLoc;
		FRotator ViewRot;
		Owner->Controller->eventGetPlayerViewPoint(ViewLoc, ViewRot);		// 0x10AF0170
		const FVector Dir = ViewRot.Vector();
		const FLOAT Range = W->LockRange;						// RocketLauncherBase +0x60C / OthelloRocketLauncherBase +0x614
		const FVector Scaled(Range * Dir.X, Dir.Y * Range, Range * Dir.Z);
		const FVector End(ViewLoc.X + Scaled.X, ViewLoc.Y + Scaled.Y, ViewLoc.Z + Scaled.Z);
		FCheckResult Hit(1.0f);
		GWorld->SingleLineCheck(Hit, W, End, ViewLoc, HX_RL_TRACE_FLAGS, FVector(0.f, 0.f, 0.f), NULL);
		if (Hit.Actor && W->CanLockOnTo(Hit.Actor))
		{
			NewTarget = Hit.Actor;
		}
		else
		{
			FLOAT BestAim = W->LockAim;
			FLOAT BestDist = 0.f;
			// 0x10BD9550 AController::PickTarget on Instigator->Controller; the class argument is APawn::StaticClass (0x10958680)
			AActor* Picked = Owner->Controller->PickTarget(APawn::StaticClass(), BestAim, BestDist, Dir, ViewLoc, W->LockRange);
			if (Picked && W->CanLockOnTo(Picked))
			{
				NewTarget = Picked;
			}
		}
	}

	if (NewTarget)
	{
		W->LastValidTargetTime = W->WorldInfo->TimeSeconds;			// AWorldInfo::TimeSeconds +0x2D8, re-read at each use as in the exe
		if (NewTarget == W->LockedTarget)
		{
			W->LastLockedOnTime = W->WorldInfo->TimeSeconds;
		}
		else
		{
			// the old lock is dropped when it went stale or is no longer lockable
			if (W->LockedTarget
				&& (W->WorldInfo->TimeSeconds - W->LastLockedOnTime > W->LockTolerance || !W->CanLockOnTo(W->LockedTarget)))
			{
				W->UpdateLockTarget(NULL);
			}
			if (W->PendingLockedTarget == NewTarget)
			{
				// held on the same candidate for LockAcquireTime: lock it
				if (W->WorldInfo->TimeSeconds >= W->PendingLockedTargetTime)
				{
					W->UpdateLockTarget(W->PendingLockedTarget);
					W->LastLockedOnTime = W->WorldInfo->TimeSeconds;
					W->PendingLockedTargetTime = 0.f;
					W->PendingLockedTarget = NULL;
				}
			}
			else
			{
				W->PendingLockedTarget = NewTarget;
				W->PendingLockedTargetTime = W->WorldInfo->TimeSeconds + W->LockAcquireTime;
			}
		}
		return;
	}

	// no candidate this check: let stale locks/pending candidates lapse
	if (W->LockedTarget
		&& (W->WorldInfo->TimeSeconds - W->LastLockedOnTime > W->LockTolerance || !W->CanLockOnTo(W->LockedTarget)))
	{
		W->UpdateLockTarget(NULL);
	}
	if (W->PendingLockedTarget
		&& (W->WorldInfo->TimeSeconds - W->LastValidTargetTime > W->LockTolerance || !W->CanLockOnTo(W->PendingLockedTarget)))
	{
		W->PendingLockedTarget = NULL;
	}
}

// 0x11245ED0  [AHuxleyWeapon_RocketLauncherBase vtable +792, slot 198 = CheckTargetLock]  native void CheckTargetLock()
void AHuxleyWeapon_RocketLauncherBase::CheckTargetLock()
{
	HxRocketLauncherCheckTargetLock(this);
}

// 0x112464A0  [AHuxleyOthelloRocketLauncherBase vtable +792, slot 198 = CheckTargetLock]  native void CheckTargetLock()
void AHuxleyOthelloRocketLauncherBase::CheckTargetLock()
{
	HxRocketLauncherCheckTargetLock(this);
}

// Layout checks against the retail exe (IDA HuxleyMMOGame_2010-06-21).
// FPrimitiveSceneProxy is the retail 3240 layout (ViewSpaceTranslation at +0x70, 144 bytes; engine Port3240_CheckLayout), so every
// proxy member below sits at the exe's own offset.
template<int Ours, int Exe> struct HxWeapon01LayoutIs { static_assert(Ours == Exe, "layout differs from the exe"); };
template struct HxWeapon01LayoutIs<STRUCT_OFFSET(FHuxleySkeletalMeshSceneProxy, FOV), 0xBC>;  // ctor 0x11248E10
template struct HxWeapon01LayoutIs<sizeof(FHuxleySkeletalMeshSceneProxy), 0xC0>;  // 0x11248FB0: operator new(192)
