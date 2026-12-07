// HuxleyMisc_02.types.h - C++-only types of HuxleyMisc slice 02 (huxleyai_drone.cpp helpers).
// Each type is wrapped in RECOMP_TYPE_<Name> so the integrator can merge it with the other slices.
#pragma once

#ifndef RECOMP_TYPE_FHuxleyAISeqConnection
#define RECOMP_TYPE_FHuxleyAISeqConnection
// One saved "incoming" Kismet connection of the AI sequence instance: output link OutputConnIndex of ConnOp pointed at the
// instance's input link named InputLinkDesc. 20 bytes in the exe (ctor 0x10AE8B10 = (Op, OutputIdx, Name), element stride 20
// in AHuxleyAI_Drone 0x11229160). Field names are guesses; the assert text in the exe names `SeqInputLinks( i ).OutputConnIndex`
// and `ConnOp->OutputLinks` (HuxleyAI_Drone.cpp line 132).
struct FHuxleyAISeqConnection
{
	class USequenceOp*	ConnOp;				// +0x00  the op that had a link into the old instance
	INT					OutputConnIndex;	// +0x04  index into ConnOp->OutputLinks
	FString				InputLinkDesc;		// +0x08  LinkDesc of the instance's input link it was connected to

	FHuxleyAISeqConnection(class USequenceOp* InOp, INT InOutputIdx, const FString& InDesc)	// 0x10AE8B10
		: ConnOp(InOp), OutputConnIndex(InOutputIdx), InputLinkDesc(InDesc)
	{
	}
};
#endif
