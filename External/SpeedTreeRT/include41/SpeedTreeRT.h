///////////////////////////////////////////////////////////////////////
//  SpeedTreeRT.h - SpeedTreeRT 4.1 interface, RECONSTRUCTED for the Huxley 3240 port.
//
//  The SDK that ships in External/SpeedTreeRT is 1.8.0; retail HuxleyMMOGame.exe statically links SpeedTreeRT 4.1
//  ("SpeedTreeRT Version 4.1 (Windows PC)"), and the game ships the same 4.1 code as Binaries\SpeedTreeRT.dll
//  (md5 30ed10f4..., exports with MSVC C++ names). This header declares exactly the exported 4.1 API the engine needs,
//  so the engine links against SpeedTreeRT41.lib (import lib made from the DLL's exports, lib/PC/Release).
//
//  Every struct layout was recovered, not remembered:
//    - sizes from the DLL's compiler-generated operator= (rep movsd counts) and ctors/dtors,
//    - field meaning from CSpeedTreeRT::GetBranchGeometry / GetBillboardGeometry / UpdateBillboardGeometry /
//      GetLodValues / GetGeometry and the billboard basis init in the DLL,
//    - leaf / leaf-card / leaf-mesh fields from retail's FSpeedTreeResourceHelper leaf builder (24v8 0x10EF0220).
//  sizeof: SGeometry 0x198, SIndexed 0x60, SLeaf 0x48, SCard 0x24, SMesh 0x20, S360Billboard 0x34,
//          SHorzBillboard 0x9C, SLodValues 0x24, CSpeedTreeRT 0xF8 (ctor writes up to +0xF4), CSpeedWind 4 (pimpl).
///////////////////////////////////////////////////////////////////////

#pragma once

#if (defined(WIN32) || defined(XENON)) && defined(SPEEDTREE_DLL_EXPORTS)
	#define ST_STORAGE_CLASS __declspec(dllexport)
#else
	#define ST_STORAGE_CLASS
#endif

#define CALL_CONV __cdecl

class CTreeFileAccess;
class CSpeedTreeAllocator;

// GetGeometry() bit vector (CSpeedTreeRT::GetGeometry tests 1/2/4/8)
enum
{
	SpeedTree_BranchGeometry	= (1 << 0),
	SpeedTree_FrondGeometry		= (1 << 1),
	SpeedTree_LeafGeometry		= (1 << 2),
	SpeedTree_BillboardGeometry	= (1 << 3),
	SpeedTree_AllGeometry		= (SpeedTree_BranchGeometry | SpeedTree_FrondGeometry | SpeedTree_LeafGeometry | SpeedTree_BillboardGeometry)
};

///////////////////////////////////////////////////////////////////////
//  CSpeedTreeRT

class ST_STORAGE_CLASS CSpeedTreeRT
{
public:
	enum EWindMethod			{ WIND_GPU, WIND_CPU, WIND_NONE };					// SetBranchWindMethod: 2 = none, 1 = cpu
	enum ELightingMethod		{ LIGHT_DYNAMIC, LIGHT_STATIC };
	enum EStaticLightingStyle	{ SLS_BASIC, SLS_USE_LIGHT_SOURCES, SLS_SIMULATE_SHADOWS };
	enum ECollisionObjectType	{ CO_SPHERE, CO_CAPSULE, CO_BOX };
	enum EMemoryPreference		{ MP_FAVOR_SMALLER_FOOTPRINT, MP_FAVOR_LESS_FRAGMENTATION };
	enum ETextureLayers			{ TL_DIFFUSE, TL_DETAIL, TL_NORMAL, TL_HEIGHT, TL_SPECULAR, TL_USER1, TL_USER2, TL_SHADOW,
								  TL_NUM_TEX_LAYERS };								// GetTextureLayerName 0..7

	///////////////////////////////////////////////////////////////////
	//  SGeometry (0x198)
	struct ST_STORAGE_CLASS SGeometry
	{
		// branches / fronds (0x60)
		struct ST_STORAGE_CLASS SIndexed
		{
			SIndexed( );
			~SIndexed( );

			int						m_nNumLods;					// 0x00
			const int*				m_pNumStrips;				// 0x04 [lod]
			const int**				m_pStripLengths;			// 0x08 [lod][strip]
			const int***			m_pStrips;					// 0x0C [lod][strip][index]
			int						m_nNumVertices;				// 0x10
			const unsigned int*		m_pColors;					// 0x14
			const float*			m_pNormals;					// 0x18 (3 per vertex)
			const float*			m_pBinormals;				// 0x1C
			const float*			m_pTangents;				// 0x20
			const float*			m_pCoords;					// 0x24
			const float*			m_pWindWeights[2];			// 0x28
			const unsigned char*	m_pWindMatrixIndices[2];	// 0x30
			const float*			m_pLodFadeHints;			// 0x38
			float					m_fAlphaTestValue;			// 0x3C
			const float*			m_pTexCoords[TL_NUM_TEX_LAYERS];	// 0x40 (2 per vertex)
		};

		// leaves, one per LOD (0x48)
		struct ST_STORAGE_CLASS SLeaf
		{
			SLeaf( );
			SLeaf( const SLeaf& );
			virtual ~SLeaf( );
			SLeaf& operator=( const SLeaf& );

			struct ST_STORAGE_CLASS SMesh						// 0x20
			{
				SMesh( );
				~SMesh( );

				int						m_nNumVertices;			// 0x00
				const float*			m_pCoords;				// 0x04
				const float*			m_pTexCoords;			// 0x08
				const float*			m_pNormals;				// 0x0C
				const float*			m_pBinormals;			// 0x10
				const float*			m_pTangents;			// 0x14
				int						m_nNumIndices;			// 0x18
				const int*				m_pIndices;				// 0x1C
			};

			struct ST_STORAGE_CLASS SCard						// 0x24
			{
				SCard( );
				~SCard( );

				float					m_fWidth;				// 0x00
				float					m_fHeight;				// 0x04
				float					m_afPivotPoint[2];		// 0x08
				float					m_afAngleOffsets[2];	// 0x10 (degrees)
				const float*			m_pTexCoords;			// 0x18
				const float*			m_pCoords;				// 0x1C
				const SMesh*			m_pMesh;				// 0x20 (NULL = card)
			};

			int						m_nDiscreteLodLevel;		// 0x04
			int						m_nNumLeaves;				// 0x08
			float					m_fLeafRockScalar;			// 0x0C
			float					m_fLeafRustleScalar;		// 0x10
			const unsigned char*	m_pLeafMapIndices;			// 0x14
			const unsigned char*	m_pLeafCardIndices;			// 0x18
			const float*			m_pCenterCoords;			// 0x1C
			const unsigned int*		m_pColors;					// 0x20
			const float*			m_pDimming;					// 0x24
			const float*			m_pNormals;					// 0x28 (12 per leaf)
			const float*			m_pBinormals;				// 0x2C
			const float*			m_pTangents;				// 0x30
			const float*			m_pWindWeights[2];			// 0x34
			const unsigned char*	m_pWindMatrixIndices[2];	// 0x3C
			SCard*					m_pCards;					// 0x44
		};

		// camera-facing 360 billboard (0x34)
		struct ST_STORAGE_CLASS S360Billboard
		{
			S360Billboard( );

			float					m_fWidth;					// 0x00
			float					m_fHeight;					// 0x04
			int						m_nNumImages;				// 0x08
			const float*			m_pTexCoordTable;			// 0x0C (8 floats per image)
			const float*			m_pCoords;					// 0x10
			const float*			m_pTexCoords[2];			// 0x14
			const float*			m_pNormals;					// 0x1C
			const float*			m_pBinormals;				// 0x20
			const float*			m_pTangents;				// 0x24
			float					m_afAlphaTestValues[2];		// 0x28
			float					m_fAlphaTestScalar;			// 0x30 (copied from the tree, purpose unverified)
		};

		// horizontal (overhead) billboard (0x9C)
		struct ST_STORAGE_CLASS SHorzBillboard
		{
			SHorzBillboard( );

			const float*			m_pCoords;					// 0x00
			const float*			m_pTexCoords;				// 0x04
			float					m_afNormals[12];			// 0x08 (0,0,1)
			float					m_afBinormals[12];			// 0x38 (0,1,0)
			float					m_afTangents[12];			// 0x68 (1,0,0)
			float					m_fAlphaTestValue;			// 0x98
		};

		SGeometry( );
		~SGeometry( );
		SGeometry& operator=( const SGeometry& );

		SIndexed				m_sBranches;					// 0x000
		SIndexed				m_sFronds;						// 0x060
		int						m_nNumLeafLods;					// 0x0C0
		SLeaf*					m_pLeaves;						// 0x0C4
		S360Billboard			m_s360Billboard;				// 0x0C8
		SHorzBillboard			m_sHorzBillboard;				// 0x0FC
	};

	///////////////////////////////////////////////////////////////////
	//  SLodValues (0x24)
	struct ST_STORAGE_CLASS SLodValues
	{
		SLodValues( );

		int						m_nBranchActiveLod;				// 0x00
		float					m_fBranchAlphaTestValue;		// 0x04
		int						m_nFrondActiveLod;				// 0x08
		float					m_fFrondAlphaTestValue;			// 0x0C
		int						m_anLeafActiveLods[2];			// 0x10
		float					m_afLeafAlphaTestValues[2];		// 0x18
		float					m_fBillboardFadeOut;			// 0x20
	};

	// construction / copying
	CSpeedTreeRT( );
	CSpeedTreeRT( const CSpeedTreeRT& );
	virtual ~CSpeedTreeRT( );
	CSpeedTreeRT& operator=( const CSpeedTreeRT& );

	static void*				CALL_CONV operator new( unsigned int nSize );
	static void*				CALL_CONV operator new[]( unsigned int nSize );
	static void					CALL_CONV operator delete( void* pBlock );
	static void					CALL_CONV operator delete[]( void* pBlock );

	// authorization / errors / version
	static bool					CALL_CONV Authorize( const char* pKey );
	static bool					CALL_CONV IsAuthorized( void );
	static const char*			CALL_CONV GetCurrentError( void );
	static void					CALL_CONV ResetError( void );
	static const char*			CALL_CONV Version( void );

	// loading / saving / instancing
	bool						LoadTree( const char* pFilename );
	bool						LoadTree( const unsigned char* pBlock, unsigned int nNumBytes );
	unsigned char*				SaveTree( unsigned int& nNumBytes, bool bSaveLeaves = false ) const;
	bool						Compute( const float* pTransform = 0, unsigned int nSeed = 1, bool bCompositeStrips = true );
	CSpeedTreeRT*				Clone( void ) const;
	const CSpeedTreeRT*			InstanceOf( void ) const;
	CSpeedTreeRT*				MakeInstance( void );
	void						DeleteTransientData( void );
	void						DeleteBranchGeometry( void );
	void						DeleteFrondGeometry( void );
	void						DeleteLeafGeometry( void );

	// geometry
	void						GetGeometry( SGeometry& sGeometry, unsigned int uiBitVector = SpeedTree_AllGeometry );
	void						UpdateBillboardGeometry( SGeometry& sGeometry );
	static void					CALL_CONV UpdateBillboardLighting( SGeometry::S360Billboard& sBillboard );
	void						UpdateLeafCards( SGeometry& sGeometry );
	unsigned char*				GetFrondGeometryMapIndexes( int nLodLevel ) const;
	const float*				GetLeafBillboardTable( unsigned int& nEntryCount ) const;

	// lod
	void						ComputeLodLevel( void );
	float						GetLodLevel( void ) const;
	void						SetLodLevel( float fLodLevel );
	static void					CALL_CONV SetDropToBillboard( bool bFlag );
	void						GetLodLimits( float& fNear, float& fFar ) const;
	void						SetLodLimits( float fNear, float fFar );
	int							GetDiscreteBranchLodLevel( float fLodLevel ) const;
	int							GetDiscreteFrondLodLevel( float fLodLevel ) const;
	int							GetDiscreteLeafLodLevel( float fLodLevel ) const;
	int							GetNumBranchLodLevels( void ) const;
	int							GetNumFrondLodLevels( void ) const;
	int							GetNumLeafLodLevels( void ) const;
	void						GetLodValues( SLodValues& sLodValues, float fLodLevel = -1.0f );
	static void					CALL_CONV GetHorzBillboardFadeAngles( float& fStart, float& fEnd );
	static void					CALL_CONV SetHorzBillboardFadeAngles( float fStart, float fEnd );
	static float				CALL_CONV GetHorzBillboardFadeValue( void );

	// triangle counts (fLodLevel as GetLodValues: -1 = current)
	int							GetNumBranchTriangles( float fLodLevel = 1.0f );
	int							GetNumFrondTriangles( float fLodLevel = 1.0f );
	int							GetNumLeafTriangles( float fLodLevel = 1.0f );

	// lighting
	ELightingMethod				GetBranchLightingMethod( void ) const;
	void						SetBranchLightingMethod( ELightingMethod eMethod );
	ELightingMethod				GetFrondLightingMethod( void ) const;
	void						SetFrondLightingMethod( ELightingMethod eMethod );
	ELightingMethod				GetLeafLightingMethod( void ) const;
	void						SetLeafLightingMethod( ELightingMethod eMethod );
	EStaticLightingStyle		GetStaticLightingStyle( void ) const;
	void						SetStaticLightingStyle( EStaticLightingStyle eStyle );
	float						GetLeafLightingAdjustment( void ) const;
	void						SetLeafLightingAdjustment( float fScalar );
	static bool					CALL_CONV GetLightState( unsigned int nLightIndex );
	static void					CALL_CONV SetLightState( unsigned int nLightIndex, bool bLightOn );
	static const float*			CALL_CONV GetLightAttributes( unsigned int nLightIndex );
	static void					CALL_CONV SetLightAttributes( unsigned int nLightIndex, const float afLightAttributes[16] );
	const float*				GetBranchMaterial( void ) const;
	void						SetBranchMaterial( const float* pMaterial );
	const float*				GetFrondMaterial( void ) const;
	void						SetFrondMaterial( const float* pMaterial );
	const float*				GetLeafMaterial( void ) const;
	void						SetLeafMaterial( const float* pMaterial );

	// camera / time
	static void					CALL_CONV GetCamera( float* pPosition, float* pDirection );
	static void					CALL_CONV SetCamera( const float* pPosition, const float* pDirection );
	static void					CALL_CONV GetCameraAngles( float& fAzimuth, float& fPitch );
	static void					CALL_CONV SetTime( float fTime );

	// wind
	EWindMethod					GetBranchWindMethod( void ) const;
	void						SetBranchWindMethod( EWindMethod eMethod );
	EWindMethod					GetFrondWindMethod( void ) const;
	void						SetFrondWindMethod( EWindMethod eMethod );
	EWindMethod					GetLeafWindMethod( void ) const;
	void						SetLeafWindMethod( EWindMethod eMethod );
	float						GetWindStrength( void ) const;
	float						SetWindStrength( float fNewStrength, float fOldStrength, float fFrequencyTimeOffset );
	void						SetWindStrengthAndLeafAngles( float fNewStrength, const float* pRockAngles, const float* pRustleAngles, unsigned int uiNumRockAngles );
	void						ComputeWindEffects( bool bBranches, bool bLeaves, bool bFronds );
	void						ResetLeafWindState( void );
	bool						GetLeafRockingState( void ) const;
	void						SetLeafRockingState( bool bFlag );
	void						SetNumLeafRockingGroups( unsigned int nRockGroups );
	static void					CALL_CONV SetNumWindMatrices( int nNumMatrices );
	static void					CALL_CONV SetWindMatrix( unsigned int nMatrixIndex, const float* pMatrix );
	void						GetLocalMatrices( unsigned int& nStartingMatrix, unsigned int& nMatrixSpan );
	void						SetLocalMatrices( unsigned int nStartingMatrix, unsigned int nMatrixSpan );

	// collision
	int							GetNumCollisionObjects( void );
	void						GetCollisionObject( unsigned int nIndex, ECollisionObjectType& eType, float* pPosition, float* pDimensions, float* pEulerAngles );

	// tree attributes
	void						GetBoundingBox( float* pBounds ) const;
	const float*				GetTreePosition( void ) const;
	void						SetTreePosition( float x, float y, float z );
	void						GetTreeSize( float& fSize, float& fVariance ) const;
	void						SetTreeSize( float fNewSize, float fNewVariance );
	unsigned int				GetSeed( void ) const;
	const char*					GetUserData( void ) const;

	// textures
	static bool					CALL_CONV GetTextureFlip( void );
	static void					CALL_CONV SetTextureFlip( bool bFlag );
	static const char*			CALL_CONV GetTextureLayerName( ETextureLayers eLayer );
	void						SetBranchTextureFilename( const char* pFilename );
	void						SetFrondTextureFilename( unsigned int nFrondMapIndex, const char* pFilename );
	void						SetFrondTextureCoords( unsigned int nFrondMapIndex, const float* pTexCoords );
	void						SetLeafTextureFilename( unsigned int nLeafMapIndex, const char* pFilename );
	void						SetLeafTextureCoords( unsigned int nLeafMapIndex, const float* pTexCoords );
	void						SetLeafTargetAlphaMask( unsigned char ucMask );

	// memory
	static void					CALL_CONV SetAllocator( CSpeedTreeAllocator* pAllocator );
	static EMemoryPreference	CALL_CONV GetMemoryPreference( void );
	static void					CALL_CONV SetMemoryPreference( EMemoryPreference ePref );
	static unsigned int			CALL_CONV GetMemoryUsage( void );

private:
	unsigned char				m_aImplementation[0xF8 - 4];	// pimpl pointers + settings, initialized by the DLL ctor
};

///////////////////////////////////////////////////////////////////////
//  CSpeedWind (4 bytes: pointer to the DLL's implementation object)

class ST_STORAGE_CLASS CSpeedWind
{
public:
	CSpeedWind( );
	CSpeedWind( const CSpeedWind& cCopy );
	~CSpeedWind( );
	CSpeedWind& operator=( const CSpeedWind& cRight );

	void						SetQuantities( int iNumWindMatrices, int iNumLeafAngles );
	void						GetQuantities( int& iNumWindMatrices, int& iNumLeafAngles ) const;
	void						SetWindResponse( float fResponse, float fReponseLimit );
	void						GetWindResponse( float& fResponse, float& fReponseLimit ) const;
	void						SetWindStrengthAndDirection( float fStrength, float fDirectionX, float fDirectionY, float fDirectionZ );
	void						GetWindStrengthAndDirection( float& fStrength, float& fDirectionX, float& fDirectionY, float& fDirectionZ ) const;
	void						SetMaxBendAngle( float fMaxBendAngle );
	float						GetMaxBendAngle( void ) const;
	void						SetExponents( float fBranchExponent, float fLeafExponent );
	void						GetExponents( float& fBranchExponent, float& fLeafExponent ) const;
	void						SetGusting( float fGustStrengthMin, float fGustStrengthMax, float fGustFrequency, float fGustDurationMin, float fGustDurationMax );
	void						GetGusting( float& fGustStrengthMin, float& fGustStrengthMax, float& fGustFrequency, float& fGustDurationMin, float& fGustDurationMax ) const;
	void						SetBranchHorizontal( float fLowWindAngle, float fHighWindAngle, float fLowWindSpeed, float fHighWindSpeed );
	void						GetBranchHorizontal( float& fLowWindAngle, float& fHighWindAngle, float& fLowWindSpeed, float& fHighWindSpeed ) const;
	void						SetBranchVertical( float fLowWindAngle, float fHighWindAngle, float fLowWindSpeed, float fHighWindSpeed );
	void						GetBranchVertical( float& fLowWindAngle, float& fHighWindAngle, float& fLowWindSpeed, float& fHighWindSpeed ) const;
	void						SetLeafRocking( float fLowWindAngle, float fHighWindAngle, float fLowWindSpeed, float fHighWindSpeed );
	void						GetLeafRocking( float& fLowWindAngle, float& fHighWindAngle, float& fLowWindSpeed, float& fHighWindSpeed ) const;
	void						SetLeafRustling( float fLowWindAngle, float fHighWindAngle, float fLowWindSpeed, float fHighWindSpeed );
	void						GetLeafRustling( float& fLowWindAngle, float& fHighWindAngle, float& fLowWindSpeed, float& fHighWindSpeed ) const;
	void						SetUseRandomBuffer( bool bUse, unsigned int uiSeed );

	// fCameraX/Y/Z are read only when bUpdateLeafAngleMatrices (CSpeedWind::Advance -> internal advance in the DLL)
	void						Advance( float fCurrentTime, bool bUpdateMatrices = true, bool bUpdateLeafAngleMatrices = false,
										 float fCameraX = 0.0f, float fCameraY = 0.0f, float fCameraZ = 1.0f );
	void						UpdateTree( CSpeedTreeRT* pTree );
	void						UpdateSpeedTreeRT( void );
	float						GetFinalStrength( void );
	void						Reset( void );

	unsigned int				GetNumWindMatrices( void ) const;
	float*						GetWindMatrix( unsigned int uiIndex ) const;
	unsigned int				GetNumLeafAngleMatrices( void ) const;
	float*						GetLeafAngleMatrix( unsigned int uiIndex ) const;
	bool						GetRockAngles( float* pAngles ) const;
	bool						GetRustleAngles( float* pAngles ) const;

	bool						Load( const char* pFilename );
	bool						Load( char* pData, unsigned int uiNumBytes );
	bool						Save( const char* pFilename ) const;
	char*						Save( unsigned int& uiNumBytes ) const;

	void						InterpolateParameters( CSpeedWind* pWind1, CSpeedWind* pWind2, float fInterpolation );
	void						BlendParameters( CSpeedWind** pWinds, float* pWeights, unsigned int uiNumWinds );

private:
	void*						m_pImplementation;
};
