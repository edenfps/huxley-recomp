// HuxleyGame_22.cpp - huxleygame.cpp reconstruction, slice 22 (idx 1497-1510, 0x1117E350 - 0x111807C0).
// 8 real functions (UHuxleyCanvas::HuxDrawText, UHuxleyDataTable::LoadAllEntries,
// AHuxleyPlayerController::PreserveCurrentLevels, SetKeyframeTime/RemoveKeyframe of UInterpTrackCaption and
// UInterpTrackStation, UHuxleyPkgInfoCommandlet::Main) and 6 compiler-generated IMPLEMENT_CLASS pieces that are only
// listed in HuxleyGame_22.NOTES.md. Definitions that need a declaration the generated headers do not have yet are inside
// RECOMP_PENDING_DECLS; the declarations are in HuxleyGame_22.decls.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyGame_22.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	UHuxleyCanvas
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1117E350  [UHuxleyCanvas::HuxDrawText]  vtable +280 (slot 70)  retn 10h
// Draws sText with the canvas font at the current cursor (HuxWrappedPrint = the C++ body at 0x111752F0, which draws
// glyph tiles with the per-axis scale via HuxDrawChars) and advances the cursor: CurX moves right by the printed width,
// CurYL grows to the printed height if that is larger. Without a font it only logs (unless that log name is suppressed).
// UCanvas offsets in the exe: Font +0x44, CurX +0x60, CurYL +0x68, bCenter (bit 0) +0x70.
void UHuxleyCanvas::HuxDrawText(const FString& sText, FLOAT sizX, FLOAT sizY, UBOOL bWrap)
{
	if (Font)
	{
		INT XL = 0;
		INT YL = 0;
		HuxWrappedPrint(TRUE, XL, YL, Font, sizX, sizY, bCenter, *sText, bWrap);
		CurX = (FLOAT)((DOUBLE)XL + CurX);
		const FLOAT PrintedYL = (FLOAT)YL;
		if (CurYL < (DOUBLE)PrintedYL)
		{
			CurYL = PrintedYL;
		}
	}
	else if (!FName::SafeSuppressed((EName)767))	// exe: !GIsInitialized || !(Names(767)->Flags & 0x1000)
	{
		GLog->Logf((EName)767, TEXT("HuxDrawText: No font"));
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyDataTable
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1117E440  [UHuxleyDataTable::LoadAllEntries]  vtable +280 (slot 70)
// Loads every entry object that is only known by name (LoadEntry, helper 0x111757A0 from slice 19, inside a
// BeginLoad/EndLoad pair), then stamps each loaded entry object with its table index.
void UHuxleyDataTable::LoadAllEntries()
{
	UObject::BeginLoad();	// 0x1099BF50
	for (INT TableIndex = 0; TableIndex < Table.Num(); TableIndex++)
	{
		LoadEntry(TableIndex);
	}
	UObject::EndLoad();		// 0x109AC8D0

	for (INT TableIndex = 0; TableIndex < Table.Num(); TableIndex++)
	{
		UHuxleyTableEntryData* Data = Cast<UHuxleyTableEntryData>(Table(TableIndex).Object);
		if (Data)
		{
			Data->EntryIndex = Table(TableIndex).Index;
		}
	}
}
#endif

/*-----------------------------------------------------------------------------
	AHuxleyPlayerController
-----------------------------------------------------------------------------*/

// 0x1117E4F0  [AHuxleyPlayerController::PreserveCurrentLevels]  vtable +1084 (slot 271)
// Native behind the script function of the same name: copies the world's level list into the Huxley engine's LastLevels.
// The cast (0x11160060) is Cast<UHuxleyGameEngine>(GEngine); the exe copies from the array at GWorld+0x4C, which is
// UWorld::Levels (the reference engine puts Levels at +0x48; see NOTES). The copy is TArray::operator= (Empty(Num) plus
// memcpy), written out because the element types differ (ULevel* here, UObject* in the generated member).
void AHuxleyPlayerController::PreserveCurrentLevels()
{
	UHuxleyGameEngine* HuxEngine = Cast<UHuxleyGameEngine>(GEngine);
	if (HuxEngine)
	{
		HuxEngine->LastLevels.Empty(GWorld->Levels.Num());
		for (INT LevelIndex = 0; LevelIndex < GWorld->Levels.Num(); LevelIndex++)
		{
			HuxEngine->LastLevels.AddItem(GWorld->Levels(LevelIndex));
		}
	}
}

/*-----------------------------------------------------------------------------
	UInterpTrackCaption   (Texts at +0x60, FCaptionTrackKey = 32 bytes)
	UInterpTrackStation   (Stations at +0x60, FStationTrackKey = 36 bytes)
	Both override UInterpTrack slots 74 (SetKeyframeTime) and 75 (RemoveKeyframe); names come from the reference
	UInterpTrack declaration order (GetNumKeyframes 69, GetTimeRange 70, GetKeyframeTime 71, AddKeyframe 72,
	UpdateKeyframe 73, SetKeyframeTime 74, RemoveKeyframe 75, DuplicateKeyframe 76), which matches the exe's slots
	70/71/72/76 already named by other slices.
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1117E540  [UInterpTrackCaption::SetKeyframeTime]  vtable +296 (slot 74)  retn 0Ch
// Sets the time of key KeyIndex. With bUpdateOrder the key is taken out and re-inserted so the array stays sorted by
// time (new slot = first key whose Time >= NewKeyTime, found after the removal); returns the key's new index.
// Out of range: returns KeyIndex unchanged.
INT UInterpTrackCaption::SetKeyframeTime(INT KeyIndex, FLOAT NewKeyTime, UBOOL bUpdateOrder)
{
	if (KeyIndex < 0 || KeyIndex >= Texts.Num())
	{
		return KeyIndex;
	}

	if (bUpdateOrder)
	{
		FCaptionTrackKey Moved = Texts(KeyIndex);	// 0x1116F3F0 copy ctor
		Texts.Remove(KeyIndex);						// 0x1117BD90
		Moved.Time = NewKeyTime;

		INT NewIndex = 0;
		for (; NewIndex < Texts.Num() && NewKeyTime > Texts(NewIndex).Time; NewIndex++);
		Texts.InsertZeroed(NewIndex);
		Texts(NewIndex) = Moved;					// 0x1116F4B0 operator=
		return NewIndex;
	}

	Texts(KeyIndex).Time = NewKeyTime;
	return KeyIndex;
}

// 0x1117E520  [UInterpTrackCaption::RemoveKeyframe]  vtable +300 (slot 75)
void UInterpTrackCaption::RemoveKeyframe(INT KeyIndex)
{
	if (KeyIndex >= 0 && KeyIndex < Texts.Num())
	{
		Texts.Remove(KeyIndex);						// 0x1117BD90
	}
}

// 0x1117E6A0  [UInterpTrackStation::SetKeyframeTime]  vtable +296 (slot 74)  retn 0Ch
// Same as the caption track's, on Stations (36-byte FStationTrackKey).
INT UInterpTrackStation::SetKeyframeTime(INT KeyIndex, FLOAT NewKeyTime, UBOOL bUpdateOrder)
{
	if (KeyIndex < 0 || KeyIndex >= Stations.Num())
	{
		return KeyIndex;
	}

	if (!bUpdateOrder)
	{
		Stations(KeyIndex).Time = NewKeyTime;
		return KeyIndex;
	}

	FStationTrackKey Moved = Stations(KeyIndex);	// 0x11170180 copy ctor
	Stations.Remove(KeyIndex);						// 0x1117BF80
	Moved.Time = NewKeyTime;

	INT NewIndex = 0;
	for (; NewIndex < Stations.Num() && NewKeyTime > Stations(NewIndex).Time; NewIndex++);
	Stations.InsertZeroed(NewIndex);
	Stations(NewIndex) = Moved;						// 0x11170250 operator=
	return NewIndex;
}

// 0x1117E680  [UInterpTrackStation::RemoveKeyframe]  vtable +300 (slot 75)
void UInterpTrackStation::RemoveKeyframe(INT KeyIndex)
{
	if (KeyIndex >= 0 && KeyIndex < Stations.Num())
	{
		Stations.Remove(KeyIndex);					// 0x1117BF80
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyPkgInfoCommandlet   (C++-only class, see HuxleyGame_22.types.h)
	The exe's own, older copy of the engine's PkgInfo commandlet: "names / imports / exports / simple / outermost / csv
	/ all" switches (read with ParseParam from the full command line), one package pattern per non-switch token.
-----------------------------------------------------------------------------*/

enum EHuxPkgInfoFlags
{
	HUXPKGINFO_None			= 0x00,
	HUXPKGINFO_Names		= 0x01,
	HUXPKGINFO_Imports		= 0x02,
	HUXPKGINFO_Exports		= 0x04,
	HUXPKGINFO_Simple		= 0x08,		// exports as one compact line each, biggest first
	HUXPKGINFO_Outermost	= 0x10,		// skip imports/exports that have an outer
	HUXPKGINFO_Csv			= 0x20,		// comma separated, no summary / banners
	HUXPKGINFO_All			= HUXPKGINFO_Names | HUXPKGINFO_Imports | HUXPKGINFO_Exports,
};

struct FHuxExportInfo
{
	FName	Name;
	INT		Size;
};

// Largest first (the exe's sort at 0x111670C0 orders by B.Size - A.Size).
IMPLEMENT_COMPARE_CONSTREF(FHuxExportInfo, HuxleyGame22, { return B.Size - A.Size; })

// The exe inlines this at every use: name of the resource a PACKAGE_INDEX points at (> 0 export, < 0 import); a zero
// index gives ZeroName (NAME_None for outer/super/archetype, index 677 = NAME_Class for an export's class).
static FName HuxLinkerResourceName(ULinkerLoad* Linker, PACKAGE_INDEX Index, FName ZeroName)
{
	if (Index > 0)
	{
		return Linker->ExportMap(Index - 1).ObjectName;
	}
	else if (Index < 0)
	{
		return Linker->ImportMap(-Index - 1).ObjectName;
	}
	return ZeroName;
}

// 0x1117E7E0  [UHuxleyPkgInfoCommandlet::Main]  vtable +276 (slot 69)  retn 4
INT UHuxleyPkgInfoCommandlet::Main(const FString& Params)
{
	const TCHAR* Parms = *Params;

	DWORD InfoFlags = HUXPKGINFO_None;
	const TCHAR* CmdLine = appCmdLine();		// 0x109682A0
	if (ParseParam(CmdLine, TEXT("names")))		{ InfoFlags |= HUXPKGINFO_Names; }
	if (ParseParam(CmdLine, TEXT("imports")))	{ InfoFlags |= HUXPKGINFO_Imports; }
	if (ParseParam(CmdLine, TEXT("exports")))	{ InfoFlags |= HUXPKGINFO_Exports; }
	if (ParseParam(CmdLine, TEXT("simple")))	{ InfoFlags |= HUXPKGINFO_Simple; }
	if (ParseParam(CmdLine, TEXT("outermost")))	{ InfoFlags |= HUXPKGINFO_Outermost; }
	if (ParseParam(CmdLine, TEXT("csv")))		{ InfoFlags |= HUXPKGINFO_Csv; }
	if (ParseParam(CmdLine, TEXT("all")))		{ InfoFlags = HUXPKGINFO_All; }		// assigned, not or-ed: clears the other switches

	FString PackageWildcard;
	while (ParseToken(Parms, PackageWildcard, FALSE))
	{
		if (PackageWildcard.Left(1) == TEXT("-"))
		{
			continue;
		}

		TArray<FString> FilesInPath;
		GFileManager->FindFiles(FilesInPath, *PackageWildcard, TRUE, FALSE);
		if (FilesInPath.Num() == 0)
		{
			// not a file pattern: maybe a package name the package file cache knows
			FString Filename;
			if (GPackageFileCache->FindPackageFile(*PackageWildcard, NULL, Filename))
			{
				new(FilesInPath) FString(Filename);
			}
			if (FilesInPath.Num() == 0)
			{
				warnf(TEXT("No packages found using '%s'!"), *PackageWildcard);
				continue;
			}
		}

		for (INT FileIndex = 0; FileIndex < FilesInPath.Num(); FileIndex++)
		{
			const FString& Filename = FilesInPath(FileIndex);

			UObject::BeginLoad();	// 0x1099BF50
			ULinkerLoad* Linker = UObject::GetPackageLinker(NULL, *Filename, LOAD_None, NULL, NULL);	// 0x109AD360
			UObject::EndLoad();		// 0x109AC8D0

			if (Linker)
			{
				if (FileIndex > 0)
				{
					warnf(TEXT(""));
				}

				const FName LinkerName = Linker->LinkerRoot->GetFName();

				if (!(InfoFlags & HUXPKGINFO_Csv))
				{
					// package summary
					GWarn->Log(TEXT("********************************************"));
					GWarn->Logf(TEXT("Package '%s' Summary"), *LinkerName.ToString());
					GWarn->Log(TEXT("--------------------------------------------"));
					GWarn->Logf(TEXT("\t     Version: %i"), Linker->Ver());
					GWarn->Logf(TEXT("\tPackageFlags: %x"), Linker->Summary.PackageFlags);
					GWarn->Logf(TEXT("\t   NameCount: %d"), Linker->Summary.NameCount);
					GWarn->Logf(TEXT("\t  NameOffset: %d"), Linker->Summary.NameOffset);
					GWarn->Logf(TEXT("\t ImportCount: %d"), Linker->Summary.ImportCount);
					GWarn->Logf(TEXT("\tImportOffset: %d"), Linker->Summary.ImportOffset);
					GWarn->Logf(TEXT("\t ExportCount: %d"), Linker->Summary.ExportCount);
					GWarn->Logf(TEXT("\tExportOffset: %d"), Linker->Summary.ExportOffset);
					const FString GuidString = Linker->Summary.Guid.String();	// 0x1094C5D0
					GWarn->Logf(TEXT("\t        Guid: %s"), *GuidString);
					GWarn->Log(TEXT("\t Generations:"));
					for (INT GenerationIndex = 0; GenerationIndex < Linker->Summary.Generations.Num(); GenerationIndex++)
					{
						const FGenerationInfo& Generation = Linker->Summary.Generations(GenerationIndex);
						GWarn->Logf(TEXT("\t\t%d) ExportCount=%d, NameCount=%d"), GenerationIndex, Generation.ExportCount, Generation.NameCount);
					}
				}

				if (InfoFlags & HUXPKGINFO_Names)
				{
					GWarn->Log(TEXT("--------------------------------------------"));
					GWarn->Log(TEXT("Name Map"));
					GWarn->Log(TEXT("========"));
					for (INT NameIndex = 0; NameIndex < Linker->NameMap.Num(); NameIndex++)
					{
						const FName& MappedName = Linker->NameMap(NameIndex);
						GWarn->Logf(TEXT("\t%d: Name '%s' Index %d"), NameIndex, *MappedName.ToString(), MappedName.GetIndex());
					}
				}

				// with only -names there is nothing more to show
				if (InfoFlags != HUXPKGINFO_Names)
				{
					if (InfoFlags & HUXPKGINFO_Imports)
					{
						if (InfoFlags & HUXPKGINFO_Csv)
						{
							GWarn->Logf(TEXT("ImportIdx,Import,Outer,OuterIdx,Package,Class,ClassPackage,XObject,SourceIndex"));
						}
						else
						{
							GWarn->Log(TEXT("--------------------------------------------"));
							GWarn->Log(TEXT("Import Map"));
							GWarn->Log(TEXT("=========="));
						}
					}

					// the import loop also runs without -imports: it collects the packages this one references
					TArray<FName> DependentPackages;
					for (INT ImportIndex = 0; ImportIndex < Linker->ImportMap.Num(); ImportIndex++)
					{
						FObjectImport& Import = Linker->ImportMap(ImportIndex);
						if (Import.OuterIndex != ROOTPACKAGE_INDEX && (InfoFlags & HUXPKGINFO_Outermost))
						{
							continue;
						}

						// the package that holds the imported object comes from SourceLinker (not cleared yet in this version)
						FName PackageName = NAME_None;
						if (Import.SourceLinker)
						{
							PackageName = Import.SourceLinker->LinkerRoot->GetFName();
						}
						const FName OuterName = HuxLinkerResourceName(Linker, Import.OuterIndex, NAME_None);

						if (InfoFlags & HUXPKGINFO_Imports)
						{
							if (InfoFlags & HUXPKGINFO_Csv)
							{
								GWarn->Logf(TEXT("%d,%s,%s,%d,%s,%s,%s,%s,%d"),
									ImportIndex,
									*Import.ObjectName.ToString(),
									*OuterName.ToString(),
									Import.OuterIndex,
									*PackageName.ToString(),
									*Import.ClassName.ToString(),
									*Import.ClassPackage.ToString(),
									Import.XObject ? TEXT("VALID") : TEXT("NULL"),
									Import.SourceIndex);
							}
							else
							{
								GWarn->Log(TEXT("\t*************************"));
								GWarn->Logf(TEXT("\tImport %d: '%s'"), ImportIndex, *Import.ObjectName.ToString());
								GWarn->Logf(TEXT("\t\t       Outer: '%s' (%d)"), *OuterName.ToString(), Import.OuterIndex);
								GWarn->Logf(TEXT("\t\t     Package: '%s'"), *PackageName.ToString());
								GWarn->Logf(TEXT("\t\t       Class: '%s'"), *Import.ClassName.ToString());
								GWarn->Logf(TEXT("\t\tClassPackage: '%s'"), *Import.ClassPackage.ToString());
								GWarn->Logf(TEXT("\t\t     XObject: %s"), Import.XObject ? TEXT("VALID") : TEXT("NULL"));
								GWarn->Logf(TEXT("\t\t SourceIndex: %d"), Import.SourceIndex);
							}
						}

						if (PackageName != NAME_None && PackageName != LinkerName)
						{
							DependentPackages.AddUniqueItem(PackageName);	// 0x1090CC30
						}
						if (Import.ClassPackage != NAME_None && Import.ClassPackage != LinkerName)
						{
							DependentPackages.AddUniqueItem(Import.ClassPackage);
						}
					}

					// plain run (no switches at all): list the referenced packages
					if (DependentPackages.Num() > 0 && InfoFlags == HUXPKGINFO_None)
					{
						GWarn->Log(TEXT("--------------------------------------------"));
						GWarn->Logf(TEXT("\tPackages referenced by %s:"), *LinkerName.ToString());
						for (INT DependencyIndex = 0; DependencyIndex < DependentPackages.Num(); DependencyIndex++)
						{
							GWarn->Logf(TEXT("\t\t%i) %s"), DependencyIndex, *DependentPackages(DependencyIndex).ToString());
						}
					}
				}

				if (InfoFlags & HUXPKGINFO_Exports)
				{
					if (InfoFlags & HUXPKGINFO_Csv)
					{
						GWarn->Log(TEXT("ID,Object,Class,ClassIdx,Parent,ParentIdx,,Outer,OuterIdx,Archetype,ArchetypeIdx,ObjectFlags,Size,Offset,Object,HashNext,ExportFlags"));
					}
					else
					{
						GWarn->Log(TEXT("--------------------------------------------"));
						GWarn->Log(TEXT("Export Map"));
						GWarn->Log(TEXT("=========="));
					}

					if (InfoFlags & HUXPKGINFO_Simple)
					{
						TArray<FHuxExportInfo> ExportInfos;
						for (INT ExportIndex = 0; ExportIndex < Linker->ExportMap.Num(); ExportIndex++)
						{
							FHuxExportInfo* Info = new(ExportInfos) FHuxExportInfo;
							Info->Name = Linker->ExportMap(ExportIndex).ObjectName;
							Info->Size = Linker->ExportMap(ExportIndex).SerialSize;
						}

						if (ExportInfos.Num() > 0)
						{
							Sort<USE_COMPARE_CONSTREF(FHuxExportInfo, HuxleyGame22)>(&ExportInfos(0), ExportInfos.Num());	// 0x111670C0

							// field widths: digits of the count and of the biggest size
							const INT IndexWidth = appItoa(ExportInfos.Num()).Len();		// 0x109707D0
							const INT SizeWidth = appItoa(ExportInfos(0).Size).Len();
							for (INT InfoIndex = 0; InfoIndex < ExportInfos.Num(); InfoIndex++)
							{
								GWarn->Logf(TEXT("  %*i) %*i %s"), IndexWidth, InfoIndex, SizeWidth, ExportInfos(InfoIndex).Size, *ExportInfos(InfoIndex).Name.ToString());
							}
						}
					}
					else
					{
						for (INT ExportIndex = 0; ExportIndex < Linker->ExportMap.Num(); ExportIndex++)
						{
							FObjectExport& Export = Linker->ExportMap(ExportIndex);
							if (Export.OuterIndex != ROOTPACKAGE_INDEX && (InfoFlags & HUXPKGINFO_Outermost))
							{
								continue;
							}

							if (!(InfoFlags & HUXPKGINFO_Csv))
							{
								GWarn->Log(TEXT("\t*************************"));
								GWarn->Logf(TEXT("\tExport %d: '%s'"), ExportIndex, *Export.ObjectName.ToString());
							}

							const FName ClassName = HuxLinkerResourceName(Linker, Export.ClassIndex, FName((EName)677));	// 677 = NAME_Class
							const FName ParentName = HuxLinkerResourceName(Linker, Export.SuperIndex, NAME_None);
							const FName OuterName = HuxLinkerResourceName(Linker, Export.OuterIndex, NAME_None);
							const FName ArchetypeName = HuxLinkerResourceName(Linker, Export.ArchetypeIndex, NAME_None);

							if (InfoFlags & HUXPKGINFO_Csv)
							{
								GWarn->Logf(TEXT("%d,%s,%s,%i,%s,%d,%s,%d,%s,%d,0x%016I64X,%d,%d,%s,%d,%x"),
									ExportIndex,
									*Export.ObjectName.ToString(),
									*ClassName.ToString(),
									Export.ClassIndex,
									*ParentName.ToString(),
									Export.SuperIndex,
									*OuterName.ToString(),
									Export.OuterIndex,
									*ArchetypeName.ToString(),
									Export.ArchetypeIndex,
									Export.ObjectFlags,
									Export.SerialSize,
									Export.SerialOffset,
									Export._Object ? TEXT("VALID") : TEXT("NULL"),
									Export._iHashNext,
									Export.ExportFlags);
							}
							else
							{
								GWarn->Logf(TEXT("\t\t       Class: '%s' (%i)"), *ClassName.ToString(), Export.ClassIndex);
								GWarn->Logf(TEXT("\t\t      Parent: '%s' (%d)"), *ParentName.ToString(), Export.SuperIndex);
								GWarn->Logf(TEXT("\t\t       Outer: '%s' (%d)"), *OuterName.ToString(), Export.OuterIndex);
								GWarn->Logf(TEXT("\t\t   Archetype: '%s' (%d)"), *ArchetypeName.ToString(), Export.ArchetypeIndex);
								GWarn->Logf(TEXT("\t\t ObjectFlags: 0x%016I64X"), Export.ObjectFlags);
								GWarn->Logf(TEXT("\t\t        Size: %d"), Export.SerialSize);
								GWarn->Logf(TEXT("\t\t      Offset: %d"), Export.SerialOffset);
								GWarn->Logf(TEXT("\t\t     _Object: %s"), Export._Object ? TEXT("VALID") : TEXT("NULL"));
								GWarn->Logf(TEXT("\t\t  _iHashNext: %d"), Export._iHashNext);
								GWarn->Logf(TEXT("\t\t ExportFlags: %x"), Export.ExportFlags);
							}

							if (Export.ComponentMap.Num() > 0 && !(InfoFlags & HUXPKGINFO_Csv))
							{
								GWarn->Log(TEXT("\t\tComponentMap:"));
								INT ComponentIndex = 0;
								for (TMap<FName, INT>::TIterator It(Export.ComponentMap); It; ++It)
								{
									GWarn->Logf(TEXT("\t\t\t%i) %s (%i)"), ComponentIndex++, *It.Key().ToString(), It.Value());
								}
							}
						}
					}
				}
			}

			// RF_Native (0x0400000000000000), full purge: runs once per package, also when it did not load
			UObject::CollectGarbage(RF_Native, TRUE);	// 0x109DB7C0
		}
	}

	return 0;
}

/*-----------------------------------------------------------------------------
	Compiler-generated IMPLEMENT_CLASS pieces in this range (listed in HuxleyGame_22.NOTES.md, not written as source):
	0x11180410  UHuxleyActorFactoryCharacter  InitializePrivateStaticClass   (super = UHuxleyActorFactory)
	0x11180520  UHuxleyActorFactoryCharacter  HasParentClassChanged (vtable slot 1)
	0x11180560  UHuxleyActorChannel           GetPrivateStaticClass(Package)  (C++-only class, size 248, config "Engine")
	0x11180670  UHuxleyActorFactoryEnemyID    InitializePrivateStaticClass   (super = UHuxleyActorFactory)
	0x11180780  UHuxleyActorFactoryEnemyID    HasParentClassChanged (vtable slot 1)
	0x111807C0  UHuxleyActorFactoryEnemyAI    InitializePrivateStaticClass   (super = UHuxleyActorFactory)
-----------------------------------------------------------------------------*/
