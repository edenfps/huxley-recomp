// HuxleyGame slice 21 (idx 1443-1496, 0x11179680-0x1117C550+), huxleygame.c lines 41536-44564.
// Mostly compiler-generated: scalar deleting destructors, struct destructors, TArray<T>::Remove(Index,Count) instantiations
// (all listed in NOTES only). Real source here: two UHuxleyWeaponData exec thunks, AHuxleyKAsset::Tick, and the two
// C++-only commandlets (UHuxleyLevelCheckCommandlet::Main, UHuxleyReplaceActorCommandlet::Main).
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyGame_21.types.h"

// ---------------------------------------------------------------------------------------------------------------------
// Generated, one line each (see NOTES for the full table):
//   0x11179680 AHuxleyQuestPlayerReplicationInfo+8, 0x11179720 AHuxleyInventory+8, 0x111797A0 AHuxleyTimedPowerup+8,
//   0x11179860 AHuxleyRagePowerup+8 ... scalar deleting destructors (base dtor + appFree on bit 0)
//   0x11179A50 trivial-return-this, 0x1117A0B0/0x1117A360/0x1117A430/0x1117A5F0/0x1117A810/0x1117A8E0/0x1117A9A0 class
//   destructor bodies, 0x1117AA60 UHuxleyActorChannel InternalConstructor, 0x1117AA80/0x1117AB20 container dtor / Empty,
//   0x1117ABB0..0x1117BF80 TArray<T>::Remove(Index, Count) (element sizes 60,160,20,72,24,84,24,40,20,32,44,32,36)
// ---------------------------------------------------------------------------------------------------------------------

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyWeaponData
// ---------------------------------------------------------------------------------------------------------------------

// 0x11179890 UHuxleyWeaponData::execGetWeaponSocketInfo
// 0x11179940 UHuxleyWeaponData::execGetWeaponAttachmentSocketInfo
// ---------------------------------------------------------------------------------------------------------------------
// AHuxleyKAsset
// ---------------------------------------------------------------------------------------------------------------------

#if RECOMP_PENDING_DECLS
// 0x11179B30 AHuxleyKAsset vtable +368 (slot 92): AActor::Tick (guess from the (FLOAT, ELevelTick) -> UBOOL shape).
// Runs the parent tick (0x10AF3DC0), then stamps LastUpdateTime (+0x1E0) with the world time (0x10AD2FD0 = GWorld->GetTimeSeconds()).
UBOOL AHuxleyKAsset::Tick(FLOAT DeltaTime, ELevelTick TickType)
{
    UBOOL Result = AKAsset::Tick(DeltaTime, TickType);
    LastUpdateTime = GWorld->GetTimeSeconds();
    return Result;
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyLevelCheckCommandlet  (HuxleyGame.cpp, "level check": loads every map and logs its gravity)
// ---------------------------------------------------------------------------------------------------------------------

// 0x1117C200 UHuxleyLevelCheckCommandlet::Main   (vtable +276)
// The exe has the thunk's `this` dropped; the body never touches it.

INT UHuxleyLevelCheckCommandlet::Main(const FString& Params)
{
    // Create the game engine named in the engine ini.
    UClass* EngineClass = UObject::StaticLoadClass(UGameEngine::StaticClass(), NULL, TEXT("engine-ini:Engine.Engine.GameEngine"), NULL, LOAD_None, NULL);
    GEngine = ConstructObject<UEngine>(EngineClass);
    *(DWORD*)((BYTE*)GEngine + 336) &= ~4u; // UEngine flag word at +336 (3240-only member, bit 2 cleared)
    GIsRequestingExit = 1;

    // vtable +12 of the package file cache = GetPackageFileList
    TArray<FString> PackageFiles = GPackageFileCache->GetPackageFileList();
    if (PackageFiles.Num())
    {
        FString MapExt = GConfig->GetStr(TEXT("URL"), TEXT("MapExt"), GEngineIni);
        for (INT FileIndex = 0; FileIndex < PackageFiles.Num(); FileIndex++)
        {
            FString Filename = PackageFiles(FileIndex);
            if (appStricmp(*FFilename(Filename).GetExtension(), *MapExt) == 0)
            {
                debugf(TEXT("Loading %s"), *Filename);
                UPackage* Package = UObject::LoadPackage(NULL, *Filename, 0);   // 0x109AE840
                Package = CastChecked<UPackage>(Package);                  // 0x10AE7CA0 (the engine's CastChecked; link wave 1: was Huxley_ResolveLoadedMapPackage)
                UObject::BeginLoad();                                           // 0x1099BF50
                UObject::GetPackageLinker(Package, NULL, LOAD_None, NULL, NULL); // 0x109AD360 (the engine's GetPackageLinker; link wave 1: was Huxley_LinkMapPackage)
                UObject::EndLoad();                                             // 0x109AC8D0
                UWorld* World = FindObject<UWorld>(Package, TEXT("TheWorld")); // 0x109A3620
                if (World)
                {
                    AWorldInfo* WorldInfo = World->GetWorldInfo(); // 0x10AD0BF0
                    if (WorldInfo)
                    {
                        // +872 is AWorldInfo::WorldGravityZ in the exe layout (guess from the "Gravity %f" log).
                        debugf(TEXT("Gravity %f"), *(FLOAT*)((BYTE*)WorldInfo + 872));
                    }
                }
            }
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// UHuxleyReplaceActorCommandlet  (ucc utreplaceactor)
// ---------------------------------------------------------------------------------------------------------------------

// 0x1117C550 UHuxleyReplaceActorCommandlet::Main   (vtable +276)
// Loads each matching map, replaces every actor of the "remove" class with a freshly spawned actor of the "replace with"
// class (copying non-native, non-transient, non-component properties that differ from the class default), redirects
// references to the old actor, and for every other actor redirects class references; then shrinks and saves the map.
INT UHuxleyReplaceActorCommandlet::Main(const FString& Params)
{
    const TCHAR* Parms = *Params;

    FString PackageWildcard;
    if (!ParseToken(Parms, PackageWildcard, 0))
    {
        appErrorf(TEXT("Syntax: ucc utreplaceactor <file/wildcard> <Package.Class to remove> <Package.Class to replace with>")); // HuxleyGame.cpp:355
    }

    TArray<FString> FilesInPath;
    GFileManager->FindFiles(FilesInPath, *PackageWildcard, 1, 0); // vtable +56
    if (FilesInPath.Num() == 0)
    {
        appErrorf(TEXT("No packages found matching %s!"), *PackageWildcard); // :363
    }

    // Directory part of the wildcard (everything up to and including the last slash).
    INT PrefixLen = Max(PackageWildcard.InStr(TEXT("\\"), TRUE, FALSE) + 1, PackageWildcard.InStr(TEXT("/"), TRUE, FALSE) + 1);
    FString PathPrefix;
    if (PrefixLen >= 0 || (PrefixLen = PackageWildcard.InStr(TEXT("*"), TRUE, FALSE)) >= 0)
    {
        PathPrefix = PackageWildcard.Left(PrefixLen);
    }
    else
    {
        PathPrefix = TEXT("");
    }

    FString ClassName;
    if (!ParseToken(Parms, ClassName, 0))
    {
        appErrorf(TEXT("Syntax: ucc utreplaceactor <file/wildcard> <Package.Class to remove> <Package.Class to replace with>")); // :377
    }
    UClass* ClassToRemove = (UClass*)UObject::StaticLoadObject(UClass::StaticClass(), ANY_PACKAGE, *ClassName, NULL, LOAD_NoWarn | LOAD_Quiet, NULL, TRUE); // flags 8194
    if (ClassToRemove)
    {
        ClassToRemove->AddToRoot();
    }
    else
    {
        appErrorf(TEXT("Invalid class to remove: %s"), *ClassName); // :382
    }

    if (!ParseToken(Parms, ClassName, 0))
    {
        appErrorf(TEXT("Syntax: ucc utreplaceactor <file/wildcard> <Package.Class to remove> <Package.Class to replace with>")); // :390
    }
    UClass* ClassToReplaceWith = (UClass*)UObject::StaticLoadObject(UClass::StaticClass(), ANY_PACKAGE, *ClassName, NULL, LOAD_NoWarn | LOAD_Quiet, NULL, TRUE);
    if (ClassToReplaceWith)
    {
        ClassToReplaceWith->AddToRoot();
    }
    else
    {
        appErrorf(TEXT("Invalid class to replace with: %s"), *ClassName); // :395
    }

    // First class found on both superclass chains (property copy runs over this class's PropertyLink).
    UClass* CommonBaseClass = NULL;
    for (UClass* A = ClassToRemove; A && !CommonBaseClass; A = A->GetSuperClass())
    {
        for (UClass* B = ClassToReplaceWith; B && !CommonBaseClass; B = B->GetSuperClass())
        {
            if (A == B)
            {
                CommonBaseClass = A;
            }
        }
    }

    for (INT FileIndex = 0; FileIndex < FilesInPath.Num(); FileIndex++)
    {
        FString Filename = FilesInPath(FileIndex);
        FString FullFilename = PathPrefix + Filename; // 0x1090B5D0

        if (GFileManager->IsReadOnly(*FullFilename)) // vtable +24
        {
            warnf(TEXT("Skipping %s (read-only)"), *FullFilename);
        }
        else
        {
            warnf(TEXT("Loading %s..."), *Filename);
            UPackage* Package = UObject::LoadPackage(NULL, *Filename, 0); // 0x109AE840
            GWorld = FindObject<UWorld>(Package, TEXT("TheWorld"));
            if (GWorld)
            {
                GWorld->AddToRoot();
                GWorld->Init(); // 0x10ADBA80 (also called by UWorld::CreateNew)
                // vtable slot 22 (+88) of the world info with FALSE; unnamed. 64BIT: slot index, not byte offset.
                {
                    AWorldInfo* WorldInfo = GWorld->GetWorldInfo();
                    // retail slot 22 = UObject::PostEditChange(UProperty*) (0x1099F910 base, AWorldInfo override); same slot in ours -> named
                    WorldInfo->PostEditChange(NULL);
                }

                for (FActorIterator It; It; ++It)
                {
                    AActor* Actor = *It;
                    if (Actor->GetClass() == ClassToRemove)
                    {
                        warnf(TEXT("Replacing actor %s"), *Actor->GetName());

                        AActor* NewActor = GWorld->SpawnActor(ClassToReplaceWith, NAME_None, Actor->Location, Actor->Rotation, NULL, TRUE, FALSE, NULL, NULL, FALSE); // 0x10B7C8E0 (3240 has one more trailing 0 argument)

                        // Copy every property of the common base class that differs from its default.
                        for (UProperty* Property = CommonBaseClass->PropertyLink; Property; Property = Property->PropertyLinkNext)
                        {
                            if (!(Property->PropertyFlags & CPF_Native) && !(Property->PropertyFlags & CPF_Transient) && !(Property->PropertyFlags & CPF_Component))
                            {
                                UObject* DefaultObject = Actor->GetClass()->GetDefaultObject();
                                if (!Property->Identical((BYTE*)Actor + Property->Offset, (BYTE*)DefaultObject + Property->Offset, 0))
                                {
                                    Property->CopyCompleteValue((BYTE*)NewActor + Property->Offset, (BYTE*)Actor + Property->Offset, NULL, NULL, NULL);
                                }
                            }
                        }

                        // Point every reference in the world at the new actor, then remove the old one.
                        TMap<AActor*, AActor*> ReplacementMap;
                        ReplacementMap.Set(Actor, NewActor); // 0x111726A0
                        FArchiveReplaceObjectRef<AActor> ReplaceAr(GWorld, ReplacementMap, FALSE, FALSE, FALSE); // 0x111728B0 starts the pass
                        GWorld->DestroyActor(Actor, FALSE, TRUE); // 0x10B78630
                    }
                    else
                    {
                        // Redirect class references held by other actors.
                        TMap<UClass*, UClass*> ClassMap;
                        ClassMap.Set(ClassToRemove, ClassToReplaceWith); // 0x10A297E0
                        FArchiveReplaceObjectRef<UClass> ReplaceAr(Actor, ClassMap, FALSE, FALSE, FALSE); // 0x11172A10 starts the pass
                        if (ReplaceAr.GetCount() > 0)
                        {
                            warnf(TEXT("Replaced %i class references in actor %s"), ReplaceAr.GetCount(), *Actor->GetName());
                        }
                    }
                }

                GWorld->PerformGarbageCollection(); // PORT3240: retail call 0x1117E171 -> 0x10AF2BE0 is UWorld::PerformGarbageCollection (CollectGarbage + actor list compaction), not ShrinkLevel
                warnf(TEXT("Saving %s..."), *Filename);
                UObject::SavePackage(Package, GWorld, 0, *FullFilename, GWarn, NULL, FALSE, TRUE, 0); // 0x109E4C80; the exe passes one extra 0 after the flags
                GWorld->RemoveFromRoot();
                UWorld::CreateNew(); // 0x10AE0450
            }
            else
            {
                warnf(TEXT("Skipping %s (not a map)"), *Filename);
            }
        }

        warnf(TEXT("Cleaning up..."));
        UObject::CollectGarbage(RF_Native /*0x4000000*/, TRUE); // 0x109DB7C0(0, 0x4000000, 1)
    }
    return 0;
}
