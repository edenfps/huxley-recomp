/*=============================================================================
	UnScriptPatcher.h: Webzen/UE3 script patcher data (retail d:\huxley\...\Core\Inc\UnScriptPatcher.h).

	PORT3240: reconstructed from the retail exe (ULinkerLoad::IntegrateScriptPatches 0x109C22C0, patch readers
	0x109B6C00 / 0x11CF5CF0, FScriptPatcher ctor 0x10A2F4C0, name/import/export patch appliers 0x109B8DC0 /
	0x109C1DC0 / 0x109C1F40). The retail exe has NO code that fills the patcher (the only user of
	ULinkerLoad::ScriptPatcher, 0x123D28AC, is GetScriptPatcher), so at run time every linker finds no patch
	entry for its package and sets all six "integrated" flags at once. The structures below are laid out with the
	retail member offsets so a patch producer (UnPatchCommandlets) can fill them.
=============================================================================*/

#ifndef __UNSCRIPTPATCHER_H__
#define __UNSCRIPTPATCHER_H__

/** Binary export data of a patched export (retail: 16-byte header, size at +16, byte pointer at +20). */
struct FExportPatchData
{
	INT		Reserved[4];
	/** Number of bytes at Data. */
	INT		DataSize;
	/** Serialized export data, appended to the linker's patch reader. */
	BYTE*	Data;
};

/** Patch of the bytecode of a function export (retail layout, 32 bytes). */
struct FScriptPatchData
{
	INT		Reserved0;
	/** Path name of the export to patch (compared case insensitively with ULinker::GetExportPathName(i,NULL,TRUE)). */
	FString	ExportPathName;
	INT		Reserved16;
	INT		Reserved20;
	/** Object name of the export to patch (compared with FObjectExport::ObjectName). */
	FName	ObjectName;
};

/** Patch of a class default object (retail layout, 16 bytes). */
struct FDefaultsPatchData
{
	INT		Reserved0;
	/** Class name; the patch applies to the class default export (RF_ClassDefaultObject) whose ObjectName is this name. */
	FString	ClassName;
};

/** Patch of an enum (retail layout, 20 bytes). */
struct FEnumPatchData
{
	/** Object name of the enum export. */
	FName	ObjectName;
	/** Path name of the enum export (compared with ULinker::GetExportPathName(i,NULL,FALSE)). */
	FString	ExportPathName;
};

/** All patches of one package (retail layout, 92 bytes). */
struct FLinkerPatchData
{
	/** Name of the patched package. */
	FName						PackageName;
	/** Names added to the NameMap (applied by IntegrateScriptPatches). */
	TArray<FName>				NamePatches;
	/** Exports added to the ExportMap. */
	TArray<FObjectExport>		ExportPatches;
	/** Imports added to the ImportMap. */
	TArray<FObjectImport>		ImportPatches;
	/** One serialized data block per ExportPatches entry. */
	TArray<FExportPatchData*>	ExportPatchData;
	TArray<FDefaultsPatchData*>	DefaultsPatches;
	TArray<FEnumPatchData*>		EnumPatches;
	TArray<FScriptPatchData*>	ScriptPatches;
};

/** Holds the patches of all packages (retail: 12 bytes, a single TArray; ULinkerLoad::ScriptPatcher, 0x123D28AC). */
struct FScriptPatcher
{
	TArray<FLinkerPatchData*>	LinkerPatches;

	/** Finds the patch entry for a package, retail 0x10A2F220. */
	UBOOL GetLinkerPatch( FName PackageName, FLinkerPatchData*& OutPatch ) const
	{
		for( INT Index = 0; Index < LinkerPatches.Num(); Index++ )
		{
			if( LinkerPatches(Index)->PackageName == PackageName )
			{
				OutPatch = LinkerPatches(Index);
				return TRUE;
			}
		}
		return FALSE;
	}
};

/**
 * Archive that reads the patched export data (FExportPatchData bytes) out of memory; names and objects are
 * resolved through the patched package's linker (retail class at 0x11CF5CF0, 136 bytes).
 */
class FPatchReader : public FArchive
{
public:
	/** Appended export data of all patched exports. */
	TArray<BYTE>	Bytes;
	/** Current read position into Bytes. */
	INT				Offset;
	/** Linker of the patched package, resolves object/name indices. */
	class ULinkerLoad*	Loader;

	FPatchReader()
	:	Offset( 0 )
	,	Loader( NULL )
	{
		// retail 0x109B6C00: loading + transacting (the archive is not persistent)
		ArIsLoading		= TRUE;
		ArIsTransacting	= TRUE;
	}

	virtual void Serialize( void* V, INT Length )
	{
		appMemcpy( V, &Bytes(0) + Offset, Length );
		Offset += Length;
	}
	virtual void Preload( UObject* Object );
	virtual INT Tell()					{ return Offset; }
	virtual INT TotalSize()				{ return Bytes.Num(); }
	virtual void Seek( INT InPos )		{ Offset = InPos; }
	virtual FArchive& operator<<( class FName& N );
	virtual FArchive& operator<<( class UObject*& Res );
};

#endif
