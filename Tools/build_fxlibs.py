r"""Build the FaceFX 1.7.1 libraries other than the SDK (FxCG, FxAnalysis, FaceFX Studio) from source.

Why: the leaked tree ships prebuilt FaceFX *1.7.2* binaries of these (FxCG_Unreal_Release.lib, FxAnalysis_Unreal_Release.lib,
ThirdParty\Lib\FxStudio.lib) which use the 66 entry PHON_* phoneme list; retail links FaceFX 1.7.1 (43 phoneme PHONEME_* list,
see Tools/build_fxsdk.py).  The PORT3240-edited sources are compiled here with the same flags as every other engine module
(Tools/build.py):

  FxCG        -> External/FaceFX/FxCG/lib/win32/vs8/FxCG_Unreal_Release.lib        (the file UnrealEd's FaceFXStudioLibs.cpp names)
  FxAnalysis  -> External/FaceFX/FxAnalysis/lib/win32/vs8/FxAnalysis171_Unreal_Release.lib (FxAnalysis.obj + FxUnicodeTextTagParser.obj
                 only; the prebuilt 1.7.2 FxAnalysis_Unreal_Release.lib also holds the proprietary Fonix speech analysis objects, no
                 source, and stays as it is)
  FxStudio    -> ThirdParty/Lib/FxStudio.lib (the copy the exe link takes; the leaked 1.7.2 binary is kept next to it as
                 FxStudio.lib.1.7.2leaked, and the old Webzen-virtuals swap Tools/rebuild_fxstudio_main is obsolete)

The prebuilt libs are backed up to <name>.1.7.2prebuilt next to them the first time.
Usage (Tools\build_fxlibs.cmd or a vcvarsall x86 shell):  python -I Tools/build_fxlibs.py [FxCG] [FxAnalysis] [FxStudio] [--only a.cpp,b.cpp]
"""
import os, shutil, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build
ROOT = build.ROOT
FF = os.path.join(ROOT, 'External', 'FaceFX')
args = [a for a in sys.argv[1:] if not a.startswith('--')]
only = None
if '--only' in sys.argv:
    only = sys.argv[sys.argv.index('--only') + 1].split(',')
    args = [a for a in args if a not in only]
targets = args or ['FxCG', 'FxAnalysis', 'FxStudio']
build.FORCE = True    # build.py's staleness check skips headers under External\, so always recompile
EXTRA = ['/DGAMENAME=HUXLEYGAME', '/DWITH_FACEFX=1']


def backup(path, suffix):
    if os.path.exists(path) and not os.path.exists(path + suffix):
        shutil.copy2(path, path + suffix)


def sh(cmd, cwd=None):
    p = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, errors='replace')
    return p.returncode, p.stdout + p.stderr


ok = True
if 'FxCG' in targets:
    build.CONFIG = 'Unreal Release|Win32'
    build.VCPROJ['FxCG'] = r'..\External\FaceFX\FxCG\FxCG.vcproj'
    if not build.build('FxCG', only=only, extra=EXTRA):
        sys.exit(1)
    dst = os.path.join(FF, 'FxCG', 'lib', 'win32', 'vs8', 'FxCG_Unreal_Release.lib')
    backup(dst, '.1.7.2prebuilt')
    shutil.copy2(os.path.join(ROOT, 'Lib', 'Release', 'FxCG.lib'), dst)
    print('wrote', dst)

if 'FxAnalysis' in targets:
    build.CONFIG = 'Unreal Release|Win32'
    build.VCPROJ['FxAnalysis'] = r'..\External\FaceFX\FxAnalysis\FxAnalysis.vcproj'
    if not build.build('FxAnalysis', only=only, extra=EXTRA):
        sys.exit(1)
    # lib.exe cannot rewrite the prebuilt FxAnalysis_Unreal_Release.lib (its Fonix part holds non-COFF members: Intel IPP
    # StrongARM .o files and WINMM import stubs -> LNK1136), so the recompiled objects go into their own small library that
    # FaceFXStudioLibs.cpp puts ahead of the prebuilt one on the default library list: the linker resolves FxAnalysis*
    # from it and the old 1.7.2 FxAnalysis.obj member is never pulled in.
    dst = os.path.join(FF, 'FxAnalysis', 'lib', 'win32', 'vs8', 'FxAnalysis171_Unreal_Release.lib')
    shutil.copy2(os.path.join(ROOT, 'Lib', 'Release', 'FxAnalysis.lib'), dst)
    print('wrote', dst)

if 'FxStudio' in targets:
    build.CONFIG = 'Release|Win32'
    build.VCPROJ['FxStudio'] = r'..\External\FaceFX\Studio\FxStudio.vcproj'
    if not build.build('FxStudio', only=only, extra=EXTRA):
        sys.exit(1)
    src = os.path.join(ROOT, 'Lib', 'Release', 'FxStudio.lib')
    if only:
        print('--only: FxStudio.lib not swapped into ThirdParty/Lib')
    else:
        dst = os.path.join(ROOT, 'ThirdParty', 'Lib', 'FxStudio.lib')
        backup(dst, '.1.7.2leaked')
        shutil.copy2(src, dst)
        print('wrote', dst)
