/*=============================================================================
	ShaderManager.h: Shader manager definitions.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

// Forward declarations.
class FShaderType;

extern EShaderPlatform GRHIShaderPlatform;

/** The minimum package version which stores valid compiled shaders.  This can be used to force a recompile of all shaders. */
#define VER_MIN_SHADER	VER_D3D10_MERGE

/** Same as VER_MIN_SHADER, but for the licensee package version. */
#define LICENSEE_VER_MIN_SHADER	VER_FIXED_SM3_MOTION_BLUR_EFFECT

/** Controls discarding of shaders whose source .usf file has changed since the shader was compiled. */
extern UBOOL GAutoReloadChangedShaders;

/** A shader parameter's register binding. */
class FShaderParameter
{
public:
	FShaderParameter(): NumBytes(0) {}
	void Bind(const FShaderParameterMap& ParameterMap,const TCHAR* ParameterName,UBOOL bIsOptional = FALSE);
	friend FArchive& operator<<(FArchive& Ar,FShaderParameter& P);
	UBOOL IsBound() const { return NumBytes > 0; }
	UINT GetBufferIndex() const { return BufferIndex; }
	UINT GetBaseIndex() const { return BaseIndex; }
	UINT GetNumBytes() const { return NumBytes; }
	/** PORT3240: retail keeps the parameter size in shader registers (this tree keeps bytes = registers * 16) */
	UINT GetNumRegisters() const { return NumBytes / 16; }
private:
	WORD BufferIndex;
	WORD BaseIndex;
	WORD NumBytes;
};

/** A shader resource binding (just textures for now). */
class FShaderResourceParameter
{
public:
	FShaderResourceParameter(): NumResources(0) {}
	void Bind(const FShaderParameterMap& ParameterMap,const TCHAR* ParameterName,UBOOL bIsOptional = FALSE);
	friend FArchive& operator<<(FArchive& Ar,FShaderResourceParameter& P);
	UBOOL IsBound() const { return NumResources > 0; }
	UINT GetBaseIndex() const { return BaseIndex; }
	UINT GetNumResources() const { return NumResources; }
	UINT GetSamplerIndex() const { return SamplerIndex; }
private:
	WORD BaseIndex;
	WORD NumResources;
	WORD SamplerIndex;
};

/**
 * Sets the value of a vertex shader parameter.
 * A template parameter specified the type of the parameter value.
 */
template<class ParameterType>
void SetVertexShaderValue(
	FVertexShaderRHIParamRef VertexShader,
	const FShaderParameter& Parameter,
	const ParameterType& Value,
	UINT ElementIndex = 0
	)
{
	// PORT3240: retail ShaderManager.h:91 assertion (0x10EBED70 / 0x10EBEEA0)
	const UINT NumRegistersPerElement = Align(sizeof(ParameterType),GShaderArrayElementAlignBytes) / 16;
	if(Parameter.IsBound())
	{
		check((ElementIndex + 1) * NumRegistersPerElement <= Parameter.GetNumRegisters());
	}
	if(Parameter.GetNumBytes() > ElementIndex * Align(sizeof(ParameterType),GShaderArrayElementAlignBytes))
	{
		if(sizeof(ParameterType) == sizeof(FLOAT))
		{
			// PORT3240: the exe splats scalar values over all four components of the register (SetShaderValue(float) 0x10EBA420)
			FLOAT Scalar;
			appMemcpy(&Scalar,&Value,sizeof(FLOAT));
			const FLOAT Splat[4] = { Scalar, Scalar, Scalar, Scalar };
			RHISetVertexShaderParameter(
				VertexShader,
				Parameter.GetBufferIndex(),
				Parameter.GetBaseIndex() + ElementIndex * Align(sizeof(ParameterType),GShaderArrayElementAlignBytes),
				Min(sizeof(Splat),Parameter.GetNumBytes() - ElementIndex * sizeof(ParameterType)),
				Splat
				);
		}
		else
		{
		RHISetVertexShaderParameter(
			VertexShader,
			Parameter.GetBufferIndex(),
			Parameter.GetBaseIndex() + ElementIndex * Align(sizeof(ParameterType),GShaderArrayElementAlignBytes),
			Min(sizeof(ParameterType),Parameter.GetNumBytes() - ElementIndex * sizeof(ParameterType)),
			&Value
			);
		}
	}
}

/**
 * Sets the value of a pixel shader parameter.
 * A template parameter specified the type of the parameter value.
 */
template<class ParameterType>
void SetPixelShaderValue(
	FPixelShaderRHIParamRef PixelShader,
	const FShaderParameter& Parameter,
	const ParameterType& Value,
	UINT ElementIndex = 0
	)
{
	// PORT3240: retail ShaderManager.h:91 assertion (0x10EBED70 / 0x10EBEEA0)
	const UINT NumRegistersPerElement = Align(sizeof(ParameterType),GShaderArrayElementAlignBytes) / 16;
	if(Parameter.IsBound())
	{
		check((ElementIndex + 1) * NumRegistersPerElement <= Parameter.GetNumRegisters());
	}
	if(Parameter.GetNumBytes() > ElementIndex * Align(sizeof(ParameterType),GShaderArrayElementAlignBytes))
	{
		if(sizeof(ParameterType) == sizeof(FLOAT))
		{
			// PORT3240: the exe splats scalar values over all four components of the register (SetShaderValue(float) 0x10EBA420)
			FLOAT Scalar;
			appMemcpy(&Scalar,&Value,sizeof(FLOAT));
			const FLOAT Splat[4] = { Scalar, Scalar, Scalar, Scalar };
			RHISetPixelShaderParameter(
				PixelShader,
				Parameter.GetBufferIndex(),
				Parameter.GetBaseIndex() + ElementIndex * Align(sizeof(ParameterType),GShaderArrayElementAlignBytes),
				Min(sizeof(Splat),Parameter.GetNumBytes() - ElementIndex * sizeof(ParameterType)),
				Splat
				);
		}
		else
		{
		RHISetPixelShaderParameter(
			PixelShader,
			Parameter.GetBufferIndex(),
			Parameter.GetBaseIndex() + ElementIndex * Align(sizeof(ParameterType),GShaderArrayElementAlignBytes),
			Min(sizeof(ParameterType),Parameter.GetNumBytes() - ElementIndex * sizeof(ParameterType)),
			&Value
			);
		}
	}
}

/**
 * PORT3240: matrices. Retail sets min(registers, 4) registers of a matrix parameter directly, with no size assertion
 * (inlined in e.g. FLocalVertexFactoryShaderParameters::SetLocalTransforms 0x11086E00: LocalToWorld).
 */
template<>
inline void SetVertexShaderValue<FMatrix>(FVertexShaderRHIParamRef VertexShader, const FShaderParameter& Parameter, const FMatrix& Value, UINT ElementIndex)
{
	if(Parameter.IsBound())
	{
		RHISetVertexShaderParameter(VertexShader, Parameter.GetBufferIndex(), Parameter.GetBaseIndex() + ElementIndex * sizeof(FMatrix), Min<UINT>(Parameter.GetNumBytes(), sizeof(FMatrix)), &Value);
	}
}
template<>
inline void SetPixelShaderValue<FMatrix>(FPixelShaderRHIParamRef PixelShader, const FShaderParameter& Parameter, const FMatrix& Value, UINT ElementIndex)
{
	if(Parameter.IsBound())
	{
		RHISetPixelShaderParameter(PixelShader, Parameter.GetBufferIndex(), Parameter.GetBaseIndex() + ElementIndex * sizeof(FMatrix), Min<UINT>(Parameter.GetNumBytes(), sizeof(FMatrix)), &Value);
	}
}

/**
 * Sets the value of a vertex shader parameter array.
 * A template parameter specified the type of the parameter value.
 */
template<class ParameterType>
void SetVertexShaderValues(
	FVertexShaderRHIParamRef VertexShader,
	const FShaderParameter& Parameter,
	const ParameterType* Values,
	UINT NumElements,
	UINT BaseElementIndex = 0
	)
{
	// PORT3240: retail ShaderManager.h:167 assertion (0x10EBEE00 / 0x10ECFCB0)
	const UINT NumRegistersPerElement = Align(sizeof(ParameterType),GShaderArrayElementAlignBytes) / 16;
	if(Parameter.IsBound())
	{
		check((BaseElementIndex + NumElements) * NumRegistersPerElement <= Parameter.GetNumRegisters());
	}
	if(Parameter.GetNumBytes() > BaseElementIndex * Align(sizeof(ParameterType),GShaderArrayElementAlignBytes))
	{
		RHISetVertexShaderParameter(
			VertexShader,
			Parameter.GetBufferIndex(),
			Parameter.GetBaseIndex() + BaseElementIndex * Align(sizeof(ParameterType),GShaderArrayElementAlignBytes),
			Min(NumElements * sizeof(ParameterType),Parameter.GetNumBytes() - BaseElementIndex * sizeof(ParameterType)),
			Values
			);
	}
}

/**
 * Sets the value of a pixel shader parameter array.
 * A template parameter specified the type of the parameter value.
 */
template<class ParameterType>
void SetPixelShaderValues(
	FPixelShaderRHIParamRef PixelShader,
	const FShaderParameter& Parameter,
	const ParameterType* Values,
	UINT NumElements,
	UINT BaseElementIndex = 0
	)
{
	// PORT3240: retail ShaderManager.h:167 assertion (0x10EBEE00 / 0x10ECFCB0)
	const UINT NumRegistersPerElement = Align(sizeof(ParameterType),GShaderArrayElementAlignBytes) / 16;
	if(Parameter.IsBound())
	{
		check((BaseElementIndex + NumElements) * NumRegistersPerElement <= Parameter.GetNumRegisters());
	}
	if(Parameter.GetNumBytes() > BaseElementIndex * Align(sizeof(ParameterType),GShaderArrayElementAlignBytes))
	{
		RHISetPixelShaderParameter(
			PixelShader,
			Parameter.GetBufferIndex(),
			Parameter.GetBaseIndex() + BaseElementIndex * Align(sizeof(ParameterType),GShaderArrayElementAlignBytes),
			Min(NumElements * sizeof(ParameterType),Parameter.GetNumBytes() - BaseElementIndex * sizeof(ParameterType)),
			Values
			);
	}
}

/**
 * Sets the value of a shader texture parameter.
 */
FORCEINLINE void SetTextureParameter(
	FPixelShaderRHIParamRef PixelShader,
	const FShaderResourceParameter& Parameter,
	const FTexture* Texture,
	UINT ElementIndex = 0
	)
{
	if(Parameter.IsBound())
	{
		check(ElementIndex < Parameter.GetNumResources());
		Texture->LastRenderTime = GCurrentTime;
		// PORT3240: retail's RHISetSamplerState has one index and takes the texture's sRGB bit (exe 0x110D1E00).
		RHISetSamplerState(
			PixelShader,
			Parameter.GetBaseIndex() + ElementIndex,
			Texture->SamplerStateRHI,
			Texture->TextureRHI,
			Texture->bSRGB
			);
	}
}

/**
 * Sets the value of a shader texture parameter.
 */
FORCEINLINE void SetTextureParameter(
	FPixelShaderRHIParamRef PixelShader,
	const FShaderResourceParameter& Parameter,
	FSamplerStateRHIParamRef SamplerStateRHI,
	FTextureRHIParamRef TextureRHI,
	UINT ElementIndex = 0,
	UBOOL bSRGB = FALSE		// PORT3240: retail passes the sRGB bit of the texture reference (set when the texture is created with TexCreate_SRGB)
	)
{
	if(Parameter.IsBound())
	{
		check(ElementIndex < Parameter.GetNumResources());
		RHISetSamplerState(
			PixelShader,
			Parameter.GetBaseIndex() + ElementIndex,
			SamplerStateRHI,
			TextureRHI,
			bSRGB
			);
	}
}

/**
* Sets the value of a vertex shader boolean parameter.
*/
inline void SetVertexShaderSwitch(
								 FVertexShaderRHIParamRef VertexShader,
								 const FShaderParameter& Parameter,
								 BOOL Value
								 )
{
	if(Parameter.IsBound())
	{
		RHISetVertexShaderParameterB(VertexShader,Parameter.GetBufferIndex(),Parameter.GetBaseIndex() / 16,Value);	// PORT3240: params hold bytes (register*16)
	}
}

/**
* Sets the value of a pixel shader boolean parameter.
*/
inline void SetPixelShaderSwitch(
								FPixelShaderRHIParamRef PixelShader,
								const FShaderParameter& Parameter,
								BOOL Value
								)
{
	if(Parameter.IsBound())
	{
		RHISetPixelShaderParameterB(PixelShader,Parameter.GetBufferIndex(),Parameter.GetBaseIndex() / 16,Value);	// PORT3240: params hold bytes (register*16)
	}
}

/**
 *	Shader recompile groups are used to minimize shader iteration time. 
 *  Shaders return their group from their GetRecompileGroup() member function.
 *  Currently only global shaders make use of these groups.
 */
enum EShaderRecompileGroup
{
	SRG_GLOBAL_MISC_SHADOW,
	SRG_GLOBAL_BPCF_SHADOW_LOW,
	SRG_GLOBAL_BPCF_SHADOW_MEDIUM_HIGH,
	SRG_GLOBAL_MISC,
	SRG_MISC
};

class FShaderKey
{
public:
	FShaderKey() : 
		ParameterMapCRC(0)
	{}

	FShaderKey(const TArray<BYTE>& InCode, const FShaderParameterMap& InParameterMap) : 
		Code(InCode)
	{
		ParameterMapCRC = InParameterMap.GetCRC();
	}

	TArray<BYTE> Code;
	DWORD ParameterMapCRC;
	// PORT3240: the exe's FShaderKey is {Code, ParameterMapCRC} only (16 bytes: FShader::Serialize 0x10AA94A0 reads the CRC of the parameter map, the code CRC
	// is always recomputed on demand), which leaves FShader +0x54 for NumResourceInitRefs.
};

class FMaterial;
class FVertexFactoryType;

/**
 * A compiled shader and its parameter bindings.
 */
class FShader : public FRenderResource, public FDeferredCleanupInterface
{
	friend class FShaderType;
	friend class FShaderPrecacher;

public:

	struct CompiledShaderInitializerType
	{
		FShaderType* Type;
		FShaderTarget Target;
		const TArray<BYTE>& Code;
		const FShaderParameterMap& ParameterMap;
		UINT NumInstructions;
		CompiledShaderInitializerType(
			FShaderType* InType,
			const FShaderCompilerOutput& CompilerOutput
			):
			Type(InType),
			Target(CompilerOutput.Target),
			Code(CompilerOutput.Code),
			ParameterMap(CompilerOutput.ParameterMap),
			NumInstructions(CompilerOutput.NumInstructions)
		{}
	};

	FShader();
	FShader(const CompiledShaderInitializerType& Initializer);
	virtual ~FShader();

	/**
	 * Can be overridden by FShader subclasses to modify their compile environment just before compilation occurs.
	 */
	static void ModifyCompilationEnvironment(FShaderCompilerEnvironment& OutEnvironment) {}

	// Serializer.
	virtual UBOOL Serialize(FArchive& Ar);

	// FRenderResource interface.
	virtual void InitRHI();
	virtual void ReleaseRHI();

	// Reference counting.
	void AddRef();
	void Release();
	virtual void FinishCleanup();

	/** PORT3240: platform of the shader target (retail reads it from the packed target bits, FShader +40) */
	EShaderPlatform GetTargetPlatform() const { return (EShaderPlatform)Target.Platform; }

	/**
	* @return the shader's vertex shader
	*/
	const FVertexShaderRHIRef& GetVertexShader();
	/**
	* @return the shader's vertex shader
	*/
	const FPixelShaderRHIRef& GetPixelShader();
	/**
	* @return TRUE is RHI shaders were created for this shader
	*/
	BOOL HasValidRHIShaders() const;

	/**
	* @return the shader's recompile group
	*/
	virtual EShaderRecompileGroup GetRecompileGroup() const
	{
		return SRG_MISC;
	}

	/**
	 * PORT3240: vtable slot 10 in the exe (default 0x10AA3AE0 returns TRUE, overridden by many shaders): called by TShaderMap::InitResources
	 * (exe 0x10AA1C80 / 0x10F9A0F0 / 0x10F9A180) for every shader of a shader map, and its result becomes the bBeginInit argument of AddResourceInitRef.
	 * @param Material - the material the shader map is initialized for (NULL for the global shader map)
	 * @param VertexFactoryType - the vertex factory type of the mesh shader map (NULL for material and global shader maps)
	 */
	virtual UBOOL ShouldInitResources(const FMaterial* Material, FVertexFactoryType* VertexFactoryType)
	{
		return TRUE;
	}

	/**
	 * PORT3240 (exe 0x10A9CDE0): adds a reference to the shader's resource initialization; the first one begins the initialization of the RHI
	 * resource, unless -InitShadersOnDemand (GInitShadersOnDemand) postpones it to the first GetVertexShader/GetPixelShader.
	 */
	void AddResourceInitRef(UBOOL bBeginInit);

	/** PORT3240 (exe 0x10A9CE10): removes a reference to the resource initialization; the last one begins the release of the RHI resource. */
	void ReleaseResourceInitRef();

	// Accessors.
	const FGuid& GetId() const { return Id; }
	FShaderType* GetType() const { return Type; }
	const TArray<BYTE>& GetCode() const { return Key.Code; }
	const FShaderKey& GetKey() const { return Key; }
	DWORD GetCodeCRC() const { return appMemCrc( Key.Code.GetData(), Key.Code.Num() ); }
	UINT GetNumInstructions() const { return NumInstructions; }

	/**
	 * Serializes a shader reference by GUID.
	 */
	friend FArchive& operator<<(FArchive& Ar,FShader*& Ref);

private:
	// PORT3240: retail 0x10AA9390 / 0x10AA3A10 - no static global shader list (stock debug-only list removed).

	/** Shader source code */
	FShaderKey Key;

	/** Shader target machine */
	FShaderTarget Target;

	/** RHI vertex shader resource */
	FVertexShaderRHIRef VertexShader;

	/** RHI pixel shader resource */
	FPixelShaderRHIRef PixelShader;

	/** The shader type. */
	FShaderType* Type;

	/** A unique identifier for the shader. */
	FGuid Id;

	/** The number of references to this shader. */
	mutable UINT NumRefs;

	/** The reference from the shader code map to this shader. */
	FShader** CodeMapRef;

	/** The number of instructions the shader takes to execute. */
	UINT NumInstructions;

	/** PORT3240: exe FShader +0x54, the number of shader map initializations (TShaderMap::InitResources) this shader's RHI resource is initialized for. */
	INT NumResourceInitRefs;
};

/**
 * An object which is used to serialize/deserialize, compile, and cache a particular shader class.
 */
class FShaderType
{
public:

	typedef class FShader* (*ConstructSerializedType)();
	typedef void (*ModifyCompilationEnvironmentType)(FShaderCompilerEnvironment&);

	/**
	* @return The global shader factory list.
	*/
	static TLinkedList<FShaderType*>*& GetTypeList();

	/**
	* @return The global shader name to type map
	*/
	static TMap<FName, FShaderType*>& GetNameToTypeMap();

	/**
	* Gets a list of FShaderTypes whose source file no longer matches what that type was compiled with
	*/
	static void GetOutdatedTypes(TArray<FShaderType*>& OutdatedShaderTypes);

	/**
	 * Minimal initialization constructor.
	 */
	FShaderType(
		const TCHAR* InName,
		const TCHAR* InSourceFilename,
		const TCHAR* InFunctionName,
		DWORD InFrequency,
		INT InMinPackageVersion,
		INT InMinLicenseePackageVersion,
		ConstructSerializedType InConstructSerializedRef,
		ModifyCompilationEnvironmentType InModifyCompilationEnvironmentRef
		):
		Name(InName),
		SourceFilename(InSourceFilename),
		FunctionName(InFunctionName),
		Frequency(InFrequency),
		MinPackageVersion(InMinPackageVersion),
		MinLicenseePackageVersion(InMinLicenseePackageVersion),
		ConstructSerializedRef(InConstructSerializedRef),
		ModifyCompilationEnvironmentRef(InModifyCompilationEnvironmentRef)
	{
		//make sure the name is shorter than the maximum serializable length
		check(appStrlen(InName) < NAME_SIZE);

		// register this shader type
		(new TLinkedList<FShaderType*>(this))->Link(GetTypeList());
		GetNameToTypeMap().Set(FName(InName), this);

		// Assign the vertex factory type the next unassigned hash index.
		static DWORD NextHashIndex = 0;
		HashIndex = NextHashIndex++;
	}

	/**
	 * Registers a shader for lookup by ID or code.
	 */
	void RegisterShader(FShader* Shader);

	/**
	 * Removes a shader from the ID and code lookup maps.
	 */
	void DeregisterShader(FShader* Shader);

	/**
	 * Finds a shader of this type with the specified output.
	 * @return NULL if no shader with the specified code was found.
	 */
	FShader* FindShaderByOutput(const FShaderCompilerOutput& Output) const;

	/**
	 * Finds a shader of this type by ID.
	 * @return NULL if no shader with the specified ID was found.
	 */
	FShader* FindShaderById(const FGuid& Id) const;

	/**
	 * Constructs a new instance of the shader type for deserialization.
	 */
	FShader* ConstructForDeserialization() const;

	// Accessors.
	DWORD GetFrequency() const 
	{ 
		return Frequency; 
	}
	INT GetMinPackageVersion() const 
	{ 
		return MinPackageVersion; 
	}
	INT GetMinLicenseePackageVersion() const
	{
		return MinLicenseePackageVersion;
	}
	const TCHAR* GetName() const 
	{ 
		return Name; 
	}
	const TCHAR* GetShaderFilename() const 
	{ 
		return SourceFilename; 
	}
	/** 
	 * Returns the number of shaders of this type.
	 *
	 * @return number of shaders in shader code map
	 */
	INT GetNumShaders() const
	{
		return ShaderCodeMap.Num();
	}

	/**
	 * PORT3240 (exe 0x10A89120 + the count loop of the DUMPACTIVESHADERS exec, 0x10A8ED00): the number of shaders of this type whose RHI resource is initialized.
	 */
	INT GetNumActiveShaders() const;

	/**
	 * Serializes a shader type reference by name.
	 */
	friend FArchive& operator<<(FArchive& Ar,FShaderType*& Ref);
	
	// Hash function.
	friend DWORD GetTypeHash(FShaderType* Ref)
	{
		return Ref ? Ref->HashIndex : 0;
	}

	/**
	* Calculates a CRC based on this shader type's source code and includes
	*/
	virtual DWORD GetSourceCRC();

	// Dynamic casts.
	virtual class FGlobalShaderType* GetGlobalShaderType() { return NULL; }
	virtual class FMaterialShaderType* GetMaterialShaderType() { return NULL; }
	virtual class FMeshMaterialShaderType* GetMeshMaterialShaderType() { return NULL; }

protected:

	/**
	 * Compiles a shader with the shader type's compilation parameters, using the provided shader environment.
	 * @param Compiler - The shader compiler to use.
	 * @param Environment - The environment to compile the shader in.
	 * @param Output - Contains the compiler output.
	 * @return True if the compilation succeeded.
	 */
	UBOOL CompileShader(EShaderPlatform Platform,const FShaderCompilerEnvironment& Environment,FShaderCompilerOutput& Output,UBOOL bSilent = FALSE);

private:
	DWORD HashIndex;
	const TCHAR* Name;
	const TCHAR* SourceFilename;
	const TCHAR* FunctionName;
	DWORD Frequency;
	INT MinPackageVersion;
	INT MinLicenseePackageVersion;

	ConstructSerializedType ConstructSerializedRef;
	ModifyCompilationEnvironmentType ModifyCompilationEnvironmentRef;

	/** A map from shader ID to shader.  A shader will be removed from it when deleted, so this doesn't need to use a TRefCountPtr. */
	TDynamicMap<FGuid,FShader*> ShaderIdMap;

	/**
	 * Functions to extract the shader code from a FShader* as a key for THashSet..
	 */
	struct FShaderCodeKeyFuncs
	{
		typedef FShaderKey KeyType;

		static const KeyType& GetSetKey(FShader* Shader)
		{
			return Shader->GetKey();
		}

		static UBOOL Matches(const KeyType& A, const KeyType& B)
		{
			return A.ParameterMapCRC == B.ParameterMapCRC && A.Code == B.Code;
		}

		static DWORD GetTypeHash(const KeyType& ShaderKey)
		{
			return appMemCrc(&ShaderKey.Code(0),ShaderKey.Code.Num()) ^ ShaderKey.ParameterMapCRC;
		}
	};

	/** A map from shader code to shader. */
	THashSet<FShader*,FShaderCodeKeyFuncs> ShaderCodeMap;
};

/**
 * A shader meta type for the simplest shaders; shaders which are not material or vertex factory linked.
 * There should only a single instance of each simple shader type.
 */
class FGlobalShaderType : public FShaderType
{
public:

	typedef FShader::CompiledShaderInitializerType CompiledShaderInitializerType;
	typedef FShader* (*ConstructCompiledType)(const CompiledShaderInitializerType&);
	typedef UBOOL (*ShouldCacheType)(EShaderPlatform);

	FGlobalShaderType(
		const TCHAR* InName,
		const TCHAR* InSourceFilename,
		const TCHAR* InFunctionName,
		DWORD InFrequency,
		INT InMinPackageVersion,
		INT InMinLicenseePackageVersion,
		ConstructSerializedType InConstructSerializedRef,
		ConstructCompiledType InConstructCompiledRef,
		ModifyCompilationEnvironmentType InModifyCompilationEnvironmentRef,
		ShouldCacheType InShouldCacheRef
		):
		FShaderType(InName,InSourceFilename,InFunctionName,InFrequency,InMinPackageVersion,InMinLicenseePackageVersion,InConstructSerializedRef,InModifyCompilationEnvironmentRef),
		ConstructCompiledRef(InConstructCompiledRef),
		ShouldCacheRef(InShouldCacheRef)
	{}

	/**
	 * Compiles a shader of this type.  After compiling the shader, either returns an equivalent existing shader of this type, or constructs
	 * a new instance.
	 * @param Compiler - The shader compiler to use.
	 * @param OutErrors - Upon compilation failure, OutErrors contains a list of the errors which occured.
	 * @return NULL if the compilation failed.
	 */
	FShader* CompileShader(EShaderPlatform Platform,TArray<FString>& OutErrors);

	/**
	 * Checks if the shader type should be cached for a particular platform.
	 * @param Platform - The platform to check.
	 * @return True if this shader type should be cached.
	 */
	UBOOL ShouldCache(EShaderPlatform Platform) const
	{
		return (*ShouldCacheRef)(Platform);
	}

	/**
	* Calculates a CRC based on this shader type's source code and includes
	*/
	virtual DWORD GetSourceCRC();

	// Dynamic casting.
	virtual FGlobalShaderType* GetGlobalShaderType() { return this; }

private:
	ConstructCompiledType ConstructCompiledRef;
	ShouldCacheType ShouldCacheRef;
};

/**
 * A macro to declare a new shader type.  This should be called in the class body of the new shader type.
 * @param ShaderClass - The name of the class representing an instance of the shader type.
 * @param ShaderMetaTypeShortcut - The shortcut for the shader meta type: simple, material, meshmaterial, etc.  The shader meta type
 *	controls 
 */
#define DECLARE_SHADER_TYPE(ShaderClass,ShaderMetaTypeShortcut) \
	public: \
	typedef F##ShaderMetaTypeShortcut##ShaderType ShaderMetaType; \
	static ShaderMetaType StaticType; \
	static FShader* ConstructSerializedInstance() { return new ShaderClass(); } \
	static FShader* ConstructCompiledInstance(const ShaderMetaType::CompiledShaderInitializerType& Initializer) \
	{ return new ShaderClass(Initializer); }

/**
 * A macro to implement a shader type.
 */
#define IMPLEMENT_SHADER_TYPE(TemplatePrefix,ShaderClass,SourceFilename,FunctionName,Frequency,MinPackageVersion,MinLicenseePackageVersion) \
	TemplatePrefix \
	ShaderClass::ShaderMetaType ShaderClass::StaticType( \
		TEXT(#ShaderClass), \
		SourceFilename, \
		FunctionName, \
		Frequency, \
		Max(VER_MIN_SHADER,MinPackageVersion), \
		Max(LICENSEE_VER_MIN_SHADER,MinLicenseePackageVersion), \
		ShaderClass::ConstructSerializedInstance, \
		ShaderClass::ConstructCompiledInstance, \
		ShaderClass::ModifyCompilationEnvironment, \
		ShaderClass::ShouldCache \
		);

/**
 * FGlobalShader
 * 
 * Global shaders derive from this class to set their default recompile group as a global one
 */
class FGlobalShader : public FShader
{
	DECLARE_SHADER_TYPE(FGlobalShader,Global);
public:
	FGlobalShader() : FShader() {}

	FGlobalShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer) : FShader(Initializer) {}

	virtual EShaderRecompileGroup GetRecompileGroup() const
	{
		return SRG_GLOBAL_MISC;
	}
};

/**
 * A collection of shaders of different types, but the same meta type.
 */
template<typename ShaderMetaType>
class TShaderMap
{
public:

	/** PORT3240: exe TShaderMap +0 (0x10AA1C80, 0x10F9A140), the number of InitResources calls not yet released. */
	TShaderMap() : NumInitRefs(0) {}

	/** Finds the shader with the given type.  Asserts on failure. */
	template<typename ShaderType>
	ShaderType* GetShader() const
	{
		const TRefCountPtr<FShader>* ShaderRef = Shaders.Find(&ShaderType::StaticType);
		checkf(ShaderRef != NULL && *ShaderRef != NULL, TEXT("Failed to find shader type %s"), ShaderType::StaticType.GetName());
		return (ShaderType*)(FShader*)*ShaderRef;
	}

	/** Finds the shader with the given type.  May return NULL. */
	FShader* GetShader(FShaderType* ShaderType) const
	{
		const TRefCountPtr<FShader>* ShaderRef = Shaders.Find(ShaderType);
		return ShaderRef ? (FShader*)*ShaderRef : NULL;
	}

	/** Finds the shader with the given type.  Asserts on failure. */
	UBOOL HasShader(ShaderMetaType* Type) const
	{
		const TRefCountPtr<FShader>* ShaderRef = Shaders.Find(Type);
		return ShaderRef != NULL && *ShaderRef != NULL;
	}

	void Serialize(FArchive& Ar)
	{
		// Serialize the shader references by factory and GUID.
		Ar << Shaders;
	}

	void AddShader(ShaderMetaType* Type,FShader* Shader)
	{
		Shaders.Set(Type,Shader);
	}

	/**
	 * Merges OtherShaderMap's shaders
	 */
	void Merge(const TShaderMap<ShaderMetaType>* OtherShaderMap)
	{
		check(OtherShaderMap);

		TMap<FGuid,FShader*> OtherShaders;
		OtherShaderMap->GetShaderList(OtherShaders);
		for(TMap<FGuid,FShader*>::TIterator ShaderIt(OtherShaders);ShaderIt;++ShaderIt)
		{
			FShader* CurrentShader = ShaderIt.Value();
			Shaders.Set(CurrentShader->GetType(), CurrentShader);
		}
	}

	/**
	 * Removes the shader of the given type from the shader map
	 * @param Type Shader type to remove the entry for 
	 */
	void RemoveShaderType(ShaderMetaType* Type)
	{
		Shaders.Remove(Type);
	}

	/**
	 * Builds a list of the shaders in a shader map.
	 */
	void GetShaderList(TMap<FGuid,FShader*>& OutShaders) const
	{
		for(TMap<FShaderType*,TRefCountPtr<FShader> >::TConstIterator ShaderIt(Shaders);ShaderIt;++ShaderIt)
		{
			if(ShaderIt.Value())
			{
				OutShaders.Set(ShaderIt.Value()->GetId(),ShaderIt.Value());
			}
		}
	}
	
	/**
	 * Adds an initialization reference to every shader of the shader map (exe 0x10AA1C80 for the global shader map, 0x10F9A0F0 / 0x10F9A180
	 * for material and mesh material shader maps); the shaders begin initializing their RHI resources unless they decline or
	 * -InitShadersOnDemand is set.
	 * @param Material - the material the shader map belongs to (NULL for the global shader map)
	 * @param VertexFactoryType - the vertex factory type of a mesh material shader map (NULL otherwise)
	 */
	void InitResources(const FMaterial* Material, FVertexFactoryType* VertexFactoryType)
	{
		++NumInitRefs;
		for(TMap<FShaderType*,TRefCountPtr<FShader> >::TConstIterator ShaderIt(Shaders);ShaderIt;++ShaderIt)
		{
			FShader* Shader = ShaderIt.Value();
			if(Shader)
			{
				const UBOOL bBeginInit = Shader->ShouldInitResources(Material, VertexFactoryType);
				Shader->AddResourceInitRef(bBeginInit);
			}
		}
	}

	/**
	 * Releases the shaders' initialization references once the last InitResources of the shader map is released (exe 0x10F9A140).
	 */
	void ReleaseResources()
	{
		if(NumInitRefs-- == 1)
		{
			for(TMap<FShaderType*,TRefCountPtr<FShader> >::TConstIterator ShaderIt(Shaders);ShaderIt;++ShaderIt)
			{
				FShader* Shader = ShaderIt.Value();
				if(Shader)
				{
					Shader->ReleaseResourceInitRef();
				}
			}
		}
	}

	/**
	 *	IsEmpty - Returns TRUE if the map is empty
	 */
	UBOOL IsEmpty()
	{
		return ((Shaders.Num() == 0) ? TRUE : FALSE);
	}

	/**
	 *	Empty - clears out all shaders held in the map
	 */
	void Empty()
	{
		Shaders.Empty();
	}

private:
	/** PORT3240: must stay the first member (exe TShaderMap +0). */
	INT NumInitRefs;

	TMap<FShaderType*,TRefCountPtr<FShader> > Shaders;
};

/**
 * A reference which is initialized with the requested shader type from a shader map.
 */
template<typename ShaderType>
class TShaderMapRef
{
public:
	TShaderMapRef(const TShaderMap<typename ShaderType::ShaderMetaType>* ShaderIndex):
	 Shader(ShaderIndex->template GetShader<ShaderType>()) // gcc3 needs the template quantifier so it knows the < is not a less-than
	{}
	ShaderType* operator->() const
	{
		return Shader;
	}
	ShaderType* operator*() const
	{
		return Shader;
	}
private:
	ShaderType* Shader;
};

/**
 * A collection of persistent shaders.
 */
class UShaderCache : public UObject
{
	DECLARE_CLASS(UShaderCache,UObject,CLASS_Intrinsic,Engine);
	friend void FlushUnusedShaders();
private:
	/** Default constructor, private by design */
	UShaderCache() 
	:	LazyData(NULL)	// PORT3240
	{
	}

public:

	/**
	 * Constructor.
	 *
	 * @param	Platform	Platform this shader cache is for.
	 */
	UShaderCache( EShaderPlatform Platform );

	/**
	 * Flushes the shader map for a material from the platform cache.
	 * @param StaticParameters - The static parameter set identifying the material
	 * @param Platform Platform to flush.
	 */
	static void FlushId(const class FStaticParameterSet& StaticParameters, EShaderPlatform Platform);

	/**
	 * Flushes the shader map for a material from all caches.
	 * @param StaticParameters - The static parameter set identifying the material
	 */
	static void FlushId(const class FStaticParameterSet& StaticParameters);

	/**
	 * Finds a CRC stored for the given shaderType on the given platform
	 */
	static const DWORD* GetShaderTypeCRC(FShaderType* LookupShaderType, EShaderPlatform Platform);

	/**
	 * Finds a CRC stored for the given vertexFactoryType on the given platform
	 */
	static const DWORD* GetVertexFactoryTypeCRC(FVertexFactoryType* LookupVFType, EShaderPlatform Platform);

	/**
	 * Sets a CRC for the given shaderType on the given platform
	 */
	static void SetShaderTypeCRC(FShaderType* InShaderType, DWORD InCRC, EShaderPlatform Platform);

	/**
	 * Sets a CRC for the given vertexFactoryType on the given platform
	 */
	static void SetVertexFactoryTypeCRC(FVertexFactoryType* InVertexFactoryType, DWORD InCRC, EShaderPlatform Platform);

	/**
	 * Removes a FShaderType from the CRC map of all shader caches of the given platform.
	 */
	static void RemoveShaderTypeCRC(FShaderType* InShaderType, EShaderPlatform Platform);

	/**
	 * Removes a FVertexFactoryType from the CRC map of all shader caches of the given platform.
	 */
	static void RemoveVertexFactoryTypeCRC(FVertexFactoryType* InVertexFactoryType, EShaderPlatform Platform);


	/**
	 * Combines OtherCache's shaders with this one.  
	 * OtherCache has priority and will overwrite any existing shaders, otherwise they will just be added.
	 *
	 * @param OtherCache	Shader cache to merge
	 */
	void Merge(UShaderCache* OtherCache);

	/**
	 * Adds a material shader map to the cache fragment.
	 *
	 * @param MaterialShaderIndex - The shader map for the material.
	 */
	void AddMaterialShaderMap(class FMaterialShaderMap* MaterialShaderMap);

	/**
	 * PORT3240 (licensee >= 20, exe 0x10AAE350/0x10AAE840): loads the shader map of the material identified by StaticParameters from the
	 * per-material blocks of the local, then the reference shader cache of the current platform, unless it is already resident.
	 * @return TRUE if the shader map is resident afterwards
	 */
	static UBOOL LoadMaterialShaders(const class FStaticParameterSet& StaticParameters, EShaderPlatform Platform);

	// UObject interface.
	virtual void FinishDestroy();

	/**
	 * Presave function. Gets called once before an object gets serialized for saving.  Sorts the MaterialShaderMap
	 * maps so that shader cache serialization is deterministic.
	 */
	virtual void PreSave();
	virtual void Serialize(FArchive& Ar);

	// Accessors.
	UBOOL IsDirty() const 
	{ 
		return bDirty; 
	}

	// set the package as clean
	void MarkClean() 
	{
		bDirty = FALSE; 
	}
	// set the package as dirty
	void MarkDirty() 
	{ 
		bDirty = TRUE; 
	}

private:

	/** PORT3240: retail UShaderCache +68 (ctor 0x10AAC820, zero-initialised): a 12 byte TArray of ref counted FMaterialShaderMap pointers (dtor 0x10AAC260 -> 0x10AAB880
	 *  decrements the count at +72 of every element and destroys the map at zero) in front of the CRC maps. Its writers are in the retail shader cache loader that this port
	 *  replaces by MaterialShaderMap/LoadMaterialShaderMap, so it stays empty here. Reserved so every member sits at its retail offset (size 184). */
	BYTE PORT3240_RetailArray68[12];

	/** Map from shader type to the CRC that the shader type was compiled with (retail +80, serialized by 0x10AABEC0) */
	TMap<FShaderType*, DWORD> ShaderTypeCRCMap;

	/** Map from vertex factory type to the CRC that the shader type was compiled with (retail +100, serialized by 0x10AA63E0) */
	TMap<FVertexFactoryType*, DWORD> VertexFactoryTypeCRCMap;

	/** Map from material static parameter set to shader map.			*/
	TDynamicMap<FStaticParameterSet,TRefCountPtr<class FMaterialShaderMap> > MaterialShaderMap;
	/** Whether shader cache has been modified since the last save.	*/
	UBOOL bDirty;
	/** Platform this shader cache is for. */
	BYTE Platform;

	/** PORT3240: retail UShaderCache +156 (ctor zero-initialised, hash size 8): a 20 byte TMap (stride 52 pairs, hash size 8) of the lazy per-material block table of a licensee >= 20 cache: the pair
	 *  value holds the stream offset at +44 and the block size at +48, UShaderCache::Serialize 0x10AAEA70 fills it while reading and derives each size from the next offset
	 *  (ShaderManager.cpp:1342 "PrevInfo->Size >= 0"), 0x10AAE980/0x10AAE350 walk it. This port keeps the same bookkeeping in FShaderCacheLazyData. Reserved for the layout. */
	BYTE PORT3240_RetailMap156[20];

	/** PORT3240: lazily loaded per-material blocks of a licensee >= 20 cache (exe 0x10AAEA70), NULL for older caches (retail +176, 8 bytes) */
	class FShaderCacheLazyData* LazyData;
	/** PORT3240: the other 4 bytes of the retail UShaderCache +176 record (retail +180, size 184); freed with the record by 0x10AAEA00 (FinishDestroy). */
	DWORD PORT3240_RetailDword180;

	/** Loads (if present in this cache and not yet resident) the shader map of one material, exe 0x10AAE350. */
	UBOOL LoadMaterialShaderMap(const class FStaticParameterSet& StaticParameters);

	/** Loads all remaining material shader maps of this cache (exe 0x10AAE980). */
	void LoadAllMaterialShaderMaps();

	friend class FShaderCacheLazyData;
	friend class FShaderCacheBulkHolder;

	/**
	 * Copies over CRC entries from the ref cache if necessary,
	 * only called on the local shader cache before saving.
	 */
	void CompleteCRCMaps();
};

/**
 * Calculates a CRC for the given filename if it does not already exist in the CRC cache.
 * This handles nested includes through recursion.
 */
extern DWORD GetShaderFileCRC(const TCHAR* Filename);

/**
 * Flushes the shader file and CRC cache.
 */
extern void FlushShaderFileCache();

/**
 * Dumps shader stats to the log.
 */
extern void DumpShaderStats();

/**
 * PORT3240 (exe 0x10AA99B0, console command FLUSHUNUSEDSHADERS): drops the material shader maps of the local shader cache whose material is not loaded.
 */
extern void FlushUnusedShaders();

/**
 * Makes sure all global shaders are loaded and/or compiled for the passed in platform.
 *
 * @param	Platform	Platform to verify global shaders for
 */
extern void VerifyGlobalShaders(EShaderPlatform Platform=GRHIShaderPlatform);

/**
 * Returns the reference shader cache for the passed in platform
 *
 * @param	Platform	Platform to return reference shader cache for.
 * @return	The reference shader cache for the passed in platform
 */
extern UShaderCache* GetReferenceShaderCache( EShaderPlatform Platform );

/**
 * Returns the local shader cache for the passed in platform
 *
 * @param	Platform	Platform to return local shader cache for.
 * @return	The local shader cache for the passed in platform
 */
extern UShaderCache* GetLocalShaderCache( EShaderPlatform Platform );

/**
 * Saves the local shader cache for the passed in platform.
 *
 * @param	Platform	Platform to save shader cache for.
 * @param	OverrideCacheFilename If non-NULL, then the shader cache will be saved to the given path
 */
extern void SaveLocalShaderCache( EShaderPlatform Platform, const TCHAR* OverrideCacheFilename=NULL );

/**
 * Saves all local shader caches.
 */
extern void SaveLocalShaderCaches();

extern FString GetLocalShaderCacheFilename( EShaderPlatform Platform );

extern FString GetReferenceShaderCacheFilename( EShaderPlatform Platform );

/**
 * Accesses the global shader map.  This is a global TShaderMap<FGlobalShaderType> which contains an instance of each global shader type.
 *
 * @param Platform Which platform's global shader map to use
 * @return A reference to the global shader map.
 */
extern TShaderMap<FGlobalShaderType>* GetGlobalShaderMap(EShaderPlatform Platform=GRHIShaderPlatform);

/**
 * Forces a recompile of the global shaders.
 */
extern void RecompileGlobalShaders();

/**
* Recompiles the specified global shader types, and flushes their bound shader states.
*/
extern void RecompileGlobalShaders(const TArray<FShaderType*>& OutdatedShaderTypes);

/**
* Forces a recompile of only the specified group of global shaders. 
* Also invalidates global bound shader states so that the new shaders will be used.
*/
extern void RecompileGlobalShaderGroup(EShaderRecompileGroup FlushGroup);

/**
 * Finds the shader type with a given name.
 *
 * @param ShaderTypeName - The name of the shader type to find.
 * @return The shader type, or NULL if none matched.
 */
extern FShaderType* FindShaderTypeByName(const TCHAR* ShaderTypeName);

/**
 * An internal dummy pixel shader to use when the user calls RHISetPixelShader(NULL).
 */
class FNULLPixelShader : public FShader
{
	DECLARE_SHADER_TYPE(FNULLPixelShader,Global);
public:

	static UBOOL ShouldCache(EShaderPlatform Platform)
	{
		return TRUE;
	}

	FNULLPixelShader( )	{ }
	FNULLPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer):
		FShader(Initializer)
	{
	}
};

/** Encapsulates scene texture shader parameter bindings. */
class FSceneTextureShaderParameters
{
public:

	/** Binds the parameters using a compiled shader's parameter map. */
	void Bind(const FShaderParameterMap& ParameterMap);

	/** Sets the scene texture parameters for the given view. */
	void Set(const FSceneView* View,FShader* PixelShader, ESamplerFilter ColorFilter=SF_Nearest) const;

	/** Serializer. */
	friend FArchive& operator<<(FArchive& Ar,FSceneTextureShaderParameters& P);

private:
	/** The SceneColorTexture parameter for materials that use SceneColor */
	FShaderResourceParameter SceneColorTextureParameter;
	/** The SceneDepthTexture parameter for materials that use SceneDepth */
	FShaderResourceParameter SceneDepthTextureParameter;
	/** Required parameter for using SceneDepthTexture on certain platforms. */
	FShaderParameter SceneDepthCalcParameter;
	/** Required parameter for using SceneColorTexture. */
	FShaderParameter ScreenPositionScaleBiasParameter;
	/** PORT3240: fifth scene texture parameter of the exe (0x10FB1210 Bind, 0x10FB40E0 Set, serialized when licensee >= 4): 1 / scene buffer size */
	FShaderParameter TexelSizeParameter;
};

/**
 * Vertex shader for rendering a single, constant color.
 */
class FOneColorVertexShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FOneColorVertexShader,Global);
public:
	FOneColorVertexShader( )	{ }
	FOneColorVertexShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
	:	FGlobalShader( Initializer )
	{
	}

	static UBOOL ShouldCache(EShaderPlatform Platform)
	{
		return TRUE;
	}
};

/**
 * Pixel shader for rendering a single, constant color.
 */
class FOneColorPixelShader : public FGlobalShader
{
	DECLARE_SHADER_TYPE(FOneColorPixelShader,Global);
public:
	FOneColorPixelShader( )	{ }
	FOneColorPixelShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
	:	FGlobalShader( Initializer )
	{
		ColorParameter.Bind( Initializer.ParameterMap, TEXT("DrawColor") );
	}

	// FShader interface.
	virtual UBOOL Serialize(FArchive& Ar)
	{
		UBOOL bShaderHasOutdatedParameters = FGlobalShader::Serialize(Ar);
		Ar << ColorParameter;
		return bShaderHasOutdatedParameters;
	}
	static UBOOL ShouldCache(EShaderPlatform Platform)
	{
		return TRUE;
	}

	/** The parameter to use for setting the draw Color. */
	FShaderParameter ColorParameter;
};
