/*=============================================================================
	UStripSourceCommandlet.cpp: Load a .u file and remove the script text from
	all classes.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EditorPrivate.h"

/*-----------------------------------------------------------------------------
	UStripSourceCommandlet
-----------------------------------------------------------------------------*/

INT UStripSourceCommandlet::Main( const FString& Params )
{
	// PORT3240: retail 0x113C4A10 - ignores the command line; strips every game script package
	// (appGetGameScriptPackageNames(.., TRUE) = HuxleyGame, HuxleyMMOGame, HuxleyEd), no per-class log line.
	TArray<FString> PackageNames;
	appGetGameScriptPackageNames( PackageNames, TRUE );

	for( INT PackageIndex = 0; PackageIndex < PackageNames.Num(); PackageIndex++ )
	{
		const FString& PackageName = PackageNames(PackageIndex);
		FString FullPackageName;

		warnf( TEXT("Loading package %s..."), *PackageName );
		warnf(TEXT(""));

		// resolve the package name so that it is saved into the correct location
		GPackageFileCache->FindPackageFile(*PackageName, NULL, FullPackageName);

		UPackage* Package = LoadPackage( NULL, *FullPackageName, LOAD_NoWarn );
		if( !Package )
		{
			appErrorf( TEXT("Unable to load %s"), *PackageName );
		}

		for( TObjectIterator<UStruct> It; It; ++It )
		{
			if( It->GetOutermost() == Package )
			{
				if( It->ScriptText )
				{
					It->ScriptText->Text = FString(TEXT(" "));
					It->ScriptText->Pos = 0;
					It->ScriptText->Top = 0;
				}
				if( It->CppText )
				{
					It->CppText->Text = FString(TEXT(" "));
					It->CppText->Pos = 0;
					It->CppText->Top = 0;
				}
			}
		}

		warnf(TEXT(""));
		warnf(TEXT("Saving %s..."), *FullPackageName );
		SavePackage( Package, NULL, RF_Standalone, *FullPackageName, GWarn );
	}

	GIsRequestingExit=1;
	return 0;
}
IMPLEMENT_CLASS(UStripSourceCommandlet)

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
