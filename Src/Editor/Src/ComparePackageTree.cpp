/*=============================================================================
Compare package tree for differences with another package tree
Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EditorPrivate.h"

#if 0 // not in the Huxley exe

/*-----------------------------------------------------------------------------
UUComparePackageTree
-----------------------------------------------------------------------------*/

struct FLocalPackageInfo
{
	/* File Size */
	DWORD					FileSize;

	/* Package summary */
	FPackageFileSummary		Summary;

	/* Names */
	TArray< FString >		Names;
};

VOID GenerateListOfPackages( const FString &Dir, TArray< FString > &AllFiles )
{
	TCHAR *Extensions[] = { TEXT("upk"), /*TEXT("u"), */TEXT("war") };

	// For each extension
	for ( INT j=0; j<ARRAYSIZE( Extensions ); j++ )
	{
		// Find all files
		TArray< FString > Files;
		GFileManager->FindFiles( Files, *FString::Printf( TEXT("%s*.%s"), *Dir, Extensions[j] ), TRUE, FALSE );

		// Add to global list
		for ( INT i=0; i<Files.Num(); i++ )
		{
			FString TotalPath = Dir + Files(i);
			AllFiles.AddItem( TotalPath );
		}
	}

	// Recurse to sub directories
	TArray< FString > Dirs;
	GFileManager->FindFiles( Dirs, *FString::Printf( TEXT("%s*."), *Dir ), FALSE, TRUE );

	// Recurse
	for ( INT i=0; i<Dirs.Num(); i++ )
	{
		FString TotalPath = Dir + Dirs(i) + TEXT("\\");
		GenerateListOfPackages( TotalPath, AllFiles );
	}
}

FLocalPackageInfo* GetPackageInfo( const FString &PackageFile )
{
	// Open file
	FArchive *Ar = GFileManager->CreateFileReader( *PackageFile );
	if ( !Ar )
	{
		return NULL;
	}

	// Create info
	FLocalPackageInfo* Info = new FLocalPackageInfo;
	appMemzero( Info, sizeof( FLocalPackageInfo) );

	// Get file size
	Info->FileSize = Ar->TotalSize();

	// Read summary
	Ar->Seek( 0 );
	*Ar << Info->Summary;

	debugf( TEXT("Header for package '%s' read !"), *PackageFile );
	debugf( TEXT("  Flags: 0x%X"), Info->Summary.PackageFlags );
	debugf( TEXT("  CompressionFlags: 0x%X"), Info->Summary.CompressionFlags );

	// Compressed package
	if ( Info->Summary.PackageFlags & ( PKG_StoreFullyCompressed | PKG_StoreCompressed ) )
	{
		//warnf( TEXT("Package '%s' is fully compressed"), *PackageFile );
		delete Ar;
		return Info;
	}

	// Read names
	Ar->Seek( Info->Summary.NameOffset );
	for ( INT i=0; i<Info->Summary.NameCount; i++ )
	{
		// Read entry
		FString entry;
		QWORD flags = 0;

		*Ar << entry;
		*Ar << flags;

		// Add to name list
		Info->Names.AddItem( *entry );
	}

	// Done
	delete Ar;
	return Info;
}

FString FindPackagePathByPackageName( const TArray<FString> &Files, const FString &PackageName )
{
	// Linear search
	for ( INT i=0; i<Files.Num(); i++ )
	{
		FString ShortPackageName = FFilename( Files(i) ).GetBaseFilename();
		if ( appStricmp( *ShortPackageName, *PackageName ) == 0 )
		{
			return Files(i);
		}
	}

	// Not found
	return TEXT("");
}

VOID LoadFakeName( FArchive& Ar, FName &RetName, const TArray< FString > &Names )
{
	// Name
	NAME_INDEX NameIndex;
	Ar << NameIndex;
	INT Number;
	Ar << Number;

	// Simply create the name from the NameMap's name index and the serialized instance number
	if ( NameIndex >= 0 && NameIndex < Names.Num() )
	{
		RetName = FName( *Names( NameIndex ), Number );
	}
	else
	{
		RetName = NAME_None;
	}
}

VOID LoadExportInfo( FArchive& Ar, FObjectExport &E, const TArray< FString > &Names )
{
	// Normal shit
	Ar << E.ClassIndex;
	Ar << E.SuperIndex;
	Ar << E.OuterIndex;

	// Object name
	LoadFakeName( Ar, E.ObjectName, Names );

	// Other shit
	Ar << E.ArchetypeIndex;	
	Ar << E.ObjectFlags;
	Ar << E.SerialSize;

	if( E.SerialSize || (Ar.Ver() >= VER_MOVED_EXPORTIMPORTMAPS_ADDED_TOTALHEADERSIZE) )
	{
		Ar << E.SerialOffset;
	}

	// E.ComponentMap
	{
		INT NewNum=0;
		Ar << NewNum;
		
		for ( INT i=0; i<NewNum; i++ )
		{
			FName A;
			INT B;
			LoadFakeName( Ar, A, Names );
			Ar << B;
		}
	}

	if( Ar.Ver() < VER_FOBJECTEXPORT_EXPORTFLAGS )
	{
		E.ExportFlags = EF_None;
	}
	else
	{
		Ar << E.ExportFlags;
	}

	if (Ar.Ver() >= VER_LINKERFREE_PACKAGEMAP)
	{
		Ar << E.GenerationNetObjectCount;
		Ar << E.PackageGuid;
		if (Ar.Ver() >= VER_ADDED_FORCEDEXPORT_PACKAGEFLAGS)
		{
			Ar << E.PackageFlags;
		}
	}
}

VOID WriteFinalReport( const FString &Report )
{
	static FILE* f = NULL;

	if ( !f )
	{
		fopen_s( &f, "DiffReport.txt", "w" );
	}

	fwprintf_s( f, TEXT("%s\n"), *Report );
	fflush( f );
}

INT BinaryTestPackageDiff( const FString &PackageName, const FString &File1, const FString &File2 )
{
	// Reopen files
	FArchive* Ar1 = GFileManager->CreateFileReader( *File1 );
	check( Ar1 );
	FArchive* Ar2 = GFileManager->CreateFileReader( *File2 );
	check( Ar2 );

	// Skip header
	FPackageFileSummary Summary1;
	*Ar1 << Summary1;

	// Skip header
	FPackageFileSummary Summary2;
	*Ar2 << Summary2;

	// Compare size
	const INT FileSize = Ar1->TotalSize();
	const INT ChunkSize = 1 << 16;
	VOID* Buffer1 = appMalloc( ChunkSize );
	VOID* Buffer2 = appMalloc( ChunkSize );
	INT DataLeft = FileSize;
	while ( DataLeft )
	{
		// Get number of data to read
		INT ToRead = Min( DataLeft, ChunkSize );
		DataLeft -= ToRead;

		// Read data
		Ar1->Serialize( Buffer1, ToRead );
		Ar2->Serialize( Buffer2, ToRead );

		// Compare
		if ( appMemcmp( Buffer1, Buffer2, ToRead ) != 0 )
		{
			debugf( TEXT("%s: First binary difference around location %i"), *PackageName, Ar1->Tell() - ToRead );
			WriteFinalReport( FString::Printf( TEXT("%s: First binary difference around location %i"), *PackageName, Ar1->Tell() - ToRead ));
			break;
		}
	}

	// Clean up
	appFree( Buffer1 );
	appFree( Buffer2 );

	// Close files
	delete Ar1;
	delete Ar2;

	// Identical
	if ( DataLeft == 0 )
	{
		WriteFinalReport( FString::Printf( TEXT("%s: Files are binary identical"), *PackageName ) );
		return 0;
	}
	else
	{
		return FileSize;
	}
}

INT TestPackageDiff( const FString &PackageName, const FString &File1, const FString &File2 )
{
	BOOL HeaderDifferent = FALSE;

	// Get package1 info
	FLocalPackageInfo* Info1 = GetPackageInfo( File1 );
	if ( !Info1  )
	{
		debugf( TEXT("Package '%s' does not exist under 1st directories"), *PackageName );
		WriteFinalReport( FString::Printf( TEXT("%s: Missing in 1st directory"), *PackageName ) );
		return -1;
	}

	// Get package2 info
	FLocalPackageInfo* Info2 = GetPackageInfo( File2 );
	if ( !Info2 )
	{
		debugf( TEXT("Package '%s' does not exist under 2nd directory"), *PackageName );
		WriteFinalReport( FString::Printf( TEXT("%s: Missing in 2nd directory"), *PackageName ) );
		return -1;
	}

	// Test size
	if ( Info1->FileSize != Info2->FileSize )
	{
		debugf( TEXT("Package '%s' differs in size: %i vs %i"), *PackageName, Info1->FileSize, Info2->FileSize );
		WriteFinalReport( FString::Printf( TEXT("%s: Differs in size: %i vs %i"), *PackageName, Info1->FileSize, Info2->FileSize ) );
	}

	// Test engine version
	if ( Info1->Summary.EngineVersion != Info2->Summary.EngineVersion )
	{
		debugf( TEXT("Package '%s' differs in engine version: %i vs %i"), *PackageName, Info1->Summary.EngineVersion, Info2->Summary.EngineVersion );
		WriteFinalReport( FString::Printf( TEXT("%s: Differs in engine version: %i vs %i"), *PackageName, Info1->Summary.EngineVersion, Info2->Summary.EngineVersion ) );
		HeaderDifferent = TRUE;		
	}

	// Check compression
	if ( (Info1->Summary.PackageFlags & ( PKG_StoreFullyCompressed | PKG_StoreCompressed )) || (Info2->Summary.PackageFlags & ( PKG_StoreFullyCompressed | PKG_StoreCompressed )) )
	{
		debugf( TEXT("Package '%s' is stored as fully compressed"), *PackageName );
		WriteFinalReport( FString::Printf( TEXT("%s: Fully compressed, testing in binary mode"), *PackageName ) );

		// Different file size of compressed file
		if ( Info1->FileSize != Info2->FileSize )
		{
			return Info1->FileSize;
		}

		// Test byte by byte
		return BinaryTestPackageDiff( PackageName, File1, File2 );
	}

	// Test object count
	const INT NumExports = Info1->Summary.ExportCount;
	if ( NumExports != Info2->Summary.ExportCount )
	{
		debugf( TEXT("Package '%s' differs in object count: %i vs %i. No content diff will be made."), *PackageName, Info1->Summary.ExportCount, Info2->Summary.ExportCount );
		WriteFinalReport( FString::Printf( TEXT("%s: Differs in object count: %i vs %i"), *PackageName, Info1->Summary.ExportCount, Info2->Summary.ExportCount ) );
		return Info1->FileSize;
	}

	// Reopen files
	FArchive* Ar1 = GFileManager->CreateFileReader( *File1 );
	check( Ar1 );
	FArchive* Ar2 = GFileManager->CreateFileReader( *File2 );
	check( Ar2 );

	// Load exports
	debugf( TEXT("Loading exports1") );

	// Read export table for first package
	FObjectExport* Exports1 = new FObjectExport[ NumExports ];
	Ar1->Seek( Info1->Summary.ExportOffset );
	for ( INT i=0; i<NumExports; i++ )
	{
		LoadExportInfo( *Ar1, Exports1[i], Info1->Names );
	}

	// Load exports
	debugf( TEXT("Loading exports2") );

	// Read export table for second package
	FObjectExport* Exports2 = new FObjectExport[ NumExports ];
	Ar2->Seek( Info2->Summary.ExportOffset );
	for ( INT i=0; i<NumExports; i++ )
	{
		LoadExportInfo( *Ar2, Exports2[i], Info1->Names );
	}

	// Load exports
	debugf( TEXT("Comparing") );

	// Compare each export
	INT NumDifferentExports = 0;
	for ( INT i=0; i<NumExports; i++ )
	{
		// Get exports
		const FObjectExport& Export1 = Exports1[ i ];
		const FObjectExport& Export2 = Exports2[ i ];

		// Empty object, skip
		if ( Export1.SerialSize==0 && Export2.SerialSize==0 )
		{
			continue;
		}

		// Check the names
		if ( Export1.ObjectName != Export2.ObjectName )
		{
			debugf( TEXT("   Export[%i] (in %i) differs in names: %s vs %s ( %i vs %i bytes )"), i, Export1.OuterIndex, Export1.ObjectName.GetName(), Export2.ObjectName.GetName(), Export1.SerialSize, Export2.SerialSize );
			NumDifferentExports++;
			continue;
		}

		// Check the sizes
		if ( Export1.SerialSize != Export2.SerialSize )
		{
			debugf( TEXT("   Export[%i] (in %i) '%s' differs in data size ( %i vs %i bytes )"), i, Export1.OuterIndex, Export1.ObjectName.GetName(), Export1.SerialSize, Export2.SerialSize );
			NumDifferentExports++;
			continue;
		}

		// Compare data
		debugf( TEXT("Comparing object '%s', size %i"), Export1.ObjectName.GetName(), Export1.SerialSize );

		// Load data 1
		void* Buf1 = appMalloc( Export1.SerialSize );
		Ar1->Seek( Export1.SerialOffset	);
		Ar1->Serialize( Buf1, Export1.SerialSize );

		// Load data 2
		void* Buf2 = appMalloc( Export2.SerialSize );
		Ar2->Seek( Export2.SerialOffset	);
		Ar2->Serialize( Buf2, Export2.SerialSize );

		// Compare
		if ( appMemcmp( Buf1, Buf2, Export1.SerialSize ) != 0 )
		{
			warnf( TEXT("   Export[%i] (in %i) '%s' differs in data content"), i, Export1.OuterIndex, Export1.ObjectName.GetName() );
			WriteFinalReport( FString::Printf( TEXT("%s: Export[%i] (in %i) '%s' differs in data content ( at %i, size %i )"), *PackageName, i, Export1.OuterIndex, Export1.ObjectName.GetName(), Export1.SerialOffset, Export1.SerialSize ) );
			NumDifferentExports++;
		}

		// Free
		appFree( Buf1 );
		appFree( Buf2 );
	}

	if ( NumDifferentExports )
	{
		warnf( TEXT("%i different exports in package '%s'"), NumDifferentExports, *PackageName );
		WriteFinalReport( FString::Printf( TEXT("%s: %i different exports, package is differet"), *PackageName, NumDifferentExports ) );
		return Info1->FileSize;

	}
	else if ( !HeaderDifferent )
	{
		warnf( TEXT("Package '%s' seems to be identical"), *PackageName );
		WriteFinalReport( FString::Printf( TEXT("%s: seems to be identical"), *PackageName ) );
		return 0;
	}
	else
	{
		warnf( TEXT("Package '%s' has different header but content is identical"), *PackageName );
		WriteFinalReport( FString::Printf( TEXT("%s: has different header but content is identical"), *PackageName ) );
		return 0;
	}
}

INT UComparePackageTreeCommandlet::Main( const FString& Params )
{
	const TCHAR* Stream = *Params;

	// Get params
	FString Dir1, Dir2;
	if ( !ParseToken( Stream, Dir1, FALSE ))
	{
		warnf( TEXT("Missing first directory") );
		return -1;
	}
	if ( !ParseToken( Stream, Dir2, FALSE ))
	{
		warnf( TEXT("Missing second directory") );
		return -1;
	}

	// Single package check
	FString SinglePackage;
	ParseToken( Stream, SinglePackage, FALSE );

	// Generate list of files under first directory
	TArray< FString > Files1;
	GenerateListOfPackages( Dir1, Files1 );

	// Generate list of files under second directory
	TArray< FString > Files2;
	GenerateListOfPackages( Dir2, Files2 );

	// Single package mode
	if ( SinglePackage != TEXT("") )	
	{
		// Show info
		debugf( TEXT("Showing single diff of package '%s'"), *SinglePackage );

		// Find in both dir
		FString File1 = FindPackagePathByPackageName( Files1, SinglePackage );
		FString File2 = FindPackagePathByPackageName( Files2, SinglePackage );

		// Show info
		TestPackageDiff( SinglePackage, File1, File2 );
	}
	else
	{
		// There are different number of files in both tress
		if ( Files1.Num() != Files2.Num() )
		{
			warnf( TEXT("Number of packages in both trees are different: %i vs %i"), Files1.Num(), Files2.Num() );
		}

		// Make one list
		TArray< FString > TotalList;
		for ( INT i=0; i<Files1.Num(); i++ )
		{
			FString ShortPackageName = FFilename( Files1(i) ).GetBaseFilename();
			TotalList.AddUniqueItem( ShortPackageName );
		}
		for ( INT i=0; i<Files2.Num(); i++ )
		{
			FString ShortPackageName = FFilename( Files2(i) ).GetBaseFilename();
			TotalList.AddUniqueItem( ShortPackageName );
		}

		// Show info
		warnf( TEXT("%i total unique packages"), TotalList.Num() );

		// Test each package
		TArray< FString > DifferentPacakges;
		INT TotalDifferenceSizeKB = 0;
		for ( INT i=0; i<TotalList.Num(); i++ )
		{
			// Info
			FString PackageName = TotalList( i ); 
			INT Progress = (i * 100) / TotalList.Num();
			warnf( TEXT("Testing '%s' ( %i%% done ) "), *PackageName, Progress );

			// Quick exit
			if ( ::GetAsyncKeyState( VK_F12 ) & 0x8000 )
			{
				break;
			}

			// Find in both dir
			FString File1 = FindPackagePathByPackageName( Files1, PackageName );
			FString File2 = FindPackagePathByPackageName( Files2, PackageName );

			// Test package
			INT Diff = TestPackageDiff( PackageName, File1, File2 );

			// Accumulate difference size ( for stats )
			TotalDifferenceSizeKB += Diff > 0 ? (Diff / 1024) : 0;

			// Add to list of different packages
			if ( Diff != 0 )
			{
				DifferentPacakges.AddItem( PackageName );
			}
		}

		// Finalize
		WriteFinalReport( TEXT("------------------------") );
		WriteFinalReport( TEXT("Packages that differs:") );
		for ( INT i=0; i<DifferentPacakges.Num(); i++ )
		{
			WriteFinalReport( DifferentPacakges(i) );
		}
		WriteFinalReport( FString::Printf( TEXT("%1.1f MB of data"), ((FLOAT)TotalDifferenceSizeKB / 1024.0f ) ) );
	}

	GIsRequestingExit=1;
	return 0;
}

IMPLEMENT_CLASS(UComparePackageTreeCommandlet)

/*-----------------------------------------------------------------------------
The End.
-----------------------------------------------------------------------------*/
#endif // not in the Huxley exe
