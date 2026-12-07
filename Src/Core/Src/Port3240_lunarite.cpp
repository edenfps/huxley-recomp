/*=============================================================================
	Port3240_lunarite.cpp: the master switch for Lunarite client changes ported into the recomp (2026-11-28, user-approved).

	Not retail behaviour. The live Lunarite client is the retail exe with byte patches (tools/patches/*.py, the d3dx9 proxy's
	guarded patches at retail addresses); those patches can not apply to the recomp, so their behaviour is re-implemented in
	source, every site guarded by Port3240_IsLunarite() and marked "LUNARITE:".

	ON only when Binaries\Lunarite.on exists next to the exe or the command line has -LUNARITE (the user's play copy gets the
	file from Tools/make_playcopy.py). OFF otherwise, and always OFF when HUXLEY_AUTOTEST_PRISTINE=1 (every harness run) or the
	command line has -PRISTINE - so the 1:1 retail parity tests (test copies have no marker) stay pure retail.
=============================================================================*/

#include "CorePrivate.h"

INT GPort3240LunariteFOV = 0;		// LUNARITE: profile setting 503, 0 = not loaded yet (fov_slider_patch.py global 0x12483FE8)
INT GPort3240LunariteUISize = 0;	// LUNARITE: profile setting 504, 0 = not loaded yet (ui_size_slider.py global 0x12483FF8)

static INT GPort3240LunariteState = -1;	// -1 = not evaluated yet

UBOOL Port3240_IsLunarite()
{
	if( GPort3240LunariteState < 0 )
	{
		UBOOL bOn = FALSE;
		TCHAR Pristine[8] = TEXT("");
		appGetEnvironmentVariable( TEXT("HUXLEY_AUTOTEST_PRISTINE"), Pristine, ARRAY_COUNT(Pristine) );
		const UBOOL bPristine = Pristine[0] == TEXT('1') || ParseParam( appCmdLine(), TEXT("PRISTINE") );
		if( !bPristine )
		{
			bOn = ParseParam( appCmdLine(), TEXT("LUNARITE") ) || GFileManager->FileSize( TEXT("Lunarite.on") ) >= 0;
		}
		GPort3240LunariteState = bOn ? 1 : 0;
	}
	return GPort3240LunariteState == 1;
}

/** LUNARITE: Field of View slider (fov_slider_patch.py SCENE_CODE, cave 0x12688100): the scaled FOV is capped at max(base, 120), so
 *  the slider never widens a view past 120 (mount cameras start wider than the walking one) and a view the game itself sets wider
 *  keeps it. Setting 0 (profile not loaded yet) or outside 30..170 leaves the angle alone. */
FLOAT Port3240_LunariteScaleFOV( FLOAT BaseFOV )
{
	const INT FOVSetting = GPort3240LunariteFOV;
	if( (UINT)(FOVSetting - 30) > 140 )
	{
		return BaseFOV;
	}
	const FLOAT ScaledFOV = BaseFOV * (FLOAT)FOVSetting * (1.0f / 80.0f);
	const FLOAT LimitFOV = 120.0f >= BaseFOV ? 120.0f : BaseFOV;
	return LimitFOV >= ScaledFOV ? ScaledFOV : LimitFOV;
}

/** LUNARITE: the d3dx9 proxy applies some of its exe patches (client-dll/source/D3D9Hooks.cpp) unless a marker file
 *  d3dx9_31_<feature>.off sits next to it in Binaries; the ported patches honour the same files. */
UBOOL Port3240_IsLunariteFeatureOn( const TCHAR* OffMarker )
{
	return Port3240_IsLunarite() && GFileManager->FileSize( *(FString(appBaseDir()) + OffMarker) ) < 0;
}
