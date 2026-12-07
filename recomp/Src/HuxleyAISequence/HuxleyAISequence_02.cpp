// HuxleyAISequence_02.cpp -- huxleyaisequence.cpp, slice 02 (idx 31..175, 0x111B4A50..0x111B9CA0)
// 145 functions; 144 are compiler/macro generated (see NOTES). The only hand-written source is
// UHuxleySeqAct_AIFactory's override of USeqAct_ActorFactory slot 98.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

#if RECOMP_PENDING_DECLS

// 0x111B4B40  vtable slot 98 (+392) of UHuxleySeqAct_AIFactory; the same slot of USeqAct_ActorFactory is 0x10B93660
// (engine "CheckToggle"; name is a guess from the 490 reference header, whose CheckToggle is non-virtual and tests
// InputLinks(1..3) -- the 3240 exe version tests only InputLinks(0) = enable and InputLinks(1) = disable).
// EXE QUIRK: no bounds check on InputLinks (raw Data pointer; element stride 40, bHasImpulse bit 0 at +12).
void UHuxleySeqAct_AIFactory::CheckToggle()
{
    FSeqOpInputLink* Links = (FSeqOpInputLink*)InputLinks.GetData(); // this+0x90
    if (Links[0].bHasImpulse)
    {
        bEnabled = TRUE;   // this+0xF8 bit 0
    }
    else if (Links[1].bHasImpulse)
    {
        bEnabled = FALSE;
    }
}

#endif
