// HuxleyCommandlet_01.types.h - C++-only types for huxleycommandlet.cpp slice 01 (0x110F7030 - 0x110F8E80).
// HuxleyCommandlet.cpp holds Webzen's content-maintenance commandlets (UConvertTextCommandlet, UFixReferenceCommandlet,
// UCheckLocCommandlet, UConvertINICommandlet). They are editor/content tools carried into the shipped exe; none of them is a
// server or dummy-client commandlet (those are UHuxleyServerCommandlet / UDummyClientsCommandlet in huxleyengine.cpp).
#pragma once
#include "RecompEngine.h"

/*-----------------------------------------------------------------------------
	FSourceControlIntegration (sourcecontrolintegration.cpp, the UnrealEd SCC wrapper)
-----------------------------------------------------------------------------*/
// The reference tree declares it in UnrealEd/Inc/SourceControlIntegration.h, which is not on build_check's include path.
// The exe's object is 1088 bytes (0x440): operator new(1088, 8) + constructor, destructor + free.
#ifndef RECOMP_TYPE_FSourceControlIntegration
#define RECOMP_TYPE_FSourceControlIntegration
class FSourceControlIntegration
{
public:
	FSourceControlIntegration();							// 0x114DFCF0
	~FSourceControlIntegration();							// 0x114DDBB0
	void CheckOut(const TCHAR* PackageName);				// 0x114DEE00 (by file name)
	void CheckOut(UObject* InPackage);						// 0x114DEF70 (by package; used by UFixReferenceCommandlet::SaveFixedPackage, link wave 1)
	BYTE Opaque[1088 - 4];									// layout not needed here (vptr-less, 1088 bytes total in the exe)
};
#endif

/*-----------------------------------------------------------------------------
	UConvertTextCommandlet
-----------------------------------------------------------------------------*/
#ifndef RECOMP_TYPE_UConvertTextCommandlet
#define RECOMP_TYPE_UConvertTextCommandlet
class UConvertTextCommandlet : public UCommandlet		// vtable slot 69 (+276) Main -> 0x110F7030; slot 2 (+8) -> 0x110FB000
{
public:
	virtual INT Main(const FString& Params);				// 0x110F7030
	// retail IMPLEMENT_CLASS (exe 0x110FB280): package "HuxleyEd", StaticClassFlags 0x10000008 = CLASS_Transient|CLASS_Intrinsic
	DECLARE_CLASS(UConvertTextCommandlet, UCommandlet, CLASS_Transient|CLASS_Intrinsic, HuxleyEd)
	UConvertTextCommandlet() { if (!HasAnyFlags(RF_ClassDefaultObject)) { AddToRoot(); } }	// inline ctor 0x110FAF50
	void InitializeIntrinsicPropertyValues();				// 0x110F5730 (12th UClass ctor argument)
};
#endif

/*-----------------------------------------------------------------------------
	UFixReferenceCommandlet
-----------------------------------------------------------------------------*/
// Loads every package (or just -PACKAGE=name), rewrites import-table references by a "Old=New" table (given as commandline
// tokens or the [ReferenceFix] ini section), optionally moves objects first (-MOVEOBJECT), and re-saves changed packages.
// Layout in the exe (32-bit, UCommandlet is 0x84 long): the commandlet's own data starts at +0x84, total 0x8AC.
//   +0x084 TMap<FString,FString> ReferenceFix   (TMapBase: Pairs +0x84 {Data,Num,Max}, Hash +0x90, HashCount +0x94; pair = {INT HashNext; Key; Value} = 28 bytes)
//   +0x098 UBOOL bModified                      set when a reference of the package being fixed changed
//   +0x09C TCHAR CurrentPackage[1024]           file name of the package being fixed (wcscpy_s(.., 0x400, ..) in Main)
//   +0x89C UBOOL bAutoSave                      -AUTOSAVE: save without asking
//   +0x8A0 TArray<UPackage*> LoadedPackages     packages GetOrLoadPackage has loaded (kept so they are loaded once)
class FSourceControlIntegration;
#ifndef RECOMP_TYPE_UFixReferenceCommandlet
#define RECOMP_TYPE_UFixReferenceCommandlet
class UFixReferenceCommandlet : public UCommandlet		// vtable slot 69 (+276) Main -> 0x110F8E80; slot 2 (+8) -> 0x110FB770
{
public:
	TMap<FString,FString> ReferenceFix;						// +0x84
	UBOOL bModified;										// +0x98
	TCHAR CurrentPackage[1024];								// +0x9C
	UBOOL bAutoSave;										// +0x89C
	TArray<UPackage*> LoadedPackages;						// +0x8A0

	virtual INT Main(const FString& Params);				// 0x110F8E80
	void FixupLinker(ULinkerLoad* Linker);					// 0x110F8270 (thiscall; called from the FixupImportMap hook 0x110F8E10)
	UPackage* GetOrLoadPackage(const TCHAR* PackageName);	// 0x110F8C70 (thiscall)
	void SaveFixedPackage(UPackage* Package, FSourceControlIntegration* SCC);	// 0x110F6630 (thiscall; not in this slice, name ours)
	// retail IMPLEMENT_CLASS (exe 0x110FB9D0): package "HuxleyEd", StaticClassFlags 0x10000008 = CLASS_Transient|CLASS_Intrinsic
	DECLARE_CLASS(UFixReferenceCommandlet, UCommandlet, CLASS_Transient|CLASS_Intrinsic, HuxleyEd)
	UFixReferenceCommandlet() { if (!HasAnyFlags(RF_ClassDefaultObject)) { AddToRoot(); } }	// inline ctor 0x110FB670 (members default-construct: TMap HashCount 8, empty arrays)
	void InitializeIntrinsicPropertyValues();				// 0x110F5670 (12th UClass ctor argument)
};
#endif

/*-----------------------------------------------------------------------------
	Routines of huxleycommandlet.cpp that precede this slice (0x110F6xxx, unattributed in assign.tsv) and routines of the
	engine this slice calls. Names are ours.
-----------------------------------------------------------------------------*/
// 0x110F6390 stdcall(FString* Out, ULinkerLoad* Linker, INT ImportIndex): "Outer.Outer.Name" path of an import, built by walking
// OuterIndex up to the package ("." between the parts; the loop of ImportMap(-1-OuterIndex) entries). Returns Out.
extern FString* HxFixRef_GetImportPath(FString* Out, ULinkerLoad* Linker, INT ImportIndex);
// 0x110F6B50 stdcall(ULinkerLoad* Linker, const FString* PackagePath): index of the import whose path equals PackagePath
// (case-insensitive), adding it (via 0x110F7F30) when missing; -1 when PackagePath is empty (Len <= 0).
extern INT HxFixRef_FindOrAddImportPackage(ULinkerLoad* Linker, const FString* PackagePath);
// 0x110F7F30 stdcall(ULinkerLoad* Linker, INT ImportIndex, const FString* NewPath): point import ImportIndex at NewPath
// ("Package.Name" or a bare package name). Defined in HuxleyCommandlet_01.cpp.
extern void HxFixRef_RewriteImport(ULinkerLoad* Linker, INT ImportIndex, const FString* NewPath);
// 0x123D28B0: Huxley hook in ULinkerLoad::FixupImportMap (0x109B5210): `if (!GIsGame && hook) hook(this)`, after the import table
// has been fixed up once. The exe's own ULinkerLoad is a 3240 class, the member names used below follow the reference ones.
extern void (*GFixupImportMapCallback)(ULinkerLoad* Linker);
// 0x123EE564: the commandlet instance the hook reports to (the exe's assert text calls it FixRefCommandlet).
extern UFixReferenceCommandlet* FixRefCommandlet;
// 0x123B68C4: 3240 appSaveStringToFile (0x1096F6E0) switch. When set the file is written as UTF-16 with the two-word
// header 0xFFFF 0xFEFF (the Webzen "unicode text" form), otherwise as plain ANSI when every character fits.
extern INT GHuxleyForceUnicodeSave;
// 0x1119E090 (HuxleyEngine_02.cpp): "A.B.C" -> nested CreatePackage / resolve, "" -> NULL. cdecl, FString by value.
extern UObject* HuxFindObjectByDottedName(FString Path);
// 0x10A20F00 cdecl(const TCHAR* Cmd, TArray<FString>* Tokens, TArray<FString>* Switches): UCommandlet::ParseCommandLine
// (same behaviour as the reference's static inline one).
