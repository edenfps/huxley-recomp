// HuxleyCommandlet_02.cpp - huxleycommandlet.cpp reconstruction, slice 02 (idx 8-44, 0x110FAD90 - 0x110FC330, 37 functions).
// Written: UCheckLocCommandlet::Main (0x110FC330), the four commandlet InitializeIntrinsicPropertyValues functions (0x110F5670-0x110F5730,
// which sit just before the file's address range, are unattributed in assign.tsv and are only referenced by this slice's
// IMPLEMENT_CLASS pieces) and the IMPLEMENT_CLASS of the four commandlets (registered via RegisterHuxleyEdCommandletClasses). Everything else in the slice is compiler-generated and is listed in
// HuxleyCommandlet_02.NOTES.md and at the end of this file.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyCommandlet_02.types.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	IMPLEMENT_CLASS of the four commandlets (exe 0x110FB080 CheckLoc, 0x110FB180 ConvertINI, 0x110FB280 ConvertText,
	0x110FB9D0 FixReference; HuxleyCommandlet.cpp lines 9, 10, 11, 8). Every one registers with UClass(EC_StaticConstructor,
	size 132 (FixReference 2220), StaticClassFlags 0x10000008, platform flags 0, name, package "HuxleyEd", config "Engine",
	RF flags 0x408408400004000, InternalConstructor, StaticConstructor = the empty UObject one (nullsub_8),
	InitializeIntrinsicPropertyValues = the four functions below). The classes live in package "HuxleyEd" (the exe's registrant
	0x110E7780 passes that string), not HuxleyGame; they are native-only, HuxleyEd.u does not declare them.
-----------------------------------------------------------------------------*/
IMPLEMENT_CLASS(UCheckLocCommandlet);
IMPLEMENT_CLASS(UConvertINICommandlet);
IMPLEMENT_CLASS(UConvertTextCommandlet);
IMPLEMENT_CLASS(UFixReferenceCommandlet);

// The classes are small: sizes must match the exe's UClass constructor calls.
template<int Ours, int Exe> struct HuxCommandletSizeIs { static_assert(Ours == Exe, "commandlet class size differs from the exe"); };
template struct HuxCommandletSizeIs<sizeof(UCheckLocCommandlet), 132>;
template struct HuxCommandletSizeIs<sizeof(UConvertINICommandlet), 132>;
template struct HuxCommandletSizeIs<sizeof(UConvertTextCommandlet), 132>;
template struct HuxCommandletSizeIs<sizeof(UFixReferenceCommandlet), 2220>;

/**
 * Registrants of the four commandlets, in the order the exe's AutoInitializeRegistrantsHuxleyEd (0x110E7780) registers them:
 * they are its first four entries (CheckLoc, ConvertINI, ConvertText, FixReference), before the GenericBrowserType classes.
 * Called by the engine's AutoInitializeRegistrantsHuxleyEd (UnrealEd/Src/Port3240_HuxleyEd.cpp), which cannot see these
 * recomp-side classes; the symbol is resolved at the final link.
 */
void RegisterHuxleyEdCommandletClasses()
{
	UCheckLocCommandlet::StaticClass();
	UConvertINICommandlet::StaticClass();
	UConvertTextCommandlet::StaticClass();
	UFixReferenceCommandlet::StaticClass();
}

/*-----------------------------------------------------------------------------
	InitializeIntrinsicPropertyValues of the four commandlets (the 12th UClass constructor argument of each IMPLEMENT_CLASS;
	they are named "StaticConstructor" in the slice notes, the real StaticConstructor argument is the empty UObject one).
	The exe writes the 5-bit UCommandlet flag group at this+0x80 in one go: flags = (flags & ~8) | 0x17, i.e.
	IsServer=1, IsClient=1, IsEditor=1, LogToConsole=0, ShowErrorCount=1 (bit order as in the .uc). Same value for all four
	(the BEGIN_COMMANDLET/END_COMMANDLET InitializeIntrinsicPropertyValues).
-----------------------------------------------------------------------------*/

// 0x110F5670  UFixReferenceCommandlet::InitializeIntrinsicPropertyValues
void UFixReferenceCommandlet::InitializeIntrinsicPropertyValues()
{
	IsServer = 1;
	IsClient = 1;
	IsEditor = 1;
	LogToConsole = 0;
	ShowErrorCount = 1;
}

// 0x110F56B0  UCheckLocCommandlet::InitializeIntrinsicPropertyValues
void UCheckLocCommandlet::InitializeIntrinsicPropertyValues()
{
	IsServer = 1;
	IsClient = 1;
	IsEditor = 1;
	LogToConsole = 0;
	ShowErrorCount = 1;
}

// UConvertINICommandlet::Main: vtable 0x11F25954 slot 69 points at 0x10915960, an empty unoptimized body (push ebp / mov ebp,esp /
// ... / ret 4) that ICF shares with other empty one-argument functions: the shipped commandlet does nothing.
INT UConvertINICommandlet::Main(const FString& Params)
{
	return 0;
}

// 0x110F56F0  UConvertINICommandlet::InitializeIntrinsicPropertyValues
void UConvertINICommandlet::InitializeIntrinsicPropertyValues()
{
	IsServer = 1;
	IsClient = 1;
	IsEditor = 1;
	LogToConsole = 0;
	ShowErrorCount = 1;
}

// 0x110F5730  UConvertTextCommandlet::InitializeIntrinsicPropertyValues
void UConvertTextCommandlet::InitializeIntrinsicPropertyValues()
{
	IsServer = 1;
	IsClient = 1;
	IsEditor = 1;
	LogToConsole = 0;
	ShowErrorCount = 1;
}

/*-----------------------------------------------------------------------------
	UCheckLocCommandlet::Main        0x110FC330   vtable +276 (slot 69)   retn 4

	Checks that every localization key exists in every language, in three parts. Params is not used.

	Part 1 "Checking Localization Texts ...": two passes over every language extension (GKnownLanguageExtensions, all of
	them, INT included) and every USystem::LocalizationPaths entry. For each "<path>\<ext>" directory it lists the non-package
	files (appFindFilesInDirectory(.., FALSE, TRUE)) and for every file reads every config section.
	  pass 0: all "Section.Key" names of the file are added to the package's key set (the union over all languages);
	  pass 1: they are added to a per-file set instead, and every key of the package's set that is missing from the file is
	          reported ("%s is missing in %s.%s": key, package, extension); when the file was processed the package is marked as
	          found for this extension; after the paths loop every package that was not found for the extension is reported
	          ("Localization file %s.%s is missing").
	Part 2 "Checking Localization Packages ...": walks GPackageFileCache's package list; a base name that ends with one of
	the language extensions (index 1 onwards, INT skipped) and contains a "_" is grouped under the text before its last "_".
	Part 3: SetLanguage("int"), then two passes over the groups x all extensions: load the localized package
	(<group>_<ext>, or <group> itself for "int"); pass 0 collects the names of its public objects (not redirectors) as the
	group's key set; pass 1 checks that every collected name exists as an object ("%s is missing in %s"). A garbage
	collection (keep RF_Native) follows every loaded package.

	Exe quirks reproduced: in pass 1 a file whose package was never seen in pass 0 hits check(Package) (HuxleyCommandlet.cpp:850)
	because the package is only created in pass 0; part 3 inserts an empty key when an object path has no "." (Split fails and
	the result is used anyway); the INT package of a group is loaded under the plain group name.
-----------------------------------------------------------------------------*/
INT UCheckLocCommandlet::Main(const FString& Params)
{
	// The "is this log name suppressed" test before each inlined debugf/Logf is FName::SafeSuppressed (0x10908450);
	// 760 = NAME_Log, 789 = NAME_Error in the 490 name table (same numbers in the exe).
	if (!FName::SafeSuppressed(NAME_Log))
		GLog->Logf(NAME_Log, TEXT("Checking Localization Texts ..."));

	// 0x110FBEB0/0x110FBAD0 = Set/Add of this map (value type FCheckLocTextPackage, pair = 48 bytes).
	TMap<FString, FCheckLocTextPackage> Packages;

	for (INT Pass = 0; Pass < 2; Pass++)
	{
		for (INT LangIndex = 0; GKnownLanguageExtensions[LangIndex]; LangIndex++)
		{
			const TCHAR* Ext = GKnownLanguageExtensions[LangIndex];
			TMap<FString, INT> FoundPackages;		// packages that had a file for this extension (filled in pass 1 only)

			for (INT PathIndex = 0; PathIndex < GSys->LocalizationPaths.Num(); PathIndex++)	// GSys +0xE8 data / +0xEC num
			{
				TArray<FString> Files;
				FString Dir = FString::Printf(TEXT("%s\\%s"), *GSys->LocalizationPaths(PathIndex), Ext);
				appFindFilesInDirectory(Files, *Dir, FALSE, TRUE);		// 0x109756E0

				for (INT FileIndex = 0; FileIndex < Files.Num(); FileIndex++)
				{
					FString File = Files(FileIndex);
					TMap<FString, INT> FileKeys;		// "Section.Key" names present in this file (used in pass 1)

					FString PackageName = FFilename(File).GetBaseFilename(TRUE);		// 0x10972410
					FCheckLocTextPackage* Package = Packages.Find(*PackageName);		// 0x110F5E60

					if (Pass == 0 && !Package)
					{
						Package = &Packages.Set(*PackageName, FCheckLocTextPackage());
						check(Package);							// HuxleyCommandlet.cpp:845
						Package->Name = PackageName;
					}
					check(Package);								// HuxleyCommandlet.cpp:850

					TArray<FString> SectionNames;
					GConfig->GetSectionNames(*File, SectionNames);		// FConfigCache vtable +40

					for (INT SectionIndex = 0; SectionIndex < SectionNames.Num(); SectionIndex++)
					{
						TArray<FString> Section;
						GConfig->GetSection(*SectionNames(SectionIndex), Section, *File);		// FConfigCache vtable +20

						for (INT EntryIndex = 0; EntryIndex < Section.Num(); EntryIndex++)
						{
							FString Entry = Section(EntryIndex);
							FString Key;
							const INT Equals = Entry.InStr(TEXT("="));
							if (Equals >= 0)
							{
								Key = Entry.Left(Equals);
								Key = FString::Printf(TEXT("%s.%s"), *SectionNames(SectionIndex), *Key);
								if (Pass == 0)
									Package->Keys.Set(*Key, 1);		// 0x109CA310 on the package's key map
								else
									FileKeys.Set(*Key, 1);			// same function on the per-file map
							}
						}
					}

					if (Pass == 1)
					{
						for (TMap<FString, INT>::TIterator It(Package->Keys); It; ++It)
						{
							FString Key = It.Key();
							if (!FileKeys.Find(*Key) && !FName::SafeSuppressed(NAME_Error))		// 0x109C9630
								GLog->Logf(NAME_Error, TEXT("%s is missing in %s.%s"), *It.Key(), *PackageName, Ext);
						}
						FoundPackages.Set(*PackageName, 1);
					}
				}
			}

			if (Pass == 1)
			{
				for (TMap<FString, FCheckLocTextPackage>::TIterator It(Packages); It; ++It)
				{
					if (!FoundPackages.Find(*It.Key()) && !FName::SafeSuppressed(NAME_Error))
						GLog->Logf(NAME_Error, TEXT("Localization file %s.%s is missing"), *It.Key(), Ext);
				}
			}
		}
	}

	if (!FName::SafeSuppressed(NAME_Log))
		GLog->Logf(NAME_Log, TEXT("Checking Localization Packages ..."));

	// 0x110FBF60/0x110FBB70 = Set/Add of this map (value type FCheckLocPackageGroup, pair = 48 bytes).
	TMap<FString, FCheckLocPackageGroup> PackageGroups;

	TArray<FString> PackageFiles = GPackageFileCache->GetPackageFileList();		// FPackageFileCache vtable +12
	for (INT PackageIndex = 0; PackageIndex < PackageFiles.Num(); PackageIndex++)
	{
		FString BaseName = FFilename(PackageFiles(PackageIndex)).GetBaseFilename(TRUE);

		// The loop starts at index 1: the first language (INT) is skipped (exe reads &GKnownLanguageExtensions[1] = 0x1235D50C).
		for (INT LangIndex = 1; GKnownLanguageExtensions[LangIndex]; LangIndex++)
		{
			const TCHAR* Ext = GKnownLanguageExtensions[LangIndex];
			if (BaseName.Right(appStrlen(Ext)) == Ext)			// _wcsicmp(...) == 0
			{
				FString GroupName;
				const INT Underscore = BaseName.InStr(TEXT("_"), TRUE);		// 0x10903BE0(_, bSearchFromEnd = 1, bIgnoreCase = 0)
				if (Underscore >= 0)
				{
					GroupName = BaseName.Left(Underscore);

					if (!FName::SafeSuppressed(NAME_Log))
						GLog->Logf(NAME_Log, TEXT("Localization Package %s found"), *BaseName);

					if (!PackageGroups.Find(*GroupName))			// 0x110F5F00
					{
						FCheckLocPackageGroup& Group = PackageGroups.Set(*GroupName, FCheckLocPackageGroup());
						Group.Base = BaseName;
					}
				}
			}
		}
	}

	UObject::SetLanguage(TEXT("int"));		// 0x109A1B60

	for (INT Pass = 0; Pass < 2; Pass++)
	{
		UObject::ResetLoaders(NULL);		// 0x109A7D70

		for (TMap<FString, FCheckLocPackageGroup>::TIterator GroupIt(PackageGroups); GroupIt; ++GroupIt)
		{
			FString GroupName = GroupIt.Key();
			FCheckLocPackageGroup& Group = GroupIt.Value();

			for (INT LangIndex = 0; GKnownLanguageExtensions[LangIndex]; LangIndex++)
			{
				const TCHAR* Ext = GKnownLanguageExtensions[LangIndex];

				FString LocalizedName = FFilename(GroupName).GetLocalizedFilename(Ext);		// 0x10972620
				if (appStricmp(Ext, TEXT("int")) == 0)
					LocalizedName = GroupName;

				UPackage* Pkg = UObject::LoadPackage(NULL, *LocalizedName, LOAD_NoWarn);		// 0x109AE840
				if (Pkg)
				{
					if (Pass != 0)
					{
						for (TMap<FString, INT>::TIterator KeyIt(Group.Keys); KeyIt; ++KeyIt)
						{
							FString ObjectPath = LocalizedName + TEXT(".") + KeyIt.Key();
							if (!UObject::StaticFindObject(UObject::StaticClass(), ANY_PACKAGE, *ObjectPath, FALSE)	// 0x109A3620
								&& !FName::SafeSuppressed(NAME_Error))
								GLog->Logf(NAME_Error, TEXT("%s is missing in %s"), *KeyIt.Key(), *LocalizedName);
						}
					}
					else
					{
						for (FObjectIterator It(UObject::StaticClass()); It; ++It)		// 0x10909840 / 0x10908480
						{
							UObject* Obj = *It;
							// 3240 object-flag high dword bit 4 = RF_Public; 0x10A2BE90 = UObjectRedirector::StaticClass()
							if (Obj->IsIn(Pkg) && Obj->HasAnyFlags(RF_Public) && !Obj->GetClass()->IsChildOf(UObjectRedirector::StaticClass()))
							{
								FString SubName;
								Obj->GetPathName().Split(TEXT("."), NULL, &SubName);		// 0x109A2A90, 0x1090B610
								Group.Keys.Set(*SubName, 1);
							}
						}
					}

					UObject::CollectGarbage(RF_Native, TRUE);		// 0x109DB7C0(0, 0x4000000, 1)
				}
			}
		}
	}

	return 0;
}

/*-----------------------------------------------------------------------------
	Generated, not written as source (kind per address; full table in HuxleyCommandlet_02.NOTES.md):
	  0x110FAD90 0x110FAE70 0x110FAF50 0x110FB670   inline constructors of the four commandlets (UObject::UObject(); vtable; sets
	                                                RF_?0x4000 in ObjectFlags unless RF_ClassDefaultObject; FixReference also zeroes its members)
	  0x110FAE40 0x110FAF20 0x110FB000 0x110FB770   scalar deleting destructors (slot 2); 0x110FB700 = FixReference destructor body
	  0x110FB050 0x110FB9C0                         InternalConstructor (CheckLoc, FixReference); 0x110FB060 / 0x110FB070 (ConvertINI,
	                                                ConvertText) are the same thunk but are not in the decompile dump
	  0x110FB080 0x110FB180 0x110FB280 0x110FB9D0   GetPrivateStaticClass (IMPLEMENT_CLASS, HuxleyCommandlet.cpp lines 9, 10, 11, 8)
	  0x110FB3A0 0x110FB410 0x110FB590 0x110FB600   struct / pair destructors
	  0x110FB460                                    TMap<FString,INT>::operator= (generated)
	  0x110FB490 0x110FB510 0x110FB7A0 0x110FB810   struct copy constructors / operator=
	  0x110FB880 0x110FB8E0                         TMapBase pair constructors
	  0x110FBAD0 0x110FBB70 0x110FBEB0 0x110FBF60   TMap::Add / TMap::Set
	  0x110FBC10 0x110FBD60 0x110FC010 0x110FC0A0   TArray<pair>::Remove / Empty
	  0x110FC210 0x110FC2B0                         TMapBase::Empty
-----------------------------------------------------------------------------*/

// Retail class sizes (UClass::UClass InSize pushed by GetPrivateStaticClass; ctor addresses from Work/coverage/vtdiff_tools/retail_vt2.json)
static_assert( sizeof(UCheckLocCommandlet) == 132, "UCheckLocCommandlet: retail size 132 (ctor 0x110FB050)" );
static_assert( sizeof(UConvertINICommandlet) == 132, "UConvertINICommandlet: retail size 132 (ctor 0x110FB060)" );
