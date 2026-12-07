// HuxleyGame_19.cpp - huxleygame.cpp reconstruction, slice 19 (functions idx 1298-1377 of huxleygame.tags.tsv,
// 0x11172F40 - 0x11175A30 + body, decomp/huxleygame.c lines 37318-39516). See HuxleyGame_19.NOTES.md.
//
// Of the 80 functions, 24 are source: 17 exec thunks (UHuxleyPlayerWrapper, AHuxleyMMOAnotherPlayer,
// UHuxleyPlayerMeshDepot, UHuxleyUIQuestState, UHuxleyWordFilter, UHuxleySeqAct_SetSkelControl and the UI classes),
// one UHuxleySeqVar_PlayerPawn override, the Huxley text-wrap routine of UHuxleyCanvas (0x111752F0) and the five
// UHuxleyDataTable bodies at the end of the slice. The other 56 are generated (casts, event wrapper, class
// constructors, IMPLEMENT_CLASS pieces, template instantiations, funclets, trivial returns) and only listed in
// the NOTES.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"

// RECOMP_ENGINE_3240: needs an engine member the 490 reference headers lack. Nothing in this slice needs it (the
// TMap<INT,INT> overlay below has the same size and layout in the reference), so the guard is not used.

/*-----------------------------------------------------------------------------
	Local mirrors
-----------------------------------------------------------------------------*/

// The data-store natives of UHuxleyUIQuestState, UHuxleyUIIndexImage and UUIEventButton do not call a member of the object:
// they call through the vtable of the IUIDataStoreSubscriber / IUIDataStorePublisher sub-object (its vptr sits inside the
// object: QuestState +0x450, IndexImage +0x44C, EventButton +0x46C). 3240 interface layout (no virtual destructor):
// GetUObject +0, SetDataStoreBinding +4, GetDataStoreBinding +8, RefreshSubscriberValue +12, GetBoundDataStores +16,
// ClearBoundDataStores +20, and for publishers SaveSubscriberValue +24. Same approach as HuxleyGame_09.cpp.
struct FHxSubscriberIface_19
{
	virtual void Slot0() = 0;	// +0
	virtual void Slot1() = 0;	// +4
	virtual void Slot2() = 0;	// +8
	virtual void Slot3() = 0;	// +12
	virtual void GetBoundDataStores(TArray<UUIDataStore*>& out_BoundDataStores) = 0;	// +16
	virtual void Slot5() = 0;	// +20
	virtual UBOOL SaveSubscriberValue(TArray<UUIDataStore*>& out_BoundDataStores, INT BindingIndex) = 0;	// +24
};

// UHuxleyDataTable::TableMap is a TMap<INT,INT> (key = master index + entry index, value = index into Table). The header
// mirrors it by size (FMap_Mirror); the exe layout (pairs array {Data,Num,Max}, Hash, HashCount; pair = {HashNext, Key,
// Value}) is the reference TMap<INT,INT> layout, so it is overlaid here.
typedef char HuxTableMapSizeMatchesMirror[sizeof(TMap<INT, INT>) == sizeof(FMap_Mirror) ? 1 : -1];
static FORCEINLINE TMap<INT, INT>& HuxTableMap(UHuxleyDataTable* DataTable)
{
	return *(TMap<INT, INT>*)&DataTable->TableMap;	// 64BIT: relies on the 32-bit TMap layout
}

// FPersonalBuffSet's default constructor is now emitted inline by the make header (structcpptext), identical to the exe's.

/*-----------------------------------------------------------------------------
	UHuxleyPlayerWrapper
-----------------------------------------------------------------------------*/

// 0x11173190  native void UpdateListOfDurativeItem(int InServerTime)  (non-virtual body 0x11171630)
#if RECOMP_PENDING_DECLS
// 0x111731F0  native void UpdateListOfPersonalBuffs(out array<PersonalBuff> OutBuffs, int InServerTime)  (body 0x111717F0)
// The header types the array as TArray<UObject*> (generator could not resolve the struct); the exe array is 12-byte
// FPersonalBuff elements (memset of a 12-byte TArray, destructed with the trivial element destructor).
#endif

/*-----------------------------------------------------------------------------
	AHuxleyMMOAnotherPlayer
-----------------------------------------------------------------------------*/

// 0x11173300  native void PathAddNode(float fX, float fY, float fZ, int nYaw)  (body 0x11172390)
/*-----------------------------------------------------------------------------
	UHuxleyPlayerMeshDepot
-----------------------------------------------------------------------------*/

// 0x11173810  native bool QueryPlayerMesh(const out MeshKey MeshType, object User, out MergedMesh Mesh)  -> vtable +284 (slot 71)
// (0x11173810 is __userpurge in IDA; the extra register arguments it shows are saved registers, not parameters.)
/*-----------------------------------------------------------------------------
	UHuxleyUIQuestState
-----------------------------------------------------------------------------*/

// 0x111739D0  native void GetBoundDataStores(out array<UIDataStore> out_BoundDataStores)
//   exe: (*(*(this+0x450) + 16))((BYTE*)this + 0x450, &Stores), interface slot 4
/*-----------------------------------------------------------------------------
	UHuxleyWordFilter
-----------------------------------------------------------------------------*/

// 0x11173B40  native bool IsValidName(string strName)  (body 0x11171920)
// 0x11173BF0  native string SwearFilter(string strChat)  (body 0x11171AA0)
// 0x11173CF0  native name SocialActionCheck(string strChat)  (body 0x11171CF0)
/*-----------------------------------------------------------------------------
	UHuxleySeqAct_SetSkelControl
-----------------------------------------------------------------------------*/

// 0x11173DB0  native void GetTargetSkelMeshes(SequenceOp Seq, out array<SkeletalMeshComponent> SkelMeshes)  (body 0x11255B50)
// 0x11173EB0  native void GetTargetSkelControls(out array<SkelControlBase> Controls, optional class<SkelControlBase> ClassType)
//   -> vtable +384 (slot 96)
/*-----------------------------------------------------------------------------
	UHuxleySeqVar_PlayerPawn
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11173FD0  vtable +368 (slot 92) - override of USeqVar_Player::GetValueStr (the text shown on the Kismet variable node).
// bAllPlayers is bit 0 of the dword at +0xA4, PlayerIdx the int at +0xA8 (matches the 490 header layout).
FString UHuxleySeqVar_PlayerPawn::GetValueStr()
{
	if (bAllPlayers)
	{
		return FString(TEXT("Player Pawn"));
	}
	return FString::Printf(TEXT("Player Pawn %d"), PlayerIdx);
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIComp_ListPresenterWidgets / UHuxleyUIWidgetList
-----------------------------------------------------------------------------*/

// 0x11174020  native void GetElementWidgets(int Index, out array<UIObject> Widgets)  -> vtable +380 (slot 95)
// 0x11174610  native void GetElementWidgets(int ElementIndex, out array<UIObject> Widgets)  -> vtable +816 (slot 204)
/*-----------------------------------------------------------------------------
	UHuxleyUIRangeAnimation
-----------------------------------------------------------------------------*/

// 0x11174120  native void Start(array<UIRangeData> NewValues, array<bool> Reverses)  -> vtable +288 (slot 72)
/*-----------------------------------------------------------------------------
	UHuxleyUIIndexImage / UUIEventButton  (IUIDataStorePublisher sub-objects, see the mirror above)
-----------------------------------------------------------------------------*/

// 0x11174210  native void GetBoundDataStores(out array<UIDataStore> out_BoundDataStores)  -> interface @+0x44C slot 4
// 0x111742F0  native bool SaveSubscriberValue(out array<UIDataStore> out_BoundDataStores, optional int BindingIndex=INDEX_NONE)
//   -> interface @+0x44C slot 6 (+24)
// 0x11174410  native void GetBoundDataStores(out array<UIDataStore> out_BoundDataStores)  -> interface @+0x46C slot 4
// 0x111744F0  native bool SaveSubscriberValue(out array<UIDataStore> out_BoundDataStores, optional int BindingIndex=INDEX_NONE)
//   -> interface @+0x46C slot 6 (+24)
/*-----------------------------------------------------------------------------
	UHuxleyCanvas
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111752F0  non-virtual, called only from UHuxleyCanvas::HuxDrawText (0x1117E350) - the name is mine.
// Huxley's own version of UCanvas::WrappedPrint: word-wraps Text into the clip rectangle, draws each line with
// HuxDrawChars (per-axis scale, 0x1116EBB0, HuxleyGame_C) and returns the extent. Differences from the engine routine:
// the wrap test is conditional (bWrap), centring is CurX - (CleanXL - CurX) / 2, there is no resolution-page scaling,
// and glyphs are drawn by the Huxley helper instead of DrawString.
// IDA prototype: (this, Draw, &out_XL, &out_YL, Font, ScaleX, ScaleY, Center, Text, bWrap).
void UHuxleyCanvas::HuxWrappedPrint(UBOOL Draw, INT& out_XL, INT& out_YL, UFont* Font, FLOAT ScaleX, FLOAT ScaleY,
	UBOOL Center, const TCHAR* Text, UBOOL bWrap)
{
	if (ClipX < 0.f || ClipY < 0.f)
	{
		return;		// outputs are left untouched
	}

	check(Font);		// ".\Src\HuxleyGame.cpp" line 723

	FLOAT XL = 0.f;
	FLOAT YL = 0.f;
	for (;;)
	{
		INT iTestWord = 0;
		INT iCleanWordEnd = 0;
		UBOOL GotWord = FALSE;
		const FLOAT LineStartX = CurX;
		FLOAT TestXL = CurX;
		FLOAT CleanXL = 0.f;
		FLOAT TestYL = 0.f;
		FLOAT CleanYL = 0.f;

		TCHAR Ch = Text[0];
		if (Ch == 0)
		{
			break;
		}
		while (Ch != TEXT('\n'))
		{
			// glyph size: 0,0 when the (remapped) glyph or its texture is missing
			FLOAT ChW, ChH;
			Font->GetCharSize(Ch, ChW, ChH);
			TestXL = TestXL + (SpaceX + ChW) * ScaleX;
			const FLOAT CharYL = (SpaceY + ChH) * ScaleY;
			if (TestYL < CharYL)
			{
				TestYL = CharYL;
			}
			if (bWrap)
			{
				const UBOOL Fits = Center ? ((LineStartX + TestXL) * 0.5f <= ClipX) : (TestXL <= ClipX);
				if (!Fits)
				{
					break;
				}
			}
			Ch = Text[++iTestWord];
			const UBOOL WordBreak = (Ch == TEXT(' ') || Ch == TEXT('\n') || Ch == 0);
			if (WordBreak || !GotWord)
			{
				iCleanWordEnd = iTestWord;
				CleanXL = TestXL;
				CleanYL = TestYL;
				GotWord = GotWord || WordBreak;
			}
			if (Ch == 0)
			{
				break;
			}
		}

		if (iCleanWordEnd == 0)
		{
			break;
		}

		if (Draw && CurY < ClipY && CurY + CleanYL > 0.f)
		{
			FString TextLine(Text);
			const FLOAT LineX = Center ? (CurX - (CleanXL - CurX) * 0.5f) : CurX;
			const FLinearColor LineColor(DrawColor);		// 0x10A1E590 (FColor -> FLinearColor, gamma pow)
			const FString Line = TextLine.Left(iCleanWordEnd);
			const INT Advance = HuxDrawChars(OrgX + LineX, OrgY + CurY, (const WORD*)*Line, Font, LineColor, ScaleX, ScaleY);
			CurX = (FLOAT)Advance + LineX;
		}

		CurX = 0.f;
		CurY += CleanYL;
		YL += CleanYL;
		if (XL < CleanXL)
		{
			XL = CleanXL;
		}

		Text += iCleanWordEnd;
		while (*Text == TEXT(' ') || *Text == TEXT('\n'))
		{
			Text++;
		}
		if (*Text == 0)
		{
			break;
		}
	}

	out_XL = (INT)XL;
	out_YL = (INT)YL;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyDataTable   (vtable 0x11F75AF4; TableMap is a TMap<INT,INT>, see HuxTableMap)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111757A0  non-virtual helper (name mine), called by FindEntry and LoadAllEntries (0x1117E440).
// Lazily loads the entry object named by Table(TableIndex).ObjectName when only the name is known.
void UHuxleyDataTable::LoadEntry(INT TableIndex)
{
	if (TableIndex >= 0 && TableIndex < Table.Num())
	{
		FDataEntry& Entry = Table(TableIndex);
		if (Entry.ObjectName != NAME_None && Entry.Object == NULL)
		{
			UObject* Outer = Entry.Owner ? (UObject*)Entry.Owner : (UObject*)this;
			Entry.Object = LoadObject<UHuxleyTableEntryData>(Outer, *Entry.ObjectName.ToString(), NULL, LOAD_None, NULL);	// 0x11172C50
#if PORT3240_TESTHOOKS	// TEMP diag (WeaponAll runaway): which table entries load
			if( ParseParam(appCmdLine(), TEXT("TABLEDIAG")) ) debugf(TEXT("PORT3240 TABLEENTRY %s.%s -> %s"), *Outer->GetName(), *Entry.ObjectName.ToString(), Entry.Object ? *Entry.Object->GetFullName() : TEXT("None"));
#endif
			if (Entry.Object && !Entry.Object->HasAnyFlags(RF_ClassDefaultObject))
			{
				Entry.Object->EntryIndex = Entry.Index;
			}
		}
	}
}
#endif

// 0x11175880  vtable +276 (slot 69)  native void InitTableMap()
// Rebuilds TableMap (master index + entry index -> Table slot) and stamps the same index into every loaded entry object.
void UHuxleyDataTable::InitTableMap()
{
	TMap<INT, INT>& Map = HuxTableMap(this);
	Map.Empty(0);						// 0x10CB34B0
	for (INT i = 0; i < Table.Num(); i++)
	{
		Map.Set(MasterIndex + Table(i).Index, i);		// 0x10CB3F40
		UHuxleyTableEntryData* Data = Cast<UHuxleyTableEntryData>(Table(i).Object);
		if (Data)
		{
			Data->EntryIndex = MasterIndex + Table(i).Index;
		}
	}
}

#if RECOMP_PENDING_DECLS
// 0x11175930  vtable +288 (slot 72)  native object FindEntry(int Index)
UObject* UHuxleyDataTable::FindEntry(INT Index)
{
	INT* TableIndex = HuxTableMap(this).Find(Index);	// 0x10CB2150
	if (TableIndex == NULL)
	{
		return NULL;
	}
	LoadEntry(*TableIndex);
	return Table(*TableIndex).Object;
}
#endif

// 0x11175970  vtable +292 (slot 73)  native void CopyEntry(int Index)
// Duplicates entry Index into this table (as a new last entry, index = last index + 1) and re-sorts.
void UHuxleyDataTable::CopyEntry(INT Index)
{
	UHuxleyTableEntryData* Source = Cast<UHuxleyTableEntryData>(FindEntry(Index));	// vtable +288
	if (Source)
	{
		UHuxleyTableEntryData* NewEntry = Source->Duplicate(this);			// vtable +276 of the entry
		if (NewEntry)
		{
			eventSortByIndex();
			// NOTE: unchecked read of the last element (Table may be empty after the sort, as in the exe).
			const INT LastIndex = Table.GetTypedData()[Table.Num() - 1].Index;
			// The exe also runs a search loop here for a Table slot with Index == LastIndex + 1 whose result is never
			// used (dead code kept by the original compiler output); it has no side effects and is not reproduced.
			AddEntry(LastIndex + 1, NewEntry);						// vtable +304
			CopyIndex = 0;
			MarkPackageDirty(TRUE);								// 0x109A81B0
		}
	}
}

// 0x11175A30  vtable +296 (slot 74)  native void MergeTable(HuxleyDataTable SrcTable)
// Appends every entry of SrcTable whose (SrcTable master index + entry index) is not in TableMap yet; a key that exists
// with a different ObjectName is reported and skipped.
void UHuxleyDataTable::MergeTable(UHuxleyDataTable* SrcTable)
{
	if (SrcTable)
	{
		check(MasterIndex == 0);						// ".\Src\HuxleyGame.cpp" line 1305
		TMap<INT, INT>& Map = HuxTableMap(this);
		for (INT i = 0; i < SrcTable->Table.Num(); i++)
		{
			FDataEntry& SrcEntry = SrcTable->Table(i);
			const INT Key = SrcEntry.Index + SrcTable->MasterIndex;
			INT* Found = Map.Find(Key);
			if (Found)
			{
				FDataEntry& Existing = Table(*Found);
				if (Existing.ObjectName != SrcEntry.ObjectName)
				{
					if (!FName::SafeSuppressed((EName)767))		// 0x10908450; 767 is the log event name id, GWarn = global 0x1239AB70 (guess, as in slice 11)
					{
						GWarn->Logf((EName)767, TEXT("Table entry index %d of %s.%s conflicts with %s.%s"),
							SrcEntry.Index,
							*SrcTable->GetPathName(),
							*SrcEntry.ObjectName.ToString(),
							*GetPathName(),
							*Existing.ObjectName.ToString());
					}
				}
			}
			else
			{
				FDataEntry NewEntry = SrcEntry;
				if (NewEntry.Owner == NULL)
				{
					NewEntry.Owner = SrcTable;
				}
				Table.AddItem(NewEntry);
				Map.Set(Key, Table.Num() - 1);
			}
		}
	}
}
