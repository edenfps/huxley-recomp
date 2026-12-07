/*=============================================================================
	DynamicRHIResourceArray.h: Resource array definitions for dynamically bound RHIs.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

/** alignment for supported resource types */
enum EResourceAlignment
{
	VERTEXBUFFER_ALIGNMENT	=DEFAULT_ALIGNMENT,
	INDEXBUFFER_ALIGNMENT	=DEFAULT_ALIGNMENT
};

/**
 * A array which allocates memory which can be used for UMA rendering resources.
 * In the dynamically bound RHI, it isn't any different from the default array type,
 * since none of the dynamically bound RHI implementations have UMA.
 * @param bNeedsCPUAccess -	TRUE if this array needs to be accessed by the CPU.  
 *							Prevents the UMA array from being unloaded on non-UMA systems.
 */
template< typename ElementType, UBOOL bNeedsCPUAccess = FALSE, DWORD Alignment=DEFAULT_ALIGNMENT >
class TResourceArray : public TArray<ElementType,Alignment>, public FResourceArrayInterface
{
public:

	// FResourceArrayInterface
	virtual const void* GetResourceData() const 
	{ 
		return &(*this)(0); 
	}
	virtual DWORD GetResourceDataSize() const
	{
		return Num() * sizeof(ElementType);
	}
	virtual void Discard()
	{
		// Only discard the resource memory on clients, and if the CPU doesn't need access to it.
		// Non-clients can't discard the data because they may need to serialize it.
		if(!bNeedsCPUAccess && !GIsEditor && !GIsUCC)
		{
			this->Empty();
		}
	}
	virtual UBOOL IsStatic() const
	{
		return FALSE;
	}

	// Assignment operators.
	TResourceArray& operator=(const TResourceArray& Other)
	{
		TArray<ElementType,Alignment>::operator=(Other);
		return *this;
	}
	TResourceArray& operator=(const TArray<ElementType,Alignment>& Other)
	{
		TArray<ElementType,Alignment>::operator=(Other);
		return *this;
	}

	// Serializer.
	friend FArchive& operator<<(FArchive& Ar,TResourceArray& ResourceArray)
	{
		return Ar << *(TArray<ElementType,Alignment>*)&ResourceArray;
	}
};
