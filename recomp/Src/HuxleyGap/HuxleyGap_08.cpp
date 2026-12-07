// HuxleyGap_08.cpp - unattributed functions of Huxley's code range, slice 08 (huxleygap.tags.tsv idx 519-537,
// 0x111B0630 - 0x111BC200, huxleygap.c lines 13656-15407). See HuxleyGap_08.NOTES.md for the 19-function table.
//
// 19 functions: 9 are real source (below), 10 are generated (TArray copies, static constructors, struct destructor,
// IMPLEMENT_CLASS pieces) and only listed in the NOTES. All real functions are Huxley Kismet (huxleyaisequence.cpp):
//   UHuxleySeqAIAct_Rotation::UpdateOp, UHuxleySeqAIAct_Group::DrawSeqObj / Activated,
//   UHuxleySeqAct_SquadFactory::Spawned, UHuxleySeqAct_AIFactory::Spawned / UpdateOp,
//   UHuxleySeqAI_FinishGroup::Activated / UpdateDynamicLinks.
//
// Slot numbers (vtables.tsv + USequenceOp order, see HuxleyAISequence_01.cpp): +288 slot 72 DrawSeqObj, +344 slot 86 UpdateOp,
// +348 slot 87 Activated, +368 slot 92 UpdateDynamicLinks, +388 slot 97 USeqAct_ActorFactory::Spawned, +392 slot 98 CheckToggle.
//
// Cast<> instantiations of the exe used here (all generated, class checks walk the SuperStruct chain, NULL in -> NULL out):
//   0x111AF1A0 Cast<AHuxleyBot>   0x111AF140 Cast<AHuxleyAI_Drone>   0x11199FE0 Cast<AHuxleyCharacter>
//   0x111AF260 Cast<AHuxleyEnemyCharacter> (class global 0x123F1334, getter 0x11233E80)
//   0x10B5B0F0 Cast<APawn> (0x123DBBE8)   0x10AD0930 Cast<ANavigationPoint> (0x123DB5FC)
//   0x110EA290 Cast<UHuxleySeqAIAct_Group> (0x123F0FA8)   inlined Cast<UHuxleySeqEvent_GroupStartup> (0x123F0FB8)
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "UnLinkedObjDrawUtils.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleySeqAIAct_Rotation   (huxleyaisequence.cpp)
-----------------------------------------------------------------------------*/

// 0x111B0630 [UHuxleySeqAIAct_Rotation vtable +344, slot 86 = USequenceOp::UpdateOp]  retn 4, DeltaTime unused
//   Turns the AI bot (variable "AI Bot") towards the object linked as "LookAt", or towards the drone's default direction
//   when there is no "LookAt" link. Returns TRUE (and fires output 0) once the pawn has reached the desired rotation.
//   Quirks kept: (1) with no "AI Bot" variable the "No Target AI Bot" log is written and the function returns FALSE, but in
//   the "LookAt" path the code never touches the bot variable again. (2) When "LookAt" is missing and the object is already a
//   bot, Focus is NOT cleared; it is cleared (=NULL) only on the character->controller path. (3) Output 0 is set with a raw
//   bHasImpulse = TRUE (no bDisabled check), unlike ActivateOutputLink.
UBOOL UHuxleySeqAIAct_Rotation::UpdateOp(FLOAT DeltaTime)
{
	TArray<UObject**> BotVars;
	TArray<UObject**> LookAtVars;
	GetObjectVars(BotVars, TEXT("AI Bot"));											// 0x10B9EA80
	if (BotVars.Num() == 0)
	{
		if (!FName::SafeSuppressed((EName)767))										// 3240 inline log-category test
		{
			GWarn->Logf((EName)767, TEXT("No Target AI Bot for %s"), *GetName());	// retail logs through GWarn (0x1239AB70)
		}
		return FALSE;
	}

	AHuxleyBot* Bot = Cast<AHuxleyBot>(*BotVars(0));								// 0x111AF1A0
	GetObjectVars(LookAtVars, TEXT("LookAt"));
	UBOOL bReached;
	if (LookAtVars.Num() > 0)
	{
		AActor* LookAt = Cast<APawn>(*LookAtVars(0));								// 0x10B5B0F0
		if (!LookAt)
		{
			LookAt = Cast<ANavigationPoint>(*LookAtVars(0));						// 0x10AD0930 (NULL when neither)
		}
		if (!Bot)
		{
			AHuxleyCharacter* Character = Cast<AHuxleyCharacter>(*BotVars(0));		// 0x11199FE0
			if (!Character)
			{
				return FALSE;
			}
			Bot = Cast<AHuxleyBot>(Character->Controller);							// Controller +0x1D0
			if (!Bot)
			{
				return FALSE;
			}
		}
		Bot->Focus = LookAt;														// AController::Focus +0x200
		Bot->UpdateFocalPoint();													// vtable +956 (slot 239), result unused
		bReached = Bot->Pawn->ReachedDesiredRotation();								// Pawn +0x1C4, vtable +876 (slot 219)
	}
	else
	{
		if (!FName::SafeSuppressed((EName)767))
		{
			GWarn->Logf((EName)767, TEXT("No Target LookAt obj for %s"), *GetName());	// retail logs through GWarn (0x1239AB70)
		}
		if (Bot)
		{
			AHuxleyAI_Drone* Drone = Cast<AHuxleyAI_Drone>(Bot);					// 0x111AF140
			if (!Drone)
			{
				return FALSE;
			}
			Bot->FocalPoint = Drone->DefaultDirVector;								// +0x1F4 <- +0x57C (read from the DRONE cast, not Bot)
			Bot->UpdateFocalPoint();												// vtable +956
			bReached = Bot->Pawn->ReachedDesiredRotation();
		}
		else
		{
			AHuxleyCharacter* Character = Cast<AHuxleyCharacter>(*BotVars(0));		// 0x11199FE0
			if (!Character)
			{
				return FALSE;
			}
			AHuxleyBot* CharBot = Cast<AHuxleyBot>(Character->Controller);			// 0x111AF1A0
			if (!CharBot)
			{
				return FALSE;
			}
			AHuxleyAI_Drone* Drone = Cast<AHuxleyAI_Drone>(CharBot);				// 0x111AF140
			if (!Drone)
			{
				return FALSE;
			}
			CharBot->Focus = NULL;
			CharBot->FocalPoint = Drone->DefaultDirVector;
			CharBot->UpdateFocalPoint();											// vtable +956
			bReached = CharBot->Pawn->ReachedDesiredRotation();
		}
	}

	if (bReached)
	{
		OutputLinks(0).bHasImpulse = TRUE;											// OutputLinks +0x9C, element +24 |= 1
		return TRUE;
	}
	return FALSE;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAIAct_Group   (huxleyaisequence.cpp)
-----------------------------------------------------------------------------*/

// 0x111B0A30 [UHuxleySeqAIAct_Group vtable +288, slot 72 = USequenceObject::DrawSeqObj]  retn 0x18
//   Kismet editor drawing: USequenceFrame's comment-box drawing (frame box with DrawFrameBox inlined + comment text drawn
//   at a fixed screen size) plus the USequenceOp connector drawing, because the group is an action with links AND a frame.
//   Quirks kept: (1) the connectors are drawn with the width DrawWidth had BEFORE this call (it is only set to SizeX at the
//   very end), and the variable connectors sit at ObjPosY + SizeY - 19. (2) 0x10CB8DA0 is DrawShadowedString (shadow at +1,+1
//   then the text); HuxleyEngine_01 calls the same address "DrawString". (3) The "Comment" reset compares ObjComment's data
//   pointer with the literal first, which is never equal.
void UHuxleySeqAIAct_Group::DrawSeqObj(FCanvas* Canvas, UBOOL bSelected, UBOOL bMouseOver, INT MouseOverConnType, INT MouseOverConnIndex, FLOAT MouseOverTime)
{
	const UBOOL bHitTesting = Canvas->IsHitTesting();								// *(Canvas + 36) != 0

	if (bDrawBox)
	{
		// ---- DrawFrameBox (inlined) ----
		if (bFilled)
		{
			if (FillMaterial)
			{
				FMaterialRenderProxy* Proxy = FillMaterial->GetRenderProxy(0);		// vtable +316
				if (bTileFill)
				{
					DrawTile(Canvas, ObjPosX, ObjPosY, SizeX, SizeY, 0.f, 0.f, SizeX * 0.015625f, SizeY * 0.015625f, Proxy);		// 0x10CB5880
				}
				else
				{
					DrawTile(Canvas, ObjPosX, ObjPosY, SizeX, SizeY, 0.f, 0.f, 1.f, 1.f, Proxy);
				}
			}
			else if (FillTexture)
			{
				if (bTileFill)
				{
					DrawTile(Canvas, ObjPosX, ObjPosY, SizeX, SizeY, 0.f, 0.f, SizeX * 0.015625f, SizeY * 0.015625f, FillColor, FillTexture->Resource);	// 0x10CB8400, Resource = Texture+204
				}
				else
				{
					DrawTile(Canvas, ObjPosX, ObjPosY, SizeX, SizeY, 0.f, 0.f, 1.f, 1.f, FillColor, FillTexture->Resource);
				}
			}
			else
			{
				DrawTile(Canvas, ObjPosX, ObjPosY, SizeX, SizeY, 0.f, 0.f, 1.f, 1.f, FillColor);
			}
		}

		const FColor FrameColor = bSelected ? FColor(255, 255, 0) : BorderColor;	// 0xFFFFFF00 when selected
		const INT MinDim = Min(SizeX, SizeY);
		INT UseBorderWidth = (BorderWidth >= 0) ? Min(BorderWidth, MinDim / 2 - 3) : 0;
		for (INT i = 0; i < UseBorderWidth; i++)
		{
			DrawLine2D(Canvas, FVector2D(ObjPosX,				ObjPosY + i),			FVector2D(ObjPosX + SizeX,		ObjPosY + i),			FrameColor);		// 0x10CB8270
			DrawLine2D(Canvas, FVector2D(ObjPosX + SizeX - i,	ObjPosY),				FVector2D(ObjPosX + SizeX - i,	ObjPosY + SizeY),		FrameColor);
			DrawLine2D(Canvas, FVector2D(ObjPosX + SizeX,		ObjPosY + SizeY - i),	FVector2D(ObjPosX,				ObjPosY + SizeY - i),	FrameColor);
			DrawLine2D(Canvas, FVector2D(ObjPosX + i,			ObjPosY + SizeY),		FVector2D(ObjPosX + i,			ObjPosY - 1),			FrameColor);
		}

		// sizing triangle in the bottom right corner (16 px), translucent unless selected
		const INT HandleSize = 16;
		const FIntPoint A(ObjPosX + SizeX,				ObjPosY + SizeY);
		const FIntPoint B(ObjPosX + SizeX,				ObjPosY + SizeY - HandleSize);
		const FIntPoint C(ObjPosX + SizeX - HandleSize,	ObjPosY + SizeY);
		const BYTE TriangleAlpha = bSelected ? 255 : 32;
		if (bHitTesting)
		{
			Canvas->SetHitProxy(new HLinkedObjProxySpecial(this, 1));				// 24 bytes, 0x10CB1D00 = SetHitProxy
		}
		DrawTriangle2D(Canvas, A, FVector2D(0, 0), B, FVector2D(0, 0), C, FVector2D(0, 0), FColor(0, 0, 0, TriangleAlpha));	// 0x10CB86D0
		if (bHitTesting)
		{
			Canvas->SetHitProxy(NULL);
		}

		// ---- USequenceOp connectors ----
		const FIntPoint LogicSize = GetLogicConnectorsSize(Canvas, NULL, NULL);		// 0x10FDE460
		const FIntPoint VarSize = GetVariableConnectorsSize(Canvas);				// 0x10FDE030
		if (bMouseOver)
		{
			DrawLogicConnectors(Canvas, FIntPoint(ObjPosX, ObjPosY + 1), FIntPoint(DrawWidth, LogicSize.Y), MouseOverConnType, MouseOverConnIndex);			// 0x10FDE120
			DrawVariableConnectors(Canvas, FIntPoint(ObjPosX, ObjPosY + SizeY - 19), FIntPoint(DrawWidth, VarSize.Y), MouseOverConnType, MouseOverConnIndex, VarSize.X);	// 0x10FDE2C0
		}
		else
		{
			DrawLogicConnectors(Canvas, FIntPoint(ObjPosX, ObjPosY + 1), FIntPoint(DrawWidth, LogicSize.Y), -1, -1);
			DrawVariableConnectors(Canvas, FIntPoint(ObjPosX, ObjPosY + SizeY - 19), FIntPoint(DrawWidth, VarSize.Y), -1, -1, VarSize.X);
		}
	}

	// ---- comment text ----
	INT NumProperChars = 0;
	for (INT i = 0; i < ObjComment.Len(); i++)
	{
		if (ObjComment[i] != ' ')
		{
			NumProperChars++;
		}
	}
	if (NumProperChars == 0)
	{
		ObjComment = TEXT("Comment");												// FString::operator=(const TCHAR*), 8 chars incl. terminator
	}

	const FLOAT OldZoom2D = FLinkedObjDrawUtils::GetUniformScaleFromMatrix(Canvas->GetTransform());		// 0x10FBE1B0 + 0x10FBDF90
	INT XL, YL;
	StringSize(GEngine->SmallFont, XL, YL, *ObjComment);							// 0x10CB1DC0, SmallFont = GEngine+0x58
	const INT x = appTrunc(ObjPosX * OldZoom2D + 2.0f);
	const INT y = appTrunc(ObjPosY * OldZoom2D - YL - 2.0f);

	if (FLinkedObjDrawUtils::AABBLiesWithinViewport(Canvas, (FLOAT)(ObjPosX + 2), (FLOAT)(ObjPosY - YL - 2), (FLOAT)XL, (FLOAT)YL))	// 0x10FBE780
	{
		Canvas->PushRelativeTransform(FScaleMatrix(1.0f / OldZoom2D));				// 0x10CB3040
		if (bHitTesting)
		{
			Canvas->SetHitProxy(new HLinkedObjProxy(this));							// 20 bytes
		}
		DrawShadowedString(Canvas, (FLOAT)x, (FLOAT)y, *ObjComment, GEngine->SmallFont, FColor(64, 64, 192));	// 0x10CB8DA0, colour 0xFF4040C0
		if (bHitTesting)
		{
			Canvas->SetHitProxy(NULL);
		}
		Canvas->PopTransform();														// 0x10CB44A0
	}

	DrawWidth = SizeX;
	DrawHeight = SizeY;
}

// 0x111BBFC0 [UHuxleySeqAIAct_Group vtable +348, slot 87 = USequenceOp::Activated]
//   Fires the group's start event: the first element of SequencesElement that is a UHuxleySeqEvent_GroupStartup is enabled
//   and activated (CheckActivate, vtable +400 = slot 100) unless it already hit MaxTriggerCount; the loop then stops.
//   Does not call Super::Activated. Quirk kept: the "AI Bot" variable is read unchecked (**ObjVars) right after the
//   "No Target AI Bot" log, so a missing variable dereferences a NULL data pointer (crash in the exe); the Cast result is
//   discarded.
void UHuxleySeqAIAct_Group::Activated()
{
	TArray<UObject**> BotVars;
	GetObjectVars(BotVars, TEXT("AI Bot"));											// 0x10B9EA80
	if (BotVars.Num() == 0)
	{
		if (!FName::SafeSuppressed((EName)767))
		{
			GWarn->Logf((EName)767, TEXT("No Target AI Bot for %s"), *GetName());	// retail logs through GWarn (0x1239AB70)
		}
	}
	Cast<AHuxleyAI_Drone>(*BotVars(0));									// 0x111AF140, unchecked (BotVars(0) on an empty array), result unused

	for (INT Idx = 0; Idx < SequencesElement.Num(); Idx++)
	{
		UHuxleySeqEvent_GroupStartup* StartupEvent = Cast<UHuxleySeqEvent_GroupStartup>(SequencesElement(Idx));
		if (StartupEvent)
		{
			StartupEvent->bEnabled = TRUE;											// +0xE8 bit 0
			if (StartupEvent->bEnabled)
			{
				if (StartupEvent->MaxTriggerCount == 0 || StartupEvent->TriggerCount < StartupEvent->MaxTriggerCount)	// +0xE0, +0xDC
				{
					StartupEvent->CheckActivate(NULL, NULL, FALSE, NULL, FALSE);	// vtable +400, result unused
				}
			}
			break;
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_SquadFactory   (huxleyaisequence.cpp)
-----------------------------------------------------------------------------*/

// 0x111B1450 [UHuxleySeqAct_SquadFactory vtable +388, slot 97 = USeqAct_ActorFactory::Spawned]
//   Called after each spawn with the new actor. Only does anything while Factory is set. SpawnCount is refreshed from the
//   factory's SquadInfo count (+0x90, as in UpdateDynamicLinks), every object variable linked as "Member <SpawnedCount>" is set
//   to the new actor, output link 0 is activated and so is the output link whose description is "Member <SpawnedCount>".
void UHuxleySeqAct_SquadFactory::Spawned(UObject* NewSpawn)
{
	if (Factory)
	{
		SpawnCount = ((UHuxleyActorFactorySquadEnemy*)Factory)->SquadInfo.Num();	// *(Factory + 0x90), unchecked cast
		const FString MemberDesc = FString::Printf(TEXT("Member %d"), SpawnedCount);	// 0x1093FF10
		TArray<UObject**> ObjVars;
		GetObjectVars(ObjVars, *MemberDesc);										// 0x10B9EA80
		for (INT Idx = 0; Idx < ObjVars.Num(); Idx++)
		{
			*(ObjVars(Idx)) = NewSpawn;
		}
		OutputLinks(0).ActivateOutputLink();										// inline: !bDisabled && !(bDisabledPIE && GIsEditor)
		for (INT LinkIdx = 0; LinkIdx < OutputLinks.Num(); LinkIdx++)
		{
			if (OutputLinks(LinkIdx).LinkDesc == MemberDesc)						// _wcsicmp
			{
				OutputLinks(LinkIdx).ActivateOutputLink();
				break;
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAct_AIFactory   (huxleyaisequence.cpp)
-----------------------------------------------------------------------------*/

// 0x111B15F0 [UHuxleySeqAct_AIFactory vtable +388, slot 97 = USeqAct_ActorFactory::Spawned]
//   Like the squad version but the link index is the spawn counter wrapped to MaxAlive and there is no Factory test, no
//   SpawnCount refresh and output 0 is NOT activated. When SpawnedCount > MaxAlive and the modulo is 0 the index becomes
//   the full INT MaxAlive (0x111B1627 mov eax,ecx; the old LOBYTE reading was a decompiler artefact).
void UHuxleySeqAct_AIFactory::Spawned(UObject* NewSpawn)
{
	INT LinkNumber = SpawnedCount;
	if (LinkNumber > MaxAlive)
	{
		LinkNumber %= MaxAlive;														// idiv: divide error when MaxAlive == 0 and SpawnedCount > 0
		if (LinkNumber == 0)
		{
			LinkNumber = MaxAlive;													// PORT3240: retail 0x111B1627 mov eax,ecx (full INT)
		}
	}
	const FString SpawnedDesc = FString::Printf(TEXT("Spawned %d"), LinkNumber);	// 0x1093FF10
	TArray<UObject**> ObjVars;
	GetObjectVars(ObjVars, *SpawnedDesc);											// 0x10B9EA80
	for (INT Idx = 0; Idx < ObjVars.Num(); Idx++)
	{
		*(ObjVars(Idx)) = NewSpawn;
	}
	for (INT LinkIdx = 0; LinkIdx < OutputLinks.Num(); LinkIdx++)
	{
		if (OutputLinks(LinkIdx).LinkDesc == SpawnedDesc)
		{
			OutputLinks(LinkIdx).ActivateOutputLink();
			break;
		}
	}
}

// Helper for UHuxleySeqAct_AIFactory::UpdateOp: the exe has this block twice (once per branch, inlined). Orders the spawn
// points by PointSelection (1 = random shuffle, 2 = reverse; only with more than one point), then tries the points
// round-robin starting after LastSpawnIdx until one factory call succeeds.
static void HxAIFactory_SpawnNext(UHuxleySeqAct_AIFactory* Op)
{
	if (Op->SpawnPoints.Num() > 1)
	{
		if (Op->PointSelection == 1)												// PS_Random
		{
			for (INT Idx = 0; Idx < Op->SpawnPoints.Num(); Idx++)
			{
				INT NewIdx = Idx + (appRand() % (Op->SpawnPoints.Num() - Idx));		// rand + idiv
				Op->SpawnPoints.SwapItems(NewIdx, Idx);								// 0x10B7FA40
			}
			Op->LastSpawnIdx = -1;
		}
		else if (Op->PointSelection == 2)											// PS_Reverse
		{
			for (INT Idx = 0; Idx < Op->SpawnPoints.Num() / 2; Idx++)
			{
				Op->SpawnPoints.SwapItems(Idx, Op->SpawnPoints.Num() - Idx - 1);
			}
		}
	}

	INT SpawnIdx = Op->LastSpawnIdx;
	AActor* NewSpawn = NULL;
	for (INT Count = 0; Count < Op->SpawnPoints.Num() && NewSpawn == NULL; Count++)
	{
		if (++SpawnIdx >= Op->SpawnPoints.Num())
		{
			SpawnIdx = 0;
		}
		AActor* Point = Op->SpawnPoints(SpawnIdx);
		if (Point)
		{
			NewSpawn = Op->Factory->CreateActor(&Point->Location, &Point->Rotation, Op);	// factory vtable +276 (slot 69)
			if (NewSpawn)
			{
				NewSpawn->bKillDuringLevelTransition = TRUE;						// Actor +0x7C bit 0x10000000
				NewSpawn->eventSpawnedByKismet();									// 0x10B7E9A0
				KISMET_LOG_REF(Op)(TEXT("Spawned %s at %s"), *NewSpawn->GetName(), *Point->GetName());
				Op->SpawnedCount++;
				Op->Spawned(NewSpawn);												// vtable +388
				Op->eventAddNewSpawn(NewSpawn);										// 0x111AC860
				AHuxleyEnemyCharacter* Enemy = Cast<AHuxleyEnemyCharacter>(NewSpawn);	// 0x111AF260
				if (Enemy)
				{
					Enemy->SpawnPoint = Op->SpawnPoints(SpawnIdx);					// +0xD38
					AHuxleyAI_Drone* Drone = Cast<AHuxleyAI_Drone>(Enemy->Controller);	// 0x111AF140
					if (Drone)
					{
						// bAutoFreeze (+0x600 bit 7) <- this action's AutoFreeze (+0xF8 bit 3)
						Drone->bAutoFreeze = ((*(DWORD*)((BYTE*)Op + 0xF8) >> 3) & 1);
						Drone->eventInitialPlayerDistCheckForFreeze();				// 0x111AC680
					}
				}
				Op->LastSpawnIdx = SpawnIdx;
			}
			else
			{
				KISMET_WARN_REF(Op)(TEXT("Failed to spawn at %s using factory %s"), *Point->GetName(), *Op->Factory->GetName());
			}
		}
	}
}

// 0x111B1770 [UHuxleySeqAct_AIFactory vtable +344, slot 86 = USequenceOp::UpdateOp]  retn 4
//   The engine's USeqAct_ActorFactory::UpdateOp with Huxley changes: the factory also spawns an initial batch (InitSpawn,
//   once, bInitSpawn), is capped by MaxAlive live members (SpawnedSquad), uses a random Min/MaxSpawnDelay between spawns, can
//   stop through input 1 (kills the squad), expires after SpawnLifeSpawn seconds (fires output 0), and when SpawnCount is
//   reached fires output 0 and stops spawning but KEEPS RUNNING (returns FALSE) until the squad is gone, then fires output 1.
//   Quirks kept: rand() % (int)(Max - Min + 1.0) divides by zero when MaxSpawnDelay + 1 <= MinSpawnDealy; InitSpawn loops
//   run the spawn step InitSpawn times without checking SpawnedCount; the spawn-limit test uses '<=' (one spawn more than
//   SpawnCount can happen in the normal branch).
UBOOL UHuxleySeqAct_AIFactory::UpdateOp(FLOAT DeltaTime)
{
	CheckToggle();																	// vtable +392 (slot 98)
	eventGarbageCollection();														// 0x111B1770 FindFunctionChecked(GarbageCollection)

	if (InputLinks(1).bHasImpulse)													// InputLinks +0x90, element 1 +12 bit 0
	{
		eventDestroyAllSquadMember();
		if (SpawnedSquad.Num() == 0)
		{
			InitSpawn = 0;
			return TRUE;
		}
		if (InitSpawn)
		{
			bIsSpawning = TRUE;
		}
		return FALSE;
	}

	if (SpawnLifeSpawn != 0.f && GWorld->GetTimeSeconds() - CurrentSpawnTime > SpawnLifeSpawn)	// 0x10AD2FD0, no GWorld check
	{
		OutputLinks(0).ActivateOutputLink();										// inline
		bIsSpawning = FALSE;
	}

	if (bEnabled && bIsSpawning)
	{
		if (Factory && SpawnPoints.Num() > 0)
		{
			FLOAT NewDelay;
			if (RemainingDelay > 0.f)
			{
				NewDelay = RemainingDelay - DeltaTime;
			}
			else if (InitSpawn >= 1 && bInitSpawn)
			{
				for (INT InitIdx = 0; InitIdx < InitSpawn; InitIdx++)
				{
					HxAIFactory_SpawnNext(this);
				}
				bInitSpawn = FALSE;
				const INT Rand = appRand();
				const INT Range = (INT)(MaxSpawnDelay - MinSpawnDealy + 1.0);
				NewDelay = (FLOAT)(MinSpawnDealy + (DOUBLE)(Rand % Range));
			}
			else
			{
				if (SpawnedSquad.Num() < MaxAlive && SpawnedCount <= SpawnCount)
				{
					HxAIFactory_SpawnNext(this);
				}
				const INT Rand = appRand();
				const INT Range = (INT)(MaxSpawnDelay - MinSpawnDealy + 1.0);
				NewDelay = (FLOAT)(MinSpawnDealy + (DOUBLE)(Rand % Range));
			}
			RemainingDelay = NewDelay;

			if (SpawnedCount >= SpawnCount && bIsSpawning)							// byte at +0xF8 & 2
			{
				OutputLinks(0).ActivateOutputLink();								// 0x10B7DB80
				bIsSpawning = FALSE;
			}
			return FALSE;
		}

		if (!Factory)
		{
			KISMET_WARN(TEXT("Actor factory action %s has an invalid factory!"), *GetFullName());
		}
		if (SpawnPoints.Num() == 0)
		{
			KISMET_WARN(TEXT("Actor factory action %s has no spawn points!"), *GetFullName());
		}
		return TRUE;
	}

	if (SpawnedCount < SpawnCount || SpawnedSquad.Num())
	{
		return FALSE;
	}
	OutputLinks(1).ActivateOutputLink();											// 0x10B7DB80 on OutputLinks +0x9C + 52
	return TRUE;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqAI_FinishGroup   (huxleyaisequence.cpp)
-----------------------------------------------------------------------------*/

// 0x111BC160 [UHuxleySeqAI_FinishGroup vtable +348, slot 87 = USequenceOp::Activated]
//   Runs USequenceAction::Activated (0x10BAF150), finds which input link carried the impulse (the first, index 0 if none)
//   and fires the same-numbered output link of the parent group (GroupParentSequence +0xE8 cast to UHuxleySeqAIAct_Group,
//   class global 0x123F0FA8). Quirks kept: no bounds check on the group's OutputLinks index, and the output link is set
//   with a raw bHasImpulse |= 1 (no bDisabled test).
void UHuxleySeqAI_FinishGroup::Activated()
{
	USequenceAction::Activated();													// 0x10BAF150

	INT InputIdx = 0;
	for (INT Idx = 0; Idx < InputLinks.Num(); Idx++)
	{
		if (InputLinks(Idx).bHasImpulse)
		{
			InputIdx = Idx;
			break;
		}
	}

	UHuxleySeqAIAct_Group* Group = Cast<UHuxleySeqAIAct_Group>(GroupParentSequence);	// 0x110EA290
	if (Group)
	{
		Group->OutputLinks(InputIdx).bHasImpulse = TRUE;
	}
}

// 0x111BC200 [UHuxleySeqAI_FinishGroup vtable +368, slot 92 = USequenceOp::UpdateDynamicLinks]
//   Keeps the number of input links equal to ResultCount (the editor property) and mirrors that on the parent group's
//   output links (UpdateResultLinks 0x111B28D0). Without a parent group it shows a message box and does nothing else.
//   Growing names ALL links 1..ResultCount-1 "Result 2".."Result N" (also existing ones); shrinking just removes the
//   tail; afterwards every impulse flag is cleared. No Super call.
void UHuxleySeqAI_FinishGroup::UpdateDynamicLinks()
{
	UHuxleySeqAIAct_Group* Group = Cast<UHuxleySeqAIAct_Group>(GroupParentSequence);	// 0x110EA290
	if (!Group)
	{
		appMsgf(AMT_OK, TEXT("Can't found parent sequence group. please, attach group."));		// 0x1097D8F0
		return;
	}

	INT InputLinksDelta = InputLinks.Num() - ResultCount;
	if (InputLinksDelta > 0)
	{
		InputLinks.Remove(ResultCount, InputLinksDelta);							// 0x10B8D400 (40-byte element)
	}
	else if (InputLinksDelta < 0)
	{
		InputLinks.AddZeroed(-InputLinksDelta);										// 0x10B82390
		for (INT Idx = 1; Idx < ResultCount; Idx++)
		{
			InputLinks(Idx).LinkDesc = FString::Printf(TEXT("Result %d"), Idx + 1);
		}
	}

	for (INT Idx = 0; Idx < InputLinks.Num(); Idx++)
	{
		InputLinks(Idx).bHasImpulse = FALSE;
	}

	Group->UpdateResultLinks(ResultCount);											// 0x111B28D0, result of the cast is the 'this'
}

#endif // RECOMP_PENDING_DECLS
