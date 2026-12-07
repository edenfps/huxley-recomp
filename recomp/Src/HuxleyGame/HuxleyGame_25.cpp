// HuxleyGame slice 25 (idx 1713-1771, 0x111893F0-0x1118C110)
// Real source bodies in this slice: three PostEditChange overrides (UHuxleyInventoryData, UHuxleyCityItemData,
// UHuxleySeqCond_SignalFilter), UHuxleySeqCond_SignalFilter::UpdateObject and UHuxleyMMOCustomAnimSet::UpdateCustomAnimSequence.
// Everything else (dtors, deleting dtors, inline ctors, StaticClass accessors, IMPLEMENT_CLASS pieces, template
// instantiations) is compiler/macro generated and only listed in HuxleyGame_25.NOTES.md.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

// 0x111881C0 (slice 24, not defined here): rebuilds the compressed track data of Seq from the raw tracks. The caller passes a
// by-value TArray (Hex-Rays only shows its data pointer as the 2nd argument; the callee reads RawData(i).PosKeys/RotKeys/KeyTimes).
// Name is a guess (it writes Seq->CompressedByteStream / CompressedTrackOffsets from raw data).
extern void HuxleyCompressRawAnimData(UAnimSequence* Seq, TArray<FRawAnimSequenceTrack> RawData); // 0x111881C0

#if RECOMP_PENDING_DECLS

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyInventoryData
// ---------------------------------------------------------------------------------------------------------------------

// 0x111893F0 (vtable +88 = slot 22; also the inherited slot of UHuxleyWeaponData; the event-wrapper tag is wrong, this is a real body)
void UHuxleyInventoryData::PostEditChange(UProperty* PropertyThatChanged)
{
	if (PropertyThatChanged)
	{
		if (appStricmp(*PropertyThatChanged->GetName(), TEXT("ItemLimitTimeType")) == 0)
		{
			eventUpdateItemLimitTimeTypeCode();
		}
		if (appStricmp(*PropertyThatChanged->GetName(), TEXT("ItemSalesCategory")) == 0)
		{
			eventUpdateItemSalesCategoryCode();
		}
	}
	eventSetDataTableEntryIndex();
	UObject::PostEditChange(PropertyThatChanged); // PORT3240: retail 0x111893F0 calls 0x1099F910 = UObject::PostEditChange directly (Super would fire SetDataTableEntryIndex again)
}

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyCityItemData
// ---------------------------------------------------------------------------------------------------------------------

// 0x111898B0 (vtable +88 = slot 22; event-wrapper tag is wrong, this is a real body)
void UHuxleyCityItemData::PostEditChange(UProperty* PropertyThatChanged)
{
	if (PropertyThatChanged)
	{
		if (appStricmp(*PropertyThatChanged->GetName(), TEXT("CityItemGroup")) == 0)
		{
			eventUpdateCityItemGroupCode();
		}
	}
	Super::PostEditChange(PropertyThatChanged); // tail call to 0x111893F0 (UHuxleyInventoryData::PostEditChange)
}

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleySeqCond_SignalFilter
// ---------------------------------------------------------------------------------------------------------------------

// 0x1118A190 (vtable +88 = slot 22)
void UHuxleySeqCond_SignalFilter::PostEditChange(UProperty* PropertyThatChanged)
{
	Super::PostEditChange(PropertyThatChanged); // 0x10FD9BB0 = USequenceOp::PostEditChange (UpdateDynamicLinks, USequenceObject::PostEditChange)

	if (InputCount <= 0)
	{
		InputCount = 1;
	}

	// keep InputLinks.Num() == InputCount + 1
	if (InputLinks.Num() < InputCount + 1)
	{
		do
		{
			INT Index = InputLinks.Num();
			new(InputLinks) FSeqOpInputLink(EC_EventParm);
			InputLinks(Index).LinkDesc = FString::Printf(TEXT("In %d"), Index);
		}
		while (InputLinks.Num() < InputCount + 1);
	}
	else
	{
		while (InputLinks.Num() > InputCount + 1)
		{
			// retail passes Index = Num() here (0x1118A300: push 1 / push [this+0x94]); that fails the Index+Count<=ArrayNum check
			// in TArray::Remove. Reproduced as shipped; it is only reached when InputCount is lowered in the editor.
			InputLinks.Remove(InputLinks.Num(), 1);
		}
	}

	Signals.Empty();
	Signals.Insert(0, InputCount); // Insert, not AddZeroed: the new bits are left as they were in memory (0x1090A3F0 is the memmove-only Insert)
}

// 0x1118A450 (vtable +316 = slot 79 = USequenceObject::UpdateObject, named from the reference header order; guess)
void UHuxleySeqCond_SignalFilter::UpdateObject()
{
	// the object's InputLinks are driven by InputCount, so they survive the class-default refresh done by USequenceOp::UpdateObject
	TArray<FSeqOpInputLink> OldInputLinks = InputLinks;
	Super::UpdateObject(); // 0x10BAA520 = USequenceOp::UpdateObject
	InputLinks.Empty();
	InputLinks = OldInputLinks;
}

#endif // RECOMP_PENDING_DECLS

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyMMOCustomAnimSet
// ---------------------------------------------------------------------------------------------------------------------

// 0x1118B1F0 (vtable +280 = slot 70; native UpdateCustomAnimSequence( out AnimSet AnimSet ))
// Blends the per-region facial animation sequences (Cheek_/Eye_/Forehead_/Jaw_/Malar_/Mouth_/Nose_ groups built by
// CreateAnimListInfo) into one bone pose and writes it into the last sequence of the AnimSet (the "CUSTOM" sequence added by SetAnimSet).
void UHuxleyMMOCustomAnimSet::UpdateCustomAnimSequence(UAnimSet*& AnimSet)
{
	UAnimSequence* CustomSeq = Cast<UAnimSequence>(AnimSet->Sequences(AnimSet->Sequences.Num() - 1));
	UAnimSequence* BaseSeq = Cast<UAnimSequence>(AnimSet->Sequences(0));

	// one raw track per bone (CompressedTrackOffsets holds 4 INTs per track)
	INT NumTracks = BaseSeq->CompressedTrackOffsets.Num() / 4;

	TArray<FRawAnimSequenceTrack> NewRawData;
	NewRawData.Empty(NumTracks);
	NewRawData.AddZeroed(NumTracks);
	for (INT TrackIndex = 0; TrackIndex < NumTracks; TrackIndex++)
	{
		FRawAnimSequenceTrack& Track = NewRawData(TrackIndex);
		Track.PosKeys.Empty(1);
		Track.PosKeys.AddItem(FVector(0.f, 0.f, 0.f));
		Track.RotKeys.Empty(1);
		Track.RotKeys.AddItem(FQuat(0.f, 0.f, 0.f, 0.f));
		Track.KeyTimes.Empty(1);
		Track.KeyTimes.AddItem(0.f);
	}

	// start from the base pose (frame 0 of the first sequence)
	for (INT TrackIndex = 0; TrackIndex < NumTracks; TrackIndex++)
	{
		FBoneAtom Atom;
		BaseSeq->GetBoneAtom(Atom, TrackIndex, 0.f, FALSE, FALSE);
		NewRawData(TrackIndex).PosKeys(0) = Atom.Translation;
		NewRawData(TrackIndex).RotKeys(0) = Atom.Rotation;
	}

	// per group: spread an even weight over the active sequences (CurrentTime != 0), then renormalise per bone
	for (INT GroupIndex = 0; GroupIndex < AnimInfoList.Num(); GroupIndex++)
	{
		INT NumInfos = AnimInfoList(GroupIndex).AnimInfo.Num();
		INT NumActive = 0;
		for (INT InfoIndex = 0; InfoIndex < NumInfos; InfoIndex++)
		{
			if (AnimInfoList(GroupIndex).AnimInfo(InfoIndex).CurrentTime != 0.f)
			{
				NumActive++;
			}
		}

		for (INT InfoIndex = 0; InfoIndex < NumInfos; InfoIndex++)
		{
			if (AnimInfoList(GroupIndex).AnimInfo(InfoIndex).CurrentTime != 0.f)
			{
				FLOAT EvenWeight = 1.0 / NumActive;
				for (INT KeyIndex = 0; KeyIndex < AnimInfoList(GroupIndex).AnimInfo(InfoIndex).bKeyFrame.Num(); KeyIndex++)
				{
					if (AnimInfoList(GroupIndex).AnimInfo(InfoIndex).bKeyFrame(KeyIndex))
					{
						AnimInfoList(GroupIndex).AnimInfo(InfoIndex).Weight(KeyIndex) = EvenWeight;
					}
				}

				for (INT KeyIndex = 0; KeyIndex < AnimInfoList(GroupIndex).AnimInfo(InfoIndex).bKeyFrame.Num(); KeyIndex++)
				{
					if (AnimInfoList(GroupIndex).AnimInfo(InfoIndex).bKeyFrame(KeyIndex))
					{
						INT NumKeyed = 0;
						FLOAT WeightSum = 0.f;
						for (INT OtherIndex = 0; OtherIndex < AnimInfoList(GroupIndex).AnimInfo.Num(); OtherIndex++)
						{
							FCustomAnimInfo& Other = AnimInfoList(GroupIndex).AnimInfo(OtherIndex);
							if (Other.CurrentTime != 0.f)
							{
								if (Other.bKeyFrame(KeyIndex))
								{
									NumKeyed++;
								}
								WeightSum = Other.Weight(KeyIndex) + WeightSum;
							}
						}

						if (WeightSum < 0.99) // compared as double in the exe
						{
							FLOAT KeyedWeight = 1.0 / NumKeyed;
							for (INT OtherIndex = 0; OtherIndex < AnimInfoList(GroupIndex).AnimInfo.Num(); OtherIndex++)
							{
								FCustomAnimInfo& Other = AnimInfoList(GroupIndex).AnimInfo(OtherIndex);
								if (Other.CurrentTime != 0.f && Other.bKeyFrame(KeyIndex))
								{
									Other.Weight(KeyIndex) = KeyedWeight;
								}
							}
						}
					}
				}
			}
		}
	}

	// blend: Sequences are laid out group after group, InfoIndex of group g is Sequences(SequenceBase + InfoIndex)
	INT SequenceBase = 0;
	for (INT GroupIndex = 0; GroupIndex < AnimInfoList.Num(); GroupIndex++)
	{
		// bones keyed by an active sequence of this group lose the base pose before the weighted poses are added
		for (INT InfoIndex = 0; InfoIndex < AnimInfoList(GroupIndex).AnimInfo.Num(); InfoIndex++)
		{
			if (AnimInfoList(GroupIndex).AnimInfo(InfoIndex).CurrentTime != 0.f)
			{
				for (INT KeyIndex = 0; KeyIndex < AnimInfoList(GroupIndex).AnimInfo(InfoIndex).bKeyFrame.Num(); KeyIndex++)
				{
					if (AnimInfoList(GroupIndex).AnimInfo(InfoIndex).bKeyFrame(KeyIndex))
					{
						NewRawData(KeyIndex).PosKeys(0) = FVector(0.f, 0.f, 0.f);
						NewRawData(KeyIndex).RotKeys(0) = FQuat::Identity;
					}
				}
			}
		}

		for (INT InfoIndex = 0; InfoIndex < AnimInfoList(GroupIndex).AnimInfo.Num(); InfoIndex++)
		{
			if (AnimInfoList(GroupIndex).AnimInfo(InfoIndex).CurrentTime != 0.f)
			{
				FLOAT SampleTime = AnimInfoList(GroupIndex).AnimInfo(InfoIndex).CurrentTime;
				UAnimSequence* Sequence = AnimSet->Sequences(SequenceBase + InfoIndex);
				for (INT TrackIndex = 0; TrackIndex < NumTracks; TrackIndex++)
				{
					FCustomAnimInfo& Info = AnimInfoList(GroupIndex).AnimInfo(InfoIndex);
					if (Info.bKeyFrame(TrackIndex))
					{
						FLOAT Weight = Info.Weight(TrackIndex);
						FBoneAtom Atom;
						Sequence->GetBoneAtom(Atom, TrackIndex, SampleTime, FALSE, FALSE);

						FVector& Pos = NewRawData(TrackIndex).PosKeys(0);
						Pos.X = Pos.X + Atom.Translation.X * Weight;
						Pos.Y = Pos.Y + Atom.Translation.Y * Weight;
						Pos.Z = Pos.Z + Atom.Translation.Z * Weight;

						FQuat& Rot = NewRawData(TrackIndex).RotKeys(0);
						Rot.X = Atom.Rotation.X * Weight + Rot.X;
						Rot.Y = Rot.Y + Atom.Rotation.Y * Weight;
						Rot.Z = Rot.Z + Atom.Rotation.Z * Weight;
						Rot.W = Rot.W + Atom.Rotation.W * Weight;
					}
				}
			}
		}

		SequenceBase += AnimInfoList(GroupIndex).AnimInfo.Num();

		for (INT TrackIndex = 0; TrackIndex < NumTracks; TrackIndex++)
		{
			FQuat Rot = NewRawData(TrackIndex).RotKeys(0);
			Rot.Normalize(); // 0x10A076D0
			NewRawData(TrackIndex).RotKeys(0) = Rot;
		}
	}

	HuxleyCompressRawAnimData(CustomSeq, NewRawData); // 0x111881C0, TArray passed by value
}
