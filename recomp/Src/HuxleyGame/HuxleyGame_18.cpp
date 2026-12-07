// HuxleyGame slice 18 (idx 1263-1297, 0x11170F50-0x11172D00 -> huxleygame.c lines 35502-37317).
// Real source in this slice: AHuxleyGame::RegisterActorEvent/LoadSubLevel, UHuxleyMMOCustomAnimSet::SetAnimSet, the shared
// UHuxleyTcpNetDriver/UHuxleyP2PNetDriver Serialize/AddReferencedObjects, UHuxleyPlayerWrapper::UpdateListOf*,
// UHuxleyWordFilter natives, AHuxleyMMOAnotherPlayer::PathAddNode and AForcedDirVolume::TickSpecial. Everything else
// (IMPLEMENT_CLASS pieces, TMap/TArray/TObjectIterator/Cast/LoadObject template instantiations) is generated and only
// listed in HuxleyGame_18.NOTES.md.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyGame_18.types.h"

// ---------------------------------------------------------------------------------------------------------------------
// AHuxleyGame
// ---------------------------------------------------------------------------------------------------------------------

// 0x11170FD0  vtable AHuxleyGame +808 (slot 202)
// native function RegisterActorEvent(Actor A, SequenceEvent Evt). Does not use `this`.
void AHuxleyGame::RegisterActorEvent(AActor* A, USequenceEvent* Evt)
{
	Evt->Originator = A;
	A->GeneratedEvents.AddItem(Evt); // exe: AActor +428 (the 490 reference AActor has it at +420)
}

// 0x11171020  vtable AHuxleyGame +816 (slot 204)
// native function Level LoadSubLevel(name Level, optional bool BlockOnLoad = true). Always returns NULL (the exe's
// only `return` after the controller loop is 0, although the script declaration promises a Level).
ULevel* AHuxleyGame::LoadSubLevel(FName Level, UBOOL BlockOnLoad)
{
	AWorldInfo* WorldInfo = GWorld->GetWorldInfo();

	// find an existing streaming level for this package
	ULevelStreaming* LevelStreaming = NULL;
	for (INT LevelIndex = 0; LevelIndex < WorldInfo->StreamingLevels.Num(); LevelIndex++)
	{
		ULevelStreaming* Candidate = WorldInfo->StreamingLevels(LevelIndex);
		if (Candidate && Candidate->PackageName == Level)
		{
			LevelStreaming = Candidate;
			break;
		}
	}

	// or create one
	if (!LevelStreaming)
	{
		LevelStreaming = ConstructObject<ULevelStreamingKismet>(ULevelStreamingKismet::StaticClass());
		LevelStreaming->PackageName = Level;
		WorldInfo->StreamingLevels.AddItem(LevelStreaming);
	}

	// bShouldBeLoaded = bShouldBeVisible = TRUE (flag bits 3 and 4), bShouldBlockOnLoad (bit 5) = BlockOnLoad
	LevelStreaming->bShouldBeLoaded = TRUE;
	LevelStreaming->bShouldBeVisible = TRUE;
	LevelStreaming->bShouldBlockOnLoad = BlockOnLoad ? TRUE : FALSE;

	// tell every player controller
	// (the exe re-evaluates GWorld->GetWorldInfo() here before reading ControllerList)
	for (AController* C = GWorld->GetWorldInfo()->ControllerList; C; C = C->NextController)
	{
		APlayerController* PC = Cast<APlayerController>(C);
		if (PC)
		{
			debugf(TEXT("ActivateLevel %s %i %i %i"), *LevelStreaming->PackageName.ToString(),
				LevelStreaming->bShouldBeLoaded, LevelStreaming->bShouldBeVisible, LevelStreaming->bShouldBlockOnLoad);

			// stru_123D81E0 = ENGINE_LevelStreamingStatusChanged: the generated event wrapper 0x10AC00A0 {object, bool, bool, bool}
			// (PlayerController.uc: event LevelStreamingStatusChanged -> ClientUpdateLevelStreamingStatus(LevelObject.PackageName, ...))
			PC->eventLevelStreamingStatusChanged(LevelStreaming, LevelStreaming->bShouldBeLoaded, LevelStreaming->bShouldBeVisible, LevelStreaming->bShouldBlockOnLoad);
		}
	}
	return NULL;
}

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyMMOCustomAnimSet
// ---------------------------------------------------------------------------------------------------------------------

// 0x11171410  vtable UHuxleyMMOCustomAnimSet +276 (slot 69); native function SetAnimSet(out AnimSet AnimSet)
// Duplicates the first sequence of the set as "CUSTOM", appends it to the set and remembers the set in AnimSets.
void UHuxleyMMOCustomAnimSet::SetAnimSet(UAnimSet*& AnimSet)
{
	UAnimSequence* Sequence = Cast<UAnimSequence>(UObject::StaticDuplicateObject(
		AnimSet->Sequences(0), AnimSet->Sequences(0), AnimSet, TEXT("CUSTOM")));
	if (Sequence)
	{
		Sequence->SequenceName = Sequence->GetFName();
		AnimSet->Sequences.AddItem(Sequence); // exe: UAnimSet +84 (490 reference: +88)
	}
	AnimSets = Cast<UAnimSet>(AnimSet);
}

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyTcpNetDriver / UHuxleyP2PNetDriver (one shared function body in the exe, identical-code-folded or a common
// helper; both classes get the same two overrides)
// ---------------------------------------------------------------------------------------------------------------------

template<class TDriver>
static void HuxleyNetDriver_AddReferencedObjects(TDriver* Driver, TArray<UObject*>& ObjectArray)
{
	TArray<UObject*> Keys;
	Driver->ObjectStats.GenerateKeyArray(Keys); // sub_11166CE0: TMap<UObject*, 208-byte value>::GenerateKeyArray
	ObjectArray.Reserve(ObjectArray.Num() + Keys.Num());
	for (INT KeyIndex = 0; KeyIndex < Keys.Num(); KeyIndex++)
	{
		if (Keys(KeyIndex))
		{
			ObjectArray.AddItem(Keys(KeyIndex));
		}
	}
}

template<class TDriver>
static void HuxleyNetDriver_Serialize(TDriver* Driver, FArchive& Ar)
{
	Driver->TDriver::Super::Serialize(Ar); // 0x10AFF2B0 = UNetDriver::Serialize through UTcpNetDriver's slot 12
	TArray<UObject*> Keys;
	Driver->ObjectStats.GenerateKeyArray(Keys);
	Ar << Keys;
}

// 0x111714D0  vtable UHuxleyTcpNetDriver +240, UHuxleyP2PNetDriver +240 (slot 60, UObject::AddReferencedObjects)
void UHuxleyTcpNetDriver::AddReferencedObjects(TArray<UObject*>& ObjectArray)
{
	HuxleyNetDriver_AddReferencedObjects(this, ObjectArray);
}
// (UHuxleyP2PNetDriver inherits this from UHuxleyTcpNetDriver: one function in both vtables)

// 0x111715B0  vtable UHuxleyTcpNetDriver +48, UHuxleyP2PNetDriver +48 (slot 12, UObject::Serialize)
void UHuxleyTcpNetDriver::Serialize(FArchive& Ar)
{
	HuxleyNetDriver_Serialize(this, Ar);
}
// (UHuxleyP2PNetDriver inherits this from UHuxleyTcpNetDriver: one function in both vtables)

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyPlayerWrapper
// ---------------------------------------------------------------------------------------------------------------------

// 0x11171630  native function UpdateListOfDurativeItem(int InServerTime)
// (tagged "event-wrapper" by the auto-tagger, but it is the native body; it only calls an event on the subsystem)
void UHuxleyPlayerWrapper::UpdateListOfDurativeItem(INT InServerTime)
{
	debugf(TEXT("%s Begin of UpdateListOfDurativeItem( ServerTime:%d, Num:%d)"), appTimestamp(), InServerTime, m_DurativeItems.Num());

	INT ItemIndex = 0;
	while (m_DurativeItems.Num() > ItemIndex)
	{
		if (m_DurativeItems(ItemIndex).nExpirationDate <= 0 || m_DurativeItems(ItemIndex).nExpirationDate > InServerTime)
		{
			ItemIndex++;
		}
		else
		{
			UHuxleySubsystem* pSubsystem = (UHuxleySubsystem*)UGameEngine::GetOnlineSubsystem();
			check(pSubsystem); // .\Src\HuxleyGame.cpp line 3998

			FExpirationItem Expired;
			Expired.nItemID = m_DurativeItems(ItemIndex).nItemID;
			Expired.nTuneUpOptions = 0;
			Expired.byType = 0; // (the upper three bytes of the stored DWORD are stack garbage in the exe)
			pSubsystem->m_arExpirationItem.AddItem(Expired);

			m_DurativeItems.Remove(ItemIndex, 1);
			pSubsystem->eventOnNotifyExpirationItem();
		}
	}

	debugf(TEXT("%s End of UpdateListOfDurativeItem( Num:%d)"), appTimestamp(), m_DurativeItems.Num());
}

#if RECOMP_PENDING_DECLS
// 0x111717F0  native function UpdateListOfPersonalBuffs(out array<PersonalBuff> OutBuffs, int InServerTime)
// (the generated header declares OutBuffs as TArray<UObject*>&; the exe copies 12-byte FPersonalBuff elements, see .decls)
void UHuxleyPlayerWrapper::UpdateListOfPersonalBuffs(TArray<FPersonalBuff>& OutBuffs, INT InServerTime)
{
	OutBuffs.Empty();
	debugf(TEXT("%s Begin of UpdateListOfPersonalBuffs( ServerTime:%d, Num:%d)"), appTimestamp(), InServerTime, m_PersonalBuffs.Num());

	INT BuffIndex = 0;
	while (m_PersonalBuffs.Num() > BuffIndex)
	{
		if (m_PersonalBuffs(BuffIndex).nExpirationDate <= 0 || m_PersonalBuffs(BuffIndex).nExpirationDate > InServerTime)
		{
			BuffIndex++;
		}
		else
		{
			OutBuffs.AddItem(m_PersonalBuffs(BuffIndex));
			m_PersonalBuffs.Remove(BuffIndex, 1);
		}
	}

	debugf(TEXT("%s End of UpdateListOfPersonalBuffs( Num:%d)"), appTimestamp(), m_PersonalBuffs.Num());
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyWordFilter (all three compare upper-cased strings: sub_10903190 = FString::ToUpper)
// ---------------------------------------------------------------------------------------------------------------------

// 0x11171920  native function bool IsValidName(string strName)
UBOOL UHuxleyWordFilter::IsValidName(const FString& strName)
{
	FString Upper = strName.ToUpper();
	for (INT FilterIndex = 0; FilterIndex < Namefilter.Num(); FilterIndex++)
	{
		if (Upper.InStr(*Namefilter(FilterIndex).ToUpper()) != INDEX_NONE)
		{
			return FALSE;
		}
	}
	return TRUE;
}

// 0x11171AA0  native function string SwearFilter(string strChat)
// Replaces every occurrence of every swear word (case-insensitively) by '*'; after each hit the upper-case copy is
// rebuilt from the masked text and the scan restarts at the first swear word.
FString UHuxleyWordFilter::SwearFilter(const FString& strChat)
{
	FString Upper = strChat.ToUpper();
	FString Result = strChat;
	INT WordIndex = 0;
	while (WordIndex < Swearword.Num())
	{
		INT Found = Upper.InStr(*Swearword(WordIndex).ToUpper());
		if (Found != INDEX_NONE)
		{
			for (INT CharIndex = Found; CharIndex < Found + Swearword(WordIndex).Len(); CharIndex++)
			{
				Result[CharIndex] = TEXT('*');
			}
			Upper = Result.ToUpper();
			WordIndex = 0;
		}
		else
		{
			WordIndex++;
		}
	}
	return Result;
}

// 0x11171CF0  native function name SocialActionCheck(string strChat)
FName UHuxleyWordFilter::SocialActionCheck(const FString& strChat)
{
	FString Upper = strChat.ToUpper();
	for (INT TriggerIndex = 0; TriggerIndex < SocialActionTrigger.Num(); TriggerIndex++)
	{
		if (Upper.InStr(*SocialActionTrigger(TriggerIndex).ToUpper()) != INDEX_NONE)
		{
			return SA_SeqNames(TriggerIndex);
		}
	}
	return FName(NAME_None); // exe: FName(L"", FNAME_Add, TRUE) -> index 0
}

// ---------------------------------------------------------------------------------------------------------------------
// AHuxleyMMOAnotherPlayer
// ---------------------------------------------------------------------------------------------------------------------

// 0x11172390  native function PathAddNode(float fX, float fY, float fZ, int nYaw)
void AHuxleyMMOAnotherPlayer::PathAddNode(FLOAT fX, FLOAT fY, FLOAT fZ, INT nYaw)
{
	if (eventIsInCityZone())
	{
		F_Move_ Node;
		Node.fX = fX;
		Node.fY = fY;
		Node.fZ = fZ;
		Node.fTime = WorldInfo->TimeSeconds; // exe: AWorldInfo +728 (490 reference: +700)
		Node.nYaw = nYaw;
		m_Path.Nodes.AddItem(Node);
	}
}

#if RECOMP_PENDING_DECLS
// ---------------------------------------------------------------------------------------------------------------------
// AForcedDirVolume
// ---------------------------------------------------------------------------------------------------------------------

// 0x11172430  vtable AForcedDirVolume +444 (slot 111, AActor::TickSpecial)
// Drops dead vehicles from TouchingVehicles and pushes the rest back towards the plane at ArrowDirection * ForceDirParam.
void AForcedDirVolume::TickSpecial(FLOAT DeltaSeconds)
{
	Super::TickSpecial(DeltaSeconds); // nullsub_13

	for (INT VehicleIndex = 0; VehicleIndex < TouchingVehicles.Num(); VehicleIndex++)
	{
		AHuxleyVehicle* Vehicle = TouchingVehicles(VehicleIndex);
		if (Vehicle == NULL || Vehicle->bDeleteMe)
		{
			TouchingVehicles.RemoveItem(Vehicle);
			VehicleIndex--;
		}
		else
		{
			FVector PlanePoint = ArrowDirection * ForceDirParam;
			FVector Delta = Vehicle->Location - PlanePoint; // exe: vehicle +260 (490 reference AActor::Location is +236)
			FLOAT Distance = appSqrt(Delta.SizeSquared());
			if (Distance > 0.0001f)
			{
				if ((ArrowDirection | Delta) < 0.f)
				{
					FVector Force = ArrowDirection * Distance;
					// exe: *(Vehicle + 856), a UPrimitiveComponent (APawn::Mesh; the 490 reference has it at +848)
					Vehicle->Mesh->AddForce(Force, FVector(0.f, 0.f, 0.f), NAME_None);
				}
			}
		}
	}
}
#endif
