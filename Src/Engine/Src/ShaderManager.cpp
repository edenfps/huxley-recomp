/*=============================================================================
	ShaderManager.cpp: Shader manager implementation
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "StaticBoundShaderState.h"

IMPLEMENT_CLASS(UShaderCache);
static_assert( sizeof(FShader) == 88, "PORT3240: retail FShader is 0x58 bytes (NumResourceInitRefs at +0x54: exe 0x10A9CDE0)" );
static_assert( sizeof(TShaderMap<FGlobalShaderType>) == 24, "PORT3240: retail TShaderMap is 24 bytes (counter at +0, exe 0x10AA1C80)" );
static_assert( sizeof(UShaderCache) == 184, "PORT3240: retail UShaderCache is 184 bytes (GetPrivateStaticClass 0x10AACDE9)" );

// local and reference shader cache type IDs.

enum EShaderCacheType
{
	SC_Local				= 0,
	SC_Reference			= 1,

	SC_NumShaderCacheTypes	= 2,
};

EShaderPlatform GRHIShaderPlatform = SP_PCD3D_SM3;

/** PORT3240: retail 0x123D9514, set by -InitShadersOnDemand (D3D9InitShaderModel 0x110D11D0): shader resources are then only initialized when first used (GetPixelShader/GetVertexShader) instead of when a shader map is initialized (0x10AA1C80, 0x10F9A0F0). */
UBOOL GInitShadersOnDemand = FALSE;
EMaterialShaderPlatform GCurrentMaterialPlatform = MSP_SM3;

/** Global shader caches. Not handled by GC and code associating objects is responsible for adding them to the root set. */
UShaderCache* GShaderCaches[SC_NumShaderCacheTypes][SP_NumPlatforms];

UBOOL GSerializingLocalShaderCache = FALSE;

/** Controls discarding of shaders whose source .usf file has changed since the shader was compiled. */
UBOOL GAutoReloadChangedShaders = FALSE;

/** The global shader map. */
TShaderMap<FGlobalShaderType>* GGlobalShaderMap[SP_NumPlatforms];

/** The shader file cache, used to minimize shader file reads */
TMap<FFilename, FString> GShaderFileCache;

/** The shader file CRC cache, used to minimize loading and CRC'ing shader files */
TMap<FString, DWORD> GShaderCRCCache;

IMPLEMENT_SHADER_TYPE(,FNULLPixelShader,TEXT("NULLPixelShader"),TEXT("Main"),SF_Pixel,0,0);
IMPLEMENT_SHADER_TYPE(,FOneColorVertexShader,TEXT("OneColorShader"),TEXT("MainVertexShader"),SF_Vertex,0,0);
IMPLEMENT_SHADER_TYPE(,FOneColorPixelShader,TEXT("OneColorShader"),TEXT("MainPixelShader"),SF_Pixel,0,0);

UBOOL FShaderParameterMap::FindParameterAllocation(const TCHAR* ParameterName,WORD& OutBufferIndex,WORD& OutBaseIndex,WORD& OutSize,WORD& OutSamplerIndex) const
{
	const FParameterAllocation* Allocation = ParameterMap.Find(ParameterName);
	if(Allocation)
	{
		OutBufferIndex = Allocation->BufferIndex;
		OutBaseIndex = Allocation->BaseIndex;
		OutSize = Allocation->Size;
		OutSamplerIndex = Allocation->SamplerIndex;
		return TRUE;
	}
	else
	{
		return FALSE;
	}
}

void FShaderParameterMap::AddParameterAllocation(const TCHAR* ParameterName,WORD BufferIndex,WORD BaseIndex,WORD Size,WORD SamplerIndex)
{
	FParameterAllocation Allocation;
	Allocation.BufferIndex = BufferIndex;
	Allocation.BaseIndex = BaseIndex;
	Allocation.Size = Size;
	Allocation.SamplerIndex = SamplerIndex;
	// PORT3240: callers without a retail value (D3D10/console tools) hash their own base/size
	Allocation.RetailValue.RegisterIndex = BaseIndex;
	Allocation.RetailValue.RegisterCount = Size;
	ParameterMap.Set(ParameterName,Allocation);
}

/** PORT3240: retail 0x10AA9220 (value = {RegisterIndex, RegisterCount}, see ShaderCompiler.h) */
void FShaderParameterMap::AddParameterAllocation(const TCHAR* ParameterName,WORD BufferIndex,WORD BaseIndex,WORD Size,WORD SamplerIndex,WORD RetailRegisterIndex,WORD RetailRegisterCount)
{
	FParameterAllocation Allocation;
	Allocation.BufferIndex = BufferIndex;
	Allocation.BaseIndex = BaseIndex;
	Allocation.Size = Size;
	Allocation.SamplerIndex = SamplerIndex;
	Allocation.RetailValue.RegisterIndex = RetailRegisterIndex;
	Allocation.RetailValue.RegisterCount = RetailRegisterCount;
	ParameterMap.Set(ParameterName,Allocation);
}

void FShaderParameter::Bind(const FShaderParameterMap& ParameterMap,const TCHAR* ParameterName,UBOOL bIsOptional)
{
	WORD UnusedSamplerIndex = 0;
	if(!ParameterMap.FindParameterAllocation(ParameterName,BufferIndex,BaseIndex,NumBytes,UnusedSamplerIndex) && !bIsOptional)
	{
		appErrorf(TEXT("Failure to bind non-optional shader parameter %s"),ParameterName);
	}
}

FArchive& operator<<(FArchive& Ar,FShaderParameter& P)
{
	// PORT3240: 3240 (D3D9 only) has no constant buffer index: two WORDs (exe FOneColorPixelShader::Serialize 0x10AAA8B0).
	// The 3240 cache stores both in shader REGISTER units (e.g. GammaCorrection InverseGamma = {4,1}); this tree's in-memory
	// FShaderParameter (and the D3D9 RHI) use BYTES (register * 16), so convert on load/save. Without the conversion every
	// parameter not at register 0 was set to the wrong register (the final gamma copy pow(x, 0) rendered solid white).
	WORD Base = P.BaseIndex / 16;
	WORD Num = P.NumBytes / 16;
	Ar << Base << Num;
	if(Ar.IsLoading())
	{
		P.BufferIndex = 0;
		P.BaseIndex = Base * 16;
		P.NumBytes = Num * 16;
	}
	return Ar;
}

void FShaderResourceParameter::Bind(const FShaderParameterMap& ParameterMap,const TCHAR* ParameterName,UBOOL bIsOptional)
{
	WORD UnusedBufferIndex = 0;
	if(!ParameterMap.FindParameterAllocation(ParameterName,UnusedBufferIndex,BaseIndex,NumResources,SamplerIndex) && !bIsOptional)
	{
		appErrorf(TEXT("Failure to bind non-optional shader parameter %s"),ParameterName);	// PORT3240: retail 0x10AA39A0 text (identical code for resource parameters)
	}
}

FArchive& operator<<(FArchive& Ar,FShaderResourceParameter& P)
{
	// PORT3240: 3240 serializes only BaseIndex and NumResources (retail cache, FScreenPixelShader = 4 bytes); D3D9 samplers sit at the
	// texture stage index.
	Ar << P.BaseIndex << P.NumResources;
	if(Ar.IsLoading())
	{
		P.SamplerIndex = P.BaseIndex;
	}
	return Ar;
}

TLinkedList<FShaderType*>*& FShaderType::GetTypeList()
{
	static TLinkedList<FShaderType*>* TypeList = NULL;
	return TypeList;
}

/**
* @return The global shader name to type map
*/
TMap<FName, FShaderType*>& FShaderType::GetNameToTypeMap()
{
	static TMap<FName, FShaderType*> NameToTypeMap;
	return NameToTypeMap;
}

/**
* Gets a list of FShaderTypes whose source file no longer matches what that type was compiled with
*/
void FShaderType::GetOutdatedTypes(TArray<FShaderType*>& OutdatedShaderTypes)
{
	for(TLinkedList<FShaderType*>::TIterator It(GetTypeList()); It; It.Next())
	{
		//find the CRC that the shader type was compiled with
		const DWORD* ShaderTypeCRC = UShaderCache::GetShaderTypeCRC(*It, GRHIShaderPlatform);
		//calculate the current CRC
		DWORD CurrentCRC = It->GetSourceCRC();

		//if they are not equal, the current type is outdated
		if (ShaderTypeCRC != NULL && CurrentCRC != *ShaderTypeCRC)
		{
			warnf(TEXT("ShaderType %s is outdated"), It->GetName());
			OutdatedShaderTypes.Push(*It);
			//remove the type's crc from the cache, since we know it is outdated now
			//this is necessary since the shader may not be compiled before the next CRC check and it will just be reported as outdated again
			UShaderCache::RemoveShaderTypeCRC(*It, GRHIShaderPlatform);
		}
	}
}

FArchive& operator<<(FArchive& Ar,FShaderType*& Ref)
{
	if(Ar.IsSaving())
	{
		FName FactoryName = Ref ? FName(Ref->Name) : NAME_None;
		Ar << FactoryName;
	}
	else if(Ar.IsLoading())
	{
		FName FactoryName = NAME_None;
		Ar << FactoryName;
		
		Ref = NULL;

		if(FactoryName != NAME_None)
		{
			// look for the shader type in the global name to type map
			FShaderType** ShaderType = FShaderType::GetNameToTypeMap().Find(FactoryName);
			if (ShaderType)
			{
				// if we found it, use it
				Ref = *ShaderType;
			}
		}
	}
	return Ar;
}

void FShaderType::RegisterShader(FShader* Shader)
{
	ShaderIdMap.Set(Shader->GetId(),Shader);
	Shader->CodeMapRef = ShaderCodeMap.Add(Shader);
}

void FShaderType::DeregisterShader(FShader* Shader)
{
	ShaderIdMap.Remove(Shader->GetId());
	ShaderCodeMap.Remove(Shader->CodeMapRef);
}

FShader* FShaderType::FindShaderByOutput(const FShaderCompilerOutput& Output) const
{
	FShader*const* CodeMapRef = ShaderCodeMap.Find(FShaderKey(Output.Code, Output.ParameterMap));
	return CodeMapRef ? *CodeMapRef : NULL;
}

FShader* FShaderType::FindShaderById(const FGuid& Id) const
{
	return ShaderIdMap.FindRef(Id);
}

FShader* FShaderType::ConstructForDeserialization() const
{
	return (*ConstructSerializedRef)();
}

/**
* Calculates a CRC based on this shader type's source code and includes
*/
DWORD FShaderType::GetSourceCRC()
{
	return GetShaderFileCRC(GetShaderFilename());
}

UBOOL FShaderType::CompileShader(EShaderPlatform Platform,const FShaderCompilerEnvironment& InEnvironment,FShaderCompilerOutput& Output,UBOOL bSilent)
{
	// Allow the shader type to modify its compile environment.
	FShaderCompilerEnvironment Environment = InEnvironment;
	(*ModifyCompilationEnvironmentRef)(Environment);

	// Construct shader target for the shader type's frequency and the specified platform.
	FShaderTarget Target;
	Target.Platform = Platform;
	Target.Frequency = Frequency;

	// Compile the shader environment passed in with the shader type's source code.
	return ::CompileShader(
		SourceFilename,
		FunctionName,
		Target,
		Environment,
		Output,
		bSilent
		);
}

FShader* FGlobalShaderType::CompileShader(EShaderPlatform Platform,TArray<FString>& OutErrors)
{
	// Construct the shader environment.
	FShaderCompilerEnvironment Environment;

	// Compile the shader code.
	FShaderCompilerOutput Output;

	//calculate the CRC for this global shader type and store it in the shader cache.
	//this will be used to determine when global shader files have changed.
	DWORD CurrentCRC = GetSourceCRC();
	UShaderCache::SetShaderTypeCRC(this, CurrentCRC, Platform);

	STAT(DOUBLE GlobalShaderCompilingTime = 0);
	{
		SCOPE_SECONDS_COUNTER(GlobalShaderCompilingTime);
		if(!FShaderType::CompileShader(Platform,Environment,Output))
		{
			OutErrors = Output.Errors;
			return NULL;
		}
	}
	INC_FLOAT_STAT_BY(STAT_ShaderCompiling_GlobalShaders,(FLOAT)GlobalShaderCompilingTime);
	
	// Check for shaders with identical compiled code.
	FShader* Shader = FindShaderByOutput(Output);
	if(!Shader)
	{
		// Create the shader.
		Shader = (*ConstructCompiledRef)(CompiledShaderInitializerType(this,Output));
	}
	return Shader;
}

/**
* Calculates a CRC based on this shader type's source code and includes
*/
DWORD FGlobalShaderType::GetSourceCRC()
{
	return FShaderType::GetSourceCRC();
}

// PORT3240: retail FShader ctor 0x10AA9390 / dtor 0x10AA3A10 keep no global shader list (stock debug list removed; it had no reader).
FShader::FShader()
	: Type( NULL )
	, NumRefs( 0 )
	, NumResourceInitRefs( 0 )
{
}

FShader::FShader(const FGlobalShaderType::CompiledShaderInitializerType& Initializer):
	Key(Initializer.Code, Initializer.ParameterMap),
	Target(Initializer.Target),
	Type(Initializer.Type),
	NumRefs(0),
	NumInstructions(Initializer.NumInstructions),
	NumResourceInitRefs(0)
{
	INC_DWORD_STAT_BY((Target.Frequency == SF_Vertex) ? STAT_VertexShaderMemory : STAT_PixelShaderMemory, Key.Code.Num());

	// Create unique GUID for shader
	Id = appCreateGuid();
	Type->RegisterShader(this);
}

FShader::~FShader()
{
	DEC_DWORD_STAT_BY((Target.Frequency == SF_Vertex) ? STAT_VertexShaderMemory : STAT_PixelShaderMemory, Key.Code.Num());
}

/**
* @return the shader's vertex shader
*/
const FVertexShaderRHIRef& FShader::GetVertexShader() 
{ 
	// If the shader resource hasn't been initialized yet, initialize it.
	if(!CONSOLE && !IsInitialized())
	{
		// PORT3240 (retail 0x10AA12E0): with Load Tracking on, the dynamic initialization is timed and logged (the exe then runs InitResource once more).
		extern UBOOL GPort3240TrackLoad;
		if( GPort3240TrackLoad )
		{
			const DOUBLE StartTime = appSeconds();
			InitResource();
			const DOUBLE EndTime = appSeconds();
			if( !FName::SafeSuppressed(NAME_PerfWarning) )
			{
				GLog->Logf( NAME_PerfWarning, TEXT("Dynamic Shader Init %s : %.2f msec"), Type ? Type->GetName() : TEXT("Unknown"), (EndTime - StartTime) * 1000.0 );
			}
		}
		InitResource();
	}

	return VertexShader;
}

/**
* @return the shader's pixel shader
*/
const FPixelShaderRHIRef& FShader::GetPixelShader() 
{ 
	// If the shader resource hasn't been initialized yet, initialize it.
	if(!CONSOLE && !IsInitialized())
	{
		// PORT3240 (retail 0x10AA1380): with Load Tracking on, the dynamic initialization is timed and logged (the exe then runs InitResource once more).
		extern UBOOL GPort3240TrackLoad;
		if( GPort3240TrackLoad )
		{
			const DOUBLE StartTime = appSeconds();
			InitResource();
			const DOUBLE EndTime = appSeconds();
			if( !FName::SafeSuppressed(NAME_PerfWarning) )
			{
				GLog->Logf( NAME_PerfWarning, TEXT("Dynamic Shader Init %s : %.2f msec"), Type ? Type->GetName() : TEXT("Unknown"), (EndTime - StartTime) * 1000.0 );
			}
		}
		InitResource();
	}

	return PixelShader; 
}

BOOL FShader::HasValidRHIShaders() const
{
	return PixelShader != NULL || VertexShader != NULL;
}

UBOOL FShader::Serialize(FArchive& Ar)
{
	BYTE TargetPlatform = Target.Platform;
	BYTE TargetFrequency = Target.Frequency;
	Ar << TargetPlatform << TargetFrequency;
	Target.Platform = TargetPlatform;
	Target.Frequency = TargetFrequency;

	if (Ar.Ver() < VER_PARAMETER_MAP_COMPARISON)
	{
		Ar << Key.Code;
		Key.ParameterMapCRC = 0;
	}
	else
	{
		Ar << Key.Code;
		Ar << Key.ParameterMapCRC;
	}

	// PORT3240: retail 0x10AA94A0 keeps no code CRC (it is computed from the code where needed, e.g. the shader type's code map hash).

	Ar << Id << Type;
	if(Ar.IsLoading())
	{
		Type->RegisterShader(this);
	}

	if(Ar.Ver() >= VER_SHADER_NUMINSTRUCTIONS)
	{
		Ar << NumInstructions;
	}

	INC_DWORD_STAT_BY((Target.Frequency == SF_Vertex) ? STAT_VertexShaderMemory : STAT_PixelShaderMemory, Key.Code.Num());

	// PORT3240: the exe's FShader::Serialize (0x10AA94A0) always returns FALSE (bShaderHasOutdatedParameters); only the derived shaders can raise it,
	// by OR-ing in FVertexFactoryParameterRef::Serialize (exe 0x10F9E9B0, e.g. 0x11016320).
	return FALSE;
}

void FShader::InitRHI()
{
	// we can't have this called on the wrong platform's shaders
	if (Target.Platform != GRHIShaderPlatform)
	{
		// PORT3240: retail 0x10AA3B32 - compiled in for PC too, only raised in game (not in the editor/commandlets)
		if( GIsGame )
		{
			appErrorf( TEXT("FShader::Init got platform %i but expected %i"), (INT) Target.Platform, (INT) GRHIShaderPlatform );
		}
		return;
	}

	// Make sure code is not empty
	check(Key.Code.Num());

	if(Target.Frequency == SF_Vertex)
	{	
		VertexShader = RHICreateVertexShader(Key.Code,GetType(),Id);
	}
	else if(Target.Frequency == SF_Pixel)
	{
		PixelShader = RHICreatePixelShader(Key.Code,GetType(),Id);
	}

	// PORT3240: retail 0x10AA3CAC
	INC_DWORD_STAT_BY(STAT_ShaderCompiling_NumShadersWithResourcesInitialized,1);

#if CONSOLE
	// Memory has been duplicated at this point.
	DEC_DWORD_STAT_BY((Target.Frequency == SF_Vertex) ? STAT_VertexShaderMemory : STAT_PixelShaderMemory, Key.Code.Num());
	Key.Code.Empty();
#endif
}

void FShader::ReleaseRHI()
{
	// PORT3240: retail 0x10AA3CD5
	DEC_DWORD_STAT_BY(STAT_ShaderCompiling_NumShadersWithResourcesInitialized,1);
	VertexShader.SafeRelease();
	PixelShader.SafeRelease();
}

/** PORT3240: retail 0x10A9CDE0 */
void FShader::AddResourceInitRef(UBOOL bBeginInit)
{
	++NumResourceInitRefs;
	if( bBeginInit && NumResourceInitRefs == 1 && !GInitShadersOnDemand )
	{
		BeginInitResource(this);
	}
}

/** PORT3240: retail 0x10A9CE10 */
void FShader::ReleaseResourceInitRef()
{
	check(!GIsEditor);
	--NumResourceInitRefs;
	check(NumResourceInitRefs >= 0);
	if( NumResourceInitRefs == 0 )
	{
		BeginReleaseResource(this);
	}
}

void FShader::AddRef()
{
	++NumRefs;
}

void FShader::Release()
{
	if(--NumRefs == 0)
	{
		// Deregister the shader now to eliminate references to it by the type's ShaderIdMap and ShaderCodeMap.
		Type->DeregisterShader(this);

		// Send a release message to the rendering thread when the shader loses its last reference.
		BeginReleaseResource(this);

		BeginCleanup(this);
	}
}

void FShader::FinishCleanup()
{
	delete this;
}

FArchive& operator<<(FArchive& Ar,FShader*& Ref)
{
	if(Ar.IsSaving())
	{
		if(Ref)
		{
			// Serialize the shader's ID and type.
			FGuid ShaderId = Ref->GetId();
			FShaderType* ShaderType = Ref->GetType();
			Ar << ShaderId << ShaderType;
		}
		else
		{
			FGuid ShaderId(0,0,0,0);
			FShaderType* ShaderType = NULL;
			Ar << ShaderId << ShaderType;
		}
	}
	else if(Ar.IsLoading())
	{
		// Deserialize the shader's ID and type.
		FGuid ShaderId;
		FShaderType* ShaderType = NULL;
		Ar << ShaderId << ShaderType;

		Ref = NULL;

		if(ShaderType)
		{
			// Find the shader using the ID and type.
			Ref = ShaderType->FindShaderById(ShaderId);
		}
	}

	return Ar;
}

/*-----------------------------------------------------------------------------
	PORT3240: licensee >= 20 shader cache (exe UShaderCache::Serialize 0x10AAEA70, loader 0x10AAE350)
-----------------------------------------------------------------------------*/

/** Location of one material's block (shader list + FMaterialShaderMap) inside the cache package. */
struct FShaderCacheMaterialBlock
{
	INT Offset;
	INT Size;
};

/** Keeps the cache archive for the lazy material loading and the table material -> block. */
class FShaderCacheLazyData
{
public:
	FShaderCacheLazyData() : Ar(NULL), Bulk(NULL) {}
	FArchive* Ar;
	TMap<FStaticParameterSet,FShaderCacheMaterialBlock> Blocks;
	class FShaderCacheBulkHolder* Bulk;
};

/**
 * Empty bulk data object (exe vtable 0x11D53B70). Its only purpose is to be attached to the cache linker: the linker then
 * notifies the cache when it is detached (exe 0x10AAEA30), so the cache never reads through a dead archive and can pull
 * the remaining material shader maps in first.
 */
class FShaderCacheBulkHolder : public FUntypedBulkData
{
public:
	UShaderCache* Cache;
	FShaderCacheBulkHolder(UShaderCache* InCache) : Cache(InCache) {}
	virtual INT GetElementSize() const { return 0; }
	virtual void SerializeElement(FArchive& Ar, void* Data, INT ElementIndex) { check(FALSE); }
	virtual void DetachFromArchive(FArchive* Ar, UBOOL bEnsureBulkDataIsLoaded)
	{
		if(Cache && Cache->LazyData)
		{
			if(bEnsureBulkDataIsLoaded)
			{
				Cache->LoadAllMaterialShaderMaps();
			}
			Cache->LazyData->Ar = NULL;
		}
	}
};

/** Shaders kept alive for the lifetime of the game after being loaded from the cache (exe: GIsGame && !GIsEditor && !GIsUCC). */
static TArray<TRefCountPtr<FShader> >* GRetainedCacheShaders = NULL;

/**
 * Reads one shader record {FShaderType* Type; FGuid Id; INT SkipOffset; FShader data} (exe 0x10AAEA70 loop / 0x10AAE350 loop).
 * @return TRUE if a shader was deserialized, FALSE if the record was skipped
 */
static UBOOL LoadCachedShaderRecord(FArchive& Ar, UBOOL bRetain, TArray<FString>* OutdatedShaderTypes, INT& NumLegacy, INT& NumRedundant)
{
	FShaderType* ShaderType = NULL;
	FGuid ShaderId;
	const INT DbgTypePos = Ar.Tell();
	Ar << ShaderType << ShaderId;
	INT SkipOffset = 0;
	Ar << SkipOffset;

	if(!ShaderType)
	{
#if PORT3240_TESTHOOKS	// diagnostic only: which type this tree does not have
		FName DbgName; const INT DbgCur = Ar.Tell(); Ar.Seek(DbgTypePos); Ar << DbgName; Ar.Seek(DbgCur);
		static TArray<FName> DbgUnknown;
		if(DbgUnknown.FindItemIndex(DbgName) == INDEX_NONE)
		{
			DbgUnknown.AddItem(DbgName);
			debugf(TEXT("PORT3240 shader cache record of a type this tree does not have: %s"), *DbgName.ToString());
		}
#endif
		Ar.Seek(SkipOffset);
		NumLegacy++;
		return FALSE;
	}

	DWORD SavedCRC = 0;
	DWORD CurrentCRC = 0;
	if(GAutoReloadChangedShaders)
	{
		CurrentCRC = ShaderType->GetSourceCRC();
		const DWORD* ShaderTypeCRC = UShaderCache::GetShaderTypeCRC(ShaderType, GRHIShaderPlatform);
		SavedCRC = ShaderTypeCRC ? *ShaderTypeCRC : CurrentCRC;
	}

	if(ShaderType->FindShaderById(ShaderId))
	{
		Ar.Seek(SkipOffset);
		NumRedundant++;
		return FALSE;
	}
	if(GAutoReloadChangedShaders && SavedCRC != CurrentCRC)
	{
		Ar.Seek(SkipOffset);
		NumLegacy++;
		if(OutdatedShaderTypes)
		{
			OutdatedShaderTypes->AddUniqueItem(FString(ShaderType->GetName()));
		}
		return FALSE;
	}
	if(Ar.Ver() < ShaderType->GetMinPackageVersion() || Ar.LicenseeVer() < ShaderType->GetMinLicenseePackageVersion())
	{
		Ar.Seek(SkipOffset);
		NumLegacy++;
		return FALSE;
	}

	FShader* Shader = ShaderType->ConstructForDeserialization();
	const UBOOL bShaderHasOutdatedParameters = Shader->Serialize(Ar);
	if(bRetain && GIsGame && !GIsEditor && !GIsUCC)
	{
		if(!GRetainedCacheShaders)
		{
			GRetainedCacheShaders = new TArray<TRefCountPtr<FShader> >();
		}
		GRetainedCacheShaders->AddItem(TRefCountPtr<FShader>(Shader));
	}
	if(bShaderHasOutdatedParameters)
	{
		// PORT3240: retail 0x10AAFB74 - a shader whose parameters are outdated is unregistered and deleted at once
		Shader->GetType()->DeregisterShader(Shader);
		delete Shader;
	}
	checkf(Ar.Tell() == SkipOffset, TEXT("Deserialized the wrong amount for shader %s!  \n  Shader cache file [%s] \n\tThis can happen if VER_LATEST_ENGINE was changed locally, so the local shader cache needs to be deleted, \n\tor if the shader's serialization was changed without bumping its appropriate version.  Expected archive position %i, got position %i\n"),
		ShaderType->GetName(), *Ar.GetArchiveName().ToString(), SkipOffset, Ar.Tell());
	return TRUE;
}

/**
 * Constructor.
 *
 * @param	InPlatform	Platform this shader cache is for.
 */
UShaderCache::UShaderCache( EShaderPlatform InPlatform )
:	Platform( InPlatform )
,	LazyData( NULL )	// PORT3240
{}

/**
 * Flushes the shader map for a material from the cache.
 * @param StaticParameters - The static parameter set identifying the material
 * @param Platform Platform to flush.
 */
void UShaderCache::FlushId(const FStaticParameterSet& StaticParameters, EShaderPlatform Platform)
{
	UShaderCache* ShaderCache = GShaderCaches[SC_Local][Platform];
	if (ShaderCache)
	{
		// Remove the shaders cached for this material ID from the shader cache.
		ShaderCache->MaterialShaderMap.Remove(StaticParameters);
		// make sure the reference in the map is removed
		ShaderCache->MaterialShaderMap.Shrink();
		ShaderCache->bDirty = TRUE;
	}
}

/**
* Flushes the shader map for a material from all caches.
* @param StaticParameters - The static parameter set identifying the material
*/
void UShaderCache::FlushId(const class FStaticParameterSet& StaticParameters)
{
	for( INT PlatformIndex=0; PlatformIndex<SP_NumPlatforms; PlatformIndex++ )
	{
		UShaderCache::FlushId( StaticParameters, (EShaderPlatform)PlatformIndex );
	}
}

/**
 * Combines OtherCache's shaders with this one.  
 * OtherCache has priority and will overwrite any existing shaders, otherwise they will just be added.
 *
 * @param OtherCache	Shader cache to merge
 */
void UShaderCache::Merge(UShaderCache* OtherCache)
{
	//copy over all the material shader maps, overwriting existing ones with incoming ones when necessary
	for( TDynamicMap<FStaticParameterSet,TRefCountPtr<FMaterialShaderMap> >::TIterator MaterialIt(OtherCache->MaterialShaderMap); MaterialIt; ++MaterialIt )
	{
		TRefCountPtr<FMaterialShaderMap>& CurrentMaterialShaderMap = MaterialIt.Value();
		AddMaterialShaderMap(CurrentMaterialShaderMap);
	}

	for(TLinkedList<FShaderType*>::TIterator It(FShaderType::GetTypeList()); It; It.Next())
	{
		const DWORD* OtherShaderTypeCRC = OtherCache->ShaderTypeCRCMap.Find(*It);
		//if the shader type's CRC was found in the other cache copy it over and overwrite current CRC's
		if (OtherShaderTypeCRC)
		{
			ShaderTypeCRCMap.Set(*It, *OtherShaderTypeCRC);
		}
	}

	for(TLinkedList<FVertexFactoryType*>::TIterator It(FVertexFactoryType::GetTypeList()); It; It.Next())
	{
		const DWORD* OtherShaderTypeCRC = OtherCache->VertexFactoryTypeCRCMap.Find(*It);
		//if the vertex factory type's CRC was found in the other cache copy it over and overwrite current CRC's
		if (OtherShaderTypeCRC)
		{
			VertexFactoryTypeCRCMap.Set(*It, *OtherShaderTypeCRC);
		}
	}
}

/**
 * Adds a material shader map to the cache fragment.
 */
void UShaderCache::AddMaterialShaderMap(FMaterialShaderMap* InMaterialShaderMap)
{
	MaterialShaderMap.Set(InMaterialShaderMap->GetMaterialId(),InMaterialShaderMap);
	bDirty = TRUE;
}

void UShaderCache::FinishDestroy()
{
	// PORT3240: drop the lazy loading state (the bulk holder detaches itself from the cache linker)
	if(LazyData)
	{
		if(LazyData->Ar)
		{
			LazyData->Ar->DetachBulkData(LazyData->Bulk, FALSE);
		}
		delete LazyData->Bulk;
		delete LazyData;
		LazyData = NULL;
	}
	for( INT TypeIndex=0; TypeIndex<SC_NumShaderCacheTypes; TypeIndex++ )
	{
		for( INT PlatformIndex=0; PlatformIndex<SP_NumPlatforms; PlatformIndex++ )
		{
			if( GShaderCaches[TypeIndex][PlatformIndex] == this )
			{
				// The shader cache is a root object, but it will still be purged on exit.  Make sure there isn't a dangling reference to it.
				GShaderCaches[TypeIndex][PlatformIndex] = NULL;
			}
		}
	}

	Super::FinishDestroy();
}

/**
 * Finds a CRC stored for the given shaderType on the given platform
 */
const DWORD* UShaderCache::GetShaderTypeCRC(FShaderType* LookupShaderType, EShaderPlatform Platform)
{
	for( INT TypeIndex=0; TypeIndex<SC_NumShaderCacheTypes; TypeIndex++ )
	{
		UShaderCache* ShaderCache = GShaderCaches[TypeIndex][Platform];
		if (ShaderCache)
		{
			const DWORD* ShaderTypeCRC = ShaderCache->ShaderTypeCRCMap.Find(LookupShaderType);
			//return the first one found, so that local shader cache entries will override ref shader cache entries
			if (ShaderTypeCRC)
			{
				return ShaderTypeCRC;
			}
		}
	}
	return NULL;
}

/**
 * Finds a CRC stored for the given vertexFactoryType on the given platform
 */
const DWORD* UShaderCache::GetVertexFactoryTypeCRC(FVertexFactoryType* LookupVFType, EShaderPlatform Platform)
{
	for( INT TypeIndex=0; TypeIndex<SC_NumShaderCacheTypes; TypeIndex++ )
	{
		UShaderCache* ShaderCache = GShaderCaches[TypeIndex][Platform];
		if (ShaderCache)
		{
			const DWORD* VFTypeCRC = ShaderCache->VertexFactoryTypeCRCMap.Find(LookupVFType);
			//return the first one found, so that local shader cache entries will override ref shader cache entries
			if (VFTypeCRC)
			{
				return VFTypeCRC;
			}
		}
	}
	return NULL;
}

/**
 * Sets a CRC for the given shaderType on the given platform
 */
void UShaderCache::SetShaderTypeCRC(FShaderType* InShaderType, DWORD InCRC, EShaderPlatform Platform)
{
	UShaderCache* ShaderCache = GShaderCaches[SC_Local][Platform];
	if (ShaderCache)
	{
		ShaderCache->ShaderTypeCRCMap.Set(InShaderType, InCRC);
	}
}

/**
 * Sets a CRC for the given vertexFactoryType on the given platform
 */
void UShaderCache::SetVertexFactoryTypeCRC(FVertexFactoryType* InVertexFactoryType, DWORD InCRC, EShaderPlatform Platform)
{
	UShaderCache* ShaderCache = GShaderCaches[SC_Local][Platform];
	if (ShaderCache)
	{
		ShaderCache->VertexFactoryTypeCRCMap.Set(InVertexFactoryType, InCRC);
	}
}

/**
 * Removes a FShaderType from the CRC map of all shader caches of the given platform.
 */
void UShaderCache::RemoveShaderTypeCRC(FShaderType* InShaderType, EShaderPlatform Platform)
{
	for( INT TypeIndex=0; TypeIndex<SC_NumShaderCacheTypes; TypeIndex++ )
	{
		UShaderCache* ShaderCache = GShaderCaches[TypeIndex][Platform];
		if (ShaderCache)
		{
			ShaderCache->ShaderTypeCRCMap.Remove(InShaderType);
		}
	}
}

/**
 * Removes a FVertexFactoryType from the CRC map of all shader caches of the given platform.
 */
void UShaderCache::RemoveVertexFactoryTypeCRC(FVertexFactoryType* InVertexFactoryType, EShaderPlatform Platform)
{
	for( INT TypeIndex=0; TypeIndex<SC_NumShaderCacheTypes; TypeIndex++ )
	{
		UShaderCache* ShaderCache = GShaderCaches[TypeIndex][Platform];
		if (ShaderCache)
		{
			ShaderCache->VertexFactoryTypeCRCMap.Remove(InVertexFactoryType);
		}
	}
}


/**
 * Copies over CRC entries from the ref cache if necessary,
 * only called on the local shader cache before saving.
 */
void UShaderCache::CompleteCRCMaps()
{
	if (GShaderCaches[SC_Reference][Platform])
	{
		//copy over the shaderType to CRC entries from the ref to the local shader cache
		//this is needed because CRC entries are only generated for the cache that the shader was compiled for
		//but shaders can be put into caches that they were not compiled for, and each shaderType will no longer have a CRC entry in that cache
		for(TLinkedList<FShaderType*>::TIterator It(FShaderType::GetTypeList()); It; It.Next())
		{
			const DWORD* RefShaderTypeCRC = GShaderCaches[SC_Reference][Platform]->ShaderTypeCRCMap.Find(*It);
			const DWORD* LocalShaderTypeCRC = ShaderTypeCRCMap.Find(*It);
			//if the shader type's CRC was found in the ref cache but not in the local, copy it over
			if (RefShaderTypeCRC && !LocalShaderTypeCRC)
			{
				ShaderTypeCRCMap.Set(*It, *RefShaderTypeCRC);
			}
		}

		for(TLinkedList<FVertexFactoryType*>::TIterator It(FVertexFactoryType::GetTypeList()); It; It.Next())
		{
			const DWORD* RefVFTypeCRC = GShaderCaches[SC_Reference][Platform]->VertexFactoryTypeCRCMap.Find(*It);
			const DWORD* LocalVFTypeCRC = VertexFactoryTypeCRCMap.Find(*It);
			//if the vertex factory type's CRC was found in the ref cache but not in the local, copy it over
			if (RefVFTypeCRC && !LocalVFTypeCRC)
			{
				VertexFactoryTypeCRCMap.Set(*It, *RefVFTypeCRC);
			}
		}
	}
}

IMPLEMENT_COMPARE_CONSTREF(FStaticParameterSet,SortMaterialsByStaticParamSet,
{
	for ( INT i = 0; i < 4; i++ )
	{
		if ( A.BaseMaterialId[i] > B.BaseMaterialId[i] )
		{
			return 1;
		}
		else if ( A.BaseMaterialId[i] < B.BaseMaterialId[i] )
		{
			return -1;
		}
	}

	if (A.StaticSwitchParameters.Num() > B.StaticSwitchParameters.Num())
	{
		return 1;
	}
	else if (A.StaticSwitchParameters.Num() < B.StaticSwitchParameters.Num())
	{
		return -1;
	}

	for (INT SwitchIndex = 0; SwitchIndex < A.StaticSwitchParameters.Num(); SwitchIndex++)
	{
		const FStaticSwitchParameter &SwitchA = A.StaticSwitchParameters(SwitchIndex);
		const FStaticSwitchParameter &SwitchB = B.StaticSwitchParameters(SwitchIndex);

		if (SwitchA.ParameterName.ToString() != SwitchB.ParameterName.ToString())
		{
			return (SwitchA.ParameterName.ToString() > SwitchB.ParameterName.ToString()) * 2 - 1;
		} 

		if (SwitchA.Value != SwitchB.Value) { return (SwitchA.Value > SwitchB.Value) * 2 - 1; } 
	}

	if (A.StaticComponentMaskParameters.Num() > B.StaticComponentMaskParameters.Num())
	{
		return 1;
	}
	else if (A.StaticComponentMaskParameters.Num() < B.StaticComponentMaskParameters.Num())
	{
		return -1;
	}

	for (INT MaskIndex = 0; MaskIndex < A.StaticComponentMaskParameters.Num(); MaskIndex++)
	{
		const FStaticComponentMaskParameter &MaskA = A.StaticComponentMaskParameters(MaskIndex);
		const FStaticComponentMaskParameter &MaskB = B.StaticComponentMaskParameters(MaskIndex);

		if (MaskA.ParameterName.ToString() != MaskB.ParameterName.ToString())
		{
			return (MaskA.ParameterName.ToString() > MaskB.ParameterName.ToString()) * 2 - 1;
		} 

		if (MaskA.R != MaskB.R) { return (MaskA.R > MaskB.R) * 2 - 1; } 
		if (MaskA.G != MaskB.G) { return (MaskA.G > MaskB.G) * 2 - 1; } 
		if (MaskA.B != MaskB.B) { return (MaskA.B > MaskB.B) * 2 - 1; } 
		if (MaskA.A != MaskB.A) { return (MaskA.A > MaskB.A) * 2 - 1; } 
	}

	return 0;
})


/** Exe 0x10AAE350 */
UBOOL UShaderCache::LoadMaterialShaderMap(const FStaticParameterSet& StaticParameters)
{
	if(FMaterialShaderMap::FindId(StaticParameters,(EShaderPlatform)Platform))
	{
		return TRUE;
	}
	if(!LazyData || !LazyData->Ar)
	{
		return FALSE;
	}
	const FShaderCacheMaterialBlock* Block = LazyData->Blocks.Find(StaticParameters);
	if(!Block)
	{
		return FALSE;
	}

	FArchive& Ar = *LazyData->Ar;
	const INT SavedPos = Ar.Tell();
	Ar.Seek(Block->Offset);

	INT NumShaders = 0;
	Ar << NumShaders;
	INT NumLegacy = 0, NumRedundant = 0;
	for(INT ShaderIndex = 0; ShaderIndex < NumShaders; ShaderIndex++)
	{
		LoadCachedShaderRecord(Ar, FALSE, NULL, NumLegacy, NumRedundant);
	}

	FStaticParameterSet Params;
	if(Ar.Ver() < VER_STATIC_MATERIAL_PARAMETERS)
	{
		FGuid OldId;
		Ar << OldId;
		Params.BaseMaterialId = OldId;
	}
	else
	{
		Params.Serialize(Ar);
	}
	INT SkipOffset = 0;
	Ar << SkipOffset;

	if(FMaterialShaderMap* ExistingShaderMap = FMaterialShaderMap::FindId(Params,(EShaderPlatform)Platform))
	{
		Ar.Seek(SkipOffset);
		// PORT3240: retail 0x10AAE715-0x10AAE7D6 also enters the already registered shader map in this cache's map
		MaterialShaderMap.Set(Params, ExistingShaderMap);
	}
	else
	{
		FMaterialShaderMap* MaterialShaderIndex = new FMaterialShaderMap();
		MaterialShaderIndex->Serialize(Ar);
		if(GAutoReloadChangedShaders)
		{
			for(TLinkedList<FVertexFactoryType*>::TIterator It(FVertexFactoryType::GetTypeList()); It; It.Next())
			{
				const DWORD* VFTypeCRC = VertexFactoryTypeCRCMap.Find(*It);
				if(VFTypeCRC != NULL && It->GetSourceCRC() != *VFTypeCRC)
				{
					MaterialShaderIndex->FlushShadersByVertexFactoryType(*It);
				}
			}
		}
		MaterialShaderIndex->Register();
		MaterialShaderMap.Set(Params, MaterialShaderIndex);
	}
	Ar.Seek(SavedPos);
	return TRUE;
}

/** Exe 0x10AAE980 */
void UShaderCache::LoadAllMaterialShaderMaps()
{
	if(!LazyData || !LazyData->Ar)
	{
		return;
	}
	TArray<FStaticParameterSet> Keys;
	for(TMap<FStaticParameterSet,FShaderCacheMaterialBlock>::TIterator It(LazyData->Blocks); It; ++It)
	{
		Keys.AddItem(It.Key());
	}
	for(INT KeyIndex = 0; KeyIndex < Keys.Num(); KeyIndex++)
	{
		LoadMaterialShaderMap(Keys(KeyIndex));
	}
}

/** Exe 0x10AAE840 / 0x10D98300: material shader maps are pulled from the local, then the reference cache on demand. */
UBOOL UShaderCache::LoadMaterialShaders(const FStaticParameterSet& StaticParameters, EShaderPlatform Platform)
{
	if(FMaterialShaderMap::FindId(StaticParameters, Platform))
	{
		return TRUE;
	}
	for(INT TypeIndex = 0; TypeIndex < SC_NumShaderCacheTypes; TypeIndex++)
	{
		UShaderCache* Cache = GShaderCaches[TypeIndex][Platform];
		if(Cache && Cache->LoadMaterialShaderMap(StaticParameters))
		{
			return TRUE;
		}
	}
	return FALSE;
}

/**
 * Presave function. Gets called once before an object gets serialized for saving.  Sorts the MaterialShaderMap
 * maps so that shader cache serialization is deterministic.
 */
void UShaderCache::PreSave()
{
	Super::PreSave();
	MaterialShaderMap.KeySort<COMPARE_CONSTREF_CLASS(FStaticParameterSet,SortMaterialsByStaticParamSet)>();
}

void UShaderCache::Serialize(FArchive& Ar)
{
	Super::Serialize(Ar);

	Ar << Platform;

	if(Ar.IsSaving() && !Ar.IsObjectReferenceCollector())
	{
		// PORT3240: exe UShaderCache::Serialize 0x10AAEA70 saving branch (the licensee >= 20 layout the loader below reads):
		//   [CRC maps][NumShaders, shared shader records][global shader map][NumMaterialShaderMaps][table: N x {FStaticParameterSet, absolute offset}]
		//   [INT BlocksSize][N material blocks: NumShaders, shader records, FStaticParameterSet, SkipOffset, FMaterialShaderMap]
		// A shader that more than 10 material shader maps use (retail threshold, 0x10AAED27 / 0x10AAF0xx: usage count <= 10 is kept local) goes into
		// the shared record list (together with all global shaders), every other shader into the block of the material that uses it.

		// the reference shader should never be saved (when it's being created, it's actually the local shader cache for that run of the commandlet)
//		check(this != GShaderCaches[SC_Reference][Platform]);

		// Count how many material shader maps use each shader and collect the shaders that are shared.
		TMap<FShader*,INT> ShaderUsage;
		TMap<FGuid,FShader*> SharedShaders;
		for( TDynamicMap<FStaticParameterSet,TRefCountPtr<FMaterialShaderMap> >::TIterator MaterialIt(MaterialShaderMap); MaterialIt; ++MaterialIt )
		{
			TMap<FGuid,FShader*> MaterialShaders;
			MaterialIt.Value()->GetShaderList(SharedShaders);
			MaterialIt.Value()->GetShaderList(MaterialShaders);
			for(TMap<FGuid,FShader*>::TIterator ShaderIt(MaterialShaders);ShaderIt;++ShaderIt)
			{
				INT* Count = ShaderUsage.Find(ShaderIt.Value());
				ShaderUsage.Set(ShaderIt.Value(), Count ? *Count + 1 : 1);
			}
		}
		{
			TArray<FGuid> LocalOnlyShaders;
			for(TMap<FGuid,FShader*>::TIterator ShaderIt(SharedShaders);ShaderIt;++ShaderIt)
			{
				INT* Count = ShaderUsage.Find(ShaderIt.Value());
				if(Count && *Count <= 10)
				{
					LocalOnlyShaders.AddItem(ShaderIt.Key());
				}
			}
			for(INT RemoveIndex = 0; RemoveIndex < LocalOnlyShaders.Num(); RemoveIndex++)
			{
				SharedShaders.Remove(LocalOnlyShaders(RemoveIndex));
			}
		}
		GetGlobalShaderMap((EShaderPlatform)Platform)->GetShaderList(SharedShaders);

		CompleteCRCMaps();
		Ar << ShaderTypeCRCMap;
		Ar << VertexFactoryTypeCRCMap;

		// Writes one shader record {FShaderType* Type; FGuid Id; INT SkipOffset; FShader data}.
		struct FShaderRecordWriter
		{
			static void Write(FArchive& Ar, FShader* Shader)
			{
				// Serialize the shader type and ID separately, so at load time we can see whether this is a redundant shader without fully
				// deserializing it.
				FShaderType* ShaderType = Shader->GetType();
				FGuid ShaderId = Shader->GetId();
				Ar << ShaderType << ShaderId;

				// Write a placeholder value for the skip offset.
				INT SkipOffset = Ar.Tell();
				Ar << SkipOffset;

				// Serialize the shader.
				Shader->Serialize(Ar);

				// Write the actual offset of the end of the shader data over the placeholder value written above.
				INT EndOffset = Ar.Tell();
				Ar.Seek(SkipOffset);
				Ar << EndOffset;
				Ar.Seek(EndOffset);
			}
		};

		// Save the shared shaders in the cache.
		INT NumShaders = SharedShaders.Num();
		Ar << NumShaders;
		for(TMap<FGuid,FShader*>::TIterator ShaderIt(SharedShaders);ShaderIt;++ShaderIt)
		{
			FShaderRecordWriter::Write(Ar, ShaderIt.Value());
		}

		// Save the global shader map (it comes before the material shader maps, see the loader).
		check( ARRAY_COUNT(GGlobalShaderMap) == SP_NumPlatforms );
		GetGlobalShaderMap((EShaderPlatform)Platform)->Serialize(Ar);

		// Material table: static parameter sets and (after the blocks are written) their absolute offsets.
		TArray<FStaticParameterSet> TableSets;
		TArray<TRefCountPtr<FMaterialShaderMap> > TableMaps;
		for( TDynamicMap<FStaticParameterSet,TRefCountPtr<FMaterialShaderMap> >::TIterator MaterialIt(MaterialShaderMap); MaterialIt; ++MaterialIt )
		{
			TableSets.AddItem(MaterialIt.Key());
			TableMaps.AddItem(MaterialIt.Value());
		}
		TArray<INT> TableOffsets;
		TableOffsets.AddZeroed(TableSets.Num());

		INT NumMaterialShaderMaps = TableSets.Num();
		Ar << NumMaterialShaderMaps;

		const INT TablePos = Ar.Tell();
		INT TableNum = TableSets.Num();
		Ar << TableNum;
		for(INT TableIndex = 0; TableIndex < TableNum; TableIndex++)
		{
			FStaticParameterSet Set = TableSets(TableIndex);
			Set.Serialize(Ar);
			Ar << TableOffsets(TableIndex);
		}

		// Placeholder for the size of the block area.
		INT BlocksSize = 0;
		Ar << BlocksSize;
		const INT BlocksStart = Ar.Tell();

		for(INT TableIndex = 0; TableIndex < TableNum; TableIndex++)
		{
			FMaterialShaderMap* MaterialMap = TableMaps(TableIndex);
			TableOffsets(TableIndex) = Ar.Tell();

			// The shaders of this material that are not in the shared list.
			TMap<FGuid,FShader*> LocalShaders;
			MaterialMap->GetShaderList(LocalShaders);
			TArray<FGuid> SharedInMaterial;
			for(TMap<FGuid,FShader*>::TIterator ShaderIt(LocalShaders);ShaderIt;++ShaderIt)
			{
				INT* Count = ShaderUsage.Find(ShaderIt.Value());
				if(Count && *Count > 10)
				{
					SharedInMaterial.AddItem(ShaderIt.Key());
				}
			}
			for(INT RemoveIndex = 0; RemoveIndex < SharedInMaterial.Num(); RemoveIndex++)
			{
				LocalShaders.Remove(SharedInMaterial(RemoveIndex));
			}

			INT NumLocalShaders = LocalShaders.Num();
			Ar << NumLocalShaders;
			for(TMap<FGuid,FShader*>::TIterator ShaderIt(LocalShaders);ShaderIt;++ShaderIt)
			{
				FShaderRecordWriter::Write(Ar, ShaderIt.Value());
			}

			// Serialize the material static parameter set separate, so at load time we can see whether this is a redundant material shader map without fully
			// deserializing it.
			FStaticParameterSet StaticParameters = TableSets(TableIndex);
			StaticParameters.Serialize(Ar);

			// Write a placeholder value for the skip offset.
			INT SkipOffset = Ar.Tell();
			Ar << SkipOffset;

			// Serialize the material shader map.
			MaterialMap->Serialize(Ar);

			// Write the actual offset of the end of the material shader map data over the placeholder value written above.
			INT EndOffset = Ar.Tell();
			Ar.Seek(SkipOffset);
			Ar << EndOffset;
			Ar.Seek(EndOffset);
		}
		const INT BlocksEnd = Ar.Tell();

		// Rewrite the table with the real offsets, then the size of the block area.
		Ar.Seek(TablePos);
		Ar << TableNum;
		for(INT TableIndex = 0; TableIndex < TableNum; TableIndex++)
		{
			FStaticParameterSet Set = TableSets(TableIndex);
			Set.Serialize(Ar);
			Ar << TableOffsets(TableIndex);
		}
		BlocksSize = BlocksEnd - BlocksStart;
		Ar << BlocksSize;
		Ar.Seek(BlocksEnd);

		// Mark the cache as not dirty.
		bDirty = FALSE;
	}
	else if(Ar.IsLoading())
	{
		if (Ar.Ver() >= VER_SHADER_CRC_CHECKING)
		{
			Ar << ShaderTypeCRCMap;
			Ar << VertexFactoryTypeCRCMap;
		}

		INT NumShaders			= 0;
		INT NumRedundantShaders = 0;
		INT NumLegacyShaders	= 0;
		TArray<FString> OutdatedShaderTypes;

		Ar << NumShaders;

		// Load the shaders in the cache.
		// PORT3240: shared with the lazy material loader, exe 0x10AAEA70 shader loop
		for( INT ShaderIndex=0; ShaderIndex<NumShaders; ShaderIndex++ )
		{
			LoadCachedShaderRecord(Ar, TRUE, &OutdatedShaderTypes, NumLegacyShaders, NumRedundantShaders);
		}

		TArray<FString> OutdatedVFTypes;
		INT NumMaterialShaderMaps = 0;	
		TShaderMap<FGlobalShaderType>* NewGlobalShaderMap = new TShaderMap<FGlobalShaderType>();

		if (Ar.LicenseeVer() >= VER_HUX_SHADERCACHE_BULKDATA)
		{
			// PORT3240 (exe 0x10AAEA70, licensee >= 20): the global shader map comes first, the material shader maps are separate
			// blocks addressed through a table and loaded on demand (the linker stays alive through an attached bulk data object).
			if(LazyData)
			{
				if(LazyData->Ar)
				{
					LazyData->Ar->DetachBulkData(LazyData->Bulk, FALSE);
				}
				delete LazyData->Bulk;
				delete LazyData;
				LazyData = NULL;
			}
			LazyData = new FShaderCacheLazyData();
			LazyData->Ar = &Ar;
			LazyData->Bulk = new FShaderCacheBulkHolder(this);
			Ar.AttachBulkData(this, LazyData->Bulk);

			NewGlobalShaderMap->Serialize(Ar);

			Ar << NumMaterialShaderMaps;

			// table: FStaticParameterSet + absolute offset of the block
			TArray<FStaticParameterSet> TableSets;
			TArray<INT> TableOffsets;
			INT TableNum = 0;
			Ar << TableNum;
			for( INT TableIndex=0; TableIndex<TableNum; TableIndex++ )
			{
				FStaticParameterSet* Set = new(TableSets) FStaticParameterSet();
				Set->Serialize(Ar);
				INT Offset = 0;
				Ar << Offset;
				TableOffsets.AddItem(Offset);
			}

			// total size of the block area, it follows the table
			INT BlocksSize = 0;
			Ar << BlocksSize;
			const INT BlocksEnd = Ar.Tell() + BlocksSize;

			// PORT3240: retail 0x10AB0147 (ShaderManager.cpp:1342): each block's size is the distance to the next block's offset, the last one runs to the end of the block area.
			TArray<FShaderCacheMaterialBlock> BlockInfos;
			for( INT TableIndex=0; TableIndex<TableNum; TableIndex++ )
			{
				FShaderCacheMaterialBlock Block;
				Block.Offset = TableOffsets(TableIndex);
				Block.Size = 0;
				BlockInfos.AddItem(Block);
			}
			FShaderCacheMaterialBlock* PrevInfo = NULL;
			for( INT TableIndex=0; TableIndex<TableNum; TableIndex++ )
			{
				FShaderCacheMaterialBlock* Info = &BlockInfos(TableIndex);
				if( PrevInfo )
				{
					PrevInfo->Size = Info->Offset - PrevInfo->Offset;
					check(PrevInfo->Size >= 0);
				}
				PrevInfo = Info;
			}
			if( PrevInfo )
			{
				PrevInfo->Size = BlocksEnd - PrevInfo->Offset;
			}
			for( INT TableIndex=0; TableIndex<TableNum; TableIndex++ )
			{
				LazyData->Blocks.Set(TableSets(TableIndex), BlockInfos(TableIndex));
			}

			// PORT3240: retail 0x10AB01AA-0x10AB01CD: editor, commandlets and archives that cannot lazy load load everything now
			// (retail has no -LAZYSHADERCACHE switch)
			if( !GIsGame || GIsEditor || GIsUCC || !Ar.IsAllowingLazyLoading() )
			{
				LoadAllMaterialShaderMaps();
			}
			Ar.Seek(BlocksEnd);
		}
		else
		{
		// Load the material shader indices in the cache.
		Ar << NumMaterialShaderMaps;
		for( INT MaterialIndex=0; MaterialIndex<NumMaterialShaderMaps; MaterialIndex++ )
		{
			// Deserialize the material ID.
			FGuid OldId(0,0,0,0);
			if (Ar.Ver() < VER_STATIC_MATERIAL_PARAMETERS)
			{
				Ar << OldId;
			}

			FStaticParameterSet StaticParameters(OldId);
			if (Ar.Ver() >= VER_STATIC_MATERIAL_PARAMETERS)
			{
				StaticParameters.Serialize(Ar);
			}

			// Deserialize the offset of the next material.
			INT SkipOffset = 0;
			Ar << SkipOffset;

			// PORT3240: retail 0x10AAFEB1-0x10AAFEC6: a shader map already registered for these parameters is kept; its data is skipped
			// and the cache entry points at the existing map (0x10AAFF8B)
			FMaterialShaderMap* ExistingMaterialShaderIndex = FMaterialShaderMap::FindId(StaticParameters,(EShaderPlatform)Platform);
			if(ExistingMaterialShaderIndex)
			{
				Ar.Seek(SkipOffset);
				MaterialShaderMap.Set(StaticParameters,ExistingMaterialShaderIndex);
				continue;
			}

			// Deserialize the material shader map.
			FMaterialShaderMap* MaterialShaderIndex = new FMaterialShaderMap();
			MaterialShaderIndex->Serialize(Ar);

			if (GAutoReloadChangedShaders)
			{
				//go through each vertex factory type
				for(TLinkedList<FVertexFactoryType*>::TIterator It(FVertexFactoryType::GetTypeList()); It; It.Next())
				{
					const DWORD* VFTypeCRC = VertexFactoryTypeCRCMap.Find(*It);
					DWORD CurrentCRC = It->GetSourceCRC();

					//if the CRC that the type was compiled with doesn't match the current CRC, flush the type
					if (VFTypeCRC != NULL && CurrentCRC != *VFTypeCRC)
					{
						MaterialShaderIndex->FlushShadersByVertexFactoryType(*It);
						OutdatedVFTypes.AddUniqueItem(FString(It->GetName()));
					}
				}
			}

			// Register this shader map in the global map with the material's ID.
			MaterialShaderIndex->Register();
			MaterialShaderMap.Set(StaticParameters,MaterialShaderIndex);
		}

		// Deserialize the global shader map
		NewGlobalShaderMap->Serialize(Ar);
		}

		// PORT3240 (exe 0x10AAEA70 tail): every loaded cache replaces the platform's global shader map (the local cache, loaded after the
		// reference cache, wins) - the old Gears code kept the first one.
		if(GGlobalShaderMap[Platform])
		{
			delete GGlobalShaderMap[Platform];
		}
		GGlobalShaderMap[Platform] = NewGlobalShaderMap;
		if(GUseSeekFreeLoading && CONSOLE)
		{
			// Initialize global shaders now. 
			GGlobalShaderMap[Platform]->InitResources(NULL, NULL);
		}

		//Log which types were skipped/flushed because their source files have changed
		if (GAutoReloadChangedShaders && GSerializingLocalShaderCache)
		{
			INT NumOutdatedShaderTypes = OutdatedShaderTypes.Num();
			if (NumOutdatedShaderTypes > 0)
			{
				debugf(TEXT("Skipped %i outdated FShaderTypes:"), NumOutdatedShaderTypes);
				for (INT TypeIndex = 0; TypeIndex < NumOutdatedShaderTypes; TypeIndex++)
				{	
					debugf(TEXT("	%s"), *OutdatedShaderTypes(TypeIndex));
				}
			}
			
			INT NumOutdatedVFTypes = OutdatedVFTypes.Num();
			if (NumOutdatedVFTypes > 0)
			{
				debugf(TEXT("Skipped %i outdated FVertexFactoryTypes:"), NumOutdatedVFTypes);
				for (INT TypeIndex = 0; TypeIndex < NumOutdatedVFTypes; TypeIndex++)
				{	
					debugf(TEXT("	%s"), *OutdatedVFTypes(TypeIndex));
				}
			}
		}

		// Log some cache stats.
		debugf(
			TEXT("Loaded shader cache %s: %u shaders(%u legacy, %u redundant), %u materials"),
			*GetPathName(),
			NumShaders,
			NumLegacyShaders,
			NumRedundantShaders,
			NumMaterialShaderMaps
			);
	}

	if( Ar.IsCountingMemory() )
	{
		MaterialShaderMap.CountBytes( Ar );
		for( TDynamicMap<FStaticParameterSet,TRefCountPtr<class FMaterialShaderMap> >::TIterator It(MaterialShaderMap); It; ++It )
		{
			It.Value()->Serialize( Ar );
		}
	}
}

/**
 * Identifies temporary shader files that should never be CRC'ed since their contents will change over time.
 * Files excluded here need to be handled manually elsewhere or changes to them will not be detected by shaders that include them.
 */
UBOOL IsTempShaderFile(const FString &Filename)
{
	//Material.usf is filled out by the material compiler from MaterialTemplate.usf and the CRC check is handled by FMeshMaterialShaderType::GetSourceCRC()
	if (Filename == TEXT("Material.usf")
		|| Filename == TEXT("VertexFactory.usf"))
	{
		return TRUE;
	}
	return FALSE;
}

/**
 * Populates IncludeFilenames with the include filenames from FileContents
 */
void GetShaderIncludes(const FString& FileContents, TArray<FString> &IncludeFilenames)
{
	//avoid an infinite loop with a 0 length string
	check(FileContents.Len() > 0);

	//find the first include directive
	TCHAR* IncludeBegin = appStrstr(*FileContents, TEXT("#include "));

	UINT SearchCount = 0;
	const UINT MaxSearchCount = 20;
	//keep searching for includes as long as we are finding new ones and haven't exceeded the fixed limit
	while (IncludeBegin != NULL && SearchCount < MaxSearchCount)
	{
		//find the first double quotation after the include directive
		TCHAR* IncludeFilenameBegin = appStrstr(IncludeBegin, TEXT("\""));
		//find the trailing double quotation
		TCHAR* IncludeFilenameEnd = appStrstr(IncludeFilenameBegin + 1, TEXT("\""));
		//construct a string between the double quotations
		FString ExtractedIncludeFilename((INT)(IncludeFilenameEnd - IncludeFilenameBegin - 1), IncludeFilenameBegin + 1);
		//don't add temporary shader files
		if (!IsTempShaderFile(ExtractedIncludeFilename))
		{
			new (IncludeFilenames) FString(ExtractedIncludeFilename);
		}
		
		//find the next include directive
		IncludeBegin = appStrstr(IncludeFilenameEnd + 1, TEXT("#include "));
		SearchCount++;
	}
}

/**
* Recursively CRC's a shader file and its includes.
*/
DWORD RecursivelyGetShaderFileCRC(const TCHAR* Filename)
{
	DWORD* CachedCRC = GShaderCRCCache.Find(Filename);

	//if a CRC for this filename has been cached, use that
	if (CachedCRC)
	{
		return *CachedCRC;
	}

	//load the source file and CRC it
	FString FileContents = LoadShaderSourceFile(Filename);
	// PORT3240: the exe CRCs the file case insensitively (exe 0x10AABBF0 -> 0x10969110 upper cases every character)
	DWORD ComputedCRC = appStrCrcCaps(*FileContents);
	TArray<FString> IncludeFilenames;

	//get the list of includes this file contains
	GetShaderIncludes(FileContents, IncludeFilenames);

	//recursively CRC each include and xor it with this file's CRC
	for (INT IncludeIndex = 0; IncludeIndex < IncludeFilenames.Num(); IncludeIndex++)
	{
		ComputedCRC ^= RecursivelyGetShaderFileCRC(*IncludeFilenames(IncludeIndex));
	}

	//update the CRC cache
	GShaderCRCCache.Set(*FString(Filename), ComputedCRC);
	return ComputedCRC;
}

/**
 * Calculates a CRC for the given filename if it does not already exist in the CRC cache.
 * This handles nested includes through recursion.
 */
DWORD GetShaderFileCRC(const TCHAR* Filename)
{
	DWORD FileCRC;
	STAT(DOUBLE CRCTime = 0);
	{
		SCOPE_SECONDS_COUNTER(CRCTime);
		FileCRC = RecursivelyGetShaderFileCRC(Filename);
	}
	INC_FLOAT_STAT_BY(STAT_ShaderCompiling_CRCingShaderFiles,(FLOAT)CRCTime);
	return FileCRC;
}

/**
 * Flushes the shader file and CRC cache.
 */
void FlushShaderFileCache()
{
	GShaderCRCCache.Empty();
	GShaderFileCache.Empty();
}

/**
 * Loads the shader file with the given name.
 * @return The contents of the shader file.
 */
FString LoadShaderSourceFile(const TCHAR* Filename)
{
	FString	FileContents;
	STAT(DOUBLE ShaderFileLoadingTime = 0);
	{
		SCOPE_SECONDS_COUNTER(ShaderFileLoadingTime);

		// Load the specified file from the System/Shaders directory.
		FFilename ShaderFilename = FString(appBaseDir()) * appShaderDir() * FFilename(Filename).GetCleanFilename();

		if (ShaderFilename.GetExtension() != TEXT("usf"))
		{
			ShaderFilename += TEXT(".usf");
		}

		FString* CachedFile = GShaderFileCache.Find(ShaderFilename);

		//if this file has already been loaded and cached, use that
		if (CachedFile)
		{
			FileContents = *CachedFile;
		}
		else
		{
			// verify SHA hash of shader files on load. missing entries trigger an error
			if( !appLoadFileToString(FileContents, *ShaderFilename, GFileManager, 0) /* PORT3240: the exe does not verify SHA hashes of shader files (0x10AAAD30) */ )
			{
				appErrorf(TEXT("Couldn't load shader file \'%s\'"),Filename);
			}

			//update the shader file cache
			GShaderFileCache.Set(ShaderFilename, *FileContents);
		}
	}

	INC_FLOAT_STAT_BY(STAT_ShaderCompiling_LoadingShaderFiles,(FLOAT)ShaderFileLoadingTime);
	return FileContents;
}

/**
 * Dumps shader stats to the log.
 */
void DumpShaderStats()
{
	// Iterate over all shader types and log stats.
	INT TotalShaderCount	= 0;
	INT TotalTypeCount		= 0;
	debugf(TEXT("Shader dump:"));
	for( TLinkedList<FShaderType*>::TIterator It(FShaderType::GetTypeList()); It; It.Next() )
	{
		const FShaderType* Type = *It;
		debugf(TEXT("%7i shaders of type '%s'"), Type->GetNumShaders(), Type->GetName());
		TotalShaderCount += Type->GetNumShaders();
		TotalTypeCount++;
	}
	debugf(TEXT("%i shaders spread over %i types"),TotalShaderCount,TotalTypeCount);
}

/**
 * PORT3240 (exe 0x10A89120, count loop 0x10A8ED2D): the number of shaders of the type whose RHI resource is initialized (FRenderResource bit 0 at +16).
 */
INT FShaderType::GetNumActiveShaders() const
{
	INT NumActive = 0;
	for( TDynamicMap<FGuid,FShader*>::TConstIterator ShaderIt(ShaderIdMap); ShaderIt; ++ShaderIt )
	{
		FShader* Shader = ShaderIt.Value();
		if( Shader && Shader->IsInitialized() )
		{
			NumActive++;
		}
	}
	return NumActive;
}

/**
 * PORT3240 (exe 0x10AA99B0): FLUSHUNUSEDSHADERS. The material ids of all loaded materials are collected, then every material shader map of the local
 * shader cache of the current platform whose base material id is not among them is removed.
 * (The exe removes during an index walk over the pairs and compacts the pair array after each removal; this removes all of them and compacts once.)
 */
void FlushUnusedShaders()
{
	TDynamicMap<FGuid,UBOOL> UsedMaterialIds;
	for( TObjectIterator<UMaterial> MaterialIt; MaterialIt; ++MaterialIt )
	{
		for( INT ResourceIndex=0; ResourceIndex<ARRAY_COUNT(MaterialIt->MaterialResources); ResourceIndex++ )
		{
			if( MaterialIt->MaterialResources[ResourceIndex] )
			{
				UsedMaterialIds.Set( MaterialIt->MaterialResources[ResourceIndex]->GetId(), TRUE );
			}
		}
	}

	UShaderCache* LocalCache = GShaderCaches[SC_Local][GRHIShaderPlatform];
	if( LocalCache )
	{
		TArray<FStaticParameterSet> UnusedSets;
		for( TDynamicMap<FStaticParameterSet,TRefCountPtr<FMaterialShaderMap> >::TIterator MapIt(LocalCache->MaterialShaderMap); MapIt; ++MapIt )
		{
			if( !UsedMaterialIds.FindRef( MapIt.Key().BaseMaterialId ) )
			{
				new(UnusedSets) FStaticParameterSet( MapIt.Key() );
			}
		}
		for( INT SetIndex=0; SetIndex<UnusedSets.Num(); SetIndex++ )
		{
			LocalCache->MaterialShaderMap.Remove( UnusedSets(SetIndex) );
		}
		LocalCache->MaterialShaderMap.Shrink();
	}
}

FString GetShaderCacheFilename(const TCHAR* Prefix, EShaderPlatform Platform)
{
	// PORT3240: retail 0x10AA5CF0 first looks the cache up through the package file cache ("<Prefix>ShaderCache-<Platform>")
	FString FoundFilename;
	if (GPackageFileCache->FindPackageFile(*FString::Printf(TEXT("%sShaderCache-%s"), Prefix, ShaderPlatformToText(Platform)), NULL, FoundFilename, NULL))
	{
		return FoundFilename;
	}

	// find the first entry in the Paths array that contains the GameDir (so we don't find an ..\Engine path)
	for (INT PathIndex = 0; PathIndex < GSys->Paths.Num(); PathIndex++)
	{
		// does the path contain GameDir? (..\ExampleGame\)
		if (GSys->Paths(PathIndex).InStr(appGameDir(), FALSE, TRUE) != -1)
		{
			// if so, use it
			return FString::Printf(TEXT("%s%s%sShaderCache-%s.upk"), 
				*GSys->Paths(PathIndex),
				PATH_SEPARATOR,
				Prefix,
				ShaderPlatformToText(Platform));
		}
	}

	checkf(FALSE, TEXT("When making the ShaderCache filename, failed to find a GSys->Path containing %s"), *appGameDir());
	return TEXT("");
}

FString GetLocalShaderCacheFilename( EShaderPlatform Platform )
{
	return GetShaderCacheFilename(TEXT("Local"), Platform);
}

FString GetReferenceShaderCacheFilename( EShaderPlatform Platform )
{
	return GetShaderCacheFilename(TEXT("Ref"), Platform);
}

/**
 * Loads the reference and local shader caches for the passed in platform
 *
 * @param	Platform	Platform to load shader caches for.
 */
static void LoadShaderCaches( EShaderPlatform Platform )
{
	// PORT3240: retail 0x10AAD519 runs the D3D9 shader model detection first (a no-op once it ran)
	extern void D3D9InitShaderModel(UBOOL bForce);
	D3D9InitShaderModel(FALSE);

	//get the option to skip shaders whose source files have changed since they were compiled
	GConfig->GetBool( TEXT("DevOptions.Shaders"), TEXT("AutoReloadChangedShaders"), GAutoReloadChangedShaders, GEngineIni );

	// If we're building the reference shader cache, only load the reference shader cache.
	const UBOOL bLoadOnlyReferenceShaderCache = ParseParam(appCmdLine(), TEXT("refcache"));

	for( INT TypeIndex=0; TypeIndex<SC_NumShaderCacheTypes; TypeIndex++ )
	{
		UShaderCache*& ShaderCacheRef = GShaderCaches[TypeIndex][Platform];

		// PORT3240: retail 0x10AAD566-0x10AAD584 keeps a cache type that is already loaded
		if( ShaderCacheRef )
		{
			continue;
		}

		// If desired, skip loading the local shader cache.
		if(TypeIndex == SC_Local && bLoadOnlyReferenceShaderCache)
		{
			continue;
		}

		// mark that we are serializing the local shader cache, so we can load the global shaders
		GSerializingLocalShaderCache = (TypeIndex == SC_Local);
		
		// by default, we have no shadercache
		ShaderCacheRef = NULL;

		// only look for the shader cache object if the package exists (avoids a throw inside the code)
		FFilename PackageName = (TypeIndex == SC_Local ? GetLocalShaderCacheFilename(Platform) : GetReferenceShaderCacheFilename(Platform));
		FString Filename;
		if (GPackageFileCache->FindPackageFile(*PackageName, NULL, Filename))
		{
			// if another instance is writing the shader cache while we are reading, then opening will fail, and 
			// that's not good, so retry until we can open it
#if !CONSOLE
			// this "lock" will make sure that another process can't be writing to the package before we actually 
			// read from it with LoadPackage, etc below
			FArchive* ReaderLock = NULL;
			// try to open the shader cache for 
			DOUBLE StartTime = appSeconds();
			const DOUBLE ShaderRetryDelaySeconds = 15.0;

			// try until we can read the file, or until ShaderRetryDelaySeconds has passed
			while (ReaderLock == NULL && appSeconds() - StartTime < ShaderRetryDelaySeconds)
			{
				ReaderLock = GFileManager->CreateFileReader(*Filename);
				if(!ReaderLock)
				{
					// delay a bit
					appSleep(1.0f);
				}
			}
#endif

			UBOOL bSkipLoading = FALSE;
			if( TypeIndex == SC_Local && (CONSOLE || !GUseSeekFreeLoading))
			{
				// This function is being called during script compilation, which is why we need to use LOAD_FindIfFail.
				UObject::BeginLoad();
				ULinkerLoad* Linker = UObject::GetPackageLinker( NULL, *Filename, LOAD_NoWarn | LOAD_FindIfFail, NULL, NULL );
				UObject::EndLoad();
				// Skip loading the local shader cache if it was built with an old version.
				const INT MaxVersionDifference = 10;
				// Skip loading the local shader cache if the version # is less than a given threshold
				// PORT3240: retail 0x10AAD778-0x10AAD78F tests the package file version (Linker->Ver(), +0x118) against 489
				const INT MinShaderCacheVersion = VER_FIX_NULL_VERTEXFACTORYPARAMETERS;
				if( Linker && 
					((GEngineVersion - Linker->Summary.EngineVersion) > MaxVersionDifference ||
					Linker->Ver() < MinShaderCacheVersion) )
				{
					bSkipLoading = TRUE;
				}
			}

			// Skip loading the shader cache if wanted.
			if( !bSkipLoading )
			{
#if !CONSOLE
				// if we are seekfree loading and we are in here, we are a PC game which doesn't cook the shadercaches into each package, 
				// but we can't call LoadPackage normally because we are going to be inside loading Engine.u at this point, so the 
				// ResetLoaders at the end of the LoadPackage (in the seekfree case) will fail because the objects in the shader cache 
				// package won't get EndLoad called on them because we are already inside an EndLoad (for Engine.u).
				// Instead, we use LoadObject, and we will ResetLoaders on the package later in the startup process. We need to disable 
				// seekfree temporarily because LoadObject doesn't work in the seekfree case if the object isn't already loaded.
				if (GUseSeekFreeLoading)
				{
					// unset GUseSeekFreeLoading so that the LoadObject will work
					GUseSeekFreeLoading = FALSE;
					ShaderCacheRef = LoadObject<UShaderCache>(NULL, *(PackageName.GetBaseFilename() + TEXT(".CacheObject")), NULL, LOAD_NoWarn, NULL );
					GUseSeekFreeLoading = TRUE;
				}
				else
#endif
				{
					// This function is being called during script compilation, which is why we need to use LOAD_FindIfFail.
					UPackage* ShaderCachePackage = UObject::LoadPackage( NULL, *Filename, LOAD_NoWarn | LOAD_FindIfFail );
					if( ShaderCachePackage )
					{
						ShaderCacheRef = FindObject<UShaderCache>( ShaderCachePackage, TEXT("CacheObject") );
					}
				}
			}
#if !CONSOLE
			delete ReaderLock;
#endif
		}

		if(!ShaderCacheRef)
		{
			// if we didn't find the local shader cache, create it. if we don't find the refshadercache, that's okay, just leave it be
			if (TypeIndex == SC_Local || bLoadOnlyReferenceShaderCache)
			{
				// If the local shader cache couldn't be loaded, create an empty cache.
				FString LocalShaderCacheName = FString(TEXT("LocalShaderCache-")) + ShaderPlatformToText(Platform);
				ShaderCacheRef = new(UObject::CreatePackage(NULL,*LocalShaderCacheName),TEXT("CacheObject")) UShaderCache(Platform);
				ShaderCacheRef->MarkPackageDirty(FALSE);
			}
		}
		// if we found it, make sure it's loaded
		else
		{
			// if this function was inside a BeginLoad()/EndLoad(), then the LoadObject above didn't actually serialize it, this will
			ShaderCacheRef->GetLinker()->Preload(ShaderCacheRef);
		}

		if (ShaderCacheRef)
		{
			// make sure it's not GC'd
			ShaderCacheRef->AddToRoot();
		}

		GSerializingLocalShaderCache = FALSE;
	}

	// If we only loaded the reference shader cache, use it in place of the local shader cache.
	if(bLoadOnlyReferenceShaderCache)
	{
		GShaderCaches[SC_Local][Platform] = GShaderCaches[SC_Reference][Platform];
	}

	// Ensure that the global shader map contains all global shader types.
	VerifyGlobalShaders();
}

/**
 * Makes sure all global shaders are loaded and/or compiled for the passed in platform.
 *
 * @param	Platform	Platform to verify global shaders for
 */
void VerifyGlobalShaders(EShaderPlatform Platform)
{
	// Ensure local shader cache for this platform has been loaded if present.
	GetLocalShaderCache(Platform);

	// Ensure that the global shader map contains all global shader types.
	TShaderMap<FGlobalShaderType>* GlobalShaderMap = GetGlobalShaderMap(Platform);
	for(TLinkedList<FShaderType*>::TIterator ShaderTypeIt(FShaderType::GetTypeList());ShaderTypeIt;ShaderTypeIt.Next())
	{
		FGlobalShaderType* GlobalShaderType = ShaderTypeIt->GetGlobalShaderType();
		if(GlobalShaderType && GlobalShaderType->ShouldCache(Platform))
		{
			if(!GlobalShaderMap->HasShader(GlobalShaderType))
			{
				// PORT3240: retail VerifyGlobalShaders 0x10AADB90 compiles every missing global shader type (no commandlet exception)
				// Compile this global shader type.
				TArray<FString> ShaderErrors;
				FShader* Shader = GlobalShaderType->CompileShader(Platform,ShaderErrors);
				if(Shader)
				{
					// Add the new global shader instance to the global shader map.
					// This will cause FShader::AddRef to be called, which will cause BeginInitResource(Shader) to be called.
					GlobalShaderMap->AddShader(GlobalShaderType,Shader);

					// make sure the shader cache is saved out
					GetLocalShaderCache(Platform)->MarkDirty();
				}
				else
				{
					appErrorf(TEXT("Failed to compile global shader %s"), GlobalShaderType->GetName());
				}
			}
		}
	}
	GGlobalShaderMap[Platform]->InitResources(NULL, NULL);
}

/**
 * Returns the reference shader cache for the passed in platform
 *
 * @param	Platform	Platform to return reference shader cache for.
 * @return	The reference shader cache for the passed in platform
 */
UShaderCache* GetReferenceShaderCache( EShaderPlatform Platform )
{
	// make sure shader caches are loaded
	if( !GShaderCaches[SC_Local][Platform] )
	{
		LoadShaderCaches( Platform );
	}

	return GShaderCaches[SC_Reference][Platform];
}

/**
 * Returns the local shader cache for the passed in platform
 *
 * @param	Platform	Platform to return local shader cache for.
 * @return	The local shader cache for the passed in platform
 */
UShaderCache* GetLocalShaderCache( EShaderPlatform Platform )
{
	if( !GShaderCaches[SC_Local][Platform] )
	{
		LoadShaderCaches( Platform );
	}

	return GShaderCaches[SC_Local][Platform];
}

/**
 * Saves the local shader cache for the passed in platform.
 *
 * @param	Platform	Platform to save shader cache for.
 * @param	OverrideCacheFilename If non-NULL, then the shader cache will be saved to the given path
 */
void SaveLocalShaderCache(EShaderPlatform Platform, const TCHAR* OverrideCacheFilename)
{
	// PORT3240: retail 0x10AAAFE0. Only the first instance saves. The linkers of the shader caches are reset only in a commandlet
	// (in the game the local cache package stays open, so the explicit delete below fails and logs "Error deleting file ...";
	// SavePackage then writes through Save.tmp), the target file is deleted before saving, and the shader source/CRC caches are
	// flushed afterwards.
	if( GIsFirstInstance )
	{
		UShaderCache* ShaderCache = GShaderCaches[SC_Local][Platform];
		if( ShaderCache && ShaderCache->IsDirty() )
		{
			if( GIsUCC )
			{
				for( INT TypeIndex = 0; TypeIndex < SC_NumShaderCacheTypes; TypeIndex++ )
				{
					if( GShaderCaches[TypeIndex][Platform] )
					{
						UObject::ResetLoaders(GShaderCaches[TypeIndex][Platform]);
					}
				}
			}

			UPackage* ShaderCachePackage = ShaderCache->GetOutermost();
			// The shader cache isn't network serializable
			ShaderCachePackage->PackageFlags |= PKG_ServerSideOnly;

			if( OverrideCacheFilename )
			{
				GFileManager->Delete(OverrideCacheFilename, FALSE, TRUE);
				UObject::SavePackage(ShaderCachePackage, ShaderCache, 0, OverrideCacheFilename, GError, NULL, FALSE, TRUE, SAVE_None);
			}
			else
			{
				GFileManager->Delete(*GetLocalShaderCacheFilename(Platform), FALSE, TRUE);
				UObject::SavePackage(ShaderCachePackage, ShaderCache, 0, *GetLocalShaderCacheFilename(Platform), GWarn, NULL, FALSE, TRUE, SAVE_NoError);
			}

			// mark it as clean, as its been saved!
			ShaderCache->MarkClean();
			FlushShaderFileCache();
		}
	}
	else
	{
		// Only warn once.
		static UBOOL bAlreadyWarned = FALSE;
		if( !bAlreadyWarned )
		{
			bAlreadyWarned = TRUE;
			debugf( NAME_Warning, TEXT("Skipping saving the shader cache as another instance of the game is running.") );
		}
	}
}

/**
 * Saves all local shader caches.
 */
extern void SaveLocalShaderCaches()
{
	for( INT PlatformIndex=0; PlatformIndex<SP_NumPlatforms; PlatformIndex++ )
	{
		SaveLocalShaderCache( (EShaderPlatform)PlatformIndex );
	}
}

TShaderMap<FGlobalShaderType>* GetGlobalShaderMap(EShaderPlatform Platform)
{
	if(!GGlobalShaderMap[Platform])
	{
		GGlobalShaderMap[Platform] = new TShaderMap<FGlobalShaderType>();
	}
	return GGlobalShaderMap[Platform];
}

/**
 * Forces a recompile of the global shaders.
 */
void RecompileGlobalShaders()
{
	if( !GUseSeekFreeLoading )
	{
		// Flush pending accesses to the existing global shaders.
		FlushRenderingCommands();

		GetGlobalShaderMap(GRHIShaderPlatform)->Empty();

		//invalidate global bound shader states so they will be created with the new shaders the next time they are set (in SetGlobalBoundShaderState)
		// PORT3240: retail 0x10AADD20 invalidates every bound shader state in the shader type -> bound shader state map.
		{
			TArray<FGlobalBoundShaderState*> BoundShaderStates;
			FGlobalBoundShaderState::GetShaderTypeMap().GenerateValueArray(BoundShaderStates);
			for(INT Index = 0;Index < BoundShaderStates.Num();Index++)
			{
				if(BoundShaderStates(Index))
				{
					BoundShaderStates(Index)->Invalidate();
				}
			}
		}

		VerifyGlobalShaders(GRHIShaderPlatform);
	}
}

/**
 * Recompiles the specified global shader types, and flushes their bound shader states.
 */
void RecompileGlobalShaders(const TArray<FShaderType*>& OutdatedShaderTypes)
{
	if( !GUseSeekFreeLoading )
	{
		// Flush pending accesses to the existing global shaders.
		FlushRenderingCommands();

		TShaderMap<FGlobalShaderType>* GlobalShaderMap = GetGlobalShaderMap(GRHIShaderPlatform);

		for (INT TypeIndex = 0; TypeIndex < OutdatedShaderTypes.Num(); TypeIndex++)
		{
			FGlobalShaderType* CurrentGlobalShaderType = OutdatedShaderTypes(TypeIndex)->GetGlobalShaderType();
			if (CurrentGlobalShaderType)
			{
				debugf(TEXT("Flushing Global Shader %s"), CurrentGlobalShaderType->GetName());
				GlobalShaderMap->RemoveShaderType(CurrentGlobalShaderType);
				
				//invalidate global bound shader states so they will be created with the new shaders the next time they are set (in SetGlobalBoundShaderState)
				// PORT3240: retail 0x10AADF1E..0x10AADF6C invalidates the bound shader state the shader type maps to (the last one created with it).
				FGlobalBoundShaderState** BoundShaderState = FGlobalBoundShaderState::GetShaderTypeMap().Find(CurrentGlobalShaderType);
				if(BoundShaderState)
				{
					debugf(TEXT("Invalidating Bound Shader State"));
					(*BoundShaderState)->Invalidate();
				}
			}
		}

		VerifyGlobalShaders(GRHIShaderPlatform);
	}
}

/**
 * Forces a recompile of only the specified group of global shaders. 
 * Also invalidates global bound shader states so that the new shaders will be used.
 */
void RecompileGlobalShaderGroup(EShaderRecompileGroup FlushGroup)
{
	if( !GUseSeekFreeLoading )
	{
		// Flush pending accesses to the existing global shaders.
		FlushRenderingCommands();

		TShaderMap<FGlobalShaderType>* GlobalShaderMap = GetGlobalShaderMap(GRHIShaderPlatform);
		TMap<FGuid,FShader*> GlobalShaderList;
		GlobalShaderMap->GetShaderList(GlobalShaderList);
		for(TMap<FGuid,FShader*>::TIterator ShaderIt(GlobalShaderList);ShaderIt;++ShaderIt)
		{
			FShader* CurrentGlobalShader = ShaderIt.Value();
			if (CurrentGlobalShader->GetRecompileGroup() == FlushGroup)
			{
				FShaderType* CurrentShaderType = CurrentGlobalShader->GetType();
				FGlobalShaderType* CurrentGlobalShaderType = CurrentShaderType->GetGlobalShaderType();
				check(CurrentGlobalShaderType);
				debugf(TEXT("Flushing Global Shader %s"), CurrentGlobalShaderType->GetName());
				GlobalShaderMap->RemoveShaderType(CurrentGlobalShaderType);
			}
		}

		debugf(TEXT("Flushing Global Bound Shader States..."));

		//invalidate global bound shader states so they will be created with the new shaders the next time they are set (in SetGlobalBoundShaderState)
		// PORT3240: retail 0x10AAE165..0x10AAE1BA invalidates only the mapped bound shader states created with a pixel shader of this group.
		{
			TArray<FGlobalBoundShaderState*> BoundShaderStates;
			FGlobalBoundShaderState::GetShaderTypeMap().GenerateValueArray(BoundShaderStates);
			for(INT Index = 0;Index < BoundShaderStates.Num();Index++)
			{
				if(BoundShaderStates(Index) && BoundShaderStates(Index)->RecompileGroup == FlushGroup)
				{
					BoundShaderStates(Index)->Invalidate();
				}
			}
		}

		VerifyGlobalShaders(GRHIShaderPlatform);
	}
}

//
FShaderType* FindShaderTypeByName(const TCHAR* ShaderTypeName)
{
	for(TLinkedList<FShaderType*>::TIterator ShaderTypeIt(FShaderType::GetTypeList());ShaderTypeIt;ShaderTypeIt.Next())
	{
		if(!appStricmp(ShaderTypeIt->GetName(),ShaderTypeName))
		{
			return *ShaderTypeIt;
		}
	}
	return NULL;
}
