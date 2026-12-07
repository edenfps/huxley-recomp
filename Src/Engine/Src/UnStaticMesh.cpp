/*=============================================================================
	UnStaticMesh.cpp: Static mesh class implementation.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"
#include "UnLazyLoad3240.h"
#include "EngineDecalClasses.h"
#include "EnginePhysicsClasses.h"
#include "UnStaticMeshLegacy.h"

IMPLEMENT_CLASS(AStaticMeshActorBase);
IMPLEMENT_CLASS(AStaticMeshActor);
IMPLEMENT_CLASS(AStaticMeshCollectionActor);
IMPLEMENT_CLASS(ADynamicSMActor);
IMPLEMENT_CLASS(UStaticMesh);

// PORT3240: retail layout (UStaticMesh class size 252 from 0x10C2F070; ctor 0x10C2E690 zeroes +0xE8..+0xF0 (Users) and +0xF8 (fence)).
static_assert( offsetof(UStaticMesh,Users) == 0xE8, "UStaticMesh::Users must be at retail +0xE8" );
static_assert( offsetof(UStaticMesh,InternalVersion) == 0xF4, "UStaticMesh::InternalVersion must be at retail +0xF4" );
static_assert( offsetof(UStaticMesh,ReleaseResourcesFence) == 0xF8, "UStaticMesh::ReleaseResourcesFence must be at retail +0xF8" );
static_assert( sizeof(UStaticMesh) == 252, "UStaticMesh size must match retail" );
static_assert( offsetof(UStaticMesh,LODModels) == 0x44, "UStaticMesh::LODModels must be at retail +0x44" );
// PORT3240: retail LODModels element (exe 0x10C30B10 / 0x10C1F460 / 0x10C1F390): 36 byte polymorphic wrapper, render data at +28
static_assert( offsetof(FStaticMeshLODWrapper,AsyncLoadObject) == 4, "FStaticMeshLODWrapper::AsyncLoadObject must be at retail +4" );
static_assert( offsetof(FStaticMeshLODWrapper,DataOffset) == 8, "FStaticMeshLODWrapper::DataOffset must be at retail +8" );
static_assert( offsetof(FStaticMeshLODWrapper,DataSize) == 12, "FStaticMeshLODWrapper::DataSize must be at retail +12" );
static_assert( offsetof(FStaticMeshLODWrapper,Archive) == 16, "FStaticMeshLODWrapper::Archive must be at retail +16" );
static_assert( offsetof(FStaticMeshLODWrapper,DataLoader) == 20, "FStaticMeshLODWrapper::DataLoader must be at retail +20" );
static_assert( offsetof(FStaticMeshLODWrapper,Data) == 28, "FStaticMeshLODWrapper::Data must be at retail +28" );
static_assert( offsetof(FStaticMeshLODWrapper,Owner) == 32, "FStaticMeshLODWrapper::Owner must be at retail +32" );

/*-----------------------------------------------------------------------------
	FStaticMeshTriangleBulkData (FStaticMeshTriangle version of bulk data)
-----------------------------------------------------------------------------*/

/**
 * Returns size in bytes of single element.
 *
 * @return Size in bytes of single element
 */
INT FStaticMeshTriangleBulkData::GetElementSize() const
{
	return sizeof(FStaticMeshTriangle);
} 

/**
 * Serializes an element at a time allowing and dealing with endian conversion and backward compatiblity.
 *
 * @warning BulkSerialize: FStaticMeshTriangle is serialized as memory dump
 * See TArray::BulkSerialize for detailed description of implied limitations.
 * 
 * @param Ar			Archive to serialize with
 * @param Data			Base pointer to data
 * @param ElementIndex	Element index to serialize
 */
void FStaticMeshTriangleBulkData::SerializeElement( FArchive& Ar, void* Data, INT ElementIndex )
{
	FStaticMeshTriangle& StaticMeshTriangle = *((FStaticMeshTriangle*)Data + ElementIndex);
	if( Ar.Ver() < VER_REPLACED_LAZY_ARRAY_WITH_UNTYPED_BULK_DATA )
	{
		Ar << StaticMeshTriangle.Vertices[0];
		Ar << StaticMeshTriangle.Vertices[1];
		Ar << StaticMeshTriangle.Vertices[2];
		Ar << StaticMeshTriangle.NumUVs;

		for( INT UVIndex=0; UVIndex<StaticMeshTriangle.NumUVs; UVIndex++ )
		{
			Ar << StaticMeshTriangle.UVs[0][UVIndex];
			Ar << StaticMeshTriangle.UVs[1][UVIndex];
			Ar << StaticMeshTriangle.UVs[2][UVIndex];
		}

		Ar << StaticMeshTriangle.Colors[0];
		Ar << StaticMeshTriangle.Colors[1];
		Ar << StaticMeshTriangle.Colors[2];

		Ar << StaticMeshTriangle.MaterialIndex;
		Ar << StaticMeshTriangle.SmoothingMask;
	}
	else
	{
		Ar << StaticMeshTriangle.Vertices[0];
		Ar << StaticMeshTriangle.Vertices[1];
		Ar << StaticMeshTriangle.Vertices[2];

		if( Ar.Ver() < VER_FIXED_TRIANGLE_BULK_DATA_SERIALIZATION )
		{
			for( INT UVIndex=0; UVIndex<8; UVIndex++ )
			{
				Ar << StaticMeshTriangle.UVs[0][UVIndex];
				Ar << StaticMeshTriangle.UVs[1][UVIndex];
				Ar << StaticMeshTriangle.UVs[2][UVIndex];
			}
		}
		else
		{
			for( INT VertexIndex=0; VertexIndex<3; VertexIndex++ )
			{
				for( INT UVIndex=0; UVIndex<8; UVIndex++ )
				{
					Ar << StaticMeshTriangle.UVs[VertexIndex][UVIndex];
				}
			}
		}

		Ar << StaticMeshTriangle.Colors[0];
		Ar << StaticMeshTriangle.Colors[1];
		Ar << StaticMeshTriangle.Colors[2];
		Ar << StaticMeshTriangle.MaterialIndex;
		Ar << StaticMeshTriangle.SmoothingMask;
		Ar << StaticMeshTriangle.NumUVs;
	}
}

/**
 * Returns whether single element serialization is required given an archive. This e.g.
 * can be the case if the serialization for an element changes and the single element
 * serialization code handles backward compatibility.
 */
UBOOL FStaticMeshTriangleBulkData::RequiresSingleElementSerialization( FArchive& Ar )
{
	if( Ar.Ver() < VER_FIXED_TRIANGLE_BULK_DATA_SERIALIZATION )
	{
		return TRUE;
	}
	else
	{
		return FALSE;
	}
}

/** The implementation of the static mesh position-only vertex data storage type. */
class FPositionVertexData :
	public FStaticMeshVertexDataInterface,
	public TResourceArray<FPositionVertex,TRUE,VERTEXBUFFER_ALIGNMENT>
{
public:

	typedef TResourceArray<FPositionVertex,TRUE,VERTEXBUFFER_ALIGNMENT> ArrayType;

	virtual void ResizeBuffer(UINT NumVertices)
	{
		if((UINT)ArrayType::Num() < NumVertices)
		{
			// Enlarge the array.
			ArrayType::Add(NumVertices - ArrayType::Num());
		}
		else if((UINT)ArrayType::Num() > NumVertices)
		{
			// Shrink the array.
			ArrayType::Remove(NumVertices,ArrayType::Num() - NumVertices);
		}
	}
	virtual UINT GetStride() const
	{
		return sizeof(FPositionVertex);
	}
	virtual BYTE* GetDataPointer()
	{
		return (BYTE*)&(*this)(0);
	}
	virtual FResourceArrayInterface* GetResourceArray()
	{
		return this;
	}
	virtual void Serialize(FArchive& Ar)
	{
		TResourceArray<FPositionVertex,TRUE,VERTEXBUFFER_ALIGNMENT>::BulkSerialize(Ar);
	}
};

/*-----------------------------------------------------------------------------
	FPositionVertexBuffer
-----------------------------------------------------------------------------*/

FPositionVertexBuffer::FPositionVertexBuffer():
	VertexData(NULL),
	Data(NULL)
{}

FPositionVertexBuffer::~FPositionVertexBuffer()
{
	CleanUp();
}

/** Delete existing resources */
void FPositionVertexBuffer::CleanUp()
{
	if (VertexData)
	{
		delete VertexData;
		VertexData = NULL;
	}
}

/**
* Initializes the buffer with the given vertices, used to convert legacy layouts.
* @param InVertices - The vertices to initialize the buffer with.
*/
void FPositionVertexBuffer::Init(const FLegacyStaticMeshVertexBuffer& InVertexBuffer)
{
	NumVertices = InVertexBuffer.GetNumVertices();

	// Allocate the vertex data storage type.
	AllocateData();

	// Allocate the vertex data buffer.
	VertexData->ResizeBuffer(NumVertices);
	Data = VertexData->GetDataPointer();

	// Copy the vertices into the buffer.
	for(UINT VertexIndex = 0;VertexIndex < InVertexBuffer.GetNumVertices();VertexIndex++)
	{
		VertexPosition(VertexIndex) = InVertexBuffer.VertexPosition(VertexIndex);
	}
}

/**
 * Initializes the buffer with the given vertices, used to convert legacy layouts.
 * @param InVertices - The vertices to initialize the buffer with.
 */
void FPositionVertexBuffer::Init(const TArray<FStaticMeshBuildVertex>& InVertices)
{
	NumVertices = InVertices.Num() * 2;

	// Allocate the vertex data storage type.
	AllocateData();

	// Allocate the vertex data buffer.
	VertexData->ResizeBuffer(NumVertices);
	Data = VertexData->GetDataPointer();

	// Copy the vertices into the buffer.
	for(INT VertexIndex = 0;VertexIndex < InVertices.Num();VertexIndex++)
	{
		const FStaticMeshBuildVertex& SourceVertex = InVertices(VertexIndex);
		for(INT Extruded = 0;Extruded < 2;Extruded++)
		{
			const UINT DestVertexIndex = (Extruded ? InVertices.Num() : 0) + VertexIndex ;
			VertexPosition(DestVertexIndex) = SourceVertex.Position;
		}
	}
}

/**
* Removes the cloned vertices used for extruding shadow volumes.
* @param NumVertices - The real number of static mesh vertices which should remain in the buffer upon return.
*/
void FPositionVertexBuffer::RemoveShadowVolumeVertices(UINT InNumVertices)
{
	check(VertexData);
	VertexData->ResizeBuffer(InNumVertices);
	NumVertices = InNumVertices;

	// Make a copy of the vertex data pointer.
	Data = VertexData->GetDataPointer();
}

/** Serializer. */
FArchive& operator<<(FArchive& Ar,FPositionVertexBuffer& VertexBuffer)
{
	Ar << VertexBuffer.Stride << VertexBuffer.NumVertices;

	if(Ar.IsLoading())
	{
		// Allocate the vertex data storage type.
		VertexBuffer.AllocateData();
	}

	// Serialize the vertex data.
	check( VertexBuffer.VertexData ); // TTP 67140
	VertexBuffer.VertexData->Serialize(Ar);

	// Make a copy of the vertex data pointer.
	VertexBuffer.Data = VertexBuffer.VertexData->GetDataPointer();

	return Ar;
}

/**
* Specialized assignment operator, only used when importing LOD's.  
*/
void FPositionVertexBuffer::operator=(const FPositionVertexBuffer &Other)
{
	//VertexData doesn't need to be allocated here because Build will be called next,
	VertexData = NULL;
}

void FPositionVertexBuffer::InitRHI()
{
	check(VertexData);
	FResourceArrayInterface* ResourceArray = VertexData->GetResourceArray();
	if(ResourceArray->GetResourceDataSize())
	{
		// Create the vertex buffer.
		VertexBufferRHI = RHICreateVertexBuffer(ResourceArray->GetResourceDataSize(),ResourceArray,FALSE);
	}
}

void FPositionVertexBuffer::AllocateData()
{
	// Clear any old VertexData before allocating.
	CleanUp();

	VertexData = new FPositionVertexData;
	// Calculate the vertex stride.
	Stride = VertexData->GetStride();
}


/*-----------------------------------------------------------------------------
	FStaticMeshVertexBuffer
-----------------------------------------------------------------------------*/

/** The implementation of the static mesh vertex data storage type. */
template<typename VertexDataType>
class TStaticMeshVertexData :
	public FStaticMeshVertexDataInterface,
	public TResourceArray<VertexDataType,TRUE,VERTEXBUFFER_ALIGNMENT>
{
public:

	typedef TResourceArray<VertexDataType,TRUE,VERTEXBUFFER_ALIGNMENT> ArrayType;

	/**
	* Resizes the vertex data buffer, discarding any data which no longer fits.
	*
	* @param NumVertices - The number of vertices to allocate the buffer for.
	*/
	virtual void ResizeBuffer(UINT NumVertices)
	{
		if((UINT)ArrayType::Num() < NumVertices)
		{
			// Enlarge the array.
			ArrayType::Add(NumVertices - ArrayType::Num());
		}
		else if((UINT)ArrayType::Num() > NumVertices)
		{
			// Shrink the array.
			ArrayType::Remove(NumVertices,ArrayType::Num() - NumVertices);
		}
	}
	/**
	* @return stride of the vertex type stored in the resource data array
	*/
	virtual UINT GetStride() const
	{
		return sizeof(VertexDataType);
	}
	/**
	* @return BYTE pointer to the resource data array
	*/
	virtual BYTE* GetDataPointer()
	{
		return (BYTE*)&(*this)(0);
	}
	/**
	* @return resource array interface access
	*/
	virtual FResourceArrayInterface* GetResourceArray()
	{
		return this;
	}
	/**
	* Serializer for this class
	*
	* @param Ar - archive to serialize to
	* @param B - data to serialize
	*/
	virtual void Serialize(FArchive& Ar)
	{
		TResourceArray<VertexDataType,TRUE,VERTEXBUFFER_ALIGNMENT>::BulkSerialize(Ar);
	}
	/**
	* Assignment operator. This is currently the only method which allows for 
	* modifying an existing resource array
	*/
	TStaticMeshVertexData<VertexDataType>& operator=(const TArray<VertexDataType>& Other)
	{
		TResourceArray<VertexDataType,TRUE,VERTEXBUFFER_ALIGNMENT>::operator=(Other);
		return *this;
	}
};

FStaticMeshVertexBuffer::FStaticMeshVertexBuffer():
	VertexData(NULL),
	Data(NULL),
	bUseFullPrecisionUVs(FALSE)
{}

FStaticMeshVertexBuffer::~FStaticMeshVertexBuffer()
{
	CleanUp();
}

/** Delete existing resources */
void FStaticMeshVertexBuffer::CleanUp()
{
	delete VertexData;
	VertexData = NULL;
}

/**
* Initializes the buffer with the given vertices.
* @param InVertexBuffer - The legacy vertex buffer to copy data from.
*/
void FStaticMeshVertexBuffer::Init(const class FLegacyStaticMeshVertexBuffer& InVertexBuffer)
{
	NumTexCoords = InVertexBuffer.GetNumTexCoords();
	NumVertices = InVertexBuffer.GetNumVertices();

	// Allocate the vertex data storage type.
	AllocateData();

	// Allocate the vertex data buffer.
	VertexData->ResizeBuffer(NumVertices);
	Data = VertexData->GetDataPointer();

	// Copy the vertices into the buffer.
	for(UINT VertexIndex = 0;VertexIndex < InVertexBuffer.GetNumVertices();VertexIndex++)
	{
		VertexTangentX(VertexIndex) = InVertexBuffer.VertexTangentX(VertexIndex);
		VertexTangentZ(VertexIndex) = InVertexBuffer.VertexTangentZ(VertexIndex);

		// store the sign of the determinant in TangentZ.W
		VertexTangentZ(VertexIndex).Vector.W = GetBasisDeterminantSignByte( 
			InVertexBuffer.VertexTangentX(VertexIndex), InVertexBuffer.VertexTangentY(VertexIndex), InVertexBuffer.VertexTangentZ(VertexIndex) );

		VertexColor(VertexIndex) = InVertexBuffer.VertexColor(VertexIndex);
		for(UINT UVIndex = 0;UVIndex < NumTexCoords;UVIndex++)
		{
			SetVertexUV(VertexIndex,UVIndex,InVertexBuffer.VertexUV(VertexIndex,UVIndex));
		}
	}
}


/**
* Initializes the buffer with the given vertices.
* @param InVertices - The vertices to initialize the buffer with.
* @param InNumTexCoords - The number of texture coordinate to store in the buffer.
*/
void FStaticMeshVertexBuffer::Init(const TArray<FStaticMeshBuildVertex>& InVertices,UINT InNumTexCoords)
{
	NumTexCoords = InNumTexCoords;
	NumVertices = InVertices.Num() * 2;

	// Allocate the vertex data storage type.
	AllocateData();

	// Allocate the vertex data buffer.
	VertexData->ResizeBuffer(NumVertices);
	Data = VertexData->GetDataPointer();

	// Copy the vertices into the buffer.
	for(INT VertexIndex = 0;VertexIndex < InVertices.Num();VertexIndex++)
	{
		const FStaticMeshBuildVertex& SourceVertex = InVertices(VertexIndex);
		for(INT Extruded = 0;Extruded < 2;Extruded++)
		{
			const UINT DestVertexIndex = (Extruded ? InVertices.Num() : 0) + VertexIndex ;
			VertexTangentX(DestVertexIndex) = SourceVertex.TangentX;
			VertexTangentZ(DestVertexIndex) = SourceVertex.TangentZ;

			// store the sign of the determinant in TangentZ.W
			VertexTangentZ(DestVertexIndex).Vector.W = GetBasisDeterminantSignByte( 
				SourceVertex.TangentX, SourceVertex.TangentY, SourceVertex.TangentZ );

			VertexColor(DestVertexIndex) = SourceVertex.Color;
			for(UINT UVIndex = 0;UVIndex < NumTexCoords;UVIndex++)
			{
				SetVertexUV(DestVertexIndex,UVIndex,SourceVertex.UVs[UVIndex]);
			}
		}
	}
}

/**
* Removes the cloned vertices used for extruding shadow volumes.
* @param NumVertices - The real number of static mesh vertices which should remain in the buffer upon return.
*/
void FStaticMeshVertexBuffer::RemoveShadowVolumeVertices(UINT InNumVertices)
{
	check(VertexData);
	VertexData->ResizeBuffer(InNumVertices);
	NumVertices = InNumVertices;

	// Make a copy of the vertex data pointer.
	Data = VertexData->GetDataPointer();
}

/**
* Convert the existing data in this mesh from 16 bit to 32 bit UVs.
* Without rebuilding the mesh (loss of precision)
*/
template<INT NumTexCoordsT>
void FStaticMeshVertexBuffer::ConvertToFullPrecisionUVs()
{
	if( !bUseFullPrecisionUVs )
	{
		// create temp array to store 32 bit values
		TArray< TStaticMeshFullVertexFloat32UVs<NumTexCoordsT> > DestVertexData;
		// source vertices
		TStaticMeshVertexData< TStaticMeshFullVertexFloat16UVs<NumTexCoordsT> >& SrcVertexData = 
			*(TStaticMeshVertexData< TStaticMeshFullVertexFloat16UVs<NumTexCoordsT> >*)VertexData;
		// copy elements from source vertices to temp data
		DestVertexData.Add(SrcVertexData.Num());
		for( INT VertIdx=0; VertIdx < SrcVertexData.Num(); VertIdx++ )
		{
			TStaticMeshFullVertexFloat32UVs<NumTexCoordsT>& DestVert = DestVertexData(VertIdx);
			TStaticMeshFullVertexFloat16UVs<NumTexCoordsT>& SrcVert = SrcVertexData(VertIdx);		
			appMemcpy(&DestVert,&SrcVert,sizeof(FStaticMeshFullVertex));
			for( INT UVIdx=0; UVIdx < NumTexCoordsT; UVIdx++ )
			{
				DestVert.UVs[UVIdx] = FVector2D(SrcVert.UVs[UVIdx]);
			}
		}
		// force 32 bit UVs
		bUseFullPrecisionUVs = TRUE;
		AllocateData();
		*(TStaticMeshVertexData< TStaticMeshFullVertexFloat32UVs<NumTexCoordsT> >*)VertexData = DestVertexData;
		Data = VertexData->GetDataPointer();
		Stride = VertexData->GetStride();
	}
}

/** Serializer. */
FArchive& operator<<(FArchive& Ar,FStaticMeshVertexBuffer& VertexBuffer)
{
	Ar << VertexBuffer.NumTexCoords << VertexBuffer.Stride << VertexBuffer.NumVertices;

	if( Ar.Ver() >= VER_USE_FLOAT16_MESH_UVS )
	{
		Ar << VertexBuffer.bUseFullPrecisionUVs;								
	}

	if( Ar.IsLoading() )
	{
		// Allocate the vertex data storage type.
		VertexBuffer.AllocateData();
	}

	// Serialize the vertex data.
	check( VertexBuffer.VertexData ); // TTP 67140
	VertexBuffer.VertexData->Serialize(Ar);

	// Make a copy of the vertex data pointer.
	VertexBuffer.Data = VertexBuffer.VertexData->GetDataPointer();

	return Ar;
}

/**
* Specialized assignment operator, only used when importing LOD's.  
*/
void FStaticMeshVertexBuffer::operator=(const FStaticMeshVertexBuffer &Other)
{
	//VertexData doesn't need to be allocated here because Build will be called next,
	VertexData = NULL;
	bUseFullPrecisionUVs = Other.bUseFullPrecisionUVs;
}

void FStaticMeshVertexBuffer::InitRHI()
{
	check(VertexData);
	FResourceArrayInterface* ResourceArray = VertexData->GetResourceArray();
	if(ResourceArray->GetResourceDataSize())
	{
		// Create the vertex buffer.
		VertexBufferRHI = RHICreateVertexBuffer(ResourceArray->GetResourceDataSize(),ResourceArray,FALSE);
	}
}

void FStaticMeshVertexBuffer::AllocateData()
{
	// Clear any old VertexData before allocating.
	CleanUp();

	if( !bUseFullPrecisionUVs )
	{
		switch(NumTexCoords)
		{
		case 1: VertexData = new TStaticMeshVertexData< TStaticMeshFullVertexFloat16UVs<1> >; break;
		case 2: VertexData = new TStaticMeshVertexData< TStaticMeshFullVertexFloat16UVs<2> >; break;
		case 3: VertexData = new TStaticMeshVertexData< TStaticMeshFullVertexFloat16UVs<3> >; break;
		case 4: VertexData = new TStaticMeshVertexData< TStaticMeshFullVertexFloat16UVs<4> >; break;
		default: appErrorf(TEXT("Invalid number of texture coordinates"));
		};		
	}
	else
	{
		switch(NumTexCoords)
		{
		case 1: VertexData = new TStaticMeshVertexData< TStaticMeshFullVertexFloat32UVs<1> >; break;
		case 2: VertexData = new TStaticMeshVertexData< TStaticMeshFullVertexFloat32UVs<2> >; break;
		case 3: VertexData = new TStaticMeshVertexData< TStaticMeshFullVertexFloat32UVs<3> >; break;
		case 4: VertexData = new TStaticMeshVertexData< TStaticMeshFullVertexFloat32UVs<4> >; break;
		default: appErrorf(TEXT("Invalid number of texture coordinates"));
		};		
	}	

	// Calculate the vertex stride.
	Stride = VertexData->GetStride();
}

/*-----------------------------------------------------------------------------
	FShadowExtrusionVertexBuffer
-----------------------------------------------------------------------------*/

/** The implementation of the static mesh position-only vertex data storage type. */
class FStaticMeshShadowExtrusionVertexData :
	public FStaticMeshVertexDataInterface,
	public TResourceArray<FStaticMeshShadowExtrusionVertex,TRUE,VERTEXBUFFER_ALIGNMENT>
{
public:

	typedef TResourceArray<FStaticMeshShadowExtrusionVertex,TRUE,VERTEXBUFFER_ALIGNMENT> ArrayType;

	virtual void ResizeBuffer(UINT NumVertices)
	{
		if((UINT)ArrayType::Num() < NumVertices)
		{
			// Enlarge the array.
			ArrayType::Add(NumVertices - ArrayType::Num());
		}
		else if((UINT)ArrayType::Num() > NumVertices)
		{
			// Shrink the array.
			ArrayType::Remove(NumVertices,ArrayType::Num() - NumVertices);
		}
	}
	virtual UINT GetStride() const
	{
		return sizeof(FStaticMeshShadowExtrusionVertex);
	}
	virtual BYTE* GetDataPointer()
	{
		return (BYTE*)&(*this)(0);
	}
	virtual FResourceArrayInterface* GetResourceArray()
	{
		return this;
	}
	virtual void Serialize(FArchive& Ar)
	{
		TResourceArray<FStaticMeshShadowExtrusionVertex,TRUE,VERTEXBUFFER_ALIGNMENT>::BulkSerialize(Ar);
	}
};

/*-----------------------------------------------------------------------------
	FShadowExtrusionVertexBuffer
-----------------------------------------------------------------------------*/

/** 
* Default constructor. 
*/
FShadowExtrusionVertexBuffer::FShadowExtrusionVertexBuffer()
:	VertexData(NULL)
,	Data(NULL)
{
}

/** 
* Destructor. 
*/
FShadowExtrusionVertexBuffer::~FShadowExtrusionVertexBuffer()
{
	CleanUp();
}

/** 
* Delete existing resources 
*/
void FShadowExtrusionVertexBuffer::CleanUp()
{
	delete VertexData;
	VertexData = NULL;
}

/**
* Initializes the buffer with the given vertices, used to convert legacy layouts.
*
* @param InVertices - The vertices to initialize the buffer with.
*/
void FShadowExtrusionVertexBuffer::Init(const class FLegacyStaticMeshVertexBuffer& InVertexBuffer)
{
	NumVertices = InVertexBuffer.GetNumVertices();

	// Allocate the vertex data storage type.
	AllocateData();

	// Allocate the vertex data buffer.
	VertexData->ResizeBuffer(NumVertices);
	Data = VertexData->GetDataPointer();

	// Copy the vertices into the buffer.
	for(UINT VertexIndex = 0;VertexIndex < InVertexBuffer.GetNumVertices();VertexIndex++)
	{
		VertexShadowExtrusionPredicate(VertexIndex) = InVertexBuffer.VertexShadowExtrusionPredicate(VertexIndex);
	}
}

/**
* Initializes the buffer with the given vertices, used to convert legacy layouts.
*
* @param InVertices - The vertices to initialize the buffer with.
*/
void FShadowExtrusionVertexBuffer::Init(const TArray<FStaticMeshBuildVertex>& InVertices)
{
	NumVertices = InVertices.Num() * 2;

	// Allocate the vertex data storage type.
	AllocateData();

	// Allocate the vertex data buffer.
	VertexData->ResizeBuffer(NumVertices);
	Data = VertexData->GetDataPointer();

	// Copy the vertices into the buffer.
	for(INT VertexIndex = 0;VertexIndex < InVertices.Num();VertexIndex++)
	{
		const FStaticMeshBuildVertex& SourceVertex = InVertices(VertexIndex);
		for(INT Extruded = 0;Extruded < 2;Extruded++)
		{
			const UINT DestVertexIndex = (Extruded ? InVertices.Num() : 0) + VertexIndex ;
			VertexShadowExtrusionPredicate(DestVertexIndex) = Extruded ? 1.0f : 0.0f;
		}
	}
}

/**
* Removes the cloned vertices used for extruding shadow volumes.
*
* @param NumVertices - The real number of static mesh vertices which should remain in the buffer upon return.
*/
void FShadowExtrusionVertexBuffer::RemoveShadowVolumeVertices(UINT InNumVertices)
{
	check(VertexData);
	VertexData->ResizeBuffer(0);
	NumVertices = 0;
	Data = NULL;
}

/** 
* Serializer. 
* 
* @param Ar - archive to serialize with
* @param VertexBuffer - data to serialize to/from
* @return archive that was used
*/
FArchive& operator<<(FArchive& Ar,FShadowExtrusionVertexBuffer& VertexBuffer)
{
	Ar << VertexBuffer.Stride << VertexBuffer.NumVertices;

	if(Ar.IsLoading())
	{
		// Allocate the vertex data storage type.
		VertexBuffer.AllocateData();
	}

	// Serialize the vertex data.
	check( VertexBuffer.VertexData ); // 66995
	VertexBuffer.VertexData->Serialize(Ar);

	// Make a copy of the vertex data pointer.
	VertexBuffer.Data = VertexBuffer.VertexData->GetDataPointer();

	return Ar;
}

/**
* Specialized assignment operator, only used when importing LOD's. 
*
* @param Other - instance to copy from
*/
void FShadowExtrusionVertexBuffer::operator=(const FShadowExtrusionVertexBuffer &Other)
{
	VertexData = NULL;
}

/** 
* Initialize the vertex buffer rendering resource. Called by the render thread
*/ 
void FShadowExtrusionVertexBuffer::InitRHI()
{
	check(VertexData);
	FResourceArrayInterface* ResourceArray = VertexData->GetResourceArray();
	if(ResourceArray->GetResourceDataSize())
	{
		// Create the vertex buffer.
		VertexBufferRHI = RHICreateVertexBuffer(ResourceArray->GetResourceDataSize(),ResourceArray,FALSE);
	}
}

/** 
* Allocates the internal vertex data storage type. 
*/
void FShadowExtrusionVertexBuffer::AllocateData()
{
	// Clear any old VertexData before allocating.
	CleanUp();

	VertexData = new FStaticMeshShadowExtrusionVertexData;
	// Calculate the vertex stride.
	Stride = VertexData->GetStride();
}

/*-----------------------------------------------------------------------------
	FStaticMeshRenderData
-----------------------------------------------------------------------------*/

FStaticMeshRenderData::FStaticMeshRenderData()
:	Port3240_Reserved1344( 0 )				// exe 0x10C2DD90 +0x540
,	bResourcesInitialized( FALSE )			// exe 0x10C2DD90 +0x548
{
}

/**
 * Special serialize function passing the owning UObject along as required by FUnytpedBulkData
 * serialization.
 *
 * @param	Ar		Archive to serialize with
 * @param	Owner	UObject this structure is serialized within
 */
void FStaticMeshRenderData::Serialize( FArchive& Ar, UObject* Owner )
{
	if( Ar.Ver() < VER_REPLACED_LAZY_ARRAY_WITH_UNTYPED_BULK_DATA )
	{
		RawTriangles.SerializeLikeLazyArray( Ar, Owner );
	}
	else
	{
		RawTriangles.Serialize( Ar, Owner );
	}
	Ar << Elements;

	if(Ar.Ver() < VER_STATICMESH_VERTEXBUFFER_MERGE && Ar.IsLoading()) 
	{
		TArray<FStaticMeshBuildVertex> Vertices;

		if(Ar.Ver() < VER_USE_UMA_RESOURCE_ARRAY_MESH_DATA)
		{
			// load old vertex data
			TArray<FLegacyStaticMeshVertex> OldVertices;
			OldVertices.BulkSerialize( Ar );

			// Allocate the vertices.
			Vertices.Empty(OldVertices.Num());
			Vertices.AddZeroed(OldVertices.Num());

			// Copy the legacy vertex data into the vertex array.
			for(INT VertexIndex = 0;VertexIndex < Vertices.Num();VertexIndex++)
			{
				Vertices(VertexIndex).Position = OldVertices(VertexIndex).Position;
				Vertices(VertexIndex).TangentX = OldVertices(VertexIndex).TangentX;
				Vertices(VertexIndex).TangentY = OldVertices(VertexIndex).TangentY;
				Vertices(VertexIndex).TangentZ = OldVertices(VertexIndex).TangentZ;
			} 
		}
		else
		{
			// Load legacy position/tangent vertex buffers.
			FLegacyStaticMeshPositionVertexBuffer LegacyPositionVertexBuffer;
			FLegacyStaticMeshTangentVertexBuffer LegacyTangentVertexBuffer; 
			Ar << LegacyPositionVertexBuffer;
			Ar << LegacyTangentVertexBuffer;

			// Allocate the build vertices.
			Vertices.Empty(LegacyTangentVertexBuffer.Tangents.Num() / 3);
			Vertices.AddZeroed(LegacyTangentVertexBuffer.Tangents.Num() / 3);

			// Copy the legacy vertex data into the vertex array.
			for(INT VertexIndex = 0;VertexIndex < Vertices.Num();VertexIndex++)
			{
				Vertices(VertexIndex).Position = LegacyPositionVertexBuffer.Positions(VertexIndex).Position;
				Vertices(VertexIndex).TangentX = LegacyTangentVertexBuffer.Tangents(VertexIndex * 3 + 0);
				Vertices(VertexIndex).TangentY = LegacyTangentVertexBuffer.Tangents(VertexIndex * 3 + 1);
				Vertices(VertexIndex).TangentZ = LegacyTangentVertexBuffer.Tangents(VertexIndex * 3 + 2);
			}
		}

		// Load legacy UV buffers.
		TArray<FLegacyStaticMeshUVBuffer> LegacyUVBuffers;
		Ar << LegacyUVBuffers;

		// Copy the legacy UV data into the vertex array.
		const UINT NumTexCoords = Min<UINT>(LegacyUVBuffers.Num(),MAX_TEXCOORDS);
		for(UINT UVIndex = 0;UVIndex < NumTexCoords;UVIndex++)
		{
			for(INT VertexIndex = 0;VertexIndex < Vertices.Num();VertexIndex++)
			{
				Vertices(VertexIndex).UVs[UVIndex] = LegacyUVBuffers(UVIndex).UVs(VertexIndex);
			}
		}

		// Initialize the vertex buffer using the vertices extracted from the legacy data.
		VertexBuffer.Init(Vertices,NumTexCoords);
		// Init the position vertex buffer using the legacy vertex data
		PositionVertexBuffer.Init(Vertices);
		// Init the shadow vertex buffer using the legacy vertex data
		ShadowExtrusionVertexBuffer.Init(Vertices);

		NumVertices = Vertices.Num();
	} 
	else if (Ar.IsLoading() && Ar.Ver() < VER_SEPARATED_STATIC_MESH_POSITIONS)
	{
		FLegacyStaticMeshVertexBuffer LegacyVertexBuffer;
		Ar << LegacyVertexBuffer << NumVertices;
		// Initialize the vertex buffer using the vertices extracted from the legacy data.
		VertexBuffer.Init(LegacyVertexBuffer);
		// Init the position vertex buffer using the legacy vertex data
		PositionVertexBuffer.Init(LegacyVertexBuffer);
		// Init the shadow vertex buffer using the legacy vertex data
		ShadowExtrusionVertexBuffer.Init(LegacyVertexBuffer);
	}
	else if( Ar.Ver() < VER_SEPARATE_STATICMESH_SHADOWEXTRUSIONPREDICATE )
	{
		// Load the legacy vertex buffer with no position data
		FLegacyStaticMeshVertexBuffer LegacyVertexBufferNoPositions(FALSE);
		Ar << PositionVertexBuffer << LegacyVertexBufferNoPositions << NumVertices;
		// Initialize the vertex buffer using the vertices extracted from the legacy data.
		VertexBuffer.Init(LegacyVertexBufferNoPositions);
		// Init the shadow vertex buffer using the legacy vertex data
		ShadowExtrusionVertexBuffer.Init(LegacyVertexBufferNoPositions);
	}
	else
	{
		Ar	<< PositionVertexBuffer 
			<< VertexBuffer 
			<< ShadowExtrusionVertexBuffer 
			<< NumVertices;
	}

	// Revert to using 32 bit Float UVs on hardware that doesn't support rendering with 16 bit Float UVs 
	if( !GIsCooking && Ar.IsLoading() && !GVertexElementTypeSupport.IsSupported(VET_Half2) )
	{
		switch(VertexBuffer.GetNumTexCoords())
		{
		case 1:	VertexBuffer.ConvertToFullPrecisionUVs<1>(); break;
		case 2:	VertexBuffer.ConvertToFullPrecisionUVs<2>(); break;
		case 3:	VertexBuffer.ConvertToFullPrecisionUVs<3>(); break;
		case 4:	VertexBuffer.ConvertToFullPrecisionUVs<4>(); break;
		default: appErrorf(TEXT("Invalid number of texture coordinates"));
		}
	}

	Ar << IndexBuffer;
	Ar << WireframeIndexBuffer;
	Edges.BulkSerialize( Ar );
	Ar << ShadowTriangleDoubleSided;
}

INT FStaticMeshRenderData::GetTriangleCount() const
{
	INT NumTriangles = 0;
	for(INT ElementIndex = 0;ElementIndex < Elements.Num();ElementIndex++)
	{
		NumTriangles += Elements(ElementIndex).NumTriangles;
	}
	return NumTriangles;
}

/**
 * Initializes the LOD's render resources.
 * @param Parent Parent mesh
 */
void FStaticMeshRenderData::InitResources(UStaticMesh* Parent)
{
	// Initialize the vertex and index buffers.
	BeginInitResource(&IndexBuffer);
	if( WireframeIndexBuffer.Indices.Num() )
	{
		BeginInitResource(&WireframeIndexBuffer);
	}	
	BeginInitResource(&VertexBuffer);
	BeginInitResource(&PositionVertexBuffer);
	if( UEngine::ShadowVolumesAllowed() )
	{
		BeginInitResource(&ShadowExtrusionVertexBuffer);
	}	

	// Initialize the static mesh's vertex factory.

	TSetResourceDataContext<FLocalVertexFactory> VertexFactoryData(&VertexFactory);
	VertexFactoryData->PositionComponent = FVertexStreamComponent(
		&PositionVertexBuffer,
		STRUCT_OFFSET(FPositionVertex,Position),
		PositionVertexBuffer.GetStride(),
		VET_Float3
		);
	VertexFactoryData->TangentBasisComponents[0] = FVertexStreamComponent(
		&VertexBuffer,
		STRUCT_OFFSET(FStaticMeshFullVertex,TangentX),
		VertexBuffer.GetStride(),
		VET_PackedNormal
		);
	VertexFactoryData->TangentBasisComponents[1] = FVertexStreamComponent(
		&VertexBuffer,
		STRUCT_OFFSET(FStaticMeshFullVertex,TangentZ),
		VertexBuffer.GetStride(),
		VET_PackedNormal
		);
	VertexFactoryData->ColorComponent = FVertexStreamComponent(
		&VertexBuffer,
		STRUCT_OFFSET(FStaticMeshFullVertex,Color),
		VertexBuffer.GetStride(),
		VET_Color
		);

	VertexFactoryData->TextureCoordinates.Empty();

	if( !VertexBuffer.GetUseFullPrecisionUVs() )
	{
		for(UINT UVIndex = 0;UVIndex < VertexBuffer.GetNumTexCoords();UVIndex++)
		{
			VertexFactoryData->TextureCoordinates.AddItem(FVertexStreamComponent(
				&VertexBuffer,
				STRUCT_OFFSET(TStaticMeshFullVertexFloat16UVs<MAX_TEXCOORDS>,UVs) + sizeof(FVector2DHalf) * UVIndex,
				VertexBuffer.GetStride(),
				VET_Half2
				));
		}
		if(Parent->LightMapCoordinateIndex >= 0 && (UINT)Parent->LightMapCoordinateIndex < VertexBuffer.GetNumTexCoords())
		{
			VertexFactoryData->ShadowMapCoordinateComponent = FVertexStreamComponent(
				&VertexBuffer,
				STRUCT_OFFSET(TStaticMeshFullVertexFloat16UVs<MAX_TEXCOORDS>,UVs) + sizeof(FVector2DHalf) * Parent->LightMapCoordinateIndex,
				VertexBuffer.GetStride(),
				VET_Half2
				);
		}
	}
	else
	{
		for(UINT UVIndex = 0;UVIndex < VertexBuffer.GetNumTexCoords();UVIndex++)
		{
			VertexFactoryData->TextureCoordinates.AddItem(FVertexStreamComponent(
				&VertexBuffer,
				STRUCT_OFFSET(TStaticMeshFullVertexFloat32UVs<MAX_TEXCOORDS>,UVs) + sizeof(FVector2D) * UVIndex,
				VertexBuffer.GetStride(),
				VET_Float2
				));
		}

		if(Parent->LightMapCoordinateIndex >= 0 && (UINT)Parent->LightMapCoordinateIndex < VertexBuffer.GetNumTexCoords())
		{
			VertexFactoryData->ShadowMapCoordinateComponent = FVertexStreamComponent(
				&VertexBuffer,
				STRUCT_OFFSET(TStaticMeshFullVertexFloat32UVs<MAX_TEXCOORDS>,UVs) + sizeof(FVector2D) * Parent->LightMapCoordinateIndex,
				VertexBuffer.GetStride(),
				VET_Float2
				);
		}
	}	

	VertexFactoryData.Commit();
	BeginInitResource(&VertexFactory);

	// Initialize the static mesh's shadow vertex factory.
	if( UEngine::ShadowVolumesAllowed() )
	{
		TSetResourceDataContext<FLocalShadowVertexFactory> ShadowVertexFactoryData(&ShadowVertexFactory);
		ShadowVertexFactoryData->PositionComponent = FVertexStreamComponent(
			&PositionVertexBuffer,
			STRUCT_OFFSET(FPositionVertex,Position),
			PositionVertexBuffer.GetStride(),
			VET_Float3
			);
		ShadowVertexFactoryData->ExtrusionComponent = FVertexStreamComponent(
			&ShadowExtrusionVertexBuffer,
			STRUCT_OFFSET(FStaticMeshShadowExtrusionVertex,ShadowExtrusionPredicate),
			ShadowExtrusionVertexBuffer.GetStride(),
			VET_Float1
			);
		ShadowVertexFactoryData.Commit();
		BeginInitResource(&ShadowVertexFactory);
	}

	INC_DWORD_STAT_BY( STAT_StaticMeshVertexMemory, VertexBuffer.GetStride() * VertexBuffer.GetNumVertices() + PositionVertexBuffer.GetStride() * PositionVertexBuffer.GetNumVertices() + ShadowExtrusionVertexBuffer.GetStride() * ShadowExtrusionVertexBuffer.GetNumVertices() );
	INC_DWORD_STAT_BY( STAT_StaticMeshIndexMemory, (IndexBuffer.Indices.Num() + WireframeIndexBuffer.Indices.Num()) * 2 );

	// PORT3240: exe 0x10C2C6E0 ends with the initialized flag (+1352 bit 0) and a fence behind the render commands (+1348).
	bResourcesInitialized = TRUE;
	ReleaseResourcesFence.BeginFence();
}

/**
 * Releases the LOD's render resources.
 */
void FStaticMeshRenderData::ReleaseResources()
{
	DEC_DWORD_STAT_BY( STAT_StaticMeshVertexMemory, VertexBuffer.GetStride() * VertexBuffer.GetNumVertices() + PositionVertexBuffer.GetStride() * PositionVertexBuffer.GetNumVertices() + ShadowExtrusionVertexBuffer.GetStride() * ShadowExtrusionVertexBuffer.GetNumVertices() );
	DEC_DWORD_STAT_BY( STAT_StaticMeshIndexMemory, (IndexBuffer.Indices.Num() + WireframeIndexBuffer.Indices.Num()) * 2 );

	// Release the vertex and index buffers.
	BeginReleaseResource(&IndexBuffer);
	BeginReleaseResource(&WireframeIndexBuffer);
	BeginReleaseResource(&VertexBuffer);
	BeginReleaseResource(&PositionVertexBuffer);
	BeginReleaseResource(&ShadowExtrusionVertexBuffer);

	// Release the vertex factories.
	BeginReleaseResource(&VertexFactory);
	BeginReleaseResource(&ShadowVertexFactory);

	// PORT3240: exe 0x10C25340 ends with a fence behind the release commands (+1348); the flag is cleared by UStaticMesh::UpdateLODStreaming.
	ReleaseResourcesFence.BeginFence();
}

/*-----------------------------------------------------------------------------
UStaticMesh
-----------------------------------------------------------------------------*/

/**
 * Initializes the static mesh's render resources.
 */
void UStaticMesh::InitResources()
{
	// PORT3240: exe 0x10C2CA70 only initializes the LODs that are loaded (a deferred LOD gets its resources from UpdateLODStreaming)
	for(INT LODIndex = 0;LODIndex < LODModels.Num();LODIndex++)
	{
		if( LODModels.GetLOD(LODIndex).bLoaded )
		{
			LODModels(LODIndex).InitResources(this);
		}
	}
}

/**
 * Returns the size of the object/ resource for display to artists/ LDs in the Editor.
 *
 * @return size of resource as to be displayed to artists/ LDs in the Editor.
 */
INT UStaticMesh::GetResourceSize()
{
	FArchiveCountMem CountBytesSize( this );
	INT ResourceSize = CountBytesSize.GetNum();
	return ResourceSize;
}


/**
 * Releases the static mesh's render resources.
 */
void UStaticMesh::ReleaseResources()
{
	// PORT3240: exe 0x10C253F0, loaded LODs only
	for(INT LODIndex = 0;LODIndex < LODModels.Num();LODIndex++)
	{
		if( LODModels.GetLOD(LODIndex).bLoaded )
		{
			LODModels(LODIndex).ReleaseResources();
		}
	}

	// insert a fence to signal when these commands completed
	ReleaseResourcesFence.BeginFence();
}

/**
 * PORT3240: exe 0x10C2F3B0, the lazy LOD update of a Streamable mesh (called by FStreamingManagerStaticMesh::UpdateResourceStreaming 0x10AB3030
 * with the number of LODs the users want resident). The last NumResidentLODs LODs are loaded and initialized, every LOD before them is
 * released (render commands first, then the fence, then the render data is freed).
 */
UBOOL UStaticMesh::UpdateLODStreaming( INT NumResidentLODs )
{
	UBOOL bLODWorkPending = FALSE;		// exe var_3C: some LOD is not finished (a load or a fence is outstanding)
	UBOOL bResourcesChanged = FALSE;	// exe var_38: a LOD got or lost its render resources, the users must be reattached
	if( Streamable && !HasAnyFlags( RF_Unreachable | RF_NeedLoad | RF_NeedPostLoad | RF_PendingKill ) )		// exe: ObjectFlags(high) & 0x21000202
	{
		for( INT LODIndex = 0; LODIndex < LODModels.Num(); LODIndex++ )
		{
			FStaticMeshLODWrapper& LOD = LODModels.GetLOD( LODIndex );
			if( LODIndex < LODModels.Num() - NumResidentLODs )
			{
				// beyond the resident range: release the resources, wait for the fence, free the data
				if( LOD.bLoaded )
				{
					FStaticMeshRenderData* RenderData = LOD.Data;
					if( RenderData->ReleaseResourcesFence.GetNumPendingFences() )
					{
						bLODWorkPending = TRUE;
					}
					else if( RenderData->IndexBuffer.IsInitialized() )		// exe +0x94 bit 0 (FRenderResource::bInitialized of the index buffer)
					{
						RenderData->ReleaseResources();
						RenderData->bResourcesInitialized = FALSE;
						bResourcesChanged = TRUE;
						bLODWorkPending = TRUE;
					}
					else
					{
						LOD.Unload();
					}
				}
			}
			else
			{
				// resident range: load the LOD (asynchronously) and initialize its resources
				if( !LOD.bLoaded )
				{
					const DOUBLE StartTime = appSeconds();
					LOD.Load( FALSE, TRUE );
					const FLOAT MilliSeconds = (appSeconds() - StartTime) * 1000.0;
					if( MilliSeconds > 5.0f )
					{
						debugf( NAME_PerfWarning, TEXT("%10fms loading StaticMesh %s"), MilliSeconds, *GetFullName() );
					}
					if( GIsClient && !GIsEditor && !GIsUCC )
					{
						StripData( UE3::PLATFORM_Console );
					}
				}
				if( LOD.bLoaded )
				{
					FStaticMeshRenderData* RenderData = LOD.Data;
					if( RenderData->ReleaseResourcesFence.GetNumPendingFences() )
					{
						bLODWorkPending = TRUE;
					}
					else if( !RenderData->IndexBuffer.IsInitialized() )
					{
						RenderData->InitResources( this );
						bResourcesChanged = TRUE;
					}
				}
				else
				{
					bLODWorkPending = TRUE;
				}
			}
		}

		if( bResourcesChanged )
		{
			// the components that use the mesh pick up the changed render data
			TArray<UStaticMeshComponent*> UserComponents = Users;
			for( INT UserIndex = 0; UserIndex < UserComponents.Num(); UserIndex++ )
			{
				UStaticMeshComponent* User = UserComponents(UserIndex);
				if( !User->HasAnyFlags( RF_Unreachable | RF_PendingKill ) )		// exe: ObjectFlags(high) & 0x20000002
				{
					FComponentReattachContext ReattachContext( User );
				}
			}
		}
	}
	return bLODWorkPending;
}

/**
 * PORT3240: exe 0x10C2CCB0 (called by the exe's mesh attachment code before it reads LODModels(0)): every deferred LOD is read now and
 * the render resources of the loaded LODs are initialized; the mesh stops being Streamable.
 */
UBOOL UStaticMesh::ForceLoadAllLODs()
{
	for( INT LODIndex = 0; LODIndex < LODModels.Num(); LODIndex++ )
	{
		LODModels.GetLOD( LODIndex ).Load( FALSE, FALSE );
	}
	if( !GIsUCC && !HasAnyFlags( RF_ClassDefaultObject ) )
	{
		for( INT LODIndex = 0; LODIndex < LODModels.Num(); LODIndex++ )
		{
			if( LODModels.GetLOD( LODIndex ).bLoaded )
			{
				LODModels( LODIndex ).InitResources( this );
			}
		}
	}
	Streamable = FALSE;
	return TRUE;
}

//
//	UStaticMesh::StaticConstructor
//
void UStaticMesh::StaticConstructor()
{
	new(GetClass()->HideCategories) FName(NAME_Object);

	new(GetClass(),TEXT("UseSimpleLineCollision"),RF_Public)		UBoolProperty(CPP_PROPERTY(UseSimpleLineCollision),TEXT(""),CPF_Edit);
	new(GetClass(),TEXT("UseSimpleBoxCollision"),RF_Public)			UBoolProperty(CPP_PROPERTY(UseSimpleBoxCollision),TEXT(""),CPF_Edit);
	new(GetClass(),TEXT("UseSimpleRigidBodyCollision"),RF_Public)	UBoolProperty(CPP_PROPERTY(UseSimpleRigidBodyCollision),TEXT(""),CPF_Edit);
	new(GetClass(),TEXT("ForceDoubleSidedShadowVolumes"),RF_Public)	UBoolProperty(CPP_PROPERTY(DoubleSidedShadowVolumes),TEXT(""),CPF_Edit);
	new(GetClass(),TEXT("UseFullPrecisionUVs"),RF_Public)			UBoolProperty(CPP_PROPERTY(UseFullPrecisionUVs),TEXT(""),CPF_Edit);
	// PORT3240: Huxley properties (exe 0x10C1C3EF / 0x10C1C46D)
	new(GetClass(),TEXT("NeverOcclude"),RF_Public)					UBoolProperty(CPP_PROPERTY(NeverOcclude),TEXT(""),CPF_Edit);
	new(GetClass(),TEXT("Streamable"),RF_Public)					UBoolProperty(CPP_PROPERTY(Streamable),TEXT(""),CPF_Transient);

	new(GetClass(),TEXT("LightMapResolution"),RF_Public)			UIntProperty(CPP_PROPERTY(LightMapResolution),TEXT(""),CPF_Edit);
	new(GetClass(),TEXT("LightMapCoordinateIndex"),RF_Public)		UIntProperty(CPP_PROPERTY(LightMapCoordinateIndex),TEXT(""),CPF_Edit);
	new(GetClass(),TEXT("LODDistanceRatio"),RF_Public)				UFloatProperty(CPP_PROPERTY(LODDistanceRatio),TEXT(""),CPF_Edit);

	/**
	 * The following code creates a dynamic array of structs, where the struct contains a dynamic array of MaterialInstances...In unrealscript, this declaration
	 * would look something like this:
	 *
	 *	struct StaticMeshLODInfo
	 *	{
	 *		var() editfixedsize native array<MaterialInterface> EditorMaterials;
	 *	};
	 * 
	 *	var() editfixedsize native array<StaticMeshLODInfo> LODInfo;
	 *
	 */

	//////////////////////////////////////////////////////////////////////////
	// First create StaticMeshLODElement struct
	UScriptStruct* LODElementStruct = new(GetClass(),TEXT("StaticMeshLODElement"),RF_Public|RF_Transient|RF_Native) UScriptStruct(NULL);
	INT StructPropertyOffset = 0;
	new(LODElementStruct,TEXT("Material"),RF_Public)				UObjectProperty(EC_CppProperty,StructPropertyOffset,TEXT(""),CPF_Edit,UMaterialInterface::StaticClass());
	StructPropertyOffset += sizeof(UMaterialInterface*);
	new(LODElementStruct,TEXT("bEnableShadowCasting"),RF_Public)	UBoolProperty(EC_CppProperty,StructPropertyOffset,TEXT(""),CPF_Edit | CPF_Native);
	StructPropertyOffset += sizeof(UBOOL);
	new(LODElementStruct,TEXT("bEnableCollision"),RF_Public)		UBoolProperty(EC_CppProperty,StructPropertyOffset,TEXT(""),CPF_Edit | CPF_Native);

	// We're finished adding properties to the FStaticMeshLODElement struct - now we link the struct's properties (which sets the PropertiesSize for the struct) and initialize its defaults
	LODElementStruct->SetPropertiesSize(sizeof(FStaticMeshLODElement));
	LODElementStruct->AllocateStructDefaults();
	FArchive ArDummy0;
	LODElementStruct->Link(ArDummy0,0);

	//////////////////////////////////////////////////////////////////////////
	// Then create the StaticMeshLODInfo struct
	UScriptStruct* LODStruct = new(GetClass(),TEXT("StaticMeshLODInfo"),RF_Public|RF_Transient|RF_Native) UScriptStruct(NULL);

	// Next, create the dynamic array of LODElements - use the struct as the outer for the new array property so that the array is contained by the struct
	UArrayProperty*	ElementsProp = new(LODStruct,TEXT("Elements"),RF_Public) UArrayProperty(EC_CppProperty,0,TEXT(""),CPF_Edit | CPF_EditFixedSize | CPF_Native);

	// Dynamic arrays have an Inner property which corresponds to the array type.
	ElementsProp->Inner	= new(ElementsProp,TEXT("StructProperty1"),RF_Public) UStructProperty(EC_CppProperty,0,TEXT(""),CPF_Edit,LODElementStruct);

	// Link defaults
	LODStruct->SetPropertiesSize(sizeof(FStaticMeshLODInfo));
	LODStruct->AllocateStructDefaults();
	FArchive ArDummy1;
	LODStruct->Link(ArDummy1,0);

	//////////////////////////////////////////////////////////////////////////
	// Finally add array property to the StaticMesh class itself.

	// Next, create the dynamic array of StaticMeshLODInfo structs...same procedure as creating the Materials array above, except that this time, we use the class as the Outer for
	// the array, so that the property becomes a member of the class
	UArrayProperty*	InfoProp = new(GetClass(),TEXT("LODInfo"),RF_Public) UArrayProperty(CPP_PROPERTY(LODInfo),TEXT(""),CPF_Edit | CPF_EditFixedSize | CPF_Native);
	InfoProp->Inner = new(InfoProp,TEXT("StructProperty0"),RF_Public) UStructProperty(EC_CppProperty,0,TEXT(""),CPF_Edit,LODStruct);

	// Add physics body setup
	new(GetClass(),TEXT("BodySetup"),RF_Public)							UObjectProperty(CPP_PROPERTY(BodySetup),TEXT(""),CPF_Edit | CPF_EditInline, URB_BodySetup::StaticClass());

	UClass* TheClass = GetClass();
	TheClass->EmitObjectReference( STRUCT_OFFSET( UStaticMesh, BodySetup ) ); //@todo rtgc: is this needed seeing that BodySetup is exposed above?
}

/**
 * Initializes property values for intrinsic classes.  It is called immediately after the class default object
 * is initialized against its archetype, but before any objects of this class are created.
 */
void UStaticMesh::InitializeIntrinsicPropertyValues()
{
	UseSimpleLineCollision		= TRUE;
	UseSimpleBoxCollision		= TRUE;
	UseSimpleRigidBodyCollision = TRUE;
	UseFullPrecisionUVs			= FALSE;
	LODDistanceRatio			= 1.0;
	LODMaxRange = 2000;
}

/**
 * Callback used to allow object register its direct object references that are not already covered by
 * the token stream.
 *
 * @param ObjectArray	array to add referenced objects to via AddReferencedObject
 */
void UStaticMesh::AddReferencedObjects( TArray<UObject*>& ObjectArray )
{
	Super::AddReferencedObjects( ObjectArray );
	for( INT LODIndex=0; LODIndex<LODModels.Num(); LODIndex++ )
	{
		const FStaticMeshRenderData& LODRenderData = LODModels(LODIndex);
		for( INT ElementIndex=0; ElementIndex<LODRenderData.Elements.Num(); ElementIndex++ ) 
		{
			AddReferencedObject( ObjectArray, LODRenderData.Elements(ElementIndex).Material );
		}
	}
}

void UStaticMesh::PreEditChange(UProperty* PropertyAboutToChange)
{
	Super::PreEditChange(PropertyAboutToChange);

	// Release the static mesh's resources.
	ReleaseResources();

	// Flush the resource release commands to the rendering thread to ensure that the edit change doesn't occur while a resource is still
	// allocated, and potentially accessing the UStaticMesh.
	ReleaseResourcesFence.Wait();
}

void UStaticMesh::PostEditChange(UProperty* PropertyThatChanged)
{
	// Ensure that LightMapResolution is either 0 or a power of two.
	if( LightMapResolution > 0 )
	{
		LightMapResolution = 1 << appCeilLogTwo( LightMapResolution );
	}
	else
	{
		LightMapResolution = 0;
	}

	UBOOL	bNeedsRebuild = FALSE;

	// PORT3240: retail 0x10C2CAA0 has no cooked-package test: the elements and the UV precision are always checked
	{
		// If any of the elements have had collision added or removed, rebuild the static mesh.
		// If any of the elements have had materials altered, update here
		for(INT i=0;i<LODModels.Num();i++)
		{
			FStaticMeshRenderData&	RenderData				= LODModels(i);

			for(INT ElementIndex = 0;ElementIndex < RenderData.Elements.Num();ElementIndex++)
			{	
				UMaterialInterface*&	EditorMat				= LODInfo(i).Elements(ElementIndex).Material;

				// This only NULLs out direct references to materials.  We purposefully do not NULL
				// references to material instances that refer to decal materials, and instead just
				// warn about them during map checking.  The reason is that the side effects of NULLing
				// refs to instances pointing to decal materials would be strange (e.g. changing an
				// instance to refer to a decal material instead would then cause references to the
				// instance to break.
				if ( EditorMat && EditorMat->IsA( UDecalMaterial::StaticClass() ) )
				{
					EditorMat = NULL;
				}

				const UBOOL bEditorEnableShadowCasting = LODInfo( i ).Elements( ElementIndex ).bEnableShadowCasting;
				const UBOOL bEditorEnableCollision = LODInfo(i).Elements(ElementIndex).bEnableCollision;

				// Copy from UI expose array to 'real' array.
				FStaticMeshElement&	MeshElement				= RenderData.Elements(ElementIndex);

				MeshElement.Material				= EditorMat;
				MeshElement.bEnableShadowCasting	= bEditorEnableShadowCasting;
				MeshElement.EnableCollision			= bEditorEnableCollision;
				if(MeshElement.OldEnableCollision != MeshElement.EnableCollision)
				{
					bNeedsRebuild = TRUE;
					MeshElement.OldEnableCollision = MeshElement.EnableCollision;
				}
			}
		}

		// if UV storage precision has changed then rebuild from source vertex data
		if( PropertyThatChanged != NULL && 
			PropertyThatChanged->GetFName() == FName(TEXT("UseFullPrecisionUVs")) )
		{
			// PORT3240: retail 0x10C2CAA0 has no Half2 support check / "16 bit UVs not supported" warning (later UE3)
			if( LODModels.Num() > 0 )
			{
				FStaticMeshRenderData& RenderData = LODModels(0);
				if( UseFullPrecisionUVs != RenderData.VertexBuffer.GetUseFullPrecisionUVs() )
				{
					bNeedsRebuild = TRUE;
				}
			}
		}
	}

	if(bNeedsRebuild)
	{
		Build();
	}
	else
	{
        // Reinitialize the static mesh's resources.		
		InitResources();

		FStaticMeshComponentReattachContext(this);		
	}
	
	Super::PostEditChange(PropertyThatChanged);
}

void UStaticMesh::BeginDestroy()
{
	Super::BeginDestroy();
	ReleaseResources();

	// Free any physics-engine per-poly meshes.
	ClearPhysMeshCache();

	// exe 0x10C25470: the mesh leaves the users manager
	extern void Port3240_StaticMeshUsers_RemoveMesh( UObject* Mesh );
	Port3240_StaticMeshUsers_RemoveMesh( this );
}

UBOOL UStaticMesh::IsReadyForFinishDestroy()
{
	return ReleaseResourcesFence.GetNumPendingFences() == 0;
}

//
//	UStaticMesh::Rename
//

UBOOL UStaticMesh::Rename( const TCHAR* InName, UObject* NewOuter, ERenameFlags Flags )
{
	// Rename the static mesh
    return Super::Rename( InName, NewOuter, Flags );
}


/**
 * Called after duplication & serialization and before PostLoad. Used to e.g. make sure UStaticMesh's UModel
 * gets copied as well.
 */
void UStaticMesh::PostDuplicate()
{
	Super::PostDuplicate();
}

/**
 *	UStaticMesh::Serialize
 */
void UStaticMesh::Serialize(FArchive& Ar)
{
	SerializeSliced(Ar, 0.0, FALSE);
}

/**
 * UStaticMesh::SerializeIncremental (3240 0x10C30DA0, vtable slot 13)
 * The incremental (time sliced) load of a static mesh: Serialize split into four stages, each guarded by IncrementalSerializeTick.
 */
void UStaticMesh::SerializeIncremental(FArchive& Ar, DOUBLE TimeLimit, INT Unused)
{
	SerializeSliced(Ar, TimeLimit, TRUE);
}

#define STATICMESH_STAGE(Index) if( !bSliced || IncrementalSerializeStage( Ar, Index, TimeLimit ) )

void UStaticMesh::SerializeSliced(FArchive& Ar, DOUBLE TimeLimit, UBOOL bSliced)
{
	STATICMESH_STAGE(0)
	{
		Super::Serialize(Ar);
	}

	STATICMESH_STAGE(1)
	{
	Ar << Bounds;
	Ar << BodySetup;

	if(Ar.Ver() < VER_REMOVE_STATICMESH_COLLISIONMODEL)
	{
		UModel* DummyModel;
		Ar << DummyModel;
	}

	Ar << kDOPTree;

	if( Ar.IsLoading() )
	{
		Ar << InternalVersion;
	}
	else if( Ar.IsSaving() )
	{
		InternalVersion = STATICMESH_VERSION;
		Ar << InternalVersion;
	}

	}

	STATICMESH_STAGE(2)
	{
	// PORT3240: exe 0x10C30DA0 stage 2: the LODs are 36 byte FStaticMeshLODWrapper objects (array serialize 0x10C30C20, element 0x10C1F460).
	// UStaticMesh +228 (Streamable) = users manager lookup (0x10AB1BA0); a Streamable mesh defers every LOD (NumEagerLODs 0), any other loads
	// them all inline (-1). The manager is never filled in retail (its only writer 0x10AB3210 has no callers), so in practice every LOD is
	// read and written inline.
	extern UBOOL Port3240_StaticMeshHasUsers( UObject* Mesh );
	Streamable = Port3240_StaticMeshHasUsers( this );
	LODModels.Serialize( Ar, this, Streamable ? 0 : -1 );

	}

	STATICMESH_STAGE(3)
	{
	Ar << LODInfo;
	
	Ar << ThumbnailAngle;

	if (Ar.Ver() >= VER_STATICMESH_THUMBNAIL_DISTANCE)
	{
		Ar << ThumbnailDistance;
	}

	// Repair bad collision data if the package is old
	if (Ar.Ver() < VER_REPAIR_STATICMESH_COLLISION && Ar.IsLoading())
	{
		TArray<FkDOPBuildCollisionTriangle<WORD> > kDOPBuildTriangles;
		kDOPBuildTriangles.Empty(kDOPTree.Triangles.Num());
		// Iterate through the collision indices rebuilding the collision triangle data
		for (INT Index = 0; Index < kDOPTree.Triangles.Num(); Index++)
		{
			// Add the triangle to the list to build from
			new(kDOPBuildTriangles)FkDOPBuildCollisionTriangle<WORD>(kDOPTree.Triangles(Index).v1,
				kDOPTree.Triangles(Index).v2,kDOPTree.Triangles(Index).v3,
				kDOPTree.Triangles(Index).MaterialIndex,
				LODModels(0).PositionVertexBuffer.VertexPosition(kDOPTree.Triangles(Index).v1),
				LODModels(0).PositionVertexBuffer.VertexPosition(kDOPTree.Triangles(Index).v2),
				LODModels(0).PositionVertexBuffer.VertexPosition(kDOPTree.Triangles(Index).v3));
		}
		// Now rebuild with the correct centroid data
		kDOPTree.Build(kDOPBuildTriangles);
	}

	// Reset clobbered default values.
	if( Ar.IsLoading() && Ar.Ver() < VER_STATICMESH_PROPERTY_FIXUP_2 )
	{
		UseSimpleBoxCollision		= TRUE;
		UseSimpleRigidBodyCollision = TRUE;
		UseFullPrecisionUVs			= FALSE;
		LODDistanceRatio			= 1.0;
	}

	if( Ar.IsCountingMemory() )
	{
		Ar << LODMaxRange;
		Ar << PhysMeshScale3D;

		//TODO: Count these members when calculating memory used
		//Ar << kDOPTreeType;
		//Ar << PhysMesh;
		//Ar << ReleaseResourcesFence;
	}

#if !CONSOLE
	// Strip away loaded Editor-only data if we're a client and never care about saving.
	if( Ar.IsLoading() && GIsClient && !GIsEditor && !GIsUCC )
	{
		// Console platform is not a mistake, this ensures that as much as possible will be tossed.
		StripData( UE3::PLATFORM_Console );
	}
#endif
	}
}

#undef STATICMESH_STAGE

//
//	UStaticMesh::PostLoad
//
void UStaticMesh::PostLoad()
{
	Super::PostLoad();

	if(InternalVersion < STATICMESH_VERSION)
	{	
		Build();
	}

	if( !UEngine::ShadowVolumesAllowed() )
	{
		RemoveShadowVolumeData();
	}

	if( !GIsUCC && !HasAnyFlags(RF_ClassDefaultObject) )
	{
		InitResources();
	}
	check(LODModels.Num() == LODInfo.Num());
}

/**
 * Used by various commandlets to purge Editor only data from the object.
 * 
 * @param TargetPlatform Platform the object will be saved for (ie PC vs console cooking, etc)
 */
void UStaticMesh::StripData(UE3::EPlatformType TargetPlatform)
{
	Super::StripData(TargetPlatform);

	// RawTriangles is only used in the Editor and for rebuilding static meshes.
	for( INT i=0; i<LODModels.Num(); i++ )
	{
		// PORT3240: retail 0x10C29D46 skips LOD wrappers whose render data is not loaded (deferred LODs)
		if( !LODModels.GetLOD(i).bLoaded )
		{
			continue;
		}
		FStaticMeshRenderData& LODModel = LODModels(i);
		LODModel.RawTriangles.RemoveBulkData();
		LODModel.WireframeIndexBuffer.Indices.Empty();
	}

	// remove shadow volume data based on engine config setting
	if( !UEngine::ShadowVolumesAllowed() )
	{
		RemoveShadowVolumeData();
	}
}

//
//	UStaticMesh::GetDesc
//

/** 
 * Returns a one line description of an object for viewing in the thumbnail view of the generic browser
 */
FString UStaticMesh::GetDesc()
{
	//@todo: Handle LOD descs here?
	return FString::Printf( TEXT("%d Tris, %d Verts"), LODModels(0).IndexBuffer.Indices.Num() / 3, LODModels(0).NumVertices );
}

/** 
 * Returns detailed info to populate listview columns
 */
// PORT3240: retail 0x10C29DC0: the triangle count is the LOD 0 source triangle count, and four more lines (distinct
// materials over all LODs, vertex+index memory, vertex light-map memory, light-map texture memory) follow.
FString UStaticMesh::GetDetailedDescription( INT InIndex )
{
	FString Description = TEXT( "" );
	switch( InIndex )
	{
	case 0:
		Description = FString::Printf( TEXT( "%d Triangles" ), LODModels(0).RawTriangles.GetElementCount() );
		break;
	case 1: 
		Description = FString::Printf( TEXT( "%d Vertices" ), LODModels(0).NumVertices );
		break;
	case 2:
		{
			TArray<UMaterial*> Materials;
			for( INT LODIndex = 0; LODIndex < LODModels.Num(); LODIndex++ )
			{
				FStaticMeshRenderData& LODModel = LODModels(LODIndex);
				for( INT ElementIndex = 0; ElementIndex < LODModel.Elements.Num(); ElementIndex++ )
				{
					UMaterialInterface* Material = LODModel.Elements(ElementIndex).Material;
					if( Material && Material->GetMaterial() )
					{
						Materials.AddUniqueItem( Material->GetMaterial() );
					}
				}
			}
			Description = FString::Printf( TEXT( "%d Materials" ), Materials.Num() );
		}
		break;
	case 3:
		{
			INT PolyMemory = 0;
			for( INT LODIndex = 0; LODIndex < LODModels.Num(); LODIndex++ )
			{
				FStaticMeshRenderData& LODModel = LODModels(LODIndex);
				PolyMemory += LODModel.VertexBuffer.GetNumVertices() * LODModel.VertexBuffer.GetStride() + 2 * LODModel.IndexBuffer.Indices.Num();
			}
			Description = FString::Printf( TEXT( "%dKb Poly mem" ), PolyMemory / 1024 );
		}
		break;
	case 4:
		{
			INT VertexLightMapMemory = 0;
			for( INT LODIndex = 0; LODIndex < LODModels.Num(); LODIndex++ )
			{
				const INT NumVertices = LODModels(LODIndex).VertexBuffer.GetNumVertices();
				VertexLightMapMemory += NumVertices + 8 * NumVertices;
			}
			Description = FString::Printf( TEXT( "%dKb Vertex LM" ), VertexLightMapMemory / 1024 );
		}
		break;
	case 5:
		Description = FString::Printf( TEXT( "%dKb LM Tex" ), (INT)(12 * (UINT)CalculateImageBytes( LightMapResolution, LightMapResolution, 0, PF_DXT1 ) / 3u) / 1024 );
		break;
	}
	return( Description );
}

/** 
* Removes all vertex data needed for shadow volume rendering 
*/
void UStaticMesh::RemoveShadowVolumeData()
{
#if !CONSOLE
	for( INT LODIdx=0; LODIdx < LODModels.Num(); LODIdx++ )
	{
		FStaticMeshRenderData& LODModel = LODModels(LODIdx);
		LODModel.Edges.Empty();
		LODModel.ShadowTriangleDoubleSided.Empty();
		LODModel.PositionVertexBuffer.RemoveShadowVolumeVertices(LODModel.NumVertices);
		LODModel.ShadowExtrusionVertexBuffer.RemoveShadowVolumeVertices(LODModel.NumVertices);
		LODModel.VertexBuffer.RemoveShadowVolumeVertices(LODModel.NumVertices);
	}
#endif
}

/*-----------------------------------------------------------------------------
UStaticMeshComponent
-----------------------------------------------------------------------------*/

void UStaticMeshComponent::InitResources()
{
	// Create the light-map resources.
	for(INT LODIndex = 0;LODIndex < LODData.Num();LODIndex++)
	{
		if(LODData(LODIndex).LightMap != NULL)
		{
			LODData(LODIndex).LightMap->InitResources();
		}
	}
}

void UStaticMeshComponent::PostEditUndo()
{
	// The component's light-maps are loaded from the transaction, so their resources need to be reinitialized.
	InitResources();

	Super::PostEditUndo();
}

/**
 * Called after all objects referenced by this object have been serialized. Order of PostLoad routed to 
 * multiple objects loaded in one set is not deterministic though ConditionalPostLoad can be forced to
 * ensure an object has been "PostLoad"ed.
 */
void UStaticMeshComponent::PostLoad()
{
	Super::PostLoad();

	// exe 0x10C2A0F0: remember the bounds (used while the streamed mesh is not resident)
	SavedBounds = Bounds;

	// Initialize the resources for the freshly loaded component.
	InitResources();
}

/** Change the StaticMesh used by this instance. */
void UStaticMeshComponent::SetStaticMesh(UStaticMesh* NewMesh)
{
	// Do nothing if we are already using the supplied static mesh
	if(NewMesh == StaticMesh)
	{
		return;
	}

	// Don't allow changing static meshes if the owner is "static".
	if( !Owner || !Owner->bStatic )
	{
		// Terminate rigid-body data for this StaticMeshComponent
		TermComponentRBPhys(NULL);

		// Force the recreate context to be destroyed by going out of scope after setting the new static-mesh.
		{
			FComponentReattachContext ReattachContext(this);
			StaticMesh = NewMesh;
		}

		// Re-init the rigid body info.
		UBOOL bFixed = true;
		if(!Owner || Owner->Physics == PHYS_RigidBody)
		{
			bFixed = false;
		}
		InitComponentRBPhys(bFixed);
	}
}

/** Script version of SetStaticMesh. */
void UStaticMeshComponent::execSetStaticMesh(FFrame& Stack, RESULT_DECL)
{
	P_GET_OBJECT(UStaticMesh, NewMesh);
	P_FINISH;

	SetStaticMesh(NewMesh);
}

/**
 * Returns whether this primitive only uses unlit materials.
 *
 * @return TRUE if only unlit materials are used for rendering, false otherwise.
 */
UBOOL UStaticMeshComponent::UsesOnlyUnlitMaterials() const
{
	if( StaticMesh )
	{
		// Figure out whether any of the sections has a lit material assigned.
		UBOOL bUsesOnlyUnlitMaterials = TRUE;
		for( INT ElementIndex=0; ElementIndex<StaticMesh->LODModels(0).Elements.Num(); ElementIndex++ )
		{
			UMaterialInterface*	MaterialInterface	= GetMaterial(ElementIndex);
			UMaterial*			Material			= MaterialInterface ? MaterialInterface->GetMaterial() : NULL;

			if( !Material || Material->LightingModel != MLM_Unlit )
			{
				bUsesOnlyUnlitMaterials = FALSE;
				break;
			}
		}
		return bUsesOnlyUnlitMaterials;
	}
	else
	{
		return FALSE;
	}
}

/**
 * Returns the lightmap resolution used for this primivite instnace in the case of it supporting texture light/ shadow maps.
 * 0 if not supported or no static shadowing.
 *
 * @param Width		[out]	Width of light/shadow map
 * @param Height	[out]	Height of light/shadow map
 */
void UStaticMeshComponent::GetLightMapResolution( INT& Width, INT& Height ) const
{
	if( StaticMesh )
	{
		// Use overriden per component lightmap resolution.
		if( bOverrideLightMapResolution )
		{
			Width	= OverriddenLightMapResolution;
			Height	= OverriddenLightMapResolution;
		}
		// Use the lightmap resolution defined in the static mesh.
		else
		{
			Width	= StaticMesh->LightMapResolution;
			Height	= StaticMesh->LightMapResolution;
		}
	}
	// No associated static mesh!
	else
	{
		Width	= 0;
		Height	= 0;
	}
}

/**
 * Returns the light and shadow map memory for this primite in its out variables.
 *
 * Shadow map memory usage is per light whereof lightmap data is independent of number of lights, assuming at least one.
 *
 * @param [out] LightMapMemoryUsage		Memory usage in bytes for light map (either texel or vertex) data
 * @param [out]	ShadowMapMemoryUsage	Memory usage in bytes for shadow map (either texel or vertex) data
 */
void UStaticMeshComponent::GetLightAndShadowMapMemoryUsage( INT& LightMapMemoryUsage, INT& ShadowMapMemoryUsage ) const
{
	// Zero initialize.
	ShadowMapMemoryUsage	= 0;
	LightMapMemoryUsage		= 0;

	// Cache light/ shadow map resolution.
	INT LightMapWidth		= 0;
	INT	LightMapHeight		= 0;
	GetLightMapResolution( LightMapWidth, LightMapHeight );

	// Determine whether static mesh/ static mesh component has static shadowing.
	if( HasStaticShadowing() && StaticMesh )
	{
		// Determine whether we are using a texture or vertex buffer to store precomputed data.
		if( LightMapWidth > 0 && LightMapHeight > 0
		&&	StaticMesh->LightMapCoordinateIndex >= 0 
		&&	(UINT)StaticMesh->LightMapCoordinateIndex < StaticMesh->LODModels(0).VertexBuffer.GetNumTexCoords() )
		{
			// Stored in texture.
			const FLOAT MIP_FACTOR = 1.33f;
			ShadowMapMemoryUsage	= appTrunc( MIP_FACTOR * LightMapWidth * LightMapHeight ); // G8
			const UINT NumLightMapCoefficients = GSystemSettings.bAllowDirectionalLightMaps ? NUM_DIRECTIONAL_LIGHTMAP_COEF : NUM_SIMPLE_LIGHTMAP_COEF;
			LightMapMemoryUsage		= appTrunc( NumLightMapCoefficients * MIP_FACTOR * LightMapWidth * LightMapHeight / 2 ); // DXT1
		}
		else
		{
			// Stored in vertex buffer.
			ShadowMapMemoryUsage	= sizeof(FLOAT) * StaticMesh->LODModels(0).NumVertices;
			const UINT LightMapSampleSize = GSystemSettings.bAllowDirectionalLightMaps ? sizeof(FQuantizedDirectionalLightSample) : sizeof(FQuantizedSimpleLightSample);
			LightMapMemoryUsage	= LightMapSampleSize * StaticMesh->LODModels(0).NumVertices;
		}
	}
}

INT UStaticMeshComponent::GetNumElements() const
{
	if(StaticMesh)
	{
		check(StaticMesh->LODModels.Num() >= 1);
		return StaticMesh->LODModels(0).Elements.Num();
	}
	else
	{
		return 0;
	}
}

/**
 *	UStaticMeshComponent::GetMaterial
 * @param MaterialIndex Index of material
 * @return Material instance for this component at index
 */
UMaterialInterface* UStaticMeshComponent::GetMaterial(INT MaterialIndex) const
{
	// Call GetMateiral using the base (zeroth) LOD.
	return GetMaterial( MaterialIndex, 0 );
}

/**
*	UStaticMeshComponent::GetMaterial
* @param MaterialIndex Index of material
* @param LOD Lod level to query from
* @return Material instance for this component at index
*/
UMaterialInterface* UStaticMeshComponent::GetMaterial(INT MaterialIndex, INT LOD) const
{
	// PORT3240 (retail 0x10C1CF40): the component's override first, then the LOD's element whose MaterialIndex equals the request
	// (not Elements(MaterialIndex)); a LOD that is not loaded (deferred / streamed out) or out of range yields NULL, and an element
	// with a NULL material ends the search with NULL.
	if(MaterialIndex < Materials.Num() && Materials(MaterialIndex))
	{
		return Materials(MaterialIndex);
	}
	if(!StaticMesh || LOD >= StaticMesh->LODModels.Num())
	{
		return NULL;
	}
	const FStaticMeshLODWrapper& LODWrapper = StaticMesh->LODModels.GetLOD(LOD);
	if(!LODWrapper.bLoaded || !LODWrapper.Data)
	{
		return NULL;
	}
	const TArray<FStaticMeshElement>& LODElements = LODWrapper.Data->Elements;
	for(INT ElementIndex = 0;ElementIndex < LODElements.Num();ElementIndex++)
	{
		if(LODElements(ElementIndex).MaterialIndex == MaterialIndex)
		{
			return LODElements(ElementIndex).Material;
		}
	}
	return NULL;
}

UStaticMeshComponent::UStaticMeshComponent()
{
}

void UStaticMeshComponent::AddReferencedObjects( TArray<UObject*>& ObjectArray )
{
	Super::AddReferencedObjects(ObjectArray);
	for(INT LODIndex = 0;LODIndex < LODData.Num();LODIndex++)
	{
		if(LODData(LODIndex).LightMap != NULL)
		{
			LODData(LODIndex).LightMap->AddReferencedObjects(ObjectArray);
		}
	}
}


//
//	UStaticMeshComponent::Serialize
//
void UStaticMeshComponent::Serialize(FArchive& Ar)
{
	// PORT3240: exe UStaticMeshComponent::Serialize 0x10C2FFA0 saving prelude: a real (non-template, non-transaction) save forces the
	// streamed payload in, hands it to StreamData and, for a streaming component, saves the component with StaticMesh == None
	// (the mesh travels inside the payload); then the objects PreSave collected become PrecacheObjects import/export references.
	// (retail ShouldSkipBulkData = the archive field the tagging archives set; they must not run this part.)
	extern void Port3240_SMC_PrepareStreamPayloadForSave( UStaticMeshComponent* Component );
	extern void Port3240_SMC_SavePrecacheObjects( UStaticMeshComponent* Component, FArchive& Ar );
	extern void Port3240_SMC_LoadPrecacheObjects( UStaticMeshComponent* Component );
	UStaticMesh* SavedStaticMesh = NULL;
	if( Ar.IsSaving() && !Ar.IsTransacting() && !IsTemplate() )
	{
		StreamIn( FALSE );
		Port3240_SMC_PrepareStreamPayloadForSave( this );
		if( bUseStreaming && !Ar.ShouldSkipBulkData() )
		{
			SavedStaticMesh = StaticMesh;
			StaticMesh = NULL;
		}
	}
	if( Ar.IsSaving() && !Ar.IsTransacting() && Ar.IsPersistent() && !Ar.IsCountingMemory() && !Ar.ShouldSkipBulkData() && bUseStreaming )
	{
		Port3240_SMC_SavePrecacheObjects( this, Ar );
	}

	Super::Serialize(Ar);

	// The LODData array is serialized inline up to licensee 18;
	// from VER_HUX_STATICMESH_STREAMDATA on it travels inside StreamData (a size-prefixed lazy-load block, 0x10C1F700).
	if( Ar.Ver() < VER_RENDERING_REFACTOR )
	{
		TIndirectArray<FLegacyStaticMeshLightSerializer> LegacyStaticLights;
		LegacyStaticLights.Serialize( Ar, this );
	}
	else if( (Ar.Ver() >= VER_LIGHTMAP_NON_UOBJECT && Ar.LicenseeVer() < VER_HUX_STATICMESH_STREAMDATA) || (!Ar.IsLoading() && !Ar.IsSaving()) )
	{
		Ar << LODData;
	}

	// PORT3240: retail 0x10C302B1 runs the fix-ups on any streaming load (no licensee version gate)
	if( Ar.IsLoading() && bUseStreaming )
	{
		// exe 0x10C2FFA0 load fix-ups
		if( GetOuter() && GetOuter()->IsA( AStaticMeshGroupActor::StaticClass() ) )
		{
			debugf( TEXT("bUseStreaming is set for StaticMeshGroupActor %s : setting to non-streamable"), *GetOuter()->GetName() );
			bUseStreaming = FALSE;
		}
		else if( !LODOwner && CullDistance == 0.f )
		{
			debugf( TEXT("Zero cull distance for %s : setting to default distance"), *GetPathName() );
			CullDistance = 35000.f;
		}
	}

	if( Ar.LicenseeVer() >= VER_HUX_STATICMESH_STREAMDATA && !IsTemplate() )
	{
		// FStaticMeshStreamData (exe 0x10C1F700): { DWORD Size; payload { UStaticMesh* Mesh; TArray<LODInfo> LODData } }.
		// Streaming components (game, not editor) skip the payload and stream it in by distance (Port3240_smstreaming.cpp);
		// the others read it inline (exe clears dword_12362F98 around the call).
		extern UBOOL GStaticMeshStreamDeferPayload;
		extern void Port3240_SerializeStaticMeshStreamData( UStaticMeshComponent* Component, FArchive& Ar );
		const UBOOL bSavedDefer = GStaticMeshStreamDeferPayload;
		if( !GIsGame || GIsEditor || !bUseStreaming )
		{
			GStaticMeshStreamDeferPayload = FALSE;
		}
		Port3240_SerializeStaticMeshStreamData( this, Ar );
		GStaticMeshStreamDeferPayload = bSavedDefer;
	}

	// PORT3240: retail 0x10C304E9-0x10C30564: old (licensee < 19) content without a mesh reference loads the mesh by
	// StaticMeshName and sets it through vtable slot 131 (StreamSetStaticMesh).
	if( Ar.IsLoading() && Ar.LicenseeVer() < VER_HUX_STATICMESH_STREAMDATA && StaticMesh == NULL && appStricmp( *StaticMeshName, TEXT("") ) != 0 )
	{
		StreamSetStaticMesh( Cast<UStaticMesh>( StaticLoadObject( UStaticMesh::StaticClass(), NULL, *StaticMeshName, NULL, 0, NULL, TRUE ) ) );
	}

	if( Ar.IsLoading() && bUseStreaming )
	{
		// exe 0x10C3058A: a streaming component keeps the bounds it was saved with (its mesh is not resident)
		Bounds = SavedBounds;
		// exe 0x10C30595: resolve the PrecacheObjects dependencies (VerifyImport 0x109C2A60, infos 0x10C1DBF0)
		if( !Ar.IsTransacting() && !Ar.IsObjectReferenceCollector() && GIsGame )
		{
			Port3240_SMC_LoadPrecacheObjects( this );
		}
	}

	// exe 0x10C3072A: the saved component gets its mesh back and releases the payload it forced in
	if( Ar.IsSaving() && !Ar.ShouldSkipBulkData() && SavedStaticMesh )
	{
		StaticMesh = SavedStaticMesh;
		StreamOut();
	}
}

/**
 * Returns whether native properties are identical to the one of the passed in component.
 *
 * @param	Other	Other component to compare against
 *
 * @return TRUE if native properties are identical, FALSE otherwise
 */
UBOOL UStaticMeshComponent::AreNativePropertiesIdenticalTo( UComponent* Other ) const
{
	UBOOL bNativePropertiesAreIdentical = Super::AreNativePropertiesIdenticalTo( Other );
	UStaticMeshComponent* OtherSMC = CastChecked<UStaticMeshComponent>(Other);

	if( bNativePropertiesAreIdentical )
	{
		// Components are not identical if they have lighting information.
		if( LODData.Num() || OtherSMC->LODData.Num() )
		{
			bNativePropertiesAreIdentical = FALSE;
		}
	}
	
	return bNativePropertiesAreIdentical;
}

extern void Port3240_LinkSubMeshToGroup( AStaticMeshGroupActor* Group, AStaticMeshActor* SubMesh );	// PORT3240: Port3240_classes.cpp (retail 0x10C2FDC0)

/** 
 * Called when any property in this object is modified in UnrealEd
 *
 * @param	PropertyThatChanged		changed property
 */
void UStaticMeshComponent::PostEditChange( UProperty* PropertyThatChanged )
{
	// Ensure that OverriddenLightMapResolution is either 0 or a power of two.
	if( OverriddenLightMapResolution > 0 )
	{
		OverriddenLightMapResolution = 1 << appCeilLogTwo( OverriddenLightMapResolution );
	}
	else
	{
		OverriddenLightMapResolution = 0;
	}

	// This only NULLs out direct references to materials.  We purposefully do not NULL
	// references to material instances that refer to decal materials, and instead just
	// warn about them during map checking.  The reason is that the side effects of NULLing
	// refs to instances pointing to decal materials would be strange (e.g. changing an
	// instance to refer to a decal material instead would then cause references to the
	// instance to break.
	for( INT MaterialIndex = 0 ; MaterialIndex < Materials.Num() ; ++MaterialIndex )
	{
		UMaterialInterface*&	MaterialInterface = Materials(MaterialIndex);
		if( MaterialInterface && MaterialInterface->IsA( UDecalMaterial::StaticClass() ) )
		{
			MaterialInterface = NULL;
		}
	}

	// Ensure properties are in sane range.
	SubDivisionStepSize = Clamp( SubDivisionStepSize, 1, 128 );
	MaxSubDivisions		= Clamp( MaxSubDivisions, 2, 50 );
	MinSubDivisions		= Clamp( MinSubDivisions, 2, MaxSubDivisions );

	// PORT3240: retail 0x10C3086C-0x10C30903 - Huxley mesh streaming: a streamed mesh saved before VER_HUX_STATICMESH_LODSTREAM
	// marks its package dirty (retail reads StaticMesh->Linker->ArLicenseeVer, +0x1C/+0x120, without a NULL check); a
	// component that does not stream loads its mesh now (slot 129 StreamIn(FALSE)).
	if( StaticMesh && bUseStreaming )
	{
		if( StaticMesh->GetLinker() && StaticMesh->GetLinker()->LicenseeVer() < VER_HUX_STATICMESH_LODSTREAM )
		{
			StaticMesh->MarkPackageDirty( TRUE );
		}
	}
	if( !bUseStreaming )
	{
		StreamIn( FALSE );
	}
	// In the editor a submesh joins its LOD owner's group again (retail 0x10C2FDC0); a LOD owner outside a group is dropped.
	if( GIsEditor && LODOwner )
	{
		AStaticMeshGroupActor* Group = Cast<AStaticMeshGroupActor>( LODOwner->GetOuter() );
		if( Group )
		{
			Port3240_LinkSubMeshToGroup( Group, Cast<AStaticMeshActor>( GetOuter() ) );
		}
		else
		{
			LODOwner = NULL;
		}
	}

	Super::PostEditChange( PropertyThatChanged );
}

void UStaticMeshComponent::CheckForErrors()
{
	Super::CheckForErrors();

	// Get the mesh owner's name.
	FString OwnerName(GNone);
	if ( Owner )
	{
		OwnerName = Owner->GetName();
	}

	// Warn about direct or indirect references to decal materials.
	for( INT MaterialIndex = 0 ; MaterialIndex < Materials.Num() ; ++MaterialIndex )
	{
		UMaterialInterface* MaterialInterface = Materials(MaterialIndex);
		if ( MaterialInterface )
		{
			if( MaterialInterface->IsA( UDecalMaterial::StaticClass() ) )
			{
				GWarn->MapCheck_Add(MCTYPE_WARNING, Owner, *FString::Printf(TEXT("%s::%s : Decal material %s is applied to a static mesh"), *GetName(), *OwnerName, *MaterialInterface->GetName() ), MCACTION_NONE, TEXT("DecalMaterialStaticMesh"));
			}

			const UMaterial* ReferencedMaterial = MaterialInterface->GetMaterial();
			if( ReferencedMaterial && ReferencedMaterial->IsA( UDecalMaterial::StaticClass() ) )
			{
				GWarn->MapCheck_Add(MCTYPE_WARNING, Owner, *FString::Printf(TEXT("%s::%s : Material instance %s refers to a decal material (%s) but is applied to a static mesh"), *GetName(), *OwnerName, *MaterialInterface->GetName(), *ReferencedMaterial->GetName() ), MCACTION_NONE, TEXT("DecalMaterialInstanceStaticMesh"));
			}
		}
	}
}

void UStaticMeshComponent::UpdateBounds()
{
	if(StaticMesh)
	{
		// Graphics bounds.
		Bounds = StaticMesh->Bounds.TransformBy(LocalToWorld);
		
		// Add bounds of collision geometry (if present).
		if(StaticMesh->BodySetup)
		{
			FMatrix Transform;
			FVector Scale3D;
			GetTransformAndScale(Transform, Scale3D);

			Bounds = LegacyUnion(Bounds,FBoxSphereBounds(StaticMesh->BodySetup->AggGeom.CalcAABB(Transform, Scale3D)));
		}

		// Takes into account that the static mesh collision code nudges collisions out by up to 1 unit.
		Bounds.BoxExtent += FVector(1,1,1);
		Bounds.SphereRadius += 1.0f;
	}
	else
	{
		Super::UpdateBounds();
	}
}

UBOOL UStaticMeshComponent::IsValidComponent() const
{
	return StaticMesh != NULL && StaticMesh->LODModels.Num() && StaticMesh->LODModels(0).NumVertices > 0 && Super::IsValidComponent();
}

void UStaticMeshComponent::Attach()
{
	// PORT3240: exe 0x10C2A0F0 registers the component in its mesh's Users (AddUniqueItem 0x10C26440).
	if( StaticMesh )
	{
		StaticMesh->Users.AddUniqueItem( this );
	}

	// Check that the static-mesh hasn't been changed to be incompatible with the cached light-map.
	for(INT i=0;i<LODData.Num();i++)
	{
		if(LODData(i).LightMap)
		{
			const FLightMap1D* LightMap1D = LODData(i).LightMap->GetLightMap1D();
			// PORT3240: retail 0x10C2A0F0 only compares LODs the mesh has (and has loaded: Huxley streams static mesh LODs, a dedicated
			// server never loads them), so a component whose mesh LODs are absent keeps its light-map instead of reading past the array.
			if(LightMap1D && StaticMesh && i < StaticMesh->LODModels.Num() && LightMap1D->NumSamples() != StaticMesh->LODModels(i).NumVertices)
			{
				// If the vertex light-map doesn't have the same number of elements as the static mesh has vertices, discard the light-map.
				LODData(i).LightMap = NULL;
			}
		}
	}

	// Change the tick group based upon blocking or not
	TickGroup = TickGroup < TG_PostAsyncWork ? (BlockActors ? TG_PreAsyncWork : TG_DuringAsyncWork) : TG_PostAsyncWork;

	Super::Attach();

	// exe 0x10C2A0E7: a streaming component keeps the bounds it was attached with (it is reloaded from SavedBounds)
	SavedBounds = Bounds;
}

/** exe 0x10C25E00 */
void UStaticMeshComponent::Detach()
{
	if( StaticMesh )
	{
		StaticMesh->Users.RemoveItem( this );		// exe 0x10C1DE00
	}
	Super::Detach();
}

void UStaticMeshComponent::GetStaticTriangles(FPrimitiveTriangleDefinitionInterface* PTDI) const
{
	if(StaticMesh && StaticMesh->LODModels.Num() > 0)
	{
		const INT LODIndex = 0;
		const FStaticMeshRenderData& LODRenderData = StaticMesh->LODModels(LODIndex);

		// Compute the primitive transform's inverse transpose, for transforming normals.
		const FMatrix LocalToWorldInverseTranspose = LocalToWorld.Inverse().Transpose();

		// Reverse triangle vertex windings if the primitive is negatively scaled.
		const UBOOL bReverseWinding = LocalToWorldDeterminant < 0.0f;

		// Iterate over the static mesh's triangles.
		const INT NumTriangles = LODRenderData.GetTriangleCount();
		for(INT TriangleIndex = 0;TriangleIndex < NumTriangles;TriangleIndex++)
		{
			// Lookup the triangle's vertices;
			FPrimitiveTriangleVertex Vertices[3];
			for(INT TriangleVertexIndex = 0;TriangleVertexIndex < 3;TriangleVertexIndex++)
			{
				const WORD VertexIndex = LODRenderData.IndexBuffer.Indices(TriangleIndex * 3 + TriangleVertexIndex);
				FPrimitiveTriangleVertex& Vertex = Vertices[bReverseWinding ? 2 - TriangleVertexIndex : TriangleVertexIndex];

				Vertex.WorldPosition = LocalToWorld.TransformFVector(LODRenderData.PositionVertexBuffer.VertexPosition(VertexIndex));
				Vertex.WorldTangentX = LocalToWorld.TransformNormal(LODRenderData.VertexBuffer.VertexTangentX(VertexIndex)).SafeNormal();
				Vertex.WorldTangentY = LocalToWorld.TransformNormal(LODRenderData.VertexBuffer.VertexTangentY(VertexIndex)).SafeNormal();
				Vertex.WorldTangentZ = LocalToWorldInverseTranspose.TransformNormal(LODRenderData.VertexBuffer.VertexTangentZ(VertexIndex)).SafeNormal();
			}

			// Pass the triangle to the caller's interface.
			PTDI->DefineTriangle(
				Vertices[0],
				Vertices[1],
				Vertices[2]
				);
		}
	}
}

/* ==========================================================================================================
	AStaticMeshCollectionActor
========================================================================================================== */
/* === AActor interface === */
/**
 * Updates the CachedLocalToWorld transform for all attached components.
 */
void AStaticMeshCollectionActor::UpdateComponentsInternal( UBOOL bCollisionUpdate/*=FALSE*/ )
{
	checkf(!HasAnyFlags(RF_Unreachable), TEXT("%s"), *GetFullName());
	checkf(!HasAnyFlags(RF_ArchetypeObject|RF_ClassDefaultObject), TEXT("%s"), *GetFullName());
	checkf(!ActorIsPendingKill(), TEXT("%s"), *GetFullName());

	// Local to world used for attached non static mesh components.
	const FMatrix& ActorToWorld = LocalToWorld();

	for(INT ComponentIndex = 0;ComponentIndex < Components.Num();ComponentIndex++)
	{	
		UActorComponent* ActorComponent = Components(ComponentIndex);
		if( ActorComponent != NULL )
		{
			UStaticMeshComponent* MeshComponent = Cast<UStaticMeshComponent>(ActorComponent);
			if( MeshComponent )
			{
				// never reapply the CachedParentToWorld transform for our StaticMeshComponents, since it will never change.
				MeshComponent->UpdateComponent(GWorld->Scene, this, MeshComponent->CachedParentToWorld);
			}
			else
			{
				ActorComponent->UpdateComponent(GWorld->Scene, this, ActorToWorld);
			}
		}
	}
}


/* === UObject interface === */
/**
 * Serializes the LocalToWorld transforms for the StaticMeshComponents contained in this actor.
 */
void AStaticMeshCollectionActor::Serialize( FArchive& Ar )
{
	Super::Serialize(Ar);

	if (!HasAnyFlags(RF_ClassDefaultObject) && Ar.GetLinker() != NULL )
	{
		if ( Ar.IsLoading() )
		{
			FMatrix IdentityMatrix;
			for ( INT CompIndex = 0; CompIndex < StaticMeshComponents.Num(); CompIndex++ )
			{
				if ( StaticMeshComponents(CompIndex) != NULL )
				{
					Ar << StaticMeshComponents(CompIndex)->CachedParentToWorld;
				}
				else
				{
					// even if we had a NULL component for whatever reason, we still need to read the matrix data
					// from the stream so that we de-serialize the same amount of data that was serialized.
					Ar << IdentityMatrix;
				}
			}

			Components = (TArrayNoInit<UActorComponent*>&)StaticMeshComponents;
			StaticMeshComponents.Empty();
		}
		else if ( Ar.IsSaving() )
		{
			// serialize the default matrix for any components which are NULL so that we are always guaranteed to
			// de-serialize the correct amount of data
			FMatrix IdentityMatrix(FMatrix::Identity);
			for ( INT CompIndex = 0; CompIndex < StaticMeshComponents.Num(); CompIndex++ )
			{
				if ( StaticMeshComponents(CompIndex) != NULL )
				{
					Ar << StaticMeshComponents(CompIndex)->CachedParentToWorld;
				}
				else
				{
					Ar << IdentityMatrix;
				}
			}
		}
	}
}


// EOF




