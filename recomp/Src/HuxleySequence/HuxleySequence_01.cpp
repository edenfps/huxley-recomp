// HuxleySequence_01.cpp -- huxleysequence.cpp, slice 01 (idx 1..32, 0x11252920..0x11254E00)
// Kismet variables, actions and events of HuxleyGame: Rotator / MMOPlayer variables, CauseDamage(+Radial),
// ConvertVariable, StartAnimation, QuestEvent, QuestNPCUsed, NPCUsed, ForceLoadNPC, GetProperty and the property-path helpers.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleySequence_01.types.h"

// 0x10CB8820 = DrawString (UnCanvas.h). The 3240 version has two more trailing arguments (HorizSpacingAdjust = 0, ViewportHeight = NULL,
// both unused here); the 490 engine's ::DrawString takes the first eight.

/*-----------------------------------------------------------------------------
	File-level helpers (not members)
-----------------------------------------------------------------------------*/

// 0x112547C0 (see HuxleySequence_01.types.h)
INT HxSeq_GetValidObjectVars(USequenceOp* Op, const TCHAR* Desc, TArray<UObject*>& Out)
{
	if (Op == NULL)
	{
		return Out.Num();
	}

	TArray<UObject**> ObjVars;
	Op->GetObjectVars(ObjVars, Desc);		// 0x10B9EA80
	for (INT Idx = 0; Idx < ObjVars.Num(); Idx++)
	{
		UObject* Obj = *ObjVars(Idx);
		if (Obj != NULL && !Obj->IsPendingKill())	// vtable +68
		{
			Out.AddUniqueItem(Obj);			// 0x109840D0
		}
	}
	return Out.Num();
}

// 0x11254890 (see HuxleySequence_01.types.h)
// EXE QUIRKS: with an array index the error message and OutProp use the array's Inner property (OutProp is already
// replaced when the bounds check fails); a "(Index)" on a non-array property is parsed but ignored; for an object
// property whose value is NULL the path stops there and returns the address of the (NULL) object pointer.
BYTE* HxSeq_FindPropertyAddress(BYTE* Base, UStruct* Struct, const TCHAR* Path, UProperty*& OutProp)
{
	FString Src(Path);
	FString Str = Src;

	// "Name.Rest": keep only the head of the path in Str
	INT DotPos = Src.InStr(TEXT("."));
	if (DotPos != INDEX_NONE)
	{
		Str = Src.Left(DotPos);
	}

	// "Name(Index)"
	INT ParenPos = Str.InStr(TEXT("("));
	INT ArrayIndex = INDEX_NONE;
	if (ParenPos != INDEX_NONE)
	{
		INT ParenEndPos = Str.InStr(TEXT(")"));
		check(ParenEndPos != INDEX_NONE);			// HuxleySequence.cpp line 455
		ArrayIndex = appAtoi(*Str.Mid(ParenPos + 1, ParenEndPos - ParenPos - 1));
		Str = Str.Left(ParenPos);
	}

	OutProp = FindField<UProperty>(Struct, *Str);
	if (OutProp == NULL)
	{
		GLog->Logf(TEXT("Cannot find Property %s in class %s"), *Str, *Struct->GetName());
		return NULL;
	}

	BYTE* Addr = Base + OutProp->Offset;

	if (OutProp->IsA(UArrayProperty::StaticClass()) && ArrayIndex != INDEX_NONE)
	{
		OutProp = ((UArrayProperty*)OutProp)->Inner;			// UArrayProperty +144
		FArray* Array = (FArray*)Addr;
		if (ArrayIndex >= Array->Num())
		{
			GLog->Logf(TEXT("Cannot find item %d in array %s"), ArrayIndex, *OutProp->GetName());
			return NULL;
		}
		Addr = (BYTE*)Array->GetData() + ArrayIndex * OutProp->ElementSize;
	}

	if (DotPos != INDEX_NONE)
	{
		if (OutProp->IsA(UObjectProperty::StaticClass()))
		{
			UObject* SubObject = *(UObject**)Addr;
			if (SubObject != NULL)
			{
				return HxSeq_FindPropertyAddress((BYTE*)SubObject, SubObject->GetClass(), *Src.Mid(DotPos + 1), OutProp);
			}
		}
		else
		{
			if (!OutProp->IsA(UStructProperty::StaticClass()))
			{
				return NULL;
			}
			Addr = HxSeq_FindPropertyAddress(Addr, ((UStructProperty*)OutProp)->Struct, *Src.Mid(DotPos + 1), OutProp);
		}
	}
	return Addr;
}

// 0x11254DE0
BYTE* HxSeq_FindPropertyAddress(UObject* Obj, const TCHAR* Path, UProperty*& OutProp)
{
	return HxSeq_FindPropertyAddress((BYTE*)Obj, Obj->GetClass(), Path, OutProp);
}

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleySeqVar_Rotator
-----------------------------------------------------------------------------*/

// 0x11252920  vtable +380 (slot 95) = USequenceVariable::PopulateValue (op member -> variable), name from the reference order.
// The linked property must be a 12-byte struct (FRotator); anything else is ignored. An array of 12-byte elements trips
// check(0) (HuxleySequence.cpp line 1055).
void UHuxleySeqVar_Rotator::PopulateValue(USequenceOp* Op, UProperty* Property, FSeqVarLink& VarLink)
{
	UStructProperty* StructProp = Cast<UStructProperty>(Property);		// 0x109FC410
	if (Op != NULL && Property != NULL)
	{
		if (StructProp != NULL && StructProp->ArrayDim * StructProp->ElementSize == 12)
		{
			RotatorValue = *(FRotator*)((BYTE*)Op + Property->Offset);
		}
		else if (Property->IsA(UArrayProperty::StaticClass()) &&
			((UArrayProperty*)Property)->Inner->ArrayDim * ((UArrayProperty*)Property)->Inner->ElementSize == 12)
		{
			check(0);
		}
	}
}

// 0x11252A20  vtable +376 (slot 94) = USequenceVariable::PublishValue (variable -> op member); same shape, check line 1075.
void UHuxleySeqVar_Rotator::PublishValue(USequenceOp* Op, UProperty* Property, FSeqVarLink& VarLink)
{
	UStructProperty* StructProp = Cast<UStructProperty>(Property);
	if (Op != NULL && Property != NULL)
	{
		if (StructProp != NULL && StructProp->ArrayDim * StructProp->ElementSize == 12)
		{
			*(FRotator*)((BYTE*)Op + Property->Offset) = RotatorValue;
		}
		else if (Property->IsA(UArrayProperty::StaticClass()) &&
			((UArrayProperty*)Property)->Inner->ArrayDim * ((UArrayProperty*)Property)->Inner->ElementSize == 12)
		{
			check(0);
		}
	}
}

// 0x11253CF0  vtable +368 (slot 92) = USequenceVariable::GetValueStr (calls FRotator::ToString = 0x11253C80, "P=%i Y=%i R=%i")
FString UHuxleySeqVar_Rotator::GetValueStr()
{
	return RotatorValue.ToString();
}

/*-----------------------------------------------------------------------------
	UHuxleySeqVar_MMOPlayer
-----------------------------------------------------------------------------*/

// 0x11253290  vtable +372 (slot 93) = USequenceVariable::SupportsProperty (the engine USeqVar_Player returns FALSE).
// Object properties and object arrays, int properties and int arrays. (The decompile inlines each IsA twice; same logic.)
UBOOL UHuxleySeqVar_MMOPlayer::SupportsProperty(UProperty* Property)
{
	if (Property->IsA(UObjectProperty::StaticClass()))
	{
		return TRUE;
	}
	if (Property->IsA(UArrayProperty::StaticClass()) && ((UArrayProperty*)Property)->Inner->IsA(UObjectProperty::StaticClass()))
	{
		return TRUE;
	}
	if (Property->IsA(UIntProperty::StaticClass()))
	{
		return TRUE;
	}
	if (!Property->IsA(UArrayProperty::StaticClass()))
	{
		return FALSE;
	}
	return ((UArrayProperty*)Property)->Inner->IsA(UIntProperty::StaticClass());
}

// 0x11253D60  vtable +368 (slot 92) = USequenceVariable::GetValueStr. this+0xA4 bit 0 = bAllPlayers, this+0xA8 = PlayerIdx.
FString UHuxleySeqVar_MMOPlayer::GetValueStr()
{
	if (bAllPlayers)
	{
		return FString(TEXT("MMO Player"));
	}
	return FString::Printf(TEXT("MMO Player %d"), PlayerIdx);
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_CauseDamage / CauseDamageRadial
-----------------------------------------------------------------------------*/

// 0x11252B20  vtable +348 (slot 87) = USequenceOp::Activated
// Like the engine's USeqAct_CauseDamage, but the hit location is the target's own location, the momentum points along
// the target's facing (Rotation.Vector() * -Momentum) and the DamageCauser is MyAttributeInfo. HitInfo is all zero.
void UHuxleySeqAct_CauseDamage::Activated()
{
	AController* InstigatorController = Cast<AController>(Instigator);		// 0x10B811A0
	FTraceHitInfo HitInfo;
	appMemzero(&HitInfo, sizeof(HitInfo));
	if (InstigatorController == NULL)
	{
		APawn* InstigatorPawn = Cast<APawn>(Instigator);			// 0x10B5B0F0
		if (InstigatorPawn != NULL)
		{
			InstigatorController = InstigatorPawn->Controller;
		}
	}

	TArray<UObject**> ObjVars;
	GetObjectVars(ObjVars, TEXT("Target"));
	for (INT Idx = 0; Idx < ObjVars.Num(); Idx++)
	{
		AActor* TargetActor = Cast<AActor>(*ObjVars(Idx));
		if (TargetActor != NULL && !TargetActor->bDeleteMe)
		{
			FLOAT Scale = -Momentum;
			FVector Dir = TargetActor->Rotation.Vector();			// 0x10A1D7C0
			FVector MomentumVec(Dir.X * Scale, Dir.Y * Scale, Dir.Z * Scale);
			TargetActor->eventTakeDamage((INT)DamageAmount, InstigatorController, TargetActor->Location, MomentumVec,
				DamageType, HitInfo, (AActor*)MyAttributeInfo);		// 0x10B81540 = eventTakeDamage
		}
	}
}

// 0x11252D40  vtable +348 (slot 87) = USequenceOp::Activated (overrides USeqAct_CauseDamageRadial::Activated)
// Differs from the engine version: Momentum is applied along the (Damaged - Target) direction as in the engine, but the
// falloff is applied to the float damage before truncation ((1 - Dist/Radius) * DamageAmount), and DamageCauser is MyAttributeInfo.
// EXE: the damage is truncated after the falloff; the engine truncates twice.
void UHuxleySeqAct_CauseDamageRadial::Activated()
{
	AController* InstigatorController = Cast<AController>(Instigator);
	FTraceHitInfo HitInfo;
	appMemzero(&HitInfo, sizeof(HitInfo));
	if (InstigatorController == NULL)
	{
		APawn* InstigatorPawn = Cast<APawn>(Instigator);
		if (InstigatorPawn != NULL)
		{
			InstigatorController = InstigatorPawn->Controller;
		}
	}

	TArray<UObject**> ObjVars;
	GetObjectVars(ObjVars, TEXT("Target"));
	for (INT Idx = 0; Idx < ObjVars.Num(); Idx++)
	{
		AActor* TargetActor = Cast<AActor>(*ObjVars(Idx));
		if (TargetActor != NULL && !TargetActor->bDeleteMe)
		{
			// GWorld->Hash vtable +36 (slot 9) = ActorOverlapCheck(GMem, Actor, Location, Radius)
			FCheckResult* First = GWorld->Hash->ActorOverlapCheck(GMem, TargetActor, TargetActor->Location, DamageRadius);
			for (FCheckResult* Result = First; Result; Result = Result->GetNext())
			{
				AActor* DamageActor = Result->Actor;
				if (DamageActor != NULL)
				{
					FVector ToDamageActor = DamageActor->Location - TargetActor->Location;
					FLOAT Distance = ToDamageActor.Size();
					if (DamageRadius >= Distance)
					{
						FLOAT Damage = DamageAmount;
						FLOAT InvDist = 1.0f / Distance;
						if (bDamageFalloff)
						{
							Damage = (1.0f - Distance / DamageRadius) * Damage;	// x87 in the exe: double intermediate
						}
						FVector MomentumVec((ToDamageActor.X * InvDist) * Momentum, (ToDamageActor.Y * InvDist) * Momentum,
							(ToDamageActor.Z * InvDist) * Momentum);
						DamageActor->eventTakeDamage((INT)Damage, InstigatorController, TargetActor->Location, MomentumVec,
							DamageType, HitInfo, (AActor*)MyAttributeInfo);
					}
				}
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_ConvertVariable
-----------------------------------------------------------------------------*/

// 0x112535B0  vtable +348 (slot 87) = USequenceOp::Activated
// Variable link 0 is the source, variable link 1 the destination. The source's text (GetValueStr, or "%f" of a UIRange's
// current value) is imported into the destination as an int, a float and a string, whichever references it provides.
// vtable +336/+344/+356 of the destination = GetIntRef / GetFloatRef / GetStringRef (reference order, slots 84/86/89).
// EXE: link array and link variables are read without bounds checks (an unconnected node would fault).
void UHuxleySeqAct_ConvertVariable::Activated()
{
	Super::Activated();		// 0x10BAF150 = USequenceAction::Activated

	FSeqVarLink* Links = (FSeqVarLink*)VariableLinks.GetData();
	if (Links[0].LinkedVariables.Num() >= 1 && Links[1].LinkedVariables.Num() >= 1)
	{
		USequenceVariable* Source = ((USequenceVariable**)Links[0].LinkedVariables.GetData())[0];
		USequenceVariable* Dest = ((USequenceVariable**)Links[1].LinkedVariables.GetData())[0];
		FString Text = Source->GetValueStr();

#if RECOMP_ENGINE_3240
		// 0x11252280 = Cast<USeqVar_UIRange> (3240-only class, size 168, FUIRangeData RangeValue at +0x94)
		USeqVar_UIRange* Range = Cast<USeqVar_UIRange>(Source);
		if (Range != NULL)
		{
			Text = FString::Printf(TEXT("%f"), Range->RangeValue.GetCurrentValue());		// 0x10C32A50
		}
#endif

		INT* IntRef = Dest->GetIntRef();
		if (IntRef != NULL)
		{
			((UProperty*)UIntProperty::StaticClass()->GetDefaultObject())->ImportText(*Text, (BYTE*)IntRef, 0, Dest, NULL);
		}
		FLOAT* FloatRef = Dest->GetFloatRef();
		if (FloatRef != NULL)
		{
			((UProperty*)UFloatProperty::StaticClass()->GetDefaultObject())->ImportText(*Text, (BYTE*)FloatRef, 0, Dest, NULL);
		}
		FString* StringRef = Dest->GetStringRef();
		if (StringRef != NULL)
		{
			((UProperty*)UStrProperty::StaticClass()->GetDefaultObject())->ImportText(*Text, (BYTE*)StringRef, 0, Dest, NULL);
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_StartAnimation
-----------------------------------------------------------------------------*/

// 0x11253750  vtable +344 (slot 86) = USeqAct_Latent::UpdateOp(FLOAT)   (.uc: bLatent, ObservingAnims, LastUpdateTime)
// Non-latent actions finish at once. A latent one: a new impulse on any input while running re-runs Activated (once per
// world time); input 1 ("Stop") finishes through output 1; when no observed animation is still playing it finishes
// through output 0; while running, Covox AI controllers get their focus point put in front of the pawn's head.
// EXE: OutputLinks / InputLinks are indexed without bounds checks; output activation is inlined as
// `if (!bDisabled) bHasImpulse = TRUE` (the engine version also tests bDisabledPIE && GIsEditor).
UBOOL UHuxleySeqAct_StartAnimation::UpdateOp(FLOAT DeltaTime)
{
	if (!bLatent || ObservingAnims.Num() == 0)
	{
		return TRUE;
	}

	if (InputLinks.Num() > 0)
	{
		UBOOL bNewInput = FALSE;
		for (INT LinkIdx = 0; LinkIdx < InputLinks.Num() && !bNewInput; LinkIdx++)
		{
			if (InputLinks(LinkIdx).bHasImpulse)
			{
				KISMET_LOG(TEXT("Latent move %s detected new input"), *GetName());
				bNewInput = TRUE;
			}
		}
		if (bNewInput && GWorld->GetWorldInfo()->TimeSeconds != LastUpdateTime)		// 0x10AD0BF0(GWorld)+728
		{
			Activated();		// vtable +348
		}
	}

	if (InputLinks(1).bHasImpulse)		// Stop
	{
		ObservingAnims.Empty();
		if (!OutputLinks(1).bDisabled)
		{
			OutputLinks(1).bHasImpulse = TRUE;
		}
		return TRUE;
	}

	UBOOL bAnyPlaying = FALSE;
	for (INT AnimIdx = 0; AnimIdx < ObservingAnims.Num(); AnimIdx++)
	{
		if (ObservingAnims(AnimIdx)->bPlaying)		// UAnimNodeSequence +0xC8 bit 0
		{
			bAnyPlaying = TRUE;
		}
	}
	if (!bAnyPlaying)
	{
		ObservingAnims.Empty();
		if (!OutputLinks(0).bDisabled)
		{
			OutputLinks(0).bHasImpulse = TRUE;
		}
		return TRUE;
	}

	TArray<UObject**> Targets;
	GetObjectVars(Targets, TEXT("Target"));
	for (INT TargetIdx = 0; TargetIdx < Targets.Num(); TargetIdx++)
	{
		AHuxleyCharacter* Character = Cast<AHuxleyCharacter>(*Targets(TargetIdx));		// class global 0x123F1324
		if (Character != NULL && Character->Controller != NULL &&
			Character->Controller->IsA(AHuxleyAI_Covox::StaticClass()))			// class global 0x123F12B4
		{
			// APawn +0x358 Mesh, +0x35C CylinderComponent, AController +0x1F4 FocalPoint
			FVector HeadUp = Character->Mesh->GetBoneAxis(FName(TEXT("Head")), AXIS_Z);	// 0x10B5E420, axis byte 4
			HeadUp.Normalize(1.e-8f);							// 0x10A196F0, on the local copy
			FLOAT Offset = (FLOAT)(Character->CylinderComponent->CollisionRadius * 3.0);
			Character->Controller->FocalPoint = Character->Location + HeadUp * Offset;
		}
	}

	return USeqAct_Latent::UpdateOp(DeltaTime);		// 0x10B89150
}

/*-----------------------------------------------------------------------------
	UHuxleySeqEvent_QuestEvent
-----------------------------------------------------------------------------*/

// 0x11253B30  vtable +288 (slot 72) = USequenceObject::DrawSeqObj. Draws the event name in dark blue inside the box.
void UHuxleySeqEvent_QuestEvent::DrawSeqObj(FCanvas* Canvas, UBOOL bSelected, UBOOL bMouseOver, INT MouseOverConnType,
	INT MouseOverConnIndex, FLOAT MouseOverTime)
{
	USequenceEvent::DrawSeqObj(Canvas, bSelected, bMouseOver, MouseOverConnType, MouseOverConnIndex, MouseOverTime);	// 0x10FDE890

	FLinearColor TextColor(FColor(10, 10, 200, 255));		// bytes C8 0A 0A FF; FColor -> FLinearColor 0x10A1E590
	::DrawString(Canvas, (FLOAT)(ObjPosX + 20), (FLOAT)(ObjPosY + 25), *EventName.ToString(), GEngine->SmallFont,
		TextColor, 1.0f, 1.0f);			// 0x10CB8820; GEngine +0x58
}

/*-----------------------------------------------------------------------------
	UHuxleySeqEvent_QuestNPCUsed / UHuxleySeqEvent_NPCUsed
-----------------------------------------------------------------------------*/

// 0x11253FE0  vtable +392 (slot 98) = USequenceEvent::RegisterEvent (the call at the end is the engine one, 0x10BAE260)
// Asks the script (event GetOriginator) for the NPC, registers this event with it, runs the base registration and then
// tells the script (event Registered).
UBOOL UHuxleySeqEvent_QuestNPCUsed::RegisterEvent()
{
	Originator = eventGetOriginator();
	if (Originator != NULL)
	{
		KISMET_LOG(TEXT("Event %s registering with actor %s"), *GetName(), *Originator->GetName());
		Originator->GeneratedEvents.AddUniqueItem(this);		// 0x10B85AD0
	}
	UBOOL bResult = USeqEvent_Used::RegisterEvent();		// 0x10BAE260 (USequenceEvent::RegisterEvent)
	eventRegistered();
	return bResult;
}

// 0x11254220  vtable +408 (slot 102, new)  (.uc: native Actor() GetOriginator; thunk 0x11154E50)
// Finds the city NPC whose NPCName matches and remembers it as Originator; logs when there is none.
AActor* UHuxleySeqEvent_NPCUsed::GetOriginator()
{
	if (Originator == NULL)
	{
		if (NPCName != NAME_None)
		{
			for (FActorIterator It; It; ++It)
			{
				AActor* Actor = *It;
				AHuxleyCityNPC* NPC = Cast<AHuxleyCityNPC>(Actor);		// 0x11241430
				if (NPC != NULL && NPC->NPCName == NPCName)			// AHuxleyCityNPC +0x1010
				{
					Originator = NPC;
					break;
				}
			}
		}
		if (Originator == NULL)
		{
			if (!FName::SafeSuppressed((EName)767))
			{
				GWarn->Logf((EName)767, TEXT("Cannot find event originator %s for %s"),	// retail: Printf then GWarn (0x1239AB70) at 0x1125449A
					FName::GetEntry(NPCName.GetIndex())->Name, *GetPathName());
			}
		}
	}
	return Originator;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_ForceLoadNPC
-----------------------------------------------------------------------------*/

// 0x112544F0  vtable +348 (slot 87) = USequenceOp::Activated
// Rebuilds NPCRefs from all dynamic city NPCs whose NPCName is listed in NPCs, then runs the base action.
void UHuxleySeqAct_ForceLoadNPC::Activated()
{
	NPCRefs.Empty();
	for (FDynamicActorIterator It; It; ++It)
	{
		AHuxleyCityNPC* NPC = Cast<AHuxleyCityNPC>(*It);		// class global 0x123F1374
		if (NPC != NULL && NPCs.FindItemIndex(NPC->NPCName) != INDEX_NONE)
		{
			NPCRefs.AddItem(NPC);
		}
	}
	Super::Activated();		// 0x10BAF150
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_GetProperty
-----------------------------------------------------------------------------*/

// 0x11254E00  vtable +348 (slot 87) = USequenceOp::Activated   (.uc: var string PropertyName)
// Reads the property named by PropertyName (path syntax of HxSeq_FindPropertyAddress) from every "Target" object and
// writes the combined result to whichever variable types are linked: "Object" (last object), "Int" (sum), "Float"
// (sum, a vector counts as its length), "String" (last), "Bool" (AND).
// EXE QUIRKS, reproduced: an Int variable also accepts FloatProperty values (their raw bits are added as ints), a Float
// variable also accepts IntProperty values (raw bits read as float); the Bool test reads the whole DWORD at the
// property address without applying the bool's bit mask.
void UHuxleySeqAct_GetProperty::Activated()
{
	if (PropertyName.Len() == 0)
	{
		return;
	}

	TArray<UObject*> Targets;
	HxSeq_GetValidObjectVars(this, TEXT("Target"), Targets);
	if (Targets.Num() <= 0)
	{
		return;
	}

	TArray<UObject**> ObjectVars;
	GetObjectVars(ObjectVars, TEXT("Object"));
	TArray<INT*> IntVars;
	GetIntVars(IntVars, TEXT("Int"));				// 0x10B903F0
	TArray<FLOAT*> FloatVars;
	GetFloatVars(FloatVars, TEXT("Float"));			// 0x10B90530
	TArray<FString*> StringVars;
	GetStringVars(StringVars, TEXT("String"));			// 0x10B908F0
	TArray<UBOOL*> BoolVars;
	GetBoolVars(BoolVars, TEXT("Bool"));			// 0x10B902B0

	UObject* ObjectResult = NULL;
	INT IntResult = 0;
	FLOAT FloatResult = 0.f;
	FString StringResult(TEXT(""));
	UBOOL BoolResult = TRUE;

	for (INT TargetIdx = 0; TargetIdx < Targets.Num(); TargetIdx++)
	{
		UObject* Target = Targets(TargetIdx);
		UProperty* Prop = NULL;
		BYTE* Addr = HxSeq_FindPropertyAddress((BYTE*)Target, Target->GetClass(), *PropertyName, Prop);
		if (Prop == NULL || Addr == NULL)
		{
			continue;
		}

		if (ObjectVars.Num() > 0)
		{
			if (Prop->IsA(UObjectProperty::StaticClass()))
			{
				ObjectResult = *(UObject**)Addr;
			}
		}

		if (IntVars.Num() > 0)
		{
			if (Prop->IsA(UIntProperty::StaticClass()) || Prop->IsA(UFloatProperty::StaticClass()))
			{
				IntResult += *(INT*)Addr;
			}
		}

		if (FloatVars.Num() > 0)
		{
			if (Prop->IsA(UFloatProperty::StaticClass()) || Prop->IsA(UIntProperty::StaticClass()))
			{
				FloatResult = FloatResult + *(FLOAT*)Addr;
			}
			else if (Prop->IsA(UStructProperty::StaticClass()) &&
				((UStructProperty*)Prop)->Struct->GetFName() == NAME_Vector)		// FName index 87
			{
				FloatResult = ((FVector*)Addr)->Size() + FloatResult;				// 0x109F24C0
			}
		}

		if (StringVars.Num() > 0)
		{
			if (Prop->IsA(UStrProperty::StaticClass()))
			{
				StringResult = **(FString*)Addr;
			}
			else
			{
				FString Exported;
				Prop->ExportText(0, Exported, (BYTE*)Target, (BYTE*)Target, Target, 1);	// 0x10A07BC0, PortFlags 1
				StringResult = *Exported;
			}
		}

		if (BoolVars.Num() > 0)
		{
			if (Prop->IsA(UBoolProperty::StaticClass()))
			{
				BoolResult = (BoolResult && *(INT*)Addr != 0) ? 1 : 0;
			}
		}
	}

	for (INT Idx = 0; Idx < ObjectVars.Num(); Idx++)
	{
		*ObjectVars(Idx) = ObjectResult;
	}
	for (INT Idx = 0; Idx < IntVars.Num(); Idx++)
	{
		*IntVars(Idx) = IntResult;
	}
	for (INT Idx = 0; Idx < FloatVars.Num(); Idx++)
	{
		*FloatVars(Idx) = FloatResult;
	}
	for (INT Idx = 0; Idx < StringVars.Num(); Idx++)
	{
		*StringVars(Idx) = StringResult;
	}
	for (INT Idx = 0; Idx < BoolVars.Num(); Idx++)
	{
		*BoolVars(Idx) = BoolResult;
	}
}

#endif // RECOMP_PENDING_DECLS
