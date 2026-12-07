/*=============================================================================
	Port3240_PatchCommandlets.h: UPatchScriptCommandlet, reconstructed from the Huxley 3240 exe
	(HuxleyMMOGame.exe, source file UnPatchCommandlets.cpp). Not part of the 2007 reference.

	The commandlet compares the "original" (shipped) and "current" (latest) versions of the package files and
	generates ..\Development\Src\Core\Inc\[Swapped]ScriptPatches.h with a BuildPatchList() that instantiates one
	FLinkerPatchData-derived class per patched package (see UnPatchCommandlets.cpp in Port3240_UnPatchCommandlets.cpp).

	Retail addresses: GetPrivateStaticClass 0x113D9F40, constructor 0x113D99D0, IntrinsicInit 0x113D0D60,
	vtable 0x12061FB8, Main 0x113DCE40.

	Include this after the rest of EditorCommandlets.h (it uses UCommandlet and the BEGIN_COMMANDLET conventions).
=============================================================================*/

#ifndef _PORT3240_PATCHCOMMANDLETS_H
#define _PORT3240_PATCHCOMMANDLETS_H

/**
 * The state of one patch run (exe: heap object of 120 bytes created by UPatchScriptCommandlet::Main, constructor 0x113D6EC0,
 * destructor 0x113D9250). Layout verified against the exe's constructor and every offset the exe's member functions use.
 */
struct FScriptPatchState
{
	/** +0: non-switch command line parameters (pattern, current directory, original directory) */
	TArray<FString>		Tokens;
	/** +12: command line switches (nonintel, nosummary, suppressoutput, ...) */
	TArray<FString>		Switches;
	/** +24: every script package that may be patched (engine and game script packages with their _LOC variants) */
	TArray<FString>		ScriptPackageNames;
	/** +36: game native script packages (HuxleyGame, HuxleyMMOGame, HuxleyEd) that are not in ScriptPackageNames */
	TArray<FString>		NativeScriptPackageNames;
	/** +48: file names (with extension) of all packages to patch: the script packages first, the remaining files after them */
	TArray<FString>		PackageFilenames;
	/** +60: full paths of the "current" (latest) version of each package that exists in both locations */
	TArray<FString>		CurrentPackagePaths;
	/** +72: full paths of the "original" version of each package, parallel to CurrentPackagePaths */
	TArray<FString>		OriginalPackagePaths;
	/** +84: per native package comparison results (heap objects of 480 bytes in the exe; FNativePackageComparison is private to Port3240_UnPatchCommandlets.cpp) */
	TArray<struct FNativePackageComparison*>	NativePackageComparisons;
	/** +96: intrinsic (native) classes of each native package, keyed by the name of the package that owns them (a multi map, exe 0x113D4640 adds every pair) */
	TMultiMap<FName,UClass*>	NativeClassMap;
	/** +116: -nonintel: only native script packages are patched */
	INT					bNonIntel;

	FScriptPatchState();
	~FScriptPatchState();

	/** Parses the command line and runs the whole patch generation (exe 0x113DCD10). @return 0 on success, 1 on failure */
	INT Process( const FString& Params );
	/** Builds the lists of script package names and finds the package files in the current and original directories (exe 0x113D6F30) */
	UBOOL FindPackageFiles();
	/** @return whether Name (without _LOC suffix) is one of ScriptPackageNames (exe 0x113D5450) */
	UBOOL IsScriptPackage( FString Name );
	/** @return whether Name (without _LOC suffix) is one of NativeScriptPackageNames (exe 0x113D5620) */
	UBOOL IsNativeScriptPackage( FString Name );
	/** Adds the package files to the package file cache so they can be found by name (exe 0x113D8D30) */
	void CachePackages( const TArray<FString>& PackagePaths );
};

/**
 * UPatchScriptCommandlet (exe size 136 = UCommandlet + 4): compares the original and current packages and generates the
 * script patch header. Declared like BEGIN_COMMANDLET/END_COMMANDLET would (CLASS_Transient|CLASS_Intrinsic, the
 * same IntrinsicInit as the exe 0x113D0D60) with the extra member.
 */
class UPatchScriptCommandlet : public UCommandlet
{
	DECLARE_CLASS(UPatchScriptCommandlet,UCommandlet,CLASS_Transient|CLASS_Intrinsic,Editor);

	/** exe +132: the patch state while Main runs, NULL otherwise */
	FScriptPatchState* PatchState;

	UPatchScriptCommandlet()
	{
		if ( !HasAnyFlags(RF_ClassDefaultObject) )
		{
			AddToRoot();
		}
	}
	void InitializeIntrinsicPropertyValues()
	{
		LogToConsole	= 0;
		IsClient        = 1;
		IsEditor        = 1;
		IsServer        = 1;
		ShowErrorCount  = 1;
		PatchState		= NULL;
		ThisClass::StaticInitialize();
	}
	INT Main(const FString& Params);
};

#endif	//#ifndef _PORT3240_PATCHCOMMANDLETS_H
