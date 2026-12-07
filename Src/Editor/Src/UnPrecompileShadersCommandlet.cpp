/*=============================================================================
	UnPrecompileShaderCommandlet.cpp: Shader precompiler (both local/reference cache).
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EditorPrivate.h"
#include "EngineMaterialClasses.h"
#include "UnTerrain.h"
#include "GPUSkinVertexFactory.h"
#include "UnConsoleSupportContainer.h"

/*-----------------------------------------------------------------------------
	UPrecompileShadersCommandlet implementation.
-----------------------------------------------------------------------------*/

static FShaderType* FindShaderTypeByKeyword(const TCHAR* Keyword, UBOOL bVertexShader)
{
	for(TLinkedList<FShaderType*>::TIterator ShaderTypeIt(FShaderType::GetTypeList());ShaderTypeIt;ShaderTypeIt.Next())
	{
		if (appStristr(ShaderTypeIt->GetName(), Keyword) && appStristr(ShaderTypeIt->GetName(), bVertexShader ? TEXT("Vertex") : TEXT("Pixel")))
		{
			return *ShaderTypeIt;
		}
	}
	return NULL;
}

// PORT3240: retail 0x113C22D0 is the older single-platform commandlet. It keeps no state in the object (sizeof == UCommandlet),
// so everything the former members held (ForceName, ShaderPlatform, override shader types) lives in the file-local context below,
// and the per-object processing is inlined in Main exactly like the retail code.
struct FPrecompileContext
{
	FString ForceName;
	EShaderPlatform ShaderPlatform;
	FVertexFactoryType* OverrideVFType;
	FShaderType* OverrideShaderVertexType;
	FShaderType* OverrideShaderPixelType;
};

static UBOOL PrecompileShouldForce(const FString& ForceName, const FString& PathName)
{
	// retail: ForceName non-empty and ("*" or the upper-cased path contains the upper-cased force string)
	return ForceName.Len() > 0 && (ForceName == TEXT("*") || PathName.ToUpper().InStr(ForceName.ToUpper()) != -1);
}

static void PrecompileFlushOverrides(const FPrecompileContext& Ctx, FMaterialShaderMap* ShaderMap)
{
	if (!ShaderMap)
	{
		return;
	}
	if (Ctx.OverrideVFType)
	{
		ShaderMap->FlushShadersByVertexFactoryType(Ctx.OverrideVFType);
	}
	if (Ctx.OverrideShaderVertexType)
	{
		ShaderMap->FlushShadersByShaderType(Ctx.OverrideShaderVertexType);
	}
	if (Ctx.OverrideShaderPixelType)
	{
		ShaderMap->FlushShadersByShaderType(Ctx.OverrideShaderPixelType);
	}
}

INT UPrecompileShadersCommandlet::Main(const FString& Params)
{
#if !SHIPPING_PC_GAME
	// in a shipping game, don't bother checking for another instance, won't find it

	if( ( !GIsFirstInstance ) && ( ParseParam(appCmdLine(),TEXT("ALLOW_PARALLEL_PRECOMPILESHADERS")) == FALSE ) )
	{
		SET_WARN_COLOR_AND_BACKGROUND(COLOR_RED, COLOR_WHITE);
		warnf(TEXT(""));
		warnf(TEXT("ANOTHER INSTANCE IS RUNNING, THIS WILL NOT BE ABLE TO SAVE SHADER CACHE... QUITTING!"));
		CLEAR_WARN_COLOR();
		return 1;
	}
#endif

	// get some parameter
	FString Platform;
	if (!Parse(*Params, TEXT("PLATFORM="), Platform))
	{
		SET_WARN_COLOR(COLOR_YELLOW);
		warnf(TEXT("Usage: PrecompileShaders platform=<platform> [package=<package> [-script] [-depends]]\n   Platform is ps3 or xbox360 (or xenon)\n   Specifying no package will look in all packages\n   -script will force it to look in all script as well as the packages loaded by <package>\n   -depends will also look in dependencies of the package"));
		CLEAR_WARN_COLOR();
		return 1;
	}

	UBOOL bProcessDependencies = FALSE;

	// are we making the ref shader cache?
	const UBOOL bSaveReferenceShaderCache = ParseParam(*Params, TEXT("refcache"));

	// Whether we should skip maps or not.
	const UBOOL bShouldSkipMaps = ParseParam(*Params, TEXT("skipmaps"));

	// Determine the platform DLL and shader platform specified by the command-line platform ID.
	FPrecompileContext Ctx;
	Ctx.OverrideVFType = NULL;
	Ctx.OverrideShaderVertexType = NULL;
	Ctx.OverrideShaderPixelType = NULL;
	FString ConsolePlatform;
	if (Platform == TEXT("PS3"))
	{
		ConsolePlatform = TEXT("PS3");
		Ctx.ShaderPlatform = SP_PS3;
	}
	else if (Platform == TEXT("xenon") || Platform == TEXT("xbox360"))
	{
		ConsolePlatform = TEXT("Xenon");
		Ctx.ShaderPlatform = SP_XBOXD3D;
	}
	else if (Platform == TEXT("pc") || Platform == TEXT("win32") || Platform == TEXT("pc_sm3"))
	{
		ConsolePlatform = TEXT("PC");
		Ctx.ShaderPlatform = SP_PCD3D_SM3;
	}
	else if (Platform == TEXT("pc_sm2"))
	{
		ConsolePlatform = TEXT("PC");
		Ctx.ShaderPlatform = SP_PCD3D_SM2;
	}
	else
	{
		SET_WARN_COLOR(COLOR_RED);
		// PORT3240: retail 0x113C26A3
		warnf(NAME_Error, TEXT("Unknown platform. Run with no parameters for list of known platforms."));
		CLEAR_WARN_COLOR();
		return 1;
	}
	const EShaderPlatform ShaderPlatform = Ctx.ShaderPlatform;

	// Find the target platform PC-side support implementation.
	FConsoleSupport* ConsoleSupport = GConsoleSupportContainer->GetConsoleSupport(*ConsolePlatform);
	if(!ConsoleSupport)
	{
		SET_WARN_COLOR(COLOR_RED);
		// PORT3240: retail 0x113C27D4 aborts the commandlet (return 1) when the platform's support DLL cannot be loaded
		warnf(NAME_Error, TEXT("Can't load the platform DLL for %s - aborting!"), *ConsolePlatform);
		CLEAR_WARN_COLOR();
		return 1;
	}

	// Create the shader precompiler for the target platform (the PC platforms have none).
	check(!GConsoleShaderPrecompilers[ShaderPlatform]);
	if(ShaderPlatform != SP_PCD3D_SM3 && ShaderPlatform != SP_PCD3D_SM2)
	{
		GConsoleShaderPrecompilers[ShaderPlatform] = ConsoleSupport->GetGlobalShaderPrecompiler();
	}

	// figure out what packages to iterate over
	TArray<FString> PackageList;
	FString SinglePackage;
	if (Parse(*Params, TEXT("PACKAGE="), SinglePackage))
	{
		FString PackagePath;
		if (!GPackageFileCache->FindPackageFile(*SinglePackage, NULL, PackagePath))
		{
			SET_WARN_COLOR(COLOR_RED);
			warnf(NAME_Error, TEXT("Failed to find file %s"), *SinglePackage);
			CLEAR_WARN_COLOR();
			return 1;
		}
		PackageList.AddItem(PackagePath);

		// retail parses -script but never uses the result
		ParseParam(*Params, TEXT("script"));
		bProcessDependencies = ParseParam(*Params, TEXT("depends"));
	}
	else
	{
		PackageList = GPackageFileCache->GetPackageFileList();
	}

	FString ForceName;
	Parse(*Params, TEXT("FORCE="), ForceName);
	Ctx.ForceName = ForceName;

	// force compile of the global shaders if desired
	if (ForceName == TEXT("GLOBAL"))
	{
		extern TShaderMap<FGlobalShaderType>* GGlobalShaderMap[SP_NumPlatforms];
		delete GGlobalShaderMap[ShaderPlatform];
		GGlobalShaderMap[ShaderPlatform] = NULL;
	}

	if (ForceName == TEXT("GPUSKIN"))
	{
		Ctx.OverrideVFType = &FGPUSkinVertexFactory::StaticType;
	}
	else if (ForceName == TEXT("LOCAL"))
	{
		Ctx.OverrideVFType = &FLocalVertexFactory::StaticType;
	}
	else if (ForceName == TEXT("DEPTH"))
	{
		Ctx.OverrideShaderVertexType = FindShaderTypeByKeyword(TEXT("DepthOnly"), TRUE);
		Ctx.OverrideShaderPixelType = FindShaderTypeByKeyword(TEXT("DepthOnly"), FALSE);
	}
	else if (ForceName == TEXT("SHADOWDEPTH"))
	{
		Ctx.OverrideShaderVertexType = FindShaderTypeByKeyword(TEXT("ShadowDepth"), TRUE);
		Ctx.OverrideShaderPixelType = FindShaderTypeByKeyword(TEXT("ShadowDepth"), FALSE);
	}

	// make sure we have all global shaders for the platform
	VerifyGlobalShaders(ShaderPlatform);

	const EMaterialShaderPlatform MaterialPlatform = GetMaterialPlatform(ShaderPlatform);

	for (INT PackageIndex = 0; PackageIndex < PackageList.Num(); PackageIndex++)
	{
		// Skip maps with default map extension if -skipmaps command line option is used.
		if( bShouldSkipMaps && FFilename(PackageList(PackageIndex)).GetExtension() == FURL::DefaultMapExt )
		{
			SET_WARN_COLOR(COLOR_DARK_GREEN);
			warnf(TEXT("Skipping map %s..."), *PackageList(PackageIndex));
			CLEAR_WARN_COLOR();
			continue;
		}

		if (PackageList(PackageIndex).InStr(TEXT("ShaderCache")) != -1)
		{
			SET_WARN_COLOR(COLOR_DARK_GREEN);
			warnf(TEXT("Skipping shader cache %s..."), *PackageList(PackageIndex));
			CLEAR_WARN_COLOR();
			continue;
		}

		SET_WARN_COLOR(COLOR_GREEN);
		warnf(TEXT(""));
		warnf(TEXT("Loading %s...(%i / %i)"), *PackageList(PackageIndex), PackageIndex + 1, PackageList.Num());
		CLEAR_WARN_COLOR();

		// retail always loads the whole package (no linker-only fast path)
		UPackage* Package = Cast<UPackage>(UObject::LoadPackage( NULL, *PackageList(PackageIndex), LOAD_None ));

		// count the targets of this package for the summary line
		INT TargetCount = 0;
		for (TObjectIterator<UMaterial> It; It; ++It)
		{
			if (!Package || It->IsIn(Package))
			{
				TargetCount++;
			}
		}
		for (TObjectIterator<UMaterialInstance> It; It; ++It)
		{
			if ((!Package || It->IsIn(Package)) && It->bHasStaticPermutationResource)
			{
				TargetCount++;
			}
		}
		for (TObjectIterator<ATerrain> It; It; ++It)
		{
			ATerrain* Terrain = *It;
			if (Terrain && Terrain->IsIn(Package))
			{
				FTerrainCachedMaterials CachedMaterials = Terrain->GetCachedTerrainMaterials();
				for (INT CachedMatIndex = 0; CachedMatIndex < CachedMaterials.Num(); CachedMatIndex++)
				{
					if (CachedMaterials(CachedMatIndex))
					{
						TargetCount++;
					}
				}
			}
		}

		SET_WARN_COLOR(COLOR_CYAN);
		warnf(TEXT("    [Package - %s] Size: %5.2f KByte, LoadTime: %5.4f sec, Target Count: %i"),
			*Package->GetName(), Package->GetFileSize() / 1024.0f, Package->GetLoadTime(), TargetCount);
		CLEAR_WARN_COLOR();

		// go over all the materials
		for (TObjectIterator<UMaterial> It; It; ++It)
		{
			UMaterial* Material = *It;
			// if we are loading a single package, and we want to process its dependencies, then don't restrict by package
			if (!bProcessDependencies && !Material->IsIn(Package))
			{
				continue;
			}

			SET_WARN_COLOR(COLOR_WHITE);
			warnf(TEXT("    Processing %s..."), *Material->GetPathName());
			CLEAR_WARN_COLOR();

			UBOOL bForceCompile = FALSE;
			if (PrecompileShouldForce(ForceName, Material->GetPathName()))
			{
				SET_WARN_COLOR(COLOR_DARK_YELLOW);
				warnf(TEXT("Flushing shaders for %s"), *Material->GetPathName());
				CLEAR_WARN_COLOR();
				bForceCompile = TRUE;
			}

			FMaterialResource* MaterialResource = Material->GetMaterialResource(MaterialPlatform);
			if (MaterialResource)
			{
				if (Ctx.OverrideVFType || Ctx.OverrideShaderVertexType || Ctx.OverrideShaderPixelType)
				{
					PrecompileFlushOverrides(Ctx, FMaterialShaderMap::FindId(MaterialResource->GetId(), ShaderPlatform));
				}

				FStaticParameterSet EmptySet(MaterialResource->GetId());
				TRefCountPtr<FMaterialShaderMap> MapRef;
				// PORT3240: retail 0x113C39F8 - the last argument is TRUE only for SM2 on non-fallback materials
				const UBOOL bCompileFallback = ShaderPlatform == SP_PCD3D_SM2 && !Material->bIsFallbackMaterial;
				if (!MaterialResource->Compile(&EmptySet, ShaderPlatform, MapRef, bForceCompile, bCompileFallback))
				{
					warnf(NAME_Warning, TEXT("Material failed to be compiled:"));
					const TArray<FString>& CompileErrors = MaterialResource->GetCompileErrors();
					for(INT ErrorIndex = 0; ErrorIndex < CompileErrors.Num(); ErrorIndex++)
					{
						warnf(NAME_Warning, TEXT("%s"), *CompileErrors(ErrorIndex));
					}
				}
			}
			else
			{
				SET_WARN_COLOR(COLOR_YELLOW);
				warnf(NAME_Warning, TEXT("%s has a NULL MaterialResource"), *Material->GetFullName());
				CLEAR_WARN_COLOR();
			}
		}

		// go over all the material instances with static parameters
		for (TObjectIterator<UMaterialInstance> It; It; ++It)
		{
			UMaterialInstance* MaterialInstance = *It;
			if (!bProcessDependencies && !MaterialInstance->IsIn(Package))
			{
				continue;
			}
			if (!MaterialInstance->bHasStaticPermutationResource)
			{
				continue;
			}

			SET_WARN_COLOR(COLOR_WHITE);
			warnf(TEXT("Processing %s..."), *MaterialInstance->GetPathName());
			CLEAR_WARN_COLOR();

			UBOOL bForceCompile = FALSE;
			if (PrecompileShouldForce(ForceName, MaterialInstance->GetPathName()))
			{
				SET_WARN_COLOR(COLOR_DARK_YELLOW);
				warnf(TEXT("Flushing shaders for %s"), *MaterialInstance->GetPathName());
				CLEAR_WARN_COLOR();
				bForceCompile = TRUE;
			}

			if (Ctx.OverrideVFType || Ctx.OverrideShaderVertexType || Ctx.OverrideShaderPixelType)
			{
				PrecompileFlushOverrides(Ctx, FMaterialShaderMap::FindId(*MaterialInstance->StaticParameters[MaterialPlatform], ShaderPlatform));
			}

			// compile the material instance's shaders for the platform
			MaterialInstance->CacheResourceShaders(ShaderPlatform, bForceCompile, FALSE);

			FMaterialResource* MaterialResource = MaterialInstance->GetMaterialResource(MaterialPlatform);
			check(MaterialResource);
			TRefCountPtr<FMaterialShaderMap> MaterialShaderMapRef = MaterialResource->GetShaderMap();
			if (!MaterialShaderMapRef)
			{
				warnf(NAME_Warning, TEXT("Failed to compile Material Instance:"));
				const TArray<FString>& CompileErrors = MaterialResource->GetCompileErrors();
				for(INT ErrorIndex = 0; ErrorIndex < CompileErrors.Num(); ErrorIndex++)
				{
					warnf(NAME_Warning, TEXT("%s"), *CompileErrors(ErrorIndex));
				}
			}
		}

		// go over all the terrain actors
		for (TObjectIterator<ATerrain> It; It; ++It)
		{
			ATerrain* Terrain = *It;
			if (!Terrain || !Terrain->IsIn(Package))
			{
				continue;
			}
			FTerrainCachedMaterials CachedMaterials = Terrain->GetCachedTerrainMaterials(); // PORT3240
			for (INT CachedMatIndex = 0; CachedMatIndex < CachedMaterials.Num(); CachedMatIndex++)
			{
				FTerrainMaterialResource* TMatRes = CachedMaterials(CachedMatIndex);
				if (TMatRes)
				{
					SET_WARN_COLOR(COLOR_WHITE);
					warnf(TEXT("Processing %s[%d]..."), *Terrain->GetPathName(), CachedMatIndex);
					CLEAR_WARN_COLOR();

					FStaticParameterSet EmptySet(TMatRes->GetId());
					TRefCountPtr<FMaterialShaderMap> MaterialShaderMapRef;
					if (!TMatRes->Compile(&EmptySet, ShaderPlatform, MaterialShaderMapRef, FALSE))
					{
						warnf(NAME_Warning, TEXT("Terrain material failed to be compiled:"));
						const TArray<FString>& CompileErrors = TMatRes->GetCompileErrors();
						for(INT ErrorIndex = 0; ErrorIndex < CompileErrors.Num(); ErrorIndex++)
						{
							warnf(NAME_Warning, TEXT("%s"), *CompileErrors(ErrorIndex));
						}
					}
				}
			}
		}

		// save out the local shader caches
		SaveLocalShaderCaches();

		// close the package
		UObject::CollectGarbage(RF_Native);
	}

	// Reset the shader precompiler reference to NULL (retail asserts it still is the platform's global precompiler)
	if (GConsoleShaderPrecompilers[ShaderPlatform])
	{
		check(GConsoleShaderPrecompilers[ShaderPlatform] == ConsoleSupport->GetGlobalShaderPrecompiler());
		GConsoleShaderPrecompilers[ShaderPlatform] = NULL;
	}

	// save out the local shader caches
	SaveLocalShaderCaches();

	// if we're saving the ref shader cache, save it now
	if (bSaveReferenceShaderCache)
	{
		// mark it as dirty so it will save
		GetLocalShaderCache(ShaderPlatform)->MarkDirty();

		// save it as the reference package
		SaveLocalShaderCache(ShaderPlatform,*GetReferenceShaderCacheFilename(ShaderPlatform));
	}

	return 0;
}
IMPLEMENT_CLASS(UPrecompileShadersCommandlet)
static_assert(sizeof(UPrecompileShadersCommandlet) == 132, "PORT3240: retail UPrecompileShadersCommandlet is 132 bytes (0x113C22C0)");
