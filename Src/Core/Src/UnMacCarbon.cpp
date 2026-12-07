/*=============================================================================
	UnMacCarbon.cpp: Mac OS X support routines that reference the Carbon API.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

// !!! FIXME: would be nice to clean up the header conficts some day...

// Please note that most of the Mac OS X codepath aligns with the Unix
//  routines, but occasionally we need something that's in a Mac-specific
//  header, which tends to define things that conflict with Unreal's
//  headers, so we try to implement small pieces here and hook into them
//  from the larger pieces of Unreal source code.

// Only compile this on Mac OS X, but PLATFORM_MACOSX won't be defined here...
#if (defined(__APPLE__) && defined(__MACH__))

#include <Carbon/Carbon.h>

// Return the prefpath as a POSIX path in UTF-8 encoding, or NULL if it
//  couldn't determine it. Caller must delete[] the retval.
char *appMacGetBasePrefPath()
{
	char *RetVal = NULL;
	FSRef FolderRef;
	OSErr err = FSFindFolder(kUserDomain, kApplicationSupportFolderType, kCreateFolder, &FolderRef);
	if (err == noErr)
	{
		CFURLRef FolderURL = CFURLCreateFromFSRef(kCFAllocatorSystemDefault, &FolderRef);
		if (FolderURL != NULL)
		{
			CFStringRef FolderPath = CFURLCopyFileSystemPath(FolderURL, kCFURLPOSIXPathStyle);
			CFRelease(FolderURL);
			if (FolderPath != NULL)
			{
				const CFIndex Len = CFStringGetMaximumSizeForEncoding(CFStringGetLength(FolderPath) + 1, kCFStringEncodingUTF8);
				RetVal = new char[Len];
				if (!CFStringGetCString(FolderPath, RetVal, Len, kCFStringEncodingUTF8))
				{
					delete[] RetVal;
					RetVal = NULL;
				}
				CFRelease(FolderPath);
			}
		}
	}
	return RetVal;
}

#endif  // PLATFORM_MACOSX

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/

