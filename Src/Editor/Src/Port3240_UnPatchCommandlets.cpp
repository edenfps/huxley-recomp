/*=============================================================================
	Port3240_UnPatchCommandlets.cpp: UPatchScriptCommandlet (exe source file UnPatchCommandlets.cpp, assert line numbers
	1290..1752), reconstructed from the Huxley 3240 executable (HuxleyMMOGame.exe). Not part of the 2007 reference.

	What is ported (all addresses are the exe's):
	  UPatchScriptCommandlet::Main                     0x113DCE40   exact
	  FScriptPatchState ctor / dtor                    0x113D6EC0 / 0x113D9250 (layout exact, see HuxEdSizeIs checks)
	  FScriptPatchState::Process                       0x113DCD10   exact
	  FScriptPatchState::FindPackageFiles              0x113D6F30   ported statement by statement
	  FScriptPatchState::IsScriptPackage / IsNative... 0x113D5450 / 0x113D5620
	  FScriptPatchState::CachePackages                 0x113D8D30
	  FScriptPatchWriter::BuildPatchList               0x113D40B0   exact (the generated header text)
	  ProcessNativePackages                            0x113DB8F0   exact
	  ProcessContentPackages                           0x113DC530   exact

	The comparison engine and the code generators (the ~40 functions between 0x113D0470 and 0x113DFFFF) are ported too:
	FPatchLinkerData (0x113DA170), FPatchStructPair (0x113DAFF0/0x113DAA70), FPatchObjectComparison (0x113D2640, 0x113D2B40,
	0x113D2F40), FPatchDiff (0x113DB550/0x113D6260 and the writers 0x113D3A50, 0x113D4C40, 0x113D4D20, 0x113D4E00,
	0x113D3DD0, 0x113D67A0, results 0x113D3290), FNativePackageComparison (0x113DA2F0), the intrinsic class bookkeeping
	(0x113D4640, 0x113D8EE0) and the name mangling (0x113D2090). The exe's own names are not known.
=============================================================================*/

#include "EditorPrivate.h"
#include "Port3240_PatchCommandlets.h"

#if GAMENAME == HUXLEYGAME

/*-----------------------------------------------------------------------------
	Layout checks against the exe (same style as HuxEdSizeIs in Port3240_HuxleyEd.cpp).
-----------------------------------------------------------------------------*/

template<int Ours, int Exe> struct PatchSizeIs { static_assert(Ours == Exe, "patch commandlet layout differs from the exe"); };
template struct PatchSizeIs<sizeof(UCommandlet), 132>;
template struct PatchSizeIs<sizeof(UPatchScriptCommandlet), 136>;		// GetPrivateStaticClass 0x113D9F40
template struct PatchSizeIs<STRUCT_OFFSET(UPatchScriptCommandlet,PatchState), 132>;
template struct PatchSizeIs<sizeof(FScriptPatchState), 120>;			// allocated with FMalloc::Malloc(120) in Main
template struct PatchSizeIs<STRUCT_OFFSET(FScriptPatchState,Switches), 12>;
template struct PatchSizeIs<STRUCT_OFFSET(FScriptPatchState,ScriptPackageNames), 24>;
template struct PatchSizeIs<STRUCT_OFFSET(FScriptPatchState,NativeScriptPackageNames), 36>;
template struct PatchSizeIs<STRUCT_OFFSET(FScriptPatchState,PackageFilenames), 48>;
template struct PatchSizeIs<STRUCT_OFFSET(FScriptPatchState,CurrentPackagePaths), 60>;
template struct PatchSizeIs<STRUCT_OFFSET(FScriptPatchState,OriginalPackagePaths), 72>;
template struct PatchSizeIs<STRUCT_OFFSET(FScriptPatchState,NativePackageComparisons), 84>;
template struct PatchSizeIs<STRUCT_OFFSET(FScriptPatchState,NativeClassMap), 96>;
template struct PatchSizeIs<STRUCT_OFFSET(FScriptPatchState,bNonIntel), 116>;

/*-----------------------------------------------------------------------------
	File statics (the exe keeps these as file level globals of UnPatchCommandlets.cpp).
-----------------------------------------------------------------------------*/

/**
 * exe 0x123A65B4: "_OriginalVer" while the original packages are loaded and "_LatestVer" while the current ones are.
 * The name mangling of the patch generators (PatchBuildExportName, exe 0x113D2090) removes it from the names it builds.
 */
static FString GPatchVersionSuffix;

/**
 * exe 0x123A642C: set to 1 around FindPackageFiles' ResetLoaders/GC and left at 1. Nothing in the exe reads it
 * (its only references are those writes).
 */
static INT GPatchUnknownFlag_123A642C = 0;

/** Flags the exe passes to LoadPackage/GetPackageLinker for the packages it compares (65666 = 0x10082) */
#define PATCH_LOAD_FLAGS	(0x10000 | LOAD_NoVerify | LOAD_NoWarn)

/*-----------------------------------------------------------------------------
	Script package name lists.
-----------------------------------------------------------------------------*/

/**
 * Exe 0x1090CCA0 (a Huxley variant of the engine's script package name gathering): the engine script packages, then (unless
 * bEngineOnly) the game script packages, with each package's "_LOC" variant inserted after it when the variant is wanted.
 *
 * @param PackageNames		receives the names
 * @param bEngineOnly		TRUE to leave out the game script packages
 * @param bAddLocalized		TRUE to add the "_LOC" variants (always added when seek free loading, which also requires the variant to exist)
 */
static void PatchGetScriptPackageNames( TArray<FString>& PackageNames, UBOOL bEngineOnly, UBOOL bAddLocalized )
{
	appGetEngineScriptPackageNames( PackageNames, !GUseSeekFreeLoading );
	if( !bEngineOnly )
	{
		appGetGameScriptPackageNames( PackageNames, !GUseSeekFreeLoading );
	}
	if( GUseSeekFreeLoading || bAddLocalized )
	{
		for( INT Index = 0; Index < PackageNames.Num(); Index++ )
		{
			const FString LocalizedName = PackageNames(Index) + TEXT("_LOC");
			if( GUseSeekFreeLoading )
			{
				FString LocalizedFilename;
				if( !GPackageFileCache->FindPackageFile( *LocalizedName, NULL, LocalizedFilename ) )
				{
					continue;
				}
			}
			// the exe inserts the variant right behind the package it belongs to
			PackageNames.InsertItem( LocalizedName, Index );
			Index++;
		}
	}
}

/*-----------------------------------------------------------------------------
	FScriptPatchWriter: collects the generated header text (exe object with vftable 0x12061FA8, 44 bytes).
-----------------------------------------------------------------------------*/

class FScriptPatchWriter : public FOutputDevice
{
public:
	/** exe +4: the text of the header being generated */
	FString				Buffer;
	/** exe +16: the names of the FScriptPatchData structs written for the package that is being generated (listed as ScriptPatches by 0x113D67A0, which empties it; cleared by the destructor 0x113D60A0) */
	TArray<FString>		ScriptPatchNames;
	/** exe +28: the names of the generated FLinkerPatchData classes, instantiated by BuildPatchList() */
	TArray<FString>		PatchClassNames;
	/** exe +40: -nonintel, selects the "Swapped" header */
	INT					bNonIntel;

	FScriptPatchWriter( INT bInNonIntel ) : bNonIntel(bInNonIntel) {}

	/** Appends the text as is (the generated code carries its own line breaks) */
	virtual void Serialize( const TCHAR* V, EName Event )
	{
		Buffer += V;
	}

	/** Emits BuildPatchList() and writes the header (exe 0x113D40B0) */
	void BuildPatchList();
};

template struct PatchSizeIs<sizeof(FScriptPatchWriter), 44>;
template struct PatchSizeIs<STRUCT_OFFSET(FScriptPatchWriter,Buffer), 4>;
template struct PatchSizeIs<STRUCT_OFFSET(FScriptPatchWriter,PatchClassNames), 28>;
template struct PatchSizeIs<STRUCT_OFFSET(FScriptPatchWriter,bNonIntel), 40>;

void FScriptPatchWriter::BuildPatchList()
{
	Log( TEXT("\r\nvoid BuildPatchList( TArray<FLinkerPatchData*>& PackagePatches )\r\n{\r\n") );
	if( PatchClassNames.Num() > 0 )
	{
		Log( TEXT("\tstatic UBOOL bDisablePatching = GIsUCC || ParseParam(appCmdLine(), TEXT(\"NOPATCH\"));\r\n") );
		Log( TEXT("\tif ( !bDisablePatching )\r\n\t{\r\n") );
		for( INT Index = 0; Index < PatchClassNames.Num(); Index++ )
		{
			Logf( TEXT("\t\tPackagePatches.AddItem(new %s());\r\n"), *PatchClassNames(Index) );
		}
		Log( TEXT("\t}\r\n") );
	}
	Log( TEXT("}\r\n\r\n") );

	const FString Filename = FString::Printf( TEXT("..\\Development\\Src\\Core\\Inc\\%sScriptPatches.h"), bNonIntel ? TEXT("Swapped") : TEXT("") );
	if( !appSaveStringToFile( Buffer, *Filename, GFileManager ) )
	{
		warnf( TEXT("Failed to overwrite %s!"), *Filename );
	}
}

/*-----------------------------------------------------------------------------
	FScriptPatchState.
-----------------------------------------------------------------------------*/

/** Zeroes everything (exe 0x113D6EC0; the exe's [28] = 8 is the NativeClassMap's default hash size) */
FScriptPatchState::FScriptPatchState()
	: bNonIntel(0)
{
}

/** exe 0x113D9250 (the member destructors, plus the NativePackageComparisons 0x113D4240 and NativeClassMap 0x113D1030 clean up) */
FScriptPatchState::~FScriptPatchState()
{
	for( INT Index = 0; Index < NativePackageComparisons.Num(); Index++ )
	{
		// exe 0x113D9EC0 + FMalloc::Free
		delete NativePackageComparisons(Index);
	}
	NativePackageComparisons.Empty();
}

/**
 * Whether Name is in the list. A "_LOC" suffix and anything behind it is cut off first (exe 0x113D5450 / 0x113D5620).
 */
static UBOOL PatchIsInNameList( const TArray<FString>& List, FString Name )
{
	if( Name.Len() <= 1 )
	{
		return FALSE;
	}
	// the exe reduces the name to its base file name first
	Name = FFilename(Name).GetBaseFilename();
	const INT LocIndex = Name.InStr( TEXT("_LOC") );
	if( LocIndex != INDEX_NONE )
	{
		Name = Name.Left( LocIndex );
	}
	return List.FindItemIndex( Name ) != INDEX_NONE;
}

UBOOL FScriptPatchState::IsScriptPackage( FString Name )
{
	return PatchIsInNameList( ScriptPackageNames, Name );
}

UBOOL FScriptPatchState::IsNativeScriptPackage( FString Name )
{
	return PatchIsInNameList( NativeScriptPackageNames, Name );
}

/**
 * Makes the package files known to the package file cache (exe 0x113D8D30). With -nonintel only native script packages are
 * cached, the others are skipped.
 *
 * @param PackagePaths	the files to cache
 */
void FScriptPatchState::CachePackages( const TArray<FString>& PackagePaths )
{
	for( INT Index = 0; Index < PackagePaths.Num(); Index++ )
	{
		const FString PackageName = FFilename(PackagePaths(Index)).GetBaseFilename();
		if( !bNonIntel || IsNativeScriptPackage( PackageName ) )
		{
			GPackageFileCache->CachePackage( *PackagePaths(Index), TRUE, FALSE );
		}
		else
		{
			debugf( TEXT("Skipping non-native script package %s"), *PackagePaths(Index) );
		}
	}
}

/**
 * Finds the packages to compare (exe 0x113D6F30).
 *
 * Tokens: [0] file pattern (default *.u), [1] directory of the current files (default: the first script directory),
 * [2] directory of the original files (default: <game dir>\ScriptOriginal).
 *
 * @return TRUE if both directories hold the same set of package files
 */
UBOOL FScriptPatchState::FindPackageFiles()
{
	// All script packages, and the game native ones that are not among them
	PatchGetScriptPackageNames( ScriptPackageNames, FALSE, TRUE );
	appGetGameNativeScriptPackageNames( NativeScriptPackageNames, TRUE );
	for( INT Index = 0; Index < ScriptPackageNames.Num(); Index++ )
	{
		NativeScriptPackageNames.RemoveItem( ScriptPackageNames(Index) );
	}

	// -nonintel keeps only the native script packages (and their _LOC variants)
	if( bNonIntel )
	{
		TArray<FString> NativeNames;
		appGetEngineScriptPackageNames( NativeNames, FALSE );
		appGetGameScriptPackageNames( NativeNames, FALSE );
		for( INT Index = ScriptPackageNames.Num() - 1; Index >= 0; Index-- )
		{
			const FString Name = ScriptPackageNames(Index);
			UBOOL bRemove = FALSE;
			if( NativeNames.FindItemIndex( Name ) == INDEX_NONE )
			{
				if( Name.Right(4) != TEXT("_LOC") )
				{
					bRemove = TRUE;
				}
			}
			if( bRemove )
			{
				ScriptPackageNames.Remove( Index );
				const INT LocalizedIndex = ScriptPackageNames.FindItemIndex( Name + TEXT("_LOC") );
				if( LocalizedIndex != INDEX_NONE )
				{
					if( LocalizedIndex == Index - 1 )
					{
						// the variant was listed in front of the package: the loop's index moves down with it
						Index--;
					}
					ScriptPackageNames.Remove( LocalizedIndex );
				}
			}
		}
	}

	// The file pattern and the two directories
	FString FilePattern = Tokens.Num() > 0 ? Tokens(0) : FString(TEXT("*.u"));
	FString CurrentDirectory;
	FString DefaultOriginalDirectory;
	FString OriginalDirectory;
	if( Tokens.Num() > 1 )
	{
		CurrentDirectory = Tokens(1);
	}
	else
	{
		TArray<FString> ScriptDirectories;
		appGetScriptPackageDirectories( ScriptDirectories );
		check( ScriptDirectories.Num() > 0 );
		CurrentDirectory = ScriptDirectories(0);
	}
	if( Tokens.Num() > 2 )
	{
		OriginalDirectory = Tokens(2);
	}
	else
	{
		OriginalDirectory = appGameDir() * TEXT("ScriptOriginal");
		DefaultOriginalDirectory = OriginalDirectory;
	}

	TArray<FString> DirectoryCheck;
	GFileManager->FindFiles( DirectoryCheck, *CurrentDirectory, 0, 1 );
	if( DirectoryCheck.Num() == 0 )
	{
		warnf( NAME_Error, TEXT("You must specify a valid location for the current package files!") );
		return FALSE;
	}
	GFileManager->FindFiles( DirectoryCheck, *OriginalDirectory, 0, 1 );
	if( DirectoryCheck.Num() == 0 )
	{
		warnf( NAME_Error, TEXT("You must specify a valid location for the original package files or place the package in the %s directory!"), *DefaultOriginalDirectory );
		return FALSE;
	}

	// Unload whatever is loaded and collect garbage before packages get loaded from the two locations
	GPatchUnknownFlag_123A642C = 1;
	UObject::ResetLoaders( NULL );
	GPatchUnknownFlag_123A642C = 0;
	UObject::CollectGarbage( RF_Native, TRUE );
	GPatchUnknownFlag_123A642C = 1;

	// All files of the pattern in the current directory
	TArray<FString> Files;
	GFileManager->FindFiles( Files, *(CurrentDirectory * FilePattern), 1, 0 );
	if( Files.Num() == 0 )
	{
		warnf( NAME_Error, TEXT("No files matching '%s' found in specified directory: %s"), *FilePattern, *CurrentDirectory );
		return FALSE;
	}

	// the exe empties the PackageFilenames/CurrentPackagePaths/OriginalPackagePaths arrays (0x1090BFE0/0x113774D0) here
	PackageFilenames.Empty();
	CurrentPackagePaths.Empty();
	OriginalPackagePaths.Empty();

	const FString Extension = FFilename(FilePattern).GetExtension();

	// The script packages first, in list order (each _LOC entry pulls in the language files that start with its name)
	for( INT ListIndex = 0; ListIndex < 2; ListIndex++ )
	{
		const TArray<FString>& NameList = ListIndex == 0 ? ScriptPackageNames : NativeScriptPackageNames;
		for( INT NameIndex = 0; NameIndex < NameList.Num(); NameIndex++ )
		{
			const FString& ListName = NameList(NameIndex);
			if( ListName.Right(4) == TEXT("_LOC") )
			{
				FString LanguagePrefix = ListName + TEXT("_");
				const INT PrefixLength = LanguagePrefix.Len();
				for( INT FileIndex = Files.Num() - 1; FileIndex >= 0; FileIndex-- )
				{
					if( Files(FileIndex).Len() >= PrefixLength && Files(FileIndex).Left(PrefixLength) == LanguagePrefix )
					{
						PackageFilenames.AddItem( Files(FileIndex) );
						Files.Remove( FileIndex );
					}
				}
			}
			else
			{
				const FString PackageFilename = ListName + TEXT(".") + Extension;
				PackageFilenames.AddItem( PackageFilename );
				const INT FileIndex = Files.FindItemIndex( PackageFilename );
				if( FileIndex != INDEX_NONE )
				{
					Files.Remove( FileIndex );
				}
			}
		}
	}

	// A localized file that is still in the list is moved in front of the file it localizes
	for( INT ContentIndex = 0; ContentIndex < Files.Num(); ContentIndex++ )
	{
		const FString LocalizedFile = Files(ContentIndex);
		const INT LocalizedPosition = LocalizedFile.InStr( TEXT("_LOC") );
		if( LocalizedPosition != INDEX_NONE )
		{
			const FString BaseFile = LocalizedFile.Left( LocalizedPosition ) + TEXT(".") + FFilename(FilePattern).GetExtension();
			const INT NonLocArrayIndex = Files.FindItemIndex( BaseFile );
			if( NonLocArrayIndex != INDEX_NONE )
			{
				check( NonLocArrayIndex!=ContentIndex );		// PORT3240: retail 0x113D84C7
				if( NonLocArrayIndex < ContentIndex )
				{
					Files.Remove( ContentIndex );
					Files.InsertItem( LocalizedFile, NonLocArrayIndex );
				}
				else
				{
					Files.InsertItem( LocalizedFile, NonLocArrayIndex );
					Files.Remove( ContentIndex );
					ContentIndex--;
				}
			}
		}
	}

	// then everything else
	PackageFilenames += Files;
	Files.Empty();

	// Only files that exist in both locations are compared
	for( INT Index = 0; Index < PackageFilenames.Num(); Index++ )
	{
		const FString CurrentPath = CurrentDirectory * PackageFilenames(Index);
		const FString OriginalPath = OriginalDirectory * PackageFilenames(Index);
		if( GFileManager->FileSize( *CurrentPath ) > 0 && GFileManager->FileSize( *OriginalPath ) > 0 )
		{
			CurrentPackagePaths.AddItem( CurrentPath );
			OriginalPackagePaths.AddItem( OriginalPath );
		}
	}

	if( CurrentPackagePaths.Num() == 0 || OriginalPackagePaths.Num() == 0 || CurrentPackagePaths.Num() != OriginalPackagePaths.Num() )
	{
		warnf( NAME_Error, TEXT("Some files couldn't be found in one or both locations (Current:%i  Original:%i)"), CurrentPackagePaths.Num(), OriginalPackagePaths.Num() );
		warnf( TEXT("Files found in \"current\" directory:") );
		for( INT Index = 0; Index < CurrentPackagePaths.Num(); Index++ )
		{
			warnf( TEXT("%i) %s"), Index, *CurrentPackagePaths(Index) );
		}
		warnf( TEXT("\r\nFiles found in \"original\" directory:") );
		for( INT Index = 0; Index < OriginalPackagePaths.Num(); Index++ )
		{
			warnf( TEXT("%i) %s"), Index, *OriginalPackagePaths(Index) );
		}
		return FALSE;
	}
	return TRUE;
}

/*-----------------------------------------------------------------------------
	The comparison engine (exe 0x113D0470..0x113DB8F0). Everything below is ported from the exe; the exe's names are
	not known, the ones used here describe what the code does. Retail addresses are given for every function.
-----------------------------------------------------------------------------*/

/** exe 0x113D2090 name mangling: the export's path name with '.' turned into '_', the version suffix removed and "_Export" appended */
static FString PatchBuildExportName( ULinkerLoad* SourceLinker, INT ExportIndex )
{
	check( SourceLinker );															// exe line 13: "SourceLinker"
	check( SourceLinker->ExportMap.IsValidIndex(ExportIndex) );						// exe line 14: "SourceLinker->ExportMap.IsValidIndex(ExportIndex)"
	const FObjectExport& Export = SourceLinker->ExportMap(ExportIndex);
	check( Export._Object != NULL );					// exe line 17: "Export._Object != NULL"

	FString Name = SourceLinker->GetExportPathName( ExportIndex, NULL, FALSE ).Replace( TEXT("."), TEXT("_") );
	// the exe's FString::Replace (0x10970540) loops forever with an empty search text; the suffix is never empty while comparing
	if( GPatchVersionSuffix.Len() > 0 )
	{
		Name = Name.Replace( *GPatchVersionSuffix, TEXT("") );
	}
	return Name + TEXT("_Export");
}

/** The exe prints bytes as "0x%02X," with 32 per line (shared tail of 0x113D3A50 and 0x113D4E00) */
static void PatchWriteByteArray( FScriptPatchWriter& Writer, const TArray<BYTE>& Bytes )
{
	Writer.Logf( TEXT("\t\tBYTE bytes[%i]=\r\n\t\t{"), Bytes.Num() );
	for( INT Index = 0; Index < Bytes.Num(); Index++ )
	{
		if( (Index % 32) == 0 )
		{
			Writer.Log( TEXT("\r\n\t\t\t") );
		}
		Writer.Logf( TEXT("0x%02X%s"), Bytes(Index), Index >= Bytes.Num() - 1 ? TEXT("") : TEXT(",") );
	}
	Writer.Log( TEXT("\r\n\t\t};\r\n") );
}

/*-----------------------------------------------------------------------------
	FPatchLinkerData: one half of a comparison, a snapshot of a linker (exe 176 bytes, ctor 0x113D9C60, fill 0x113DA170,
	assignment 0x113DA620, copy constructor 0x113DA430, destructor 0x113D9D00).
-----------------------------------------------------------------------------*/

struct FPatchLinkerData
{
	/** +0: the package name */
	FString						PackageName;
	/** +12: the linker's file name */
	FString						Filename;
	/** +24: copy of the linker's summary (exe 0x113D5F70) */
	FPackageFileSummary			Summary;
	/** +140 */
	TArray<FName>				NameMap;
	/** +152 (40 bytes each) */
	TArray<FObjectImport>		ImportMap;
	/** +164 (116 bytes each) */
	TArray<FObjectExport>		ExportMap;

	FPatchLinkerData()
	{
	}

	/** exe 0x113DA170 */
	FPatchLinkerData( ULinkerLoad* Linker, const FString& InPackageName )
	: PackageName( InPackageName )
	, Filename( Linker->Filename )
	, Summary( Linker->Summary )
	, NameMap( Linker->NameMap )
	, ImportMap( Linker->ImportMap )
	, ExportMap( Linker->ExportMap )
	{
	}
};

template struct PatchSizeIs<sizeof(FPatchLinkerData), 176>;
template struct PatchSizeIs<STRUCT_OFFSET(FPatchLinkerData,Summary), 24>;
template struct PatchSizeIs<STRUCT_OFFSET(FPatchLinkerData,NameMap), 140>;
template struct PatchSizeIs<STRUCT_OFFSET(FPatchLinkerData,ExportMap), 164>;
template struct PatchSizeIs<sizeof(FObjectImport), 40>;
template struct PatchSizeIs<sizeof(FObjectExport), 116>;

/*-----------------------------------------------------------------------------
	FPatchStructPair: a struct (or class) that exists in the original and/or the current package, with the pairs of its
	nested structs (exe 44 bytes: vftable 0x12061FA0 for structs / 0x12061FA4 for classes, name at +4, Original +16,
	Current +20, child map +24; the copy constructor 0x113D4820 only copies the name and the two pointers).
-----------------------------------------------------------------------------*/

struct FPatchStructPair
{
	FString						Name;
	UStruct*					Original;
	UStruct*					Current;
	/** the exe keeps these in a TMap<FString,FPatchStructPair> (hash lookups by name, insertion order kept); a list of the same order is equivalent */
	TArray<FPatchStructPair*>	Children;

	FPatchStructPair( const FString& InName = TEXT("") )
	: Name( InName ), Original( NULL ), Current( NULL )
	{
	}
	/** exe 0x113D4820: the children are not copied */
	FPatchStructPair( const FPatchStructPair& Other )
	: Name( Other.Name ), Original( Other.Original ), Current( Other.Current )
	{
	}
	FPatchStructPair& operator=( const FPatchStructPair& Other )
	{
		Name = Other.Name;
		Original = Other.Original;
		Current = Other.Current;
		return *this;
	}
	virtual ~FPatchStructPair()
	{
		for( INT Index = 0; Index < Children.Num(); Index++ )
		{
			delete Children(Index);
		}
	}

	/** exe 0x113D1790 / 0x113D1940 (case insensitive lookup by name) */
	static FPatchStructPair* Find( TArray<FPatchStructPair*>& List, const FString& InName )
	{
		for( INT Index = 0; Index < List.Num(); Index++ )
		{
			if( List(Index)->Name == InName )
			{
				return List(Index);
			}
		}
		return NULL;
	}
	/** exe 0x113DA910 / 0x113DA9C0 / 0x113D93A0 / 0x113D96C0: find the pair or add it */
	static FPatchStructPair* FindOrAdd( TArray<FPatchStructPair*>& List, const FString& InName )
	{
		FPatchStructPair* Pair = Find( List, InName );
		if( !Pair )
		{
			Pair = new FPatchStructPair( InName );
			List.AddItem( Pair );
		}
		check( Pair );															// exe lines 400/417/545/563: "Pair"
		return Pair;
	}
};

/** exe 0x113DAA70: fills the child pairs of Pair from the nested structs of its two structs, recursively (exe lines 400, 417) */
static void PatchBuildChildPairs( FPatchStructPair& Pair )
{
	if( Pair.Original )
	{
		for( TFieldIterator<UStruct,CLASS_None,FALSE> It( Pair.Original ); It; ++It )
		{
			UStruct* Child = *It;
			const FString Key = Child->GetPathName( Child->GetOwnerClass() );
			FPatchStructPair::FindOrAdd( Pair.Children, Key )->Original = Child;
		}
	}
	if( Pair.Current )
	{
		for( TFieldIterator<UStruct,CLASS_None,FALSE> It( Pair.Current ); It; ++It )
		{
			UStruct* Child = *It;
			const FString Key = Child->GetPathName( Child->GetOwnerClass() );
			FPatchStructPair::FindOrAdd( Pair.Children, Key )->Current = Child;
		}
	}
	for( INT Index = 0; Index < Pair.Children.Num(); Index++ )
	{
		PatchBuildChildPairs( *Pair.Children(Index) );
	}
}

/*-----------------------------------------------------------------------------
	FPatchObjectComparison: the default object of a class in the original and current package (exe 28 bytes, constructor
	0x113D22E0, copy constructor 0x113D24E0, comparison 0x113D2F40 / 0x113D2B40 / 0x113D2640).
-----------------------------------------------------------------------------*/

struct FPatchObjectComparison
{
	/** +0 */
	FString		ObjectName;
	/** +12 */
	UObject*	OriginalObject;
	/** +16 */
	UObject*	CurrentObject;
	/** +20: the number of property values that differ */
	INT			ModifiedValueCount;
	/** +24: the index of CurrentObject in the current linker's export map, set by the patch generator (0x113D4D20) */
	INT			CurrentLinkerIndex;

	FPatchObjectComparison()
	: OriginalObject( NULL ), CurrentObject( NULL ), ModifiedValueCount( 0 ), CurrentLinkerIndex( INDEX_NONE )
	{
	}

	/** exe 0x113D22E0 (the checks are in UnPatchCommandlets.h lines 52..56) */
	FPatchObjectComparison( UObject* InOriginal, UObject* InCurrent )
	: OriginalObject( InOriginal ), CurrentObject( InCurrent ), ModifiedValueCount( 0 ), CurrentLinkerIndex( INDEX_NONE )
	{
		check( OriginalObject );
		check( CurrentObject );
		ObjectName = OriginalObject->GetName();
		check( ObjectName == CurrentObject->GetName() );
	}

	UBOOL MatchProperty( UProperty* Property, UStruct* CurrentOwnerStruct, UStruct* OriginalOwnerStruct, UProperty** OutOriginalProperty );
	UBOOL CompareStructs( UStruct* OriginalStruct, UStruct* CurrentStruct, INT OriginalData, INT CurrentData );
	void Compare();
};

/** the exe's property class tests: the class flags of the property's class (Cast<UStructProperty> etc. without the checks) */
static UStructProperty* PatchAsStructProperty( UProperty* Property )
{
	return Property && (Property->GetClass()->ClassFlags & CLASS_IsAUStructProperty) ? (UStructProperty*)Property : NULL;
}
static UObjectProperty* PatchAsObjectProperty( UProperty* Property )
{
	return Property && (Property->GetClass()->ClassFlags & CLASS_IsAUObjectProperty) ? (UObjectProperty*)Property : NULL;
}

/** exe 0x1098D710: the property of that name in the struct or one of its super structs */
static UProperty* PatchFindProperty( UStruct* Struct, FName Name )
{
	for( TFieldIterator<UProperty> It( Struct ); It; ++It )
	{
		if( It->GetFName() == Name )
		{
			return *It;
		}
	}
	return NULL;
}

/**
 * exe 0x113D2640: finds the property in the original struct that corresponds to Property of the current struct and returns
 * whether the two have the same type (and, for structs, the same layout).
 *
 * @param Property					the current property
 * @param CurrentOwnerStruct		the struct that owns the current property
 * @param OriginalOwnerStruct		the struct the original property is looked up in
 * @param OutOriginalProperty		receives the property of that name in OriginalOwnerStruct (NULL if there is none)
 */
UBOOL FPatchObjectComparison::MatchProperty( UProperty* Property, UStruct* CurrentOwnerStruct, UStruct* OriginalOwnerStruct, UProperty** OutOriginalProperty )
{
	check( Property );															// exe line 47: "Property"
	check( CurrentOwnerStruct );												// exe line 48: "CurrentOwnerStruct"
	check( OriginalOwnerStruct );												// exe line 49: "OriginalOwnerStruct"

	// properties declared in Object and native/transient/config/localized ones are not compared (exe: name index 151 is Object)
	UClass* OwnerClass = Property->GetOwnerClass();
	if( (OwnerClass && OwnerClass->GetFName() == NAME_Object) || (Property->PropertyFlags & 0xF000) != 0 )
	{
		return FALSE;
	}

	UBOOL bMatch = FALSE;
	UProperty* OriginalProperty = PatchFindProperty( OriginalOwnerStruct, Property->GetFName() );
	if( OriginalProperty
	&&	OriginalProperty->GetID() == Property->GetID()
	&&	OriginalProperty->ElementSize == Property->ElementSize )
	{
		bMatch = TRUE;
		UStructProperty* CurrentStructProperty = PatchAsStructProperty( Property );
		UStructProperty* OriginalStructProperty = PatchAsStructProperty( OriginalProperty );
		UObjectProperty* CurrentObjectProperty = NULL;
		UObjectProperty* OriginalObjectProperty = NULL;

		if( CurrentStructProperty )
		{
			// struct properties: handled below
		}
		else
		{
			CurrentObjectProperty = PatchAsObjectProperty( Property );
			OriginalObjectProperty = PatchAsObjectProperty( OriginalProperty );
			if( !CurrentObjectProperty )
			{
				UArrayProperty* CurrentArray = Cast<UArrayProperty>( Property );
				if( !CurrentArray )
				{
					goto Done;
				}
				UArrayProperty* OriginalArray = Cast<UArrayProperty>( OriginalProperty );
				UProperty* CurrentInner = CurrentArray->Inner;
				UProperty* OriginalInner = OriginalArray->Inner;
				if( OriginalInner->GetID() != CurrentInner->GetID() || CurrentInner->ElementSize != OriginalInner->ElementSize )
				{
					bMatch = FALSE;
					goto Done;
				}
				if( !CurrentInner )
				{
					goto Done;
				}
				CurrentStructProperty = PatchAsStructProperty( CurrentInner );
				OriginalStructProperty = PatchAsStructProperty( OriginalInner );
				if( !CurrentStructProperty )
				{
					CurrentObjectProperty = PatchAsObjectProperty( CurrentInner );
					OriginalObjectProperty = PatchAsObjectProperty( OriginalInner );
					if( !CurrentObjectProperty )
					{
						goto Done;
					}
				}
				else if( !OriginalStructProperty )
				{
					goto Done;
				}
			}
		}

		if( CurrentObjectProperty )
		{
			// object properties: same property class, and for class properties the same meta class (exe label 0x113D2AF2)
			if( !OriginalObjectProperty
			||	CurrentObjectProperty->PropertyClass->GetFName() != OriginalObjectProperty->PropertyClass->GetFName() )
			{
				bMatch = FALSE;
			}
			else
			{
				UClassProperty* CurrentClassProperty = Cast<UClassProperty>( CurrentObjectProperty );
				if( CurrentClassProperty )
				{
					UClassProperty* OriginalClassProperty = Cast<UClassProperty>( OriginalObjectProperty );
					if( !OriginalClassProperty || CurrentClassProperty->MetaClass->GetFName() != OriginalClassProperty->MetaClass->GetFName() )
					{
						bMatch = FALSE;
					}
				}
			}
		}
		else if( CurrentStructProperty )
		{
			// struct properties: when the two structs have the same name every property of the current one has to match one of the original one
			// (the exe leaves bMatch set when the names differ)
			if( OriginalStructProperty && CurrentStructProperty->Struct->GetFName() == OriginalStructProperty->Struct->GetFName() )
			{
				for( UProperty* InnerProperty = CurrentStructProperty->Struct->PropertyLink; InnerProperty; InnerProperty = InnerProperty->PropertyLinkNext )
				{
					if( !MatchProperty( InnerProperty, CurrentStructProperty->Struct, OriginalStructProperty->Struct, NULL ) )
					{
						bMatch = FALSE;
						break;
					}
				}
			}
		}
	}

Done:
	if( OutOriginalProperty )
	{
		*OutOriginalProperty = OriginalProperty;
	}
	return bMatch;
}

/**
 * exe 0x113D2B40: compares the property values of two structs (or classes) and counts the properties that differ in ModifiedValueCount.
 *
 * @param OriginalStruct	the struct of the original data
 * @param CurrentStruct		the struct of the current data
 * @param OriginalData		address of the original data
 * @param CurrentData		address of the current data
 * @return TRUE if something differs
 */
UBOOL FPatchObjectComparison::CompareStructs( UStruct* OriginalStruct, UStruct* CurrentStruct, INT OriginalData, INT CurrentData )
{
	UBOOL bModified = FALSE;
	UObject* SuperDefaults = NULL;
	INT SuperPropertiesSize = 0;

	if( CurrentStruct->GetClass()->IsChildOf( UClass::StaticClass() ) && CurrentStruct->GetSuperStruct() )
	{
		UStruct* SuperStruct = CurrentStruct->GetSuperStruct();
		SuperPropertiesSize = SuperStruct->GetPropertiesSize();
		SuperDefaults = ((UClass*)SuperStruct)->GetDefaultObject( FALSE );
	}

	for( UProperty* Property = CurrentStruct->PropertyLink; Property; Property = Property->PropertyLinkNext )
	{
		UClass* OwnerClass = Property->GetOwnerClass();
		if( (OwnerClass && OwnerClass->GetFName() == NAME_Object) || (Property->PropertyFlags & 0xF000) != 0 )
		{
			continue;
		}

		UProperty* OriginalProperty = NULL;
		if( MatchProperty( Property, CurrentStruct, OriginalStruct, &OriginalProperty ) )
		{
			// values that equal the default of the super class are not a modification (PPF_DeepComparison)
			if( SuperDefaults
			&&	Property->Offset + Property->ArrayDim * Property->ElementSize <= SuperPropertiesSize
			&&	Property->ArrayDim > 0 )
			{
				INT ElementIndex = 0;
				for( ; ElementIndex < Property->ArrayDim; ElementIndex++ )
				{
					const INT PropertyOffset = Property->Offset + ElementIndex * Property->ElementSize;
					if( !Property->Identical( (BYTE*)SuperDefaults + PropertyOffset, CurrentData ? (BYTE*)(PropertyOffset + CurrentData) : NULL, 256 ) )
					{
						break;
					}
				}
				if( ElementIndex >= Property->ArrayDim )
				{
					continue;
				}
			}

			UStructProperty* CurrentStructProperty = PatchAsStructProperty( Property );
			UStructProperty* OriginalStructProperty = PatchAsStructProperty( OriginalProperty );
			if( CurrentStructProperty )
			{
				for( INT ElementIndex = 0; ElementIndex < Property->ArrayDim; ElementIndex++ )
				{
					if( CompareStructs( OriginalStructProperty->Struct, CurrentStructProperty->Struct,
										OriginalData + ElementIndex * Property->ElementSize + OriginalProperty->Offset,
										CurrentData + ElementIndex * Property->ElementSize + Property->Offset ) )
					{
						bModified = TRUE;
						break;
					}
				}
				continue;
			}

			UArrayProperty* CurrentArray = Cast<UArrayProperty>( Property );
			if( CurrentArray )
			{
				UArrayProperty* OriginalArray = Cast<UArrayProperty>( OriginalProperty );
				UStructProperty* CurrentInnerStruct = PatchAsStructProperty( CurrentArray->Inner );
				UStructProperty* OriginalInnerStruct = PatchAsStructProperty( OriginalArray->Inner );
				if( CurrentInnerStruct )
				{
					UBOOL bCountDiffers = FALSE;
					for( INT ElementIndex = 0; ElementIndex < Property->ArrayDim; ElementIndex++ )
					{
						const INT ElementOffset = ElementIndex * Property->ElementSize;
						FArray* OriginalValue = (FArray*)( OriginalData + ElementOffset + OriginalProperty->Offset );
						FArray* CurrentValue = (FArray*)( CurrentData + ElementOffset + Property->Offset );
						if( CurrentValue->Num() != OriginalValue->Num() )
						{
							bCountDiffers = TRUE;
							break;
						}
						for( INT Index = 0; Index < CurrentValue->Num(); Index++ )
						{
							const INT InnerOffset = Index * CurrentArray->Inner->ElementSize;
							if( CompareStructs( OriginalInnerStruct->Struct, CurrentInnerStruct->Struct,
												InnerOffset + (INT)OriginalValue->GetData(), InnerOffset + (INT)CurrentValue->GetData() ) )
							{
								bModified = TRUE;
								break;
							}
						}
					}
					if( !bCountDiffers )
					{
						continue;
					}
				}
				else
				{
					INT ElementIndex = 0;
					for( ; ElementIndex < Property->ArrayDim; ElementIndex++ )
					{
						if( !Property->Identical( (BYTE*)( OriginalData + ElementIndex * Property->ElementSize + OriginalProperty->Offset ),
												  (BYTE*)( CurrentData + ElementIndex * Property->ElementSize + Property->Offset ), 256 ) )
						{
							break;
						}
					}
					if( ElementIndex >= Property->ArrayDim )
					{
						continue;
					}
				}
			}
			else
			{
				INT ElementIndex = 0;
				for( ; ElementIndex < Property->ArrayDim; ElementIndex++ )
				{
					if( !Property->Identical( (BYTE*)( OriginalData + ElementIndex * Property->ElementSize + OriginalProperty->Offset ),
											  (BYTE*)( CurrentData + ElementIndex * Property->ElementSize + Property->Offset ), 256 ) )
					{
						break;
					}
				}
				if( ElementIndex >= Property->ArrayDim )
				{
					continue;
				}
			}

			ModifiedValueCount++;
			bModified = TRUE;
		}
		else if( !OriginalProperty )
		{
			// a property that doesn't exist in the original version differs when its value is set
			for( INT ElementIndex = 0; ElementIndex < Property->ArrayDim; ElementIndex++ )
			{
				if( Property->HasValue( (BYTE*)( CurrentData + Property->Offset + ElementIndex * Property->ElementSize ), 0 ) )
				{
					ModifiedValueCount++;
					bModified = TRUE;
					break;
				}
			}
		}
	}
	return bModified;
}

/** exe 0x113D2F40 */
void FPatchObjectComparison::Compare()
{
	check( OriginalObject );													// exe line 310: "OriginalObject"
	check( CurrentObject );														// exe line 311: "CurrentObject"
	// PORT3240: retail 0x113D30D2 (checkf with the two full names; first %s is the 'original' member at +12)
	checkf( OriginalObject->GetClass()->GetFName() == CurrentObject->GetClass()->GetFName(), TEXT("OriginalObject:%s   Other OriginalObject:%s"), *OriginalObject->GetFullName(), *CurrentObject->GetFullName() );	// exe line 315

	ModifiedValueCount = 0;
	CompareStructs( OriginalObject->GetClass(), CurrentObject->GetClass(), (INT)OriginalObject, (INT)CurrentObject );

	// native classes whose property layout changed keep their objects (the size of a native class is fixed by the C++ code)
	UClass* OriginalClass = OriginalObject->GetClass();
	UClass* CurrentClass = CurrentObject->GetClass();
	if( CurrentClass->GetPropertiesSize() != OriginalClass->GetPropertiesSize() )
	{
		UStruct* OriginalStruct = OriginalClass;
		UStruct* CurrentStruct = CurrentClass;
		while( OriginalStruct && CurrentStruct )
		{
			if( OriginalStruct->HasAnyFlags( RF_Native ) || CurrentStruct->HasAnyFlags( RF_Native ) )
			{
				if( CurrentStruct->GetPropertiesSize() != OriginalStruct->GetPropertiesSize() )
				{
					CurrentObject->AddToRoot();
					OriginalObject->AddToRoot();
					return;
				}
			}
			OriginalStruct = OriginalStruct->GetSuperStruct();
			CurrentStruct = CurrentStruct->GetSuperStruct();
		}
	}
}

/*-----------------------------------------------------------------------------
	FPatchDiff: the result of a comparison (exe +352 of the comparison, 116 bytes).
-----------------------------------------------------------------------------*/

struct FPatchDiff
{
	/** +0: the package name */
	FString							PackageName;
	/** +12: structs that only exist in the current version */
	TArray<FPatchStructPair>		AddedStructs;
	/** +24: structs that only exist in the original version */
	TArray<FPatchStructPair>		RemovedStructs;
	/** +36: structs whose script differs */
	TArray<FPatchStructPair>		ModifiedStructs;
	/** +48: class default objects with different property values */
	TArray<FPatchObjectComparison>	ModifiedDefaults;
	/** +60: enums of the current version that differ from the original */
	TArray<UEnum*>					ModifiedEnums;
	/** +72: names that only exist in the current version */
	TArray<FName>					Names;
	/** +84: imports that only exist in the current version */
	TArray<FObjectImport>			Imports;
	/** +96: exports that only exist in the current version */
	TArray<FObjectExport>			Exports;
	/** +108: the index in the current linker's export map of the first new export */
	INT								FirstNewExportIndex;
	/** +112: the linker of the current version */
	ULinkerLoad*					CurrentLinker;

	FPatchDiff() : FirstNewExportIndex( 0 ), CurrentLinker( NULL ) {}

	/** exe 0x113D9AC0 / 0x113DB8F0 (inline): whether anything differs */
	UBOOL HasChanges() const
	{
		return AddedStructs.Num() || RemovedStructs.Num() || ModifiedStructs.Num() || ModifiedDefaults.Num()
			|| ModifiedEnums.Num() || Names.Num() || Imports.Num() || Exports.Num();
	}
	/** the exe tests the same arrays in a different order for the "Results for" header (0x113D49E0) */
	UBOOL HasResults() const
	{
		return AddedStructs.Num() || Names.Num() || Imports.Num() || Exports.Num()
			|| RemovedStructs.Num() || ModifiedStructs.Num() || ModifiedDefaults.Num() || ModifiedEnums.Num();
	}

	void PrintResults( INT Indent );
	void WriteExportPatchData( FScriptPatchWriter& Writer, INT ExportIndex );
	void WriteNewExports( FScriptPatchWriter& Writer );
	void WriteModifiedDefaults( FScriptPatchWriter& Writer );
	void WriteModifiedStructs( FScriptPatchWriter& Writer );
	void WriteModifiedEnums( FScriptPatchWriter& Writer );
	void WriteLinkerPatch( FScriptPatchWriter& Writer );
	void AddStructPair( const FPatchStructPair& Pair );
};

/** exe 0x113DAA70's result is turned into the diff arrays by 0x113D6260 (pairs), below */
void FPatchDiff::AddStructPair( const FPatchStructPair& Pair )
{
	if( !Pair.Current )
	{
		check( Pair.Original );													// exe line 438: "OriginalStruct"
		RemovedStructs.AddItem( Pair );
	}
	else if( !Pair.Original )
	{
		AddedStructs.AddItem( Pair );
	}
	else
	{
		// both exist: only a different script makes it a modified struct (the exe wraps both in a 0x113D0470 object that checks for NULL)
		if( Pair.Original->Script.Num() != Pair.Current->Script.Num()
		||	appMemcmp( Pair.Original->Script.GetData(), Pair.Current->Script.GetData(), Pair.Current->Script.Num() ) != 0 )
		{
			ModifiedStructs.AddItem( Pair );
		}

		// enums of a modified class: the ones whose names differ (new enums are not recorded)
		if( Pair.Current->IsA( UClass::StaticClass() ) )
		{
			for( TFieldIterator<UEnum> It( Pair.Current ); It; ++It )
			{
				UEnum* CurrentEnum = *It;
				UEnum* OriginalEnum = NULL;
				for( TFieldIterator<UEnum> OriginalIt( Pair.Original ); OriginalIt; ++OriginalIt )
				{
					if( OriginalIt->GetFName() == CurrentEnum->GetFName() )
					{
						OriginalEnum = *OriginalIt;
						break;
					}
				}
				if( !OriginalEnum )
				{
					continue;
				}
				UBOOL bDiffers = OriginalEnum->NumEnums() != CurrentEnum->NumEnums();
				for( INT NameIndex = 0; !bDiffers && NameIndex < CurrentEnum->NumEnums(); NameIndex++ )
				{
					bDiffers = OriginalEnum->GetEnum(NameIndex) != CurrentEnum->GetEnum(NameIndex);
				}
				if( bDiffers )
				{
					ModifiedEnums.AddUniqueItem( CurrentEnum );
				}
			}
		}
	}

	// the children (all of them, whatever the state of this pair)
	for( INT Index = 0; Index < Pair.Children.Num(); Index++ )
	{
		AddStructPair( *Pair.Children(Index) );
	}
}

/** exe 0x113D6590: prints one pair and its children (nothing in the exe calls it except itself) */
void PatchPrintStructPair( const FPatchStructPair& Pair, INT Indent )
{
	if( !Pair.Current )
	{
		check( Pair.Original );													// exe line 500: "OriginalStruct"
		warnf( TEXT("%sRemoved '%s' (doesn't exist in current version)"), appSpc(Indent), *Pair.Original->GetFullName() );
	}
	else if( !Pair.Original )
	{
		warnf( TEXT("%sAdded '%s' (doesn't exist in original version)"), appSpc(Indent), *Pair.Current->GetFullName() );
	}
	else if( Pair.Original->Script.Num() != Pair.Current->Script.Num() )
	{
		warnf( TEXT("%sChanged '%s' (%i/%i)"), appSpc(Indent), *Pair.Current->GetFullName(), Pair.Original->Script.Num(), Pair.Current->Script.Num() );
	}
	for( INT Index = 0; Index < Pair.Children.Num(); Index++ )
	{
		PatchPrintStructPair( *Pair.Children(Index), Indent + 2 );
	}
}

/** exe 0x113D3290: prints what differs; every line is indented by Indent (+1 for the headers, +3 for the entries) spaces */
void FPatchDiff::PrintResults( INT Indent )
{
	UBOOL bPrinted = FALSE;
	if( AddedStructs.Num() || Names.Num() || Imports.Num() || Exports.Num() )
	{
		warnf( TEXT("%sAdded:"), appSpc(Indent) );
		if( Names.Num() )
		{
			warnf( TEXT("%s(Names)"), appSpc(Indent+1) );
			for( INT Index = 0; Index < Names.Num(); Index++ )
			{
				warnf( TEXT("%s%s"), appSpc(Indent+3), *Names(Index).ToString() );
			}
		}
		if( Imports.Num() )
		{
			warnf( TEXT("%s(Imports)"), appSpc(Indent+1) );
			for( INT Index = 0; Index < Imports.Num(); Index++ )
			{
				warnf( TEXT("%s%s"), appSpc(Indent+3), *Imports(Index).ObjectName.ToString() );
			}
		}
		if( Exports.Num() )
		{
			warnf( TEXT("%s(Exports)"), appSpc(Indent+1) );
			for( INT Index = 0; Index < Exports.Num(); Index++ )
			{
				warnf( TEXT("%s%s"), appSpc(Indent+3), *Exports(Index).ObjectName.ToString() );
			}
		}
		if( AddedStructs.Num() )
		{
			warnf( TEXT("%s(Structs)"), appSpc(Indent+1) );
			for( INT Index = 0; Index < AddedStructs.Num(); Index++ )
			{
				warnf( TEXT("%s%s"), appSpc(Indent+3), *AddedStructs(Index).Current->GetPathName() );
			}
		}
	}
	if( RemovedStructs.Num() )
	{
		warnf( TEXT("%sRemoved:"), appSpc(Indent) );
		for( INT Index = 0; Index < RemovedStructs.Num(); Index++ )
		{
			warnf( TEXT("%s%s"), appSpc(Indent+3), *RemovedStructs(Index).Original->GetPathName() );
		}
	}
	if( ModifiedStructs.Num() > 0 || ModifiedDefaults.Num() > 0 || ModifiedEnums.Num() > 0 )
	{
		if( ModifiedStructs.Num() > 0 )
		{
			warnf( TEXT("%sModified structs:"), appSpc(Indent) );
			for( INT Index = 0; Index < ModifiedStructs.Num(); Index++ )
			{
				const FPatchStructPair& Pair = ModifiedStructs(Index);
				warnf( TEXT("%s%s (%i/%i)"), appSpc(Indent+3), *Pair.Current->GetPathName(), Pair.Original->Script.Num(), Pair.Current->Script.Num() );
			}
			bPrinted = TRUE;
		}
		if( ModifiedDefaults.Num() > 0 )
		{
			warnf( TEXT("%s%sModified defaults:"), bPrinted ? TEXT("\r\n") : TEXT(""), appSpc(Indent) );
			for( INT Index = 0; Index < ModifiedDefaults.Num(); Index++ )
			{
				const FPatchObjectComparison& Comparison = ModifiedDefaults(Index);
				warnf( TEXT("%s%s (%i values differed)"), appSpc(Indent+3), *Comparison.CurrentObject->GetPathName( Comparison.CurrentObject->GetOutermost() ), Comparison.ModifiedValueCount );
			}
			bPrinted = TRUE;
		}
		if( ModifiedEnums.Num() )
		{
			warnf( TEXT("%s%sModified enums:"), bPrinted ? TEXT("\r\n") : TEXT(""), appSpc(Indent) );
			for( INT Index = 0; Index < ModifiedEnums.Num(); Index++ )
			{
				UEnum* Enum = ModifiedEnums(Index);
				warnf( TEXT("%s%s (%i names)"), appSpc(Indent+3), *Enum->GetPathName( Enum->GetOutermost() ), Enum->NumEnums() );
			}
		}
	}
}

/** exe 0x113D3A50: writes the raw bytes of an export of the current package as an FPatchData struct */
void FPatchDiff::WriteExportPatchData( FScriptPatchWriter& Writer, INT ExportIndex )
{
	check( CurrentLinker );														// exe line 874: "PackageLinker"
	check( CurrentLinker->ExportMap.IsValidIndex(ExportIndex) );				// exe line 875: "PackageLinker->ExportMap.IsValidIndex(ExportMapIndex)"
	FObjectExport& Export = CurrentLinker->ExportMap( ExportIndex );
	check( Export._Object );													// exe line 880: "ObjectData._Object"

	const FString StructName = PatchBuildExportName( CurrentLinker, ExportIndex );

	// read the export's serialized bytes straight out of the package file
	FArchive* Loader = CurrentLinker->Loader;
	const INT SavedPosition = Loader->Tell();
	Loader->Seek( Export.SerialOffset );
	TArray<BYTE> Bytes;
	Bytes.AddZeroed( Export.SerialSize );
	Loader->Serialize( Bytes.GetData(), Export.SerialSize );
	Loader->Seek( SavedPosition );

	Writer.Logf( TEXT("struct %s : public FPatchData {\r\n"), *StructName );
	Writer.Logf( TEXT("\t%s() {\r\n"), *StructName );
	Writer.Logf( TEXT("\t\tSize = %i;\r\n"), Export.SerialSize );
	Writer.Logf( TEXT("\t\tDataName = TEXT(\"%s\");\r\n"), *Export.ObjectName.ToString() );
	PatchWriteByteArray( Writer, Bytes );
	Writer.Logf( TEXT("\t\tappMemcpy(ObjectData,bytes,%i*sizeof(BYTE));\r\n"), Bytes.Num() );
	Writer.Log( TEXT("\t\tData = ObjectData;\r\n\t}\r\n") );
	Writer.Log( TEXT("private:\r\n") );
	Writer.Logf( TEXT("\tBYTE\tObjectData[%i];\r\n};\r\n"), Bytes.Num() );
}

/** exe 0x113D4C40: patch data for every new export */
void FPatchDiff::WriteNewExports( FScriptPatchWriter& Writer )
{
	for( INT Index = 0; Index < Exports.Num(); Index++ )
	{
		if( Exports(Index)._Object )
		{
			WriteExportPatchData( Writer, FirstNewExportIndex + Index );
		}
		else
		{
			warnf( TEXT("NULL object detected for new export '%s'.  Skipping generation of patch data..."), *Exports(Index).ObjectName.ToString() );
		}
	}
}

/** exe 0x113D4D20: patch data for every class default object that changed */
void FPatchDiff::WriteModifiedDefaults( FScriptPatchWriter& Writer )
{
	for( INT Index = 0; Index < ModifiedDefaults.Num(); Index++ )
	{
		FPatchObjectComparison& Comparison = ModifiedDefaults(Index);
		INT LinkerIndex = 0;
		for( ; LinkerIndex < CurrentLinker->ExportMap.Num(); LinkerIndex++ )
		{
			if( CurrentLinker->ExportMap(LinkerIndex)._Object == Comparison.CurrentObject )
			{
				break;
			}
		}
		check( LinkerIndex < CurrentLinker->ExportMap.Num() );					// exe line 853: "LinkerIndex<PackageLinker->ExportMap.Num()"
		Comparison.CurrentLinkerIndex = LinkerIndex;
		WriteExportPatchData( Writer, LinkerIndex );
	}
}

/** exe 0x113D4E00: the FScriptPatchData structs of the structs whose script changed */
void FPatchDiff::WriteModifiedStructs( FScriptPatchWriter& Writer )
{
	for( INT Index = 0; Index < ModifiedStructs.Num(); Index++ )
	{
		UStruct* Struct = ModifiedStructs(Index).Current;
		const FString DataName = Struct->GetPathName().Replace( TEXT("_OriginalVer"), TEXT("") ).Replace( TEXT("_LatestVer"), TEXT("") );

		INT LinkerIndex = 0;
		for( ; LinkerIndex < CurrentLinker->ExportMap.Num(); LinkerIndex++ )
		{
			if( CurrentLinker->ExportMap(LinkerIndex)._Object == Struct )
			{
				break;
			}
		}
		check( LinkerIndex < CurrentLinker->ExportMap.Num() );					// exe line 958: "LinkerIndex<PackageLinker->ExportMap.Num()"

		const FString PatchName = PatchBuildExportName( CurrentLinker, LinkerIndex );
		Writer.ScriptPatchNames.AddItem( PatchName );

		Writer.Logf( TEXT("struct %s : public FScriptPatchData\r\n{\r\n"), *PatchName );
		Writer.Logf( TEXT("\t%s()\r\n\t{\r\n"), *PatchName );
		Writer.Logf( TEXT("\t\tSize = %i;\r\n"), Struct->Script.Num() );
		Writer.Logf( TEXT("\t\tDataName = TEXT(\"%s\");\r\n"), *DataName );
		Writer.Logf( TEXT("\t\tStructName = TEXT(\"%s\");\r\n"), *Struct->GetName() );

		// the script bytes; a -nonintel patch has the multi byte values of the expressions swapped by re-serializing the script
		TArray<BYTE> Bytes;
		if( !Writer.bNonIntel )
		{
			Bytes = Struct->Script;
		}
		else
		{
			Bytes.AddZeroed( Struct->Script.Num() );
			FMemoryWriter ByteWriter( Bytes );
			ByteWriter.SetByteSwapping( ((ULinkerLoad*)Struct->GetLinker())->ForceByteSwapping() );
			INT iCode = 0;
			while( iCode < Bytes.Num() )
			{
				Struct->SerializeExpr( iCode, ByteWriter );
			}
		}
		Writer.Logf( TEXT("\t\tBYTE bytes[%i]=\r\n\t\t{"), Struct->Script.Num() );
		for( INT ByteIndex = 0; ByteIndex < Bytes.Num(); ByteIndex++ )
		{
			if( (ByteIndex % 32) == 0 )
			{
				Writer.Log( TEXT("\r\n\t\t\t") );
			}
			Writer.Logf( TEXT("0x%02X%s"), Bytes(ByteIndex), ByteIndex >= Bytes.Num() - 1 ? TEXT("") : TEXT(",") );
		}
		Writer.Log( TEXT("\r\n\t\t};\r\n") );
		Writer.Logf( TEXT("\t\tappMemcpy(PatchBytes,bytes,%i*sizeof(BYTE));\r\n"), Bytes.Num() );
		Writer.Log( TEXT("\t\tData = PatchBytes;\r\n\t}\r\n\r\n") );
		Writer.Log( TEXT("private:\r\n") );
		Writer.Logf( TEXT("\tBYTE\tPatchBytes[%i];\r\n};\r\n"), Struct->Script.Num() );
	}
}

/** exe 0x113D3DD0: the FEnumPatchData structs of the enums whose names changed */
void FPatchDiff::WriteModifiedEnums( FScriptPatchWriter& Writer )
{
	for( INT Index = 0; Index < ModifiedEnums.Num(); Index++ )
	{
		UEnum* Enum = ModifiedEnums(Index);
		const FString PatchName = PatchBuildExportName( CurrentLinker, Enum->GetLinkerIndex() );

		Writer.Logf( TEXT("struct %s : public FEnumPatchData\r\n{\r\n"), *PatchName );
		Writer.Logf( TEXT("\t%s()\r\n\t{\r\n"), *PatchName );
		Writer.Logf( TEXT("\t\tEnumName\t\t= TEXT(\"%s\");\r\n"), *Enum->GetName() );
		const FString EnumPathName = Enum->GetPathName().Replace( TEXT("_OriginalVer"), TEXT("") ).Replace( TEXT("_LatestVer"), TEXT("") );
		Writer.Logf( TEXT("\t\tEnumPathName\t= TEXT(\"%s\");\r\n"), *EnumPathName );
		for( INT NameIndex = 0; NameIndex < Enum->NumEnums(); NameIndex++ )
		{
			Writer.Logf( TEXT("\t\tnew(EnumValues) FName(TEXT(\"%s\"));\r\n"), *Enum->GetEnum(NameIndex).ToString() );
		}
		Writer.Log( TEXT("\t}\r\n};\r\n") );
	}
}

/** exe 0x113D67A0: the FLinkerPatchData struct of the package, which refers to everything the functions above wrote */
void FPatchDiff::WriteLinkerPatch( FScriptPatchWriter& Writer )
{
	const FString PatchName = PackageName + TEXT("_Patch");
	Writer.PatchClassNames.AddItem( PatchName );

	Writer.Logf( TEXT("struct %s : public FLinkerPatchData\r\n{\r\n"), *PatchName );
	Writer.Logf( TEXT("\t%s()\r\n\t{\r\n"), *PatchName );
	Writer.Logf( TEXT("\t\tPackageName = TEXT(\"%s\");\r\n"), *PackageName );

	for( INT Index = 0; Index < Names.Num(); Index++ )
	{
		Writer.Logf( TEXT("\t\tnew(Names) FName(TEXT(\"%s\"));\r\n"), *Names(Index).ToString() );
	}
	for( INT Index = 0; Index < Imports.Num(); Index++ )
	{
		const FObjectImport& Import = Imports(Index);
		Writer.Logf( TEXT("\t\tnew(Imports) FObjectImport(BuildImport(FName(TEXT(\"%s\")),FName(TEXT(\"%s\")),FName(TEXT(\"%s\")),%i,%i));\r\n"),
			*Import.ObjectName.ToString(), *Import.ClassName.ToString(), *Import.ClassPackage.ToString(), Import.OuterIndex, Import.SourceIndex );
	}

	// the new exports with an object (their patch data was written by WriteNewExports)
	TArray<FString> NewObjectNames;
	for( INT Index = 0; Index < Exports.Num(); Index++ )
	{
		const FObjectExport& Export = Exports(Index);
		if( Export._Object )
		{
			NewObjectNames.AddItem( PatchBuildExportName( CurrentLinker, FirstNewExportIndex + Index ) );
			Writer.Logf( TEXT("\t\tnew(Exports) FObjectExport(BuildExport(FName(TEXT(\"%s\")), %I64i, %d, %i, %i, %i, %i));\r\n"),
				*Export.ObjectName.ToString(), (QWORD)Export.ObjectFlags, Export.ExportFlags, Export.ClassIndex, Export.SuperIndex, Export.OuterIndex, Export.ArchetypeIndex );
		}
	}
	for( INT Index = 0; Index < NewObjectNames.Num(); Index++ )
	{
		Writer.Logf( TEXT("\t\tNewObjects.AddItem(new %s());\r\n"), *NewObjectNames(Index) );
	}

	for( INT Index = 0; Index < ModifiedDefaults.Num(); Index++ )
	{
		const INT LinkerIndex = ModifiedDefaults(Index).CurrentLinkerIndex;
		check( CurrentLinker->ExportMap.IsValidIndex(LinkerIndex) );			// exe line 1115: "PackageLinker->ExportMap.IsValidIndex(ObjPair.CurrentLinkerIndex)"
		Writer.Logf( TEXT("\t\tModifiedClassDefaultObjects.AddItem(new %s());%s"), *PatchBuildExportName( CurrentLinker, LinkerIndex ), TEXT("\r\n") );
	}

	// the script patches the structs wrote (WriteModifiedStructs)
	if( Writer.ScriptPatchNames.Num() )
	{
		for( INT Index = 0; Index < Writer.ScriptPatchNames.Num(); Index++ )
		{
			Writer.Logf( TEXT("\t\tScriptPatches.AddItem(new %s());\r\n"), *Writer.ScriptPatchNames(Index) );
		}
		Writer.ScriptPatchNames.Empty();
	}

	if( ModifiedEnums.Num() > 0 )
	{
		Writer.Log( TEXT("\r\n") );
		for( INT Index = 0; Index < ModifiedEnums.Num(); Index++ )
		{
			Writer.Logf( TEXT("\t\tModifiedEnums.AddItem(new %s());\r\n"), *PatchBuildExportName( CurrentLinker, ModifiedEnums(Index)->GetLinkerIndex() ) );
		}
	}
	Writer.Log( TEXT("\t}\r\n};\r\n") );
}

/*-----------------------------------------------------------------------------
	FNativePackageComparison (exe 480 bytes: constructor 0x113DA2F0 / 0x113DA730, destructor 0x113D9EC0).
-----------------------------------------------------------------------------*/

struct FNativePackageComparison
{
	/** +0: the current ("latest") version of the package */
	FPatchLinkerData	Latest;
	/** +176: the original version */
	FPatchLinkerData	Original;
	/** +352: what differs (the diff's FirstNewExportIndex / CurrentLinker are exe +460 / +464) */
	FPatchDiff			Diff;
	/** +468: the package name (what 0x113D42F0 looks for) */
	FString				PackageName;

	/** exe 0x113DA2F0 */
	FNativePackageComparison( const FString& InPackageName )
	: PackageName( InPackageName )
	{
	}
	/** exe 0x113DA730 (the content package variant, both halves are known) */
	FNativePackageComparison( const FPatchLinkerData& InLatest, const FPatchLinkerData& InOriginal )
	: Latest( InLatest )
	, Original( InOriginal )
	, PackageName( InOriginal.PackageName )
	{
	}

	void Compare();
	void PrintSummaries( const TArray<FString>& Switches );
	UBOOL GeneratePatches( FScriptPatchWriter& Writer );
};

/** exe 0x113D42F0: the index of the comparison of a package (case insensitive), INDEX_NONE if there is none */
static INT PatchFindComparison( const FScriptPatchState& State, const FString& PackageName )
{
	for( INT Index = 0; Index < State.NativePackageComparisons.Num(); Index++ )
	{
		if( State.NativePackageComparisons(Index)->PackageName == PackageName )
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

/** exe 0x113DAFF0: matches the classes of both versions by name, then their nested structs */
static void PatchBuildClassPairs( const FNativePackageComparison& Comparison, TArray<FPatchStructPair*>& ClassPairs )
{
	for( INT Index = 0; Index < Comparison.Original.ExportMap.Num(); Index++ )
	{
		UObject* Object = Comparison.Original.ExportMap(Index)._Object;
		if( Object && Object->GetClass() == UClass::StaticClass() )
		{
			FPatchStructPair::FindOrAdd( ClassPairs, Object->GetName() )->Original = (UClass*)Object;
		}
	}
	for( INT Index = 0; Index < Comparison.Latest.ExportMap.Num(); Index++ )
	{
		UObject* Object = Comparison.Latest.ExportMap(Index)._Object;
		if( Object && Object->GetClass() == UClass::StaticClass() )
		{
			FPatchStructPair::FindOrAdd( ClassPairs, Object->GetName() )->Current = (UClass*)Object;
		}
	}
	for( INT Index = 0; Index < ClassPairs.Num(); Index++ )
	{
		FPatchStructPair* Pair = ClassPairs(Index);
		if( !Pair->Original )
		{
			warnf( TEXT(" Added class '%s' (doesn't exist in original package)"), *Pair->Name );
		}
		if( !Pair->Current )
		{
			warnf( TEXT(" Removed class '%s' (doesn't exist in current package)"), *Pair->Name );
		}
		PatchBuildChildPairs( *Pair );
	}
}

/** exe 0x113DB550: finds everything that differs between the two versions */
void FNativePackageComparison::Compare()
{
	TArray<FPatchStructPair*> ClassPairs;
	PatchBuildClassPairs( *this, ClassPairs );

	Diff.PackageName = Latest.PackageName;

	// names, imports and exports that were appended
	for( INT Index = Original.NameMap.Num(); Index < Latest.NameMap.Num(); Index++ )
	{
		Diff.Names.AddItem( Latest.NameMap(Index) );
	}
	for( INT Index = Original.ImportMap.Num(); Index < Latest.ImportMap.Num(); Index++ )
	{
		Diff.Imports.AddItem( Latest.ImportMap(Index) );
	}
	for( INT Index = Original.ExportMap.Num(); Index < Latest.ExportMap.Num(); Index++ )
	{
		Diff.Exports.AddItem( Latest.ExportMap(Index) );
	}

	for( INT Index = 0; Index < ClassPairs.Num(); Index++ )
	{
		FPatchStructPair* Pair = ClassPairs(Index);
		Diff.AddStructPair( *Pair );
		if( Pair->Original && Pair->Current )
		{
			UClass* OriginalClass = Cast<UClass>( Pair->Original );
			UClass* CurrentClass = Cast<UClass>( Pair->Current );
			FPatchObjectComparison Comparison( OriginalClass->GetDefaultObject( FALSE ), CurrentClass->GetDefaultObject( FALSE ) );
			Comparison.Compare();
			if( Comparison.ModifiedValueCount > 0 )
			{
				Diff.ModifiedDefaults.AddItem( Comparison );
			}
		}
	}

	for( INT Index = 0; Index < ClassPairs.Num(); Index++ )
	{
		delete ClassPairs(Index);
	}
}

/** exe 0x113D4A50: the summary of one version (Device is the log or the warning device) */
static void PatchPrintSummary( const FPatchLinkerData& Data, FOutputDevice* Device )
{
	Device->Log( TEXT("********************************************") );
	Device->Logf( TEXT("Package '%s' Summary"), *Data.Filename );
	Device->Log( TEXT("--------------------------------------------") );
	Device->Logf( TEXT("\tPackageFlags: 0x%08X"), Data.Summary.PackageFlags );
	Device->Logf( TEXT("\t   NameCount: %d"), Data.Summary.NameCount );
	Device->Logf( TEXT("\t  NameOffset: %d"), Data.Summary.NameOffset );
	Device->Logf( TEXT("\t ImportCount: %d"), Data.Summary.ImportCount );
	Device->Logf( TEXT("\tImportOffset: %d"), Data.Summary.ImportOffset );
	Device->Logf( TEXT("\t ExportCount: %d"), Data.Summary.ExportCount );
	Device->Logf( TEXT("\tExportOffset: %d"), Data.Summary.ExportOffset );
	Device->Logf( TEXT("\t        Guid: %s"), *Data.Summary.Guid.String() );
	Device->Log( TEXT("\t Generations:") );
	for( INT Index = 0; Index < Data.Summary.Generations.Num(); Index++ )
	{
		Device->Logf( TEXT("\t\t%d) ExportCount=%d, NameCount=%d"), Index, Data.Summary.Generations(Index).ExportCount, Data.Summary.Generations(Index).NameCount );
	}

	// the classes: exports that have no class and a name
	INT ClassCount = 0;
	for( INT Index = 0; Index < Data.ExportMap.Num(); Index++ )
	{
		const FObjectExport& Export = Data.ExportMap(Index);
		if( Export.ClassIndex == 0 && Export.ObjectName != NAME_None )
		{
			ClassCount++;
		}
	}
	warnf( TEXT("Package %s contains %i classes\r\n"), *Data.Filename, ClassCount );
}

/** the -nosummary / -suppressoutput logic shared by the native and content packages (exe 0x113DB8F0 / 0x113DC530) */
void FNativePackageComparison::PrintSummaries( const TArray<FString>& Switches )
{
	if( Switches.FindItemIndex( TEXT("nosummary") ) == INDEX_NONE )
	{
		const UBOOL bSuppressOutput = Switches.FindItemIndex( TEXT("suppressoutput") ) != INDEX_NONE;
		FOutputDevice* Device = bSuppressOutput ? (FOutputDevice*)GLog : (FOutputDevice*)GWarn;
		PatchPrintSummary( Latest, Device );
		PatchPrintSummary( Original, Device );
	}
}

/** exe 0x113D9AC0 (0x113DB8F0 has it inline): writes the patch classes, returns whether there was anything to write */
UBOOL FNativePackageComparison::GeneratePatches( FScriptPatchWriter& Writer )
{
	if( Diff.HasChanges() )
	{
		Diff.WriteNewExports( Writer );
		Diff.WriteModifiedDefaults( Writer );
		Diff.WriteModifiedStructs( Writer );
		Diff.WriteModifiedEnums( Writer );
		Diff.WriteLinkerPatch( Writer );
		return TRUE;
	}
	return FALSE;
}

/*-----------------------------------------------------------------------------
	Intrinsic class bookkeeping.
-----------------------------------------------------------------------------*/

/**
 * exe 0x113D8EE0: moves the intrinsic classes of native script packages into the packages that are about to be loaded
 * (the original/latest copies get their own classes, so the loaded classes don't collide with the native ones), or, when
 * called without a package, back into their original packages.
 *
 * @param State			the patch state with the NativeClassMap
 * @param PackageName	the package the classes belong to, NAME_None to move every registered class back
 * @param TargetOuter	the package the classes are moved into
 */
static void PatchMoveIntrinsicClasses( FScriptPatchState& State, FName PackageName, UObject* TargetOuter )
{
	if( PackageName != NAME_None && TargetOuter )
	{
		TArray<UClass*> Classes;
		State.NativeClassMap.MultiFind( PackageName, Classes );
		for( INT Index = 0; Index < Classes.Num(); Index++ )
		{
			Classes(Index)->Rename( *Classes(Index)->GetName(), TargetOuter, REN_ForceNoResetLoaders );
		}
	}
	else
	{
		TMap<FName,UPackage*> Packages;
		for( TMultiMap<FName,UClass*>::TIterator It( State.NativeClassMap ); It; ++It )
		{
			const FString KeyName = It.Key().ToString();
			if( State.IsScriptPackage( KeyName ) )
			{
				UClass* IntrinsicClass = It.Value();
				check( IntrinsicClass );										// exe line 1554: "IntrinsicClass"
				UPackage* Package = Packages.FindRef( It.Key() );
				if( !Package )
				{
					Package = UObject::FindPackage( NULL, *KeyName );
					checkf( Package, TEXT("Couldn't find corresponding package for %s"), *KeyName );	// exe line 1560: "TargetOuter"
					Packages.Set( It.Key(), Package );
				}
				IntrinsicClass->Rename( *IntrinsicClass->GetName(), Package, REN_ForceNoResetLoaders );
			}
		}
	}
}

/** the exe's first step of 0x113DB8F0: every intrinsic class that doesn't belong to Core, keyed by the name of its package */
static void PatchCollectIntrinsicClasses( FScriptPatchState& State )
{
	State.NativeClassMap.Empty();
	for( TObjectIterator<UClass> It; It; ++It )
	{
		UClass* Class = *It;
		if( (Class->ClassFlags & CLASS_Intrinsic) != 0 && Class->GetOuter() && Class->GetOuter()->GetFName() != NAME_Core )
		{
			State.NativeClassMap.Add( Class->GetOuter()->GetFName(), Class );
		}
	}
}

/**
 * Loads the original and current version of every native script package (except Core) and compares them (exe 0x113DB8F0):
 *  - collects the intrinsic classes of every package into NativeClassMap (0x113D4640) before anything is loaded and moves the
 *    ones of the package that is about to be loaded into the new package (0x113D8EE0), so the loaded classes don't collide,
 *  - creates one FNativePackageComparison per original package, fills its original half from the original linker, and
 *    finds it again (0x113D42F0) when the current package is loaded to fill the latest half,
 *  - puts every loaded export object in the root set (0x1099C170) so it survives until the comparison,
 *  - then walks the comparisons: logs "Comparing: %s to %s", prints the summaries unless -nosummary and writes the patch
 *    classes into the writer.
 */
static void PatchProcessNativePackages( FScriptPatchState& State, FScriptPatchWriter& Writer )
{
	// free the previous comparisons
	for( INT Index = 0; Index < State.NativePackageComparisons.Num(); Index++ )
	{
		delete State.NativePackageComparisons(Index);
	}
	State.NativePackageComparisons.Empty();

	PatchCollectIntrinsicClasses( State );

	// ---- original versions ----
	GPatchVersionSuffix = TEXT("_OriginalVer");
	State.CachePackages( State.OriginalPackagePaths );
	for( INT Index = 0; Index < State.OriginalPackagePaths.Num(); Index++ )
	{
		const FString& OriginalPath = State.OriginalPackagePaths(Index);
		const FString PackageName = FFilename(OriginalPath).GetBaseFilename();
		if( State.IsScriptPackage( PackageName ) && appStricmp( *PackageName, TEXT("Core") ) != 0 )
		{
			UPackage* OriginalOuter = UObject::CreatePackage( NULL, *PackageName );
			PatchMoveIntrinsicClasses( State, FName( *PackageName ), OriginalOuter );
			warnf( TEXT("Loading original package '%s'"), *OriginalPath );
			UPackage* OriginalPackage = UObject::LoadPackage( OriginalOuter, *OriginalPath, PATCH_LOAD_FLAGS );
			ULinkerLoad* OriginalLinker = UObject::GetPackageLinker( OriginalPackage, *OriginalPath, PATCH_LOAD_FLAGS, NULL, NULL );
			check( OriginalLinker );											// exe line 1612: "Linker"

			FNativePackageComparison* Comparison = new FNativePackageComparison( PackageName );
			State.NativePackageComparisons.AddItem( Comparison );
			Comparison->Original = FPatchLinkerData( OriginalLinker, PackageName );
			for( INT ExportIndex = 0; ExportIndex < OriginalLinker->ExportMap.Num(); ExportIndex++ )
			{
				if( OriginalLinker->ExportMap(ExportIndex)._Object )
				{
					OriginalLinker->ExportMap(ExportIndex)._Object->AddToRoot();
				}
			}
		}
	}

	// ---- current versions ----
	GPatchVersionSuffix = TEXT("_LatestVer");
	State.CachePackages( State.CurrentPackagePaths );
	for( INT Index = 0; Index < State.CurrentPackagePaths.Num(); Index++ )
	{
		const FString& CurrentPath = State.CurrentPackagePaths(Index);
		const FString PackageName = FFilename(CurrentPath).GetBaseFilename();
		if( State.IsScriptPackage( PackageName ) && appStricmp( *PackageName, TEXT("Core") ) != 0 )
		{
			UPackage* CurrentOuter = UObject::CreatePackage( NULL, *PackageName );
			PatchMoveIntrinsicClasses( State, FName( *PackageName ), CurrentOuter );
			warnf( TEXT("Loading current package '%s'"), *CurrentPath );
			UPackage* CurrentPackage = UObject::LoadPackage( CurrentOuter, *CurrentPath, PATCH_LOAD_FLAGS );
			ULinkerLoad* CurrentLinker = UObject::GetPackageLinker( CurrentPackage, *CurrentPath, PATCH_LOAD_FLAGS, NULL, NULL );
			check( CurrentLinker );												// exe line 1650: "Linker"

			const INT ComparisonIndex = PatchFindComparison( State, PackageName );
			check( State.NativePackageComparisons.IsValidIndex(ComparisonIndex) );	// exe line 1653: "NativePackageComparisons.IsValidIndex(ComparisonIdx)"
			FNativePackageComparison* Comparison = State.NativePackageComparisons( ComparisonIndex );
			Comparison->Diff.FirstNewExportIndex = Comparison->Original.ExportMap.Num();
			Comparison->Diff.CurrentLinker = CurrentLinker;
			Comparison->Latest = FPatchLinkerData( CurrentLinker, PackageName );
			for( INT ExportIndex = 0; ExportIndex < CurrentLinker->ExportMap.Num(); ExportIndex++ )
			{
				if( CurrentLinker->ExportMap(ExportIndex)._Object )
				{
					CurrentLinker->ExportMap(ExportIndex)._Object->AddToRoot();
				}
			}
		}
	}

	// ---- comparisons ----
	for( INT Index = 0; Index < State.NativePackageComparisons.Num(); Index++ )
	{
		FNativePackageComparison* Comparison = State.NativePackageComparisons(Index);
		warnf( TEXT("%s================================================================%s"), TEXT("\r\n"), TEXT("\r\n") );
		warnf( TEXT("Comparing: %s to %s"), *Comparison->Latest.Filename, *Comparison->Original.Filename );
		Comparison->Compare();
		Comparison->PrintSummaries( State.Switches );

		if( Comparison->Diff.HasResults() )
		{
			warnf( TEXT("%sResults for %s:"), TEXT("\r\n"), *Comparison->PackageName );
			Comparison->Diff.PrintResults( 3 );
		}
		Comparison->GeneratePatches( Writer );
	}

	UObject::CollectGarbage( RF_Native, TRUE );
	GPatchVersionSuffix.Empty();
}

/**
 * Compares every other (content) package (exe 0x113DC530): the packages that are neither script nor native script
 * packages are loaded in their original and current version, compared, and the result is written to the patch header.
 */
static void PatchProcessContentPackages( FScriptPatchState& State, FScriptPatchWriter& Writer )
{
	for( INT Index = 0; Index < State.CurrentPackagePaths.Num(); Index++ )
	{
		const FString& CurrentPath = State.CurrentPackagePaths(Index);
		const FString PackageName = FFilename(CurrentPath).GetBaseFilename();
		// (the exe compares the name with "Envy_Effects" and ignores the result)
		if( State.IsScriptPackage( PackageName ) || State.IsNativeScriptPackage( PackageName ) )
		{
			continue;
		}

		const FString& OriginalPath = State.OriginalPackagePaths(Index);
		check( PackageName == FFilename(OriginalPath).GetBaseFilename() );		// exe line 1720: "PackageName==OriginalPackagePath.GetBaseFilename()"

		// original version
		GPatchVersionSuffix = TEXT("_OriginalVer");
		State.CachePackages( State.OriginalPackagePaths );
		UPackage* OriginalOuter = UObject::CreatePackage( NULL, *PackageName );
		PatchMoveIntrinsicClasses( State, NAME_None, NULL );
		GLog->Logf( TEXT("Loading original package '%s'"), *OriginalPath );
		UPackage* OriginalPackage = UObject::LoadPackage( OriginalOuter, *OriginalPath, PATCH_LOAD_FLAGS );
		ULinkerLoad* OriginalLinker = UObject::GetPackageLinker( OriginalPackage, *OriginalPath, PATCH_LOAD_FLAGS, NULL, NULL );
		check( OriginalLinker );												// exe line 1735: "OriginalLinker"

		// current version
		GPatchVersionSuffix = TEXT("_LatestVer");
		State.CachePackages( State.CurrentPackagePaths );
		UPackage* CurrentOuter = UObject::CreatePackage( NULL, *PackageName );
		PatchMoveIntrinsicClasses( State, NAME_None, NULL );
		GLog->Logf( TEXT("Loading current package '%s'"), *CurrentPath );
		UPackage* CurrentPackage = UObject::LoadPackage( CurrentOuter, *CurrentPath, PATCH_LOAD_FLAGS );
		ULinkerLoad* CurrentLinker = UObject::GetPackageLinker( CurrentPackage, *CurrentPath, PATCH_LOAD_FLAGS, NULL, NULL );
		check( CurrentLinker );													// exe line 1751: "LatestLinker"

		{
			FNativePackageComparison Comparison( FPatchLinkerData( CurrentLinker, PackageName ), FPatchLinkerData( OriginalLinker, PackageName ) );
			Comparison.Diff.FirstNewExportIndex = OriginalLinker->ExportMap.Num();
			Comparison.Diff.CurrentLinker = CurrentLinker;

			warnf( TEXT("%s================================================================%s"), TEXT("\r\n"), TEXT("\r\n") );
			warnf( TEXT("Comparing: %s to %s"), *Comparison.Latest.Filename, *Comparison.Original.Filename );
			Comparison.Compare();
			Comparison.PrintSummaries( State.Switches );
			if( Comparison.Diff.HasResults() )
			{
				warnf( TEXT("%sResults for %s:"), TEXT("\r\n"), *Comparison.Diff.PackageName );
				Comparison.Diff.PrintResults( 3 );
			}
			Comparison.GeneratePatches( Writer );
		}

		// Packages whose names contain _LOC, MPSounds or EngineMaterials keep their loaded objects: everything inside the
		// loaded packages goes into the root set; the other packages are unloaded (exe 0x1099C170 / 0x109A7D70 / 0x109DB7C0)
		const UBOOL bKeepObjects = CurrentPath.InStr(TEXT("_LOC")) != INDEX_NONE
								|| CurrentPath.InStr(TEXT("MPSounds")) != INDEX_NONE
								|| CurrentPath.InStr(TEXT("EngineMaterials")) != INDEX_NONE;
		if( bKeepObjects )
		{
			OriginalPackage->AddToRoot();
			CurrentPackage->AddToRoot();
			for( FObjectIterator It; It; ++It )
			{
				if( It->IsIn( OriginalPackage ) || It->IsIn( CurrentPackage ) )
				{
					It->AddToRoot();
				}
			}
		}
		else
		{
			UObject::ResetLoaders( OriginalPackage );
			UObject::ResetLoaders( CurrentPackage );
			UObject::CollectGarbage( RF_Native, TRUE );
		}
	}

	GPatchVersionSuffix.Empty();
	// the exe finishes by asking the package file cache to rebuild itself
	GPackageFileCache->CachePaths();
}

/**
 * Runs the whole patch generation (exe 0x113DCD10).
 *
 * @param Params	the commandlet's command line
 * @return 0 on success, 1 if the package files could not be found
 */
INT FScriptPatchState::Process( const FString& Params )
{
	UCommandlet::ParseCommandLine( *Params, Tokens, Switches );
	bNonIntel = Switches.FindItemIndex( TEXT("nonintel") ) != INDEX_NONE;

	if( !FindPackageFiles() )
	{
		return 1;
	}

	FScriptPatchWriter Writer( bNonIntel );
	PatchProcessNativePackages( *this, Writer );
	PatchProcessContentPackages( *this, Writer );
	Writer.BuildPatchList();
	return 0;
}

/*-----------------------------------------------------------------------------
	UPatchScriptCommandlet.
-----------------------------------------------------------------------------*/

/**
 * Exe vtable slot 5 of GPackageFileCache (0x10978D60 -> 0x10977E90): empties the package name -> file name lookup. The Core
 * interface (FPackageFileCache in UnFile.h) has no such virtual, so this reaches the lookup of the Core implementation
 * (FMapPackageFileCache in UnMisc.cpp: vtable pointer, then FileLookup as first member).
 */
static void PatchEmptyPackageFileCache()
{
	GPackageFileCache->EmptyPackageFileLookup();
}

/**
 * Exe 0x113DCE40.
 *
 * @param Params	the command line: [FilePattern [CurrentDirectory [OriginalDirectory]]] [-nonintel] [-nosummary] [-suppressoutput]
 * @return 0 on success
 */
INT UPatchScriptCommandlet::Main( const FString& Params )
{
	// The exe first calls virtual slot 5 (vtable +20, no arguments, 0x10978D60) of GPackageFileCache: it empties the package
	// name -> file name lookup (the exe's FPackageFileCache has a virtual here that is not in the 2007 interface, which puts
	// ClearDownloadedPackages at slot 5), so the patch run only finds the packages it caches itself (CachePackages).
	PatchEmptyPackageFileCache();

	PatchState = new FScriptPatchState();
	const INT Result = PatchState->Process( Params );
	delete PatchState;
	PatchState = NULL;
	return Result;
}

IMPLEMENT_CLASS(UPatchScriptCommandlet)

#endif	//#if GAMENAME == HUXLEYGAME
