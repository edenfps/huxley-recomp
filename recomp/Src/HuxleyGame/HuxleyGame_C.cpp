// HuxleyGame_C.cpp - huxleygame.cpp reconstruction, slice C (functions 1200-1262 of huxleygame.idx,
// 0x1116D5F0 - 0x11170EC0). See HuxleyGame_C.NOTES.md for the full 63-function table, the method used to tell
// generated/template code from hand-written code, and every guess.
//
// This slice is mostly NOT native thunks: 23 TArray<T>::~TArray instantiations, 12 SEH unwind funclets, two
// IMPLEMENT_CLASS pairs, struct copy/assign helpers, and then real class methods: UHuxleyCanvas, UHuxleyAnimNodeSequence,
// UHuxleyDataTable, AHuxleyPlayerController (post-process + ServerAdmin), UHuxleyActorFactoryMover and the two
// Matinee tracks UInterpTrackCaption / UInterpTrackStation (+ their Inst classes).
//
// Only the real methods are written below. The generated / template / funclet code is listed in the NOTES, not here.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyGame_C.types.h"			// FArchiveObjectReferenceChanger (C++-only engine local class)
#include "UnInterpolationHitProxy.h"	// FInterpEdSelKey, HInterpTrackKeypointProxy (Engine/Inc)

// v2: real member definitions. Methods the generated headers already declare are defined plain; methods whose
// declaration is still missing from Inc (they are listed in HuxleyGame_C.decls) are inside RECOMP_PENDING_DECLS.
//
// RECOMP_ENGINE_3240: the code needs an engine member the 2007 reference headers (package 490) lack. The correct 3240
// code is kept inside; see "engine gaps" in the NOTES.
#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	UHuxleyCanvas  (UCanvas subclass, vtable 0x11F62C04)
-----------------------------------------------------------------------------*/

// 0x1116EAF0 [UHuxleyCanvas::GetHuxFontSize]  vtbl +284
//   virtual void GetHuxFontSize(UFont* pFont, FLOAT& out_XL, FLOAT& out_YL)   (.uc: native function GetHuxFontSize)
//   Size of the glyph 'A' of the font; (0,0) if the glyph or its texture is missing. `this` is never touched.
//   (IDA shows __stdcall(font, &XL, &YL): ecx=this is simply not read.)
void UHuxleyCanvas::GetHuxFontSize(UFont* pFont, FLOAT& out_XL, FLOAT& out_YL)
{
	FLOAT XL = 0.f;
	FLOAT YL = 0.f;

	// The exe inlines UFont::RemapChar('A'): IsRemapped==0 -> 'A' if Characters.Num()>65 and its VSize!=0, else 127
	// (UCONST_NULLCHARACTER); IsRemapped -> CharRemap.Find(65), else 127.
	const WORD Ch = (WORD)pFont->RemapChar(TEXT('A'));
	if (Ch < pFont->Characters.Num())
	{
		const FFontCharacter& Char = pFont->Characters(Ch);
		if (Char.TextureIndex < pFont->Textures.Num() && pFont->Textures(Char.TextureIndex) != NULL)
		{
			XL = (FLOAT)Char.USize;
			YL = (FLOAT)Char.VSize;
		}
	}
	out_XL = XL;
	out_YL = YL;
}

// 0x1116EBB0 [UHuxleyCanvas::HuxDrawChars]  non-virtual, called only from the HuxDrawText C++ body at 0x111752F0
//   (name is mine; declared in HuxleyGame_19.decls, re-listed in HuxleyGame_C.decls). Draws one run of glyph tiles with per-axis scale and returns the advance in pixels.
//   Text is a 0-terminated array of 16-bit chars (NOT a TCHAR* in the usual sense of the caller: it is an iterated
//   WORD buffer). Canvas = UCanvas::Canvas (this+124 in the exe).
INT UHuxleyCanvas::HuxDrawChars(FLOAT X, FLOAT Y, const WORD* Text, UFont* Font,
	const FLinearColor& Color, FLOAT ScaleX, FLOAT ScaleY)
{
	if (Font == NULL || Text == NULL)
	{
		return 0;
	}

	INT Advance = 0;
	for (INT CharIdx = 0; Text[CharIdx] != 0; CharIdx++)
	{
		const WORD Ch = (WORD)Font->RemapChar((TCHAR)Text[CharIdx]);
		if (Ch < Font->Characters.Num())
		{
			const FFontCharacter& Char = Font->Characters(Ch);
			if (Char.TextureIndex < Font->Textures.Num())
			{
				UTexture2D* Tex = Font->Textures(Char.TextureIndex);
				if (Tex != NULL)
				{
					const FLOAT USize = (FLOAT)Char.USize;
					const FLOAT VSize = (FLOAT)Char.VSize;
					const FLOAT TexW = (FLOAT)Tex->SizeX;
					const FLOAT TexH = (FLOAT)Tex->SizeY;
					::DrawTile(Canvas,	// global DrawTile(FCanvas*, ...) 0x10CB8400, not UCanvas::DrawTile
						(FLOAT)(Advance + (INT)X), (FLOAT)(INT)Y,
						USize * ScaleX, VSize * ScaleY,
						(FLOAT)Char.StartU / TexW, (FLOAT)Char.StartV / TexH,
						USize / TexW, VSize / TexH,
						Color, Tex->Resource, TRUE);
					Advance = (INT)((DOUBLE)Char.USize * ScaleX + (DOUBLE)Advance);
				}
			}
		}
	}
	return Advance;
}

/*-----------------------------------------------------------------------------
	UHuxleyAnimNodeSequence  (vtable 0x11FE7BCC; slot is inherited by UHuxleyAnimNodeSequenceEx 0x11FE7D64)
-----------------------------------------------------------------------------*/

// 0x1116EDC0 [UHuxleyAnimNodeSequence::PlayAnimationSet]  vtbl +396
//   virtual void PlayAnimationSet(const TArray<FName>& Sequences, FLOAT SeqRate, UBOOL bLoopLast)
//   Plays the first sequence now (virtual PlayAnimation, vtbl +392, loop=FALSE) and queues the rest on SeqStack.
void UHuxleyAnimNodeSequence::PlayAnimationSet(const TArray<FName>& Sequences,
	FLOAT SeqRate, UBOOL bLoopLast)
{
	if (Sequences.Num() > 0)
	{
PlayAnimation(Sequences(0), SeqRate, FALSE);	// vtbl +392
		for (INT i = 1; i < Sequences.Num(); i++)
		{
			SeqStack.AddItem(Sequences(i));
		}
		bLoopLastSequence = bLoopLast;
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyDataTable  (vtable 0x11F75AF4)
-----------------------------------------------------------------------------*/

// 0x1116EE80 [UHuxleyDataTable::Empty]  vtbl +300
//   virtual void Empty()   (.uc: native function Empty())
void UHuxleyDataTable::Empty()
{
	Table.Empty();		// Num = 0, Max = 0 + realloc (28-byte FDataEntry, no element destructor in the exe)

	// 0x10CB34B0(&TableMap, 0) (disasm: ecx = this+0x70) = TMap::Empty on the script map: Pairs array (12-byte pairs)
	// emptied with slack 0, hash buffer freed, hash size reset to 8. FMap_Mirror stands in for the 3240 TMap
	// (Pairs Data/Num/Max, Hash, HashNum), so the same steps are done on its fields.
	// the header now types TableMap as the real TMap<INT,INT>, whose Empty() does exactly these steps (pairs emptied, hash freed, hash size reset)
	TableMap.Empty();

	MarkPackageDirty(TRUE);	// 0x109A81B0
}

/*-----------------------------------------------------------------------------
	AHuxleyPlayerController  (vtable 0x11FCD63C) - post-process effects, ServerAdmin
-----------------------------------------------------------------------------*/

// 0x1116F010 [AHuxleyPlayerController::AddPostProcessEffect]  vtbl +1060   (.uc: native function PostProcessEffect AddPostProcessEffect(class<PostProcessEffect>))
//   Returns an effect of class EffectClass: reuses one already in PostProcessChain, else revives one parked in
//   UnusedPostProcesses, else creates a new one. PostProcessChain is created lazily.
UPostProcessEffect* AHuxleyPlayerController::AddPostProcessEffect(UClass* EffectClass)
{
	if (PostProcessChain == NULL)
	{
		// this+1908. (UObject*)-1 = INVALID_OBJECT: outer defaults to the transient package.
		PostProcessChain = ConstructObject<UPostProcessChain>(UPostProcessChain::StaticClass(), INVALID_OBJECT);
	}
	UPostProcessChain* Chain = PostProcessChain;

	// 1. already active? (IsA with the usual "NULL class matches" rule)
	for (INT i = 0; i < Chain->Effects.Num(); i++)
	{
		if (Chain->Effects(i)->IsA(EffectClass))
		{
			return Chain->Effects(i);
		}
	}

	// 2. parked in UnusedPostProcesses (this+1924, not NULL-checked by the original)
	UPostProcessChain* Unused = UnusedPostProcesses;
	for (INT i = 0; i < Unused->Effects.Num(); i++)
	{
		UPostProcessEffect* Effect = Unused->Effects(i);
		if (Effect->IsA(EffectClass))
		{
			Chain->Effects.AddItem(Effect);
			Unused->Effects.RemoveItem(Effect);
			return Effect;
		}
	}

	// 3. new effect, outered to the chain
	UPostProcessEffect* NewEffect = ConstructObject<UPostProcessEffect>(EffectClass, Chain);
	Chain->Effects.AddItem(NewEffect);
	return NewEffect;
}

// 0x1116F1F0 [AHuxleyPlayerController::RemovePostProcessEffect]  vtbl +1064
//   Moves every effect of class EffectClass from PostProcessChain to UnusedPostProcesses (effects are recycled,
//   never destroyed). The loop index is NOT adjusted after a removal (so it skips the element that slides down) -
//   kept bug-compatible.
void AHuxleyPlayerController::RemovePostProcessEffect(UClass* EffectClass)
{
	UPostProcessChain* Chain = PostProcessChain;
	if (Chain)
	{
		for (INT i = 0; i < Chain->Effects.Num(); i++)
		{
			UPostProcessEffect* Effect = Chain->Effects(i);
			if (Effect->IsA(EffectClass))
			{
				Chain->Effects.RemoveItem(Effect);
				UnusedPostProcesses->Effects.AddItem(Effect);
			}
		}
	}
}

// 0x1116F2B0 [AHuxleyPlayerController::DeactivatePostProcess]  vtbl +1068   (.uc: private native function DeactivatePostProcess(PostProcessChain Chain))
//   Takes the effects of Chain out of the local player's PlayerPostProcess chain (Activate, +1072, is the inverse).
void AHuxleyPlayerController::DeactivatePostProcess(UPostProcessChain* Chain)
{
	ULocalPlayer* LP = Cast<ULocalPlayer>(Player);	// 0x10B14FF0
	if (LP && Chain)
	{
		UPostProcessChain* PlayerChain = LP->PlayerPostProcess;	// 3240: ULocalPlayer+0x80 (the 490 header has it at +0x88)
		if (PlayerChain)
		{
			for (INT i = 0; i < Chain->Effects.Num(); i++)
			{
				PlayerChain->Effects.RemoveItem(Chain->Effects(i));
			}
		}
	}
}

// 0x1116F300 [AHuxleyPlayerController::ServerAdmin]  vtbl +1076   (.uc: native reliable server event ServerAdmin(string CommandLine))
//   Admin-only: runs the command line through ConsoleCommand (output to the log), then through the CheatManager.
//   Gate is bit 0 of the flag word at +0x208 of the object at this+0x1C8 (PlayerReplicationInfo; APlayerReplicationInfo::bAdmin).
//   Exec's Executor argument is this+0x1C4 (Pawn in 3240; the 490 header has Pawn at +0x1C0 / PRI at +0x1C4).
//   0x10BB9F10(&Result, &CommandLine, 1) with ecx = this is APlayerController::ConsoleCommand(Command, bWriteToLog=TRUE):
//   FStringOutputDevice, one line at a time through GEngine->Exec into GLog, and since bWriteToLog the returned string is
//   empty (destroyed unused).
void AHuxleyPlayerController::ServerAdmin(const FString& CommandLine)
{
	if (PlayerReplicationInfo && PlayerReplicationInfo->bAdmin)
	{
		// GEngine+0x2AC -> +0x68 (UGameEngine::GameViewport->ViewportConsole). No cast check in the exe.
		UConsole* Console = (GEngine && ((UGameEngine*)GEngine)->GameViewport) ? ((UGameEngine*)GEngine)->GameViewport->ViewportConsole : NULL;
		FConsoleOutputDevice StrOut(Console);

		AActor::ConsoleCommand(CommandLine, TRUE);		// 0x10BB9F10 = AActor::ConsoleCommand, called NON-virtually (GEngine->Exec).
		// The PlayerController override (0x10BDE040) would route back through UHuxleyLocalPlayer::Exec -> ServerAdmin: endless recursion.
		if (CheatManager)	// this+1052 (0x41C)
		{
#if RECOMP_ENGINE_3240
			// vtbl +272 = slot 68 (last UObject slot in 3240) = UObject::ScriptConsoleExec(Cmd, Ar, Executor) (this tree's name)
			CheatManager->ScriptConsoleExec(*CommandLine, StrOut, Pawn);
#endif
		}
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyActorFactoryMover  (vtable 0x11F64184, super UActorFactoryDynamicSM)
-----------------------------------------------------------------------------*/

// 0x1116E8C0 [UHuxleyActorFactoryMover::CreateActor]  vtbl +276
//   virtual AActor* CreateActor(const FVector* Location, const FRotator* Rotation, const USeqAct_ActorFactory* Data)
//   After placing the mover, if bCreateKismetEvent and the actor supports EventClass, creates a Kismet sub-sequence
//   named after the actor in the level's game sequence and puts one event of EventClass (Originator = the actor) in it.
//   bCreateKismetEvent = bit 0 of the flag word at +0x84, EventClass = +0x88 (matches the header).
#if RECOMP_PENDING_DECLS
AActor* UHuxleyActorFactoryMover::CreateActor(const FVector* const Location,
	const FRotator* const Rotation, const USeqAct_ActorFactory* const ActorFactoryData)
{
	AActor* NewActor = UActorFactoryDynamicSM::CreateActor(Location, Rotation, ActorFactoryData);	// 0x10E73960 -> super
	if (bCreateKismetEvent && NewActor)
	{
		// AActor::SupportedEvents (+0x170 in 3240) contains EventClass ?
		if (NewActor->SupportedEvents.FindItemIndex(EventClass) != INDEX_NONE)
		{
			USequence* GameSequence = GWorld->GetGameSequence();	// 0x10ACF890 (UnWorld.cpp:2789 check on OwnerLevel)
			if (GameSequence)
			{
				GameSequence->Modify();

				USequence* NewSequence = ConstructObject<USequence>(USequence::StaticClass(), GameSequence,
					NewActor->GetFName(), RF_Transactional);
				NewSequence->ParentSequence = GameSequence;		// +0x4C
				GameSequence->SequenceObjects.AddItem(NewSequence);
				NewSequence->ObjName = NewSequence->GetName();		// +0x58
				NewSequence->OnCreated();				// vtbl +300
				NewSequence->Modify();					// vtbl +24

				USequenceEvent* NewEvent = ConstructObject<USequenceEvent>(EventClass, NewSequence, NAME_None,
					RF_Transactional);
				NewEvent->ObjName = FString::Printf(TEXT("%s %s"), *NewActor->GetName(), *NewEvent->ObjName);
				NewEvent->Originator = NewActor;			// +0xD0
				NewEvent->ParentSequence = NewSequence;
				NewSequence->SequenceObjects.AddItem(NewEvent);
				NewEvent->OnCreated();
				NewEvent->Modify();
			}
		}
	}
	return NewActor;
}
#endif	// RECOMP_PENDING_DECLS

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UInterpTrackCaption  (primary vtable 0x11F75DBC; keys are FCaptionTrackKey, 32 bytes)
	Texts is at +0x60 and LocalizationSection at +0x6C (matches the exe; InterpTrack is 96 bytes in the headers).
-----------------------------------------------------------------------------*/

// 0x1116F560 [UInterpTrackCaption::DuplicateKeyframe]  vtbl +304
//   virtual INT DuplicateKeyframe(INT KeyIndex, FLOAT NewKeyTime)
INT UInterpTrackCaption::DuplicateKeyframe(INT KeyIndex, FLOAT NewKeyTime)
{
	if (KeyIndex < 0 || KeyIndex >= Texts.Num())
	{
		return INDEX_NONE;
	}

	FCaptionTrackKey NewKey = Texts(KeyIndex);
	NewKey.Time = NewKeyTime;

	INT i = 0;
	for (; i < Texts.Num() && Texts(i).Time < NewKeyTime; i++);
	Texts.InsertZeroed(i);
	Texts(i) = NewKey;
	return i;
}

// 0x1116F6C0 [UInterpTrackCaption::AddKeyframe]  vtbl +288
//   virtual INT AddKeyframe(FLOAT Time, UInterpTrackInst* TrInst)   (TrInst unused)
INT UInterpTrackCaption::AddKeyframe(FLOAT Time, UInterpTrackInst* TrInst)
{
	FCaptionTrackKey NewKey;
	appMemzero(&NewKey, sizeof(NewKey));
	NewKey.Time = Time;

	INT i = 0;
	for (; i < Texts.Num() && Texts(i).Time < Time; i++);
	Texts.InsertZeroed(i);
	Texts(i) = NewKey;
	return i;
}

// 0x1116F800 [UInterpTrackCaption::GetClosestSnapPosition]  vtbl +308
//   virtual UBOOL GetClosestSnapPosition(FLOAT InPosition, TArray<INT>& IgnoreKeys, FLOAT& OutPosition)
UBOOL UInterpTrackCaption::GetClosestSnapPosition(FLOAT InPosition,
	TArray<INT>& IgnoreKeys, FLOAT& OutPosition)
{
	if (Texts.Num() == 0)
	{
		return FALSE;
	}

	UBOOL bFoundSnap = FALSE;
	FLOAT ClosestSnap = 0.f;
	FLOAT ClosestDist = BIG_NUMBER;
	for (INT i = 0; i < Texts.Num(); i++)
	{
		if (IgnoreKeys.FindItemIndex(i) == INDEX_NONE)
		{
			const FLOAT StartTime = Texts(i).Time;
			FLOAT EndTime = StartTime + Texts(i).Duration;
			if (i < Texts.Num() - 1 && IgnoreKeys.FindItemIndex(i + 1) == INDEX_NONE)
			{
				EndTime = Min<FLOAT>(EndTime, Texts(i + 1).Time);
			}

			FLOAT Dist = Abs(StartTime - InPosition);
			if (ClosestDist > Dist)
			{
				ClosestSnap = StartTime;
				ClosestDist = Dist;
				bFoundSnap = TRUE;
			}
			Dist = Abs(EndTime - InPosition);
			if (ClosestDist > Dist)
			{
				ClosestSnap = EndTime;
				ClosestDist = Dist;
				bFoundSnap = TRUE;
			}
		}
	}
	OutPosition = ClosestSnap;
	return bFoundSnap;
}

// 0x1116F990 [UInterpTrackCaption::GetLocalizedTextAtTime]  non-virtual (name is mine)
//   Returns the (lazily localized) caption active at Time, or a static empty string. LocalizedText is the transient
//   half of the key; it is filled on first use from Dialogue.int: Localize(<LocalizationSection or "Caption">, Text, "Dialogue").
const FString& UInterpTrackCaption::GetLocalizedTextAtTime(FLOAT Time)
{
	static FString EmptyString;		// 0x123F0420, destroyed with atexit(0x11C9D650)

	INT KeyIdx = INDEX_NONE;
	for (INT i = 0; i < Texts.Num(); i++)
	{
		if (Time < Texts(i).Time)
		{
			break;
		}
		if (Texts(i).Time + Texts(i).Duration >= Time)
		{
			KeyIdx = i;
		}
	}
	if (KeyIdx == INDEX_NONE)
	{
		return EmptyString;
	}

	FCaptionTrackKey& Key = Texts(KeyIdx);
	if (appStricmp(*Key.LocalizedText, TEXT("")) == 0)
	{
		const FString Section = (LocalizationSection != NAME_None) ? LocalizationSection.ToString() : FString(TEXT("Caption"));
		Key.LocalizedText = Localize(*Section, *Key.Text, TEXT("Dialogue"));	// 0x10972860
	}
	return Key.LocalizedText;
}

// 0x1116FBA0 [UInterpTrackCaption::PreviewUpdateTrack]  vtbl +320
//   virtual void PreviewUpdateTrack(FLOAT NewPosition, UInterpTrackInst* TrInst)
//   Editor preview = UpdateTrack (vtbl +324) with bJump = "the owning matinee is not playing".
void UInterpTrackCaption::PreviewUpdateTrack(FLOAT NewPosition, UInterpTrackInst* TrInst)
{
	UInterpGroupInst* GrInst = CastChecked<UInterpGroupInst>(TrInst->GetOuter());		// 0x10DFDFF0
	USeqAct_Interp* Seq = CastChecked<USeqAct_Interp>(GrInst->GetOuter());			// 0x10E08B80
	UpdateTrack(NewPosition, TrInst, !Seq->bIsPlaying);	// flag word +0x118, bit 0
}

// 0x1116FBF0 [UInterpTrackCaption::DrawTrack]  vtbl +344
//   virtual void DrawTrack(FCanvas* Canvas, INT TrackIndex, INT TrackWidth, INT TrackHeight, FLOAT StartTime,
//                          FLOAT PixelsPerSec, TArray<FInterpEdSelKey>& SelectedKeys)
//   Matinee strip: one box per key from Time to min(Time+Duration, next key), orange outline when selected, then the
//   base class draws, then each key's Text next to its left edge, each registered as a keypoint hit proxy.
void UInterpTrackCaption::DrawTrack(FCanvas* Canvas, INT TrackIndex, INT TrackWidth,
	INT TrackHeight, FLOAT StartTime, FLOAT PixelsPerSec, TArray<FInterpEdSelKey>& SelectedKeys)
{
	static const FColor SelectedKeyColor(255, 128, 0, 255);		// function statics at 0x123F0434 / 0x123F0430
	static const FColor TextColor(225, 225, 225, 255);

	UInterpGroup* Group = CastChecked<UInterpGroup>(GetOuter());		// 0x10E01EF0
	CastChecked<UInterpData>(Group->GetOuter());					// 0x10E01CA0 (result unused)

	const UBOOL bHitTesting = Canvas->IsHitTesting();				// *(Canvas+36) != 0
	const FLOAT BoxHeight = (FLOAT)TrackHeight - 10.f;

	for (INT i = 0; i < Texts.Num(); i++)
	{
		const FLOAT KeyStart = Texts(i).Time;
		FLOAT KeyEnd = Texts(i).Time + Texts(i).Duration;
		if (i < Texts.Num() - 1 && KeyEnd >= Texts(i + 1).Time)
		{
			KeyEnd = Texts(i + 1).Time;
		}

		const INT StartPx = appTrunc((KeyStart - StartTime) * PixelsPerSec);
		const INT EndPx = appTrunc(PixelsPerSec * (KeyEnd - StartTime));

		UBOOL bSelected = FALSE;
		for (INT s = 0; s < SelectedKeys.Num() && !bSelected; s++)
		{
			if (SelectedKeys(s).Group == Group && SelectedKeys(s).TrackIndex == TrackIndex && SelectedKeys(s).KeyIndex == i)
			{
				bSelected = TRUE;
			}
		}
		const FColor OutlineColor = bSelected ? SelectedKeyColor : FColor(0, 0, 0, 255);

		DrawTile(Canvas, (FLOAT)StartPx, 5.f, (FLOAT)(EndPx - StartPx + 1), (FLOAT)appTrunc(BoxHeight),
			0.f, 0.f, 1.f, 1.f, FLinearColor(OutlineColor));
		DrawTile(Canvas, (FLOAT)(StartPx + 1), 6.f, (FLOAT)(EndPx - StartPx - 1), (FLOAT)(appTrunc(BoxHeight) - 2),
			0.f, 0.f, 1.f, 1.f, FLinearColor(FColor(0, 200, 100, 255)));
	}

	UInterpTrack::DrawTrack(Canvas, TrackIndex, TrackWidth, TrackHeight, StartTime, PixelsPerSec, SelectedKeys);	// 0x11063470

	for (INT i = 0; i < Texts.Num(); i++)
	{
		const INT KeyPx = appTrunc((Texts(i).Time - StartTime) * PixelsPerSec);
		const FString Text = Texts(i).Text;

		INT XL, YL;
		StringSize(GEngine->SmallFont, XL, YL, *Text);	// GEngine+0x58 (UNK_UEngine[16], the UEngine data starts at +0x48 after the FExec vptr) = SmallFont: TinyFont +0x48, TinyFontName +0x4C, SmallFont +0x58
		if (bHitTesting)
		{
			Canvas->SetHitProxy(new HInterpTrackKeypointProxy(Group, TrackIndex, i));
		}
		DrawString(Canvas, (FLOAT)(KeyPx + 2), (FLOAT)(TrackHeight - YL - 5), *Text, GEngine->SmallFont,
			FLinearColor(TextColor));
		if (bHitTesting)
		{
			Canvas->SetHitProxy(NULL);
		}
	}
}

/*-----------------------------------------------------------------------------
	UInterpTrackInstCaption / UInterpTrackInstStation  (sizeof 72; vtables 0x11F6309C / 0x11F631C4)
-----------------------------------------------------------------------------*/

// 0x11170150 [UInterpTrackInstCaption::InitTrackInst]  vtbl +284
// 0x11170E90 [UInterpTrackInstStation::InitTrackInst]  vtbl +284   (byte-identical body, different class)
//   virtual void InitTrackInst(UInterpTrack* Track)   (Track unused)
//   The two casts are the debug-checked outer chain InterpTrackInst -> InterpGroupInst -> SeqAct_Interp; results are
//   discarded (the casts survive because CastChecked can appErrorf). LastUpdatePosition (+0x44) = -1.0f (0xBF800000).
void UInterpTrackInstCaption::InitTrackInst(UInterpTrack* Track)
{
	UInterpGroupInst* GrInst = CastChecked<UInterpGroupInst>(GetOuter());
	CastChecked<USeqAct_Interp>(GrInst->GetOuter());
	LastUpdatePosition = -1.f;
}

void UInterpTrackInstStation::InitTrackInst(UInterpTrack* Track)
{
	UInterpGroupInst* GrInst = CastChecked<UInterpGroupInst>(GetOuter());
	CastChecked<USeqAct_Interp>(GrInst->GetOuter());
	LastUpdatePosition = -1.f;
}

/*-----------------------------------------------------------------------------
	UInterpTrackStation  (primary vtable 0x11F75F9C; keys are FStationTrackKey, 36 bytes)
	Same shape as UInterpTrackCaption; only the key stride, the unused bBackwardRun bit and the localization
	package ("HuxleyGame" instead of "Dialogue") differ.
-----------------------------------------------------------------------------*/

// 0x11170310 [UInterpTrackStation::DuplicateKeyframe]  vtbl +304
INT UInterpTrackStation::DuplicateKeyframe(INT KeyIndex, FLOAT NewKeyTime)
{
	if (KeyIndex < 0 || KeyIndex >= Stations.Num())
	{
		return INDEX_NONE;
	}

	FStationTrackKey NewKey = Stations(KeyIndex);
	NewKey.Time = NewKeyTime;

	INT i = 0;
	for (; i < Stations.Num() && Stations(i).Time < NewKeyTime; i++);
	Stations.InsertZeroed(i);
	Stations(i) = NewKey;
	return i;
}

// 0x11170470 [UInterpTrackStation::AddKeyframe]  vtbl +288
INT UInterpTrackStation::AddKeyframe(FLOAT Time, UInterpTrackInst* TrInst)
{
	FStationTrackKey NewKey;
	appMemzero(&NewKey, sizeof(NewKey));
	NewKey.Time = Time;

	INT i = 0;
	for (; i < Stations.Num() && Stations(i).Time < Time; i++);
	Stations.InsertZeroed(i);
	Stations(i) = NewKey;
	return i;
}

// 0x111705C0 [UInterpTrackStation::GetClosestSnapPosition]  vtbl +308
UBOOL UInterpTrackStation::GetClosestSnapPosition(FLOAT InPosition,
	TArray<INT>& IgnoreKeys, FLOAT& OutPosition)
{
	if (Stations.Num() == 0)
	{
		return FALSE;
	}

	UBOOL bFoundSnap = FALSE;
	FLOAT ClosestSnap = 0.f;
	FLOAT ClosestDist = BIG_NUMBER;
	for (INT i = 0; i < Stations.Num(); i++)
	{
		if (IgnoreKeys.FindItemIndex(i) == INDEX_NONE)
		{
			const FLOAT StartTime = Stations(i).Time;
			FLOAT EndTime = StartTime + Stations(i).Duration;
			if (i < Stations.Num() - 1 && IgnoreKeys.FindItemIndex(i + 1) == INDEX_NONE)
			{
				EndTime = Min<FLOAT>(EndTime, Stations(i + 1).Time);
			}

			FLOAT Dist = Abs(StartTime - InPosition);
			if (ClosestDist > Dist)
			{
				ClosestSnap = StartTime;
				ClosestDist = Dist;
				bFoundSnap = TRUE;
			}
			Dist = Abs(EndTime - InPosition);
			if (ClosestDist > Dist)
			{
				ClosestSnap = EndTime;
				ClosestDist = Dist;
				bFoundSnap = TRUE;
			}
		}
	}
	OutPosition = ClosestSnap;
	return bFoundSnap;
}

// 0x11170750 [UInterpTrackStation::GetStationKeyAtTime]  non-virtual (name is mine)
//   Returns the key active at Time (NULL if none), filling LocalizedText on first use: with a LocalizationSection the
//   text is Localize(Section, Text, "HuxleyGame"), otherwise LocalizedText = Text.
FStationTrackKey* UInterpTrackStation::GetStationKeyAtTime(FLOAT Time)
{
	INT KeyIdx = INDEX_NONE;
	for (INT i = 0; i < Stations.Num(); i++)
	{
		if (Time < Stations(i).Time)
		{
			break;
		}
		if (Stations(i).Time + Stations(i).Duration >= Time)
		{
			KeyIdx = i;
		}
	}
	if (KeyIdx == INDEX_NONE)
	{
		return NULL;
	}

	FStationTrackKey& Key = Stations(KeyIdx);
	if (appStricmp(*Key.LocalizedText, TEXT("")) == 0)
	{
		if (LocalizationSection != NAME_None)
		{
			Key.LocalizedText = Localize(*LocalizationSection.ToString(), *Key.Text, TEXT("HuxleyGame"));
		}
		else
		{
			Key.LocalizedText = Key.Text;
		}
	}
	return &Key;
}

// 0x11170930 [UInterpTrackStation::DrawTrack]  vtbl +344   (identical to UInterpTrackCaption::DrawTrack except the 36-byte stride)
void UInterpTrackStation::DrawTrack(FCanvas* Canvas, INT TrackIndex, INT TrackWidth,
	INT TrackHeight, FLOAT StartTime, FLOAT PixelsPerSec, TArray<FInterpEdSelKey>& SelectedKeys)
{
	static const FColor SelectedKeyColor(255, 128, 0, 255);		// function statics at 0x123F0440 / 0x123F043C
	static const FColor TextColor(225, 225, 225, 255);

	UInterpGroup* Group = CastChecked<UInterpGroup>(GetOuter());
	CastChecked<UInterpData>(Group->GetOuter());

	const UBOOL bHitTesting = Canvas->IsHitTesting();
	const FLOAT BoxHeight = (FLOAT)TrackHeight - 10.f;

	for (INT i = 0; i < Stations.Num(); i++)
	{
		const FLOAT KeyStart = Stations(i).Time;
		FLOAT KeyEnd = Stations(i).Time + Stations(i).Duration;
		if (i < Stations.Num() - 1 && KeyEnd >= Stations(i + 1).Time)
		{
			KeyEnd = Stations(i + 1).Time;
		}

		const INT StartPx = appTrunc((KeyStart - StartTime) * PixelsPerSec);
		const INT EndPx = appTrunc(PixelsPerSec * (KeyEnd - StartTime));

		UBOOL bSelected = FALSE;
		for (INT s = 0; s < SelectedKeys.Num() && !bSelected; s++)
		{
			if (SelectedKeys(s).Group == Group && SelectedKeys(s).TrackIndex == TrackIndex && SelectedKeys(s).KeyIndex == i)
			{
				bSelected = TRUE;
			}
		}
		const FColor OutlineColor = bSelected ? SelectedKeyColor : FColor(0, 0, 0, 255);

		DrawTile(Canvas, (FLOAT)StartPx, 5.f, (FLOAT)(EndPx - StartPx + 1), (FLOAT)appTrunc(BoxHeight),
			0.f, 0.f, 1.f, 1.f, FLinearColor(OutlineColor));
		DrawTile(Canvas, (FLOAT)(StartPx + 1), 6.f, (FLOAT)(EndPx - StartPx - 1), (FLOAT)(appTrunc(BoxHeight) - 2),
			0.f, 0.f, 1.f, 1.f, FLinearColor(FColor(0, 200, 100, 255)));
	}

	UInterpTrack::DrawTrack(Canvas, TrackIndex, TrackWidth, TrackHeight, StartTime, PixelsPerSec, SelectedKeys);

	for (INT i = 0; i < Stations.Num(); i++)
	{
		const INT KeyPx = appTrunc((Stations(i).Time - StartTime) * PixelsPerSec);
		const FString Text = Stations(i).Text;

		INT XL, YL;
		StringSize(GEngine->SmallFont, XL, YL, *Text);
		if (bHitTesting)
		{
			Canvas->SetHitProxy(new HInterpTrackKeypointProxy(Group, TrackIndex, i));
		}
		DrawString(Canvas, (FLOAT)(KeyPx + 2), (FLOAT)(TrackHeight - YL - 5), *Text, GEngine->SmallFont,
			FLinearColor(TextColor));
		if (bHitTesting)
		{
			Canvas->SetHitProxy(NULL);
		}
	}
}

#endif	// RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	FArchiveObjectReferenceChanger  (local class of the engine's CloneSequence(); vtable 0x11F63324)
	Not Huxley code, but the compiler placed it in this region.
-----------------------------------------------------------------------------*/

// 0x11170EC0 [FArchiveObjectReferenceChanger::operator<<(UObject*&)]  vtbl +24 (slot 6 of the FArchive vtable), retn 4, returns *this
//   Members (types.h): ReplacementMap* +0x74 (a pointer: disasm loads ecx = [this+0x74]), SearchOuter +0x78, SerializedObjects +0x7C.
//     replace Obj through the map (0x1115FC20 = TMap::FindRef: hash = Obj->Index at +4, 12-byte pairs, returns the value or 0),
//     then, if Obj lives (transitively) inside SearchOuter (or SearchOuter is NULL), serialize it once
//     (0x109DFD70 = ContainsItem, 0x10982D30 = AddItem, vtbl +48 = UObject::Serialize).
FArchive& FArchiveObjectReferenceChanger::operator<<(UObject*& Obj)
{
	if (Obj == NULL)
	{
		return *this;
	}
	UObject* Replacement = ReplacementMap->FindRef(Obj);
	if (Replacement)
	{
		Obj = Replacement;
	}

	UBOOL bInSearchOuter = FALSE;
	for (UObject* Outer = Obj->GetOuter(); Outer; Outer = Outer->GetOuter())
	{
		if (Outer == SearchOuter)
		{
			bInSearchOuter = TRUE;
			break;
		}
	}
	if (bInSearchOuter || SearchOuter == NULL)
	{
		if (SerializedObjects.FindItemIndex(Obj) == INDEX_NONE)
		{
			SerializedObjects.AddItem(Obj);
			Obj->Serialize(*this);
		}
	}
	return *this;
}

// Layout checks against the retail exe (IDA HuxleyMMOGame_2010-06-21).
template<int Ours, int Exe> struct HxGameCLayoutIs { static_assert(Ours == Exe, "layout differs from the exe"); };
template struct HxGameCLayoutIs<sizeof(FArchive), 0x74>;  // exe: Link/Writer members start at +116
template struct HxGameCLayoutIs<STRUCT_OFFSET(FArchiveObjectReferenceChanger, ReplacementMap), 0x74>;  // CloneSequence 0x11176170
template struct HxGameCLayoutIs<STRUCT_OFFSET(FArchiveObjectReferenceChanger, SearchOuter), 0x78>;
template struct HxGameCLayoutIs<STRUCT_OFFSET(FArchiveObjectReferenceChanger, SerializedObjects), 0x7C>;
template struct HxGameCLayoutIs<sizeof(FArchiveObjectReferenceChanger), 0x88>;  // stack object of 136 bytes in 0x11176170
