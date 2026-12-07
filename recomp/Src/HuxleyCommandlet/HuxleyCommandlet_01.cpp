// HuxleyCommandlet_01.cpp - huxleycommandlet.cpp, slice 01 (idx 1-7, 0x110F7030 - 0x110F8E80): UConvertTextCommandlet::Main,
// the import rewriter, UFixReferenceCommandlet::FixupLinker / GetOrLoadPackage / Main and the FixupImportMap hook.
// These are Webzen's content-maintenance commandlets, not part of the server or the dummy clients.
// Every function keeps its // 0xADDR. Names are ours unless said otherwise (see NOTES). The exe's own source file name in its
// assert texts is ".\Src\HuxleyCommandlet.cpp"; the line numbers it reports are kept in the comments.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyCommandlet_01.types.h"

/*-----------------------------------------------------------------------------
	Globals and helpers
-----------------------------------------------------------------------------*/

void (*GFixupImportMapCallback)(ULinkerLoad* Linker);		// 0x123D28B0 (owned by the engine, ULinkerLoad::FixupImportMap)
UFixReferenceCommandlet* FixRefCommandlet = NULL;			// 0x123EE564
INT GHuxleyForceUnicodeSave;								// 0x123B68C4 (owned by appSaveStringToFile 0x1096F6E0)

// Log names the exe's commandlet code uses (indices into the 3240 name table; same convention as the other slices): the exe tests
// !GInitialized || !(Names(N)->Flags & 0x1000) (= FName::SafeSuppressed) before most of its Logf calls.
#define HXC_NAME_LOG		((EName)760)	// plain log line
#define HXC_NAME_ERROR		((EName)789)	// NAME_Error (HuxleySubsystem_05 notes)
#define HXC_NAME_WARN		((EName)767)	// "No Reference Fix list specified" / "No packages found" (real name unknown, also used by HuxDrawText)
#define HXC_NAME_MARK		((EName)90)		// the "1111" / "0100" / "" marker lines around sections (real name unknown)

// The exe reads the word at GWarn+0x14 before and after loading a package and only saves when it did not change. In the
// reference FFeedbackContext layout that offset is inside Warnings (+0x0C), in 3240 it is most likely Errors.Num().
#define HXC_GWARN_ERRORCOUNT()	(GWarn->Errors.Num())	// exe GWarn+0x14; our FFeedbackContext layout differs, use the named member

// 0x110F7F30 stdcall. Point import ImportIndex of the linker at NewPath. NewPath is "Package[.Group].Name" (the part before the
// last dot becomes the import's outer package, found or added through HxFixRef_FindOrAddImportPackage) or a bare package name.
// For a path with a package part the target object is loaded and its class/package/linker are copied into the import; for a bare
// name the package itself is loaded and the import becomes a Core.Package import. Fails hard (appErrorf) when the target
// does not exist.
void HxFixRef_RewriteImport(ULinkerLoad* Linker, INT ImportIndex, const FString* NewPath)
{
	FString PackagePart, ObjectPart;
	if (!NewPath->Split(TEXT("."), &PackagePart, &ObjectPart, TRUE))
	{
		ObjectPart = *NewPath;
		PackagePart = TEXT("");
	}
	INT OuterIndex = -1 - HxFixRef_FindOrAddImportPackage(Linker, &PackagePart);		// may add an import: fetch the entry after it
	FObjectImport& Import = Linker->ImportMap(ImportIndex);
	Import.XObject = NULL;
	Import.ObjectName = FName(*ObjectPart, FNAME_Add, TRUE);
	Import.OuterIndex = OuterIndex;
	if (appStricmp(*PackagePart, TEXT("")) != 0)
	{
		UObject* Target = UObject::StaticLoadObject(UObject::StaticClass(), NULL, **NewPath, NULL, 0, NULL, TRUE);
		if (!Target)
		{
			Target = UObject::StaticLoadObject(UClass::StaticClass(), NULL, **NewPath, NULL, 0, NULL, TRUE);		// LoadObject<UClass>
			if (!Target)
			{
				appErrorf(TEXT("Cannot find Target Object %s"), **NewPath);		// HuxleyCommandlet.cpp:258
			}
		}
		ULinkerLoad* TargetLinker = Target->GetLinker();
		Import.SourceLinker = TargetLinker;
		// 0x109B5670 / 0x109B54B0 are called on the object's own linker (NULL for a native-only object: the exe would crash)
		Import.ClassName = TargetLinker->GetExportClassName(Target->GetLinkerIndex());
		Import.ClassPackage = TargetLinker->GetExportClassPackage(Target->GetLinkerIndex());
		Import.SourceIndex = Target->GetLinkerIndex();
	}
	else
	{
		UPackage* Package = UObject::LoadPackage(NULL, *ObjectPart, 0);
		if (!Package)
		{
			appErrorf(TEXT("Cannot find Target Package %s"), *ObjectPart);		// HuxleyCommandlet.cpp:244
		}
		UObject::BeginLoad();
		Import.SourceLinker = UObject::GetPackageLinker(Package, *ObjectPart, LOAD_Verify, NULL, NULL);
		UObject::EndLoad();
		Import.SourceIndex = Package->GetLinkerIndex();
		Import.ClassName = FName(NAME_Package);		// the exe stores the raw name indices 674 (class "Package") and 20 (package "Core")
		Import.ClassPackage = FName(NAME_Core);
	}
}

/*-----------------------------------------------------------------------------
	UConvertTextCommandlet
-----------------------------------------------------------------------------*/

// 0x110F7030  slot 69 (+276). "HuxleyEditor ConvertText <files...> [-SavePath=dir] [-Decrypt]": re-saves text files (ini/int/txt)
// through appSaveStringToFile (which in this build writes Webzen's 0xFFFF 0xFEFF unicode form unless -Decrypt is given), into
// SavePath when one is given. A file whose converted bytes are identical to the existing target is left alone; a read-only
// target is checked out through source control first. `this` is not used.
INT UConvertTextCommandlet::Main(const FString& Params)
{
	// The command line is tokenised here by an inlined copy of UCommandlet::ParseCommandLine that keeps only the tokens
	// that do not start with '-' and drops the switches (a leading '/' does not make a switch here).
	const TCHAR* Parms = *Params;
	TArray<FString> Tokens;
	FString NextToken;
	while (ParseToken(Parms, NextToken, 0))
	{
		if (appStricmp(*NextToken.Left(1), TEXT("-")) != 0)
		{
			Tokens.AddItem(NextToken);
		}
	}

	FString SavePath;
	Parse(*Params, TEXT("-SavePath="), SavePath);
	UBOOL bDecrypt = FALSE;
	if (ParseParam(*Params, TEXT("Decrypt")))
	{
		bDecrypt = TRUE;
	}

	FSourceControlIntegration* SCC = new FSourceControlIntegration;		// operator new(1088, 8) + 0x114DFCF0

	// Expand every token (a file mask) into full file names.
	TArray<FString> FilesToConvert;
	for (INT TokenIndex = 0; TokenIndex < Tokens.Num(); TokenIndex++)
	{
		FString Token = Tokens(TokenIndex);
		TArray<FString> Found;
		GFileManager->FindFiles(Found, *Token, 1, 0);
		for (INT FoundIndex = 0; FoundIndex < Found.Num(); FoundIndex++)
		{
			FilesToConvert.AddItem(FFilename(Token).GetPath() + TEXT("\\") + Found(FoundIndex));
		}
	}

	for (INT FileIndex = 0; FileIndex < FilesToConvert.Num(); FileIndex++)
	{
		FString File = FilesToConvert(FileIndex);
		FString FileText;
		if (!appLoadFileToString(FileText, *File, GFileManager, 0))
		{
			GWarn->Logf(HXC_NAME_ERROR, TEXT("cannot load file %s"), *File);
			continue;
		}

		FString SourceFile = File;
		FString TargetFile;
		if (SavePath.Len() > 0)
		{
			TargetFile = SavePath + TEXT("\\") + FFilename(SourceFile).GetCleanFilename();
		}
		else
		{
			TargetFile = File;
		}

		GWarn->Logf(TEXT("Converting %s to %s ..."), *File, *TargetFile);

		// Write the converted text to texttemp.tmp with the unicode switch set (cleared when -Decrypt), then compare it with the target.
		INT SavedSwitch = GHuxleyForceUnicodeSave;
		GHuxleyForceUnicodeSave = (bDecrypt == FALSE);
		appSaveStringToFile(FileText, TEXT("texttemp.tmp"), GFileManager);
		GHuxleyForceUnicodeSave = SavedSwitch;

		INT TargetSize = GFileManager->FileSize(*TargetFile);
		if (TargetSize > 0)
		{
			FArchive* SourceReader = GFileManager->CreateFileReader(TEXT("texttemp.tmp"));
			FArchive* TargetReader = GFileManager->CreateFileReader(*TargetFile);
			check(SourceReader);		// HuxleyCommandlet.cpp:161
			check(TargetReader);		// HuxleyCommandlet.cpp:162
			TArray<BYTE> SourceBytes;
			SourceBytes.Add(SourceReader->TotalSize());
			TArray<BYTE> TargetBytes;
			TargetBytes.Add(TargetSize);
			SourceReader->Serialize(SourceBytes.GetData(), SourceReader->TotalSize());
			TargetReader->Serialize(TargetBytes.GetData(), TargetSize);
			delete SourceReader;
			delete TargetReader;
			if (SourceBytes.Num() == TargetBytes.Num())
			{
				INT ByteIndex = 0;
				while (ByteIndex < TargetSize && SourceBytes(ByteIndex) == TargetBytes(ByteIndex))
				{
					ByteIndex++;
				}
				if (ByteIndex >= TargetSize)
				{
					GWarn->Logf(HXC_NAME_LOG, TEXT("Target file %s is already converted"), *TargetFile);
					continue;
				}
			}
		}

		if (GFileManager->IsReadOnly(*TargetFile))
		{
			GWarn->Logf(HXC_NAME_LOG, TEXT("checking out %s"), *TargetFile);
			SCC->CheckOut(*TargetFile);
			if (GFileManager->IsReadOnly(*TargetFile))
			{
				GWarn->Logf(HXC_NAME_ERROR, TEXT("failed to check-out"));
				delete SCC;
				return 1;
			}
		}
		GFileManager->Move(*TargetFile, TEXT("texttemp.tmp"), 1, 0, 0);
	}

	delete SCC;
	return 0;
}

/*-----------------------------------------------------------------------------
	UFixReferenceCommandlet
-----------------------------------------------------------------------------*/

// 0x110F8270  thiscall(this = commandlet, Linker). The FixupImportMap hook's worker: for every import of Linker, apply the
// ReferenceFix table twice. First on the import's class ("ClassPackage.ClassName" as the key: the class an import is of can be
// replaced), then on the import's own path (GetImportPath as the key: the imported object can be replaced, but only when its
// class is compatible with the class the import was recorded with). Changes are only logged and counted when the linker being
// fixed is the package the commandlet is currently processing (CurrentPackage), but they are made either way.
void UFixReferenceCommandlet::FixupLinker(ULinkerLoad* Linker)
{
	for (INT ImportIndex = 0; ImportIndex < Linker->ImportMap.Num(); ImportIndex++)
	{
		FString ImportPath;
		HxFixRef_GetImportPath(&ImportPath, Linker, ImportIndex);
		FString ClassFullName = FString::Printf(TEXT("%s.%s"),
			*Linker->ImportMap(ImportIndex).ClassPackage.ToString(), *Linker->ImportMap(ImportIndex).ClassName.ToString());

		FString* ClassFix = ReferenceFix.Find(ClassFullName);
		if (ClassFix)
		{
			FString NewClassPackage, NewClassName;
			ClassFix->Split(TEXT("."), &NewClassPackage, &NewClassName, TRUE);
			Linker->ImportMap(ImportIndex).ClassPackage = FName(*NewClassPackage, FNAME_Add, TRUE);
			Linker->ImportMap(ImportIndex).ClassName = FName(*NewClassName, FNAME_Add, TRUE);
			if (appStricmp(*Linker->Filename, CurrentPackage) == 0)
			{
				if (!FName::SafeSuppressed(HXC_NAME_LOG))
				{
					GWarn->Logf(HXC_NAME_LOG, TEXT("Class Reference to %s changed to %s"), *ClassFullName, **ClassFix);
				}
				bModified = TRUE;
			}
		}

		FString* ObjectFix = ReferenceFix.Find(ImportPath);
		if (ObjectFix)
		{
			UClass* ImportClass = (UClass*)UObject::StaticLoadObject(UClass::StaticClass(), NULL, *ClassFullName, NULL, 0, NULL, TRUE);
			UObject* TargetObject = UObject::StaticLoadObject(UObject::StaticClass(), NULL, **ObjectFix, NULL, LOAD_NoWarn, NULL, TRUE);
			if (!TargetObject)
			{
				TargetObject = UObject::StaticLoadObject(UClass::StaticClass(), NULL, **ObjectFix, NULL, 0, NULL, TRUE);
			}
			UClass* TargetClass = TargetObject ? TargetObject->GetClass() : NULL;
			if (ImportClass && (!TargetClass || !TargetClass->IsChildOf(ImportClass)))
			{
				if (!FName::SafeSuppressed(HXC_NAME_LOG))
				{
					GWarn->Logf(HXC_NAME_LOG, TEXT("Skipping FixRef of %s %s : Incompatible type with %s"), *ClassFullName, *ImportPath, **ObjectFix);
				}
				continue;
			}

			FString NewOuterPath, NewObjectName;
			ObjectFix->Split(TEXT("."), &NewOuterPath, &NewObjectName, TRUE);
			// EXE QUIRK: the import entry's address is taken before HxFixRef_FindOrAddImportPackage runs, which may append an
			// import (and so reallocate ImportMap); the OuterIndex is then written through the stale pointer.
			FObjectImport* Import = &Linker->ImportMap(ImportIndex);
			if (Import->ObjectName == FName(*NewObjectName, FNAME_Add, TRUE))
			{
				Import->OuterIndex = -1 - HxFixRef_FindOrAddImportPackage(Linker, &NewOuterPath);
			}
			else
			{
				HxFixRef_RewriteImport(Linker, ImportIndex, ObjectFix);
			}
			if (UPackage* LinkerPackage = Cast<UPackage>(Linker->LinkerRoot))
			{
				LinkerPackage->MarkPackageDirty(TRUE);
			}
			if (appStricmp(*Linker->Filename, CurrentPackage) == 0)
			{
				if (!FName::SafeSuppressed(HXC_NAME_MARK))
				{
					GWarn->Logf(HXC_NAME_MARK, TEXT("0100"));
				}
				GWarn->Logf(TEXT("   ... Reference to %s changed to %s"), *ImportPath, **ObjectFix);
				if (!FName::SafeSuppressed(HXC_NAME_MARK))
				{
					GWarn->Logf(HXC_NAME_MARK, TEXT(""));
				}
				bModified = TRUE;
			}
		}
	}
}

// 0x110F8C70  thiscall. The package with this name (case-insensitive) from LoadedPackages, or load it quietly (LOAD_NoWarn)
// and remember it. Returns NULL when it cannot be loaded.
UPackage* UFixReferenceCommandlet::GetOrLoadPackage(const TCHAR* PackageName)
{
	for (INT PackageIndex = 0; PackageIndex < LoadedPackages.Num(); PackageIndex++)
	{
		if (appStricmp(*LoadedPackages(PackageIndex)->GetName(), PackageName) == 0)
		{
			return LoadedPackages(PackageIndex);
		}
	}
	UPackage* Package = UObject::LoadPackage(NULL, PackageName, LOAD_NoWarn);
	if (Package)
	{
		LoadedPackages.AddUniqueItem(Package);
	}
	return Package;
}

// 0x110F8D80 is TArray<{FString;FString}>::~TArray (24-byte elements), generated; not written here.

// 0x110F8E10  cdecl. The hook installed in GFixupImportMapCallback while a package is being loaded.
static void FixRefCommandletCallback(ULinkerLoad* Linker)
{
	check(FixRefCommandlet);		// HuxleyCommandlet.cpp:218 (the exe's expression text is "FixRefCommandlet")
	FixRefCommandlet->FixupLinker(Linker);
}

// 0x110F8E80  slot 69 (+276).
//   FixReference [<Old=New> ...] [-MOVEOBJECT] [-AUTOSAVE] [-PACKAGE=<name>]
// The Old=New pairs come from the command line tokens, or (when there are none) from the [ReferenceFix] ini section; a pair's two
// sides are trimmed. With -MOVEOBJECT, first every Old object is moved to New (an object is renamed into the package named by New's
// path, a package's own contents are moved one by one) and the changed packages saved. Then the table is validated (every New
// must exist), and every package (or the one named by -PACKAGE=) is loaded with the import-map hook installed, which rewrites the
// references; a package that changed (and loaded without new errors) is saved through SaveFixedPackage.
// Returns 1 on any early failure, 0 when it ran through. EXE QUIRK: the early returns do not delete the source-control object.
INT UFixReferenceCommandlet::Main(const FString& Params)
{
	TArray<FString> Tokens, Switches;
	FSourceControlIntegration* SCC = new FSourceControlIntegration;
	const TCHAR* Parms = *Params;
	UCommandlet::ParseCommandLine(Parms, Tokens, Switches);

	UBOOL bMoveObjects = FALSE;
	if (ParseParam(Parms, TEXT("MOVEOBJECT")) || ParseParam(Parms, TEXT("MOVEOBJECTS")))
	{
		bMoveObjects = TRUE;
	}
	bAutoSave = FALSE;
	if (ParseParam(Parms, TEXT("AUTOSAVE")))
	{
		bAutoSave = TRUE;
	}

	// Read the table: "Old=New" tokens, else the ini section.
	if (Tokens.Num() != 0)
	{
		for (INT TokenIndex = 0; TokenIndex < Tokens.Num(); TokenIndex++)
		{
			FString Pair = Tokens(TokenIndex), Left, Right;
			if (Pair.Split(TEXT("="), &Left, &Right, TRUE))
			{
				ReferenceFix.Set(*Left.Trim(), *Right.Trim());
			}
		}
	}
	else
	{
		TArray<FString> Lines;
		GConfig->GetSection(TEXT("ReferenceFix"), Lines, GEngineIni);		// FConfigCacheIni slot 5; filename global 0x123A2C18
		for (INT LineIndex = 0; LineIndex < Lines.Num(); LineIndex++)
		{
			FString Pair = Lines(LineIndex), Left, Right;
			if (Pair.Split(TEXT("="), &Left, &Right, TRUE))
			{
				ReferenceFix.Set(*Left.Trim(), *Right.Trim());
			}
		}
	}

	if (ReferenceFix.Num() == 0)
	{
		if (!FName::SafeSuppressed(HXC_NAME_WARN))
		{
			GWarn->Logf(HXC_NAME_WARN, TEXT("No Reference Fix list specified"));
		}
		return 1;
	}

	FixRefCommandlet = this;

	// Optional first pass: move objects.
	if (bMoveObjects)
	{
		if (!FName::SafeSuppressed(HXC_NAME_MARK))
		{
			GWarn->Logf(HXC_NAME_MARK, TEXT("1111"));
		}
		GWarn->Logf(TEXT("Moving Objects ------------------------------------------------"));
		if (!FName::SafeSuppressed(HXC_NAME_MARK))
		{
			GWarn->Logf(HXC_NAME_MARK, TEXT(""));
		}

		TArray<UPackage*> ChangedPackages;
		for (TMap<FString,FString>::TIterator It(ReferenceFix); It; ++It)
		{
			FString SourcePath = It.Key();
			FString TargetPath = It.Value();
			GWarn->Logf(TEXT("Moving Object %s to %s"), *SourcePath, *TargetPath);

			UObject* TargetObject;
			if (TargetPath.InStr(TEXT(".")) != -1)
			{
				TargetObject = UObject::StaticLoadObject(UObject::StaticClass(), NULL, *TargetPath, NULL, LOAD_NoWarn, NULL, TRUE);
			}
			else
			{
				TargetObject = GetOrLoadPackage(*TargetPath);
			}
			// A target that exists must be a package (objects are moved into packages); anything else is left alone.
			if (TargetObject && !TargetObject->IsA(UPackage::StaticClass()))
			{
				GWarn->Logf(TEXT("Target Object %s already exists"), *TargetPath);
				continue;
			}

			UObject* SourceObject;
			if (SourcePath.InStr(TEXT(".")) != -1)
			{
				SourceObject = UObject::StaticLoadObject(UObject::StaticClass(), NULL, *SourcePath, NULL, 0, NULL, TRUE);
			}
			else
			{
				SourceObject = GetOrLoadPackage(*SourcePath);
			}

			if (!SourceObject)
			{
				if (!TargetObject)
				{
					if (!FName::SafeSuppressed(HXC_NAME_ERROR))
					{
						GWarn->Logf(HXC_NAME_ERROR, TEXT("Source Object %s nor Target %s does not exist"), *SourcePath, *TargetPath);
					}
					return 1;		// quirk: SCC leaked
				}
				GWarn->Logf(TEXT("Source Object %s does not exist"), *SourcePath);
				continue;
			}

			// TargetPath = "<TargetPackageName>[.<TargetOuterPath>].<TargetLeaf>"; with no dot all three are the whole path.
			FString TargetPackageName, TargetOuterPath, TargetLeaf;
			TargetPath.Split(TEXT("."), &TargetPackageName, &TargetLeaf, FALSE);
			TargetPath.Split(TEXT("."), &TargetOuterPath, &TargetLeaf, TRUE);
			if (appStricmp(*TargetPackageName, TEXT("")) == 0)
			{
				TargetOuterPath = TargetPath;
				TargetLeaf = TargetOuterPath;
				TargetPackageName = TargetLeaf;
			}

			UPackage* SourcePackage = SourceObject->GetOutermost();
			check(SourcePackage);		// HuxleyCommandlet.cpp:556 (the exe's expression text is "SrcPkg")
			GetOrLoadPackage(*SourcePackage->GetName());
			// PORT3240: retail 0x110F9C68-0x110F9C71 discards GetOrLoadPackage(Target)'s result and calls MarkPackageDirty(TRUE)
			// (0x10980DC0) with ecx = esi = SrcPkg (the GetOutermost result of 0x110F9B7F): the SOURCE package is dirtied.
			GetOrLoadPackage(*TargetPackageName);
			SourcePackage->MarkPackageDirty(TRUE);

			UObject* NewPackage;
			if (!SourceObject->IsA(UPackage::StaticClass()) || SourceObject->IsA(UObjectRedirector::StaticClass()))
			{
				// A single object (or a redirector): rename it into the package named by the target's outer path.
				NewPackage = HuxFindObjectByDottedName(TargetOuterPath);
				check(NewPackage);		// HuxleyCommandlet.cpp:588 (expression text "NewPackage")
				SourceObject->Rename(*TargetLeaf, NewPackage, 0);
				SourceObject->SetFlags(RF_Public | RF_Standalone);
				if (!FName::SafeSuppressed(HXC_NAME_MARK))
				{
					GWarn->Logf(HXC_NAME_MARK, TEXT("0100"));
				}
				GWarn->Logf(TEXT("   ... Object %s added to %s"), *SourceObject->GetName(), *SourceObject->GetOuter()->GetFullName());
				if (!FName::SafeSuppressed(HXC_NAME_MARK))
				{
					GWarn->Logf(HXC_NAME_MARK, TEXT(""));
				}
			}
			else
			{
				// A package: move everything inside it (redirectors stay behind) into the target package.
				NewPackage = HuxFindObjectByDottedName(TargetPath);
				check(NewPackage);		// HuxleyCommandlet.cpp:569 (expression text "NewPackage")
				for (TObjectIterator<UObject> ObjIt; ObjIt; ++ObjIt)
				{
					UObject* Object = *ObjIt;
					if (Object->IsIn(SourceObject) && !Object->IsA(UObjectRedirector::StaticClass()))
					{
						UObject* NewOuter = NewPackage;
						if (Object->GetOuter() != SourceObject)
						{
							NewOuter = Object->GetOuter();
						}
						Object->Rename(*Object->GetName(), NewOuter, 0);
						Object->SetFlags(RF_Public | RF_Standalone);
						GWarn->Logf(TEXT("Object %s added to %s"), *Object->GetName(), *Object->GetOuter()->GetFullName());
					}
				}
			}
			ChangedPackages.AddUniqueItem(NewPackage->GetOutermost());
			ChangedPackages.AddUniqueItem(SourcePackage);
		}

		for (INT PackageIndex = 0; PackageIndex < ChangedPackages.Num(); PackageIndex++)
		{
			UPackage* ChangedPackage = ChangedPackages(PackageIndex);
			if (ChangedPackage && ChangedPackage->IsDirty())
			{
				SaveFixedPackage(ChangedPackage, SCC);
			}
		}
	}

	// Every reference target must exist.
	for (TMap<FString,FString>::TIterator It(ReferenceFix); It; ++It)
	{
		FString Target = It.Value();
		UObject* TargetObject;
		if (Target.InStr(TEXT(".")) != -1)
		{
			TargetObject = UObject::StaticLoadObject(UObject::StaticClass(), NULL, *Target, NULL, LOAD_NoWarn, NULL, TRUE);
		}
		else
		{
			TargetObject = UObject::LoadPackage(NULL, *Target, LOAD_NoWarn);
		}
		if (!TargetObject)
		{
			if (!UObject::StaticLoadObject(UClass::StaticClass(), NULL, *Target, NULL, LOAD_NoWarn, NULL, TRUE))
			{
				if (!FName::SafeSuppressed(HXC_NAME_ERROR))
				{
					GWarn->Logf(HXC_NAME_ERROR, TEXT("Cannot find Reference Target %s"), *Target);
				}
				return 1;		// quirk: SCC leaked
			}
		}
	}

	if (!FName::SafeSuppressed(HXC_NAME_MARK))
	{
		GWarn->Logf(HXC_NAME_MARK, TEXT("1111"));
	}
	GWarn->Logf(TEXT("Fixing References ----------------------------------------------"));
	if (!FName::SafeSuppressed(HXC_NAME_MARK))
	{
		GWarn->Logf(HXC_NAME_MARK, TEXT(""));
	}

	// Which packages: -PACKAGE=name, else everything the package file cache knows.
	TArray<FString> Packages;
	FString PackageParam;
	if (Parse(Parms, TEXT("-PACKAGE="), PackageParam))
	{
		FString PackageFilename;
		GPackageFileCache->FindPackageFile(*PackageParam, NULL, PackageFilename);		// result ignored: an unknown name is queued with an empty file name
		Packages.AddItem(PackageFilename);
	}
	else
	{
		Packages = GPackageFileCache->GetPackageFileList();
		if (Packages.Num() == 0)
		{
			if (!FName::SafeSuppressed(HXC_NAME_WARN))
			{
				GWarn->Logf(HXC_NAME_WARN, TEXT("No packages found"));
			}
			return 1;		// quirk: SCC leaked
		}
	}

	for (INT PackageIndex = 0; PackageIndex < Packages.Num(); PackageIndex++)
	{
		FString PackageFile = Packages(PackageIndex);
		if (!FName::SafeSuppressed(HXC_NAME_LOG))
		{
			GWarn->Logf(HXC_NAME_LOG, TEXT("Loading %s"), *PackageFile);
		}
		// wcscpy_s into the 1024-character buffer: a longer path triggers the CRT's invalid-parameter handler.
		wcscpy_s(CurrentPackage, 0x400, *PackageFile);
		FString FullPackageFile = appConvertRelativePathToFull(PackageFile);

		// Make sure no linker of this file is still open (an open one would not run the import-map hook again).
		for (TObjectIterator<ULinkerLoad> LinkerIt; LinkerIt; ++LinkerIt)
		{
			ULinkerLoad* OpenLinker = *LinkerIt;
			if (appStricmp(*appConvertRelativePathToFull(OpenLinker->Filename), *FullPackageFile) == 0)
			{
				UObject::ResetLoaders(OpenLinker->LinkerRoot);
			}
		}

		bModified = FALSE;
		GFixupImportMapCallback = FixRefCommandletCallback;
		INT ErrorsBefore = HXC_GWARN_ERRORCOUNT();
		UPackage* Package = UObject::LoadPackage(NULL, *PackageFile, LOAD_NoVerify);
		if (!Package && !FName::SafeSuppressed(HXC_NAME_ERROR))
		{
			GWarn->Logf(HXC_NAME_ERROR, TEXT("Error loading %s!"), *PackageFile);
		}
		GFixupImportMapCallback = NULL;
		if (bModified && ErrorsBefore == HXC_GWARN_ERRORCOUNT())
		{
			SaveFixedPackage(Package, SCC);
		}
		UObject::CollectGarbage(RF_Native);		// exe: (0, 0x04000000 high word, TRUE)
	}

	FixRefCommandlet = NULL;
	delete SCC;
	return 0;
}

// Retail class sizes (UClass::UClass InSize pushed by GetPrivateStaticClass; ctor addresses from Work/coverage/vtdiff_tools/retail_vt2.json)
static_assert( sizeof(UConvertTextCommandlet) == 132, "UConvertTextCommandlet: retail size 132 (ctor 0x110FB070)" );
static_assert( sizeof(UFixReferenceCommandlet) == 2220, "UFixReferenceCommandlet: retail size 2220 (ctor 0x110FB9C0)" );
