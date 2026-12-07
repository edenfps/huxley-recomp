/*=============================================================================
	D3D9Drv.h: Public D3D RHI definitions.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#ifndef _INC_D3D9DRV
#define _INC_D3D9DRV

// D3D headers.
#pragma pack(push,8)
#define D3D_OVERLOADS 1
#include "../../../External/DirectX10/Include/d3d9.h"
#include "../../../External/DirectX10/Include/d3dx9.h"
#undef DrawText
#pragma pack(pop)

/** This is a macro that casts a dynamically bound RHI reference to the appropriate D3D type. */
#define DYNAMIC_CAST_D3DRESOURCE(Type,Name) \
	FD3D9##Type* Name = (FD3D9##Type*)Name##RHI;

// D3D RHI public headers.
#include "D3D9Util.h"
#include "D3D9State.h"
#include "D3D9Resources.h"
#include "D3D9RenderTarget.h"
#include "D3D9Viewport.h"
#include "D3D9MeshUtils.h"

/** A D3D event query resource. */
class FD3D9EventQuery : public FRenderResource
{
public:

	/** Initialization constructor. */
	FD3D9EventQuery(FD3D9DynamicRHI* InD3DRHI):
		D3DRHI(InD3DRHI)
	{
	}

	/** Issues an event for the query to poll. */
	void IssueEvent();

	/** Waits for the event query to finish. */
	void WaitForCompletion();

	// FRenderResource interface.
	virtual void InitDynamicRHI();
	virtual void ReleaseDynamicRHI();

private:
	FD3D9DynamicRHI* D3DRHI;
	TRefCountPtr<IDirect3DQuery9> Query;
};

/** Reuses vertex declarations that are identical. */
class FD3D9VertexDeclarationCache
{
public:

	/** Key used to map a set of vertex element definitions to an IDirect3DVertexDeclaration9 resource */
	class FKey
	{
	public:
		/** Initialization constructor. */
		FKey(const FVertexDeclarationElementList& InElements);

		/**
		* @return TRUE if the decls are the same
		* @param Other - instance to compare against
		*/
		UBOOL operator == (const FKey &Other);

		// Accessors.
		D3DVERTEXELEMENT9* GetVertexElements() 
		{ 
			return &VertexElements(0);
		}
		const D3DVERTEXELEMENT9* GetVertexElements() const
		{ 
			return &VertexElements(0);
		}

		/** @return hash value for this type */
		friend DWORD GetTypeHash(const FKey &Key)
		{
			return Key.Hash;
		}

	private:
		/** array of D3D vertex elements */
		TStaticArray<D3DVERTEXELEMENT9,MaxVertexElementCount + 1> VertexElements;
		/** hash value based on vertex elements */
		DWORD Hash;
	};

	/** Initialization constructor. */
	FD3D9VertexDeclarationCache(FD3D9DynamicRHI* InD3DRHI):
		D3DRHI(InD3DRHI)
	{}

	/**
	 * Get a vertex declaration
	 * Tries to find the decl within the set. Creates a new one if it doesn't exist
	 * @param Declaration - key containing the vertex elements
	 * @return D3D vertex decl object
	 */
	FD3D9VertexDeclaration* GetVertexDeclaration(const FKey& Declaration);

private:

	FD3D9DynamicRHI* D3DRHI;

	/** maps key consisting of vertex elements to the D3D decl */
	TMap<FKey, TRefCountPtr<FD3D9VertexDeclaration> > VertexDeclarationMap;
};

/** The interface which is implemented by the dynamically bound RHI. */
class FD3D9DynamicRHI : public FDynamicRHI
{
public:

	friend class FD3D9Viewport;
	friend class FD3D9EventQuery;

	/** Initialization constructor. */
	FD3D9DynamicRHI();

	/** Destructor. */
	~FD3D9DynamicRHI();

	/** Reinitializes the D3D device upon a viewport change. */
	void UpdateD3DDeviceFromViewports();

	/**
	 * Reads a D3D query's data into the provided buffer.
	 * @param Query - The D3D query to read data from.
	 * @param Data - The buffer to read the data into.
	 * @param DataSize - The size of the buffer.
	 * @param bWait - If TRUE, it will wait for the query to finish.
	 * @return TRUE if the query finished.
	 */
	UBOOL GetQueryData(IDirect3DQuery9* Query,void* Data,SIZE_T DataSize,UBOOL bWait);

	// The RHI methods are defined as virtual functions in URenderHardwareInterface.
	#define DEFINE_RHIMETHOD(Type,Name,ParameterTypesAndNames,ParameterNames,ReturnStatement,NullImplementation) virtual Type Name ParameterTypesAndNames
	#include "RHIMethods.h"
	#undef DEFINE_RHIMETHOD

	// Reference counting API for the different resource types.
	#define IMPLEMENT_DYNAMICRHI_REFCOUNTING_FORTYPE(Type,ParentType) \
		virtual void AddResourceRef(TDynamicRHIResource<RRT_##Type>* ReferenceRHI) \
		{ \
			DYNAMIC_CAST_D3DRESOURCE(Type,Reference); \
			Reference->AddRef(); \
		} \
		virtual void RemoveResourceRef(TDynamicRHIResource<RRT_##Type>* ReferenceRHI) \
		{ \
			DYNAMIC_CAST_D3DRESOURCE(Type,Reference); \
			Reference->Release(); \
		}

	ENUM_RHI_RESOURCE_TYPES(IMPLEMENT_DYNAMICRHI_REFCOUNTING_FORTYPE);

	#undef IMPLEMENT_DYNAMICRHI_REFCOUNTING_FORTYPE

	// Accessors.
	IDirect3DDevice9* GetDevice() const
	{
		return Direct3DDevice;
	}

	/** PORT3240: retail keeps this flag in a global (exe 0x123EDDC0) that FFullScreenMovieBink::Tick (0x10A49AB0) reads and sets. */
	UBOOL IsDeviceLostFlagSet() const
	{
		return bDeviceLost;
	}
	void SetDeviceLostFlag()
	{
		bDeviceLost = TRUE;
	}

private:

	/** The number of bytes in each shader register. */
	static const UINT NumBytesPerShaderRegister = sizeof(FLOAT) * 4;

	/** The global D3D interface. */
	TRefCountPtr<IDirect3D9> Direct3D;

	/** The global D3D device. */
	TRefCountPtr<IDirect3DDevice9> Direct3DDevice;

	/** The global D3D device's back buffer. */
	TRefCountPtr<FD3D9Surface> BackBuffer;

	/** A list of all viewport RHIs that have been created. */
	TArray<FD3D9Viewport*> Viewports;

	/** The viewport which is currently being drawn. */
	TRefCountPtr<FD3D9Viewport> DrawingViewport;

	/** True if the application has lost D3D device access. */
	UBOOL bDeviceLost;

	/** The width of the D3D device's back buffer. */
	UINT DeviceSizeX;

	/** The height of the D3D device's back buffer. */
	UINT DeviceSizeY;

	/** The window handle associated with the D3D device. */
	HWND DeviceWindow;

	/** True if the D3D device is in fullscreen mode. */
	UBOOL bIsFullscreenDevice;

	/** Indicates support for Nvidia's Depth Bounds Test through a driver hack in D3D. */
	UBOOL bDepthBoundsHackSupported;

	/** An event used to track the GPU's progress. */
	FD3D9EventQuery FrameSyncEvent;

	/** The vertex declarations that have been created for this device. */
	FD3D9VertexDeclarationCache VertexDeclarationCache;

	// Information about pending BeginDraw[Indexed]PrimitiveUP calls.
	UBOOL PendingBegunDrawPrimitiveUP;
	TArray<BYTE> PendingDrawPrimitiveUPVertexData;
	UINT PendingNumVertices;
	UINT PendingVertexDataStride;
	TArray<BYTE> PendingDrawPrimitiveUPIndexData;
	UINT PendingPrimitiveType;
	UINT PendingNumPrimitives;
	UINT PendingMinVertexIndex;
	UINT PendingIndexDataStride;

	/** The currently bound render target's pixel format. */
	EPixelFormat CurrentRenderTargetFormat;

	/** Retail 0x123EDDC4/0x12370790/0x12370794: adapter, device type and display format the device was created with (used for CheckDeviceFormat queries). */
	UINT CreatedAdapterIndex;
	D3DDEVTYPE CreatedDeviceType;
	D3DFORMAT CreatedDisplayFormat;

	/** Retail 0x123EDD68: the PCI vendor ID of the GPU the device was created on. */
	DWORD GPUVendorID;

	/** Retail 0x12370784: TRUE if the device supports A16B16G16R16F render targets. */
	UBOOL bFloatingPointRenderTargetsSupported;

	/** Retail 0x123EDDA4: the presentation interval (vsync) the device was created with. */
	UBOOL bCachedVSync;

	/** Retail 0x123EDDEC: the value of GSystemSettings.bAllowFloatingPointRenderTargets the device was created with. */
	UBOOL bCachedAllowFloatingPointRenderTargets;

	/** Retail 0x110CFA10: sets the floating point pixel formats from the floating point render target settings. */
	void UpdateFloatRenderTargetFormats();

	/**
	 * Cleanup the D3D device.
	 * This function must be called from the main game thread.
	 */
	void CleanupD3DDevice();
};

#endif

