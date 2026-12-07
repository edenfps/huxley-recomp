// HuxleyGame_11.cpp - huxleygame.cpp reconstruction, slice 11 (functions idx 839-919 of huxleygame.tags.tsv,
// 0x1115C5E0 - 0x1115F110; decomp/huxleygame.c lines 19754-21657). See HuxleyGame_11.NOTES.md.
//
// There is not one exec thunk in this slice. 81 functions: 52 are generated (50 IMPLEMENT_CLASS pieces:
// InitializePrivateStaticClass / HasParentClassChanged / HasUniqueStaticConfigName, one deleting dtor, one vtable-reset
// dtor piece) and are only listed in the NOTES; the other 29 are real source and are written here, grouped by class:
// canvas string sizing, AI pawn rotation, anim-node sequence queue, data table / lazy load object / table entry,
// load tracking, player-pawn sequence variable, caption and station interp tracks, actor factories, the Huxley quaternion
// packer, the P2P net driver shutdown, scene capture start/stop, the buff replace rule and the two AnotherPlayer path
// natives.
//
// Definitions that need a declaration the generated headers do not have yet are inside RECOMP_PENDING_DECLS; the
// declarations are in HuxleyGame_11.decls. Debug-event wrappers (eventFoo) are generated inline code in the retail
// headers; the headers here only carry them as comments, so the ones used are declared in the .decls too.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// Engine / unidentified code called from this slice (not part of huxleygame.cpp). __fastcall(ecx, edx_unused, ...) stands in
// for __thiscall on a free declaration; nothing here is linked.
struct FHuxleyAsyncLazyLoad;	// unidentified async context embedded in FLazyLoadAsyncLoadObject at +4 (see HuxleyGame_01.cpp)
struct FLazyLoadData;			// engine-local FUntypedBulkData subclass, sizeof 0x34 (not in the generated headers)
extern FLazyLoadData* __fastcall HxLazyLoadData_Construct(void* Memory, void* Edx, UObject* Owner);			// 0x11141920
extern void __fastcall HxLazyLoadObject_LoadDataFromArchive(UObject* This, void* Edx, FHuxleyAsyncLazyLoad* Async, DOUBLE TimeLimit);	// 0x11141A50 (HuxleyGame_01: args are Async + one DOUBLE, retn 0xC)
// 0x10999D80 (was HxAsyncLoadIsIdle): TRUE while the incremental-serialization slice has time left; private engine tree (Core Port3240_engine.cpp)
extern UBOOL IncrementalSerializeIsIdle();
extern INT HxEncodeFloat11(FLOAT Value);																	// 0x11142D50 (static copy in HuxleyGame_01.cpp)
extern INT HxEncodeFloat10(FLOAT Value);																	// 0x11142DE0 (static copy in HuxleyGame_01.cpp)
extern UBOOL GPort3240TrackLoad;		// 0x123D28B8: the engine's load-tracking switch (ULinkerLoad::Preload "Blocked Loading", shader manager)
#define GHuxleyLoadTrackingEnabled GPort3240TrackLoad
extern FName HUXLEYGAME_OnObjectLoaded;												// generated script-name constant (AUTOGENERATE_NAME in the retail class header)																	// 0x123D28B8

/*-----------------------------------------------------------------------------
	UHuxleyCanvas
-----------------------------------------------------------------------------*/

// 0x1115C730  [UHuxleyCanvas::HuxStrLen]  vtable +288 (slot 72)  retn 0x14
// Measures a string with WrappedStrLenf at the origin: CurX/CurY are truncated to integers, zeroed for the call and
// restored afterwards (as integers converted back to floats).
void UHuxleyCanvas::HuxStrLen(const FString& String, FLOAT scaleX, FLOAT scaleY, FLOAT& XL, FLOAT& YL)
{
	INT SavedCurX = (INT)CurX;
	INT SavedCurY = (INT)CurY;
	CurX = 0.0f;
	CurY = 0.0f;
	INT OutXL, OutYL;
	WrappedStrLenf(Font, scaleX, scaleY, OutXL, OutYL, TEXT("%s"), *String);
	CurY = (FLOAT)SavedCurY;
	CurX = (FLOAT)SavedCurX;
	XL = (FLOAT)OutXL;
	YL = (FLOAT)OutYL;
}

// 0x1115C7F0  [UHuxleyCanvas::HuxTextSize]  vtable +292 (slot 73)  retn 0x14
// Same measurement through the static UCanvas::ClippedStrLen (0x10CB1F30); nothing is written when there is no Font.
void UHuxleyCanvas::HuxTextSize(const FString& String, FLOAT scaleX, FLOAT scaleY, FLOAT& XL, FLOAT& YL)
{
	if (Font)
	{
		INT OutXL, OutYL;
		UCanvas::ClippedStrLen(Font, scaleX, scaleY, OutXL, OutYL, *String);
		XL = (FLOAT)OutXL;
		YL = (FLOAT)OutYL;
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyAI
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1115CAF0  [AHuxleyAI::UpdatePawnRotation]  vtable +896 (slot 224 = AController::UpdatePawnRotation)
// Engine's UpdatePawnRotation (focal point from Focus, with the nav-point glide correction) plus a Huxley addition: when
// the focus is a Pawn and the pawn is not in physics 10, the focal point's Z is raised by a fraction of the focus pawn's
// BaseEyeHeight that falls off with distance (full at 0, none at 1000 uu), so AI aims at the upper body. After the
// rotateToward the controller's rotation is the pawn's rotation, with the Pitch aimed from the pawn's eye to the focal
// point.
void AHuxleyAI::UpdatePawnRotation()
{
	if (Focus)
	{
		ANavigationPoint* NavFocus = Cast<ANavigationPoint>(Focus);			// 0x10AD0930
		if (NavFocus && CurrentPath && MoveTarget == NavFocus && !Pawn->Velocity.IsZero())
		{
			if (Pawn->IsGlider())												// vtable +868
			{
				FocalPoint = bAdjusting ? AdjustLoc : Focus->Location;
			}
			else
			{
				FocalPoint = Focus->Location - CurrentPath->Start->Location + Pawn->Location;
			}
		}
		else
		{
			FocalPoint = Focus->Location;
		}
	}

	if (Pawn->Physics != 10 /* PHYS_RigidBody in the 3240 EPhysics list (guess) */ && Focus)
	{
		if (Focus->IsA(APawn::StaticClass()))
		{
			APawn* FocusPawn = (APawn*)Focus;
			FLOAT dX = FocusPawn->Location.X - Pawn->Location.X;
			FLOAT dY = FocusPawn->Location.Y - Pawn->Location.Y;
			FLOAT dZ = FocusPawn->Location.Z - Pawn->Location.Z;
			FLOAT DistSq = dY * dY + dX * dX + dZ * dZ;
			FLOAT Dist = appSqrt(DistSq);
			FLOAT Alpha = (FLOAT)(1.0 - Dist / 1000.0);
			FocalPoint.Z = Clamp<FLOAT>(Alpha, 0.0f, 1.0f) * FocusPawn->BaseEyeHeight + FocusPawn->Location.Z;
		}
	}

	Pawn->rotateToward(FocalPoint);												// vtable +872 (slot 218)
	Rotation = Pawn->Rotation;
	FVector EyeLocation(Pawn->Location.X, Pawn->Location.Y, Pawn->BaseEyeHeight + Pawn->Location.Z);
	FVector ToFocus(FocalPoint.X - EyeLocation.X, FocalPoint.Y - EyeLocation.Y, FocalPoint.Z - EyeLocation.Z);
	Rotation.Pitch = ToFocus.Rotation().Pitch;									// only the Pitch is taken
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyAnimNodeSequence (also the vtable of UHuxleyAnimNodeSequenceEx)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1115CE10  [UHuxleyAnimNodeSequence::OnAnimEnd]  vtable +388 (slot 97)  retn 8
// Plays the queued sequences in order: after the base handling, if SeqStack is not empty, set the first queued name as
// the anim, pop it and restart playback; the last one loops only if bLoopLastSequence is set.
void UHuxleyAnimNodeSequence::OnAnimEnd(FLOAT PlayedTime, FLOAT ExcessTime)
{
#if RECOMP_ENGINE_3240
	Super::OnAnimEnd(PlayedTime, ExcessTime);									// 0x10E5C590 (not in the 490 reference headers)
#endif
	if (SeqStack.Num() > 0)
	{
		SetAnim(SeqStack(0));													// vtable +324 (slot 81)
		SeqStack.Remove(0, 1);													// 0x1094F2B0
		UBOOL bLoop = (SeqStack.Num() == 0) ? bLoopLastSequence : 0;
		PlayAnim(bLoop, Rate, 0.0f);											// vtable +276 (slot 69); Rate = dword [+0xC4]
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyDataTable
-----------------------------------------------------------------------------*/

// 0x1115D010  [UHuxleyDataTable::UnloadAllEntries]  vtable +284 (slot 71)
// Drops the loaded entry object of every table row (the rows themselves stay).
void UHuxleyDataTable::UnloadAllEntries()
{
	for (INT i = 0; i < Table.Num(); i++)
	{
		Table(i).Object = NULL;
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyLazyLoadObject / FLazyLoadAsyncLoadObject
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1115D470  [UHuxleyLazyLoadObject::Serialize]  vtable +48 (slot 12 = UObject::Serialize; also UHuxleyTribeItemResource)
// On a persistent archive that is neither a reference collector nor skipping bulk data, the object's payload is framed
// by a 4-byte size. Loading: read the size, remember the offset; in the game (not the editor) with lazy loading allowed
// attach a FLazyLoadData and skip the payload, otherwise read it now. Saving: load the payload first, write a -1
// placeholder, serialize, then go back and patch in the real size.
void UHuxleyLazyLoadObject::Serialize(FArchive& Ar)
{
	if (!Ar.IsPersistent() || Ar.IsObjectReferenceCollector() || Ar.ShouldSkipBulkData())
	{
		UObject::Serialize(Ar);
		return;
	}

	if (Ar.IsLoading())
	{
		Ar.ByteOrderSerialize(&DataSizeOnDisk, sizeof(DataSizeOnDisk));			// 0x48
		DataOffsetInFile = Ar.Tell();											// vtable +48
		if (!GIsEditor && GIsGame && Ar.IsAllowingLazyLoading())
		{
			AttachedAr = &Ar;
			void* Memory = appMalloc(sizeof(FLazyLoadData));										// 0x10901460
			FLazyLoadData* Loader = Memory ? HxLazyLoadData_Construct(Memory, NULL, this) : NULL;	// 0x11141920
			DataLoader = Loader;
			Ar.AttachBulkData(this, (FUntypedBulkData*)Loader);					// vtable +64
			Ar.Seek(Ar.Tell() + DataSizeOnDisk);								// vtable +60 (skip the payload)
		}
		else
		{
			UObject::Serialize(Ar);
			ObjectLoaded();														// vtable +292 (slot 73)
		}
	}
	else if (Ar.IsSaving())
	{
		LoadObject();															// vtable +276
		INT SizePos = Ar.Tell();
		INT Placeholder = -1;
		Ar.ByteOrderSerialize(&Placeholder, sizeof(Placeholder));
		INT DataStart = Ar.Tell();
		UObject::Serialize(Ar);
		INT DataEnd = Ar.Tell();
		INT Size = DataEnd - DataStart;
		Ar.Seek(SizePos);
		Ar.ByteOrderSerialize(&Size, sizeof(Size));
		Ar.Seek(DataEnd);
	}
}
#endif

#if RECOMP_PENDING_DECLS
// 0x1115D630  [UHuxleyLazyLoadObject::LoadObject]  vtable +276 (slot 69)
// Synchronous load: if not loaded yet, re-read the payload from the attached archive (restoring its position), then
// signal ObjectLoaded. The same sequence is the non-async part of the helper at 0x11141A50.
void UHuxleyLazyLoadObject::LoadObject()
{
	if (!bLoaded)
	{
		if (AttachedAr && DataOffsetInFile)
		{
			FArchive* Ar = (FArchive*)AttachedAr;
			INT SavedPos = Ar->Tell();											// vtable +48
			Ar->Precache(DataOffsetInFile, DataSizeOnDisk);						// vtable +72
			UObject::BeginLoad();												// 0x1099BF50
			Ar->Seek(DataOffsetInFile);											// vtable +60
			UObject::Serialize(*Ar);
			UObject::EndLoad();													// 0x109AC8D0
			Ar->Seek(SavedPos);
		}
		ObjectLoaded();															// vtable +292 (slot 73)
	}
}

// 0x1115D6B0  [UHuxleyLazyLoadObject vtable +292, slot 73]  (name is a guess)
// Marks the object loaded and fires the script delegate OnObjectLoaded.
void UHuxleyLazyLoadObject::ObjectLoaded()
{
	bLoaded = TRUE;
	ProcessDelegate(HUXLEYGAME_OnObjectLoaded, &__OnObjectLoaded__Delegate, NULL, NULL);	// vtable +248
}
#endif

// 0x1115D700  [FLazyLoadAsyncLoadObject vtable +4]  retn 8   (engine-local class, not in the generated headers)
// Layout used: +4 = embedded async context, +16 = the UHuxleyLazyLoadObject being loaded. Runs one slice of the load and
// reports whether the async loader is idle. The meaning of the second part is not known (0x10999D80 only tests a global).
UBOOL FLazyLoadAsyncLoadObject_Tick(BYTE* This, DOUBLE TimeLimit)
{
	UObject* Owner = *(UObject**)(This + 16);						// 64BIT: pointer
	FHuxleyAsyncLazyLoad* Context = (FHuxleyAsyncLazyLoad*)(This + 4);
	HxLazyLoadObject_LoadDataFromArchive(Owner, NULL, Context, TimeLimit);
	return IncrementalSerializeIsIdle();
}

#if RECOMP_PENDING_DECLS
// 0x1115D730  [FLazyLoadAsyncLoadObject vtable +8]
// Completion callback: forwards to the owner's vtable slot 73 (UHuxleyLazyLoadObject::ObjectLoaded).
void FLazyLoadAsyncLoadObject_Finish(BYTE* This)
{
	UHuxleyLazyLoadObject* Owner = *(UHuxleyLazyLoadObject**)(This + 16);		// 64BIT: pointer
	Owner->ObjectLoaded();
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyTableEntryData (and every table data class: slot 7 / slot 22 are shared)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1115D750  [UHuxleyTableEntryData vtable +28, slot 7 = UObject::PostLoad]
// Shared by UHuxleyTableEntryData, PersonalBuffData, PersonalBuffSetterData, BattleZoneBandwidthData, BattleZoneData,
// InventoryData, CityItemData and QuestData. Calls the script events PostLoad (only if bNeedPostLoad) and, in the
// editor, EditorPostLoad.
void UHuxleyTableEntryData::PostLoad()
{
	Super::PostLoad();
	if (bNeedPostLoad)
	{
		eventPostLoad();
	}
	if (GIsEditor)
	{
		eventEditorPostLoad();
	}
}

// 0x1115D7C0  [UHuxleyTableEntryData vtable +88, slot 22 = UObject::PostEditChange]  (also UHuxleyQuestData)
// Integration fix: slot 22 is PostEditChange(UProperty*) (slices 01/16/20 show it comparing property names); the one stack
// argument is passed through to the base (0x1099F910).
void UHuxleyTableEntryData::PostEditChange(UProperty* PropertyThatChanged)
{
	eventSetDataTableEntryIndex();
	Super::PostEditChange(PropertyThatChanged);								// 0x1099F910
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyPlayerController
-----------------------------------------------------------------------------*/

// 0x1115D820  [AHuxleyPlayerController::BeginLoadTracking]  vtable +1056 (slot 264)
// First call turns load tracking on and logs it (once). 757 = the log event name id used by the call.
void AHuxleyPlayerController::BeginLoadTracking()
{
	if (!GHuxleyLoadTrackingEnabled)
	{
		GWarn->Logf((EName)757, TEXT("Load Tracking Enabled"));					// output device is the global at 0x1239AB70 (GWarn, guess)
		GHuxleyLoadTrackingEnabled = TRUE;
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqVar_PlayerPawn
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1115D9C0  [UHuxleySeqVar_PlayerPawn vtable +364, slot 91 = USequenceVariable::GetObjectRef]  retn 4
// Variable whose value is the local player's Pawn: keeps the cached ObjValue while it is still a Pawn, otherwise walks the
// controller list for the first PlayerController and takes its Pawn. Index 0 is the only valid index.
UObject** UHuxleySeqVar_PlayerPawn::GetObjectRef(INT Idx)
{
	if (ObjValue == NULL || !ObjValue->IsA(APawn::StaticClass()))
	{
		ObjValue = NULL;
		for (AController* C = GWorld->GetFirstController(); C != NULL && ObjValue == NULL; C = C->NextController)
		{
			if (C->IsA(APlayerController::StaticClass()))
			{
				ObjValue = C->Pawn;
			}
		}
	}
	return (Idx == 0) ? &ObjValue : NULL;
}
#endif

/*-----------------------------------------------------------------------------
	UInterpTrackCaption / UInterpTrackStation
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1115DC00  [UInterpTrackCaption vtable +284, slot 71 = UInterpTrack::GetKeyframeTime]
FLOAT UInterpTrackCaption::GetKeyframeTime(INT KeyIndex)
{
	if (KeyIndex < 0 || KeyIndex >= Texts.Num())
	{
		return 0.0f;
	}
	return Texts(KeyIndex).Time;
}

// 0x1115DC20  [UInterpTrackCaption vtable +280, slot 70 = UInterpTrack::GetTimeRange]
void UInterpTrackCaption::GetTimeRange(FLOAT& StartTime, FLOAT& EndTime)
{
	if (Texts.Num())
	{
		StartTime = Texts(0).Time;
		EndTime = Texts(Texts.Num() - 1).Time + Texts(Texts.Num() - 1).Duration;
	}
	else
	{
		StartTime = 0.0f;
		EndTime = 0.0f;
	}
}

// 0x1115DF00  [UInterpTrackStation vtable +284, slot 71 = UInterpTrack::GetKeyframeTime]
FLOAT UInterpTrackStation::GetKeyframeTime(INT KeyIndex)
{
	if (KeyIndex < 0 || KeyIndex >= Stations.Num())
	{
		return 0.0f;
	}
	return Stations(KeyIndex).Time;
}

// 0x1115DF20  [UInterpTrackStation vtable +280, slot 70 = UInterpTrack::GetTimeRange]
void UInterpTrackStation::GetTimeRange(FLOAT& StartTime, FLOAT& EndTime)
{
	if (Stations.Num())
	{
		StartTime = Stations(0).Time;
		EndTime = Stations(Stations.Num() - 1).Time + Stations(Stations.Num() - 1).Duration;
	}
	else
	{
		StartTime = 0.0f;
		EndTime = 0.0f;
	}
}
#endif

/*-----------------------------------------------------------------------------
	Actor factories (UActorFactory::CreateActor, vtable +276, slot 69)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1115E360  [UHuxleyActorFactory::CreateActor]
// Base spawn, then the script event InitializeActor on the factory for the new actor.
AActor* UHuxleyActorFactory::CreateActor(const FVector* const Location, const FRotator* const Rotation, const USeqAct_ActorFactory* const ActorFactoryData)
{
	AActor* NewActor = Super::CreateActor(Location, Rotation, ActorFactoryData);	// 0x10E70100
	if (NewActor)
	{
		eventInitializeActor(NewActor, (USeqAct_ActorFactory*)ActorFactoryData);	// 0x11150840
	}
	return NewActor;
}

// 0x1115E3B0  [UHuxleyActorFactoryCharacter::CreateActor]  (NewActorClass = CharacterClass, dword [+0x58] = [+0x9C])
AActor* UHuxleyActorFactoryCharacter::CreateActor(const FVector* const Location, const FRotator* const Rotation, const USeqAct_ActorFactory* const ActorFactoryData)
{
	NewActorClass = CharacterClass;
	AActor* NewActor = UActorFactory::CreateActor(Location, Rotation, ActorFactoryData);	// 0x10E70100 (direct call, not UHuxleyActorFactory's)
	if (NewActor)
	{
		eventInitializeActor(NewActor, (USeqAct_ActorFactory*)ActorFactoryData);
	}
	return NewActor;
}

// 0x1115EAA0  [UHuxleyActorFactoryEnemyID::CreateActor]
// The pawn class comes from the data table through the script event; no class, no actor.
AActor* UHuxleyActorFactoryEnemyID::CreateActor(const FVector* const Location, const FRotator* const Rotation, const USeqAct_ActorFactory* const ActorFactoryData)
{
	eventGetPawnClassFromDataTable(GWorld->GetWorldInfo());						// 0x10AD0BF0
	NewActorClass = CharacterClass;
	if (NewActorClass)
	{
		AActor* NewActor = UActorFactory::CreateActor(Location, Rotation, ActorFactoryData);
		if (NewActor)
		{
			eventInitializeActor(NewActor, (USeqAct_ActorFactory*)ActorFactoryData);
		}
		return NewActor;
	}
	return NULL;
}

// 0x1115EB40  [UHuxleyActorFactoryEnemyAI::CreateActor]  (identical to the EnemyID one, CharacterClass is at +0xB0 here)
AActor* UHuxleyActorFactoryEnemyAI::CreateActor(const FVector* const Location, const FRotator* const Rotation, const USeqAct_ActorFactory* const ActorFactoryData)
{
	eventGetPawnClassFromDataTable(GWorld->GetWorldInfo());
	NewActorClass = CharacterClass;
	if (NewActorClass)
	{
		AActor* NewActor = UActorFactory::CreateActor(Location, Rotation, ActorFactoryData);
		if (NewActor)
		{
			eventInitializeActor(NewActor, (USeqAct_ActorFactory*)ActorFactoryData);
		}
		return NewActor;
	}
	return NULL;
}
#endif

/*-----------------------------------------------------------------------------
	Quaternion packer (engine-side FQuatFloat32NoW style code, kept here because of its address)
-----------------------------------------------------------------------------*/

// 0x1115E4B0  [packed-quaternion Set(const FQuat&)]  retn 4, this = the packed DWORD
// Makes W non-negative (negates all four components if W < 0), normalizes, then packs X (11 bits), Y (11 bits) and Z (10
// bits) with the Huxley float encoders: ((X << 11 | Y) << 10) | Z. W is implied.
struct FHuxQuatPacked32
{
	DWORD Packed;
	void Set(const FQuat& Quat);
};
void FHuxQuatPacked32::Set(const FQuat& Quat)
{
	FQuat Q = Quat;
	if (Q.W < 0.0f)
	{
		Q.X = -Q.X;
		Q.Y = -Q.Y;
		Q.Z = -Q.Z;
		Q.W = -Q.W;
	}
	Q.Normalize();																// 0x10A076D0
	INT PackedX = HxEncodeFloat11(Q.X) << 11;									// 0x11142D50
	INT PackedXY = (HxEncodeFloat11(Q.Y) | PackedX) << 10;
	Packed = HxEncodeFloat10(Q.Z) | PackedXY;									// 0x11142DE0
}

/*-----------------------------------------------------------------------------
	UHuxleyP2PNetDriver
-----------------------------------------------------------------------------*/

// 0x1115E970  [UHuxleyP2PNetDriver vtable +284, slot 71 = UNetDriver::LowLevelDestroy]
// Integration fix: +0x158 is UTcpNetDriver::Socket (slice 23). The P2P driver borrows the socket the client opened for its
// peer link, so on shutdown it only drops the pointer (no Close/DestroySocket like UTcpNetDriver) and logs. 763 = log
// event name id (probably NAME_Init).
void UHuxleyP2PNetDriver::LowLevelDestroy()
{
	if (Socket)
	{
		if (!HasAnyFlags(RF_ClassDefaultObject))
		{
			Socket = NULL;
			GLog->Logf((EName)763, TEXT("%s [P2P] UHuxleyP2PNetDriver shut down"), appTimestamp());	// 0x1097F210
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyPlayerWrapper
-----------------------------------------------------------------------------*/

// 0x1115EA00  [UHuxleyPlayerWrapper::GCanBeReplaced]  retn 0x18 (this is not read; called directly by execGCanBeReplaced 0x111608D0)
// A new buff replaces an old one when: same buff id and the old one is not cumulable and the new level is higher; or, for
// different ids, both are in the same non-zero group but of a different modifier type.
UBOOL UHuxleyPlayerWrapper::GCanBeReplaced(FPersonalBuff InOldBuff, FPersonalBuff InNewBuff)
{
	if (InOldBuff.nID == InNewBuff.nID)
	{
		return InOldBuff.byCanBeCumulated == 0 && InOldBuff.byLevel < InNewBuff.byLevel;
	}
	if (InOldBuff.byGroup == InNewBuff.byGroup && InOldBuff.byGroup != 0)
	{
		return InOldBuff.byModifierType != InNewBuff.byModifierType;
	}
	return FALSE;
}

/*-----------------------------------------------------------------------------
	UHuxleySceneCapture2DComponent
-----------------------------------------------------------------------------*/

// 0x1115ED30  [UHuxleySceneCapture2DComponent::StopCapture]  vtable +344 (slot 86)
// [this+0x124] = USceneCapture2DComponent::CaptureProbe (the probe FScene::AddSceneCapture made, retail 0x10EA6FEB); probe +0x10 = TextureTarget.
void UHuxleySceneCapture2DComponent::StopCapture()
{
	if (CaptureProbe)
	{
		CaptureProbe->SetTextureTarget(NULL);
	}
}

// 0x1115ED50  [UHuxleySceneCapture2DComponent::PlayCapture]  vtable +348 (slot 87)
void UHuxleySceneCapture2DComponent::PlayCapture(UTextureRenderTarget2D* RenderTarget)
{
	if (CaptureProbe)
	{
		CaptureProbe->SetTextureTarget(RenderTarget);
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyMMOAnotherPlayer path natives (called directly by the exec thunks 0x11160AC0 / 0x11160B30)
-----------------------------------------------------------------------------*/

// 0x1115F040  [AHuxleyMMOAnotherPlayer::PathBlocked]
// Blocked if the distance to the target did not shrink by at least 3 (counted, more than 10 counts blocks) or if the
// current target has been pursued for more than 4 seconds.
UBOOL AHuxleyMMOAnotherPlayer::PathBlocked(FLOAT fDistance)
{
	FLOAT fDelta = m_Path.fDistance - fDistance;
	m_Path.fDistance = fDistance;
	// LUNARITE: smooth remote-player walking in cities - the threshold is per frame, so 3.0 only held below ~60 FPS (a walk is ~1.3
	// units per frame at 146 FPS) and other players snapped forward every few steps; 0.05 counts only a pawn that has truly stopped,
	// the 4-second timeout still catches a stuck one. The log text keeps "3.0", as in the live exe. (live patch:
	// tools/patches/path_snap_fix.py, retail site 0x1115F064 fld 0x11CC8890 -> 0x12688240)
	const FLOAT fBlockedDelta = Port3240_IsLunarite() ? 0.05f : 3.0f;
	if (fDelta < fBlockedDelta)
	{
		debugf(TEXT("[PATH] #1 fDelta < 3.0 = %f"), fDelta);
		m_Path.nBlockCount++;
	}
	if (m_Path.nBlockCount <= 10)
	{
		if (WorldInfo->TimeSeconds - m_Path.CTarget.fTime <= 4.0f)
		{
			return FALSE;
		}
		debugf(TEXT("[PATH] #1 Blocked! (Timeout:%f)"), 4.0);
		return TRUE;
	}
	debugf(TEXT("[PATH] #1 Blocked! (BlockCount Over:%d)"), 10);
	return TRUE;
}

// 0x1115F110  [AHuxleyMMOAnotherPlayer::PathSetSpeed]
// Sets the remote pawn's speed to the path's default speed, x1.5 when it is more than 1 s behind the target time or more
// than 200 uu from the received location.
void AHuxleyMMOAnotherPlayer::PathSetSpeed()
{
	check(Pawn);																// .\Src\HuxleyGame.cpp:4393
	check(WorldInfo);															// .\Src\HuxleyGame.cpp:4394
	FLOAT fAccel = 1.0f;
	if (WorldInfo->TimeSeconds - m_Path.CTarget.fTime > 1.0f)
	{
		fAccel = 1.5f;
		debugf(TEXT("[PATH] SetSpeed Accel #1 (fAccel:%f)"), 1.5);
	}
	else
	{
		FLOAT dX = Pawn->Location.X - revLocation.X;
		FLOAT dY = Pawn->Location.Y - revLocation.Y;
		FLOAT dZ = Pawn->Location.Z - revLocation.Z;
		FLOAT DistSq = dY * dY + dX * dX + dZ * dZ;
		if (appSqrt(DistSq) > 200.0f)
		{
			fAccel = 1.5f;
			debugf(TEXT("[PATH] SetSpeed Accel #2 (fAccel:%f)"), 1.5);
		}
	}
	Pawn->GroundSpeed = m_Path.fDefaultSpeed * fAccel;							// dword [pawn+0x260]
}
