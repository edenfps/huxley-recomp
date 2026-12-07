// HuxleyGame_26.cpp - huxleygame.cpp reconstruction, slice 26 (functions idx 1772-1835 of huxleygame.tags.tsv,
// 0x1118C160 - 0x1118F2E0 + body, decomp/huxleygame.c lines 54394-56684 = the end of the file). See HuxleyGame_26.NOTES.md.
//
// Of the 64 functions, 9 are source: AHuxleyWeaponAmmoChargerBase / AHuxleyPowerPickupFactoryBase CheckForErrors,
// AHuxleyRagePowerup::TickSpecial, UInterpTrackInstCaption / UInterpTrackInstStation TermTrackInst,
// UHuxleyDataTable::execCreateTable + CreateTable, and UHuxleyActorChannel ReceivedBunch / SendBunch.
// The other 55 (IMPLEMENT_CLASS pieces, class ctors/dtors, deleting dtors, casts, TArray instantiations, trivial
// returns) are generated and only listed in HuxleyGame_26.NOTES.md.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyGame_26.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

// Code outside huxleygame.cpp that this slice calls. Nothing here is linked.
// 0x1119E090 = HuxFindObjectByDottedName (HuxleyEngine_02.cpp; link wave 1: was HuxleyCreatePackageFromPath, the same function)
extern UObject* HuxFindObjectByDottedName(FString Path);
// UHuxleyTcpNetDriver::StaticClass() (link wave 1: was the stand-in HuxleyTcpNetDriver_StaticClass()); the class is declared in HuxleyNativeOnly.h
#define HuxleyTcpNetDriver_StaticClass() UHuxleyTcpNetDriver::StaticClass()

/*-----------------------------------------------------------------------------
	AHuxleyWeaponAmmoChargerBase / AHuxleyPowerPickupFactoryBase
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1118D1B0  vtable AHuxleyWeaponAmmoChargerBase +676 (slot 169) = AActor::CheckForErrors (editor "Map Check")
//   Super (0x10C05560) first, then looks through every actor for an AHuxleyAmmoChargerLight (class built at 0x11184240)
//   within 100 units on each axis of the charger (0x10E8EB00 = FVector::Equals(V, 100.0): |dx|,|dy|,|dz| < 100).
//   No early out. If none was found it adds a map-check error (type 0 = MCTYPE_ERROR, MCACTION_NONE, UDN page "").
//   (The exe's FActorIterator body also tests IsA(AActor), which is always true.)
void AHuxleyWeaponAmmoChargerBase::CheckForErrors()
{
	Super::CheckForErrors();

	UBOOL bFoundLight = FALSE;
	for (FActorIterator It; It; ++It)
	{
		AActor* CurrentActor = *It;
		if (CurrentActor->IsA(AHuxleyAmmoChargerLight::StaticClass()))
		{
			if (CurrentActor->Location.Equals(Location, 100.0f))
			{
				bFoundLight = TRUE;
			}
		}
	}

	if (!bFoundLight)
	{
		GWarn->MapCheck_Add(MCTYPE_ERROR, this, *FString::Printf(TEXT("%s doesn't have a pickup light near it"), *GetName()), MCACTION_NONE, TEXT(""));
	}
}

// 0x1118D500  vtable AHuxleyPowerPickupFactoryBase +676 (slot 169) = AActor::CheckForErrors
//   Same as the ammo charger, but looks for an AHuxleyHDamageLight (class built at 0x11184340, Cast helper 0x1118BB00) and
//   stores the last one found in MyLight (+0x31C) (the exe's first-pass IsA test and the Cast agree, so MyLight = the light).
void AHuxleyPowerPickupFactoryBase::CheckForErrors()
{
	Super::CheckForErrors();

	UBOOL bFoundLight = FALSE;
	for (FActorIterator It; It; ++It)
	{
		AActor* CurrentActor = *It;
		if (CurrentActor->IsA(AHuxleyHDamageLight::StaticClass()))
		{
			if (CurrentActor->Location.Equals(Location, 100.0f))
			{
				bFoundLight = TRUE;
				MyLight = Cast<AHuxleyHDamageLight>(CurrentActor);
			}
		}
	}

	if (!bFoundLight)
	{
		GWarn->MapCheck_Add(MCTYPE_ERROR, this, *FString::Printf(TEXT("%s doesn't have a pickup light near it"), *GetName()), MCACTION_NONE, TEXT(""));
	}
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyRagePowerup
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1118E340  vtable AHuxleyRagePowerup +444 (slot 111) = AActor::TickSpecial(FLOAT)
//   Server only (Role == ROLE_Authority, byte +0x66). Truncates TimeRemaining (+0x20C) before and after the Super call
//   (0x1115F5B0 = AHuxleyTimedPowerup::TickSpecial, cvttss2si = plain C truncation) and credits the owner's
//   AHuxleyBattlePlayerReplicationInfo::RageCount (+0x64C) with 10 per whole second that elapsed.
//   The PRI is the owner's own; if it has none and the owner sits in a vehicle, the PRI of the seat pawn controlled by the
//   vehicle's owning controller (last matching seat wins, no break; no NULL test on SeatPawn).
void AHuxleyRagePowerup::TickSpecial(FLOAT DeltaSeconds)
{
	if (Role == ROLE_Authority)
	{
		INT OldTimeRemaining = (INT)TimeRemaining;

		Super::TickSpecial(DeltaSeconds);

		if (Owner)
		{
			AHuxleyBattleCharacter* P = Cast<AHuxleyBattleCharacter>(Owner); // 0x111602C0
			if (P)
			{
				AHuxleyVehicle* Vehicle = Cast<AHuxleyVehicle>(P->GetVehicleBase()); // vtable +848 (slot 212); cast 0x1115FF20
				AController* PawnController;
				if (Vehicle)
				{
					PawnController = Cast<AController>(Vehicle->Owner); // 0x10B811A0
				}
				else
				{
					PawnController = P->Controller;
				}

				AHuxleyBattlePlayerReplicationInfo* PRI = Cast<AHuxleyBattlePlayerReplicationInfo>(P->PlayerReplicationInfo); // 0x1118D860
				if (!PRI && Vehicle)
				{
					for (INT SeatIndex = 0; SeatIndex < Vehicle->Seats.Num(); SeatIndex++)
					{
						AVehicle* SeatPawn = Vehicle->Seats(SeatIndex).SeatPawn;
						if (SeatPawn->Controller == PawnController)
						{
							PRI = Cast<AHuxleyBattlePlayerReplicationInfo>(SeatPawn->PlayerReplicationInfo);
						}
					}
				}

				INT NewTimeRemaining = (INT)TimeRemaining;
				if (PRI && NewTimeRemaining != OldTimeRemaining)
				{
					PRI->RageCount += 10 * (NewTimeRemaining - OldTimeRemaining);
				}
			}
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	UInterpTrackInstCaption / UInterpTrackInstStation
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1118E9F0  vtable UInterpTrackInstCaption +288 (slot 72) = UInterpTrackInst::TermTrackInst(UInterpTrack*)
//   CastChecked<UInterpTrackCaption>(Track) (0x110DFC50; result unused, kept for its appErrorf), then the group
//   actor of the owning UInterpGroupInst (CastChecked 0x10DFDFF0 of the outer; GetGroupActor = 0x10DEBC90: the stored
//   actor unless it is NULL or bDeleteMe (bit 3 of +0x7C)). If that actor is an AHuxleyPlayerController (0x111600C0) the caption
//   is cleared: PC->eventSetCaption("").
void UInterpTrackInstCaption::TermTrackInst(UInterpTrack* Track)
{
	CastChecked<UInterpTrackCaption>(Track);

	AActor* GroupActor = CastChecked<UInterpGroupInst>(GetOuter())->GetGroupActor();
	AHuxleyPlayerController* PC = Cast<AHuxleyPlayerController>(GroupActor);
	if (PC)
	{
		PC->eventSetCaption(FString(TEXT("")));
	}
}

// 0x1118EA80  vtable UInterpTrackInstStation +288 (slot 72) = UInterpTrackInst::TermTrackInst(UInterpTrack*)
//   The same without the caption call: only the CastChecked<UInterpTrackStation>(Track) (0x110DFE90), the outer cast and
//   the group actor cast survive (their results are unused).
void UInterpTrackInstStation::TermTrackInst(UInterpTrack* Track)
{
	CastChecked<UInterpTrackStation>(Track);

	AActor* GroupActor = CastChecked<UInterpGroupInst>(GetOuter())->GetGroupActor();
	Cast<AHuxleyPlayerController>(GroupActor);
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyDataTable
-----------------------------------------------------------------------------*/

// 0x1118EC80  native HuxleyDataTable CreateTable(string PathName)   (body 0x1118E830)
// 0x1118E830  UHuxleyDataTable::CreateTable (non-virtual; `this` is only used to find an outer package)
//   Finds or loads a UHuxleyDataTable by path name (StaticLoadObject 0x109AE090); otherwise splits "Outer.Name" at the LAST dot. With a dot, the left part
//   becomes a package (0x1119E090, created on demand). Without a dot, the outer is the first UPackage up this object's
//   outer chain. The new table is constructed named FName(right part). Quirk kept from the exe: without a dot FString::Split
//   (0x1090B610) fails and leaves the right part empty, so the new table is constructed with the empty name (NAME_None).
UHuxleyDataTable* UHuxleyDataTable::CreateTable(const FString& PathName)
{
	// PORT3240: retail 0x1118E891 calls UObject::StaticLoadObject (0x109AE090; Class, NULL, Name, NULL, 0, NULL, TRUE), so a table
	// that is not yet in memory is loaded from its package (not only StaticFindObject)
	UHuxleyDataTable* Table = Cast<UHuxleyDataTable>(UObject::StaticLoadObject(UHuxleyDataTable::StaticClass(), NULL, *PathName, NULL, 0, NULL, TRUE));
	if (!Table)
	{
		FString OuterPath;
		FString TableName;
		UObject* NewOuter;
		if (PathName.Split(TEXT("."), &OuterPath, &TableName, TRUE))
		{
			NewOuter = HuxFindObjectByDottedName(OuterPath);
		}
		else
		{
			UObject* Search = this;
			while (!Cast<UPackage>(Search))
			{
				Search = Search->GetOuter();
			}
			NewOuter = Cast<UPackage>(Search); // 0x1099D260
		}

		Table = Cast<UHuxleyDataTable>(UObject::StaticConstructObject(UHuxleyDataTable::StaticClass(), NewOuter, FName(*TableName, FNAME_Add, TRUE), 0, NULL, GError, NULL, NULL));
	}
	return Table;
}

/*-----------------------------------------------------------------------------
	UHuxleyActorChannel
-----------------------------------------------------------------------------*/

// 0x1118EF10  vtable UHuxleyActorChannel +292 (slot 73) = UChannel::ReceivedBunch(FInBunch&)
//   Adds the bunch size in whole bytes ((NumBits + 7) >> 3, 0x1195EA80) to the stats record of this channel's ActorClass
//   (+0x78) in the net driver's ObjectStats map (+0x15C), but only when the connection's driver (+0x6C) is a
//   UHuxleyTcpNetDriver (Cast helper 0x1118EC00; the P2P driver counts too, since its parent class is UHuxleyTcpNetDriver, see NOTES). A new record is zero-initialised
//   (0x1116C950) and its first INT set to the byte count (TMap::Set 0x11172610). Then the stock UActorChannel code runs.
void UHuxleyActorChannel::ReceivedBunch(FInBunch& Bunch)
{
	UObject* DriverObject = Bunch.Connection->Driver;
	UHuxleyTcpNetDriver* HuxleyDriver = (DriverObject && DriverObject->IsA(HuxleyTcpNetDriver_StaticClass())) ? (UHuxleyTcpNetDriver*)DriverObject : NULL;
	if (HuxleyDriver)
	{
		INT NumBytes = (Bunch.GetNumBits() + 7) >> 3;
		FHuxleyNetObjectStats* Stats = HuxleyDriver->ObjectStats.Find(ActorClass);
		if (Stats)
		{
			Stats->InBytes += NumBytes;
		}
		else
		{
			FHuxleyNetObjectStats NewStats;
			appMemzero(&NewStats, sizeof(NewStats));
			NewStats.InBytes = NumBytes;
			HuxleyDriver->ObjectStats.Set(ActorClass, NewStats);
		}
	}
	UActorChannel::ReceivedBunch(Bunch); // 0x10F01F00
}

// 0x1118EFA0  vtable UHuxleyActorChannel +304 (slot 76) = UChannel::SendBunch(FOutBunch*, UBOOL)  (name GUESS, see types.h)
//   Same bookkeeping for the outgoing side, but into the record's SECOND INT (+0x4, `*(v7+4) += n`; a new record gets it at +4):
//   the first INT (Total in HuxleyGame_18.types.h) counts received bytes, the second sent bytes. The driver is Bunch->Channel->Connection->Driver (FOutBunch +0x8C = Channel,
//   channel +0x44 = Connection); the size is (Bunch NumBits + 7) >> 3 computed inline from +0x80. Then
//   tail-calls the stock UChannel::SendBunch (0x10F03680) with the same two arguments.
INT UHuxleyActorChannel::SendBunch(FOutBunch* Bunch, UBOOL Merge)
{
	UObject* DriverObject = Bunch->Channel->Connection->Driver;
	UHuxleyTcpNetDriver* HuxleyDriver = (DriverObject && DriverObject->IsA(HuxleyTcpNetDriver_StaticClass())) ? (UHuxleyTcpNetDriver*)DriverObject : NULL;
	if (HuxleyDriver)
	{
		INT NumBytes = (Bunch->GetNumBits() + 7) >> 3;
		FHuxleyNetObjectStats* Stats = HuxleyDriver->ObjectStats.Find(ActorClass);
		if (Stats)
		{
			Stats->OutBytes += NumBytes; // +0x4; ReceivedBunch counts into InBytes
		}
		else
		{
			FHuxleyNetObjectStats NewStats;
			appMemzero(&NewStats, sizeof(NewStats));
			NewStats.OutBytes = NumBytes;
			HuxleyDriver->ObjectStats.Set(ActorClass, NewStats);
		}
	}
	return UChannel::SendBunch(Bunch, Merge); // 0x10F03680
}
