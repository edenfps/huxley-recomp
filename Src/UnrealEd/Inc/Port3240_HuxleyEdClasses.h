/*=============================================================================
	Port3240_HuxleyEdClasses.h: StaticClass() of the native HuxleyGame classes the HuxleyEd editor code uses.
	The exe calls <Class>::StaticClass() directly; the engine library cannot see the HuxleyGame headers, so these
	accessors live in the recomp (recomp/Src/HuxleyGame/HuxleyGame_EdClasses.cpp).
=============================================================================*/
#pragma once

extern UClass* Port3240_SC_HuxleyDataTable();
extern UClass* Port3240_SC_HuxleyMapMusicInfo();
extern UClass* Port3240_SC_HuxleyPickupLight();
extern UClass* Port3240_SC_HuxleyPickupFactory();
extern UClass* Port3240_SC_HuxleyWeaponAmmoChargerBase();
extern UClass* Port3240_SC_HuxleyPowerPickupFactoryBase();
extern UClass* Port3240_SC_HuxleyAmmoChargerLight();
extern UClass* Port3240_SC_HuxleyHDamageLight();
extern UClass* Port3240_SC_InterpTrackCaption();
extern UClass* Port3240_SC_InterpTrackStation();
extern UClass* Port3240_SC_HuxleySeqEvent_AIStartup();
extern UClass* Port3240_SC_HuxleyTableEntryData();
extern UClass* Port3240_SC_HuxleyBusPath();
extern UClass* Port3240_SC_HuxleyQuestSequenceProxy();
extern UClass* Port3240_SC_HuxleyCharacter();
extern UClass* Port3240_SC_HuxleySeqAct_AIProxy();
extern UClass* Port3240_SC_HuxleySeqAIAct_Group();
extern UClass* Port3240_SC_HuxleySequenceAction();
extern UClass* Port3240_SC_HuxleySequenceAIThink();
extern UClass* Port3240_SC_HuxleySequenceAIAction();
extern UClass* Port3240_SC_HuxleySeqAct_AILatent();
extern UClass* Port3240_SC_HuxleySequenceEvent_AIEditor();
extern UClass* Port3240_SC_HuxleySeqEvent_QuestEvent();
