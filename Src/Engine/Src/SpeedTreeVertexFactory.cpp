/*=============================================================================
SpeedTreeVertexFactory.cpp: SpeedTree vertex factory implementation.
Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "SpeedTree.h"

#if WITH_SPEEDTREE

// PORT3240: ShouldCache = retail 0x110865B0 (shared by all four SpeedTree vertex factory types).
UBOOL FSpeedTreeVertexFactory::ShouldCache(EShaderPlatform Platform, const class FMaterial* Material, const class FShaderType* ShaderType)
{
	return Material->IsUsedWithSpeedTree() || Material->IsSpecialEngineMaterial();
}

// PORT3240: InitRHI = retail 0x110865E0 (same element order and usages as the 2007 source).
void FSpeedTreeVertexFactory::InitRHI()
{
	FVertexDeclarationElementList Elements;

	Elements.AddItem(AccessStreamComponent(Data.PositionComponent, VEU_Position));

	if( Data.WindInfo.VertexBuffer )
		Elements.AddItem(AccessStreamComponent(Data.WindInfo, VEU_BlendIndices));

	EVertexElementUsage TangentBasisUsages[3] = { VEU_Tangent, VEU_Binormal, VEU_Normal };
	for( INT AxisIndex=0; AxisIndex<3; AxisIndex++ )
	{
		if( Data.TangentBasisComponents[AxisIndex].VertexBuffer != NULL )
		{
			Elements.AddItem(AccessStreamComponent(Data.TangentBasisComponents[AxisIndex], TangentBasisUsages[AxisIndex]));
		}
	}

	if( Data.TextureCoordinates.Num() )
	{
		for( UINT CoordinateIndex=0; CoordinateIndex<Data.TextureCoordinates.Num(); CoordinateIndex++ )
		{
			Elements.AddItem(AccessStreamComponent(Data.TextureCoordinates(CoordinateIndex),VEU_TextureCoordinate,CoordinateIndex));
		}

		for( UINT CoordinateIndex=Data.TextureCoordinates.Num(); CoordinateIndex<MAX_TEXCOORDS; CoordinateIndex++ )
		{
			Elements.AddItem(AccessStreamComponent(Data.TextureCoordinates(Data.TextureCoordinates.Num()-1),VEU_TextureCoordinate,CoordinateIndex));
		}
	}

	if( Data.ShadowMapCoordinateComponent.VertexBuffer )
	{
		Elements.AddItem(AccessStreamComponent(Data.ShadowMapCoordinateComponent, VEU_Color));
	}
	else if( Data.TextureCoordinates.Num() )
	{
		Elements.AddItem(AccessStreamComponent(Data.TextureCoordinates(0), VEU_Color));
	}

	// PORT3240: retail passes (1,1,1): vertex shadow-map, directional and simple vertex light-map declarations are all created.
	InitDeclaration(Elements, FVertexFactory::DataType(), TRUE, TRUE, TRUE);
}

/**
 * PORT3240: the single shader parameter class retail uses for ALL FOUR SpeedTree vertex factory types (the type constructors
 * 0x11086E70 / 0x11086A00 / 0x11086A60 / 0x11086AC0 all create the vtable at 0x11EF4C7C, a 48 byte object = 11 FShaderParameter).
 *  Bind               = exe 0x110868A0
 *  Serialize          = exe 0x11086960
 *  Set                = exe 0x11086BD0 (everything is read from the vertex factory members written by FSpeedTreeSceneProxy::DrawMeshElement)
 *  SetLocalTransforms = exe 0x11086E00
 * The billboard/branch/leaf shaders only declare the constants they use, so every Set below is guarded by IsBound()
 * (retail guards with the register count of the cached parameter).
 */
class FSpeedTreeVertexFactoryShaderParameters : public FVertexFactoryShaderParameters
{
public:
	virtual void Bind(const FShaderParameterMap& ParameterMap)
	{
		LocalToWorldParameter.Bind( ParameterMap, TEXT("LocalToWorld") );
		WorldToLocalParameter.Bind( ParameterMap, TEXT("WorldToLocal"), TRUE );
		AlphaAdjustmentParameter.Bind( ParameterMap, TEXT("LODAlphaAdjustment"), TRUE );
		WindMatrixOffsetParameter.Bind( ParameterMap, TEXT("WindMatrixOffset"), TRUE );
		WindMatricesParameter.Bind( ParameterMap, TEXT("WindMatrices"), TRUE );
		RotationOnlyMatrixParameter.Bind( ParameterMap, TEXT("RotationOnlyMatrix"), TRUE );
		LeafRockAnglesParameter.Bind( ParameterMap, TEXT("LeafRockAngles"), TRUE );
		LeafRustleAnglesParameter.Bind( ParameterMap, TEXT("LeafRustleAngles"), TRUE );
		CameraAlignMatrixParameter.Bind( ParameterMap, TEXT("CameraAlignMatrix"), TRUE );
		LeafAngleScalarsParameter.Bind( ParameterMap, TEXT("LeafAngleScalars"), TRUE );
		IntermediateBranchFrondFadingValuesParameter.Bind( ParameterMap, TEXT("IntermediateBranchFrondFadingValues"), TRUE );
	}

	virtual void Serialize(FArchive& Ar)
	{
		Ar << LocalToWorldParameter;
		Ar << WorldToLocalParameter;
		Ar << AlphaAdjustmentParameter;
		Ar << WindMatrixOffsetParameter;
		Ar << WindMatricesParameter;
		Ar << RotationOnlyMatrixParameter;
		Ar << LeafRockAnglesParameter;
		Ar << LeafRustleAnglesParameter;
		Ar << CameraAlignMatrixParameter;
		Ar << LeafAngleScalarsParameter;
		Ar << IntermediateBranchFrondFadingValuesParameter;
	}

	virtual void Set(FShader* VertexShader,const FVertexFactory* VertexFactory,const FSceneView* View) const
	{
		// The retail Set reads the members of the most derived factory; a parameter is only bound in shaders compiled for a factory
		// type that owns the member (billboard = base class only, branch, leaf card/mesh).
		const FSpeedTreeVertexFactory* SpeedTreeVertexFactory = (const FSpeedTreeVertexFactory*)VertexFactory;
		FSpeedTreeBranchVertexFactory* BranchVertexFactory = (FSpeedTreeBranchVertexFactory*)VertexFactory;
		FSpeedTreeLeafCardVertexFactory* LeafVertexFactory = (FSpeedTreeLeafCardVertexFactory*)VertexFactory;

		if( AlphaAdjustmentParameter.IsBound() )
		{
			SetVertexShaderValue( VertexShader->GetVertexShader(), AlphaAdjustmentParameter, SpeedTreeVertexFactory->GetAlphaAdjustment() );
		}
		if( RotationOnlyMatrixParameter.IsBound() )
		{
			SetVertexShaderValue( VertexShader->GetVertexShader(), RotationOnlyMatrixParameter, SpeedTreeVertexFactory->GetRotationOnlyMatrix() );
		}
		if( WindMatrixOffsetParameter.IsBound() )
		{
			SetVertexShaderValue( VertexShader->GetVertexShader(), WindMatrixOffsetParameter, BranchVertexFactory->GetWindMatrixOffset() );
		}
		if( WindMatricesParameter.IsBound() )
		{
			// 3 wind matrices, 4 registers each
			SetVertexShaderValues( VertexShader->GetVertexShader(), WindMatricesParameter, (const FMatrix*)BranchVertexFactory->GetWindMatrices(), 3 );
		}
		if( LeafRockAnglesParameter.IsBound() )
		{
			SetVertexShaderValue( VertexShader->GetVertexShader(), LeafRockAnglesParameter, *(const FVector*)LeafVertexFactory->GetLeafRockAngles() );
		}
		if( LeafRustleAnglesParameter.IsBound() )
		{
			SetVertexShaderValue( VertexShader->GetVertexShader(), LeafRustleAnglesParameter, *(const FVector*)LeafVertexFactory->GetLeafRustleAngles() );
		}
		if( CameraAlignMatrixParameter.IsBound() )
		{
			// the upper 3 rows of the matrix: 3 registers of FVector4 (exe 0x10ECFCB0 with 3 elements)
			const FMatrix& CameraAlignMatrix = LeafVertexFactory->GetCameraAlignMatrix();
			SetVertexShaderValues<FVector4>( VertexShader->GetVertexShader(), CameraAlignMatrixParameter, (const FVector4*)&CameraAlignMatrix, 3 );
		}
		if( LeafAngleScalarsParameter.IsBound() )
		{
			SetVertexShaderValue( VertexShader->GetVertexShader(), LeafAngleScalarsParameter, LeafVertexFactory->GetLeafAngleScalars() );
		}
		if( IntermediateBranchFrondFadingValuesParameter.IsBound() )
		{
			SetVertexShaderValue( VertexShader->GetVertexShader(), IntermediateBranchFrondFadingValuesParameter, BranchVertexFactory->GetIntermediateBranchFrondFadingValues() );
		}
	}

	virtual void SetLocalTransforms(FShader* VertexShader,const FMatrix& LocalToWorld,const FMatrix& WorldToLocal) const
	{
		SetVertexShaderValue( VertexShader->GetVertexShader(), LocalToWorldParameter, LocalToWorld );
		// WorldToLocal is a float3x3 in the shaders: 3 registers (rows) of FVector4 (exe 0x11086E00)
		SetVertexShaderValues<FVector4>( VertexShader->GetVertexShader(), WorldToLocalParameter, (const FVector4*)&WorldToLocal, 3 );
	}

private:
	FShaderParameter LocalToWorldParameter;
	FShaderParameter WorldToLocalParameter;
	FShaderParameter AlphaAdjustmentParameter;
	FShaderParameter WindMatrixOffsetParameter;
	FShaderParameter WindMatricesParameter;
	FShaderParameter RotationOnlyMatrixParameter;
	FShaderParameter LeafRockAnglesParameter;
	FShaderParameter LeafRustleAnglesParameter;
	FShaderParameter CameraAlignMatrixParameter;
	FShaderParameter LeafAngleScalarsParameter;
	FShaderParameter IntermediateBranchFrondFadingValuesParameter;
};

// PORT3240: the retail type registrations (static init 0x11C74E10 / 0x11C74E40 / 0x11C74E70 / 0x11C74EA0): used with materials TRUE,
// static lighting TRUE, min package version 487 (VER_SPEEDTREE_BRANCHFROND_CROSSFADING), min licensee 0. The base class FSpeedTreeVertexFactory
// is the BILLBOARD factory (type name "FSpeedTreeVertexFactory", file "SpeedTreeBillboardVertexFactory").
IMPLEMENT_VERTEX_FACTORY_TYPE(FSpeedTreeVertexFactory, FSpeedTreeVertexFactoryShaderParameters, "SpeedTreeBillboardVertexFactory", TRUE, TRUE, VER_SPEEDTREE_BRANCHFROND_CROSSFADING, 0);
IMPLEMENT_VERTEX_FACTORY_TYPE(FSpeedTreeBranchVertexFactory, FSpeedTreeVertexFactoryShaderParameters, "SpeedTreeBranchVertexFactory", TRUE, TRUE, VER_SPEEDTREE_BRANCHFROND_CROSSFADING, 0);
IMPLEMENT_VERTEX_FACTORY_TYPE(FSpeedTreeLeafCardVertexFactory, FSpeedTreeVertexFactoryShaderParameters, "SpeedTreeLeafCardVertexFactory", TRUE, TRUE, VER_SPEEDTREE_BRANCHFROND_CROSSFADING, 0);
IMPLEMENT_VERTEX_FACTORY_TYPE(FSpeedTreeLeafMeshVertexFactory, FSpeedTreeVertexFactoryShaderParameters, "SpeedTreeLeafMeshVertexFactory", TRUE, TRUE, VER_SPEEDTREE_BRANCHFROND_CROSSFADING, 0);

#endif // WITH_SPEEDTREE
