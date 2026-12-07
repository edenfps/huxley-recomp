// HuxleyCommandlet_Link.cpp - link wave 1 (agent "engine"): the three routines of huxleycommandlet.cpp that precede
// HuxleyCommandlet_01.cpp (0x110F6390, 0x110F6630, 0x110F6B50) and that the slice references. Reconstructed from the retail exe.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyCommandlet_01.types.h"

// Log names the exe's commandlet code uses (see HuxleyCommandlet_01.cpp): 760 = plain log line, 90 = marker lines.
#define HXC_NAME_LOG		((EName)760)
#define HXC_NAME_MARK		((EName)90)

// 0x110F6390 (stdcall): "Outer.Outer.Name" path of import ImportIndex of Linker, built by walking OuterIndex up through the
// import table ("." between the parts; an outer that is not an import (OuterIndex >= 0) ends the walk). Returns Out.
FString* HxFixRef_GetImportPath(FString* Out, ULinkerLoad* Linker, INT ImportIndex)
{
	*Out = TEXT("");
	const INT FirstPackageIndex = -1 - ImportIndex;			// the import as a PACKAGE_INDEX
	INT PackageIndex = FirstPackageIndex;
	while (PackageIndex != 0)
	{
		if (PackageIndex != FirstPackageIndex)
		{
			*Out = FString(TEXT("")) + TEXT(".") + *Out;	// separator in front of what is already built
		}
		const FObjectImport& Import = Linker->ImportMap(-1 - PackageIndex);
		*Out = Import.ObjectName.ToString() + *Out;
		PackageIndex = Import.OuterIndex;
	}
	return Out;
}

// 0x110F6B50 (stdcall): index of the import whose path equals PackagePath (case-insensitive); when there is none a new import is
// appended and pointed at PackagePath through HxFixRef_RewriteImport. An empty path gives -1 (no import).
INT HxFixRef_FindOrAddImportPackage(ULinkerLoad* Linker, const FString* PackagePath)
{
	if (PackagePath->Len() <= 0)
	{
		return -1;
	}
	for (INT ImportIndex = 0; ImportIndex < Linker->ImportMap.Num(); ImportIndex++)
	{
		FString ImportPath;
		HxFixRef_GetImportPath(&ImportPath, Linker, ImportIndex);
		if (appStricmp(*ImportPath, **PackagePath) == 0)
		{
			return ImportIndex;
		}
	}

	// not found: append a blank import (XObject NULL, name None, outer -1)
	FObjectImport* NewImport = new(Linker->ImportMap) FObjectImport;
	NewImport->XObject = NULL;
	NewImport->ObjectName = FName(NAME_None);
	NewImport->OuterIndex = -1;
	Linker->Summary.ImportCount++;						// exe: ++ the dword at Linker+0x78 (ImportCount in the Summary)
	const INT NewIndex = Linker->ImportMap.Num() - 1;
	HxFixRef_RewriteImport(Linker, NewIndex, PackagePath);
	return NewIndex;
}

// 0x110F6630 (thiscall): save a package the commandlet changed. Asks first unless -AUTOSAVE ("Do you want to Save %s?"), finds the
// package's file (or builds <game dir>Content\<name>.upk), checks it out of source control when it is read-only, and saves it
// with the map's world as the base (or, for a package without "TheWorld", with RF_Standalone as the top-level flag).
void UFixReferenceCommandlet::SaveFixedPackage(UPackage* Package, FSourceControlIntegration* SCC)
{
	if (!bAutoSave && !GWarn->YesNof(TEXT("Do you want to Save %s?"), *Package->GetName()))
	{
		return;
	}

	FString Filename;
	FString FoundFilename;
	if (GPackageFileCache->FindPackageFile(*Package->GetName(), NULL, FoundFilename, NULL))
	{
		Filename = FoundFilename;
	}
	else
	{
		// PORT3240: retail 0x110F6765 uses appGameDir() (0x109743E0), not appBaseDir()
		Filename = appConvertRelativePathToFull(FString::Printf(TEXT("%sContent\\%s.upk"), *appGameDir(), *Package->GetName()));
	}

	if (GFileManager->IsReadOnly(*Filename))
	{
		SCC->CheckOut(Package);
	}

	UBOOL bSaved;
	UWorld* World = FindObject<UWorld>(Package, TEXT("TheWorld"));		// 0x109A3620
	if (World)
	{
		bSaved = UObject::SavePackage(Package, World, 0, *Filename, GWarn, NULL, FALSE, TRUE, 0);
	}
	else
	{
		// exe: Error argument is a literal 0 here
		bSaved = UObject::SavePackage(Package, NULL, RF_Standalone, *Filename, NULL, NULL, FALSE, TRUE, 0);
	}

	if (bSaved == TRUE)
	{
		if (!FName::SafeSuppressed(HXC_NAME_MARK))
		{
			GWarn->Logf(HXC_NAME_MARK, TEXT("1101"));
		}
		if (!FName::SafeSuppressed(HXC_NAME_LOG))
		{
			GWarn->Logf(HXC_NAME_LOG, TEXT("Correctly saved:  [%s]."), *Filename);
		}
		if (!FName::SafeSuppressed(HXC_NAME_MARK))
		{
			GWarn->Logf(HXC_NAME_MARK, TEXT(""));
		}
	}
}
