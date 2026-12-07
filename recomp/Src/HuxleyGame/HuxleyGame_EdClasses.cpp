// HuxleyGame_EdClasses.cpp - StaticClass() accessors for the HuxleyEd editor code in the engine tree (UnrealEd/Src/Port3240_Huxley*.cpp).
// The exe's editor code calls these classes' StaticClass() directly (the classes are native in HuxleyGame); the engine library cannot
// see the HuxleyGame class headers, so the editor calls these functions instead of looking the classes up by name.
#include "RecompEngine.h"
#include "HuxleyGameAll.h"

#define HX_ED_STATIC_CLASS(Name, Cls) UClass* Port3240_SC_##Name() { return Cls::StaticClass(); }

HX_ED_STATIC_CLASS(HuxleyDataTable,				UHuxleyDataTable)
HX_ED_STATIC_CLASS(HuxleyMapMusicInfo,			UHuxleyMapMusicInfo)
HX_ED_STATIC_CLASS(HuxleyPickupLight,			AHuxleyPickupLight)
HX_ED_STATIC_CLASS(HuxleyPickupFactory,			AHuxleyPickupFactory)
HX_ED_STATIC_CLASS(HuxleyWeaponAmmoChargerBase,	AHuxleyWeaponAmmoChargerBase)
HX_ED_STATIC_CLASS(HuxleyPowerPickupFactoryBase,	AHuxleyPowerPickupFactoryBase)
HX_ED_STATIC_CLASS(HuxleyAmmoChargerLight,		AHuxleyAmmoChargerLight)
HX_ED_STATIC_CLASS(HuxleyHDamageLight,			AHuxleyHDamageLight)
HX_ED_STATIC_CLASS(InterpTrackCaption,			UInterpTrackCaption)
HX_ED_STATIC_CLASS(InterpTrackStation,			UInterpTrackStation)
HX_ED_STATIC_CLASS(HuxleySeqEvent_AIStartup,		UHuxleySeqEvent_AIStartup)
HX_ED_STATIC_CLASS(HuxleyTableEntryData,			UHuxleyTableEntryData)
HX_ED_STATIC_CLASS(HuxleyBusPath,				AHuxleyBusPath)
HX_ED_STATIC_CLASS(HuxleyQuestSequenceProxy,		UHuxleyQuestSequenceProxy)
HX_ED_STATIC_CLASS(HuxleyCharacter,				AHuxleyCharacter)
HX_ED_STATIC_CLASS(HuxleySeqAct_AIProxy,			UHuxleySeqAct_AIProxy)
HX_ED_STATIC_CLASS(HuxleySeqAIAct_Group,			UHuxleySeqAIAct_Group)
HX_ED_STATIC_CLASS(HuxleySequenceAction,			UHuxleySequenceAction)
HX_ED_STATIC_CLASS(HuxleySequenceAIThink,			UHuxleySequenceAIThink)
HX_ED_STATIC_CLASS(HuxleySequenceAIAction,		UHuxleySequenceAIAction)
HX_ED_STATIC_CLASS(HuxleySeqAct_AILatent,		UHuxleySeqAct_AILatent)
HX_ED_STATIC_CLASS(HuxleySequenceEvent_AIEditor,	UHuxleySequenceEvent_AIEditor)
HX_ED_STATIC_CLASS(HuxleySeqEvent_QuestEvent,		UHuxleySeqEvent_QuestEvent)
