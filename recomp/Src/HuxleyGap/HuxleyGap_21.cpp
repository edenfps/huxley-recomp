// HuxleyGap_21.cpp - unattributed functions idx 1736-1805 of decomp/huxleygap.tags.tsv (0x1124AAA0 .. 0x1124F730,
// huxleygap.c lines 38277-40071). See HuxleyGap_21.NOTES.md for the 70-function table.
//
// The slice is a mix. 25 functions are real Huxley code, written below by original source file:
//   uhuxleyuicomp_drawstringeditboxmultiline.cpp   UHuxleyUIEditBoxMultiline::ProcessControlChar (Up / Down arrow in a multi-line box)
//                                                  and its three line-search helpers
//   huxleyvehicle.cpp                              AHuxleyVehicle_TrackTurretBase (PostNetReceiveBase, TickSpecial, empty physRigidBody) and
//                                                  AHuxleyVehicleFactory_TrackTurretBase (UpdateTurretMovement, TurretDeathReset, ResetTurret,
//                                                  ForceTurretStop, physInterpolating)
//   huxleysequence.cpp                             PlayMovie::DeActivated, StartAnimation::Activated, MMOUserAction::Activated / UpdateOp /
//                                                  empty slot 95, ActivateSpawnPool::UpdateOp, SetUISceneClientSize::UpdateViewport,
//                                                  SeqEvent_Used::RegisterEvent
// The rest (IMPLEMENT_CLASS pieces, deleting dtors, a Cast<>, event wrappers that HuxleyRegistrants.cpp already defines, MSVC
// std::vector helpers, one ctor already written in HuxleyMisc_04, return-this stubs) is only listed in the NOTES.
//
// Everything that needs a declaration the generated headers lack (HuxleyGap_21.decls) sits inside RECOMP_PENDING_DECLS.
// Engine routines the 490 reference headers do not match are called through the __fastcall free externs (ecx = this, edx unused)
// used by the HuxleyUI slices; nothing is linked.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// 64BIT: a raw call through vtable slot (Offset is the 32-bit byte offset, so Offset / 4 is the slot number)
#define HX_VSLOT(Obj, Offset)	((*(void***)(Obj))[(Offset) / 4])

#if RECOMP_PENDING_DECLS

/*-----------------------------------------------------------------------------
	UHuxleyUIEditBoxMultiline  (uhuxleyuicomp_drawstringeditboxmultiline.cpp)
-----------------------------------------------------------------------------*/

// UUIComp_DrawStringEditbox members (3240 behaviour; same externs as HuxleyUI_04 / HuxleyMisc_03)
extern UBOOL __fastcall HxEditComp_SetCaretPosition(UUIComp_DrawStringEditbox* Comp, void* Edx, INT NewCaretPosition, UBOOL bExtendSelection);	// 0x10D5AE80
// FName globals (exe 0x123DC2C0 / 0x123DC2C8; names verified by HuxleyUI_04)
extern FName HxUIKey_MoveCursorUp;			// 0x123DC2C0
extern FName HxUIKey_MoveCursorDown;		// 0x123DC2C8

// 0x1124B1C0 [UHuxleyUIEditBoxMultiline, non-virtual __thiscall helper (this unused), retn 0x10: FString by value + Position]
//   (name is a guess) Index of the line feed that starts the line holding Position: the last index in [1, Position] whose character is
//   10, or -1 (index 0 is never tested, and a Position <= 0 searches nothing). Position == Len is allowed: the terminator is read first.
INT UHuxleyUIEditBoxMultiline::FindLineBreakBefore(const FString& Text, INT Position) const
{
	INT Result = -1;
	if (Position > 0)
	{
		const TCHAR* Data = *Text;
		INT Index = Position;
		while (Data[Index] != 10)
		{
			if (--Index <= 0)
			{
				return Result;
			}
		}
		Result = Index;
	}
	return Result;
}

// 0x1124B250 [UHuxleyUIEditBoxMultiline, non-virtual __thiscall helper, retn 0x14: FString by value + Caret + Column]
//   (name is a guess) Caret position one line up: Column + the index of the line feed that precedes the line before the caret's line.
//   Column is passed in by the caller as Caret - LineBreak, i.e. 1-based (it counts the line feed itself).
//   QUIRK: when the previous line is the first line of the text there is no earlier line feed, so the base is 0 and the result is
//   Column (one more than the caret's own 0-based column) instead of Column - 1.
INT UHuxleyUIEditBoxMultiline::GetCaretPositionOnPreviousLine(const FString& Text, INT Caret, INT Column) const
{
	const INT LineBreak = FindLineBreakBefore(Text, Caret);			// 0x1124B1C0 on a second copy of the text
	if (LineBreak == -1)
	{
		return -1;
	}
	const TCHAR* Data = *Text;
	INT PreviousBreak = -1;
	INT Index = LineBreak - 1;
	if (Index > 0)
	{
		while (Data[Index] != 10)
		{
			if (--Index <= 0)
			{
				break;
			}
		}
		if (Index > 0)
		{
			PreviousBreak = Index;
		}
	}
	return Column + (PreviousBreak != -1 ? PreviousBreak : 0);
}

// 0x1124B370 [UHuxleyUIEditBoxMultiline, non-virtual __thiscall helper, retn 0x14: FString by value + Caret + Offset]
//   (name is a guess) Caret position one line down. The caller passes Offset = LineBreak - Caret, which is <= 0 (minus the 1-based
//   column), and the result is NextBreak + Offset where NextBreak is the first line feed after the caret's line start.
//   QUIRK: that is NextBreak MINUS the column, not plus it (the up-arrow path adds), so Down does not keep the column.
//   On the last line (no further line feed) the result is Len - (distance from Caret to the end / next line feed) = Caret itself
//   unless a line feed sits at or after the caret (then Len - distance).
INT UHuxleyUIEditBoxMultiline::GetCaretPositionOnNextLine(const FString& Text, INT Caret, INT Offset) const
{
	const INT LineBreak = FindLineBreakBefore(Text, Caret);			// 0x1124B1C0 on a second copy of the text
	if (LineBreak == -1)
	{
		return -1;
	}
	const TCHAR* Data = *Text;
	const INT Len = Text.Len();
	INT NextBreak = LineBreak + 1;
	if (NextBreak < Len)
	{
		while (Data[NextBreak] != 10)
		{
			if (++NextBreak >= Len)
			{
				NextBreak = -1;
				break;
			}
		}
	}
	else
	{
		NextBreak = -1;
	}
	if (NextBreak == -1)
	{
		// no further line feed: scan from the caret to the next line feed or the end
		INT Index = Caret;
		while (Index < Len)
		{
			if (Data[Index] == 10)
			{
				break;
			}
			Index++;
		}
		const INT Distance = Index - Caret;
		return Len - Distance;
	}
	return Offset + NextBreak;
}

// 0x1124B4B0 [UHuxleyUIEditBoxMultiline vtable +728, slot 182 = UHuxleyUIEditBox::ProcessControlChar (Super 0x111E85F0)]   retn 4
//   Up / Down arrows in a multi-line box move the caret by text structure (line feeds) instead of by pixel position as the base class
//   does. Only for key press and repeat events (the exe tests EventType != 1 and != 3, the released and double-click values) and
//   only with a string component. Everything else goes to the base.
//   Up: not on the first line (LineBreak <= 0 does nothing), the target is on the previous line at the same column; a target <= 0
//   does nothing. Down: see GetCaretPositionOnNextLine (QUIRK, column not kept). Both return TRUE even when the caret did not move.
//   The extend-selection flag is the result of vtable +204 (slot 51) on this, called with no arguments; its name is not known
//   (the base class uses IsHoldingShift(PlayerIndex), slot 80 +320, for the same purpose).
UBOOL UHuxleyUIEditBoxMultiline::ProcessControlChar(const FSubscribedInputEventParameters& EventParms)
{
	if (StringRenderComponent
		&& EventParms.EventType != IE_Released		// 1
		&& EventParms.EventType != IE_DoubleClick)	// 3
	{
		if (EventParms.InputAliasName == HxUIKey_MoveCursorUp)
		{
			const INT Caret = StringRenderComponent->StringCaret.CaretPosition;		// +0x1C0
			FString DisplayText;
			DisplayText = StringRenderComponent->GetDisplayString();	// 0x10D53D70
			const INT LineBreak = FindLineBreakBefore(DisplayText, Caret);			// 0x1124B1C0
			if (LineBreak <= 0)
			{
				return TRUE;
			}
			FString DisplayText2;
			DisplayText2 = StringRenderComponent->GetDisplayString();
			const INT NewCaret = GetCaretPositionOnPreviousLine(DisplayText2, Caret, Caret - LineBreak);		// 0x1124B250
			if (NewCaret <= 0)
			{
				return TRUE;
			}
			const UBOOL bExtend = IsSelected();	// vtable +204, slot 51
			HxEditComp_SetCaretPosition(StringRenderComponent, NULL, NewCaret, bExtend);
			return TRUE;
		}
		if (EventParms.InputAliasName == HxUIKey_MoveCursorDown)
		{
			const INT Caret = StringRenderComponent->StringCaret.CaretPosition;
			FString DisplayText;
			DisplayText = StringRenderComponent->GetDisplayString();
			const INT LineBreak = FindLineBreakBefore(DisplayText, Caret);
			if (LineBreak <= 0)
			{
				return TRUE;
			}
			FString DisplayText2;
			DisplayText2 = StringRenderComponent->GetDisplayString();
			const INT NewCaret = GetCaretPositionOnNextLine(DisplayText2, Caret, LineBreak - Caret);		// 0x1124B370
			if (NewCaret <= 0)
			{
				return TRUE;
			}
			const UBOOL bExtend = IsSelected();
			HxEditComp_SetCaretPosition(StringRenderComponent, NULL, NewCaret, bExtend);
			return TRUE;
		}
	}
	return UHuxleyUIEditBox::ProcessControlChar(EventParms);		// 0x111E85F0
}

/*-----------------------------------------------------------------------------
	AHuxleyVehicle_TrackTurretBase  (huxleyvehicle.cpp; AHuxleySpawnPoolBase inherits all three)
-----------------------------------------------------------------------------*/

// 0x1124D930 [AHuxleyVehicle_TrackTurretBase vtable +564, slot 141 = AActor::physRigidBody (name from the AHuxleyPawn / CityTransport
// precedents; HuxleyVehicle_01.decls calls the same slot of AHuxleyVehicle "TickSpecial", which looks like a wrong name)]   retn 4
//   Empty: a turret is never moved by rigid-body physics.
void AHuxleyVehicle_TrackTurretBase::physRigidBody(FLOAT DeltaTime)
{
}

// 0x1124DAB0 [AHuxleyVehicle_TrackTurretBase vtable +396, slot 99 = AActor::PostNetReceiveBase]   retn 4
//   After the engine's rebasing (0x10B13710): when a new base arrived, the turret loses its relative offset (RelativeLocation and
//   RelativeRotation = 0) and is moved onto the base's location with no collision checks and as an attached move.
//   The exe reads Base after the engine call and does not test it (the engine call has just set it from NewBase).
void AHuxleyVehicle_TrackTurretBase::PostNetReceiveBase(AActor* NewBase)
{
	Super::PostNetReceiveBase(NewBase);		// 0x10B13710
	if (NewBase)
	{
		RelativeLocation = FVector(0.f, 0.f, 0.f);		// +0x134
		RelativeRotation = FRotator(0, 0, 0);			// +0x140
		GWorld->FarMoveActor(this, Base->Location, FALSE, TRUE, TRUE);		// 0x10B7C410: bTest 0, bNoCheck 1, bAttachedMove 1
	}
}

// 0x1124EC40 [AHuxleyVehicle_TrackTurretBase vtable +444, slot 111 = AActor::TickSpecial]   retn 4
//   Drives the turret's factory and the three move sounds. With a live turret (Health > 0) and a TrackTurretBase factory the factory's
//   UpdateTurretMovement gets the driver's Steering and Throttle (AVehicle +0x3D8 / +0x3DC); then the sounds follow the factory's
//   bInMotion edge: start -> Start and Loop play, Stop stops; stop -> Start and Loop stop, Stop plays. A dead turret or one without
//   such a factory stops all three and clears its own bInMotion. (0x10B081B0 = UAudioComponent::Play, 0x10B06140 = Stop, identified
//   by use: the no-factory branch stops all three with 0x10B06140.)
void AHuxleyVehicle_TrackTurretBase::TickSpecial(FLOAT DeltaSeconds)
{
	AHuxleyMultiVehicle::TickSpecial(DeltaSeconds);		// 0x11218CB0
	AHuxleyVehicleFactory_TrackTurretBase* Factory = Cast<AHuxleyVehicleFactory_TrackTurretBase>(ParentFactory);		// ParentFactory +0x608, Cast = 0x1124EBE0
	if (Health > 0 && Factory)		// Health +0x2B4
	{
		Factory->UpdateTurretMovement(Steering, Throttle);		// 0x1124DB40
		if (Factory->bInMotion)
		{
			if (!bInMotion)
			{
				if (TurretMoveStart)
				{
					TurretMoveStart->Play();
				}
				if (TurretMoveLoop)
				{
					TurretMoveLoop->Play();
				}
				if (TurretMoveStop)
				{
					TurretMoveStop->Stop();
				}
				bInMotion = TRUE;
			}
		}
		else if (bInMotion)
		{
			if (TurretMoveStart)
			{
				TurretMoveStart->Stop();
			}
			if (TurretMoveLoop)
			{
				TurretMoveLoop->Stop();
			}
			if (TurretMoveStop)
			{
				TurretMoveStop->Play();
			}
			bInMotion = FALSE;
		}
	}
	else
	{
		if (TurretMoveStart)
		{
			TurretMoveStart->Stop();
		}
		if (TurretMoveLoop)
		{
			TurretMoveLoop->Stop();
		}
		if (TurretMoveStop)
		{
			TurretMoveStop->Stop();
		}
		bInMotion = FALSE;
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyVehicleFactory_TrackTurretBase  (huxleyvehicle.cpp)
	The turret's rails are a matinee movement track on the factory: Matinee Position runs 0..InterpLength, InitialPosition is the
	0..1 resting point. FindInterpMoveTrack = AActor::FindInterpMoveTrack (0x10E08DD0, UnInterpolation.cpp).
-----------------------------------------------------------------------------*/

// 0x1124DB40 [AHuxleyVehicleFactory_TrackTurretBase, non-virtual __thiscall, retn 8]   (name is a guess; its only caller is the
// turret's TickSpecial 0x1124EC40, which passes the vehicle's Steering and Throttle)
//   While the child vehicle is driven (AVehicle::bDriving), turns the input into a matinee direction. Without input the matinee is
//   stopped and everything is reset. With input the matinee track is sampled 0.15 s behind and ahead of the current Position (clamped
//   to 0..InterpLength); the directions to those two points are compared with the turret's aim (WeaponRotation.Vector()):
//     - Throttle != 0 and the forward sample is in front of the aim (dot > 0): Throttle > 0 plays Forward (1), otherwise Reverse (2);
//     - Throttle != 0, forward sample not in front but the backward sample is: Throttle > 0 plays Reverse (2), otherwise Forward (1);
//     - otherwise (no throttle, or neither sample is in front of the aim): Steering decides, using the sign of the dot between the
//       forward sample direction and the aim's right axis: right-hand dot <= 0 -> Steering > 0 Forward (1), else Reverse (2);
//       dot > 0 -> Steering > 0 Reverse (2), else Forward (1).
//   A new direction is applied to the matinee (Play on the first move, ChangeDirection when the direction differs from LastMoveDir;
//   MovementModifier resets to 0 on a change), bInMotion is whether the matinee is inside (0, InterpLength), and the replicated
//   matinee actor is told through its Update event. LastMoveDir keeps the direction (0 = stopped).
//   QUIRK: on a direction change bReversePlayback is NOT rewritten (ChangeDirection flips it); only the first Play sets it.
//   x87/SSE notes: the exe normalises with the approximate reciprocal square root (FVector::SafeNormal in 3240); the 0.15 offset is a
//   double constant (0x11CC8A28); the dots are summed z-last in the exe, which can differ from operator| in the last bit.
void AHuxleyVehicleFactory_TrackTurretBase::UpdateTurretMovement(FLOAT Steering, FLOAT Throttle)
{
	if (!ChildVehicle || !ChildVehicle->bDriving)		// ChildVehicle +0x2A4, AVehicle::bDriving +0x3B8 bit 0
	{
		return;
	}
	UInterpTrackMove* MoveTrack;
	UInterpTrackInstMove* TrackInst;
	USeqAct_Interp* Seq;
	if (!FindInterpMoveTrack(&MoveTrack, &TrackInst, &Seq))		// 0x10E08DD0
	{
		return;
	}

	BYTE NewDirection;
	if (Steering != 0.f || Throttle != 0.f)
	{
		const FLOAT InterpLength = Seq->InterpData->InterpLength;		// +0x128 -> +0x94
		const FLOAT Position = Seq->Position;							// +0x110
		const FLOAT TimeBehind = Clamp<FLOAT>((FLOAT)((DOUBLE)Position - 0.15), 0.f, InterpLength);		// 0x10957360 = Clamp
		const FLOAT TimeAhead = Clamp<FLOAT>((FLOAT)((DOUBLE)Position + 0.15), 0.f, InterpLength);

		FVector LocationAhead;
		FVector LocationBehind;
		FRotator UnusedRotation;
		MoveTrack->GetLocationAtTime(TrackInst, TimeAhead, LocationAhead, UnusedRotation);		// vtable +376
		MoveTrack->GetLocationAtTime(TrackInst, TimeBehind, LocationBehind, UnusedRotation);

		const FVector Aim = ChildVehicle->WeaponRotation.Vector().SafeNormal();		// 0x10A1D7C0 = FRotator::Vector; WeaponRotation +0x670
		const FVector DirectionAhead = (LocationAhead - Location).SafeNormal();		// Location +0xEC
		const FLOAT DotAhead = DirectionAhead | Aim;
		const FVector DirectionBehind = (LocationBehind - Location).SafeNormal();

		UBOOL bUseSteering = (Throttle == 0.f);
		if (!bUseSteering)
		{
			if (DotAhead > 0.f)
			{
				NewDirection = (Throttle <= 0.f) ? 2 : 1;
			}
			else
			{
				const FLOAT DotBehind = DirectionBehind | Aim;
				if (DotBehind > 0.f)
				{
					NewDirection = (Throttle <= 0.f) ? 1 : 2;
				}
				else
				{
					bUseSteering = TRUE;
				}
			}
		}
		if (bUseSteering)
		{
			FRotationMatrix AimMatrix(ChildVehicle->WeaponRotation);		// 0x10957170, axes via 0x10BEC420
			const FVector Right = AimMatrix.GetAxis(1).SafeNormal();
			const FVector DirectionAheadAgain = (LocationAhead - Location).SafeNormal();
			const FLOAT DotRight = DirectionAheadAgain | Right;
			if (DotRight <= 0.f)
			{
				NewDirection = (Steering <= 0.f) ? 2 : 1;
			}
			else
			{
				NewDirection = (Steering <= 0.f) ? 1 : 2;
			}
		}

		if (LastMoveDir != 0)
		{
			if (LastMoveDir != NewDirection)
			{
				MovementModifier = 0.f;				// +0x2E0
				Seq->ChangeDirection();				// 0x10DEBAE0
			}
		}
		else
		{
			Seq->Play();							// 0x10E0B230
			Seq->bReversePlayback = (NewDirection == 2);	// bit 6 of +0x118
		}
		const FLOAT NewPosition = Seq->Position;
		bInMotion = (NewPosition > 0.f && Seq->InterpData->InterpLength > NewPosition);		// +0x2E4 bit 0
	}
	else
	{
		bInMotion = FALSE;
		NewDirection = 0;
		MovementModifier = 0.f;
		Seq->Stop();								// 0x10E075A0
	}

	if (Seq->ReplicatedActor)						// +0x13C
	{
		Seq->ReplicatedActor->eventUpdate();		// 0x10DEC340 (event wrapper, FindFunctionChecked "Update" + ProcessEvent)
	}
	LastMoveDir = NewDirection;						// +0x2CC
}

// 0x1124E470 [AHuxleyVehicleFactory_TrackTurretBase vtable +864, slot 216 = TurretDeathReset (script native)]
//   The turret died: stop the matinee if it plays and put it back to its resting point (InterpLength * InitialPosition), jumping.
void AHuxleyVehicleFactory_TrackTurretBase::TurretDeathReset()
{
	UInterpTrackMove* MoveTrack;
	UInterpTrackInstMove* TrackInst;
	USeqAct_Interp* Seq;
	if (FindInterpMoveTrack(&MoveTrack, &TrackInst, &Seq))		// 0x10E08DD0
	{
		if (Seq->bIsPlaying)
		{
			Seq->Stop();										// 0x10E075A0
		}
		Seq->SetPosition(Seq->InterpData->InterpLength * InitialPosition, TRUE);		// 0x10E05A40; InitialPosition +0x2D4
		if (Seq->ReplicatedActor)
		{
			Seq->ReplicatedActor->eventUpdate();				// 0x10DEC340 (inlined in the exe: FindFunctionChecked + ProcessEvent)
		}
	}
}

// 0x1124E510 [AHuxleyVehicleFactory_TrackTurretBase vtable +868, slot 217 = ResetTurret (script native)]
//   With a child vehicle and a matinee that is not playing: start it and, if its Position is beyond InitialPosition, reverse it.
//   QUIRK: Position (seconds, 0..InterpLength) is compared with InitialPosition (0..1) directly, without the InterpLength scale that
//   TurretDeathReset uses.
void AHuxleyVehicleFactory_TrackTurretBase::ResetTurret()
{
	UInterpTrackMove* MoveTrack;
	UInterpTrackInstMove* TrackInst;
	USeqAct_Interp* Seq;
	if (ChildVehicle && FindInterpMoveTrack(&MoveTrack, &TrackInst, &Seq) && !Seq->bIsPlaying)
	{
		Seq->Play();											// 0x10E0B230
		if (Seq->Position > InitialPosition)
		{
			Seq->ChangeDirection();								// 0x10DEBAE0
		}
		if (Seq->ReplicatedActor)
		{
			Seq->ReplicatedActor->eventUpdate();				// 0x10DEC340
		}
	}
}

// 0x1124E590 [AHuxleyVehicleFactory_TrackTurretBase vtable +872, slot 218 = ForceTurretStop (script native)]
//   A player entered a turret that is on its way back: stop the matinee where it is.
void AHuxleyVehicleFactory_TrackTurretBase::ForceTurretStop()
{
	UInterpTrackMove* MoveTrack;
	UInterpTrackInstMove* TrackInst;
	USeqAct_Interp* Seq;
	if (ChildVehicle && FindInterpMoveTrack(&MoveTrack, &TrackInst, &Seq))
	{
		if (Seq->bIsPlaying)
		{
			Seq->Stop();										// 0x10E075A0
		}
		if (Seq->ReplicatedActor)
		{
			Seq->ReplicatedActor->eventUpdate();				// 0x10DEC340
		}
	}
}

// 0x1124E5E0 [AHuxleyVehicleFactory_TrackTurretBase vtable +548, slot 137 = AActor::physInterpolating]   retn 4
//   Replaces the engine's matinee step (no Super call). Without a movement track Velocity is zeroed. Otherwise:
//   1. Turret reset guard: when the child vehicle is unoccupied (AVehicle::Driver == NULL) and the matinee plays, a Position within
//      DeltaTime of the resting point (InterpLength * InitialPosition) triggers TurretDeathReset (virtual +864).
//   2. The factory is moved to the track's location at the current matinee Position (rotation from the track unless
//      bIgnoreMatineeRotation keeps the current one) with GWorld->MoveActor; Velocity is set to (track location - location) / DeltaTime
//      first and then to the displacement that MoveActor really achieved / DeltaTime.
//   3. With a base: RelativeLocation / RelativeRotation = the factory's matrix times the inverse of the base's matrix
//      (FRotationTranslationMatrix 0x10A19A10, D3DXMatrixInverse 0x10957040, product 0x10956CE0, Rotator 0x10A1A610).
//   Divides by DeltaTime unguarded.
void AHuxleyVehicleFactory_TrackTurretBase::physInterpolating(FLOAT DeltaTime)
{
	UInterpTrackMove* MoveTrack;
	UInterpTrackInstMove* TrackInst;
	USeqAct_Interp* Seq;
	if (!FindInterpMoveTrack(&MoveTrack, &TrackInst, &Seq))		// 0x10E08DD0
	{
		Velocity = FVector(0.f, 0.f, 0.f);						// +0x104
		return;
	}

	const FLOAT RestingPosition = Seq->InterpData->InterpLength * InitialPosition;
	if (ChildVehicle && !ChildVehicle->Driver && Seq->bIsPlaying)		// AVehicle::Driver +0x3B4
	{
		const FLOAT CurrentPosition = Seq->Position;
		if (CurrentPosition > RestingPosition - DeltaTime && DeltaTime + RestingPosition > CurrentPosition)
		{
			TurretDeathReset();									// vtable +864
		}
	}

	const FVector OldLocation = Location;
	FVector TrackLocation = Location;
	FRotator TrackRotation = Rotation;							// +0xF8
	MoveTrack->GetLocationAtTime(TrackInst, Seq->Position, TrackLocation, TrackRotation);		// vtable +376
	if (bIgnoreMatineeRotation)									// +0x2D8 bit 0
	{
		TrackRotation = Rotation;
	}

	FCheckResult Hit(1.0f);
	const FLOAT InvDeltaTime = 1.0f / DeltaTime;
	Velocity = (TrackLocation - Location) * InvDeltaTime;
	GWorld->MoveActor(this, TrackLocation - Location, TrackRotation, 0, Hit);		// 0x10B79B80
	Velocity = (Location - OldLocation) * InvDeltaTime;

	if (Base)													// +0x6C
	{
		const FMatrix BaseMatrix = FRotationTranslationMatrix(Base->Rotation, Base->Location);
		const FMatrix BaseInverse = BaseMatrix.Inverse();		// 3240: D3DXMatrixInverse
		const FMatrix OwnMatrix = FRotationTranslationMatrix(Rotation, Location);
		const FMatrix Relative = OwnMatrix * BaseInverse;
		RelativeLocation = Relative.GetOrigin();				// +0x134
		RelativeRotation = Relative.Rotator();					// +0x140
	}
}

/*-----------------------------------------------------------------------------
	Kismet nodes  (huxleysequence.cpp)
-----------------------------------------------------------------------------*/

// 0x1124ED70 [UHuxleySeqAct_PlayMovie vtable +352, slot 88 = USequenceOp::DeActivated]
//   Engine DeActivated (0x10B81AC0), then stops any full-screen movie that is still running (no delay, wait for it, no force).
void UHuxleySeqAct_PlayMovie::DeActivated()
{
	Super::DeActivated();		// 0x10B81AC0
	if (GFullScreenMovie)		// 0x123994F8
	{
		GFullScreenMovie->GameThreadStopMovie(0.0f, TRUE, FALSE);		// vtable +28
	}
}

// 0x1124EDA0 [UHuxleySeqAct_StartAnimation vtable +348, slot 87 = USequenceOp::Activated]
//   A non-latent StartAnimation (bLatent clear) drops bLatentExecution (bit 1 of USequenceOp +0x8C); then USeqAct_Latent::Activated
//   (0x10BAF6E0, not declared in the 490 headers) and LastUpdateTime = the world's TimeSeconds (WorldInfo +0x2D8).
void UHuxleySeqAct_StartAnimation::Activated()
{
	if (!bLatent)
	{
		bLatentExecution = FALSE;
	}
	USeqAct_Latent::Activated();		// 0x10BAF6E0
	LastUpdateTime = GWorld->GetWorldInfo()->TimeSeconds;		// 0x10AD0BF0, +0x124
}

// 0x1124EDE0 [UHuxleySeqAct_MMOUserAction vtable +348, slot 87 = USequenceOp::Activated]
//   USeqAct_Latent::Activated (0x10BAF6E0), then the request starts clean: bAborted (USeqAct_Latent +0xF4) and bAcked (+0xFC) cleared.
void UHuxleySeqAct_MMOUserAction::Activated()
{
	USeqAct_Latent::Activated();		// 0x10BAF6E0
	bAborted = FALSE;
	bAcked = FALSE;
}

// 0x1124EE00 [UHuxleySeqAct_MMOUserAction vtable +344, slot 86 = USequenceOp::UpdateOp]   retn 4
//   The latent action is finished once the server answered either way (SetResult sets bAcked on success, bAborted on failure).
UBOOL UHuxleySeqAct_MMOUserAction::UpdateOp(FLOAT DeltaTime)
{
	return bAcked || bAborted;
}

// 0x1124EE20 [UHuxleySeqAct_MMOUserAction vtable +380, slot 95]   retn 4
//   Empty override of an unnamed one-argument virtual. Not written (the class would need a new declaration whose name is unknown);
//   see the NOTES.

// 0x1124EE30 [UHuxleySeqAct_ActivateSpawnPool vtable +344, slot 86 = USequenceOp::UpdateOp]   retn 4
//   Finished once the entrance has both started and ended (bEntranceStarted +0xE8 bit 0, bEntranceEnd bit 1).
UBOOL UHuxleySeqAct_ActivateSpawnPool::UpdateOp(FLOAT DeltaTime)
{
	return bEntranceStarted && bEntranceEnd;
}

// 0x1124EE50 [UHuxleySeqAct_SetUISceneClientSize vtable +384, slot 96 = UpdateViewport (script native; thunk 0x111546B0)]
//   Tells the engine the scene client's render viewport changed: GCallbackEvent (0x1239AB88) vtable +8 with (callback 41 = viewport
//   resized in the 3240 numbering, SceneClient->RenderViewport at +0x4C, 0). Same raw call as
//   UHuxleyGameUISceneClient::NativeResetUISceneClientCanvasSize (HuxleyGap_11).
void UHuxleySeqAct_SetUISceneClientSize::UpdateViewport()
{
	// raw retail slot 2 (+8) of FCallbackEventDevice is Send(Type, FViewport*, UINT) there; ours has it at slot 6 (slot 2 is
	// Send(Type, DWORD)) -> named call. 41 = CALLBACK_ViewportResized in our enum too.
	GCallbackEvent->Send(CALLBACK_ViewportResized, SceneClient->RenderViewport, 0);
}

// 0x1124F150 [UHuxleySeqEvent_Used vtable +392, slot 98 = USequenceEvent::RegisterEvent]
//   Engine RegisterEvent (0x10BAE260, USequenceEvent), then the script event Registered (it fills LocalizedInteractText), and the
//   engine result is returned. Unlike NPCUsed (0x11251830) it does not refresh Originator first.
UBOOL UHuxleySeqEvent_Used::RegisterEvent()
{
	const UBOOL bResult = USequenceEvent::RegisterEvent();		// 0x10BAE260
	eventRegistered();											// 0x1124F150 inlined wrapper (FindFunctionChecked HUXLEYGAME_Registered + ProcessEvent)
	return bResult;
}

#endif // RECOMP_PENDING_DECLS
