/*=============================================================================
	FFileManagerWindows.h: Unreal Windows OS based file manager.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "CorePrivate.h"

#if _MSC_VER

#include "FFileManagerWindows.h"

#pragma pack (push,8)
#include <sys/stat.h>
#include <sys/utime.h>
#undef clock
#include <time.h>
#include <shlobj.h>
#pragma pack(pop)

/*-----------------------------------------------------------------------------
	FArchiveFileReaderWindows implementation
-----------------------------------------------------------------------------*/

FArchiveFileReaderWindows::FArchiveFileReaderWindows( HANDLE InHandle, const TCHAR* InFilename, FOutputDevice* InError, INT InSize )
:   Handle          ( InHandle )
,	Filename		( InFilename )
,   Error           ( InError )
,   Size            ( InSize )
,   Pos             ( 0 )
,   BufferBase      ( 0 )
,   BufferCount     ( 0 )
{
	ArIsLoading = ArIsPersistent = 1;
	StatsHandle = FILE_IO_STATS_GET_HANDLE( InFilename );
}

FArchiveFileReaderWindows::~FArchiveFileReaderWindows()
{
	if( Handle )
	{
		Close();
	}
}

UBOOL FArchiveFileReaderWindows::InternalPrecache( INT PrecacheOffset, INT PrecacheSize )
{
	// Only precache at current position and avoid work if precaching same offset twice.
	if( Pos == PrecacheOffset && (!BufferBase || !BufferCount || BufferBase != Pos) )
	{
		BufferBase = Pos;
		BufferCount = Min( Min( PrecacheSize, (INT)(ARRAY_COUNT(Buffer) - (Pos&(ARRAY_COUNT(Buffer)-1))) ), Size-Pos );
		BufferCount = Max(BufferCount,0); // clamp to 0
		INT Count=0;

		// Read data from device via Win32 ReadFile API.
		{
			SCOPED_FILE_IO_READ_STATS( StatsHandle, BufferCount, Pos );
			ReadFile( Handle, Buffer, BufferCount, (DWORD*)&Count, NULL );
		}

		if( Count!=BufferCount )
		{
			ArIsError = 1;
			Error->Logf( TEXT("ReadFile failed: Count=%i BufferCount=%i Error=%s"), Count, BufferCount, appGetSystemErrorMessage() );
		}
	}
	return TRUE;
}

void FArchiveFileReaderWindows::Seek( INT InPos )
{
	check(InPos>=0);
	check(InPos<=Size);
	if( SetFilePointer( Handle, InPos, 0, FILE_BEGIN )==INVALID_SET_FILE_POINTER )
	{
		ArIsError = 1;
		Error->Logf( TEXT("SetFilePointer Failed %i/%i: %i %s"), InPos, Size, Pos, appGetSystemErrorMessage() );
	}
	Pos         = InPos;
	BufferBase  = Pos;
	BufferCount = 0;
}

INT FArchiveFileReaderWindows::Tell()
{
	return Pos;
}

INT FArchiveFileReaderWindows::TotalSize()
{
	return Size;
}

UBOOL FArchiveFileReaderWindows::Close()
{
	if( Handle )
	{
		CloseHandle( Handle );
	}
	Handle = NULL;
	return !ArIsError;
}

void FArchiveFileReaderWindows::Serialize( void* V, INT Length )
{
	while( Length>0 )
	{
		INT Copy = Min( Length, BufferBase+BufferCount-Pos );
		if( Copy<=0 )
		{
			if( Length >= ARRAY_COUNT(Buffer) )
			{
				INT Count=0;
				// Read data from device via Win32 ReadFile API.
				{
					SCOPED_FILE_IO_READ_STATS( StatsHandle, Length, Pos );
					ReadFile( Handle, V, Length, (DWORD*)&Count, NULL );
				}
				if( Count!=Length )
				{
					ArIsError = 1;
					Error->Logf( TEXT("ReadFile failed: Count=%i Length=%i Error=%s for file %s"), 
						Count, Length, appGetSystemErrorMessage(), *Filename );
				}
				Pos += Length;
				BufferBase += Length;
				return;
			}
			InternalPrecache( Pos, MAXINT );
			Copy = Min( Length, BufferBase+BufferCount-Pos );
			if( Copy<=0 )
			{
				ArIsError = 1;
				Error->Logf( TEXT("ReadFile %s beyond EOF %i+%i/%i"), *Filename, Pos, Length, Size ); // PORT3240: retail 0x109CBC72 argument order
			}
			if( ArIsError )
			{
				return;
			}
		}
		appMemcpy( V, Buffer+Pos-BufferBase, Copy );
		Pos       += Copy;
		Length    -= Copy;
		V          = (BYTE*)V + Copy;
	}
}



/*-----------------------------------------------------------------------------
	FArchiveFileWriterWindows implementation
-----------------------------------------------------------------------------*/

FArchiveFileWriterWindows::FArchiveFileWriterWindows( HANDLE InHandle, const TCHAR* InFilename, FOutputDevice* InError, INT InPos )
:   Handle      ( InHandle )
,	Filename	( InFilename )
,   Error       ( InError )
,   Pos         ( InPos )
,   BufferCount ( 0 )
{
	ArIsSaving = ArIsPersistent = 1;
	StatsHandle = FILE_IO_STATS_GET_HANDLE( InFilename );
}

FArchiveFileWriterWindows::~FArchiveFileWriterWindows()
{
	if( Handle )
	{
		Close();
	}
	Handle = NULL;
}

void FArchiveFileWriterWindows::Seek( INT InPos )
{
	Flush();
	if( SetFilePointer( Handle, InPos, 0, FILE_BEGIN )==0xFFFFFFFF )
	{
		ArIsError = 1;
		Error->Logf( *LocalizeError("SeekFailed",TEXT("Core")) );
	}
	Pos = InPos;
}
	
INT FArchiveFileWriterWindows::Tell()
{
	return Pos;
}

UBOOL FArchiveFileWriterWindows::Close()
{
	Flush();
	if( Handle && !CloseHandle(Handle) )
	{
		ArIsError = 1;
		Error->Logf( *LocalizeError("WriteFailed",TEXT("Core")) );
	}
	Handle = NULL;
	return !ArIsError;
}

void FArchiveFileWriterWindows::Serialize( void* V, INT Length )
{
	Pos += Length;
	INT Copy;
	while( Length > (Copy=ARRAY_COUNT(Buffer)-BufferCount) )
	{
		appMemcpy( Buffer+BufferCount, V, Copy );
		BufferCount += Copy;
		Length      -= Copy;
		V            = (BYTE*)V + Copy;
		Flush();
	}
	if( Length )
	{
		appMemcpy( Buffer+BufferCount, V, Length );
		BufferCount += Length;
	}
}

void FArchiveFileWriterWindows::Flush()
{
	if( BufferCount )
	{
		SCOPED_FILE_IO_WRITE_STATS( StatsHandle, BufferCount, Pos );

		INT Result=0;
		if( !WriteFile( Handle, Buffer, BufferCount, (DWORD*)&Result, NULL ) )
		{
			ArIsError = 1;
			Error->Logf( *LocalizeError("WriteFailed",TEXT("Core")) );
		}
	}
	BufferCount = 0;
}


/*-----------------------------------------------------------------------------
	FFileManagerWindows implementation
-----------------------------------------------------------------------------*/


/**
 * Converts passed in filename to use an absolute path.
 *
 * @param	Filename	filename to convert to use an absolute path, safe to pass in already using absolute path
 * 
 * @return	filename using absolute path
 */
FString FFileManagerWindows::ConvertToAbsolutePath( const TCHAR* Filename )
{
	FString AbsolutePath = Filename;

	// See whether it is a relative path.
	if( AbsolutePath.StartsWith( TEXT("..") ) )
	{
		// And if that's the case append the base dir.
		AbsolutePath = FString(appBaseDir()) + AbsolutePath;
	}

	return AbsolutePath;
}

/**
 * Converts a path pointing into the installed directory (C:\Program Files\MyGame\ExampleGame\Config\ExampleEngine.ini)
 * to a path that a least-privileged user can write to (C:\<UserDir>\MyGame\ExampleGame\Config\ExampleEngine.ini)
 *
 * @param AbsolutePath Source path to convert
 *
 * @return Path to the user directory
 */
FString FFileManagerWindows::ConvertAbsolutePathToUserPath(const TCHAR* AbsolutePath)
{
	// if the user directory has been setup, use it
	if (WindowsUserDir.Len() > 0)
	{
		// @todo ship: figure out bUseUnpublished in the least hacked way
		UBOOL bUseUnpublished = GIsEditor || (appStristr(appCmdLine(), TEXT("Editor")) != NULL) || (appStristr(appCmdLine(), TEXT("CookPackages")) != NULL);

		const TCHAR* ReplaceBit;
		const TCHAR* UnpublishedPath;
		const TCHAR* PublishedPath;

		// @todo ship: Use GSys->Paths or something for the replacement, instead of hardcoded Content
		FString UserContentPath(AbsolutePath);
		for (INT Path = 0; Path < 2; Path++)
		{
			if (Path == 0)
			{
				ReplaceBit = TEXT("\\CookedPC\\");
				UnpublishedPath = TEXT("\\Unpublished\\CookedPC\\");
				PublishedPath = TEXT("\\Published\\CookedPC\\");
			}
			else
			{
				ReplaceBit = TEXT("\\Content\\");
				UnpublishedPath = TEXT("\\Unpublished\\Content\\");
				PublishedPath = TEXT("\\Published\\Content\\");
			}

			// make sure we aren't using one of the special paths
			if (UserContentPath.InStr(UnpublishedPath, FALSE, TRUE) == INDEX_NONE && UserContentPath.InStr(PublishedPath, FALSE, TRUE) == INDEX_NONE)
			{
				UserContentPath = UserContentPath.Replace(ReplaceBit, bUseUnpublished ? UnpublishedPath : PublishedPath);
			}
		}

		// replace C:\Program Files\MyGame\Binaries with C:\<UserDir>\Binaries
		return UserContentPath.Replace(*WindowsRootDir, *WindowsUserDir, TRUE);
	}
	else
	{
		// in the non-installed (dev) case, just return the original path in all cases
		return AbsolutePath;
	}
}


/*-----------------------------------------------------------------------------
	Public interface
-----------------------------------------------------------------------------*/

/**
 * PORT3240: retail FFileManagerWindows::Init (0x109CE910, vtable slot). Differences to stock: -installed is the only trigger (no
 * SHIPPING_PC_GAME branch, no "running in INSTALLED mode" log line), and the My Documents subdirectory comes from the
 * "MyDocumentsSubDirName=" key of ..\<Game>Game\Config\DefaultEngine.ini (the config cache does not exist yet), under
 * "<My Documents>\My UE3 Games\". Both failure paths show a message box and exit(1).
 */
void FFileManagerWindows::Init(UBOOL Startup)
{
	bIsRunningInstalled = ParseParam(appCmdLine(),TEXT("INSTALLED"));

	if (bIsRunningInstalled)
	{
		TCHAR UserPath[MAX_PATH];
		// get the My Documents directory
		SHGetFolderPath(NULL, CSIDL_PERSONAL, NULL, 0, UserPath);

		// get the per-game directory name to use inside the My Documents directory: load the default engine ini by hand
		FString DefaultIniContents;
		if (!appLoadFileToString(DefaultIniContents, *(appGameDir() + TEXT("Config\\DefaultEngine.ini")), this))
		{
			appMsgf(AMT_OK, TEXT("Failed to find default engine .ini file to retrieve My Documents subdirectory to use. Force quitting."));
			exit(1);
		}

		// find special key in the .ini file (case insensitive)
		#define MYDOC_KEY_NAME TEXT("MyDocumentsSubDirName=")
		// PORT3240: retail 0x109CEA35 calls appStristr (0x10968F80), plain substring, no word-boundary test like appStrfind
		const TCHAR* KeyPos = appStristr(*DefaultIniContents, MYDOC_KEY_NAME);
		if (KeyPos == NULL)
		{
			appMsgf(AMT_OK, TEXT("Failed to find %s key in DefaultEngine.ini. Force quitting."), MYDOC_KEY_NAME);
			exit(1);
		}

		// skip over the key to get the value and everything after it, then take the first line
		FString Value = DefaultIniContents.Mid((INT)(KeyPos - *DefaultIniContents) + appStrlen(MYDOC_KEY_NAME));
		TArray<FString> Lines;
		Value.ParseIntoArray(&Lines, TEXT("\r\n"), TRUE);

		// make the base user dir path
		WindowsUserDir = FString(UserPath) + TEXT("\\My UE3 Games\\") + (Lines.Num() > 0 ? Lines(0) : FString(TEXT(""))) + TEXT("\\");

		// find out our executable path
		WindowsRootDir = appBaseDir();
		// strip off the Binaries directory
		WindowsRootDir = WindowsRootDir.Left(WindowsRootDir.InStr(TEXT("\\Binaries\\"), TRUE) + 1);
	}
}

UBOOL FFileManagerWindows::SetDefaultDirectory()
{
	return TCHAR_CALL_OS(SetCurrentDirectoryW(appBaseDir()),SetCurrentDirectoryA(TCHAR_TO_ANSI(appBaseDir())))!=0;
}

FString FFileManagerWindows::GetCurrentDirectory()
{
	return appBaseDir();
}

FArchive* FFileManagerWindows::CreateFileReader( const TCHAR* InFilename, DWORD Flags, FOutputDevice* Error )
{
	// first look in User Directory
	FArchive* ReturnValue = InternalCreateFileReader( *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(InFilename)), Flags, Error );

	// if not found there, then look in the install directory
	if (ReturnValue == NULL)
	{
		ReturnValue = InternalCreateFileReader( *ConvertToAbsolutePath(InFilename), Flags, Error );
	}

	return ReturnValue;
}

/**
* Dummy archive that doesn't actually write anything
* it just updates the file pos when seeking
*/
class FArchiveFileWriterDummy : public FArchive
{
public:
	FArchiveFileWriterDummy()
		:	Pos(0)
	{
		ArIsSaving = ArIsPersistent = 1;
	}
	virtual ~FArchiveFileWriterDummy()
	{
		Close();
	}
	virtual void Seek( INT InPos )
	{
		Pos = InPos;
	}
	virtual INT Tell()
	{
		return Pos;
	}
	virtual void Serialize( void* V, INT Length )
	{
		Pos += Length;
	}
	virtual FName GetArchiveName() const { return TEXT("FArchiveFileWriterDummy"); }
protected:
	INT             Pos;
};

FArchive* FFileManagerWindows::CreateFileWriter( const TCHAR* Filename, DWORD Flags, FOutputDevice* Error )
{
#if WITH_SHA_VALIDATE_ENABLED
	// Only allow writes to files that are not signed 
	// Except if the file is missing (that way corrupt ini files can be autogenerated by deleting them)
	BYTE TempHash[20];
	if( appGetFileSHAHash(Filename,TempHash) &&
		FileSize(Filename) != -1 )
	{
		debugf(NAME_DevLoad,TEXT("Can't write to signed game file: %s"),Filename);
		return new FArchiveFileWriterDummy();
	}
#endif
	
	return InternalCreateFileWriter( *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(Filename)), Flags, Error );
}

INT FFileManagerWindows::FileSize( const TCHAR* Filename )
{
	// try user directory first
	INT ReturnValue = InternalFileSize( *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(Filename)) );
	if (ReturnValue == -1)
	{
		ReturnValue = InternalFileSize( *ConvertToAbsolutePath(Filename) );
	}
	return ReturnValue;
}

INT FFileManagerWindows::UncompressedFileSize( const TCHAR* Filename )
{
	// default to not using the uncompressed file size
	INT Result = -1;	
	// check for the presence of a .uncompressed_size manifest file which mirrors the Filename
	// if it exists, then the file was fully compressed, so we get the original uncompressed size for it
	FString UnCompressedSizeFilename = FString(Filename) + FString(TEXT(".uncompressed_size"));
	if( FileSize(*UnCompressedSizeFilename) != -1 )
	{
		FString SizeString;
		appLoadFileToString(SizeString, *UnCompressedSizeFilename);
		check(SizeString.Len());
		// get the uncompressed size from the file
		Result = appAtoi(*SizeString);
	}
	return Result;
}

DWORD FFileManagerWindows::Copy( const TCHAR* DestFile, const TCHAR* SrcFile, UBOOL ReplaceExisting, UBOOL EvenIfReadOnly, UBOOL Attributes, FCopyProgress* Progress )
{
	// we can only write to user directory, but source may be user or install (try user first)
	DWORD ReturnValue = InternalCopy( *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(DestFile)), *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(SrcFile)), ReplaceExisting, EvenIfReadOnly, Attributes, Progress );
	if (ReturnValue != COPY_OK)
	{
		ReturnValue = InternalCopy( *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(DestFile)), *ConvertToAbsolutePath(SrcFile), ReplaceExisting, EvenIfReadOnly, Attributes, Progress );
	}

	return ReturnValue;
}

UBOOL FFileManagerWindows::Delete( const TCHAR* Filename, UBOOL RequireExists, UBOOL EvenReadOnly )
{
#if WITH_SHA_VALIDATE_ENABLED
	// Only allow writes to files that are not signed 
	// Except if the file is missing (that way corrupt ini files can be autogenerated by deleting them)
	BYTE TempHash[20];
	if( appGetFileSHAHash(Filename,TempHash) )
	{
		debugf(NAME_DevLoad,TEXT("Can't delete signed game file: %s"),Filename);
		return FALSE;
	}
#endif
	
	// we can only delete from user directory
	return InternalDelete( *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(Filename)), RequireExists, EvenReadOnly );
}

UBOOL FFileManagerWindows::IsReadOnly( const TCHAR* Filename )
{
	return InternalIsReadOnly( *ConvertToAbsolutePath(Filename) );
}

UBOOL FFileManagerWindows::Move( const TCHAR* Dest, const TCHAR* Src, UBOOL Replace, UBOOL EvenIfReadOnly, UBOOL Attributes )
{
	// we can only write to user directory, but source may be user or install (try user first)
	UBOOL ReturnValue = InternalMove( *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(Dest)), *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(Src)), Replace, EvenIfReadOnly, Attributes );
	if (ReturnValue == FALSE)
	{
		ReturnValue = InternalMove( *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(Dest)), *ConvertToAbsolutePath(Src), Replace, EvenIfReadOnly, Attributes );
	}

	return ReturnValue;
}

UBOOL FFileManagerWindows::MakeDirectory( const TCHAR* Path, UBOOL Tree )
{
	return InternalMakeDirectory( *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(Path)), Tree );
}

UBOOL FFileManagerWindows::DeleteDirectory( const TCHAR* Path, UBOOL RequireExists, UBOOL Tree )
{
	return InternalDeleteDirectory( *ConvertToAbsolutePath(Path), RequireExists, Tree );
}

void FFileManagerWindows::FindFiles( TArray<FString>& Result, const TCHAR* Filename, UBOOL Files, UBOOL Directories )
{
	// first perform the find in the User directory
	InternalFindFiles( Result, *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(Filename)), Files, Directories );
	
	// now do the find in the install directory
	TArray<FString> InstallDirResults;
	InternalFindFiles( InstallDirResults, *ConvertToAbsolutePath(Filename), Files, Directories );

	// now add any new files to the results (so that user dir files override install dir files)
	for (INT InstallFileIndex = 0; InstallFileIndex < InstallDirResults.Num(); InstallFileIndex++)
	{
		Result.AddUniqueItem(*InstallDirResults(InstallFileIndex));
	}
}

DOUBLE FFileManagerWindows::GetFileAgeSeconds( const TCHAR* Filename )
{
	// first look for the file in the user dir
	DOUBLE ReturnValue = InternalGetFileAgeSeconds( *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(Filename)) );
	// then look in install dir if it failed to be found
	if (ReturnValue == -1.0)
	{
		ReturnValue = InternalGetFileAgeSeconds( *ConvertToAbsolutePath(Filename) );
	}

	return ReturnValue;
}

DOUBLE FFileManagerWindows::GetFileTimestamp( const TCHAR* Filename )
{
	// first look for the file in the user dir
	DOUBLE ReturnValue = InternalGetFileTimestamp( *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(Filename)) );
	// then look in install dir if it failed to be found
	if (ReturnValue == -1.0)
	{
		ReturnValue = InternalGetFileTimestamp( *ConvertToAbsolutePath(Filename) );
	}

	return ReturnValue;
}

UBOOL FFileManagerWindows::GetTimestamp( const TCHAR* Filename, timestamp& Timestamp )
{
	// first look for the file in the user dir
	UBOOL ReturnValue = InternalGetTimestamp( *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(Filename)), Timestamp );
	// then look in install dir if it failed to be found
	if (ReturnValue == FALSE)
	{
		ReturnValue = InternalGetTimestamp( *ConvertToAbsolutePath(Filename), Timestamp );
	}

	return ReturnValue;
}


/**
 * Updates the modification time of the file on disk to right now, just like the unix touch command
 * @param Filename Path to the file to touch
 * @return TRUE if successful
 */
UBOOL FFileManagerWindows::TouchFile(const TCHAR* Filename)
{
	// first look for the file in the user dir
	UBOOL ReturnValue = InternalTouchFile( *ConvertAbsolutePathToUserPath(*ConvertToAbsolutePath(Filename)) );
	// then look in install dir if it failed to be found
	if (ReturnValue == FALSE)
	{
		ReturnValue = InternalGetFileTimestamp( *ConvertToAbsolutePath(Filename) );
	}

	return ReturnValue;
}

/*-----------------------------------------------------------------------------
	Internal interface
-----------------------------------------------------------------------------*/

FArchive* FFileManagerWindows::InternalCreateFileReader( const TCHAR* Filename, DWORD Flags, FOutputDevice* Error )
{
	DWORD  Access    = GENERIC_READ;
	DWORD  WinFlags  = FILE_SHARE_READ;
	DWORD  Create    = OPEN_EXISTING;
	HANDLE Handle    = TCHAR_CALL_OS( CreateFileW( Filename, Access, WinFlags, NULL, Create, FILE_ATTRIBUTE_NORMAL, NULL ), CreateFileA( TCHAR_TO_ANSI(Filename), Access, WinFlags, NULL, Create, FILE_ATTRIBUTE_NORMAL, NULL ) );
	if( Handle==INVALID_HANDLE_VALUE )
	{
		if( Flags & FILEREAD_NoFail )
		{
			appErrorf( TEXT("Failed to read file: %s"), Filename );
		}
		return NULL;
	}

	FArchive* retArch = new FArchiveFileReaderWindows(Handle,Filename,Error,GetFileSize(Handle,NULL));
	if( retArch && (Flags & FILEREAD_SaveGame) )
	{
		retArch->SetIsSaveGame( TRUE );
	}
	return retArch;
}

FArchive* FFileManagerWindows::InternalCreateFileWriter( const TCHAR* Filename, DWORD Flags, FOutputDevice* Error )
{
	MakeDirectory(*FFilename(Filename).GetPath(), TRUE);

	if( (GFileManager->FileSize (Filename) >= 0) && (Flags & FILEWRITE_EvenIfReadOnly) )
	{
		TCHAR_CALL_OS(SetFileAttributesW(Filename, 0),SetFileAttributesA(TCHAR_TO_ANSI(Filename), 0));
	}
	DWORD  Access    = GENERIC_WRITE;
	DWORD  WinFlags  = (Flags & FILEWRITE_AllowRead) ? FILE_SHARE_READ : 0;
	DWORD  Create    = (Flags & FILEWRITE_Append) ? OPEN_ALWAYS : (Flags & FILEWRITE_NoReplaceExisting) ? CREATE_NEW : CREATE_ALWAYS;
	HANDLE Handle    = TCHAR_CALL_OS( CreateFileW( Filename, Access, WinFlags, NULL, Create, FILE_ATTRIBUTE_NORMAL, NULL ), CreateFileA( TCHAR_TO_ANSI(Filename), Access, WinFlags, NULL, Create, FILE_ATTRIBUTE_NORMAL, NULL ) );
	INT    Pos       = 0;
	if( Handle==INVALID_HANDLE_VALUE )
	{
		if( Flags & FILEWRITE_NoFail )
		{
			appErrorf( TEXT("Failed to create file: %s"), Filename );
		}
		return NULL;
	}
	if( Flags & FILEWRITE_Append )
	{
		Pos = SetFilePointer( Handle, 0, 0, FILE_END );
	}
	FArchive* retArch = new FArchiveFileWriterWindows(Handle,Filename,Error,Pos);
	if( retArch && (Flags & FILEWRITE_SaveGame) )
	{
		retArch->SetIsSaveGame( TRUE );
	}
	return retArch;
}

INT FFileManagerWindows::InternalFileSize( const TCHAR* Filename )
{
	HANDLE Handle = TCHAR_CALL_OS( CreateFileW( Filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL ), CreateFileA( TCHAR_TO_ANSI(Filename), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL ) );
	if( Handle==INVALID_HANDLE_VALUE )
	{
		return -1;
	}
	DWORD Result = GetFileSize( Handle, NULL );
	CloseHandle( Handle );
	return Result;
}

DWORD FFileManagerWindows::InternalCopy( const TCHAR* DestFile, const TCHAR* SrcFile, UBOOL ReplaceExisting, UBOOL EvenIfReadOnly, UBOOL Attributes, FCopyProgress* Progress )
{
	if( EvenIfReadOnly )
	{
		TCHAR_CALL_OS(SetFileAttributesW(DestFile, 0),SetFileAttributesA(TCHAR_TO_ANSI(DestFile), 0));
	}
	DWORD Result;
	if( Progress )
	{
		Result = FFileManagerGeneric::Copy( DestFile, SrcFile, ReplaceExisting, EvenIfReadOnly, Attributes, Progress );
	}
	else
	{
		if( TCHAR_CALL_OS(CopyFileW(SrcFile, DestFile, !ReplaceExisting),CopyFileA(TCHAR_TO_ANSI(SrcFile), TCHAR_TO_ANSI(DestFile), !ReplaceExisting)) != 0)
		{
			Result = COPY_OK;
		}
		else
		{
			Result = COPY_MiscFail;
		}
	}
	if( Result==COPY_OK && !Attributes )
	{
		TCHAR_CALL_OS(SetFileAttributesW(DestFile, 0),SetFileAttributesA(TCHAR_TO_ANSI(DestFile), 0));
	}
	return Result;
}

UBOOL FFileManagerWindows::InternalDelete( const TCHAR* Filename, UBOOL RequireExists, UBOOL EvenReadOnly )
{
	if( EvenReadOnly )
	{
		TCHAR_CALL_OS(SetFileAttributesW(Filename,FILE_ATTRIBUTE_NORMAL),SetFileAttributesA(TCHAR_TO_ANSI(Filename),FILE_ATTRIBUTE_NORMAL));
	}
	INT Result = TCHAR_CALL_OS(DeleteFile(Filename),DeleteFileA(TCHAR_TO_ANSI(Filename)))!=0 || (!RequireExists && GetLastError()==ERROR_FILE_NOT_FOUND);
	if( !Result )
	{
		DWORD error = GetLastError();
		debugf( NAME_Error, TEXT("Error deleting file '%s' (GetLastError: %d)"), Filename, error );
	}
	return Result!=0;
}

UBOOL FFileManagerWindows::InternalIsReadOnly( const TCHAR* Filename )
{
	DWORD rc;
	if( FileSize( Filename ) < 0 )
	{
		return( 0 );
	}
	rc = TCHAR_CALL_OS(GetFileAttributesW(Filename),GetFileAttributesA(TCHAR_TO_ANSI(Filename)));
	if (rc != 0xFFFFFFFF)
	{
		return ((rc & FILE_ATTRIBUTE_READONLY) != 0);
	}
	else
	{
		debugf( NAME_Error, TEXT("Error reading attributes for '%s'"), Filename );
		return (0);
	}
}

UBOOL FFileManagerWindows::InternalMove( const TCHAR* Dest, const TCHAR* Src, UBOOL Replace, UBOOL EvenIfReadOnly, UBOOL Attributes )
{
	//warning: MoveFileEx is broken on Windows 95 (Microsoft bug).
	Delete( Dest, 0, EvenIfReadOnly );
	INT Result = TCHAR_CALL_OS( MoveFileW(Src,Dest), MoveFileA(TCHAR_TO_ANSI(Src),TCHAR_TO_ANSI(Dest)) );
	if( !Result )
	{
		DWORD error = GetLastError();
		debugf( NAME_Error, TEXT("Error moving file '%s' to '%s' (GetLastError: %d)"), Src, Dest, error );
	}
	return Result!=0;
}

UBOOL FFileManagerWindows::InternalMakeDirectory( const TCHAR* Path, UBOOL Tree )
{
	if( Tree )
	{
		return FFileManagerGeneric::MakeDirectory( Path, Tree );
	}
	return TCHAR_CALL_OS( CreateDirectoryW(Path,NULL), CreateDirectoryA(TCHAR_TO_ANSI(Path),NULL) )!=0 || GetLastError()==ERROR_ALREADY_EXISTS;
}

UBOOL FFileManagerWindows::InternalDeleteDirectory( const TCHAR* Path, UBOOL RequireExists, UBOOL Tree )
{
	if( Tree )
		return FFileManagerGeneric::DeleteDirectory( Path, RequireExists, Tree );
	return TCHAR_CALL_OS( RemoveDirectoryW(Path), RemoveDirectoryA(TCHAR_TO_ANSI(Path)) )!=0 || (!RequireExists && GetLastError()==ERROR_FILE_NOT_FOUND);
}

void FFileManagerWindows::InternalFindFiles( TArray<FString>& Result, const TCHAR* Filename, UBOOL Files, UBOOL Directories )
{
	HANDLE Handle=NULL;
#if UNICODE
	if( GUnicodeOS )
	{
		WIN32_FIND_DATAW Data;
		Handle=FindFirstFileW(Filename,&Data);
		if( Handle!=INVALID_HANDLE_VALUE )
		{
			do
			{
				if
				(   appStricmp(Data.cFileName,TEXT("."))
				&&  appStricmp(Data.cFileName,TEXT(".."))
				&&  ((Data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)?Directories:Files) )
				{
					new(Result)FString(Data.cFileName);
				}
			}
			while( FindNextFileW(Handle,&Data) );
		}
	}
	else
#endif
	{
		WIN32_FIND_DATAA Data;
		Handle=FindFirstFileA(TCHAR_TO_ANSI(Filename),&Data);
		if( Handle!=INVALID_HANDLE_VALUE )
		{
			do
			{
				TStringConversion<TCHAR,ANSICHAR,FANSIToTCHAR_Convert,MAX_PATH> Name(Data.cFileName);
				if (appStricmp(Name,TEXT(".")) && appStricmp(Name,TEXT("..")) &&
					((Data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? Directories : Files) )
				{
					new(Result)FString(Name);
				}
			}
			while( FindNextFileA(Handle,&Data) );
		}
	}
	if( Handle!=INVALID_HANDLE_VALUE )
	{
		FindClose( Handle );
	}
}

// PORT3240: retail 0x109CC750 (and 0x109CC840/0x109CC900/0x109CCA40 below) was built with VS2005's default 64-bit
// time_t: _wstat64i32/_stat64i32, _time64, _difftime64, _gmtime64_s, _wutime64/_utime64. Our build defines
// _USE_32BIT_TIME_T globally (Tools/build.py), so these call the 64-bit variants explicitly.
DOUBLE FFileManagerWindows::InternalGetFileAgeSeconds( const TCHAR* Filename )
{
	struct _stat64i32 FileInfo;
	if( 0 == TCHAR_CALL_OS( _wstat64i32( Filename, &FileInfo ), _stat64i32( TCHAR_TO_ANSI( Filename ), &FileInfo ) ) )
	{
		__time64_t CurrentTime, FileTime;
		FileTime = FileInfo.st_mtime;
		_time64( &CurrentTime );
		return _difftime64( CurrentTime, FileTime );
	}
	return -1.0;
}

DOUBLE FFileManagerWindows::InternalGetFileTimestamp( const TCHAR* Filename )
{
	// PORT3240: retail 0x109CC840, 64-bit time (see InternalGetFileAgeSeconds)
	struct _stat64i32 FileInfo;
	if( 0 == TCHAR_CALL_OS( _wstat64i32( Filename, &FileInfo ), _stat64i32( TCHAR_TO_ANSI( Filename ), &FileInfo ) ) )
	{
		__time64_t FileTime;
		FileTime = FileInfo.st_mtime;
		return FileTime;
	}
	return -1.0;
}

UBOOL FFileManagerWindows::InternalGetTimestamp( const TCHAR* Filename, timestamp& Timestamp )
{
	appMemzero( &Timestamp, sizeof(Timestamp) );
	// PORT3240: retail 0x109CC900, 64-bit time + _gmtime64_s (see InternalGetFileAgeSeconds)
	struct _stat64i32 FileInfo;
	if( 0 == TCHAR_CALL_OS( _wstat64i32( Filename, &FileInfo ), _stat64i32( TCHAR_TO_ANSI( Filename ), &FileInfo ) ) )
	{
		__time64_t	FileTime;
		FileTime = FileInfo.st_mtime;
		tm Time;
		_gmtime64_s(&Time,&FileTime);
		Timestamp.Day       = Time.tm_mday;
		Timestamp.Month     = Time.tm_mon;
		Timestamp.DayOfWeek = Time.tm_wday;
		Timestamp.DayOfYear = Time.tm_yday;
		Timestamp.Hour      = Time.tm_hour;
		Timestamp.Minute    = Time.tm_min;
		Timestamp.Second    = Time.tm_sec;
		Timestamp.Year      = Time.tm_year + 1900;
		return TRUE;
	}
	return FALSE;
}

/**
 * Updates the modification time of the file on disk to right now, just like the unix touch command
 * @param Filename Path to the file to touch
 * @return TRUE if successful
 */
UBOOL FFileManagerWindows::InternalTouchFile(const TCHAR* Filename)
{
	// PORT3240: retail 0x109CCA40, 64-bit time (see InternalGetFileAgeSeconds)
	__time64_t Now;
	// get the current time
	_time64(&Now);

	// use now as the time to set
	__utimbuf64 Time;
	Time.modtime = Now;
	Time.actime = Now;

	// set it to the file
	INT ReturnCode = TCHAR_CALL_OS( _wutime64(Filename, &Time), _utime64(TCHAR_TO_ANSI(Filename), &Time));

	// 0 return code was a success
	return ReturnCode == 0;
}

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/

