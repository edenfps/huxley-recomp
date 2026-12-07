//------------------------------------------------------------------------------
// PORT3240: link compatibility with the prebuilt FaceFX 1.7.2 FxStudio.lib.
//
// Retail HuxleyMMOGame.exe links FaceFX 1.7.1 (SDK, Studio, CG, Analysis).  The SDK in
// this tree is now the 1.7.1 SDK (see the PORT3240 comments in FxSDK.cpp, FxArchive.cpp,
// FxPhonemeMap.cpp, FxPhonemeEnum.h, FxCompiledFaceGraph.cpp, FxActorInstance.cpp), but
// ThirdParty\Lib\FxStudio.lib is still the leaked 1.7.2 build, which references two SDK
// symbols that only exist in 1.7.2.  They are defined here, NOT in retail, so that the
// exe still links; they add no data members and change no layout.  Delete this file when
// a 1.7.1 FxStudio.lib is available (or the editor-only Studio code is dropped).
//------------------------------------------------------------------------------

#include "FxArchive.h"
#include "FxSDK.h"
#include "FxPhonemeEnum.h"

namespace OC3Ent
{

namespace Face
{

const FxChar* FxArchive::GetSDKVersionString( void )
{
	// 1.7.2 kept a heap copy in the archive; a function static is enough for the editor-only caller.
	static FxChar versionString[16];
	FxString version = FxSDKConvertVersionToString(_sdkVersion);
	FxSize length = version.Length();
	if( length > 15 ) length = 15;
	for( FxSize i = 0; i < length; ++i )
	{
		versionString[i] = version[i];
	}
	versionString[length] = 0;
	return versionString;
}

// The 1.7.2 old (43 phoneme) -> new (66 phoneme) phoneme update table, used by the prebuilt 1.7.2 Studio.
static const int EnumUpdateMapVersion0To1[] = {0x22,0x33,0x25,0x3c,0x38,0x27,0x3d,0x3e,0x32,0x29,0x3f,0x40,0x35,0x2d,0x39,0x36,0x12,0x14,0x13,0x15,0xe,0x10,017,0x11,0x7,010,0x9,0x1c,0x1a,0x1d,0x1b,0x19,0x2,0x4,0x21,0x6,0x1,0x3,0x5,0x20,0x0,0x0,0xc};

class FxPhonemeUtility
{
public:
	static const FxPhoneme UpdatePhoneme( int oldPhoneme );
	static const FxPhoneme UpdatePhoneme( FxPhoneme oldPhoneme );
};

const FxPhoneme FxPhonemeUtility::UpdatePhoneme( int oldPhoneme )
{
	return static_cast<FxPhoneme>(EnumUpdateMapVersion0To1[oldPhoneme]);
}

const FxPhoneme FxPhonemeUtility::UpdatePhoneme( FxPhoneme oldPhoneme )
{
	return UpdatePhoneme(static_cast<int>(oldPhoneme));
}

} // namespace Face

} // namespace OC3Ent
