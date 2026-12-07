/*=============================================================================
	ShaderCompiler.h: Platform independent shader compilation definitions.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

enum EShaderFrequency
{
	SF_Vertex			= 0,
	SF_Pixel			= 1,

	SF_NumBits			= 1
};

/** @warning: update ShaderPlatformToText and GetMaterialPlatform when the below changes */
enum EShaderPlatform
{
	SP_PCD3D_SM3		= 0,
	SP_PS3				= 1,
	SP_XBOXD3D			= 2,
	SP_PCD3D_SM2		= 3,
	SP_PCD3D_SM4		= 4,

	SP_NumPlatforms		= 5,
	SP_NumBits			= 3,
};

/**
 * Checks whether a shader platform supports hardware blending with FP render targets.
 * @param Platform - The shader platform to check.
 * @return TRUE if the platform supports hardware blending with FP render targets.
 */
extern UBOOL CanBlendWithFPRenderTarget(UINT Platform);

/**
 * Checks whether a shader platform supports the VFACE register.  If it doesn't support
 * it, two-sided lit materials need to be rendered twice.
 * @return TRUE if the platform supports the VFACE register.
 */
extern UBOOL CanAccessFacingRegister(UINT Platform);

/**
 * Converts shader platform to human readable string. 
 *
 * @param ShaderPlatform	Shader platform enum
 * @return text representation of enum
 */
extern const TCHAR* ShaderPlatformToText( EShaderPlatform ShaderPlatform );

/**
 * Material shader platforms represent the different versions of FMaterialResources 
 * that will have to be stored for a single UMaterial.  Note that multiple shader platforms 
 * can map to a single material platform.
 */
enum EMaterialShaderPlatform
{
	MSP_BASE				=0,
	MSP_SM3                 =0,
	MSP_SM2                 =1,
	MSP_MAX                 =2
};

/** The current material platform that corresponds to GRHIShaderPlatform */
extern EMaterialShaderPlatform GCurrentMaterialPlatform;

/**
 * Gets the material platform matching the input shader platform
 */
FORCEINLINE EMaterialShaderPlatform GetMaterialPlatform(EShaderPlatform ShaderPlatform)
{
	//MaterialPlatformTable needs to be updated if SP_NumPlatforms changes
	checkSlow(SP_NumPlatforms == 5);
	static const EMaterialShaderPlatform MaterialPlatformTable[] = { MSP_SM3, MSP_SM3, MSP_SM3, MSP_SM2, MSP_SM3 };
	checkSlow(ShaderPlatform >= 0 && ShaderPlatform < SP_NumPlatforms);
	return MaterialPlatformTable[ShaderPlatform];
}

struct FShaderTarget
{
	BITFIELD Frequency : SF_NumBits;
	BITFIELD Platform : SP_NumBits;
};

enum ECompilerFlags
{
	CFLAG_PreferFlowControl = 0,
	CFLAG_Debug = 1,
	CFLAG_AvoidFlowControl = 2,
	/** Disable shader validation */
	CFLAG_SkipValidation
};

/**
 * A map of shader parameter names to registers allocated to that parameter.
 */
class FShaderParameterMap
{
public:
	UBOOL FindParameterAllocation(const TCHAR* ParameterName,WORD& OutBufferIndex,WORD& OutBaseIndex,WORD& OutSize,WORD& OutSamplerIndex) const;
	void AddParameterAllocation(const TCHAR* ParameterName,WORD BufferIndex,WORD BaseIndex,WORD Size,WORD SamplerIndex);
	/**
	 * PORT3240: as above, plus the value the retail parameter map holds (retail 0x10AA9220: one DWORD {WORD RegisterIndex; WORD RegisterCount}
	 * straight from the D3DX constant table, 0x110D9DAB), which is what GetCRC hashes.
	 */
	void AddParameterAllocation(const TCHAR* ParameterName,WORD BufferIndex,WORD BaseIndex,WORD Size,WORD SamplerIndex,WORD RetailRegisterIndex,WORD RetailRegisterCount);

	/**
	 * PORT3240: retail 0x10AA2F40 (FShaderKey::ParameterMapCRC, compared by FShaderType::FindShaderByOutput 0x10AA7DD0): XOR over the parameters of
	 * appStrCrc(Name) ^ appMemCrc(&Value,4), Value being the retail 4 byte allocation {RegisterIndex, RegisterCount} in register units. This tree keeps
	 * 8 byte allocations in bytes (BaseIndex * 16) for its RHI, and CRCing those gave every shader compiled here a CRC no retail cache shader has, so
	 * identical compiled code never matched the shaders loaded from the cache (new shader + new GUID per material instead of the shared one: the
	 * local shader cache lost 15 shared vertex shaders on every save of ours, 190 -> 175).
	 */
	DWORD GetCRC() const
	{
		DWORD ParamterCRC = 0;
		for(TMap<FString,FParameterAllocation>::TConstIterator ParameterIt(ParameterMap);ParameterIt;++ParameterIt)
		{
			const FString& ParamName = ParameterIt.Key();
			const FParameterAllocation& ParamValue = ParameterIt.Value();
			ParamterCRC ^= appStrCrc(*ParamName) ^ appMemCrc(&ParamValue.RetailValue,sizeof(ParamValue.RetailValue));
		}
		return ParamterCRC;
	}
private:
	struct FParameterAllocation
	{
		WORD BufferIndex;
		WORD BaseIndex;
		WORD Size;
		WORD SamplerIndex;
		/** PORT3240: the retail allocation (register units), only used for GetCRC. */
		struct FRetailValue
		{
			WORD RegisterIndex;
			WORD RegisterCount;
		} RetailValue;
	};
	TMap<FString,FParameterAllocation> ParameterMap;
};

/**
 * The environment used to compile a shader.
 */
struct FShaderCompilerEnvironment
{
	TMap<FString,FString> IncludeFiles;
	TMap<FName,FString> Definitions;
	TArray<ECompilerFlags> CompilerFlags;
};

/**
 * The output of the shader compiler.
 */
struct FShaderCompilerOutput
{
	FShaderCompilerOutput() :
		NumInstructions(0)
	{}

	FShaderParameterMap ParameterMap;
	TArray<FString> Errors;
	FShaderTarget Target;
	TArray<BYTE> Code;
	UINT NumInstructions;
};

/**
 * Loads the shader file with the given name.
 * @return The contents of the shader file.
 */
extern FString LoadShaderSourceFile(const TCHAR* Filename);

/**
* Populates IncludeFilenames with the include filenames from FileContents
*/
extern void GetShaderIncludes(const FString& FileContents, TArray<FString> &IncludeFilenames);

/**
 * Compiles a shader by invoking the platform-specific shader compiler for the given platform.
 */
extern UBOOL CompileShader(
	const TCHAR* SourceFilename,
	const TCHAR* FunctionName,
	FShaderTarget Target,
	const FShaderCompilerEnvironment& Environment,
	FShaderCompilerOutput& Output,
	UBOOL bSilent
	);

/** The shader precompilers for each platform.  These are only set during the console shader compilation while cooking or in the PrecompileShaders commandlet. */
extern class FConsoleShaderPrecompiler* GConsoleShaderPrecompilers[SP_NumPlatforms];

enum EShaderCompilingStats
{
	STAT_ShaderCompiling_MaterialShaders = STAT_ShaderCompilingFirstStat,
	STAT_ShaderCompiling_GlobalShaders,
	STAT_ShaderCompiling_RHI,
	STAT_ShaderCompiling_LoadingShaderFiles,
	STAT_ShaderCompiling_CRCingShaderFiles,
	STAT_ShaderCompiling_HLSLTranslation,
	STAT_ShaderCompiling_NumTotalMaterialShaders,
	STAT_ShaderCompiling_NumSpecialMaterialShaders,
	STAT_ShaderCompiling_NumTerrainMaterialShaders,
	STAT_ShaderCompiling_NumDecalMaterialShaders,
	STAT_ShaderCompiling_NumParticleMaterialShaders,
	STAT_ShaderCompiling_NumSkinnedMaterialShaders,
	STAT_ShaderCompiling_NumLitMaterialShaders,
	STAT_ShaderCompiling_NumUnlitMaterialShaders,
	STAT_ShaderCompiling_NumTransparentMaterialShaders,
	STAT_ShaderCompiling_NumOpaqueMaterialShaders,
	STAT_ShaderCompiling_NumMaskedMaterialShaders,
	// PORT3240: retail 0x11C720EA, id 2817 (STAT_ShaderCompilingFirstStat + 17)
	STAT_ShaderCompiling_NumShadersWithResourcesInitialized
};
