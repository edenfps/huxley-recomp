// HuxleyCommandlet_02.types.h - C++-only types for huxleycommandlet.cpp slice 02 (idx 8-44, 0x110FAD90 - 0x110FC330 + CheckLoc Main).
// Merge into HuxleyNativeOnly.h later. 32-bit retail layout; 64BIT: pointer-size dependent items are marked.
//
// The four commandlet classes of huxleycommandlet.cpp are declared here under RECOMP_TYPE_ guards so slice 01 (which owns
// UConvertTextCommandlet::Main, UConvertINICommandlet::Main and UFixReferenceCommandlet::Main) can declare the same classes
// in its own types.h: the first definition wins. If slice 01's definition of a class has real member names, prefer it.
#pragma once
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"

// ---------------------------------------------------------------------------------------------------------------------
// The four commandlets. All four are registered by HuxleyCommandlet.cpp lines 8-11 with StaticClassFlags 0x10000008 =
// CLASS_Transient|CLASS_Intrinsic, UClass size 132 (=sizeof(UCommandlet)) except FixReference = 2220 (0x8AC).
// UCommandlet::Main is vtable +276 (slot 69), the slot-2 entry (+8) is the generated deleting destructor.
// UConvertTextCommandlet and UFixReferenceCommandlet (with its real member layout) are defined by slice 01's types header,
// which this file includes; only CheckLoc and ConvertINI are declared here. Note: slice 01 writes CLASS_Transient and
// package token HuxleyGame; the exe passes StaticClassFlags 0x10000008 (adds CLASS_Intrinsic) - see NOTES.
// The package token of DECLARE_CLASS is the argument StaticClass() passes to GetPrivateStaticClass: the exe's registrant
// AutoInitializeRegistrantsHuxleyEd (0x110E7780) calls all four with "HuxleyEd" ("Engine" in the IMPLEMENT_CLASS code is
// StaticConfigName). They are registered at the start of that registrant, see RegisterHuxleyEdCommandletClasses().
// ---------------------------------------------------------------------------------------------------------------------
#include "HuxleyCommandlet_01.types.h"

// HuxleyCommandlet.cpp:9 (IMPLEMENT_CLASS), vtable 0x11F25934. No data members (size 132).
#ifndef RECOMP_TYPE_UCheckLocCommandlet
#define RECOMP_TYPE_UCheckLocCommandlet
class UCheckLocCommandlet : public UCommandlet
{
public:
	virtual INT Main(const FString& Params);     // 0x110FC330, vtable +276 (slot 69)
	DECLARE_CLASS(UCheckLocCommandlet, UCommandlet, CLASS_Transient|CLASS_Intrinsic, HuxleyEd)	// IMPLEMENT_CLASS exe 0x110FB080
	UCheckLocCommandlet() { if (!HasAnyFlags(RF_ClassDefaultObject)) { AddToRoot(); } }			// inline ctor 0x110FAD90
	void InitializeIntrinsicPropertyValues();							// 0x110F56B0 (12th UClass ctor argument)
};
#endif

// HuxleyCommandlet.cpp:10. No data members (size 132). Main belongs to slice 01.
#ifndef RECOMP_TYPE_UConvertINICommandlet
#define RECOMP_TYPE_UConvertINICommandlet
class UConvertINICommandlet : public UCommandlet
{
public:
	virtual INT Main(const FString& Params);     // slice 01
	DECLARE_CLASS(UConvertINICommandlet, UCommandlet, CLASS_Transient|CLASS_Intrinsic, HuxleyEd)	// IMPLEMENT_CLASS exe 0x110FB180
	UConvertINICommandlet() { if (!HasAnyFlags(RF_ClassDefaultObject)) { AddToRoot(); } }			// inline ctor 0x110FAE70
	void InitializeIntrinsicPropertyValues();							// 0x110F56F0 (12th UClass ctor argument)
};
#endif

// ---------------------------------------------------------------------------------------------------------------------
// Value types of the two TMap<FString, ...> instantiations that CheckLoc builds. Both are 32 bytes: an FString and a
// TMap<FString,INT> (20 bytes: Pairs, Hash, HashCount=8; its pair is {HashNext, FString Key, INT Value} = 20 bytes).
// The exe has one set of template instantiations per type (see NOTES), so they are two distinct types with the same layout.
// The member names are guesses from how Main uses them.
// ---------------------------------------------------------------------------------------------------------------------

// Value of the TMap that the "Checking Localization Texts" part builds: package base name -> union of "Section.Key" strings.
// Pair node = 48 bytes (HashNext +0, Key FString +4, Value +16).
#ifndef RECOMP_TYPE_FCheckLocTextPackage
#define RECOMP_TYPE_FCheckLocTextPackage
struct FCheckLocTextPackage
{
	FString             Name;       // +0   set to the package base name when the entry is created (HuxleyCommandlet.cpp:845-850 area)
	TMap<FString,INT>   Keys;       // +12  "Section.Key" -> 1, filled during pass 0 from every language file found
};
#endif

// Value of the TMap that the "Checking Localization Packages" part builds: package name without the "_<lang>" suffix ->
// first package base name that carried a language suffix; Keys = names of the public objects in the loaded packages.
#ifndef RECOMP_TYPE_FCheckLocPackageGroup
#define RECOMP_TYPE_FCheckLocPackageGroup
struct FCheckLocPackageGroup
{
	FString             Base;       // +0   package base name (with the language suffix) that created the entry
	TMap<FString,INT>   Keys;       // +12  object path below the package ("Group.Name") -> 1
};
#endif

// Engine function used by CheckLoc and declared in the reference headers (UnFile.h:414); the exe's copy is 0x109756E0.
// GKnownLanguageExtensions (reference UnFile.h:665) is the exe's array at 0x1235D508 (null-terminated list of language codes).
