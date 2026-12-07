/*=============================================================================
	UnObjVerLicensee.h: Unreal object version for the licensees.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

//	-	Fixed motion blur causing grey lines on the right and bottom after setres command
#define VER_FIXED_MOTION_BLUR_EFFECT						1

//	-	Fixed motion blur for SM3
#define VER_FIXED_SM3_MOTION_BLUR_EFFECT					2

//  -   New shader serialization code
#define VER_SHADER_CODE_CRC									(VER_LATEST_ENGINE_LICENSEE+1)	// PORT3240: Huxley never serializes the shader code CRC (exe FShader::Serialize 0x10AA94A0 always recomputes it)

//  -   Added color normalization for tranclucent materials when rendering to LDR buffer
#define VER_FIXED_SM2_LDR_TRANSLUCENCY_COLOR_NORMALIZATION	4

// -	Separate pass for BLEND_Multiply transparency mode
#define VER_TRANSPARENCY_LDR_MULTIPLY_PASS					5

//	-	Terrain material fallback support
#define VER_ADDED_TERRAIN_MATERIAL_FALLBACK					6

//	-	Merged D3D10 from main branch
#define VER_D3D10_MERGE										7

//	-	Fixed Bink shader serialization merge error
#define VER_BINK_SHADER_SERIALIZATION_FIX					8

//  -   Shaders GUIDs serialized with level					
#define VER_CACHED_SHADER_GUIDS_PER_LEVEL					(VER_LATEST_ENGINE_LICENSEE+1)	// PORT3240: not in Huxley's ULevel (exe 0x10C82F00)

//	-	Patched shader states serialized with level
#define VER_PATCHED_SHADER_STATE_PRECACHING					(VER_LATEST_ENGINE_LICENSEE+1)	// PORT3240: not in Huxley's ULevel (exe 0x10C82F00)

// PORT3240: Huxley (Webzen) licensee versions. 1..7 and 9..16, 18, 19 keep their Gears names above where code still uses
// them as shader minimum versions; the exe has no serializer gate for them. Gated ones (see SERIALIZATION-3240.md):

//  1  - USkeletalMeshComponent: per LOD static light maps (SkelStaticLight; exe 0x10E54450)
#define VER_HUX_SKELMESH_STATICLIGHT						1

//  8  - FPackageFileSummary: signature DWORD 0xFEFEFEFE ("HUXSignature") after FileVersion
#define VER_HUX_PACKAGE_SIGNATURE							8
#define HUX_PACKAGE_SIGNATURE								0xFEFEFEFE
#define HUXSignature										HUX_PACKAGE_SIGNATURE	// PORT3240: retail 0x109bc279 asserts "Signature == HUXSignature"
//  14 - UStaticMesh: every LOD model is a size-prefixed block (streaming; exe 0x10C30C20 / 0x10C1F460)
#define VER_HUX_STATICMESH_LODSTREAM						14

//  17 - FPackageFileSummary: extra DWORD (Unknown) after the signature
#define VER_HUX_PACKAGE_SUMMARY_UNKNOWN						17
//  19 - UStaticMeshComponent: LODData moves from inline serialization into the size-prefixed StreamData block (exe 0x10C2FFA0)
#define VER_HUX_STATICMESH_STREAMDATA						19
//  20 - UShaderCache::Serialize: global shader map first, material shader maps as lazily loaded blocks behind a bulk data holder (exe 0x10AAEA70) - PORTED (load)
#define VER_HUX_SHADERCACHE_BULKDATA						20
//  21 - ULevel::Serialize: TextureToInstancesMap / ForceStreamTextures serialized as TMap keyed by FName (exe 0x10C82F00) - PORTED
#define VER_HUX_ULEVEL_MAP_SERIALIZATION					21
//  22 - FObjectExport: SerialSize2 after SerialOffset; UTexture2D mip serialization (exe 0x109BC080, 0x10F67E00)
#define VER_HUX_EXPORT_SERIALSIZE2							22
//  23 - encrypted packages (PKG_Encrypted): XOR key derived from the package name, not Summary.Guid.A (exe 0x109B9960)
#define VER_PACKAGE_NAME_CRYPT_KEY							23

// !!
// !! NOTE: when adding a new licensee version, change the VER_LATEST_ENGINE_LICENSEE macro
// !! (see UnObjVer.h). This will avoid needing to change UnObjVer.cpp. 
// !!
