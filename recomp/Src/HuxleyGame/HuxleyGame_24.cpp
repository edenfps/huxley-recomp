// HuxleyGame slice 24 (idx 1656-1712, 0x11186910-0x11189290, huxleygame.c lines 50434-52456).
// Almost entirely compiler-generated (class destructors/constructors, scalar deleting destructors, IMPLEMENT_CLASS pieces,
// TArray<T> Empty/copy instantiations, trivial-return-this). All of those are listed in NOTES only.
// Real source here: AHuxleyMMOCharacter::execMergeParts and the statically linked engine animation compression routine
// (AnimationCompressionAlgorithm.cpp BitwiseCompress, 3240 variant) that Huxley's .cpp pulled in at 0x111881C0.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "AnimationCompression.h" // FQuat*NoW packers (engine, reference tree)

// ---------------------------------------------------------------------------------------------------------------------
// Generated, one line each (see NOTES for the full table):
//   0x111869C0 UHuxleyQuestBindObjective dtor body, 0x11186A70 its scalar deleting dtor (vtable +8)
//   0x11186BE0 UHuxleyTableDepot / 0x11186C00 UHuxleyWordFilter / 0x11186C40 UHuxleyLevelCheckCommandlet /
//   0x11186D20 UHuxleyReplaceActorCommandlet / 0x11186E00 UHuxleyPkgInfoCommandlet: InternalConstructor (new T inline ctor)
//   0x11186CF0/0x11186DD0/0x11186EB0 scalar deleting dtors of the three commandlets (vtable +8)
//   0x11186EE0..0x11186F00, 0x11187030..0x11187090 trivial-return-this (empty struct ctors)
//   0x11186F10 / 0x11186FA0 TArray<T>::~TArray (Empty via 0x111820F0 / 0x11182240, then appFree)
//   0x111870F0.. IMPLEMENT_CLASS pieces (GetPrivateStaticClass, InitializePrivateStaticClass, slot 0 / slot 1)
//   0x11189020 TArray<FRawAnimSequenceTrack>::TArray(const TArray&) (36-byte elements, ctor 0x11180910)
//   0x11189110 AHuxleyHUD dtor body, 0x111891F0 AHuxleyHUD inline ctor (8 x 0x44-byte struct array at +0x4D4, ctor 0x10B17F50, dtor 0x10B17F60),
//   0x11189260 AHuxleyHUD scalar deleting dtor (vtable +8), 0x11189290 UHuxleyInventoryData dtor body
// ---------------------------------------------------------------------------------------------------------------------

// ---------------------------------------------------------------------------------------------------------------------
// AHuxleyMMOCharacter
// ---------------------------------------------------------------------------------------------------------------------

// 0x11186910 AHuxleyMMOCharacter::execMergeParts
// The thunk loses `this` in Hex-Rays; the disassembly passes ecx on. The result struct (FMergedMesh, 92 bytes: 7 TArrays of
// 12 bytes + 8 bytes) is a temp that is copied into *Result and then destructed (the vector-destructor loop).
// ---------------------------------------------------------------------------------------------------------------------
// BitwiseCompress (static, HuxleyGame.cpp lines ~3300-3400 per the check() line numbers)
// ---------------------------------------------------------------------------------------------------------------------

// 0x111881C0 (static function, cdecl; the exe has two parameters: the UAnimSequence and the data pointer of a TArray copy of
// the key-reduced FRawAnimSequenceTrack array (36-byte elements: PosKeys, RotKeys, KeyTimes). Called once, from 0x11189xxx's
// caller at huxleygame.c:54114 after the TArray copy 0x11189020.)
// Differences from the 2007 reference routine, all taken from the binary:
//   * no format validation (the two appMsgf checks are gone) and no "no key-reduced data" warning;
//   * the track count is CompressedTrackOffsets.Num() / 4 (the array already has the right size), and the key data is
//     passed in as the Tracks pointer instead of read from Seq->TranslationData / RotationData;
//   * the alignment pad is `Num % 4` bytes (the reference's commented-out variant), applied at the top of each track
//     iteration as well as at the end; the old translation/rotation data is NOT emptied at the end.
// Exe layout of UAnimSequence: SequenceName +68, RotationCompressionFormat +145, CompressedByteStream +148,
// CompressedTrackOffsets +160 (the reference class has the same member order, so the code uses the members).
static const BYTE GHuxleyPadSentinel = 85; // 0x55

#define HX_UnalignedWriteToStream(Src, Len) \
	{ \
		const INT Ofs = Seq->CompressedByteStream.Add(Len); \
		appMemcpy(Seq->CompressedByteStream.GetTypedData() + Ofs, (Src), (Len)); \
	}

// Integration fix: the caller (0x1118BA3C) copy-constructs the TArray onto the stack and this function destroys it on
// return (0x11188C58 on arg_4), so the track data is a TArray passed BY VALUE; the name matches the call in slice 25.
void HuxleyCompressRawAnimData(UAnimSequence* Seq, TArray<FRawAnimSequenceTrack> TrackData)
{
	FRawAnimSequenceTrack* Tracks = TrackData.GetTypedData();
	const BYTE TargetRotationFormat = Seq->RotationCompressionFormat;
	const INT NumTracks = Seq->CompressedTrackOffsets.Num() / 4;

	Seq->CompressedTrackOffsets.Empty(NumTracks * 4);
	Seq->CompressedTrackOffsets.Add(NumTracks * 4);
	Seq->CompressedByteStream.Empty();

	for (INT TrackIndex = 0; TrackIndex < NumTracks; ++TrackIndex)
	{
		// Pad (Num % 4) bytes with the sentinel before the track.
		const INT PadBefore = Seq->CompressedByteStream.Num() % 4;
		if (PadBefore)
		{
			const INT PadOfs = Seq->CompressedByteStream.Add(PadBefore);
			BYTE* PadData = Seq->CompressedByteStream.GetTypedData() + PadOfs;
			for (INT i = 0; i < PadBefore; ++i)
			{
				PadData[i] = GHuxleyPadSentinel;
			}
		}

		const FRawAnimSequenceTrack& Src = Tracks[TrackIndex];
		const INT OffsetTrans = Seq->CompressedByteStream.Num();
		const INT NumKeysTrans = Src.PosKeys.Num();

		if (NumKeysTrans == 0)
		{
			debugf(NAME_Warning, TEXT("When compressing %s track %i: no translation keys"), *Seq->SequenceName.ToString(), TrackIndex);
		}

		checkMsg((OffsetTrans % 4) == 0, "CompressedByteStream not aligned to four bytes"); // HuxleyGame.cpp:3336
		Seq->CompressedTrackOffsets(TrackIndex * 4) = OffsetTrans;
		Seq->CompressedTrackOffsets(TrackIndex * 4 + 1) = NumKeysTrans;

		for (INT KeyIndex = 0; KeyIndex < NumKeysTrans; ++KeyIndex)
		{
			// A translation track of n keys is packed as n uncompressed float[3].
			HX_UnalignedWriteToStream(&(Src.PosKeys(KeyIndex)), sizeof(FVector));
		}

		const INT OffsetRot = Seq->CompressedByteStream.Num();
		const INT NumKeysRot = Src.RotKeys.Num();

		checkMsg((OffsetRot % 4) == 0, "CompressedByteStream not aligned to four bytes"); // HuxleyGame.cpp:3352
		Seq->CompressedTrackOffsets(TrackIndex * 4 + 2) = OffsetRot;
		Seq->CompressedTrackOffsets(TrackIndex * 4 + 3) = NumKeysRot;

		if (NumKeysRot > 1)
		{
			// Mins/Ranges of the normalized, W-positive rotation X,Y,Z over all keys.
			FLOAT MinX = 1.f, MinY = 1.f, MinZ = 1.f;
			FLOAT MaxX = -1.f, MaxY = -1.f, MaxZ = -1.f;
			for (INT KeyIndex = 0; KeyIndex < NumKeysRot; ++KeyIndex)
			{
				FQuat Quat(Src.RotKeys(KeyIndex));
				if (Quat.W < 0.f)
				{
					Quat.X = -Quat.X;
					Quat.Y = -Quat.Y;
					Quat.Z = -Quat.Z;
					Quat.W = -Quat.W;
				}
				Quat.Normalize();

				MinX = ::Min(MinX, Quat.X);
				MaxX = ::Max(MaxX, Quat.X);
				MinY = ::Min(MinY, Quat.Y);
				MaxY = ::Max(MaxY, Quat.Y);
				MinZ = ::Min(MinZ, Quat.Z);
				MaxZ = ::Max(MaxZ, Quat.Z);
			}
			const FLOAT Mins[3] = { MinX, MinY, MinZ };
			FLOAT Ranges[3] = { MaxX - MinX, MaxY - MinY, MaxZ - MinZ };
			if (Ranges[0] == 0.f) { Ranges[0] = 1.f; }
			if (Ranges[1] == 0.f) { Ranges[1] = 1.f; }
			if (Ranges[2] == 0.f) { Ranges[2] = 1.f; }

			HX_UnalignedWriteToStream(Mins, sizeof(FLOAT) * 3);
			HX_UnalignedWriteToStream(Ranges, sizeof(FLOAT) * 3);

			for (INT KeyIndex = 0; KeyIndex < NumKeysRot; ++KeyIndex)
			{
				const FQuat& Quat = Src.RotKeys(KeyIndex);
				if (TargetRotationFormat == ACF_None)
				{
					HX_UnalignedWriteToStream(&Src.RotKeys(KeyIndex), sizeof(FQuat));
				}
				else if (TargetRotationFormat == ACF_Float96NoW)
				{
					const FQuatFloat96NoW Packed(Quat);
					HX_UnalignedWriteToStream(&Packed, sizeof(FQuatFloat96NoW));
				}
				else if (TargetRotationFormat == ACF_Fixed32NoW)
				{
					const FQuatFixed32NoW Packed(Quat); // 0x11141E80
					HX_UnalignedWriteToStream(&Packed, sizeof(FQuatFixed32NoW));
				}
				else if (TargetRotationFormat == ACF_Fixed48NoW)
				{
					const FQuatFixed48NoW Packed(Quat); // 0x11141D50
					HX_UnalignedWriteToStream(&Packed, sizeof(FQuatFixed48NoW));
				}
				else if (TargetRotationFormat == ACF_IntervalFixed32NoW)
				{
					const FQuatIntervalFixed32NoW Packed(Quat, Mins, Ranges); // 0x11142060
					HX_UnalignedWriteToStream(&Packed, sizeof(FQuatIntervalFixed32NoW));
				}
				else if (TargetRotationFormat == ACF_Float32NoW)
				{
					const FQuatFloat32NoW Packed(Quat); // 0x1115E4B0
					HX_UnalignedWriteToStream(&Packed, sizeof(FQuatFloat32NoW));
				}
			}
		}
		else if (NumKeysRot == 1)
		{
			// A single rotation key is packed as an FQuatFloat96NoW.
			const FQuat& Quat = Src.RotKeys(0);
			const FQuatFloat96NoW Packed(Quat);
			HX_UnalignedWriteToStream(&Packed, sizeof(FQuatFloat96NoW));
		}
		else
		{
			debugf(NAME_Warning, TEXT("When compressing %s track %i: no rotation keys"), *Seq->SequenceName.ToString(), TrackIndex);
		}
	}

	// Final pad (Num % 4 bytes), then trim unused memory.
	const INT PadAfter = Seq->CompressedByteStream.Num() % 4;
	if (PadAfter)
	{
		const INT PadOfs = Seq->CompressedByteStream.Add(PadAfter);
		BYTE* PadData = Seq->CompressedByteStream.GetTypedData() + PadOfs;
		for (INT i = 0; i < PadAfter; ++i)
		{
			PadData[i] = GHuxleyPadSentinel;
		}
	}
	Seq->CompressedByteStream.Shrink();
}
