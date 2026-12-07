"""Compile the recomp against the ported engine (private tree, by path) and link HuxleyMMOGame.exe.

    python -I tools/engine_link.py [--compile-only] [--force] [--strict] [--only substr,...]

Engine tree: %HUXLEY_ENGINE% (default: the parent of the recomp folder). Nothing from it is copied here; it is used through include
and library paths only. Objects: out/eobj, exe: out/bin/HuxleyMMOGame.exe, link log: out/enginelink.txt (summarised
by tools/linkcheck.py into out/enginelink-unresolved.tsv). Without --strict the link uses /FORCE so the report lists
everything that is still missing; with --strict it must link clean.
Flags match the engine build (Tools/build.py there): /Zp4 /MD /GR- and the BuildRelease defines.
"""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENG = os.environ.get('HUXLEY_ENGINE', os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))   # the engine tree is the recomp folder's parent
SRC = os.path.join(ENG, 'Src')
EXT = os.path.join(ENG, 'External')
OBJ = os.path.join(R, 'out', 'eobj')
BIN = os.path.join(R, 'out', 'bin')

DEFINES = ['NDEBUG', '_WINDOWS', 'UNICODE', '_UNICODE', 'WIN32', '_WIN32_WINNT=0x0501', 'WINVER=0x0500',
           '_CRT_SECURE_NO_DEPRECATE', '_CRT_SECURE_NO_WARNINGS', '_CRT_NON_CONFORMING_SWPRINTFS',
           '_ALLOW_KEYWORD_MACROS', '_USE_32BIT_TIME_T', 'WINDOWS_IGNORE_PACKING_MISMATCH',
           'GAMENAME=HUXLEYGAME', 'RECOMP_PENDING_DECLS=1', 'RECOMP_ENGINE_BUILD=1', 'RECOMP_ENGINE_3240=1']
if os.environ.get('PORT3240_TESTHOOKS') == '0':	# shipping build (engine Tools/integrate.sh HOOKS=0): test hooks compiled out
    DEFINES.append('PORT3240_TESTHOOKS=0')
FLAGS = ['/nologo', '/c', '/Zp4', '/MD', '/GR-', '/EHsc', '/O2', '/Oy-', '/arch:SSE2', '/W3', '/Zm1000', '/permissive',
         '/Zc:forScope', '/Zc:wchar_t', '/Zc:strictStrings-', '/Zc:twoPhase-', '/Zc:__cplusplus-', '/Zc:hiddenFriend-',
         '/Zc:referenceBinding-', '/Zc:rvalueCast-', '/std:c++14', '/bigobj', '/FS', '/Z7',
         '/wd4996', '/wd4819', '/wd4100', '/wd4244', '/wd4267', '/wd4311', '/wd4312', '/wd4302', '/wd4838', '/wd4005',
         '/wd4291', '/wd4068', '/wd4091', '/wd4595', '/wd4456', '/wd4457', '/wd4458', '/wd4459', '/wd4477', '/wd4840',
         '/wd5208', '/wd4805', '/wd4800', '/wd4018', '/wd4146', '/wd4101', '/wd4189', '/wd4065', '/wd4310', '/wd4127',
         '/wd4505', '/wd4702', '/wd4706', '/wd4512', '/wd4245', '/wd4389', '/w14263', '/w14264',
         '/FIHuxleyGameAll.h']          # HuxleyGamePre.h + the make headers, before every slice
INC = [os.path.join(SRC, p) for p in ('Core/Inc', 'Core/Inc/Licensee', 'Engine/Inc', 'Engine/Inc/UnrealEd',
                                      'GameFramework/Inc', 'IpDrv/Inc', 'WinDrv/Inc', 'Launch/Inc', 'ALAudio/Inc',
                                      'Editor/Inc', 'UnrealEd/Inc', 'D3D9Drv/Inc',
                                      # the REAL 3240 make headers of the Huxley script packages (class cpptext from
                                      # tools/decls2cpptext.py): found before recomp/Inc, whose old uc2h headers are retired
                                      'OnlineSubsystemGameSpy/Inc', 'HuxleyGame/Inc', 'HuxleyMMOGame/Inc')] + [os.path.join(R, 'Inc')]

ENGINE_LIBS = ['Launch', 'Core', 'Engine', 'GameFramework', 'IpDrv', 'WinDrv', 'ALAudio', 'D3D9Drv', 'Editor', 'UnrealEd', 'OnlineSubsystemGameSpy']
EXT_LIBDIRS = ['DirectX10/Lib/x86', 'wxWidgets/lib/vc_dll', 'libogg-1.1.3/win32/Release', 'libvorbis-1.1.2/win32/Release',
               'libtheora-1.0alpha3/win32/Static_Release', 'lzopro/lib', 'zlib/Lib', 'nvTriStrip/Lib', 'nvtt/lib',
               'OpenAL-1.1/libs/Win32', 'FCollada-1.14/Output', 'PhysX/SDKs/lib/win32', 'SpeedTreeRT/lib/PC/Release',
               'FaceFX/FxSDK/lib/win32/vs8', 'FaceFX/FxCG/lib/win32/vs8', 'FaceFX/FxAnalysis/lib/win32/vs8',
               'ConvexDecomposition/Lib', 'Bink/Lib', 'tinyXML/lib', 'nvtt/lib/Release', 'zlib/lib']
SYS_LIBS = ['rpcrt4.lib', 'wsock32.lib', 'ws2_32.lib', 'dbghelp.lib', 'Comdlg32.lib', 'comctl32.lib', 'Winmm.lib',
            'd3d9.lib', 'd3dx9_31.lib', 'dinput8.lib', 'dxguid.lib', 'XInput.lib', 'user32.lib', 'gdi32.lib',
            'advapi32.lib', 'shell32.lib', 'ole32.lib', 'oleaut32.lib', 'uuid.lib', 'version.lib', 'imm32.lib',
            'Faultrep.lib', 'Powrprof.lib', 'DelayImp.lib', 'legacy_stdio_definitions.lib', 'kernel32.lib',
            # third-party, as Gears' PCLaunch vcproj lists them (wx import libs: the editor; built in ThirdParty/)
            'FColladaSU_MTD.lib', 'vorbis.lib', 'vorbisenc.lib', 'vorbisfile.lib', 'ogg.lib', 'lzopro.lib', 'zlib.lib', 'NvTriStripR.lib',
            'nvtt.lib', 'FxStudio.lib',	# no D3D10Drv/d3d10/d3dx10/dxgi: retail has no D3D10 RHI
            'wxmsw28u.lib', 'wxmsw28u_adv.lib', 'wxmsw28u_aui.lib', 'wxmsw28u_core.lib', 'wxmsw28u_html.lib',
            'wxmsw28u_qa.lib', 'wxmsw28u_richtext.lib', 'wxmsw28u_net.lib', 'wxmsw28u_media.lib', 'wxmsw28u_xml.lib',
            'wxmsw28u_xrc.lib']


def sources(only):
    out = []
    for d, _, fs in os.walk(os.path.join(R, 'Src')):
        for f in fs:
            if f.endswith('.cpp') and '_probe' not in f:
                p = os.path.join(d, f)
                if not only or any(o.lower() in p.lower() for o in only):
                    out.append(p)
    return sorted(out)


def objname(src):
    mod = os.path.basename(os.path.dirname(src))
    return os.path.join(OBJ, mod + '__' + os.path.splitext(os.path.basename(src))[0] + '.obj')


def compile_all(srcs, force):
    os.makedirs(OBJ, exist_ok=True)
    hdrs = [os.path.join(R, 'Inc', f) for f in os.listdir(os.path.join(R, 'Inc')) if f.endswith('.h')]
    # every engine Inc the slices see (Core/Engine inline code and class layouts change the objects too)
    for d in INC:
        if os.path.isdir(d):
            hdrs += [os.path.join(d, f) for f in os.listdir(d) if f.endswith('.h')]
    hdr = max(os.path.getmtime(h) for h in hdrs)
    common = FLAGS + ['/D' + d for d in DEFINES] + ['/I' + i for i in INC]

    def one(src):
        o = objname(src)
        if not force and os.path.exists(o) and os.path.getmtime(o) > max(hdr, os.path.getmtime(src)):
            return src, 0, ''
        p = subprocess.run(['cl'] + common + ['/Fo' + o, src], capture_output=True, text=True, errors='replace')
        return src, p.returncode, p.stdout + p.stderr

    fails = {}
    overrides = []     # C4263/C4264: a "virtual" that does not override the engine's (signature/const mismatch) - silent behaviour bugs
    with ThreadPoolExecutor(os.cpu_count()) as ex:
        for src, rc, out in ex.map(one, srcs):
            overrides += [l.strip() for l in out.splitlines() if 'C4263' in l or 'C4264' in l]
            if rc:
                fails[src] = out
                errs = [l for l in out.splitlines() if ' error ' in l or 'fatal error' in l]
                print('FAIL %s (%d)' % (os.path.relpath(src, R), len(errs)))
                for l in errs[:4]:
                    print('   ', l.strip()[:260])
    with open(os.path.join(R, 'out', 'enginecompile.txt'), 'w', encoding='utf-8') as fh:
        for s, o in fails.items():
            fh.write('==== %s\n%s\n' % (s, o))
    with open(os.path.join(R, 'out', 'nonoverrides.txt'), 'w', encoding='utf-8') as fh:
        fh.write(chr(10).join(sorted(set(overrides))))
    if overrides:
        print('WARNING: %d non-overriding virtuals (C4263/C4264), see out/nonoverrides.txt' % len(set(overrides)))
    print('compiled %d files, %d failed (log out/enginecompile.txt)' % (len(srcs), len(fails)))
    return not fails


def link(strict):
    os.makedirs(BIN, exist_ok=True)
    # a stale ~140 MB PDB sometimes makes link fail with LNK1201 (error writing to program database): start fresh
    try: os.remove(os.path.join(BIN, 'HuxleyMMOGame.pdb'))
    except OSError: pass
    objs = sorted(os.path.join(OBJ, f) for f in os.listdir(OBJ) if f.endswith('.obj'))
    libdirs = [os.path.join(ENG, 'Lib', 'Release'), os.path.join(ENG, 'ThirdParty', 'Lib'), os.path.join(EXT, 'zlib', 'Lib'), os.path.join(ENG, 'Lib', 'Prebuilt'),
               os.path.join(ENG, 'ThirdParty', 'wxWidgets', 'lib', 'vc_dll'),
               os.path.join(R, 'lib')] + [os.path.join(EXT, d) for d in EXT_LIBDIRS if os.path.isdir(os.path.join(EXT, d))]	# recomp/lib: Hangame SDK import libs
    # Then every other external dir holding 32-bit release libs (the engine's #pragma comment(lib) names them bare).
    skip = re.compile(r'x64|xbox|xenon|ps3|debug|win64|amd64|SDL|MPICH', re.I)
    for d, _, fs in os.walk(EXT):
        if not skip.search(d) and any(f.lower().endswith('.lib') for f in fs) and d not in libdirs:
            libdirs.append(d)
    # retail .rsrc (version info, icons, cursors, YES/NO-to-all dialogs) from the engine tree's resource script
    resdir = os.path.join(ENG, 'Src', 'Launch', 'Resources')
    res = os.path.join(R, 'out', 'HuxleyMMOGame.res')
    rc = subprocess.run(['rc', '/nologo', '/i', resdir, '/fo', res, os.path.join(resdir, 'HuxleyMMOGame.rc')],
                        cwd=resdir, capture_output=True, text=True, errors='replace')
    if rc.returncode:
        print('resource compile failed:', rc.stdout + rc.stderr)
        return False
    rsp = os.path.join(R, 'out', 'enginelink.rsp')
    with open(rsp, 'w') as fh:
        fh.write('"%s"\n' % res)
        fh.write('\n'.join('"%s"' % o for o in objs) + '\n')
        fh.write('\n'.join('"%s.lib"' % l for l in ENGINE_LIBS) + '\n')
        fh.write('\n'.join(SYS_LIBS) + '\n')
        fh.write('\n'.join('/LIBPATH:"%s"' % d for d in libdirs) + '\n')
    # PE header = retail (pristine 2010 exe): image base 0x10900000, 3 MB stack reserve+commit, not large address aware, no NX/TS-aware
    # flags, relocations kept (Characteristics 0x102, DllCharacteristics 0).
    cmd = ['link', '/nologo', '/MACHINE:X86', '/SUBSYSTEM:WINDOWS', '/LARGEADDRESSAWARE:NO', '/DYNAMICBASE:NO', '/FIXED:NO',
           '/BASE:0x10900000', '/STACK:0x300000,0x300000', '/NXCOMPAT:NO', '/TSAWARE:NO', '/DEBUG', '/INCREMENTAL:NO',
           '/NODEFAULTLIB:LIBCMT', '/NODEFAULTLIB:LIBC', '/NODEFAULTLIB:LIBCP', '/NODEFAULTLIB:LIBCPMT',
           # the retail third-party DLLs (ogg/vorbis/PhysX/nvtt) import MSVCR80 without their own manifest: like the retail
           # exe, ours carries the VC80 CRT dependency so the activation context resolves it from WinSxS
           '/MANIFEST:EMBED', "/MANIFESTDEPENDENCY:type='win32' name='Microsoft.VC80.CRT' version='8.0.50727.762' "
           "processorArchitecture='x86' publicKeyToken='1fc8b3b9a1e18e3b'",
           '/OUT:' + os.path.join(BIN, 'HuxleyMMOGame.exe'), '@' + rsp]
    # d3dx9_31 (retail's D3DX DLL): bind the SDK-decorated imports to recomp/lib/d3dx9_31.lib (see lib/d3dx9_31_alt.txt)
    cmd[1:1] = ['/NODEFAULTLIB:d3dx9.lib'] + [l.split('"')[1].replace('/alternatename:', '/ALTERNATENAME:')
                for l in open(os.path.join(R, 'lib', 'd3dx9_31_alt.txt')) if l.startswith('#pragma')]
    if not strict:
        cmd[1:1] = ['/FORCE:MULTIPLE', '/FORCE:UNRESOLVED']
    p = subprocess.run(cmd, capture_output=True, text=True, errors='replace')
    log = os.path.join(R, 'out', 'enginelink.txt')
    open(log, 'w', encoding='utf-8').write(p.stdout + p.stderr)
    subprocess.run([sys.executable, '-I', os.path.join(R, 'tools', 'linkcheck.py'), log])
    return p.returncode == 0


if __name__ == '__main__':
    a = sys.argv[1:]
    only = None
    if '--only' in a:
        i = a.index('--only'); only = a[i + 1].split(','); del a[i:i + 2]
    ok = compile_all(sources(only), '--force' in a)
    if not ok:
        # never link stale objects over a failed compile: the old .obj would silently stand in for the broken source
        print('NOT LINKING: compile errors (see out/enginecompile.txt)')
    elif '--compile-only' not in a and not only:
        ok = link('--strict' in a) and ok
    sys.exit(0 if ok else 1)
