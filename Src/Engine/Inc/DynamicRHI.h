/*=============================================================================
	DynamicRHI.h: Dynamically bound Render Hardware Interface definitions.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#ifndef __DYNAMICRHI_H__
#define __DYNAMICRHI_H__ 1

// Forward declarations.
template<ERHIResourceTypes ResourceType>
class TDynamicRHIResourceReference;

#if USE_DYNAMIC_RHI

/** This type is just used to give a resource a distinct type when it's passed around outside of this reference counted wrapper. */
template<ERHIResourceTypes ResourceType>
class TDynamicRHIResource
{
};

//
// Statically bound RHI resource reference type definitions for the dynamically bound RHI.
//
#define DEFINE_DYNAMICRHI_REFERENCE_TYPE(Type,ParentType) \
	template<> class TDynamicRHIResource<RRT_##Type> : public TDynamicRHIResource<RRT_##ParentType> {}; \
	typedef TDynamicRHIResource<RRT_##Type>*			F##Type##RHIParamRef; \
	typedef TDynamicRHIResourceReference<RRT_##Type>	F##Type##RHIRef;

ENUM_RHI_RESOURCE_TYPES(DEFINE_DYNAMICRHI_REFERENCE_TYPE);

#undef DEFINE_DYNAMICRHI_REFERENCE_TYPE

/** The interface which is implemented by the dynamically bound RHI. */
class FDynamicRHI
{
public:

	/** Declare a virtual destructor, so the dynamic RHI can be deleted without knowing its type. */
	virtual ~FDynamicRHI() {}

	// The RHI methods are defined as virtual functions in URenderHardwareInterface.
	#define DEFINE_RHIMETHOD(Type,Name,ParameterTypesAndNames,ParameterNames,ReturnStatement,NullImplementation) virtual Type Name ParameterTypesAndNames = 0
	#include "RHIMethods.h"
	#undef DEFINE_RHIMETHOD

	// Reference counting API for the different resource types.
	#define DEFINE_DYNAMICRHI_REFCOUNTING_FORTYPE(Type,ParentType) \
		virtual void AddResourceRef(TDynamicRHIResource<RRT_##Type>* Reference) = 0; \
		virtual void RemoveResourceRef(TDynamicRHIResource<RRT_##Type>* Reference) = 0;
	ENUM_RHI_RESOURCE_TYPES(DEFINE_DYNAMICRHI_REFCOUNTING_FORTYPE);
	#undef DEFINE_DYNAMICRHI_REFCOUNTING_FORTYPE
};

/** A global pointer to the dynamically bound RHI implementation. */
extern FDynamicRHI* GDynamicRHI;

/**
 * A reference to a dynamically bound RHI resource.
 * When using the dynamically bound RHI, the reference counting goes through a dynamically bound interface in GDynamicRHI.
 * @param ResourceType - The type of resource the reference may point to.
 */
template<ERHIResourceTypes ResourceType>
class TDynamicRHIResourceReference
{
public:

	typedef TDynamicRHIResource<ResourceType>* ReferenceType;

	/** Default constructor. */
	TDynamicRHIResourceReference():
		Reference(NULL)
	{}

	/** Initialization constructor. */
	TDynamicRHIResourceReference(ReferenceType InReference)
	{
		Reference = InReference;
		if(Reference)
		{
			GDynamicRHI->AddResourceRef(Reference);
		}
	}

	/** Copy constructor. */
	TDynamicRHIResourceReference(const TDynamicRHIResourceReference& Copy)
	{
		Reference = Copy.Reference;
		if(Reference)
		{
			GDynamicRHI->AddResourceRef(Reference);
		}
	}

	/** Destructor. */
	~TDynamicRHIResourceReference()
	{
		if(Reference)
		{
			GDynamicRHI->RemoveResourceRef(Reference);
		}
	}

	/** Assignment operator. */
	TDynamicRHIResourceReference& operator=(ReferenceType InReference)
	{
		ReferenceType OldReference = Reference;
		if(InReference)
		{
			GDynamicRHI->AddResourceRef(InReference);
		}
		Reference = InReference;
		if(OldReference)
		{
			GDynamicRHI->RemoveResourceRef(OldReference);
		}
		return *this;
	}

	/** Assignment operator. */
	TDynamicRHIResourceReference& operator=(const TDynamicRHIResourceReference& InPtr)
	{
		return *this = InPtr.Reference;
	}

	/** Equality operator. */
	UBOOL operator==(const TDynamicRHIResourceReference& Other) const
	{
		return Reference == Other.Reference;
	}

	/** Dereference operator. */
	void* operator->() const
	{
		return Reference;
	}

	/** Dereference operator. */
	operator ReferenceType() const
	{
		return Reference;
	}

	/** Type hashing. */
	friend DWORD GetTypeHash(ReferenceType Reference)
	{
		return PointerHash(Reference);
	}

	// RHI reference interface.
	friend UBOOL IsValidRef(const TDynamicRHIResourceReference& Ref)
	{
		return Ref.Reference != NULL;
	}
	void SafeRelease()
	{
		*this = NULL;
	}

private:
	ReferenceType Reference;
};

/**
 * PORT3240: retail's RHI is the static D3D9 RHI, where a bound shader state reference is a 16-byte value (RHICreateBoundShaderState
 * 0x110D1360): the vertex declaration (+0), vertex shader (+4) and pixel shader (+8) references, then the shader platform it was created
 * for (+12, GRHIShaderPlatform at creation, 0x110D140C). RHISetBoundShaderState (0x110D2970) binds the three references. This dynamic RHI
 * keeps a single reference to the driver's bound shader state object at +0 (that object holds the three D3D references); +4 and +8 are
 * unused and stay zero. Cached bound shader states are recreated when the platform no longer matches GRHIShaderPlatform
 * (SetGlobalBoundShaderState 0x10AA9C99, RenderLightFunction 0x110C43A6, GetModShadowVolumeBoundShaderState 0x10F22F53).
 */
template<>
class TDynamicRHIResourceReference<RRT_BoundShaderState>
{
public:

	typedef TDynamicRHIResource<RRT_BoundShaderState>* ReferenceType;

	/** Default constructor. Retail clears the three references only (0x10AA1420); the platform is zeroed here too. */
	TDynamicRHIResourceReference():
		Reference(NULL),
		Platform(0)
	{
		Unused[0] = Unused[1] = 0;
	}

	/** Initialization constructor: a newly created bound shader state, for the current shader platform (defined in DynamicRHI.cpp). */
	TDynamicRHIResourceReference(ReferenceType InReference);

	/** Copy constructor. */
	TDynamicRHIResourceReference(const TDynamicRHIResourceReference& Copy):
		Reference(Copy.Reference),
		Platform(Copy.Platform)
	{
		Unused[0] = Unused[1] = 0;
		if(Reference)
		{
			GDynamicRHI->AddResourceRef(Reference);
		}
	}

	/** Destructor. */
	~TDynamicRHIResourceReference()
	{
		if(Reference)
		{
			GDynamicRHI->RemoveResourceRef(Reference);
		}
	}

	/** Assignment operator: a non-NULL bound shader state is taken to be for the current shader platform (defined in DynamicRHI.cpp). */
	TDynamicRHIResourceReference& operator=(ReferenceType InReference);

	/** Assignment operator (retail 0x10AA1440: the three references and the platform). */
	TDynamicRHIResourceReference& operator=(const TDynamicRHIResourceReference& InPtr)
	{
		SetReference(InPtr.Reference);
		Platform = InPtr.Platform;
		return *this;
	}

	/** Equality operator. */
	UBOOL operator==(const TDynamicRHIResourceReference& Other) const
	{
		return Reference == Other.Reference;
	}

	/** Dereference operator. */
	void* operator->() const
	{
		return Reference;
	}

	/** Dereference operator. */
	operator ReferenceType() const
	{
		return Reference;
	}

	/** Type hashing. */
	friend DWORD GetTypeHash(ReferenceType Reference)
	{
		return PointerHash(Reference);
	}

	// RHI reference interface.
	friend UBOOL IsValidRef(const TDynamicRHIResourceReference& Ref)
	{
		return Ref.Reference != NULL;
	}
	/** Releases the reference; the platform is left alone (retail releases the three references only, 0x10AADF35). */
	void SafeRelease()
	{
		SetReference(NULL);
	}

	/** @return the shader platform the bound shader state was created for (+12). */
	INT GetPlatform() const
	{
		return Platform;
	}

private:

	void SetReference(ReferenceType InReference)
	{
		ReferenceType OldReference = Reference;
		if(InReference)
		{
			GDynamicRHI->AddResourceRef(InReference);
		}
		Reference = InReference;
		if(OldReference)
		{
			GDynamicRHI->RemoveResourceRef(OldReference);
		}
	}

	ReferenceType Reference;
	DWORD Unused[2];
	INT Platform;
};

// Implement the statically bound RHI methods to simply call the dynamic RHI.
#define DEFINE_RHIMETHOD(Type,Name,ParameterTypesAndNames,ParameterNames,ReturnStatement,NullImplementation) \
	FORCEINLINE Type RHI##Name ParameterTypesAndNames \
	{ \
		check(GDynamicRHI); \
		ReturnStatement GDynamicRHI->Name ParameterNames; \
	}
#include "RHIMethods.h"
#undef DEFINE_RHIMETHOD

#endif

#endif
