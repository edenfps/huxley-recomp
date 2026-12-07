#ifndef HSHADERPRECACHERH
#define HSHADERPRECACHERH

/**
 * Information about a patched shader state that can be used to force a PC D3D driver to precache a patched shader.
 */
struct FPatchedShaderState
{
	/** Information about a texture used to patch a shader. */
	struct FTextureBinding
	{
		/** The domain of the texture's coordinates. */
		enum ETextureDomain
		{
			TD_Unbound,
			TD_2D,
			TD_Cubemap
		};

		UBOOL bSRGB;
		DWORD Format;
		DWORD Domain;

		FSamplerStateInitializerRHI SamplerState;

		/** Serializer. */
		friend FArchive& operator<<(FArchive& Ar,FTextureBinding& Texture)
		{
			return Ar << Texture.bSRGB << Texture.Format << Texture.Domain << Texture.SamplerState;
		}

		/** Comparison operator. */
		friend UBOOL operator==(const FTextureBinding& A,const FTextureBinding& B)
		{
			return	A.bSRGB == B.bSRGB
				&&	A.Format == B.Format
				&&	A.Domain == B.Domain
				&&	A.SamplerState == B.SamplerState;
		}

		/** Hash function. */
		friend DWORD GetTypeHash(const FTextureBinding& TextureBinding)
		{
			return TextureBinding.Format ^ TextureBinding.Domain ^ TextureBinding.bSRGB ^ GetTypeHash(TextureBinding.SamplerState);
		}
	};

	/** A soft reference to a shader that isn't necessarily loaded. */
	class FSoftShaderRef
	{
	public:
		
		FShaderType* ShaderType;
		FGuid PersistentId;

		/** Finds a hard reference to the referenced shader. */
		FShader* GetShader() const;

		/** Serializer. */
		friend FArchive& operator<<(FArchive& Ar,FSoftShaderRef& Ref)
		{
			return Ar << Ref.ShaderType << Ref.PersistentId;
		}
		
		/** Comparison operator. */
		friend UBOOL operator==(const FSoftShaderRef& A,const FSoftShaderRef& B)
		{
			return	A.ShaderType == B.ShaderType
				&&	A.PersistentId == B.PersistentId;
		}

		/** Hash function. */
		friend DWORD GetTypeHash(const FSoftShaderRef& ShaderRef)
		{
			return GetTypeHash(ShaderRef.ShaderType) ^ GetTypeHash(ShaderRef.PersistentId);
		}
	};

	/** A boolean constant value. */
	class FBooleanConstantValue
	{
	public:

		UINT BufferIndex;
		UINT Index;
		UBOOL Value;
		
		/** Serializer. */
		friend FArchive& operator<<(FArchive& Ar,FBooleanConstantValue& Value)
		{
			return Ar << Value.BufferIndex << Value.Index << Value.Value;
		}
		
		/** Comparison operator. */
		friend UBOOL operator==(const FBooleanConstantValue& A,const FBooleanConstantValue& B)
		{
			return	A.BufferIndex == B.BufferIndex
				&&	A.Index == B.Index
				&&	A.Value == B.Value;
		}
		
		/** Hash function. */
		friend DWORD GetTypeHash(const FBooleanConstantValue& Value)
		{
			return Value.BufferIndex ^ Value.Index ^ Value.Value;
		}
	};

	/** The precomputed hash of the patched shader state. */
	DWORD Hash;

	/** Whether the shader is needed for systems that use simple light-maps. This is ignored by hashing and comparison. */
	UBOOL bNeededForSimpleLightMaps;

	/** Whether the shader is needed for systems that use directional light-maps. This is ignored by hashing and comparison. */
	UBOOL bNeededForDirectionalLightMaps;

	TArray<INT> VertexStreamStrides;
	TArray<FVertexElement> VertexDeclarationElements;
	FSoftShaderRef VertexShader;
	FSoftShaderRef PixelShader;
	TArray<FTextureBinding> Textures;
	TArray<FBooleanConstantValue> PixelShaderBooleanConstants;
	TArray<FBooleanConstantValue> VertexShaderBooleanConstants;
	FBlendStateInitializerRHI BlendState;
	DWORD ColorWriteMask;
	DWORD RenderTargetFormat;

	/** Caches the hash of the patched shader state. */
	void CalcHash();

	/** Serializer. */
	friend FArchive& operator<<(FArchive& Ar,FPatchedShaderState& PatchedShaderState);

	/** Comparison operator. */
	friend UBOOL operator==(const FPatchedShaderState& A,const FPatchedShaderState& B);

	/** Defines how the patched shaders are hashed and compared. */
	struct KeyFuncs
	{
		typedef FPatchedShaderState KeyType;
		typedef const FPatchedShaderState& KeyInitType;
		typedef const FPatchedShaderState& ElementInitType;

		/**
		 * @return The key used to index the given element.
		 */
		static KeyInitType GetSetKey(ElementInitType Element)
		{
			return Element;
		}

		/**
		 * @return True if the keys match.
		 */
		static UBOOL Matches(KeyInitType A,KeyInitType B)
		{
			return A == B;
		}

		/** Calculates a hash index for a key. */
		static DWORD GetTypeHash(KeyInitType Key)
		{
			return Key.Hash;
		}
	};
};

/** A collection of unique patched shader states. */
typedef THashSet<FPatchedShaderState,FPatchedShaderState::KeyFuncs> FPatchedShaderStateSet;

/**
 * Precaches the provided patched shader states.
 * Called in the game thread.
 * @param Viewport - The viewport to precache the patched shader states for.
 * @param PatchedShaderStates - The patched shader states to precache.
 */
extern void PrecachePatchedShaders(FViewport* Viewport,const FPatchedShaderStateSet& PatchedShaderStates);

#endif
