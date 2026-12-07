/*=============================================================================
	ScreenRendering.cpp: D3D render target implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "ScreenRendering.h"

/** Vertex declaration for screen-space rendering. */
TGlobalResource<FScreenVertexDeclaration> GScreenVertexDeclaration;

// Shader implementations.
IMPLEMENT_SHADER_TYPE(,FScreenPixelShader,TEXT("ScreenPixelShader"),TEXT("Main"),SF_Pixel,0,0);
IMPLEMENT_SHADER_TYPE(,FScreenVertexShader,TEXT("ScreenVertexShader"),TEXT("Main"),SF_Vertex,0,0);

/** PORT3240: retail 0x123EBA0C, a plain 16-byte bound shader state value (atexit dtor 0x11C9CF80), used only by DrawScreenQuad (0x11085C80). */
FBoundShaderStateRHIRef ScreenBoundShaderState;

/**
 * PORT3240: drops ScreenBoundShaderState when the RHI releases its resources (the dynamic RHI's references must not outlive it; the
 * retail static RHI needs no such step).
 */
class FScreenBoundShaderStateReleaser : public FRenderResource
{
public:
	virtual void ReleaseRHI()
	{
		ScreenBoundShaderState.SafeRelease();
	}
};
static TGlobalResource<FScreenBoundShaderStateReleaser> GScreenBoundShaderStateReleaser;

/**
 * Draws a texture rectangle on the screen using normalized (-1 to 1) device coordinates.
 */
void DrawScreenQuad( FLOAT X0, FLOAT Y0, FLOAT U0, FLOAT V0, FLOAT X1, FLOAT Y1, FLOAT U1, FLOAT V1, const FTexture* Texture )
{ 
    // Set the screen vertex shader.
    TShaderMapRef<FScreenVertexShader> ScreenVertexShader(GetGlobalShaderMap());

    // Set the screen pixel shader.
    TShaderMapRef<FScreenPixelShader> ScreenPixelShader(GetGlobalShaderMap());
    ScreenPixelShader->SetParameters(Texture);

    // PORT3240: retail 0x11085CF2..0x11085D86 also recreates it when it was created for another shader platform
    if (!IsValidRef(ScreenBoundShaderState) || ScreenBoundShaderState.GetPlatform() != (INT)GRHIShaderPlatform)
    {
        DWORD Strides[MaxVertexElementCount];
        appMemzero(Strides, sizeof(Strides));
        Strides[0] = sizeof(FScreenVertex);

        ScreenBoundShaderState = RHICreateBoundShaderState(GScreenVertexDeclaration.VertexDeclarationRHI,Strides,ScreenVertexShader->GetVertexShader(),ScreenPixelShader->GetPixelShader());
    }

    RHISetBoundShaderState( ScreenBoundShaderState);

    // Generate the vertices used
    FScreenVertex Vertices[4];

    Vertices[0].Position.X = X1;
    Vertices[0].Position.Y = Y0;
    Vertices[0].UV.X       = U1;
    Vertices[0].UV.Y       = V0;

    Vertices[1].Position.X = X1;
    Vertices[1].Position.Y = Y1;
    Vertices[1].UV.X       = U1;
    Vertices[1].UV.Y       = V1;

    Vertices[2].Position.X = X0;
    Vertices[2].Position.Y = Y0;
    Vertices[2].UV.X       = U0;
    Vertices[2].UV.Y       = V0;

    Vertices[3].Position.X = X0;
    Vertices[3].Position.Y = Y1;
    Vertices[3].UV.X       = U0;
    Vertices[3].UV.Y       = V1;

    RHIDrawPrimitiveUP(PT_TriangleStrip,2,Vertices,sizeof(Vertices[0]));
}
