"""Full build of HuxleyMMOGame.exe from this repository (shipping configuration, test hooks compiled out).

    build.cmd [--out DIR] [--hooks] [--trace FILE]        (build.cmd sets up the MSVC x86 environment, then runs this)

Steps (the same as Tools/integrate.sh with HOOKS=0, minus the deploy into a test copy):
  1. FaceFX 1.7.1 SDK from source          Tools/build_fxsdk.py
  2. FxCG / FxAnalysis / FaceFX Studio     Tools/build_fxlibs.py
  3. engine modules (--force)              Tools/build.py Core Engine ... Launch
  4. recomp compile + strict link          recomp/tools/engine_link.py --strict --force
  5. copy HuxleyMMOGame.exe/.pdb and the runtime DLLs the retail client does not ship into <out>/Binaries

Options:
  --out DIR     output folder (default: <repo>/out). Nothing outside the repo and DIR is written.
  --hooks       keep the test hooks compiled in (PORT3240_TESTHOOKS=1, like plain Tools/integrate.sh)
  --trace FILE  log every source/header/library the build reads into FILE (see Tools/tracerun.py, Tools/vendor_deps.py)
Log: <out>/build.log
"""
import os, shutil, subprocess, sys, time

ROOT = os.path.dirname(os.path.abspath(__file__))
MODULES = ['Core', 'Engine', 'GameFramework', 'IpDrv', 'WinDrv', 'D3D9Drv', 'ALAudio', 'OnlineSubsystemGameSpy',
           'Editor', 'UnrealEd', 'Launch']
# runtime DLLs the recompiled exe needs next to it that the retail client does not ship (see Tools/make_testkit.ps1)
RUNTIME_DLLS = ['ThirdParty/wxWidgets/lib/vc_dll/*.dll',           # editor UI (wxWidgets 2.8, rebuilt)
                'External/nvtt/bin/nvtt.dll', 'External/nvtt/bin/cudart.dll',
                'External/FaceFX/Studio/External/libresample-0.1.3/libresample.dll']


def main():
    a = sys.argv[1:]
    out = os.path.join(ROOT, 'out')
    trace = None
    hooks = '--hooks' in a
    if '--out' in a:
        out = os.path.abspath(a[a.index('--out') + 1])
    if '--trace' in a:
        trace = os.path.abspath(a[a.index('--trace') + 1])
    if not os.path.isdir(os.path.join(ROOT, 'External')) or not os.path.isdir(os.path.join(ROOT, 'recomp', 'Src')):
        sys.exit('External/ or recomp/Src missing - is this a full clone of the repository?')
    sys.path.insert(0, os.path.join(ROOT, 'Tools'))
    import commercial_deps
    bad = commercial_deps.check()
    if bad:
        commercial_deps.report(bad, limit=10)
        sys.exit(f'BUILD STOPPED: {len(bad)} of the commercial SDK files (FaceFX, Fonix, LZO Professional, Bink) are missing '
                 'or changed.\nRun  fetch_deps.cmd <path-to-Development\\External>  first (see README.md, How to build).')
    if not os.environ.get('VSCMD_VER') or not shutil.which('cl'):
        sys.exit('MSVC environment missing: run build.cmd (it calls Tools\\vsenv.cmd first)')
    os.makedirs(out, exist_ok=True)
    # output folders of the FaceFX builds that hold only git-ignored build products (absent in a fresh clone)
    for d in ('External/FaceFX/FxSDK/lib/win32/vs8', 'External/FaceFX/FxCG/lib/win32/vs8',
              'External/FaceFX/FxAnalysis/lib/win32/vs8', 'ThirdParty/Lib'):
        os.makedirs(os.path.join(ROOT, d), exist_ok=True)
    log =open(os.path.join(out, 'build.log'), 'w', encoding='utf-8', errors='replace')
    env = dict(os.environ)
    env['HUXLEY_ENGINE'] = ROOT                       # recomp/tools/engine_link.py: the engine tree is this repo
    env['PORT3240_TESTHOOKS'] = '1' if hooks else '0'
    env['PYTHONIOENCODING'] = 'utf-8'
    hookdef = [] if hooks else ['-DPORT3240_TESTHOOKS=0']
    py = [sys.executable, '-I']
    if trace:
        py += [os.path.join(ROOT, 'Tools', 'tracerun.py'), trace]
    steps = [
        ('FaceFX SDK', py + [os.path.join(ROOT, 'Tools', 'build_fxsdk.py')]),
        ('FaceFX FxCG/FxAnalysis/Studio', py + [os.path.join(ROOT, 'Tools', 'build_fxlibs.py')]),
        ('engine modules', py + [os.path.join(ROOT, 'Tools', 'build.py')] + MODULES +
         ['-k', '--force', '-DGAMENAME=HUXLEYGAME'] + hookdef),
        ('recomp compile + link', py + [os.path.join(ROOT, 'recomp', 'tools', 'engine_link.py'), '--strict', '--force']),
    ]
    t0 = time.time()
    for name, cmd in steps:
        print(f'== {name}', flush=True)
        log.write(f'== {name}\n$ {subprocess.list2cmdline(cmd)}\n')
        log.flush()
        p = subprocess.Popen(cmd, cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             text=True, encoding='utf-8', errors='replace')
        for line in p.stdout:
            log.write(line)
            print(line, end='', flush=True)
        if p.wait():
            log.close()
            sys.exit(f'BUILD FAILED in step "{name}" (exit {p.returncode}); see {os.path.join(out, "build.log")}')
    bindir = os.path.join(out, 'Binaries')
    os.makedirs(bindir, exist_ok=True)
    rbin = os.path.join(ROOT, 'recomp', 'out', 'bin')
    copied = []
    for f in ('HuxleyMMOGame.exe', 'HuxleyMMOGame.pdb'):
        shutil.copy2(os.path.join(rbin, f), bindir)
        copied.append(f)
    import glob
    for pat in RUNTIME_DLLS:
        hits = glob.glob(os.path.join(ROOT, pat))
        if not hits:
            sys.exit(f'runtime DLL missing from the repo: {pat}')
        for h in hits:
            shutil.copy2(h, bindir)
            copied.append(os.path.basename(h))
    # the exe and the wx DLLs use the current MSVC runtime (msvcp140/vcruntime140, x86): ship it app-local from this
    # Visual Studio's redistributable folder, so the client PC needs no VC++ redistributable install
    crt = sorted(glob.glob(os.path.join(os.environ.get('VCToolsRedistDir', ''), 'x86', 'Microsoft.VC14*.CRT')))
    for f in ('msvcp140.dll', 'vcruntime140.dll'):
        src = os.path.join(crt[-1], f) if crt else ''
        if os.path.isfile(src):
            shutil.copy2(src, bindir)
            copied.append(f)
        else:
            print(f'warning: {f} not found in the VS redist folder; the client PC needs the VC++ 2015-2026 x86 redistributable')
    msg =(f'BUILD OK in {int(time.time() - t0) // 60} min{" (test hooks on)" if hooks else ""}: '
           f'{len(copied)} files in {bindir}')
    print(msg)
    log.write(msg + '\n')
    log.close()


if __name__ == '__main__':
    main()
