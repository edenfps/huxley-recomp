/*=============================================================================
	LocalVertexFactoryShaderParms.cpp: Local vertex factory shader parameters
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "LocalVertexFactoryShaderParms.h"

void FLocalVertexFactoryShaderParameters::Bind(const FShaderParameterMap& ParameterMap)
{
	LocalToWorldParameter.Bind(ParameterMap,TEXT("LocalToWorld"));
	WorldToLocalParameter.Bind(ParameterMap,TEXT("WorldToLocal"),TRUE);
}

void FLocalVertexFactoryShaderParameters::Serialize(FArchive& Ar)
{
	Ar << LocalToWorldParameter;
	Ar << WorldToLocalParameter;
}

void FLocalVertexFactoryShaderParameters::Set(FShader* VertexShader,const FVertexFactory* VertexFactory,const FSceneView* View) const
{	
}

void FLocalVertexFactoryShaderParameters::SetLocalTransforms(FShader* VertexShader,const FMatrix& LocalToWorld,const FMatrix& WorldToLocal) const
{
	SetVertexShaderValue(VertexShader->GetVertexShader(),LocalToWorldParameter,LocalToWorld);
	// PORT3240: retail 0x11086E00 sets the first three rows of WorldToLocal (3 registers, asserted)
	SetVertexShaderValues(VertexShader->GetVertexShader(),WorldToLocalParameter,(const FVector4*)&WorldToLocal,3);
}
