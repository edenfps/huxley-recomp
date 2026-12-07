"""Build the FaceFX SDK (External/FaceFX/FxSDK, 1.7.1 retail port) from source as FxSDK_Unreal_Release.lib.

Why: the FxSDK_Unreal_Release.lib shipped in the leaked tree is a prebuilt, unoptimised FaceFX 1.7.2 library.  Retail
links FaceFX 1.7.1 (FxSDKGetVersion 1710, build id "1710100231"), so the SDK is compiled here from the PORT3240-edited
sources with the same flags as every other engine module (Tools/build.py) and written over
External/FaceFX/FxSDK/lib/win32/vs8/FxSDK_Unreal_Release.lib, the file Engine's #pragma comment(lib) in UnFaceFXSupport.cpp
names (the exe link resolves it through the library search path).  The original prebuilt lib is kept as
External/FaceFX/FxSDK/_orig172/FxSDK_Unreal_Release.1.7.2prebuilt-Od.lib (outside the library path).

Usage (via Tools\build_fxsdk.cmd or a vcvarsall x86 shell):  python -I Tools/build_fxsdk.py [--force]
"""
import os, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build
build.CONFIG = 'Unreal Release|Win32'
build.VCPROJ['FxSDK'] = r'..\External\FaceFX\FxSDK\FxSDK.vcproj'
# Always rebuild everything: build.py's staleness check skips headers under External\, so an edited FxSDK
# header would otherwise not recompile its users.
build.FORCE = True
if not build.build('FxSDK', extra=['/DGAMENAME=HUXLEYGAME']):
    sys.exit(1)
src = os.path.join(build.ROOT, 'Lib', 'Release', 'FxSDK.lib')
dst = os.path.join(build.ROOT, 'External', 'FaceFX', 'FxSDK', 'lib', 'win32', 'vs8', 'FxSDK_Unreal_Release.lib')
shutil.copy2(src, dst)
print('wrote', dst)
