/*=============================================================================
	D3D9ShaderCompiler.cpp: D3D shader compiler implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "D3D9DrvPrivate.h"

/**
 * An implementation of the D3DX include interface to access a FShaderCompilerEnvironment.
 */
class FD3DIncludeEnvironment : public ID3DXInclude
{
public:

	STDMETHOD(Open)(D3DXINCLUDE_TYPE Type,LPCSTR Name,LPCVOID ParentData,LPCVOID* Data,UINT* Bytes)
	{
		FString Filename(ANSI_TO_TCHAR(Name));
		FString FileContents;

		FString* OverrideContents = Environment.IncludeFiles.Find(*Filename);
		if(OverrideContents)
		{
			FileContents = *OverrideContents;
		}
		// PORT3240: retail 0x110D89A2-0x110D8A73 loads an absolute include path ("X:\...") directly from disk.
		else if(Filename.Mid(1,2) == TEXT(":\\"))
		{
			if(!appLoadFileToString(FileContents, *Filename))
			{
				appErrorf(TEXT("Couldn't load shader file '%s'"),*Filename);
			}
		}
		else
		{
			FileContents = LoadShaderSourceFile(*Filename);
		}

		// Convert the file contents to ANSI.
		ANSICHAR* AnsiFileContents = new ANSICHAR[FileContents.Len() + 1];
		appStrncpyANSI( AnsiFileContents, TCHAR_TO_ANSI(*FileContents), FileContents.Len()+1 );

		// Write the result to the output parameters.
		*Data = (LPCVOID)AnsiFileContents;
		*Bytes = FileContents.Len();

		// Write out to file, if requested.
		if ( bSaveShaderIncludes )
		{
			const TCHAR* ShaderPath = TEXT("..") PATH_SEPARATOR TEXT("Engine") PATH_SEPARATOR TEXT("Shaders");
			appSaveStringToFile( FileContents, *(FString(ShaderPath) + PATH_SEPARATOR + TEXT("CompilingShader-") + Filename) );
		}
		return D3D_OK;
	}

	STDMETHOD(Close)(LPCVOID Data)
	{
		delete Data;
		return D3D_OK;
	}

	FD3DIncludeEnvironment(const FShaderCompilerEnvironment& InEnvironment,UBOOL bInSaveShaderIncludes):
		Environment(InEnvironment),
		bSaveShaderIncludes(bInSaveShaderIncludes)
	{}

private:

	FShaderCompilerEnvironment Environment;
	UBOOL bSaveShaderIncludes;
};

/**
 * TranslateCompilerFlag - translates the platform-independent compiler flags into D3DX defines
 * @param CompilerFlag - the platform-independent compiler flag to translate
 * @return DWORD - the value of the appropriate D3DX enum
 */
static DWORD TranslateCompilerFlag(ECompilerFlags CompilerFlag)
{
	switch(CompilerFlag)
	{
	case CFLAG_PreferFlowControl: return D3DXSHADER_PREFER_FLOW_CONTROL;
	case CFLAG_Debug: return D3DXSHADER_DEBUG | D3DXSHADER_SKIPOPTIMIZATION;
	case CFLAG_AvoidFlowControl: return D3DXSHADER_AVOID_FLOW_CONTROL;
	case CFLAG_SkipValidation: return D3DXSHADER_SKIPVALIDATION;
	default: return 0;
	};
}

/**
 * Uses D3DX to PreProcess a shader (resolve all #includes and #defines) and dumps it out for debugging
 */
void D3DPreProcessShader(
	const TCHAR* SourceFilename,
	const FString& SourceFile,
	const TArray<D3DXMACRO>& Macros,
	FD3DIncludeEnvironment& IncludeEnvironment,
	const TCHAR* ShaderPath
	)
{
	//enable through the debugger to start saving preprocessed shaders
	static UBOOL bSavePreProcessedShader = FALSE;

	if (bSavePreProcessedShader)
	{
		static INT ShaderNum = 0;

		TRefCountPtr<ID3DXBuffer> ShaderText;
		TRefCountPtr<ID3DXBuffer> PreProcessErrors;

		HRESULT PreProcessHR = D3DXPreprocessShader(
			TCHAR_TO_ANSI(*SourceFile),
			SourceFile.Len(),			
			&Macros(0),
			&IncludeEnvironment,
			ShaderText.GetInitReference(),
			PreProcessErrors.GetInitReference());

		if(FAILED(PreProcessHR))
		{
			warnf( NAME_Warning, TEXT("Preprocess failed for shader %s: %s"), SourceFilename, ANSI_TO_TCHAR(PreProcessErrors->GetBufferPointer()) );
		}
		else
		{
			FString OutFileName = FString::Printf(TEXT("PreProcessedShader-%i-%s.usf"), ShaderNum, SourceFilename);

			appSaveStringToFile(
				FString(ANSI_TO_TCHAR(ShaderText->GetBufferPointer())), 
				*(FString(ShaderPath) + PATH_SEPARATOR + TEXT("PreProcessed") + PATH_SEPARATOR + *OutFileName));

			ShaderNum++;
		}
	}
}

/**
 * Filters out unwanted shader compile warnings
 */
static FString D3D9FilterShaderCompileWarnings(const FString& CompileWarnings)
{
	TArray<FString> WarningArray;
	FString OutWarningString;
	CompileWarnings.ParseIntoArray(&WarningArray, TEXT("\n"), TRUE);
	
	//go through each warning line
	for (INT WarningIndex = 0; WarningIndex < WarningArray.Num(); WarningIndex++)
	{
		//currently no warnings are filtered (retail 0x110D86C0 simply concatenates the lines)
		OutWarningString += WarningArray(WarningIndex);
	}
	return OutWarningString;
}

/**
 * PORT3240: retail 0x110D8CA0 (0x110d948d / 0x110d9a2d) calls D3DXCompileShader directly (no exception wrapper, no legacy compiler flag).
 */
static HRESULT D3D9SafeCompileShader(
	LPCSTR pSrcData,
	UINT srcDataLen,
	CONST D3DXMACRO* pDefines,
	LPD3DXINCLUDE pInclude,
	LPCSTR pFunctionName,
	LPCSTR pProfile,
	DWORD Flags,
	LPD3DXBUFFER* ppShader,
	LPD3DXBUFFER* ppErrorMsgs,
	LPD3DXCONSTANTTABLE * ppConstantTable
	)
{
	return D3DXCompileShader(
		pSrcData,
		srcDataLen,
		pDefines,
		pInclude,
		pFunctionName,
		pProfile,
		Flags,
		ppShader,
		ppErrorMsgs,
		ppConstantTable
		);
}

/**
 * The D3DX/HLSL shader compiler.
 */ 
UBOOL D3D9CompileShader(
	const TCHAR* SourceFilename,
	const TCHAR* FunctionName,
	FShaderTarget Target,
	const FShaderCompilerEnvironment& Environment,
	FShaderCompilerOutput& Output,
	UBOOL bSilent = FALSE
	)
{
	TRefCountPtr<ID3DXBuffer> Shader;
	TRefCountPtr<ID3DXBuffer> Errors;
	TRefCountPtr<ID3DXConstantTable> ConstantTable;

	// Translate the input environment's definitions to D3DXMACROs.
	TArray<D3DXMACRO> Macros;
	for(TMap<FName,FString>::TConstIterator DefinitionIt(Environment.Definitions);DefinitionIt;++DefinitionIt)
	{
		FString Name = DefinitionIt.Key().ToString();
		FString Definition = DefinitionIt.Value();

		D3DXMACRO* Macro = new(Macros) D3DXMACRO;
		Macro->Name = new ANSICHAR[Name.Len() + 1];
		appStrncpyANSI( (ANSICHAR*)Macro->Name, TCHAR_TO_ANSI(*Name), Name.Len()+1 );
		Macro->Definition = new ANSICHAR[Definition.Len() + 1];
		appStrncpyANSI( (ANSICHAR*)Macro->Definition, TCHAR_TO_ANSI(*Definition), Definition.Len()+1 );
	}
	
	// set the COMPILER type
	D3DXMACRO* Macro = new(Macros) D3DXMACRO;
#define COMPILER_NAME "COMPILER_HLSL"
	Macro->Name = appStrcpyANSI(
		new ANSICHAR[strlen(COMPILER_NAME) + 1], 
		strlen(COMPILER_NAME) + 1,
		COMPILER_NAME
		);
	Macro->Definition = appStrcpyANSI(new ANSICHAR[2], 2, "1");

	// Retail defines SUPPORTS_DEPTH_TEXTURES when the device supports depth textures.
	if (GSupportsDepthTextures)
	{
		D3DXMACRO* MacroDepthTextures = new(Macros) D3DXMACRO;
		MacroDepthTextures->Name = appStrcpyANSI(new ANSICHAR[strlen("SUPPORTS_DEPTH_TEXTURES") + 1], strlen("SUPPORTS_DEPTH_TEXTURES") + 1, "SUPPORTS_DEPTH_TEXTURES");
		MacroDepthTextures->Definition = appStrcpyANSI(new ANSICHAR[2], 2, "1");
	}

	DWORD CompileFlags = 0;
	if (DEBUG_SHADERS) 
	{
		//add the debug flags
		CompileFlags |= D3DXSHADER_DEBUG | D3DXSHADER_SKIPOPTIMIZATION;
	}

	for(INT FlagIndex = 0;FlagIndex < Environment.CompilerFlags.Num();FlagIndex++)
	{
		//accumulate flags set by the shader
		CompileFlags |= TranslateCompilerFlag(Environment.CompilerFlags(FlagIndex));
	}

	UBOOL bShaderCompileFailed = FALSE;

	{
		FString SourceFile = LoadShaderSourceFile(SourceFilename);
		const TCHAR* ShaderPath = TEXT("..") PATH_SEPARATOR TEXT("Engine") PATH_SEPARATOR TEXT("Shaders");

		TCHAR ShaderProfile[32];
		//set defines and profiles for the appropriate shader paths
		if (Target.Platform == SP_PCD3D_SM3)
		{
			if (Target.Frequency == SF_Pixel)
			{
				appStrcpy(ShaderProfile, TEXT("ps_3_0"));
			}
			else
			{
				appStrcpy(ShaderProfile, TEXT("vs_3_0"));
			}
		}
		else if (Target.Platform == SP_PCD3D_SM2)
		{
			if (Target.Frequency == SF_Pixel)
			{
				appStrcpy(ShaderProfile, TEXT("ps_2_0"));
			}
			else
			{
				appStrcpy(ShaderProfile, TEXT("vs_2_0"));
			}
			
			// Set SM2_PROFILE, which indicates that we are compiling for sm2.  
			// This is needed to work around some HLSL compiler bugs with this profile.
			D3DXMACRO* MacroSM2Profile = new(Macros) D3DXMACRO;
			MacroSM2Profile->Name = appStrcpyANSI(
				new ANSICHAR[strlen("SM2_PROFILE") + 1], 
				strlen("SM2_PROFILE") + 1,
				"SM2_PROFILE"
				);
			MacroSM2Profile->Definition = appStrcpyANSI(new ANSICHAR[2], 2, "1");
		}

		// Terminate the Macros list.
		D3DXMACRO* TerminatorMacro = new(Macros) D3DXMACRO;
		TerminatorMacro->Name = NULL;
		TerminatorMacro->Definition = NULL;

		//temporarily turn off d3dx debug messages, since we will log them if there is an error
		//this means warnings will be suppressed unless there was a compile error
		D3DXDebugMute(TRUE);

		FD3DIncludeEnvironment IncludeEnvironment(Environment,FALSE);
		FD3DIncludeEnvironment DumpShadersIncludeEnvironment(Environment,TRUE);

		HRESULT Result = D3D9SafeCompileShader(
			TCHAR_TO_ANSI(*SourceFile),
			SourceFile.Len(),			
			&Macros(0),
			&IncludeEnvironment,
			TCHAR_TO_ANSI(FunctionName),
			TCHAR_TO_ANSI(ShaderProfile),
			CompileFlags,
			Shader.GetInitReference(),
			Errors.GetInitReference(),
			ConstantTable.GetInitReference()
			);

		//restore d3dx debug messages
		D3DXDebugMute(FALSE);

		if(FAILED(Result))
		{
			// Copy the error text to the output.
			FString FilteredWarnings;
			void* ErrorBuffer = Errors ? Errors->GetBufferPointer() : NULL;
			if (ErrorBuffer)
			{
				FilteredWarnings = D3D9FilterShaderCompileWarnings(ANSI_TO_TCHAR(ErrorBuffer));
			}
			FString* ErrorString = new(Output.Errors) FString(FilteredWarnings);

			if (!bSilent)
			{
				// Log the compilation error.
				warnf( NAME_Warning, TEXT("Shader compile error: %s"), **ErrorString );

				// Write out everything to file.
				appSaveStringToFile( SourceFile, *(FString(ShaderPath) + PATH_SEPARATOR + TEXT("CompilingShader-") + SourceFilename + TEXT(".usf")) );
				D3D9SafeCompileShader(
					TCHAR_TO_ANSI(*SourceFile),
					SourceFile.Len(),			
					&Macros(0),
					&DumpShadersIncludeEnvironment,
					TCHAR_TO_ANSI(FunctionName),
					TCHAR_TO_ANSI(ShaderProfile),
					CompileFlags,
					Shader.GetInitReference(),
					Errors.GetInitReference(),
					ConstantTable.GetInitReference()
					);
			}

			bShaderCompileFailed = TRUE;
		}
		else
		{
			// The shader compiled successfully, break out of the retry loop.
			bShaderCompileFailed = FALSE;
		}

		//allow dumping the preprocessed shader
		D3DPreProcessShader(SourceFilename, SourceFile, Macros, DumpShadersIncludeEnvironment, ShaderPath);
	}

	// Free temporary strings allocated for the macros.
	for(INT MacroIndex = 0;MacroIndex < Macros.Num();MacroIndex++)
	{
		delete Macros(MacroIndex).Name;
		delete Macros(MacroIndex).Definition;
	}

	// if the shader failed to compile we need to tell the caller that Compiling the shader failed
	if( bShaderCompileFailed == TRUE )
	{
		return FALSE;
	}


	UINT NumShaderBytes = Shader->GetBufferSize();
	Output.Code.Empty(NumShaderBytes);
	Output.Code.Add(NumShaderBytes);
	appMemcpy(&Output.Code(0),Shader->GetBufferPointer(),NumShaderBytes);

	// Read the constant table description.
	D3DXCONSTANTTABLE_DESC	Desc;
	VERIFYD3DRESULT(ConstantTable->GetDesc(&Desc));

	// Map each constant in the table.
	for(UINT ConstantIndex = 0;ConstantIndex < Desc.Constants;ConstantIndex++)
	{
		// Read the constant description.
		D3DXCONSTANT_DESC ConstantDesc;
		UINT NumConstants = 1;
		VERIFYD3DRESULT(ConstantTable->GetConstantDesc(ConstantTable->GetConstant(NULL,ConstantIndex),&ConstantDesc,&NumConstants));

		const UBOOL bIsSampler = ConstantDesc.RegisterSet == D3DXRS_SAMPLER;
		const UBOOL bIsBoolean = ConstantDesc.RegisterSet == D3DXRS_BOOL;
		if(bIsSampler)
		{
			Output.ParameterMap.AddParameterAllocation(
				ANSI_TO_TCHAR(ConstantDesc.Name),
				0,
				ConstantDesc.RegisterIndex,
				ConstantDesc.RegisterCount,
				ConstantDesc.RegisterIndex,
				ConstantDesc.RegisterIndex,	// PORT3240: retail 0x110D9DAB keeps {RegisterIndex, RegisterCount} (ShaderCompiler.h GetCRC)
				ConstantDesc.RegisterCount
				);
		}
		else if(bIsBoolean)
		{
			Output.ParameterMap.AddParameterAllocation(
				ANSI_TO_TCHAR(ConstantDesc.Name),
				0,
				ConstantDesc.RegisterIndex * sizeof(FLOAT) * 4,	// PORT3240: bool params are kept in bytes like float ones (Switch divides by 16)
				ConstantDesc.RegisterCount * sizeof(FLOAT) * 4,
				0,
				ConstantDesc.RegisterIndex,	// PORT3240: retail 0x110D9DAB
				ConstantDesc.RegisterCount
				);
		}
		else
		{
			Output.ParameterMap.AddParameterAllocation(
				ANSI_TO_TCHAR(ConstantDesc.Name),
				0,
				ConstantDesc.RegisterIndex * sizeof(FLOAT) * 4,
				ConstantDesc.RegisterCount * sizeof(FLOAT) * 4,
				0,
				ConstantDesc.RegisterIndex,	// PORT3240: retail 0x110D9DAB
				ConstantDesc.RegisterCount
				);
		}
	}

	// Pass the target through to the output.
	Output.Target = Target;

	// Disassemble the shader to determine the instruction count.
	TRefCountPtr<ID3DXBuffer> DisassemblyBuffer;
	VERIFYD3DRESULT(D3DXDisassembleShader((DWORD*)Shader->GetBufferPointer(),FALSE,NULL,DisassemblyBuffer.GetInitReference()));

	// Extract the instruction count from the disassembly text.
	Parse(
		ANSI_TO_TCHAR((ANSICHAR*)DisassemblyBuffer->GetBufferPointer()),
		TEXT("// approximately "),
		(DWORD&)Output.NumInstructions
		);

	return TRUE;
}
